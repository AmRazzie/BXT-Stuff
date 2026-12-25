// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
#include "../stdafx.hpp"

#include "script_plugin.hpp"

#include <string_view>

#include <lua.h>
#include <luacode.h>
#include <lualib.h>

#include "manager.hpp"

namespace Plugins
{
	namespace
	{
		constexpr size_t MEMORY_LIMIT = 64 * 1024 * 1024;
		constexpr std::chrono::milliseconds LOAD_TIME_LIMIT(2000);
		constexpr std::chrono::milliseconds CALL_TIME_LIMIT(250);
		constexpr size_t MAX_MEMORY_READ = 4 * 1024 * 1024;
		constexpr size_t MAX_TEXT_WRITE = 1024 * 1024;

		constexpr int TAG_CVAR = 1;
		constexpr int TAG_ENTITY = 2;

		struct ScriptEntity
		{
			int index;
			int serial;
		};

		int16_t FieldAtom(lua_State*, const char* s, size_t length)
		{
			static const std::unordered_map<std::string_view, int16_t> atoms = {
				#define X(name) { #name, static_cast<int16_t>(Field::name) },
				BXT_PLUGIN_ENTITY_FIELDS(X)
				#undef X
			};

			const auto it = atoms.find(std::string_view(s, length));
			return it == atoms.end() ? -1 : it->second;
		}

		Vec3 CheckVector(lua_State* L, int index)
		{
			const auto v = luaL_checkvector(L, index);
			return { v[0], v[1], v[2] };
		}

		void PushVector(lua_State* L, const Vec3& v)
		{
			lua_pushvector(L, v.x, v.y, v.z);
		}

		std::string CheckString(lua_State* L, int index)
		{
			size_t length;
			const auto s = luaL_checklstring(L, index, &length);
			return std::string(s, length);
		}

		void SetField(lua_State* L, const char* name, double value)
		{
			lua_pushnumber(L, value);
			lua_setfield(L, -2, name);
		}

		void SetField(lua_State* L, const char* name, bool value)
		{
			lua_pushboolean(L, value);
			lua_setfield(L, -2, name);
		}

		void SetField(lua_State* L, const char* name, const Vec3& value)
		{
			PushVector(L, value);
			lua_setfield(L, -2, name);
		}

		// Colors in scripts are from 0 to 255, like in the console variables.
		Color CheckColor(lua_State* L, int index)
		{
			return {
				static_cast<float>(luaL_checknumber(L, index) / 255),
				static_cast<float>(luaL_checknumber(L, index + 1) / 255),
				static_cast<float>(luaL_checknumber(L, index + 2) / 255),
				static_cast<float>(luaL_optnumber(L, index + 3, 255) / 255),
			};
		}

		// Adding an offset to a wrong pointer can give any number. These become 0, which can't be read.
		uintptr_t CheckAddress(lua_State* L, int index)
		{
			const double address = luaL_checknumber(L, index);
			if (!(address >= 0 && address <= static_cast<double>(UINTPTR_MAX)))
				return 0;
			return static_cast<uintptr_t>(address);
		}

		size_t CheckSize(lua_State* L, int index, size_t max)
		{
			const double size = luaL_checknumber(L, index);
			if (!(size >= 0 && size <= static_cast<double>(max)))
				luaL_argerror(L, index, "wrong size");
			return static_cast<size_t>(size);
		}
	}

	// Functions available to the scripts.
	struct ScriptApi
	{
		static ScriptPlugin& Self(lua_State* L)
		{
			return *static_cast<ScriptPlugin*>(lua_callbacks(L)->userdata);
		}

		static IEngine& Engine(lua_State* L)
		{
			return Self(L).Engine();
		}

		static void RequireEvent(lua_State* L, Event event, const char* name)
		{
			if (Self(L).current_event != event)
				luaL_error(L, "this can only be used in the \"%s\" event", name);
		}

		// Commands, variables and events.

		static int Print(lua_State* L)
		{
			std::string text;
			const int count = lua_gettop(L);
			for (int i = 1; i <= count; ++i) {
				if (i > 1)
					text += ' ';
				size_t length;
				const auto s = luaL_tolstring(L, i, &length);
				text.append(s, length);
				lua_pop(L, 1);
			}
			text += '\n';
			Engine(L).Print(text);
			return 0;
		}

		static int Run(lua_State* L)
		{
			Engine(L).RunCommand(CheckString(L, 1));
			return 0;
		}

		static int On(lua_State* L)
		{
			auto& self = Self(L);
			const auto event = EventByName(CheckString(L, 1));
			if (event == Event::COUNT)
				luaL_argerror(L, 1, "there's no such event");
			luaL_checktype(L, 2, LUA_TFUNCTION);
			if (self.current_event == event)
				luaL_error(L, "can't add a function to an event while it's running");

			self.handlers[static_cast<size_t>(event)].push_back(lua_ref(L, 2));
			return 0;
		}

		static int AddCommand(lua_State* L)
		{
			auto& self = Self(L);
			const auto name = CheckString(L, 1);
			luaL_checktype(L, 2, LUA_TFUNCTION);

			const int handler = static_cast<int>(self.commands.size());
			std::string error;
			if (!self.manager.AddCommand(self, name, handler, error))
				luaL_error(L, "%s", error.c_str());
			self.commands.push_back(lua_ref(L, 2));
			return 0;
		}

		static int AddCVar(lua_State* L)
		{
			auto& self = Self(L);
			const auto name = CheckString(L, 1);

			std::string value;
			if (lua_isboolean(L, 2))
				value = lua_toboolean(L, 2) ? "1" : "0";
			else
				value = luaL_optstring(L, 2, "");

			std::string error;
			const auto cvar = self.manager.AddCVar(self, name, value, error);
			if (!cvar)
				luaL_error(L, "%s", error.c_str());

			*static_cast<CVar**>(lua_newuserdatataggedwithmetatable(L, sizeof(CVar*), TAG_CVAR)) = cvar;
			return 1;
		}

