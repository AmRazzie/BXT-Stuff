// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
#include "../stdafx.hpp"

#include "../cvars.hpp"
#include "../modules.hpp"
#include "../hud_custom.hpp"
#include "../runtime_data.hpp"
#include "../sptlib-wrapper.hpp"
#include <SPTLib/MemUtils.hpp>

#include <GL/gl.h>

#ifndef _WIN32
#include <dlfcn.h>
#include <sys/uio.h>
#include <unistd.h>
#endif

#include "game_engine.hpp"
#include "manager.hpp"

namespace Plugins
{
	namespace
	{
		// The last slot of playermove_t::physents, which the game doesn't reach in practice.
		constexpr int LAST_PHYSENT = MAX_PHYSENTS - 1;

		// Not deleted on purpose. The destructors of static objects run when the game's libraries are already gone.
		GameEngine* engine = nullptr;
		Manager* manager = nullptr;


		Vec3 ToVec3(const float v[3])
		{
			return { v[0], v[1], v[2] };
		}

		// The folder with the BXT library.
		std::filesystem::path LibraryFolder()
		{
			#ifdef _WIN32
			HMODULE module = NULL;
			GetModuleHandleExW(
				GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				reinterpret_cast<LPCWSTR>(&LibraryFolder),
				&module);
			std::wstring path(32768, L'\0');
			path.resize(GetModuleFileNameW(module, &path[0], static_cast<DWORD>(path.size())));
			return std::filesystem::path(path).parent_path();
			#else
			Dl_info info{};
			dladdr(reinterpret_cast<void*>(&LibraryFolder), &info);
			std::error_code ec;
			return std::filesystem::absolute(info.dli_fname ? info.dli_fname : "", ec).parent_path();
			#endif
		}
	}

	// What the camera needs from the game.
	class CameraGame : public Camera::Game
	{
	public:
		cl_entity_t* ViewModel() override
		{
			const auto functions = ClientDLL::GetInstance().pEngfuncs;
			return functions ? functions->GetViewModel() : nullptr;
		}

		cl_entity_t* LocalPlayer() override
		{
			const auto functions = ClientDLL::GetInstance().pEngfuncs;
			return functions ? functions->GetLocalPlayer() : nullptr;
		}

		void AddVisibleEntity(int type, cl_entity_t* entity) override
		{
			if (const auto functions = ClientDLL::GetInstance().pEngfuncs)
				functions->CL_CreateVisibleEntity(type, entity);
		}

		bool LocalServer() override
		{
			const auto functions = ClientDLL::GetInstance().pEngfuncs;
			return HwDLL::GetInstance().IsActive() && functions && !functions->pDemoAPI->IsPlayingback();
		}

		bool VisibleSet(const Vec3& origin, unsigned char* player_set, std::vector<unsigned char>& out) override
		{
			const auto client = ClientDLL::GetInstance().pEngfuncs;
			const auto server = ServerDLL::GetInstance().pEngfuncs;
			const auto world = client ? client->GetEntityByIndex(0) : nullptr;
			if (!server || !world || !world->model || world->model->numleafs <= 0)
				return false;

			// One bit for each leaf, rounded up like in the engine.
			const size_t size = static_cast<size_t>((world->model->numleafs + 31) >> 3);
			// The engine has one buffer for this, which already has the player's set.
			const std::vector<unsigned char> saved(player_set, player_set + size);
			float point[] = { origin.x, origin.y, origin.z };
			const auto result = server->pfnSetFatPVS(point);
			if (result)
				out.assign(result, result + size);
			std::copy(saved.begin(), saved.end(), player_set);
			return result != nullptr;
		}

		int CountVisible(unsigned char* player_set) override
		{
			const auto& hw = HwDLL::GetInstance();
			const auto server = ServerDLL::GetInstance().pEngfuncs;
			edict_t* edicts;
			const int count = hw.GetEdicts(&edicts);
			int visible = 0;
			for (int i = 1; i < count; ++i) {
				const auto ent = edicts + i;
				if (hw.IsValidEdict(ent) && ent->v.modelindex && !(ent->v.effects & EF_NODRAW)
					&& server->pfnCheckVisibility(ent, player_set))
					++visible;
			}
			return visible;
		}

		void GetViewport(int viewport[4]) override
		{
			glGetIntegerv(GL_VIEWPORT, viewport);
		}

