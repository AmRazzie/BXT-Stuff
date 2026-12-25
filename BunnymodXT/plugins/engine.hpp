// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Everything plugins need from the game. The plugin code only talks to the game through this
// interface, so it can be built and tested without the game (see tests/plugins).

namespace Plugins
{
	struct Vec3
	{
		float x, y, z;
	};

	struct Color
	{
		// From 0 to 1.
		float r, g, b, a;
	};

	struct PlayerInfo
	{
		Vec3 origin;
		Vec3 velocity;
		Vec3 viewangles;
		float health;
		float armor;
		int waterlevel;
		// False if the values come from the client prediction, for example in demos or on other servers.
		bool accurate;
	};

	struct ScreenInfo
	{
		int width, height, line_height;
	};

	enum class FieldType
	{
		NONE, // No such value, for example an owner which isn't set.
		STRING,
		NUMBER,
		VECTOR,
		ENTITY,
		ADDRESS,
	};

	struct FieldValue
	{
		FieldType type = FieldType::NONE;
		const char* string = nullptr;
		double number = 0;
		Vec3 vector = {};
		int entity = 0;
		uintptr_t address = 0;
	};

	#define BXT_PLUGIN_ENTITY_FIELDS(X) \
		X(classname) X(targetname) X(target) X(globalname) X(model) X(netname) X(message) X(noise) \
		X(origin) X(oldorigin) X(velocity) X(basevelocity) X(movedir) X(angles) X(avelocity) X(punchangle) \
		X(v_angle) X(absmin) X(absmax) X(mins) X(maxs) X(size) X(view_ofs) X(rendercolor) \
		X(endpos) X(startpos) \
		X(movetype) X(solid) X(skin) X(body) X(effects) X(gravity) X(friction) X(light_level) \
		X(sequence) X(gaitsequence) X(frame) X(animtime) X(framerate) X(scale) \
		X(rendermode) X(renderamt) X(renderfx) X(health) X(frags) X(weapons) X(takedamage) X(deadflag) \
		X(button) X(impulse) X(spawnflags) X(flags) X(colormap) X(team) X(max_health) \
		X(armortype) X(armorvalue) X(waterlevel) X(watertype) X(speed) X(air_finished) X(pain_finished) \
		X(dmg_take) X(dmg_save) X(dmg) X(dmgtime) X(nextthink) X(ltime) X(maxspeed) X(fov) \
		X(ideal_yaw) X(yaw_speed) X(teleport_time) X(oldbuttons) X(bInDuck) X(flDuckTime) \
		X(iuser1) X(iuser2) X(iuser3) X(iuser4) X(fuser1) X(fuser2) X(fuser3) X(fuser4) \
		X(vuser1) X(vuser2) X(vuser3) X(vuser4) \
		X(chain) X(dmg_inflictor) X(enemy) X(aiment) X(owner) X(groundentity) \
		X(private_data) X(entvars)

	enum class Field : int16_t
	{
		#define X(name) name,
		BXT_PLUGIN_ENTITY_FIELDS(X)
		#undef X
		COUNT
	};

	// Checked natively because walking all entities from a script every frame is slow.
	struct EntityFilter
	{
		std::string classname; // Empty for any. A trailing * matches a prefix.
		int min = 0;
		int max = INT32_MAX;
		int movetype = -1;
		int solid = -1;
		int not_solid = -1;
		bool rotating = false; // Only entities with non-zero avelocity.
	};

	struct TraceOptions
	{
		int hull = 0; // 0 point, 1 standing, 2 large monster, 3 ducking.
		int entity = -1; // Trace with the hull of this entity instead of the one above.
		bool ignore_monsters = false;
		int ignore = -1; // -1 for the player.
	};

	struct TraceInfo
	{
		bool all_solid, start_solid, in_open, in_water;
		float fraction;
		Vec3 end;
		float plane_distance;
		Vec3 normal;
		int entity; // -1 if nothing was hit.
		int hitgroup;
	};

	struct PhysEnt
	{
		std::string name;
		int entity;
		bool active; // Whether it's within the current move's list, the rest are left from the earlier moves.
	};

	struct MoveInfo
	{
		int on_ground;
		int count;
		std::vector<PhysEnt> physents;
	};