		static CVar* CheckCVar(lua_State* L)
		{
			const auto cvar = static_cast<CVar**>(lua_touserdatatagged(L, 1, TAG_CVAR));
			if (!cvar)
				luaL_typeerror(L, 1, "cvar");
			return *cvar;
		}

		static int CVarBool(lua_State* L)
		{
			lua_pushboolean(L, Engine(L).CVarFloat(CheckCVar(L)) != 0);
			return 1;
		}

		static int CVarNumber(lua_State* L)
		{
			lua_pushnumber(L, Engine(L).CVarFloat(CheckCVar(L)));
			return 1;
		}

		static int CVarInt(lua_State* L)
		{
			lua_pushnumber(L, std::trunc(Engine(L).CVarFloat(CheckCVar(L))));
			return 1;
		}

		static int CVarString(lua_State* L)
		{
			const auto value = Engine(L).CVarString(CheckCVar(L));
			lua_pushlstring(L, value.data(), value.size());
			return 1;
		}

		static int CVarSet(lua_State* L)
		{
			const auto cvar = CheckCVar(L);
			luaL_checkany(L, 2);
			if (lua_isboolean(L, 2))
				Engine(L).CVarSet(cvar, lua_toboolean(L, 2) ? "1" : "0");
			else
				Engine(L).CVarSet(cvar, CheckString(L, 2));
			return 0;
		}

		static int GetCVar(lua_State* L)
		{
			std::string value;
			if (!Engine(L).FindCVar(CheckString(L, 1), value)) {
				// Not zero values, because tonumber(bxt.getcvar(name)) would be an error.
				lua_pushnil(L);
				return 1;
			}
			lua_pushlstring(L, value.data(), value.size());
			return 1;
		}

		static int Require(lua_State* L)
		{
			auto& self = Self(L);
			const auto name = CheckString(L, 1);
			for (const unsigned char c : name)
				if (c >= 0x80 || (!std::isalnum(c) && c != '_' && c != '-' && c != '/'))
					luaL_argerror(L, 1, "names can only have letters, digits, -, _ and /");
			if (name.empty() || name[0] == '/')
				luaL_argerror(L, 1, "not a file from the plugin's folder");

			// The loaded files are kept in the registry.
			const auto key = "module " + name;
			lua_getfield(L, LUA_REGISTRYINDEX, key.c_str());
			if (!lua_isnil(L, -1)) {
				if (lua_islightuserdata(L, -1))
					luaL_error(L, "%s.lua requires itself", name.c_str());
				return 1;
			}
			lua_pop(L, 1);

			if (!self.Compile(L, self.info.folder / (name + ".lua"), name + ".lua"))
				lua_error(L);

			lua_pushlightuserdata(L, &self);
			lua_setfield(L, LUA_REGISTRYINDEX, key.c_str());
			lua_call(L, 0, 1);
			if (lua_isnil(L, -1)) {
				lua_pop(L, 1);
				lua_pushboolean(L, true);
			}
			lua_pushvalue(L, -1);
			lua_setfield(L, LUA_REGISTRYINDEX, key.c_str());
			return 1;
		}

		// bxt.append_text(name, text). Scripts can only write text files in their own folder, and can't change their code.
		static int AppendText(lua_State* L)
		{
			auto& self = Self(L);
			const auto name = CheckString(L, 1);
			const auto text = CheckString(L, 2);
			for (const unsigned char c : name)
				if (c >= 0x80 || (!std::isalnum(c) && c != '_' && c != '-'))
					luaL_argerror(L, 1, "names can only have letters, digits, - and _");
			if (name.empty())
				luaL_argerror(L, 1, "the name is empty");
			if (text.size() > MAX_TEXT_WRITE)
				luaL_argerror(L, 2, "the text is too long");

			bool written;
			{
				std::ofstream file(self.info.folder / (name + ".txt"), std::ios::app);
				file << text;
				file.close();
				written = !file.fail();
			}
			if (!written)
				luaL_error(L, "can't write to %s.txt", name.c_str());
			return 0;
		}

		static int Date(lua_State* L)
		{
			const auto now = std::time(nullptr);
			char text[32] = "";
			if (const auto local = std::localtime(&now))
				std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", local);
			lua_pushstring(L, text);
			return 1;
		}

		// The game.

		static int Build(lua_State* L)
		{
			lua_pushinteger(L, Engine(L).BuildNumber());
			return 1;
		}

		static int Time(lua_State* L)
		{
			lua_pushnumber(L, Engine(L).Time());
			return 1;
		}

		static int Map(lua_State* L)
		{
			const auto name = Engine(L).MapName();
			lua_pushlstring(L, name.data(), name.size());
			return 1;
		}

		static int Timer(lua_State* L)
		{
			bool running = false;
			lua_pushnumber(L, Engine(L).TimerSeconds(running));
			lua_pushboolean(L, running);
			return 2;
		}

		static int Player(lua_State* L)
		{
			const auto player = Engine(L).Player();
			lua_createtable(L, 0, 8);
			SetField(L, "origin", player.origin);
			SetField(L, "velocity", player.velocity);
			SetField(L, "viewangles", player.viewangles);
			SetField(L, "health", player.health);
			SetField(L, "armor", player.armor);
			SetField(L, "waterlevel", static_cast<double>(player.waterlevel));
			SetField(L, "accurate", player.accurate);
			return 1;
		}

		static int View(lua_State* L)
		{
			Vec3 origin, angles;
			Engine(L).View(origin, angles);
			PushVector(L, origin);
			PushVector(L, angles);
			return 2;
		}