		void SetScissor(const int* rectangle) override
		{
			if (rectangle) {
				glEnable(GL_SCISSOR_TEST);
				glScissor(rectangle[0], rectangle[1], rectangle[2], rectangle[3]);
			} else {
				glDisable(GL_SCISSOR_TEST);
			}
		}

		void ClearToBlack() override
		{
			float color[4];
			glGetFloatv(GL_COLOR_CLEAR_VALUE, color);
			glClearColor(0, 0, 0, 1);
			glClear(GL_COLOR_BUFFER_BIT);
			glClearColor(color[0], color[1], color[2], color[3]);
		}
	};

	Camera& GetCamera()
	{
		// Not deleted, like the ones above.
		static const auto camera = new Camera(*new CameraGame());
		return *camera;
	}

	Manager& GetManager()
	{
		if (!manager) {
			engine = new GameEngine();
			manager = new Manager(*engine, LibraryFolder() / "bxt_plugins");
			manager->on_change = [](const Manager::Loaded& plugin, bool loaded) {
				RuntimeData::Add(RuntimeData::PluginStatus{ plugin.name, plugin.version, plugin.hash, loaded });
			};
		}
		return *manager;
	}

	void Dispatch(Event event, const char* text)
	{
		if (manager)
			manager->Dispatch(event, text);
	}

	bool AnyLoaded()
	{
		return manager && manager->AnyLoaded();
	}

	void Restore()
	{
		GetManager().Restore();
	}

	void OnEngineUnload()
	{
		if (!manager)
			return;
		manager->OnEngineUnload();
		engine->ForgetCVars();
	}

	void GameEngine::CommandHandler()
	{
		if (!manager)
			return;

		std::vector<std::string> args;
		const int count = HwDLL::CmdFuncs::Argc();
		for (int i = 0; i < count; ++i)
			args.emplace_back(HwDLL::CmdFuncs::Argv(i));
		manager->OnCommand(args);
	}

	void GameEngine::Print(const std::string& text)
	{
		const auto& hw = HwDLL::GetInstance();
		if (!hw.ORIG_Con_Printf)
			return;

		// The engine has a buffer of a limited size.
		constexpr size_t MAX_LENGTH = 1000;
		for (size_t i = 0; i < text.size(); i += MAX_LENGTH)
			hw.ORIG_Con_Printf("%s", text.substr(i, MAX_LENGTH).c_str());
	}

	void GameEngine::RunCommand(const std::string& text)
	{
		const auto& hw = HwDLL::GetInstance();
		const auto line = text + "\n";
		if (hw.ORIG_Cbuf_AddText)
			hw.ORIG_Cbuf_AddText(line.c_str());
		else if (hw.ORIG_Cbuf_InsertText)
			hw.ORIG_Cbuf_InsertText(line.c_str());
	}

	// BXT adds some of its variables only after the client or the server library is loaded.
	static bool TakenByBXT(const std::string& name)
	{
		return std::any_of(CVars::allCVars.begin(), CVars::allCVars.end(), [&](const CVarWrapper* cvar) {
			return cvar->GetPointer() && cvar->GetPointer()->name && Lower(cvar->GetPointer()->name) == Lower(name);
		});
	}

	CVar* GameEngine::RegisterCVar(const std::string& name, const std::string& default_value)
	{
		auto& hw = HwDLL::GetInstance();
		const auto it = cvars.find(Lower(name));
		if (it != cvars.end())
			return reinterpret_cast<CVar*>(it->second);

		if (!hw.ORIG_Cvar_FindVar || !hw.ORIG_Cvar_RegisterVariable || TakenByBXT(name) || hw.FindCVar(name.c_str()))
			return nullptr;
		if (hw.ORIG_Cmd_FindCmd && hw.ORIG_Cmd_FindCmd(name.c_str()))
			return nullptr;

		// The engine keeps the pointers until the game exits, so these are never freed.
		const auto permanent_name = new std::string(name);
		const auto permanent_value = new std::string(default_value);
		const auto cvar = new CVarWrapper(permanent_name->c_str(), permanent_value->c_str());
		hw.RegisterCVar(*cvar);
		cvars.emplace(Lower(name), cvar);
		return reinterpret_cast<CVar*>(cvar);
	}

	std::string GameEngine::CVarString(CVar* cvar)
	{
		return reinterpret_cast<CVarWrapper*>(cvar)->GetString();
	}

	float GameEngine::CVarFloat(CVar* cvar)
	{
		return reinterpret_cast<CVarWrapper*>(cvar)->GetFloat();
	}