	enum class RenderMode
	{
		NORMAL,
		COLOR,
		ADD,
		ALPHA,
	};

	enum class Primitive
	{
		TRIANGLES,
		QUADS,
		LINES,
	};

	// A second view of the level in a part of the screen.
	struct CameraView
	{
		Vec3 origin = {}, angles = {};
		int x = 0, y = 0, width = 0, height = 0; // On the HUD, from the top left corner.
		float fov = 90; // Horizontal.
		bool player = true; // Whether it shows the player.
		bool far_entities = true; // Whether it shows entities that the player's position can't see.
		bool far_effects = true; // The same for effects, such as explosions and smoke.
	};

	class CVar;

	class IEngine
	{
	public:
		virtual ~IEngine() = default;

		virtual void Print(const std::string& text) = 0;
		virtual void RunCommand(const std::string& text) = 0;

		// Returns nullptr if the name is taken by a variable that doesn't come from a plugin.
		// Variables live until the game exits, so asking for the same name again returns the same one.
		virtual CVar* RegisterCVar(const std::string& name, const std::string& default_value) = 0;
		virtual std::string CVarString(CVar* cvar) = 0;
		virtual float CVarFloat(CVar* cvar) = 0;
		virtual void CVarSet(CVar* cvar, const std::string& value) = 0;
		// Reads any variable of the game. Returns false if there isn't one.
		virtual bool FindCVar(const std::string& name, std::string& value) = 0;

		// The game doesn't let commands be removed. When the command runs, the engine calls
		// Manager::OnCommand(). Returns false if the name is taken by a command that doesn't come from a plugin.
		virtual bool RegisterCommand(const std::string& name) = 0;

		// For example 6153, or 0 if it's not known.
		virtual int BuildNumber() = 0;
		virtual float Time() = 0;
		virtual std::string MapName() = 0;
		virtual double TimerSeconds(bool& running) = 0;

		virtual PlayerInfo Player() = 0;
		virtual void View(Vec3& origin, Vec3& angles) = 0;

		// The rest of the entity functions can only be called when this is true.
		virtual bool ServerActive() = 0;
		virtual int PlayerEntity() = 0;
		virtual bool EntityValid(int index) = 0;
		virtual int EntitySerial(int index) = 0;
		virtual void FindEntities(const EntityFilter& filter, std::vector<int>& out) = 0;
		virtual FieldValue EntityField(int index, Field field) = 0;
		virtual bool PlayerInPVS(int index) = 0;
		// From an address of the entity's entvars or private data. Returns -1 if there's none.
		virtual int EntityFromAddress(uintptr_t address) = 0;
		virtual TraceInfo Trace(const Vec3& start, const Vec3& end, const TraceOptions& options) = 0;
		virtual bool Move(MoveInfo& out) = 0;
		virtual bool SetGroundEntity(int index) = 0;

		virtual ScreenInfo Screen() = 0;
		// Returns the x coordinate where the text ends.
		virtual int DrawString(int x, int y, const char* text, const Color* color) = 0;
		virtual int StringWidth(const char* text) = 0;
		virtual bool WorldToScreen(const Vec3& point, int& x, int& y) = 0;
		virtual void SetRenderMode(RenderMode mode) = 0;
		virtual void SetColor(const Color& color) = 0;
		virtual void SetLineWidth(float width) = 0;
		virtual void DrawVertices(Primitive primitive, const Vec3* vertices, size_t count) = 0;

		// There's one camera for all plugins. nullptr removes it. Returns false if another plugin has it.
		virtual bool SetCamera(const void* owner, const CameraView* view) = 0;

		// Returns false instead of crashing if the memory can't be read.
		virtual bool ReadMemory(uintptr_t address, void* out, size_t size) = 0;
		// Accepts "engine", "client", "server" or a file name.
		virtual bool Module(const std::string& name, uintptr_t& base, size_t& size) = 0;
		virtual uintptr_t Symbol(const std::string& module, const std::string& name) = 0;
		virtual uintptr_t WorldGraph() = 0;

		// For native plugins.
		virtual void* Interface(const char* name) = 0;
		virtual bool Hook(void** target, void* detour) = 0;
		virtual void Unhook(void** target) = 0;
	};
}
// [Plugins] Added end.