		static int AngleVectors(lua_State* L)
		{
			// Same as in the engine.
			const auto angles = CheckVector(L, 1);
			const double to_radians = M_PI / 180;
			const double sp = std::sin(angles.x * to_radians), cp = std::cos(angles.x * to_radians);
			const double sy = std::sin(angles.y * to_radians), cy = std::cos(angles.y * to_radians);
			const double sr = std::sin(angles.z * to_radians), cr = std::cos(angles.z * to_radians);

			lua_pushvector(L, static_cast<float>(cp * cy), static_cast<float>(cp * sy), static_cast<float>(-sp));
			lua_pushvector(L,
				static_cast<float>(-sr * sp * cy + cr * sy),
				static_cast<float>(-sr * sp * sy - cr * cy),
				static_cast<float>(-sr * cp));
			lua_pushvector(L,
				static_cast<float>(cr * sp * cy + sr * sy),
				static_cast<float>(cr * sp * sy - sr * cy),
				static_cast<float>(cr * cp));
			return 3;
		}

		// Entities.

		static void PushEntity(lua_State* L, int index)
		{
			if (index < 0 || !Engine(L).EntityValid(index)) {
				lua_pushnil(L);
				return;
			}

			const ScriptEntity entity{ index, Engine(L).EntitySerial(index) };
			*static_cast<ScriptEntity*>(lua_newuserdatataggedwithmetatable(L, sizeof(entity), TAG_ENTITY)) = entity;
		}

		static ScriptEntity& CheckEntity(lua_State* L, int index)
		{
			const auto entity = static_cast<ScriptEntity*>(lua_touserdatatagged(L, index, TAG_ENTITY));
			if (!entity)
				luaL_typeerror(L, index, "entity");
			return *entity;
		}

		// The entity could've been removed since the script got it.
		static bool IsAlive(lua_State* L, const ScriptEntity& entity)
		{
			auto& engine = Engine(L);
			return engine.ServerActive() && engine.EntityValid(entity.index)
				&& engine.EntitySerial(entity.index) == entity.serial;
		}

		static int CheckLiveEntity(lua_State* L, int index)
		{
			const auto& entity = CheckEntity(L, index);
			if (!IsAlive(L, entity))
				luaL_argerror(L, index, "this entity doesn't exist anymore");
			return entity.index;
		}

		static int EntityIndex(lua_State* L)
		{
			const auto& entity = CheckEntity(L, 1);

			int atom = -1;
			const auto name = lua_tostringatom(L, 2, &atom);
			if (atom < 0) {
				if (name && !std::strcmp(name, "index"))
					lua_pushinteger(L, entity.index);
				else if (name && !std::strcmp(name, "valid"))
					lua_pushboolean(L, IsAlive(L, entity));
				else
					luaL_error(L, "entities don't have a field called %s", name ? name : "that");
				return 1;
			}

			if (!IsAlive(L, entity))
				return 0;

			const auto value = Engine(L).EntityField(entity.index, static_cast<Field>(atom));
			switch (value.type) {
			case FieldType::STRING:
				lua_pushstring(L, value.string);
				break;
			case FieldType::NUMBER:
				lua_pushnumber(L, value.number);
				break;
			case FieldType::VECTOR:
				PushVector(L, value.vector);
				break;
			case FieldType::ENTITY:
				PushEntity(L, value.entity);
				break;
			case FieldType::ADDRESS:
				lua_pushnumber(L, static_cast<double>(value.address));
				break;
			case FieldType::NONE:
				return 0;
			}
			return 1;
		}

		static int EntityEqual(lua_State* L)
		{
			const auto& a = CheckEntity(L, 1);
			const auto& b = CheckEntity(L, 2);
			lua_pushboolean(L, a.index == b.index && a.serial == b.serial);
			return 1;
		}

		static int EntityToString(lua_State* L)
		{
			lua_pushfstring(L, "entity %d", CheckEntity(L, 1).index);
			return 1;
		}

		static int GetEntity(lua_State* L)
		{
			auto& engine = Engine(L);
			const int index = luaL_checkinteger(L, 1);
			if (!engine.ServerActive())
				return 0;
			PushEntity(L, index);
			return 1;
		}

		static int PlayerEntity(lua_State* L)
		{
			auto& engine = Engine(L);
			if (!engine.ServerActive())
				return 0;
			PushEntity(L, engine.PlayerEntity());
			return 1;
		}

		static int EntityFromAddress(lua_State* L)
		{
			auto& engine = Engine(L);
			const auto address = CheckAddress(L, 1);
			if (!engine.ServerActive())
				return 0;
			PushEntity(L, engine.EntityFromAddress(address));
			return 1;
		}

		static int InPVS(lua_State* L)
		{
			lua_pushboolean(L, Engine(L).PlayerInPVS(CheckLiveEntity(L, 1)));
			return 1;
		}

		static int IntOption(lua_State* L, int table, const char* name, int fallback)
		{
			lua_getfield(L, table, name);
			if (!lua_isnil(L, -1)) {
				if (!lua_isnumber(L, -1))
					luaL_error(L, "%s must be a number", name);
				fallback = lua_tointeger(L, -1);
			}
			lua_pop(L, 1);
			return fallback;
		}

		static bool BoolOption(lua_State* L, int table, const char* name)
		{
			lua_getfield(L, table, name);
			const bool value = lua_toboolean(L, -1);
			lua_pop(L, 1);
			return value;
		}

		static int GetEntities(lua_State* L)
		{
			EntityFilter filter;
			if (lua_isstring(L, 1)) {
				filter.classname = lua_tostring(L, 1);
			} else if (!lua_isnoneornil(L, 1)) {
				luaL_checktype(L, 1, LUA_TTABLE);
				lua_getfield(L, 1, "classname");
				if (lua_isstring(L, -1))
					filter.classname = lua_tostring(L, -1);
				lua_pop(L, 1);
				filter.min = IntOption(L, 1, "min", filter.min);
				filter.max = IntOption(L, 1, "max", filter.max);
				filter.movetype = IntOption(L, 1, "movetype", filter.movetype);
				filter.solid = IntOption(L, 1, "solid", filter.solid);
				filter.not_solid = IntOption(L, 1, "not_solid", filter.not_solid);
				filter.rotating = BoolOption(L, 1, "rotating");
			}

			auto& engine = Engine(L);
			std::vector<int> found;
			if (engine.ServerActive())
				engine.FindEntities(filter, found);

			lua_createtable(L, static_cast<int>(found.size()), 0);
			for (size_t i = 0; i < found.size(); ++i) {
				PushEntity(L, found[i]);
				lua_rawseti(L, -2, static_cast<int>(i + 1));
			}
			return 1;
		}