	void GameEngine::CVarSet(CVar* cvar, const std::string& value)
	{
		HwDLL::GetInstance().SetCVarValue(*reinterpret_cast<CVarWrapper*>(cvar), value.c_str());
	}

	bool GameEngine::FindCVar(const std::string& name, std::string& value)
	{
		const auto cvar = HwDLL::GetInstance().FindCVar(name.c_str());
		if (!cvar)
			return false;
		value = cvar->string;
		return true;
	}

	void GameEngine::ForgetCVars()
	{
		cvars.clear();
	}

	bool GameEngine::RegisterCommand(const std::string& name)
	{
		auto& hw = HwDLL::GetInstance();
		if (!hw.ORIG_Cmd_AddMallocCommand)
			return false;
		if (TakenByBXT(name) || hw.FindCVar(name.c_str()) || (hw.ORIG_Cmd_FindCmd && hw.ORIG_Cmd_FindCmd(name.c_str())))
			return false;

		// The engine keeps the pointer to the name.
		const auto permanent_name = new std::string(name);
		HwDLL::CmdFuncs::AddCommand(permanent_name->c_str(), CommandHandler);
		return true;
	}

	int GameEngine::BuildNumber()
	{
		const auto& hw = HwDLL::GetInstance();
		return hw.ORIG_build_number ? hw.ORIG_build_number() : 0;
	}

	float GameEngine::Time()
	{
		const auto functions = ClientDLL::GetInstance().pEngfuncs;
		return functions ? functions->GetClientTime() : 0;
	}

	std::string GameEngine::MapName()
	{
		const auto functions = ClientDLL::GetInstance().pEngfuncs;
		const auto level = functions ? functions->pfnGetLevelName() : nullptr;
		// It's a path like maps/c1a0.bsp.
		return level ? std::filesystem::path(level).stem().string() : std::string();
	}

	double GameEngine::TimerSeconds(bool& running)
	{
		running = CustomHud::GetCountingTime();
		const auto time = CustomHud::GetTime();
		return time.hours * 3600.0 + time.minutes * 60.0 + time.seconds + time.milliseconds / 1000.0;
	}

	PlayerInfo GameEngine::Player()
	{
		CustomHud::playerinfo player;
		const bool accurate = CustomHud::GetPlayerInfo(player);
		return {
			ToVec3(player.origin),
			ToVec3(player.velocity),
			ToVec3(player.viewangles),
			player.health,
			player.armorvalue,
			player.waterlevel,
			accurate,
		};
	}

	void GameEngine::View(Vec3& origin, Vec3& angles)
	{
		const auto& cl = ClientDLL::GetInstance();
		origin = ToVec3(cl.last_vieworg);
		angles = ToVec3(cl.last_viewangles);
	}

	bool GameEngine::ServerActive()
	{
		const auto& hw = HwDLL::GetInstance();
		// The first member of server_t is active.
		return hw.psv && *static_cast<const int*>(hw.psv) && hw.ppGlobals
			&& hw.GetPlayerEdict() && ServerDLL::GetInstance().pEngfuncs;
	}

	edict_t* GameEngine::Edict(int index)
	{
		const auto& hw = HwDLL::GetInstance();
		edict_t* edicts;
		const int count = hw.GetEdicts(&edicts);
		if (index < 0 || index >= count || !hw.IsValidEdict(edicts + index))
			return nullptr;
		return edicts + index;
	}

	int GameEngine::IndexOf(const edict_t* edict)
	{
		edict_t* edicts;
		const int count = HwDLL::GetInstance().GetEdicts(&edicts);
		return edict && edict >= edicts && edict < edicts + count ? static_cast<int>(edict - edicts) : -1;
	}

	int GameEngine::PlayerEntity()
	{
		return IndexOf(HwDLL::GetInstance().GetPlayerEdict());
	}

	bool GameEngine::EntityValid(int index)
	{
		return Edict(index) != nullptr;
	}

	int GameEngine::EntitySerial(int index)
	{
		return Edict(index)->serialnumber;
	}