		static int Trace(lua_State* L)
		{
			const auto start = CheckVector(L, 1);
			const auto end = CheckVector(L, 2);

			TraceOptions options;
			if (!lua_isnoneornil(L, 3)) {
				luaL_checktype(L, 3, LUA_TTABLE);

				lua_getfield(L, 3, "hull");
				if (lua_isstring(L, -1)) {
					static const std::unordered_map<std::string, int> hulls = {
						{ "point", 0 }, { "stand", 1 }, { "large", 2 }, { "duck", 3 },
					};
					const auto it = hulls.find(lua_tostring(L, -1));
					if (it == hulls.end())
						luaL_error(L, "hull must be \"point\", \"stand\", \"large\" or \"duck\"");
					options.hull = it->second;
				}
				lua_pop(L, 1);

				options.ignore_monsters = BoolOption(L, 3, "ignore_monsters");

				const std::pair<const char*, int*> entities[] = { { "entity", &options.entity }, { "ignore", &options.ignore } };
				for (const auto& option : entities) {
					lua_getfield(L, 3, option.first);
					if (!lua_isnil(L, -1))
						*option.second = CheckLiveEntity(L, lua_gettop(L));
					lua_pop(L, 1);
				}
			}

			auto& engine = Engine(L);
			if (!engine.ServerActive())
				return 0;

			const auto trace = engine.Trace(start, end, options);
			lua_createtable(L, 0, 10);
			SetField(L, "all_solid", trace.all_solid);
			SetField(L, "start_solid", trace.start_solid);
			SetField(L, "in_open", trace.in_open);
			SetField(L, "in_water", trace.in_water);
			SetField(L, "fraction", trace.fraction);
			SetField(L, "endpos", trace.end);
			SetField(L, "plane_distance", trace.plane_distance);
			SetField(L, "normal", trace.normal);
			SetField(L, "hitgroup", static_cast<double>(trace.hitgroup));
			PushEntity(L, trace.entity);
			lua_setfield(L, -2, "entity");
			return 1;
		}

		static int Move(lua_State* L)
		{
			auto& engine = Engine(L);
			MoveInfo move;
			if (!engine.ServerActive() || !engine.Move(move))
				return 0;

			lua_createtable(L, 0, 3);
			SetField(L, "on_ground", static_cast<double>(move.on_ground));
			SetField(L, "count", static_cast<double>(move.count));
			lua_createtable(L, static_cast<int>(move.physents.size()), 0);
			for (size_t i = 0; i < move.physents.size(); ++i) {
				const auto& physent = move.physents[i];
				lua_createtable(L, 0, 5);
				// The game counts them from zero.
				SetField(L, "index", static_cast<double>(i));
				lua_pushlstring(L, physent.name.data(), physent.name.size());
				lua_setfield(L, -2, "name");
				SetField(L, "active", physent.active);
				SetField(L, "info", static_cast<double>(physent.entity));
				PushEntity(L, physent.entity);
				lua_setfield(L, -2, "entity");
				lua_rawseti(L, -2, static_cast<int>(i + 1));
			}
			lua_setfield(L, -2, "physents");
			return 1;
		}

		static int SetGroundEntity(lua_State* L)
		{
			RequireEvent(L, Event::STUCK, "stuck");
			const int index = lua_isnumber(L, 1) ? lua_tointeger(L, 1) : CheckLiveEntity(L, 1);
			if (index < 0)
				luaL_argerror(L, 1, "wrong entity number");
			lua_pushboolean(L, Engine(L).SetGroundEntity(index));
			return 1;
		}

		// Drawing.

		static int ToScreen(lua_State* L)
		{
			RequireEvent(L, Event::HUD, "hud");
			int x, y;
			if (!Engine(L).WorldToScreen(CheckVector(L, 1), x, y))
				return 0;
			lua_pushinteger(L, x);
			lua_pushinteger(L, y);
			return 2;
		}

		static double NumberOption(lua_State* L, int table, const char* name, double min, double max, const double* fallback)
		{
			double value = 0;
			lua_getfield(L, table, name);
			if (lua_isnil(L, -1) && fallback) {
				value = *fallback;
			} else {
				if (!lua_isnumber(L, -1))
					luaL_error(L, "%s must be a number", name);
				value = lua_tonumber(L, -1);
				if (!(value >= min && value <= max))
					luaL_error(L, "%s must be from %g to %g", name, min, max);
			}
			lua_pop(L, 1);
			return value;
		}

		static Vec3 VectorOption(lua_State* L, int table, const char* name)
		{
			lua_getfield(L, table, name);
			const auto v = lua_tovector(L, -1);
			if (!v || !std::isfinite(v[0]) || !std::isfinite(v[1]) || !std::isfinite(v[2]))
				luaL_error(L, "%s must be a vector", name);
			const Vec3 value{ v[0], v[1], v[2] };
			lua_pop(L, 1);
			return value;
		}

		// bxt.camera({ origin, angles, x, y, width, height [, fov, player, far_entities, far_effects] }), or nil to remove it.
		static int SetCamera(lua_State* L)
		{
			auto& engine = Engine(L);
			if (lua_isnoneornil(L, 1)) {
				engine.SetCamera(&Self(L), nullptr);
				lua_pushboolean(L, true);
				return 1;
			}

			luaL_checktype(L, 1, LUA_TTABLE);
			const auto screen = engine.Screen();
			CameraView view;
			view.origin = VectorOption(L, 1, "origin");
			view.angles = VectorOption(L, 1, "angles");
			view.x = static_cast<int>(NumberOption(L, 1, "x", 0, screen.width, nullptr));
			view.y = static_cast<int>(NumberOption(L, 1, "y", 0, screen.height, nullptr));
			view.width = static_cast<int>(NumberOption(L, 1, "width", 0, screen.width - view.x, nullptr));
			view.height = static_cast<int>(NumberOption(L, 1, "height", 0, screen.height - view.y, nullptr));
			const double default_fov = view.fov;
			view.fov = static_cast<float>(NumberOption(L, 1, "fov", 10, 150, &default_fov));
			const std::pair<const char*, bool*> options[] = { { "player", &view.player }, { "far_entities", &view.far_entities }, { "far_effects", &view.far_effects } };
			for (const auto& option : options) {
				lua_getfield(L, 1, option.first);
				if (!lua_isnil(L, -1))
					*option.second = lua_toboolean(L, -1);
				lua_pop(L, 1);
			}
			lua_pushboolean(L, engine.SetCamera(&Self(L), &view));
			return 1;
		}

		static int DrawText(ScriptPlugin& self, int x, int y, const char* text, const Color* color)
		{
			const int line_height = self.Engine().Screen().line_height;
			int right = x;
			std::string line;
			for (;;) {
				const auto end = std::strchr(text, '\n');
				line.assign(text, end ? end - text : std::strlen(text));
				if (!line.empty())
					right = std::max(right, self.Engine().DrawString(x, y, line.c_str(), color));
				if (!end)
					return right;
				text = end + 1;
				y += line_height;
			}
		}

		// hud:text(x, y, text [, red, green, blue])
		static int HudText(lua_State* L)
		{
			RequireEvent(L, Event::HUD, "hud");
			const int x = static_cast<int>(luaL_checknumber(L, 2));
			const int y = static_cast<int>(luaL_checknumber(L, 3));
			const auto text = luaL_checkstring(L, 4);

			if (lua_isnoneornil(L, 5)) {
				lua_pushinteger(L, DrawText(Self(L), x, y, text, nullptr));
			} else {
				const auto color = CheckColor(L, 5);
				lua_pushinteger(L, DrawText(Self(L), x, y, text, &color));
			}
			return 1;
		}

		// hud:list(x, y, lines), continues in the next column when it reaches the bottom.
		static int HudList(lua_State* L)
		{
			RequireEvent(L, Event::HUD, "hud");
			auto& engine = Engine(L);
			int x = static_cast<int>(luaL_checknumber(L, 2));
			const int y = static_cast<int>(luaL_checknumber(L, 3));
			luaL_checktype(L, 4, LUA_TTABLE);

			const auto screen = engine.Screen();
			const int line_height = std::max(1, screen.line_height);
			const int max_lines = std::max(1, (screen.height - y - line_height) / line_height);
			const int count = lua_objlen(L, 4);
			int right = x;
			for (int i = 0; i < count; ++i) {
				if (i > 0 && i % max_lines == 0) {
					x = right + 10;
					if (x >= screen.width)
						break;
				}
				lua_rawgeti(L, 4, i + 1);
				const auto text = lua_tostring(L, -1);
				if (!text)
					luaL_error(L, "line %d isn't a string", i + 1);
				if (text[0])
					right = std::max(right, engine.DrawString(x, y + (i % max_lines) * line_height, text, nullptr));
				lua_pop(L, 1);
			}
			return 0;
		}

		// hud:text_width(text)
		static int HudTextWidth(lua_State* L)
		{
			RequireEvent(L, Event::HUD, "hud");
			lua_pushinteger(L, Engine(L).StringWidth(luaL_checkstring(L, 2)));
			return 1;
		}

		// hud:place(x, y, offset, anchor), the same way as the _offset and _anchor variables of BXT work.
		static int HudPlace(lua_State* L)
		{
			RequireEvent(L, Event::HUD, "hud");
			double x = luaL_checknumber(L, 2), y = luaL_checknumber(L, 3);
			double anchor_x = 0, anchor_y = 0;
			std::sscanf(luaL_checkstring(L, 4), "%lf %lf", &x, &y);
			std::sscanf(luaL_checkstring(L, 5), "%lf %lf", &anchor_x, &anchor_y);

			const auto screen = Engine(L).Screen();
			lua_pushnumber(L, std::trunc(x) + std::trunc(anchor_x * screen.width));
			lua_pushnumber(L, std::trunc(y) + std::trunc(anchor_y * screen.height));
			return 2;
		}

		static IEngine& World(lua_State* L)
		{
			RequireEvent(L, Event::WORLD, "world");
			return Engine(L);
		}

		// world:color(red, green, blue [, alpha])
		static int WorldColor(lua_State* L)
		{
			World(L).SetColor(CheckColor(L, 2));
			return 0;
		}

		// world:mode(name)
		static int WorldMode(lua_State* L)
		{
			static const char* const names[] = { "normal", "color", "add", "alpha", nullptr };
			World(L).SetRenderMode(static_cast<RenderMode>(luaL_checkoption(L, 2, nullptr, names)));
			return 0;
		}

		// world:line_width(width)
		static int WorldLineWidth(lua_State* L)
		{
			const double width = luaL_checknumber(L, 2);
			if (!(width > 0 && width <= 64))
				luaL_argerror(L, 2, "wrong width");
			World(L).SetLineWidth(static_cast<float>(width));
			return 0;
		}

		// world:line(from, to)
		static int WorldLine(lua_State* L)
		{
			const Vec3 vertices[] = { CheckVector(L, 2), CheckVector(L, 3) };
			World(L).DrawVertices(Primitive::LINES, vertices, 2);
			return 0;
		}