	void GameEngine::FindEntities(const EntityFilter& filter, std::vector<int>& out)
	{
		const auto& hw = HwDLL::GetInstance();
		const bool prefix = !filter.classname.empty() && filter.classname.back() == '*';
		const auto length = filter.classname.size() - prefix;

		edict_t* edicts;
		const int count = hw.GetEdicts(&edicts);
		for (int i = std::max(filter.min, 0); i < count && i <= filter.max; ++i) {
			const auto ent = edicts + i;
			if (!hw.IsValidEdict(ent))
				continue;
			if (filter.movetype != -1 && ent->v.movetype != filter.movetype)
				continue;
			if (filter.solid != -1 && ent->v.solid != filter.solid)
				continue;
			if (filter.not_solid != -1 && ent->v.solid == filter.not_solid)
				continue;
			if (filter.rotating && ent->v.avelocity[0] == 0 && ent->v.avelocity[1] == 0 && ent->v.avelocity[2] == 0)
				continue;
			if (!filter.classname.empty()) {
				const auto classname = hw.GetString(ent->v.classname);
				if (prefix ? std::strncmp(classname, filter.classname.c_str(), length) : filter.classname != classname)
					continue;
			}
			out.push_back(i);
		}
	}

	FieldValue GameEngine::EntityField(int index, Field field)
	{
		const auto ent = Edict(index);
		FieldValue value;

		const auto string = [&](string_t s) {
			if (s) {
				value.type = FieldType::STRING;
				value.string = HwDLL::GetInstance().GetString(s);
			}
		};
		const auto number = [&](double n) {
			value.type = FieldType::NUMBER;
			value.number = n;
		};
		const auto vector = [&](const float* v) {
			value.type = FieldType::VECTOR;
			value.vector = ToVec3(v);
		};
		const auto entity = [&](const edict_t* e) {
			value.entity = IndexOf(e);
			if (value.entity != -1)
				value.type = FieldType::ENTITY;
		};
		const auto address = [&](const void* p) {
			if (p) {
				value.type = FieldType::ADDRESS;
				value.address = reinterpret_cast<uintptr_t>(p);
			}
		};

		#define F(convert, name) case Field::name: convert(ent->v.name); break;
		switch (field) {
		F(string, classname) F(string, targetname) F(string, target) F(string, globalname) F(string, model)
		F(string, netname) F(string, message) F(string, noise)
		F(vector, origin) F(vector, oldorigin) F(vector, velocity) F(vector, basevelocity) F(vector, movedir)
		F(vector, angles) F(vector, avelocity) F(vector, punchangle) F(vector, v_angle)
		F(vector, absmin) F(vector, absmax) F(vector, mins) F(vector, maxs) F(vector, size)
		F(vector, view_ofs) F(vector, rendercolor)
		F(number, movetype) F(number, solid) F(number, skin) F(number, body) F(number, effects)
		F(number, gravity) F(number, friction) F(number, light_level) F(number, sequence) F(number, gaitsequence)
		F(number, frame) F(number, animtime) F(number, framerate) F(number, scale) F(number, rendermode)
		F(number, renderamt) F(number, renderfx) F(number, health) F(number, frags) F(number, weapons)
		F(number, takedamage) F(number, deadflag) F(number, button) F(number, impulse) F(number, spawnflags)
		F(number, flags) F(number, colormap) F(number, team) F(number, max_health) F(number, armortype)
		F(number, armorvalue) F(number, waterlevel) F(number, watertype) F(number, speed)
		F(number, air_finished) F(number, pain_finished) F(number, dmg_take) F(number, dmg_save) F(number, dmg)
		F(number, dmgtime) F(number, nextthink) F(number, ltime) F(number, ideal_yaw) F(number, yaw_speed)
		F(number, teleport_time)
		F(entity, chain) F(entity, dmg_inflictor) F(entity, enemy) F(entity, aiment) F(entity, owner)
		F(entity, groundentity)
		#ifndef HLSDK10_BUILD
		F(vector, endpos) F(vector, startpos) F(number, maxspeed) F(number, fov) F(number, oldbuttons)
		F(number, bInDuck) F(number, flDuckTime)
		F(number, iuser1) F(number, iuser2) F(number, iuser3) F(number, iuser4)
		F(number, fuser1) F(number, fuser2) F(number, fuser3) F(number, fuser4)
		F(vector, vuser1) F(vector, vuser2) F(vector, vuser3) F(vector, vuser4)
		#endif
		case Field::private_data: address(ent->pvPrivateData); break;
		case Field::entvars: address(&ent->v); break;
		default: break; // Doesn't exist in this version of the game.
		}
		#undef F

		return value;
	}