		// Accepts an array of vectors, or a buffer with 32-bit floats.
		static int DrawMany(lua_State* L, Primitive primitive, size_t group)
		{
			auto& engine = World(L);
			auto& vertices = Self(L).vertices;
			vertices.clear();

			size_t size;
			if (const auto buffer = lua_tobuffer(L, 2, &size)) {
				vertices.resize(size / sizeof(Vec3));
				if (!vertices.empty())
					std::memcpy(vertices.data(), buffer, vertices.size() * sizeof(Vec3));
			} else {
				luaL_checktype(L, 2, LUA_TTABLE);
				const int count = lua_objlen(L, 2);
				vertices.reserve(count);
				for (int i = 1; i <= count; ++i) {
					lua_rawgeti(L, 2, i);
					const auto v = lua_tovector(L, -1);
					if (!v)
						luaL_error(L, "value %d isn't a vector", i);
					vertices.push_back({ v[0], v[1], v[2] });
					lua_pop(L, 1);
				}
			}

			vertices.resize(vertices.size() / group * group);
			if (!vertices.empty())
				engine.DrawVertices(primitive, vertices.data(), vertices.size());
			return 0;
		}

		// world:lines({ from, to, from, to, ... }), much faster than separate lines.
		static int WorldLines(lua_State* L)
		{
			return DrawMany(L, Primitive::LINES, 2);
		}

		// world:triangles({ a, b, c, ... })
		static int WorldTriangles(lua_State* L)
		{
			return DrawMany(L, Primitive::TRIANGLES, 3);
		}

		static Vec3 Corner(const Vec3& a, const Vec3& b, int bits)
		{
			return { bits & 1 ? b.x : a.x, bits & 2 ? b.y : a.y, bits & 4 ? b.z : a.z };
		}

		// world:box(corner, other_corner)
		static int WorldBox(lua_State* L)
		{
			static const int corners[] = {
				0, 2, 3, 1, 0, 4, 6, 2, 0, 1, 5, 4, 7, 6, 4, 5, 7, 5, 1, 3, 7, 3, 2, 6,
			};
			const auto a = CheckVector(L, 2), b = CheckVector(L, 3);
			Vec3 vertices[std::size(corners)];
			for (size_t i = 0; i < std::size(corners); ++i)
				vertices[i] = Corner(a, b, corners[i]);
			World(L).DrawVertices(Primitive::QUADS, vertices, std::size(corners));
			return 0;
		}

		// world:wirebox(corner, other_corner)
		static int WorldWirebox(lua_State* L)
		{
			static const int corners[] = {
				0, 1, 1, 3, 3, 2, 2, 0, 4, 5, 5, 7, 7, 6, 6, 4, 0, 4, 1, 5, 2, 6, 3, 7,
			};
			const auto a = CheckVector(L, 2), b = CheckVector(L, 3);
			Vec3 vertices[std::size(corners)];
			for (size_t i = 0; i < std::size(corners); ++i)
				vertices[i] = Corner(a, b, corners[i]);
			World(L).DrawVertices(Primitive::LINES, vertices, std::size(corners));
			return 0;
		}

		// world:pyramid(base, width, height), upside down with a negative height.
		static int WorldPyramid(lua_State* L)
		{
			const auto base = CheckVector(L, 2);
			const float half = static_cast<float>(luaL_checknumber(L, 3) / 2);
			const float height = static_cast<float>(luaL_checknumber(L, 4));

			auto& engine = World(L);
			const Vec3 corners[] = {
				{ base.x + half, base.y + half, base.z },
				{ base.x + half, base.y - half, base.z },
				{ base.x - half, base.y - half, base.z },
				{ base.x - half, base.y + half, base.z },
			};
			const Vec3 top{ base.x, base.y, base.z + height };
			engine.DrawVertices(Primitive::QUADS, corners, 4);
			const Vec3 sides[] = {
				top, corners[0], corners[1], top, corners[1], corners[2],
				top, corners[2], corners[3], top, corners[3], corners[0],
			};
			engine.DrawVertices(Primitive::TRIANGLES, sides, std::size(sides));
			return 0;
		}

		// world:sphere(center, radius)
		static int WorldSphere(lua_State* L)
		{
			const auto center = CheckVector(L, 2);
			const double radius = luaL_checknumber(L, 3);

			constexpr int SEGMENTS = 24;
			const auto point = [&](int latitude, int longitude) -> Vec3 {
				const double a = (static_cast<double>(latitude) / SEGMENTS - 0.5) * M_PI;
				const double b = static_cast<double>(longitude) / SEGMENTS * 2 * M_PI;
				return {
					static_cast<float>(center.x + radius * std::cos(a) * std::cos(b)),
					static_cast<float>(center.y + radius * std::cos(a) * std::sin(b)),
					static_cast<float>(center.z + radius * std::sin(a)),
				};
			};

			auto& vertices = Self(L).vertices;
			vertices.clear();
			for (int i = 0; i < SEGMENTS; ++i)
				for (int j = 0; j < SEGMENTS; ++j) {
					vertices.push_back(point(i, j));
					vertices.push_back(point(i + 1, j));
					vertices.push_back(point(i + 1, j + 1));
					vertices.push_back(point(i, j + 1));
				}
			World(L).DrawVertices(Primitive::QUADS, vertices.data(), vertices.size());
			return 0;
		}

		// Memory.

		static int MemoryRead(lua_State* L)
		{
			const auto address = CheckAddress(L, 1);
			const auto size = CheckSize(L, 2, MAX_MEMORY_READ);
			const auto buffer = lua_newbuffer(L, size);
			if (size > 0 && !Engine(L).ReadMemory(address, buffer, size))
				return 0;
			return 1;
		}

		static int MemoryString(lua_State* L)
		{
			auto address = CheckAddress(L, 1);
			auto left = lua_isnoneornil(L, 2) ? 256 : CheckSize(L, 2, 65536);

			std::string text;
			while (left > 0) {
				// Don't cross into the next page before knowing that the string continues there.
				char chunk[64];
				const auto size = std::min({ left, sizeof(chunk), size_t(0x1000 - address % 0x1000) });
				if (!Engine(L).ReadMemory(address, chunk, size))
					return 0;
				const auto end = static_cast<const char*>(std::memchr(chunk, 0, size));
				text.append(chunk, end ? end - chunk : size);
				if (end)
					break;
				address += size;
				left -= size;
			}
			lua_pushlstring(L, text.data(), text.size());
			return 1;
		}