	bool GameEngine::PlayerInPVS(int index)
	{
		// The game uses pfnFindClientInPVS, but calling it changes what the monsters get from it.
		// This only reads, and checks the same point: the eyes of the entity from the point of view of the player.
		const auto functions = ClientDLL::GetInstance().pEngfuncs;
		if (!functions)
			return false;

		const auto ent = Edict(index);
		Vector eyes = ent->v.origin + ent->v.view_ofs;
		return functions->pTriAPI->BoxInPVS(eyes, eyes);
	}

	int GameEngine::EntityFromAddress(uintptr_t address)
	{
		const auto& hw = HwDLL::GetInstance();
		const auto pointer = reinterpret_cast<const void*>(address);
		edict_t* edicts;
		const int count = hw.GetEdicts(&edicts);
		for (int i = 0; pointer && i < count; ++i)
			if (hw.IsValidEdict(edicts + i) && (edicts[i].pvPrivateData == pointer || &edicts[i].v == pointer))
				return i;
		return -1;
	}

	TraceInfo GameEngine::Trace(const Vec3& start, const Vec3& end, const TraceOptions& options)
	{
		const auto functions = ServerDLL::GetInstance().pEngfuncs;
		const auto ignore = options.ignore == -1 ? HwDLL::GetInstance().GetPlayerEdict() : Edict(options.ignore);
		const float from[] = { start.x, start.y, start.z };
		const float to[] = { end.x, end.y, end.z };

		TraceResult tr{};
		if (options.entity != -1)
			functions->pfnTraceMonsterHull(Edict(options.entity), from, to, options.ignore_monsters, ignore, &tr);
		else if (options.hull != 0)
			functions->pfnTraceHull(from, to, options.ignore_monsters, options.hull, ignore, &tr);
		else
			functions->pfnTraceLine(from, to, options.ignore_monsters, ignore, &tr);

		return {
			tr.fAllSolid != 0,
			tr.fStartSolid != 0,
			tr.fInOpen != 0,
			tr.fInWater != 0,
			tr.flFraction,
			ToVec3(tr.vecEndPos),
			tr.flPlaneDist,
			ToVec3(tr.vecPlaneNormal),
			IndexOf(tr.pHit),
			tr.iHitgroup,
		};
	}

	playermove_t* GameEngine::PlayerMove()
	{
		const auto ppmove = ServerDLL::GetInstance().ppmove;
		return ppmove ? static_cast<playermove_t*>(*ppmove) : nullptr;
	}

	bool GameEngine::Move(MoveInfo& out)
	{
		const auto pmove = PlayerMove();
		if (!pmove)
			return false;

		out.on_ground = pmove->onground;
		out.count = pmove->numphysent;
		for (int i = 0; i < MAX_PHYSENTS && (i < pmove->numphysent || pmove->physents[i].info > 0); ++i) {
			const auto& physent = pmove->physents[i];
			out.physents.push_back({
				std::string(physent.name, strnlen(physent.name, sizeof(physent.name))),
				physent.info,
				i < pmove->numphysent,
			});
		}
		return true;
	}

	bool GameEngine::SetGroundEntity(int index)
	{
		const auto pmove = PlayerMove();
		if (!pmove)
			return false;

		pmove->physents[LAST_PHYSENT].info = index;
		pmove->onground = LAST_PHYSENT;
		return true;
	}

	ScreenInfo GameEngine::Screen()
	{
		const auto& screen = CustomHud::GetScreenInfo();
		return { screen.iWidth, screen.iHeight, screen.iCharHeight };
	}

	int GameEngine::DrawString(int x, int y, const char* text, const Color* color)
	{
		return CustomHud::DrawPluginString(x, y, text, color ? &color->r : nullptr);
	}

	int GameEngine::StringWidth(const char* text)
	{
		int width = 0, height = 0;
		ClientDLL::GetInstance().pEngfuncs->pfnDrawConsoleStringLen(text, &width, &height);
		return width;
	}

	bool GameEngine::WorldToScreen(const Vec3& point, int& x, int& y)
	{
		const auto functions = ClientDLL::GetInstance().pEngfuncs;
		float world[] = { point.x, point.y, point.z };
		float screen[3] = {};
		if (functions->pTriAPI->WorldToScreen(world, screen))
			return false; // Behind the camera.

		const auto size = Screen();
		x = static_cast<int>((1 + screen[0]) * 0.5f * size.width);
		y = static_cast<int>((1 - screen[1]) * 0.5f * size.height);
		return true;
	}