		static int MemoryModule(lua_State* L)
		{
			uintptr_t base;
			size_t size;
			if (!Engine(L).Module(CheckString(L, 1), base, size))
				return 0;
			lua_pushnumber(L, static_cast<double>(base));
			lua_pushnumber(L, static_cast<double>(size));
			return 2;
		}

		static int MemorySymbol(lua_State* L)
		{
			const auto address = Engine(L).Symbol(CheckString(L, 1), CheckString(L, 2));
			if (!address)
				return 0;
			lua_pushnumber(L, static_cast<double>(address));
			return 1;
		}

		static int MemoryFind(lua_State* L)
		{
			uintptr_t address;
			if (!FindPattern(Engine(L), CheckString(L, 1), CheckString(L, 2), address))
				luaL_argerror(L, 2, "patterns look like \"8B 44 ?? 04\" and can't start with ??");
			if (!address)
				return 0;
			lua_pushnumber(L, static_cast<double>(address));
			return 1;
		}

		static int MemoryWorldGraph(lua_State* L)
		{
			const auto address = Engine(L).WorldGraph();
			if (!address)
				return 0;
			lua_pushnumber(L, static_cast<double>(address));
			return 1;
		}

		static void Register(lua_State* L)
		{
			static const luaL_Reg cvar[] = {
				{ "bool", CVarBool },
				{ "number", CVarNumber },
				{ "int", CVarInt },
				{ "string", CVarString },
				{ "set", CVarSet },
				{ nullptr, nullptr },
			};
			lua_createtable(L, 0, 2);
			lua_createtable(L, 0, 5);
			luaL_register(L, nullptr, cvar);
			lua_setfield(L, -2, "__index");
			lua_pushstring(L, "cvar");
			lua_setfield(L, -2, "__type");
			lua_setreadonly(L, -1, true);
			lua_setuserdatametatable(L, TAG_CVAR);

			static const luaL_Reg entity[] = {
				{ "__index", EntityIndex },
				{ "__eq", EntityEqual },
				{ "__tostring", EntityToString },
				{ nullptr, nullptr },
			};
			lua_createtable(L, 0, 4);
			luaL_register(L, nullptr, entity);
			lua_pushstring(L, "entity");
			lua_setfield(L, -2, "__type");
			lua_setreadonly(L, -1, true);
			lua_setuserdatametatable(L, TAG_ENTITY);

			// Passed to the drawing events.
			static const luaL_Reg hud[] = {
				{ "text", HudText },
				{ "list", HudList },
				{ "text_width", HudTextWidth },
				{ "place", HudPlace },
				{ nullptr, nullptr },
			};
			lua_createtable(L, 0, 8);
			luaL_register(L, nullptr, hud);
			lua_setfield(L, LUA_REGISTRYINDEX, "hud");

			static const luaL_Reg world[] = {
				{ "color", WorldColor },
				{ "mode", WorldMode },
				{ "line_width", WorldLineWidth },
				{ "line", WorldLine },
				{ "lines", WorldLines },
				{ "triangles", WorldTriangles },
				{ "box", WorldBox },
				{ "wirebox", WorldWirebox },
				{ "pyramid", WorldPyramid },
				{ "sphere", WorldSphere },
				{ nullptr, nullptr },
			};
			lua_createtable(L, 0, 16);
			luaL_register(L, nullptr, world);
			lua_setreadonly(L, -1, true);
			lua_setfield(L, LUA_REGISTRYINDEX, "world");

			static const luaL_Reg memory[] = {
				{ "read", MemoryRead },
				{ "string", MemoryString },
				{ "module", MemoryModule },
				{ "symbol", MemorySymbol },
				{ "find", MemoryFind },
				{ "world_graph", MemoryWorldGraph },
				{ nullptr, nullptr },
			};
			static const luaL_Reg bxt[] = {
				{ "print", Print },
				{ "run", Run },
				{ "on", On },
				{ "command", AddCommand },
				{ "cvar", AddCVar },
				{ "getcvar", GetCVar },
				{ "append_text", AppendText },
				{ "date", Date },
				{ "build", Build },
				{ "time", Time },
				{ "map", Map },
				{ "timer", Timer },
				{ "player", Player },
				{ "view", View },
				{ "angle_vectors", AngleVectors },
				{ "entity", GetEntity },
				{ "entities", GetEntities },
				{ "entity_from_address", EntityFromAddress },
				{ "player_entity", PlayerEntity },
				{ "in_pvs", InPVS },
				{ "trace", Trace },
				{ "move", Move },
				{ "set_ground_entity", SetGroundEntity },
				{ "to_screen", ToScreen },
				{ "camera", SetCamera },
				{ nullptr, nullptr },
			};
			lua_createtable(L, 0, 32);
			luaL_register(L, nullptr, bxt);
			SetField(L, "api", static_cast<double>(API_VERSION));
			#ifdef _WIN32
			lua_pushstring(L, "windows");
			#else
			lua_pushstring(L, "linux");
			#endif
			lua_setfield(L, -2, "system");
			lua_pushstring(L, Self(L).info.name.c_str());
			lua_setfield(L, -2, "plugin");
			lua_createtable(L, 0, 8);
			luaL_register(L, nullptr, memory);
			lua_setreadonly(L, -1, true);
			lua_setfield(L, -2, "memory");
			lua_setglobal(L, "bxt");

			lua_pushcfunction(L, Print, "print");
			lua_setglobal(L, "print");
			lua_pushcfunction(L, Require, "require");
			lua_setglobal(L, "require");
			// The rest of the standard library can't reach outside of the script.
			lua_pushnil(L);
			lua_setglobal(L, "os");
		}