	void GameEngine::SetRenderMode(RenderMode mode)
	{
		static const int modes[] = { kRenderNormal, kRenderTransColor, kRenderTransAdd, kRenderTransAlpha };
		ClientDLL::GetInstance().pEngfuncs->pTriAPI->RenderMode(modes[static_cast<int>(mode)]);
	}

	void GameEngine::SetColor(const Color& color)
	{
		ClientDLL::GetInstance().pEngfuncs->pTriAPI->Color4f(color.r, color.g, color.b, color.a);
	}

	void GameEngine::SetLineWidth(float width)
	{
		glLineWidth(width);
	}

	void GameEngine::DrawVertices(Primitive primitive, const Vec3* vertices, size_t count)
	{
		static const int primitives[] = { TRI_TRIANGLES, TRI_QUADS, TRI_LINES };
		const auto api = ClientDLL::GetInstance().pEngfuncs->pTriAPI;
		api->Begin(primitives[static_cast<int>(primitive)]);
		for (size_t i = 0; i < count; ++i)
			api->Vertex3f(vertices[i].x, vertices[i].y, vertices[i].z);
		api->End();
	}

	bool GameEngine::SetCamera(const void* owner, const CameraView* view)
	{
		return GetCamera().Set(owner, view);
	}

	bool GameEngine::ReadMemory(uintptr_t address, void* out, size_t size)
	{
		#ifdef _WIN32
		SIZE_T read = 0;
		return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address), out, size, &read)
			&& read == size;
		#else
		iovec local{ out, size };
		iovec remote{ reinterpret_cast<void*>(address), size };
		return process_vm_readv(getpid(), &local, 1, &remote, 1, 0) == static_cast<ssize_t>(size);
		#endif
	}

	static IHookableModule* FindModule(const std::string& name)
	{
		if (name == "engine")
			return &HwDLL::GetInstance();
		if (name == "client")
			return &ClientDLL::GetInstance();
		if (name == "server")
			return &ServerDLL::GetInstance();
		return nullptr;
	}

	bool GameEngine::Module(const std::string& name, uintptr_t& base, size_t& size)
	{
		void* address = nullptr;
		size = 0;
		if (const auto module = FindModule(name)) {
			address = module->GetBase();
			size = module->GetLength();
		} else {
			void* handle = nullptr;
			if (!MemUtils::GetModuleInfo(Convert(name), &handle, &address, &size))
				return false;
		}
		base = reinterpret_cast<uintptr_t>(address);
		return address != nullptr;
	}

	uintptr_t GameEngine::Symbol(const std::string& module_name, const std::string& name)
	{
		void* handle = nullptr;
		if (const auto module = FindModule(module_name)) {
			handle = module->GetHandle();
		} else {
			void* base = nullptr;
			size_t size = 0;
			if (!MemUtils::GetModuleInfo(Convert(module_name), &handle, &base, &size))
				return 0;
		}
		return handle ? reinterpret_cast<uintptr_t>(MemUtils::GetSymbolAddress(handle, name.c_str())) : 0;
	}

	uintptr_t GameEngine::WorldGraph()
	{
		return reinterpret_cast<uintptr_t>(ServerDLL::GetInstance().WorldGraph);
	}

	void* GameEngine::Interface(const char* name_)
	{
		const std::string name(name_);
		const auto& hw = HwDLL::GetInstance();
		if (name == "enginefuncs")
			return ServerDLL::GetInstance().pEngfuncs;
		if (name == "cl_enginefuncs")
			return ClientDLL::GetInstance().pEngfuncs;
		if (name == "globals")
			return hw.ppGlobals;
		if (name == "world_graph")
			return ServerDLL::GetInstance().WorldGraph;

		if (!ServerActive())
			return nullptr;
		if (name == "edicts") {
			edict_t* edicts;
			hw.GetEdicts(&edicts);
			return edicts;
		}
		if (name == "player")
			return hw.GetPlayerEdict();
		if (name == "playermove")
			return PlayerMove();
		return nullptr;
	}

	bool GameEngine::Hook(void** target, void* detour)
	{
		// Does nothing on Linux, where BXT itself doesn't have hooks of this kind.
		const auto original = *target;
		const std::pair<void**, void*> pair[] = { { target, detour } };
		MemUtils::detail::Intercept(L"plugin", 1, pair);
		return *target != original;
	}

	void GameEngine::Unhook(void** target)
	{
		void** const functions[] = { target };
		MemUtils::detail::RemoveInterception(L"plugin", 1, functions);
	}
}
// [Plugins] Added end.