		static void PushHud(lua_State* L)
		{
			lua_getfield(L, LUA_REGISTRYINDEX, "hud");
			const auto screen = Engine(L).Screen();
			SetField(L, "width", static_cast<double>(screen.width));
			SetField(L, "height", static_cast<double>(screen.height));
			SetField(L, "line_height", static_cast<double>(screen.line_height));
		}
	};

	ScriptPlugin::ScriptPlugin(Manager& manager, Info info)
		: Plugin(manager, std::move(info))
	{
	}

	ScriptPlugin::~ScriptPlugin()
	{
		Engine().SetCamera(this, nullptr);
		if (L)
			lua_close(L);
	}

	void* ScriptPlugin::Allocate(void* self_, void* pointer, size_t old_size, size_t new_size)
	{
		auto& self = *static_cast<ScriptPlugin*>(self_);

		if (new_size == 0) {
			std::free(pointer);
			self.memory -= old_size;
			return nullptr;
		}

		if (new_size > old_size && self.memory + (new_size - old_size) > MEMORY_LIMIT)
			return nullptr;

		const auto result = std::realloc(pointer, new_size);
		if (result)
			self.memory += new_size - old_size;
		return result;
	}

	void ScriptPlugin::Interrupt(lua_State* L, int gc)
	{
		// It's also called during garbage collection, where errors aren't allowed.
		if (gc >= 0)
			return;

		auto& self = ScriptApi::Self(L);
		if (std::chrono::steady_clock::now() < self.deadline)
			return;

		luaL_error(L, "it ran for longer than %d ms", static_cast<int>(self.current_limit.count()));
	}

	bool ScriptPlugin::Call(int arguments, int results, std::chrono::milliseconds limit, std::string& error)
	{
		const DecimalPoint decimal_point;
		current_limit = limit;
		deadline = std::chrono::steady_clock::now() + limit;

		if (lua_pcall(thread, arguments, results, 0) == LUA_OK) {
			// A script can catch the time limit error with pcall and then finish.
			return true;
		}

		size_t length = 0;
		const auto message = lua_tolstring(thread, -1, &length);
		error = message ? std::string(message, length) : std::string("unknown error");
		lua_pop(thread, 1);
		return false;
	}

	bool ScriptPlugin::Compile(lua_State* L, const std::filesystem::path& path, const std::string& name)
	{
		std::string source;
		if (!ReadFile(path, source)) {
			lua_pushfstring(L, "couldn't read %s", name.c_str());
			return false;
		}
		// Windows Notepad can add a byte order mark.
		if (source.compare(0, 3, "\xEF\xBB\xBF") == 0)
			source.erase(0, 3);
		AddToHash(source);

		const DecimalPoint decimal_point;
		lua_CompileOptions options{};
		options.optimizationLevel = 1;
		options.debugLevel = 1;
		size_t size = 0;
		const std::unique_ptr<char, decltype(&std::free)> bytecode(
			luau_compile(source.data(), source.size(), &options, &size), &std::free);
		if (!bytecode) {
			lua_pushstring(L, "not enough memory");
			return false;
		}

		return luau_load(L, ("=" + name).c_str(), bytecode.get(), size, 0) == 0;
	}

	bool ScriptPlugin::Load(std::string& error)
	{
		try {
			return LoadUnprotected(error);
		} catch (const std::exception& e) {
			error = e.what();
			return false;
		}
	}

	bool ScriptPlugin::LoadUnprotected(std::string& error)
	{
		L = lua_newstate(Allocate, this);
		if (!L) {
			error = "not enough memory";
			return false;
		}

		const auto callbacks = lua_callbacks(L);
		callbacks->userdata = this;
		callbacks->interrupt = Interrupt;
		callbacks->useratom = FieldAtom;

		luaL_openlibs(L);
		ScriptApi::Register(L);
		luaL_sandbox(L);

		thread = lua_newthread(L); // Stays on the stack of the main state so that it's not collected.
		luaL_sandboxthread(thread);

		if (!Compile(thread, info.entry, info.entry.filename().u8string())) {
			error = lua_tostring(thread, -1);
			return false;
		}

		return Call(0, 0, LOAD_TIME_LIMIT, error);
	}

	bool ScriptPlugin::OnEvent(Event event, const char* text, std::string& error)
	{
		const auto& functions = handlers[static_cast<size_t>(event)];
		if (functions.empty())
			return true;

		current_event = event;
		bool ok = true;
		// Preparing the arguments can also run out of memory.
		try {
			for (const auto function : functions) {
				if (!CallEventHandler(function, event, text, error)) {
					ok = false;
					break;
				}
			}
		} catch (const std::exception& e) {
			error = e.what();
			ok = false;
		}
		current_event = Event::COUNT;
		return ok;
	}

	bool ScriptPlugin::CallEventHandler(int function, Event event, const char* text, std::string& error)
	{
		int arguments = 0;
		lua_getref(thread, function);
		switch (event) {
		case Event::HUD:
			ScriptApi::PushHud(thread);
			arguments = 1;
			break;
		case Event::WORLD:
			lua_getfield(thread, LUA_REGISTRYINDEX, "world");
			arguments = 1;
			break;
		case Event::MAP:
		case Event::TIMER:
			lua_pushstring(thread, text);
			arguments = 1;
			break;
		default:
			break;
		}
		return Call(arguments, 0, CALL_TIME_LIMIT, error);
	}

	bool ScriptPlugin::OnCommand(int handler, const std::vector<std::string>& args, std::string& error)
	{
		try {
			luaL_checkstack(thread, static_cast<int>(args.size()) + 1, "too many arguments");
			lua_getref(thread, commands[handler]);
			for (const auto& arg : args)
				lua_pushlstring(thread, arg.data(), arg.size());
			return Call(static_cast<int>(args.size()), 0, CALL_TIME_LIMIT, error);
		} catch (const std::exception& e) {
			error = e.what();
			return false;
		}
	}
}
// [Plugins] Added end.
