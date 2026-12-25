// [Plugins] Added start: tests for the plugin system. They run the real plugin code with a fake game.

#include "../../BunnymodXT/stdafx.hpp"

#include <clocale>
#include <filesystem>
#include <iostream>
#include <map>
#include <set>
#include <thread>

#include "../../BunnymodXT/plugins/camera.hpp"
#include "../../BunnymodXT/plugins/engine.hpp"
#include "../../BunnymodXT/plugins/manager.hpp"

using namespace Plugins;
namespace fs = std::filesystem;

static int failures = 0;
static int checks = 0;

#define CHECK(condition) \
	do { \
		++checks; \
		if (!(condition)) { \
			++failures; \
			std::cout << "FAILED line " << __LINE__ << ": " << #condition << "\n"; \
		} \
	} while (0)

struct FakeEntity
{
	bool valid = true;
	int serial = 1;
	std::map<Field, FieldValue> fields;

	FakeEntity& Set(Field field, const char* value)
	{
		fields[field].type = FieldType::STRING;
		fields[field].string = value;
		return *this;
	}
	FakeEntity& Set(Field field, double value)
	{
		fields[field].type = FieldType::NUMBER;
		fields[field].number = value;
		return *this;
	}
	FakeEntity& Set(Field field, Vec3 value)
	{
		fields[field].type = FieldType::VECTOR;
		fields[field].vector = value;
		return *this;
	}
	FakeEntity& SetAddress(Field field, uintptr_t value)
	{
		fields[field].type = FieldType::ADDRESS;
		fields[field].address = value;
		return *this;
	}
	FakeEntity& SetEntity(Field field, int value)
	{
		fields[field].type = FieldType::ENTITY;
		fields[field].entity = value;
		return *this;
	}
};

struct FakeEngine : IEngine
{
	struct Text
	{
		int x, y;
		std::string text;
	};
	struct Drawn
	{
		Primitive primitive;
		RenderMode mode;
		Color color;
		std::vector<Vec3> vertices;
	};

	std::string console;
	std::vector<std::string> commands_run;
	std::map<std::string, std::string> cvars; // With the values.
	std::map<std::string, std::string> game_cvars = { { "sv_cheats", "0" }, { "bxt_game_taken", "1" } };
	std::set<std::string> commands;
	std::vector<FakeEntity> entities;
	bool active = true;
	PlayerInfo player{};
	Vec3 view_angles{};
	TraceInfo trace{};
	Vec3 trace_start{}, trace_end{};
	TraceOptions trace_options;
	MoveInfo move{};
	int ground_entity = -1;
	std::vector<Text> texts;
	std::vector<Drawn> drawn;
	RenderMode mode = RenderMode::NORMAL;
	Color color{};

	void Print(const std::string& text) override { console += text; }
	void RunCommand(const std::string& text) override { commands_run.push_back(text); }

	CVar* RegisterCVar(const std::string& name, const std::string& value) override
	{
		if (game_cvars.count(name))
			return nullptr;
		return reinterpret_cast<CVar*>(&*cvars.emplace(name, value).first);
	}
	static std::string& Value(CVar* cvar)
	{
		return reinterpret_cast<std::pair<const std::string, std::string>*>(cvar)->second;
	}
	std::string CVarString(CVar* cvar) override { return Value(cvar); }
	float CVarFloat(CVar* cvar) override { return static_cast<float>(std::atof(Value(cvar).c_str())); }
	void CVarSet(CVar* cvar, const std::string& value) override { Value(cvar) = value; }
	bool FindCVar(const std::string& name, std::string& value) override
	{
		if (!game_cvars.count(name))
			return false;
		value = game_cvars[name];
		return true;
	}
	bool RegisterCommand(const std::string& name) override { return commands.insert(name).second; }

	int BuildNumber() override { return 6153; }
	float time = 12.5f;
	float Time() override { return time; }
	std::string map = "c1a0";
	std::string MapName() override { return map; }
	double TimerSeconds(bool& running) override { running = true; return 61.5; }
	PlayerInfo Player() override { return player; }
	void View(Vec3& origin, Vec3& angles) override { origin = { 1, 2, 3 }; angles = view_angles; }

	bool ServerActive() override { return active; }
	int PlayerEntity() override { return 1; }
	bool EntityValid(int i) override { return i >= 0 && i < static_cast<int>(entities.size()) && entities[i].valid; }
	int EntitySerial(int i) override { return entities[i].serial; }
	FieldValue EntityField(int i, Field field) override { return entities[i].fields[field]; }
	void FindEntities(const EntityFilter& filter, std::vector<int>& out) override
	{
		for (int i = filter.min; i < static_cast<int>(entities.size()) && i <= filter.max; ++i) {
			if (!entities[i].valid)
				continue;
			auto& fields = entities[i].fields;
			const auto& avel = fields[Field::avelocity].vector;
			if (filter.rotating && avel.x == 0 && avel.y == 0 && avel.z == 0)
				continue;
			if (filter.movetype != -1 && fields[Field::movetype].number != filter.movetype)
				continue;
			if (filter.not_solid != -1 && fields[Field::solid].number == filter.not_solid)
				continue;
			const auto value = fields[Field::classname].string;
			const std::string classname = value ? value : "";
			if (!filter.classname.empty() && filter.classname.back() == '*') {
				if (classname.compare(0, filter.classname.size() - 1, filter.classname, 0, filter.classname.size() - 1))
					continue;
			} else if (!filter.classname.empty() && filter.classname != classname) {
				continue;
			}
			out.push_back(i);
		}
	}
	bool PlayerInPVS(int) override { return true; }
	int EntityFromAddress(uintptr_t address) override
	{
		for (size_t i = 0; i < entities.size(); ++i)
			for (const auto field : { Field::private_data, Field::entvars })
				if (address && entities[i].fields[field].address == address)
					return static_cast<int>(i);
		return -1;
	}
	TraceInfo Trace(const Vec3& start, const Vec3& end, const TraceOptions& options) override
	{
		trace_start = start;
		trace_end = end;
		trace_options = options;
		return trace;
	}
	bool Move(MoveInfo& out) override { out = move; return true; }
	bool SetGroundEntity(int index) override { ground_entity = index; return true; }

	ScreenInfo Screen() override { return { 640, 480, 10 }; }
	int DrawString(int x, int y, const char* text, const Color*) override
	{
		texts.push_back({ x, y, text });
		return x + StringWidth(text);
	}
	int StringWidth(const char* text) override { return static_cast<int>(std::strlen(text)) * 5; }
	bool WorldToScreen(const Vec3& point, int& x, int& y) override
	{
		x = static_cast<int>(point.x);
		y = static_cast<int>(point.y);
		return point.z >= 0;
	}
	void SetRenderMode(RenderMode value) override { mode = value; }
	void SetColor(const Color& value) override { color = value; }
	void SetLineWidth(float) override {}
	void DrawVertices(Primitive primitive, const Vec3* vertices, size_t count) override
	{
		drawn.push_back({ primitive, mode, color, { vertices, vertices + count } });
	}

	const void* camera_owner = nullptr;
	CameraView camera;
	bool SetCamera(const void* owner, const CameraView* view) override
	{
		if (camera_owner && camera_owner != owner)
			return false;
		camera_owner = view ? owner : nullptr;
		if (view)
			camera = *view;
		return true;
	}

	bool ReadMemory(uintptr_t address, void* out, size_t size) override
	{
		if (address < memory || address - memory > memory_size || size > memory_size - (address - memory))
			return false;
		std::memcpy(out, reinterpret_cast<const void*>(address), size);
		return true;
	}
	bool Module(const std::string& name, uintptr_t& base, size_t& size) override
	{
		base = memory;
		size = memory_size;
		return name == "server";
	}
	uintptr_t Symbol(const std::string&, const std::string&) override { return 0; }
	uintptr_t WorldGraph() override { return world_graph; }
	void* Interface(const char*) override { return nullptr; }
	bool Hook(void**, void*) override { return false; }
	void Unhook(void**) override {}

	uintptr_t memory = 0;
	size_t memory_size = 0;
	uintptr_t world_graph = 0;

	bool Has(const std::string& text) const { return console.find(text) != std::string::npos; }
	bool Drew(const std::string& text) const
	{
		return std::any_of(texts.begin(), texts.end(), [&](const Text& t) { return t.text == text; });
	}
};

// A plugin folder which is removed after the test.
struct Game
{
	FakeEngine engine;
	fs::path folder;
	std::unique_ptr<Manager> manager;

	Game()
	{
		static int number = 0;
		folder = fs::temp_directory_path()
			/ ("bxt-plugin-tests-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" + std::to_string(number++));
		fs::create_directories(folder);
		manager = std::make_unique<Manager>(engine, folder);
	}
	~Game()
	{
		manager.reset();
		std::error_code ec;
		fs::remove_all(folder, ec);
	}

	void Write(const std::string& path, const std::string& contents)
	{
		fs::create_directories((folder / path).parent_path());
		std::ofstream(folder / path, std::ios::binary) << contents;
	}
	void Copy(const std::string& plugin)
	{
		fs::copy(fs::path(PLUGINS_FOLDER) / plugin, folder / plugin, fs::copy_options::recursive);
	}
	// Loads a script and returns what it printed.
	std::string Run(const std::string& source)
	{
		Write("test/main.lua", source);
		if (!manager->IsEnabled())
			manager->SetEnabled(true);
		else
			manager->Load("test");
		return engine.console;
	}
	void Hud()
	{
		engine.texts.clear();
		manager->Dispatch(Event::HUD);
	}
	void World()
	{
		engine.drawn.clear();
		manager->Dispatch(Event::WORLD);
	}
};

static bool Near(double a, double b, double tolerance = 1e-3)
{
	return std::fabs(a - b) <= tolerance;
}

static void TestManager()
{
	Game game;
	auto& engine = game.engine;
	auto& manager = *game.manager;
	std::vector<std::string> changes;
	manager.on_change = [&](const Manager::Loaded& plugin, bool loaded) {
		changes.push_back((loaded ? "+" : "-") + plugin.name);
	};

	game.Write("a/main.lua", "bxt.command('bxt_a_hi', function(...) print('hi', ...) end) bxt.on('unload', function() print('bye a') end)");
	game.Write("a/plugin.json", "{ \"version\": \"1.2\", \"author\": \"Someone\", \"description\": \"Says hi.\", }");
	game.Write("b-c/main.lua", "bxt.cvar('bxt_b_c_x', 5)");
	game.Write("bad name/main.lua", "");
	game.Write("empty/readme.txt", "");
	game.Write("nested/nested/main.lua", "");
	game.Write("new/main.lua", "");
	game.Write("new/plugin.json", "{ \"api\": 999 }");
	game.Write("json/main.lua", "");
	game.Write("json/plugin.json", "{ nope");
	game.Write("syntax/main.lua", "\n\nlocal = 5");
	game.Write("crash/main.lua", "\nerror('oops')");
	game.Write("both/main.lua", "");
	game.Write("both/plugin.dll", "");
	game.Write("both/plugin.so", "");

	CHECK(!manager.Load("a"));
	CHECK(engine.Has("bxt_plugins_enable 1"));
	CHECK(!manager.AnyLoaded());

	manager.SetEnabled(true);
	CHECK(engine.Has("Loaded plugin a 1.2."));
	CHECK(engine.Has("Loaded plugin b-c."));
	CHECK(engine.Has("bad name can't be loaded: the folder name can only have"));
	CHECK(engine.Has("empty can't be loaded: there's no main.lua"));
	CHECK(engine.Has("Move nested from it to bxt_plugins"));
	CHECK(engine.Has("new can't be loaded: it needs a newer version"));
	CHECK(engine.Has("json can't be loaded: plugin.json isn't valid"));
	CHECK(engine.Has("syntax was turned off because of an error: main.lua:3:"));
	CHECK(engine.Has("crash was turned off because of an error: main.lua:2: oops"));
	CHECK(engine.Has("both can't be loaded: it has both"));
	CHECK(manager.GetLoaded().size() == 2);
	CHECK((changes == std::vector<std::string>{ "+a", "+b-c" }));
	CHECK(engine.cvars["bxt_b_c_x"] == "5");

	engine.console.clear();
	manager.OnCommand({ "BXT_A_HI", "there", "you" });
	CHECK(engine.console == "hi there you\n");

	engine.console.clear();
	manager.PrintList();
	CHECK(engine.Has("- a 1.2 by Someone (script): loaded\n    Says hi."));
	CHECK(engine.Has("- crash (script): error, main.lua:2: oops"));

	// Unloaded commands stay in the engine but do nothing, and work again after loading.
	engine.console.clear();
	CHECK(manager.Unload("A"));
	CHECK(engine.Has("bye a"));
	CHECK(!manager.Unload("a"));
	manager.OnCommand({ "bxt_a_hi" });
	CHECK(engine.Has("isn't loaded"));
	CHECK(manager.Load("a"));
	engine.console.clear();
	manager.OnCommand({ "bxt_a_hi" });
	CHECK(engine.console == "hi\n");

	// Reloading picks up the changes to the file, and keeps the values of variables.
	const auto hash = manager.GetLoaded()[0].hash;
	engine.cvars["bxt_b_c_x"] = "7";
	game.Write("b-c/main.lua", "print('x is', bxt.cvar('bxt_b_c_x', 5):int())");
	engine.console.clear();
	CHECK(manager.Load("b-c"));
	CHECK(engine.Has("x is 7"));
	CHECK(manager.GetLoaded().back().name == "b-c" && manager.GetLoaded().back().hash != hash);

	CHECK(!manager.Load("missing"));
	CHECK(engine.Has("There's no plugin missing"));

	manager.SetEnabled(false);
	CHECK(!manager.AnyLoaded());
	manager.Dispatch(Event::HUD);
}

static void TestRemembering()
{
	Game game;
	auto& engine = game.engine;
	// Like closing and starting the game.
	const auto restart = [&] {
		game.manager->OnEngineUnload();
		game.manager = std::make_unique<Manager>(engine, game.folder);
		engine.console.clear();
		game.manager->Restore();
	};
	const auto loaded = [&] {
		std::string names;
		for (const auto& plugin : game.manager->GetLoaded())
			names += plugin.name + " ";
		return names;
	};

	game.Write("a/main.lua", "");
	game.Write("B/main.lua", "");
	game.Write("crash/main.lua", "error('oops')");

	// Off until the player turns them on.
	restart();
	CHECK(!game.manager->IsEnabled());

	game.manager->SetEnabled(true);
	CHECK(loaded() == "B a ");
	restart();
	CHECK(game.manager->IsEnabled());
	CHECK(loaded() == "B a ");
	CHECK(engine.Has("crash was turned off"));

	// Unloaded plugins stay unloaded, also after turning the plugins off and on. New ones are loaded.
	CHECK(game.manager->Unload("b"));
	CHECK(game.manager->Unload("crash"));
	CHECK(!game.manager->Unload("crash"));
	CHECK(!game.manager->Unload("missing"));
	game.Write("new/main.lua", "");
	restart();
	CHECK(loaded() == "a new ");
	CHECK(!engine.Has("crash"));
	game.manager->SetEnabled(false);
	game.manager->SetEnabled(true);
	CHECK(loaded() == "a new ");
	game.manager->PrintList();
	CHECK(engine.Has("- B (script): unloaded, load it with bxt_plugin_load B"));

	CHECK(game.manager->Load("B"));
	restart();
	CHECK(loaded() == "B a new ");

	// Restoring happens only once.
	game.manager->SetEnabled(false);
	game.manager->Restore();
	CHECK(!game.manager->IsEnabled());
	restart();
	CHECK(!game.manager->IsEnabled());

	// The engine can also be unloaded and loaded again without a new manager.
	game.manager->SetEnabled(true);
	game.manager->OnEngineUnload();
	CHECK(!game.manager->IsEnabled());
	game.manager->Restore();
	CHECK(loaded() == "B a new ");

	// While plugins are loading, the file says that they're off, in case the game crashes.
	std::string during;
	game.manager->SetEnabled(false);
	game.manager->on_change = [&](const Manager::Loaded&, bool) {
		ReadFile(game.folder / "settings.json", during);
	};
	game.manager->SetEnabled(true);
	CHECK(during.find("\"enabled\": false") != std::string::npos);

	game.Write("settings.json", "{ nope");
	restart();
	CHECK(!game.manager->IsEnabled());
}

static void TestVariables()
{
	Game game;
	auto& engine = game.engine;
	const auto restart = [&] {
		game.manager->OnEngineUnload();
		engine.cvars.clear();
		engine.commands.clear();
		engine.console.clear();
		game.manager = std::make_unique<Manager>(engine, game.folder);
		game.manager->Restore();
	};
	const auto settings = [&](const std::string& name) {
		std::string text;
		return ReadFile(game.folder / name / "settings.json", text) ? text : std::string("none");
	};

	game.Write("a/main.lua", "local x = bxt.cvar('bxt_x', 1) bxt.cvar('bxt_y', 'text') print('x is', x:string())");
	game.Write("b/main.lua", "bxt.cvar('bxt_z', 0)");
	game.manager->SetEnabled(true);
	game.manager->Dispatch(Event::FRAME);
	CHECK(settings("a") == "none");

	// Only the changed values are saved, and only for the plugin with the variable.
	engine.cvars["bxt_x"] = "5";
	restart();
	CHECK(engine.cvars["bxt_x"] == "5" && engine.cvars["bxt_y"] == "text");
	CHECK(engine.Has("x is 5"));
	CHECK(settings("a").find("\"bxt_x\": \"5\"") != std::string::npos && settings("a").find("bxt_y") == std::string::npos);
	CHECK(settings("b") == "none");

	// Quotes and so on. Changing it back to the default forgets it.
	engine.cvars["bxt_y"] = "a \"b\" \\ c";
	engine.cvars["bxt_x"] = "1";
	restart();
	CHECK(engine.cvars["bxt_x"] == "1" && engine.cvars["bxt_y"] == "a \"b\" \\ c");
	CHECK(settings("a").find("bxt_x") == std::string::npos);

	// Unloading and reloading doesn't change the values.
	engine.cvars["bxt_x"] = "7";
	CHECK(game.manager->Load("a"));
	CHECK(engine.cvars["bxt_x"] == "7");
	CHECK(game.manager->Unload("a"));
	restart();
	CHECK(game.manager->Load("a"));
	CHECK(engine.cvars["bxt_x"] == "7");

	// It's also saved while playing, once a second.
	game.manager->Dispatch(Event::FRAME);
	engine.cvars["bxt_x"] = "8";
	std::this_thread::sleep_for(std::chrono::milliseconds(1100));
	game.manager->Dispatch(Event::FRAME);
	CHECK(settings("a").find("\"8\"") != std::string::npos);

	// Resetting one plugin doesn't touch the others.
	engine.cvars["bxt_z"] = "3";
	game.manager->Reset("A");
	CHECK(engine.Has("The variables of a have their default values again."));
	CHECK(engine.cvars["bxt_x"] == "1" && engine.cvars["bxt_y"] == "text" && engine.cvars["bxt_z"] == "3");
	CHECK(settings("a") == "none");
	restart();
	CHECK(engine.cvars["bxt_x"] == "1" && engine.cvars["bxt_z"] == "3");

	// Resetting a plugin that isn't loaded.
	CHECK(game.manager->Unload("b"));
	CHECK(settings("b") != "none");
	game.manager->Reset("b");
	CHECK(settings("b") == "none");
	CHECK(game.manager->Load("b"));
	CHECK(engine.cvars["bxt_z"] == "0");
	game.manager->Reset("nope");
	CHECK(engine.Has("There's no plugin nope"));

	// Another plugin with the same variable has its own value.
	engine.cvars["bxt_z"] = "4";
	game.Write("c/main.lua", "bxt.cvar('bxt_z', 9)");
	CHECK(game.manager->Unload("b"));
	CHECK(game.manager->Load("c"));
	CHECK(engine.cvars["bxt_z"] == "9");
	CHECK(game.manager->Unload("c"));
	CHECK(game.manager->Load("b"));
	CHECK(engine.cvars["bxt_z"] == "4");

	// A plugin with an error keeps its settings, and a broken file doesn't stop the plugin.
	game.Write("b/main.lua", "error('oops')");
	CHECK(!game.manager->Load("b"));
	CHECK(settings("b").find("\"4\"") != std::string::npos);
	game.Write("a/settings.json", "{ nope");
	restart();
	CHECK(engine.Has("Couldn't read the settings of a"));
	CHECK(engine.cvars["bxt_x"] == "1");
}

// Finnish computers write 0.01 as 0,01.
static void TestDecimalComma()
{
	const auto use_comma = [] {
		for (const auto name : { "fi_FI.UTF-8", "Finnish_Finland.1252" })
			if (std::setlocale(LC_ALL, name) && std::strtod("0.5", nullptr) == 0)
				return true;
		return false;
	};
	bool comma = false;
	std::thread([&] { comma = use_comma(); }).join();
	if (!comma) {
		std::cout << "Finnish isn't installed, so the decimal comma isn't tested\n";
		std::setlocale(LC_ALL, "C");
		return;
	}

	Game game;
	game.Write("a/main.lua", "local x = 0.01 bxt.command('bxt_test', function(n)"
		"bxt.print(tostring(x), tostring(tonumber(n)), string.format('%.2f', 1.5)) end)");
	game.manager->SetEnabled(true);
	CHECK(game.manager->GetLoaded().size() == 1);
	std::thread([&] { use_comma(); }).join();
	game.manager->OnCommand({ "bxt_test", "2.25" });
	CHECK(game.engine.Has("0.01 2.25 1.50"));
	std::setlocale(LC_ALL, "C");
}

static void TestAll()
{
	Game game;
	auto& engine = game.engine;
	const auto loaded = [&] { return game.manager->GetLoaded().size(); };
	game.Write("a/main.lua", "bxt.cvar('bxt_x', 1)");
	game.Write("b/main.lua", "bxt.cvar('bxt_y', 1)");
	game.Write("c/main.lua", "bxt.cvar('bxt_y', 1)");
	game.Write("All/main.lua", "");

	CHECK(!game.manager->Load("all"));
	game.manager->SetEnabled(true);
	CHECK(loaded() == 2);
	CHECK(engine.Has("All can't be loaded: the commands use this name"));

	engine.cvars["bxt_x"] = "2";
	engine.cvars["bxt_y"] = "3";
	engine.console.clear();
	CHECK(game.manager->Unload("all"));
	CHECK(loaded() == 0 && engine.Has("Unloaded all plugins.") && !engine.Has("CONFLICT"));
	CHECK(game.manager->IsEnabled());

	// It's remembered, like for one plugin.
	game.manager->OnEngineUnload();
	game.manager->Restore();
	CHECK(game.manager->IsEnabled() && loaded() == 0);

	engine.console.clear();
	CHECK(game.manager->Load("ALL"));
	CHECK(loaded() == 2);
	CHECK(engine.Has("PLUGIN CONFLICT: b and c both use bxt_y"));
	CHECK(engine.cvars["bxt_x"] == "2" && engine.cvars["bxt_y"] == "3");
	CHECK(game.manager->Load("all"));
	CHECK(loaded() == 2);

	game.manager->Reset("all");
	CHECK(engine.cvars["bxt_x"] == "1" && engine.cvars["bxt_y"] == "1");
	CHECK(!fs::exists(game.folder / "a/settings.json") && !fs::exists(game.folder / "b/settings.json"));
	CHECK(fs::exists(game.folder / "settings.json"));
}

static void TestConflicts()
{
	Game game;
	auto& engine = game.engine;
	const auto loaded = [&] {
		std::string names;
		for (const auto& plugin : game.manager->GetLoaded())
			names += plugin.name + " ";
		return names;
	};

	game.Write("a/main.lua", "bxt.cvar('bxt_x', 1) bxt.command('bxt_a', function() print('from a') end)");
	game.Write("b/main.lua", "bxt.cvar('bxt_b', 1) pcall(bxt.command, 'BXT_X', print)");
	game.Write("c/main.lua", "bxt.cvar('bxt_c', 1)");
	game.Write("d/main.lua", "bxt.command('bxt_a', function() print('from d') end)");

	// The question comes after everything is loaded, one conflict at a time.
	game.manager->SetEnabled(true);
	CHECK(loaded() == "a c ");
	CHECK(engine.Has("PLUGIN CONFLICT: a and b both use BXT_X"));
	CHECK(!engine.Has("a and d both use"));
	CHECK(engine.console.find("PLUGIN CONFLICT") > engine.console.find("Loaded plugin c"));
	CHECK(engine.commands.count("1") && engine.commands.count("2"));

	// It's repeated when a map is loaded, and in the list.
	engine.console.clear();
	game.manager->Dispatch(Event::MAP, "c1a0");
	CHECK(engine.Has("1 - disable a (loaded now)"));
	engine.console.clear();
	game.manager->PrintList();
	CHECK(engine.Has("- b (script): error, it uses BXT_X like a"));
	CHECK(engine.Has("2 - disable b"));

	engine.console.clear();
	game.manager->OnCommand({ "2" });
	CHECK(engine.Has("Disabled plugin b."));
	CHECK(engine.Has("PLUGIN CONFLICT: a and d both use bxt_a"));
	CHECK(loaded() == "a c ");

	// Disabling the loaded one loads the other one.
	engine.console.clear();
	game.manager->OnCommand({ "1" });
	CHECK(engine.Has("Disabled plugin a.") && !engine.Has("CONFLICT"));
	CHECK(loaded() == "c d ");
	game.manager->OnCommand({ "bxt_a" });
	CHECK(engine.Has("from d"));
	game.manager->OnCommand({ "1" });
	CHECK(engine.Has("There are no plugin conflicts"));
	CHECK(loaded() == "c d ");

	// The choice is remembered.
	game.manager->OnEngineUnload();
	engine.commands.clear();
	engine.console.clear();
	game.manager->Restore();
	CHECK(loaded() == "c d ");
	CHECK(!engine.Has("CONFLICT"));

	// Loading the disabled one asks again, and unloading with the command works as an answer too.
	CHECK(!game.manager->Load("a"));
	CHECK(engine.Has("PLUGIN CONFLICT: d and a both use bxt_a"));
	CHECK(game.manager->Unload("d"));
	CHECK(loaded() == "c a ");

	// A name that is added later. The same name can be used by the same plugin after reloading it.
	game.Write("e/main.lua", "bxt.on('hud', function() bxt.cvar('bxt_c', 1) end)");
	CHECK(game.manager->Load("e"));
	CHECK(game.manager->Load("c"));
	engine.console.clear();
	game.Hud();
	CHECK(engine.Has("PLUGIN CONFLICT: c and e both use bxt_c"));
	CHECK(loaded() == "a c ");
	game.manager->OnCommand({ "2" });
	CHECK(loaded() == "a c ");

	// Names of BXT itself. There's nothing to choose, because BXT can't be disabled.
	engine.game_cvars["bxt_hud"] = "1";
	game.Write("f/main.lua", "bxt.cvar('bxt_hud', 0)");
	engine.console.clear();
	CHECK(!game.manager->Load("f"));
	CHECK(engine.Has("couldn't add the variable bxt_hud, the game or Bunnymod XT already uses this name"));
	CHECK(!engine.Has("CONFLICT"));

	// Similar names are fine.
	game.Write("f/main.lua", "bxt.cvar('bxt_hud_2', 0)");
	CHECK(game.manager->Load("f"));
}

static void TestSandbox()
{
	Game game;
	const auto& console = game.engine.console;

	game.Run("for _, name in { 'os', 'io', 'package', 'loadstring', 'load', 'dofile' } do print(name, getfenv()[name]) end");
	CHECK(game.engine.Has("os nil\nio nil\npackage nil\nloadstring nil\nload nil\ndofile nil"));

	const std::pair<const char*, const char*> bad[] = {
		{ "bxt.on('frame', function() while true do end end)", "it ran for longer than 250 ms" },
		{ "bxt.on('frame', function() while true do pcall(function() while true do end end) end end)", "it ran for longer than 250 ms" },
		{ "bxt.on('frame', function() local t = {} while true do table.insert(t, string.rep('x', 1e6) .. #t) end end)", "not enough memory" },
		{ "bxt.on('frame', function() local function f() return f() + 1 end f() end)", "stack overflow" },
		{ "bxt.on('frame', function() string.format = nil end)", "readonly" },
		{ "bxt.on('frame', function() local x = nil; x.y = 1 end)", "main.lua:1: attempt to index nil with 'y'" },
	};
	for (const auto& test : bad) {
		game.engine.console.clear();
		game.Run(test.first);
		CHECK(game.manager->AnyLoaded());
		game.manager->Dispatch(Event::FRAME);
		CHECK(game.engine.Has(test.second));
		CHECK(!game.manager->AnyLoaded());
		if (!game.engine.Has(test.second))
			std::cout << console;
	}

	// A script that uses up its memory and catches the errors can't take the game down with it.
	game.engine.console.clear();
	game.Run(
		"local t = {}\n"
		"pcall(function() while true do table.insert(t, string.rep('x', 1e5) .. #t) end end)\n"
		"pcall(function() while true do table.insert(t, tostring(#t)) end end)\n"
		"bxt.on('hud', function(hud) table.insert(t, {}) end)\n"
		"bxt.command('bxt_test_c', function() end)\n");
	for (int i = 0; i < 1000 && game.manager->AnyLoaded(); ++i) {
		game.Hud();
		game.manager->OnCommand({ "bxt_test_c", std::string(100000, 'y') + std::to_string(i) });
	}
	CHECK(game.engine.Has("not enough memory"));
}

static void TestApi()
{
	Game game;
	auto& engine = game.engine;
	engine.entities.resize(5);
	engine.entities[0].Set(Field::classname, "worldspawn");
	engine.entities[1].Set(Field::classname, "player").SetEntity(Field::groundentity, 3);
	engine.entities[2].valid = false;
	engine.entities[3].Set(Field::classname, "func_door").Set(Field::origin, Vec3{ 1, 2, 3 }).Set(Field::health, 50);
	engine.entities[4].Set(Field::classname, "func_door");

	game.Write("test/sub/util.lua", "print('util loaded') return { answer = 42 }");
	game.Write("test/loop.lua", "require('loop')");
	game.Run(R"(
		assert(require("sub/util").answer == 42 and require("sub/util") == require("sub/util"))
		local ok, err = pcall(require, "../other")
		assert(not ok and string.find(err, "names can only"))
		ok, err = pcall(require, "loop")
		assert(not ok and string.find(err, "requires itself"), err)

		assert(bxt.getcvar("sv_cheats") == "0" and bxt.getcvar("nope") == nil and tonumber(bxt.getcvar("nope")) == nil)
		assert(bxt.build() == 6153 and bxt.time() == 12.5 and bxt.map() == "c1a0" and bxt.plugin == "test" and bxt.api == 3)
		local seconds, running = bxt.timer()
		assert(seconds == 61.5 and running)

		local c = bxt.cvar("bxt_test_flag", true)
		assert(c:bool() and c:string() == "1" and typeof(c) == "cvar")
		c:set(false) assert(not c:bool())
		c:set(3.7) assert(c:int() == 3 and math.abs(c:number() - 3.7) < 1e-5)
		assert(not pcall(bxt.cvar, "bad name") and not pcall(bxt.command, "", print) and not pcall(bxt.command, "1", print) and not pcall(bxt.cvar, "+x"))
		bxt.command("+bxt_test_hold", function() print("held") end)

		local doors = bxt.entities("func_door")
		assert(#doors == 2 and doors[1].index == 3 and doors[1].origin == vector.create(1, 2, 3))
		assert(doors[1].health == 50 and doors[1].targetname == nil and doors[1].valid)
		assert(bxt.player_entity().groundentity == doors[1] and doors[1] ~= doors[2])
		assert(bxt.entity(2) == nil and bxt.entity(99) == nil and tostring(doors[1]) == "entity 3")
		ok, err = pcall(function() return doors[1].nope end)
		assert(not ok and string.find(err, "don't have a field called nope"))
		assert(not pcall(bxt.set_ground_entity, 1))
		assert(not pcall(bxt.on, "nope", print))

		local f, r, u = bxt.angle_vectors(vector.create(0, 90, 0))
		assert(vector.magnitude(f - vector.create(0, 1, 0)) < 1e-5)
		assert(vector.magnitude(r - vector.create(1, 0, 0)) < 1e-5)
		assert(vector.magnitude(u - vector.create(0, 0, 1)) < 1e-5)

		bxt.run("echo hello")
		bxt.on("map", function(name) print("map", name) end)
		bxt.on("timer", function(state) print("timer", state) end)
		bxt.command("bxt_test_door", function() print("door", doors[1].valid, doors[1].health) end)
		local kept
		bxt.on("hud", function(hud)
			kept = hud
			local x = hud:text(5, 6, "one\ntwo!")
			assert(x == 25 and hud:text_width("abc") == 15)
			assert(hud.width == 640 and hud.height == 480 and hud.line_height == 10)
			local px, py = hud:place(1, 2, "", "0.5 1") assert(px == 321 and py == 482)
			px, py = hud:place(1, 2, "7 8", "0 0") assert(px == 7 and py == 8)
			assert(bxt.to_screen(vector.create(3, 4, 5)) == 3 and bxt.to_screen(vector.create(0, 0, -1)) == nil)
			local lines = {}
			for i = 1, 60 do lines[i] = "line " .. i end
			hud:list(100, 0, lines)
		end)
		bxt.on("frame", function() if kept then print(pcall(kept.text, kept, 1, 1, "x")) end end)
		bxt.on("world", function(world)
			world:mode("add") world:color(255, 0, 0, 51)
			world:lines({ vector.create(1, 1, 1), vector.create(2, 2, 2), vector.create(3, 3, 3) })
			local b = buffer.create(24) buffer.writef32(b, 0, 9) buffer.writef32(b, 20, 8)
			world:lines(b)
			world:wirebox(vector.create(0, 0, 0), vector.create(1, 1, 1))
			world:box(vector.create(0, 0, 0), vector.create(1, 1, 1))
			world:pyramid(vector.create(0, 0, 0), 10, 20)
			world:sphere(vector.create(0, 0, 0), 5)
		end)
	)");
	CHECK(engine.Has("Loaded plugin test."));
	if (!engine.Has("Loaded plugin test."))
		std::cout << engine.console;
	CHECK(engine.console.find("util loaded") == engine.console.rfind("util loaded"));
	CHECK(engine.commands.count("+bxt_test_hold") == 1);
	CHECK(engine.commands_run == std::vector<std::string>{ "echo hello" });
	game.manager->OnCommand({ "+bxt_test_hold", "32" });
	CHECK(engine.Has("held"));
	game.manager->Dispatch(Event::MAP, "c2a1");
	game.manager->Dispatch(Event::TIMER, "stop");
	CHECK(engine.Has("map c2a1\ntimer stop"));

	// An entity that was removed, or replaced by another one.
	game.manager->OnCommand({ "bxt_test_door" });
	CHECK(engine.Has("door true 50"));
	engine.entities[3].serial = 2;
	game.manager->OnCommand({ "bxt_test_door" });
	CHECK(engine.Has("door false nil"));
	engine.entities.clear();
	engine.active = false;
	game.manager->OnCommand({ "bxt_test_door" });

	game.Hud();
	CHECK(game.manager->AnyLoaded());
	CHECK(engine.texts.size() == 62);
	CHECK(engine.texts[1].text == "two!" && engine.texts[1].x == 5 && engine.texts[1].y == 16);
	// 47 lines fit on the screen, the rest goes to the next column.
	CHECK(engine.texts[2 + 46].y == 460 && engine.texts[2 + 46].x == 100);
	CHECK(engine.texts[2 + 47].y == 0 && engine.texts[2 + 47].x == 100 + 7 * 5 + 10);
	game.manager->Dispatch(Event::FRAME);
	CHECK(engine.Has("can only be used in the \"hud\" event"));

	game.World();
	CHECK(engine.drawn.size() == 7);
	CHECK(engine.drawn[0].vertices.size() == 2 && engine.drawn[0].mode == RenderMode::ADD);
	CHECK(Near(engine.drawn[0].color.r, 1) && Near(engine.drawn[0].color.a, 0.2));
	CHECK(engine.drawn[1].vertices.size() == 2 && engine.drawn[1].vertices[0].x == 9 && engine.drawn[1].vertices[1].z == 8);
	for (size_t i = 0; i < engine.drawn[2].vertices.size(); i += 2) {
		const auto a = engine.drawn[2].vertices[i], b = engine.drawn[2].vertices[i + 1];
		CHECK(std::fabs(a.x - b.x) + std::fabs(a.y - b.y) + std::fabs(a.z - b.z) == 1); // An edge.
	}
	CHECK(engine.drawn[3].vertices.size() == 24);
	for (size_t i = 0; i < 24; i += 4) {
		const auto v = &engine.drawn[3].vertices[i];
		CHECK((v[0].x == v[2].x) + (v[0].y == v[2].y) + (v[0].z == v[2].z) == 1); // Opposite corners of a face.
		CHECK(v[0].x + v[2].x == v[1].x + v[3].x && v[0].y + v[2].y == v[1].y + v[3].y && v[0].z + v[2].z == v[1].z + v[3].z);
	}

	// Without a server.
	engine.console.clear();
	game.Run("print(#bxt.entities(), bxt.player_entity(), bxt.trace(vector.zero, vector.one), bxt.move())");
	CHECK(engine.Has("0"));
	CHECK(engine.Has("Loaded plugin test."));

	// Taken names.
	engine.game_cvars["bxt_test_taken"] = "1";
	engine.commands.insert("bxt_test_busy");
	engine.console.clear();
	game.Run("print(pcall(bxt.cvar, 'bxt_test_taken')) print(pcall(bxt.command, 'bxt_test_busy', print))");
	CHECK(engine.Has("couldn't add the variable bxt_test_taken"));
	CHECK(engine.Has("couldn't add the command bxt_test_busy"));
}

static void TestMemory()
{
	Game game;
	std::vector<uint8_t> memory(3 * 0x1000);
	memory[0x0FFE] = 0xDE;
	memory[0x0FFF] = 0xAD;
	memory[0x1000] = 0x12;
	memory[0x1001] = 0xBE;
	std::memcpy(&memory[0x1800], "scientist", 10);
	game.engine.memory = reinterpret_cast<uintptr_t>(memory.data());
	game.engine.memory_size = memory.size();

	game.Run(R"(
		local m = bxt.memory
		local base, size = m.module("server")
		assert(size == 3 * 0x1000 and m.module("nope") == nil)
		local found = m.find("server", "DE AD ?? BE")
		assert(found == base + 0xFFE)
		assert(m.find("server", "DE AD ?? BF") == nil and m.find("nope", "DE") == nil)
		assert(not pcall(m.find, "server", "?? AD") and not pcall(m.find, "server", "XY"))
		assert(buffer.readu8(m.read(found, 4), 2) == 0x12)
		assert(m.read(0, 4) == nil and m.read(base + size - 2, 4) == nil and m.string(16) == nil)
		assert(m.string(base + 0x1800) == "scientist" and m.string(base + 0x1800, 3) == "sci")
		assert(m.read(-1, 4) == nil and m.read(1e12, 4) == nil and m.read(0/0, 4) == nil and m.string(1e12) == nil)
		assert(not pcall(m.read, base, 1e12))
	)");
	CHECK(game.engine.Has("Loaded plugin test."));
	if (!game.engine.Has("Loaded plugin test."))
		std::cout << game.engine.console;
}

static void TestFiles()
{
	Game game;
	game.Run("bxt.append_text('log', 'one\\n') bxt.append_text('log', 'two\\n') print('date ' .. bxt.date())");
	std::string contents;
	CHECK(ReadFile(game.folder / "test" / "log.txt", contents));
	contents.erase(std::remove(contents.begin(), contents.end(), '\r'), contents.end());
	CHECK(contents == "one\ntwo\n");
	CHECK(game.engine.Has("date 20"));

	for (const auto name : { "", "../log", "a/b", "a.lua", "c:x" }) {
		game.engine.console.clear();
		game.Run("bxt.append_text('" + std::string(name) + "', 'x')");
		CHECK(game.engine.Has("was turned off because of an error"));
	}
	game.engine.console.clear();
	game.Run("bxt.append_text('log', string.rep('x', 2e6))");
	CHECK(game.engine.Has("the text is too long"));
}

// The game for the second view, which writes down what happens.
struct FakeCameraGame : Camera::Game
{
	cl_entity_t* viewmodel = nullptr;
	cl_entity_t* player = nullptr;
	std::vector<std::pair<int, cl_entity_t*>> visible;
	bool local = true;
	std::vector<std::array<int, 4>> scissors;
	bool scissor = false;
	int clears = 0;

	cl_entity_t* ViewModel() override { return viewmodel; }
	cl_entity_t* LocalPlayer() override { return player; }
	void AddVisibleEntity(int type, cl_entity_t* entity) override { visible.emplace_back(type, entity); }
	bool LocalServer() override { return local; }
	bool VisibleSet(const Vec3&, unsigned char*, std::vector<unsigned char>& out) override { out.assign(4, 0xff); return true; }
	int visible_count = 1;
	int CountVisible(unsigned char*) override { return visible_count; }
	// The window is twice as big as the HUD.
	void GetViewport(int v[4]) override { v[0] = v[1] = 0; v[2] = 1280; v[3] = 960; }
	void SetScissor(const int* r) override
	{
		scissor = r != nullptr;
		if (r)
			scissors.push_back({ r[0], r[1], r[2], r[3] });
	}
	void ClearToBlack() override { CHECK(scissor); ++clears; }
};

static void TestCameraViews()
{
	FakeCameraGame game;
	Camera camera(game);
	const auto viewmodel = std::make_unique<cl_entity_t>();
	const auto player = std::make_unique<cl_entity_t>();
	const auto monster = std::make_unique<cl_entity_t>();
	model_t model{};
	viewmodel->model = player->model = monster->model = &model;
	monster->index = 7;
	game.viewmodel = viewmodel.get();
	game.player = player.get();

	ref_params_t params{};
	const auto begin_frame = [&] {
		params.vieworg[0] = 11;
		params.viewangles[1] = 22;
		params.viewport[2] = 640;
		params.viewport[3] = 480;
	};

	// Nothing happens without a camera.
	begin_frame();
	CHECK(!camera.BeginView(params, false));
	camera.EndPlayerView(params);
	CHECK(params.nextView == 0 && camera.DrawingPlayer() && !camera.SkipFade());
	unsigned char player_set[4] = {};
	CHECK(!camera.CheckEntity(1, false, player_set));
	CHECK(!camera.IsOnlyForCamera(ET_NORMAL, monster.get()));
	camera.EndTriangles();
	camera.EndFrame();
	CHECK(game.scissors.empty() && game.visible.empty() && viewmodel->model == &model);

	CameraView view;
	view.origin = { 100, 200, 300 };
	view.angles = { 0, 90, 0 };
	view.x = 10;
	view.y = 20;
	view.width = 160;
	view.height = 120;
	int me, other;
	view.fov = 45;
	float engine_fov = 106;
	CHECK(camera.Set(&me, &view));
	CHECK(!camera.Set(&other, &view));
	CHECK(!camera.Set(&other, nullptr));

	// Entity 7 is only near the camera.
	CHECK(!camera.CheckEntity(1, true, player_set));
	CHECK(camera.CheckEntity(7, false, player_set));
	camera.AddedEntity(7);
	CHECK(camera.IsOnlyForCamera(ET_NORMAL, monster.get()));
	CHECK(!camera.IsOnlyForCamera(ET_TEMPENTITY, monster.get()));
	game.local = false;
	CHECK(!camera.IsOnlyForCamera(ET_NORMAL, monster.get()));
	game.local = true;
	camera.KeepForCamera(ET_NORMAL, monster.get());
	camera.KeepForCamera(ET_NORMAL, monster.get());

	for (int frame = 0; frame < 2; ++frame) {
		game.scissors.clear();
		game.visible.clear();
		begin_frame();
		CHECK(!camera.BeginView(params, false));
		CHECK(params.onlyClientDraw == 0);
		camera.EndPlayerView(params);
		CHECK(params.nextView && params.vieworg[0] == 11 && camera.DrawingPlayer());
		CHECK(!camera.SkipFade());
		camera.EndTriangles();

		CHECK(camera.BeginView(params, false));
		CHECK(camera.DrawingCamera() && params.nextView && !params.onlyClientDraw);
		CHECK(params.vieworg[0] == 100 && params.vieworg[2] == 300 && params.viewangles[1] == 90);
		CHECK(Near(params.forward[1], 1) && Near(params.right[0], 1) && Near(params.up[2], 1));
		CHECK(params.viewport[0] == 10 && params.viewport[1] == 20 && params.viewport[2] == 160 && params.viewport[3] == 120);
		CHECK(game.scissors.size() == 2 && (game.scissors[1] == std::array<int, 4>{ 20, 680, 320, 240 }));
		CHECK((game.scissors[0] == std::array<int, 4>{ 18, 678, 324, 244 }));
		CHECK(!viewmodel->model);
		// The camera's field of view stays until its view is over, because the engine uses it more than once.
		camera.SetFov(engine_fov);
		camera.SetFov(engine_fov);
		CHECK(engine_fov == 45);
		CHECK(camera.SkipFade());
		// The monster was only received for the first frame.
		CHECK(game.visible.size() == (frame == 0 ? 2u : 1u));
		CHECK(game.visible.back() == std::make_pair(ET_PLAYER, player.get()));
		camera.EndTriangles();
		CHECK(game.scissor);

		CHECK(camera.BeginView(params, false));
		CHECK(!camera.DrawingCamera() && !camera.DrawingPlayer() && params.onlyClientDraw && !params.nextView);
		CHECK(engine_fov == 106);
		camera.SetFov(engine_fov);
		CHECK(engine_fov == 106);
		CHECK(params.vieworg[0] == 11 && params.viewangles[1] == 22 && params.viewport[0] == 0 && params.viewport[2] == 640);
		CHECK(game.scissor && (game.scissors.back() == std::array<int, 4>{ 0, 0, 0, 0 }));
		camera.EndTriangles();
		CHECK(!game.scissor && camera.SkipFade());
		camera.EndFrame();
		CHECK(viewmodel->model == &model && camera.DrawingPlayer() && !camera.SkipFade());
	}
	CHECK(game.clears == 2);

	// If the fade isn't seen in the player's view, nothing is drawn until the HUD.
	view.player = false;
	CHECK(camera.Set(&me, &view));
	game.visible.clear();
	begin_frame();
	camera.BeginView(params, false);
	camera.EndPlayerView(params);
	camera.BeginView(params, false);
	CHECK(!camera.SkipFade() && game.visible.empty());
	camera.SetFov(engine_fov);
	camera.BeginView(params, false);
	camera.EndTriangles();
	CHECK(game.scissor);
	camera.EndFrame();
	CHECK(!game.scissor && engine_fov == 106);

	// An engine that doesn't draw the other views, and one that keeps nextView.
	begin_frame();
	camera.BeginView(params, false);
	camera.EndPlayerView(params);
	camera.EndFrame();
	CHECK(params.nextView);
	CHECK(!camera.BeginView(params, false));
	camera.EndPlayerView(params);
	CHECK(!camera.BeginView(params, false));
	params.nextView = 0;

	// The player's entities are never left out because the packet is full.
	for (const int own_count : { 50, 199, 300 }) {
		game.visible_count = own_count;
		int own = 0, extra = 0;
		for (int i = 1; i < 900; ++i) {
			const bool near_player = i > 899 - own_count;
			own += near_player;
			if (camera.CheckEntity(i, near_player, player_set)) {
				camera.AddedEntity(i);
				++extra;
			}
		}
		CHECK(own == own_count);
		CHECK(own_count == 300 ? extra == 0 : extra > 0 && own + extra < 256);
	}
	// Effects that the player can't see stay only for the camera.
	const auto effect = std::make_unique<cl_entity_t>();
	CHECK(!camera.KeepEffect(effect.get()));
	effect->model = &model;
	effect->angles[1] = 30;
	CHECK(camera.WantsEffects() && camera.KeepEffect(effect.get()));
	CHECK(effect->curstate.angles[1] == 30);
	game.visible.clear();
	begin_frame();
	camera.BeginView(params, false);
	camera.EndPlayerView(params);
	CHECK(game.visible.empty());
	camera.BeginView(params, false);
	CHECK((game.visible == std::vector<std::pair<int, cl_entity_t*>>{ { ET_NORMAL, effect.get() } }));
	camera.BeginView(params, false);
	camera.EndFrame();
	view.far_effects = false;
	CHECK(camera.Set(&me, &view));
	CHECK(!camera.WantsEffects() && !camera.KeepEffect(effect.get()));

	view.far_entities = false;
	CHECK(camera.Set(&me, &view));
	CHECK(!camera.CheckEntity(1, false, player_set));
	CHECK(!camera.CheckEntity(7, false, player_set));

	// Another plugin can use it after it's removed.
	CHECK(camera.Set(&me, nullptr));
	CHECK(camera.Set(&other, &view));
}

static void TestCamera()
{
	Game game;
	auto& engine = game.engine;
	game.Copy("camera");
	game.manager->SetEnabled(true);
	game.Hud();
	CHECK(game.manager->AnyLoaded() && !engine.camera_owner);

	engine.view_angles = { 10, 90, 5 };
	game.manager->OnCommand({ "bxt_camera_place" });
	CHECK(engine.Has("bxt_camera_set 1.00 2.00 3.00 10.00 90.00"));
	game.Hud();
	CHECK(engine.camera_owner);
	CHECK(engine.camera.origin.x == 1 && engine.camera.angles.y == 90 && engine.camera.angles.z == 0);
	CHECK(engine.camera.x == 10 && engine.camera.y == 10 && engine.camera.width == 192 && engine.camera.height == 144);
	CHECK(engine.camera.fov == 90 && engine.camera.player && engine.camera.far_entities && engine.camera.far_effects);

	game.manager->OnCommand({ "bxt_camera_set", "-5", "6.5", "7", "0", "180" });
	engine.cvars["bxt_camera_position"] = "bottomright";
	engine.cvars["bxt_camera_size"] = "0.5";
	engine.cvars["bxt_camera_player"] = "0";
	engine.cvars["bxt_camera_fov"] = "1000";
	game.Hud();
	CHECK(engine.camera.origin.x == -5 && engine.camera.angles.y == 180);
	CHECK(engine.camera.x == 310 && engine.camera.y == 230 && engine.camera.width == 320);
	CHECK(!engine.camera.player && engine.camera.fov == 150);

	// Wrong values don't break the plugin.
	engine.console.clear();
	game.manager->OnCommand({ "bxt_camera_set", "1", "x", "3" });
	game.manager->OnCommand({ "bxt_camera_set", "nan", "1", "3", "0", "0" });
	CHECK(engine.Has("Usage: bxt_camera_set"));
	for (const auto size : { "nan", "0", "-1", "99", "", "inf" }) {
		engine.cvars["bxt_camera_size"] = size;
		game.Hud();
	}
	engine.cvars["bxt_camera_position"] = "nowhere";
	game.Hud();
	CHECK(game.manager->AnyLoaded() && engine.camera.origin.x == -5 && engine.camera.x == 0);

	// It belongs to one map.
	engine.map = "c1a1";
	game.Hud();
	CHECK(!engine.camera_owner);
	engine.map = "c1a0";
	game.Hud();
	CHECK(engine.camera_owner);

	engine.cvars["bxt_camera"] = "0";
	game.Hud();
	CHECK(!engine.camera_owner);
	engine.cvars["bxt_camera"] = "1";
	game.Hud();
	CHECK(engine.camera_owner);
	game.manager->OnCommand({ "bxt_camera_remove" });
	game.Hud();
	CHECK(!engine.camera_owner);

	// Unloading the plugin removes the camera.
	game.manager->OnCommand({ "bxt_camera_place" });
	game.Hud();
	CHECK(engine.camera_owner);
	game.manager->Unload("camera");
	CHECK(!engine.camera_owner);

	CHECK(Game().Run("bxt.camera({ origin = vector.create(0, 0, 0) })").find("angles must be a vector") != std::string::npos);
}

static void TestSpeedMeter()
{
	Game game;
	game.Copy("speed-meter");
	game.manager->SetEnabled(true);
	game.engine.player.velocity = { 300, 400, 1000 };
	game.Hud();
	game.engine.player.velocity = { 3, 4, 0 };
	game.Hud();
	CHECK(game.engine.Drew("Speed: 5.0"));
	CHECK(game.engine.Drew("Best: 500.0"));
	CHECK(game.engine.texts.size() == 2 && game.engine.texts[0].x == 10 && game.engine.texts[0].y == 240);
	game.manager->OnCommand({ "bxt_speed_meter_reset" });
	game.Hud();
	CHECK(game.engine.Drew("Best: 5.0"));
	game.engine.cvars["bxt_speed_meter_enabled"] = "0";
	game.Hud();
	CHECK(game.engine.texts.empty());
}

static void TestTankfird()
{
	Game game;
	auto& engine = game.engine;
	auto& cvars = engine.cvars;
	game.Copy("tankfird");
	engine.entities.resize(5);
	engine.entities[0].Set(Field::classname, "worldspawn");
	engine.entities[1].Set(Field::classname, "player")
		.Set(Field::origin, Vec3{ 100, 20, 30 })
		.Set(Field::mins, Vec3{ -16, -16, -36 }).Set(Field::maxs, Vec3{ 16, 16, 36 })
		.SetEntity(Field::groundentity, 0);
	engine.entities[2].Set(Field::classname, "func_rotating").Set(Field::targetname, "fan")
		.Set(Field::origin, Vec3{ 10, 20, 30 }).Set(Field::angles, Vec3{ 0, 45, 0 })
		.Set(Field::avelocity, Vec3{ 0, 100, 0 }).Set(Field::movetype, 7).Set(Field::solid, 4)
		.Set(Field::nextthink, 12).Set(Field::ltime, 2)
		.Set(Field::absmin, Vec3{ 0, 0, 0 }).Set(Field::absmax, Vec3{ 5, 6, 7 });
	engine.entities[3].Set(Field::classname, "func_rotating")
		.Set(Field::avelocity, Vec3{ 0, 100, 0 }).Set(Field::movetype, 7).Set(Field::solid, 0.0);
	engine.entities[4].Set(Field::classname, "func_door").Set(Field::avelocity, Vec3{ 0, 0, 0 }).Set(Field::movetype, 7).Set(Field::solid, 4);
	engine.move = { 1, 2, { { "world", 0, true }, { "*5", 2, true }, { "*9", 4, false } } };

	game.manager->SetEnabled(true);
	CHECK(engine.Has("Loaded plugin tankfird 1.0."));

	// Everything is off at first.
	game.Hud();
	game.World();
	CHECK(engine.texts.empty() && engine.drawn.empty());

	engine.cvars["bxt_hud_entities_range"] = "1";
	cvars["bxt_hud_entities_min"] = "1";
	cvars["bxt_hud_entities_max"] = "2";
	game.Hud();
	CHECK(engine.texts.size() == 2);
	CHECK(engine.Drew("1: player") && engine.Drew("2: func_rotating - fan"));
	CHECK(engine.texts[0].x == 2 && engine.texts[0].y == 32);
	engine.cvars["bxt_hud_entities_range"] = "0";

	cvars["bxt_hud_entities_avel"] = "1";
	game.Hud();
	CHECK(engine.texts.size() == 1 && engine.Drew("2: func_rotating - fan 0 100 0"));
	cvars["bxt_hud_entities_avel"] = "2";
	game.Hud();
	CHECK(engine.Drew("2: func_rotating - fan 0 100 0 | 12 2 | 10"));
	cvars["bxt_hud_entities_avel"] = "0";

	const auto physents = [&](const char* value, size_t texts, size_t drawn) {
		cvars["bxt_hud_physents"] = value;
		game.Hud();
		game.World();
		CHECK(engine.texts.size() == texts);
		CHECK(engine.drawn.size() == drawn);
	};
	physents("1", 6, 0);
	CHECK(engine.Drew("worldspawn") && engine.Drew("gEnt#: 0") && engine.Drew("onground: 1"));
	CHECK(engine.Drew("+|0: world | 0: worldspawn"));
	CHECK(engine.Drew("=|1: *5 | 2: func_rotating"));
	CHECK(engine.Drew("-|2: *9 | 4: func_door"));
	physents("2", 6, 1);
	physents("3", 6, 2);
	physents("4", 0, 2);
	physents("0", 0, 0);

	game.manager->Dispatch(Event::STUCK);
	CHECK(engine.ground_entity == -1);
	cvars["bxt_ch_set_groundentity"] = "19";
	game.manager->Dispatch(Event::STUCK);
	CHECK(engine.ground_entity == 19);

	// Copy the entity in front of the camera.
	engine.trace.entity = 2;
	game.manager->OnCommand({ "bxt_ch_rot_ent" });
	CHECK(engine.Has("Origin: 10 20 30") && engine.Has("AVelocity: 0 100 0"));
	CHECK(Near(engine.trace_end.x, 8193) && Near(engine.trace_end.y, 2));

	// The player is 90 units from the center, and it turns by 100 * 0.1 = 10 degrees.
	game.manager->OnCommand({ "bxt_ch_rot_ft", "0.1" });
	engine.trace = { false, false, true, false, 0.5f, { 101, 21, 30 }, 4, { 1, 0, 0 }, 2, 0 };
	cvars["bxt_hud_rotate_trace"] = "1";
	cvars["bxt_show_rotate_trace"] = "1";
	game.Hud();
	const double angle = 10 * M_PI / 180;
	CHECK(engine.trace_options.entity == 1);
	CHECK(Near(engine.trace_start.x, 100));
	CHECK(Near(engine.trace_end.x, 10 + 90 * std::cos(angle)));
	CHECK(Near(engine.trace_end.y, 20 + 90 * std::sin(angle)));
	CHECK(Near(engine.trace_end.z, 30));
	CHECK(engine.Drew("flFraction: 0.5") && engine.Drew("fInOpen: 1") && engine.Drew("pHit: func_rotating 2"));
	CHECK(engine.Drew("Frametime: 0.1"));
	game.World();
	CHECK(engine.drawn.size() == 4);

	game.manager->OnCommand({ "bxt_ch_rot_trace" });
	cvars["bxt_show_rotate_trace"] = "2";
	game.World();
	CHECK(engine.drawn.size() == 8);

	game.manager->OnCommand({ "bxt_ch_rot_pos", "1", "2" });
	CHECK(engine.Has("Usage: bxt_ch_rot_pos <x> <y> <z>"));
	game.manager->OnCommand({ "bxt_ch_rot_pos", "1", "2", "3" });
	game.manager->OnCommand({ "bxt_ch_rot_ft", "x" });

	// All displays on without a server, like in the main menu or in a demo.
	engine.active = false;
	engine.cvars["bxt_hud_entities_range"] = "1";
	cvars["bxt_hud_entities_avel"] = "2";
	cvars["bxt_hud_physents"] = "3";
	game.Hud();
	game.World();
	game.manager->OnCommand({ "bxt_ch_rot_ent" });
	CHECK(game.manager->AnyLoaded());
}

// Moves the fake player like pm_shared.c of the game does, on a flat floor at 0.
struct FakePlayerMove
{
	static constexpr int JUMP = 2, DUCK = 4, FORWARD = 8, LEFT = 512, RIGHT = 1024;

	Game& game;
	double dt = 0.01;
	double x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0;
	bool on_ground = true;
	bool ducking = false;
	int old_buttons = 0;

	double Speed() const { return std::hypot(vx, vy); }

	void Accelerate(double yaw, double wish_speed, double cap)
	{
		const double add = cap - (vx * std::cos(yaw) + vy * std::sin(yaw));
		if (add <= 0)
			return;
		const double accel = std::min(10 * wish_speed * dt, add);
		vx += accel * std::cos(yaw);
		vy += accel * std::sin(yaw);
	}

	void Move(int buttons, double yaw)
	{
		vz -= 400 * dt;
		if ((buttons & JUMP) && !(old_buttons & JUMP) && on_ground) {
			on_ground = false;
			vz = std::sqrt(2 * 800 * 45.0) - 400 * dt;
		}
		if (on_ground) {
			vz = 0;
			const double speed = Speed();
			if (speed > 0) {
				const double scale = std::max(speed - std::max(speed, 100.0) * 4 * dt, 0.0) / speed;
				vx *= scale;
				vy *= scale;
			}
		}

		const int forward = buttons & FORWARD ? 1 : 0;
		const int side = (buttons & RIGHT ? 1 : 0) - (buttons & LEFT ? 1 : 0);
		if (forward || side) {
			const double wish_speed = 320 * (ducking ? 0.333 : 1);
			Accelerate(yaw + std::atan2(-side, forward), wish_speed, on_ground ? wish_speed : std::min(wish_speed, 30.0));
		}

		x += vx * dt;
		y += vy * dt;
		z += vz * dt;
		if (!on_ground) {
			vz -= 400 * dt;
			if (z <= 0 && vz <= 0) {
				z = vz = 0;
				on_ground = true;
			}
		}
		old_buttons = buttons;
		game.engine.time += static_cast<float>(dt);
		Publish(buttons, yaw);
	}

	void Publish(int buttons, double yaw)
	{
		game.engine.entities.resize(2);
		game.engine.entities[1]
			.Set(Field::movetype, 3).Set(Field::waterlevel, 0.0).Set(Field::health, 100.0).Set(Field::friction, 1)
			.Set(Field::maxspeed, 0.0).Set(Field::button, buttons)
			.Set(Field::flags, (on_ground ? 512 : 0) | (ducking ? 16384 : 0))
			.Set(Field::origin, Vec3{ float(x), float(y), float(z) })
			.Set(Field::velocity, Vec3{ float(vx), float(vy), float(vz) })
			.Set(Field::v_angle, Vec3{ 0, float(yaw * 180 / 3.14159265358979), 0 });
		game.manager->Dispatch(Event::FRAME);
	}

	// Strafes to the left with the keys, off the best angle by this many degrees. Returns the gained speed.
	double Strafe(int count, double degrees, int side = LEFT)
	{
		const double before = Speed();
		for (int i = 0; i < count; ++i) {
			const double accel = 10 * 320 * (ducking ? 0.333 : 1) * dt;
			const double best = std::acos(std::max(0.0, std::min(1.0, (30 - accel) / Speed())));
			const double sign = side == LEFT ? 1 : -1;
			// The keys point 90 degrees to the side of the view.
			const double yaw = std::atan2(vy, vx) + sign * (best + degrees * 3.14159265358979 / 180 - 3.14159265358979 / 2);
			Move(side, yaw);
		}
		return Speed() - before;
	}

	// Falls to the ground, and presses jump this many frames after the first ground frame. Negative is too early.
	// With hold, the button is held from the press on. Returns whether the player is in the air.
	bool LandAndJump(int offset, bool hold, int second_press = 1000)
	{
		on_ground = false;
		x = y = 0;
		vx = 400;
		vy = 0;
		// Find the landing with a copy which the plugin doesn't see.
		z = 40;
		vz = 0;
		int landing = 0;
		for (double h = z, v = vz; ; ++landing) {
			v -= 400 * dt;
			h += v * dt;
			v -= 400 * dt;
			if (h <= 0)
				break;
		}
		Publish(0, 0);
		for (int i = 0; i <= landing + 1 + std::max(offset, second_press == 1000 ? 0 : second_press) + 5; ++i) {
			const int press = landing + 1 + offset;
			const bool jump = i == press || (hold && i > press) || i == landing + 1 + second_press;
			Move(jump ? JUMP : 0, 0);
		}
		return !on_ground;
	}
};

static void TestStrafeGuide()
{
	Game game;
	auto& engine = game.engine;
	game.Copy("strafe-guide");
	game.manager->SetEnabled(true);
	CHECK(engine.Has("Loaded plugin strafe-guide"));
	game.Hud();
	CHECK(engine.texts.empty());

	const auto drew = [&](const std::string& start) {
		game.Hud();
		return std::any_of(engine.texts.begin(), engine.texts.end(), [&](const auto& t) {
			return t.text.compare(0, start.size(), start) == 0;
		});
	};
	const auto mark = [&] {
		game.Hud();
		for (const auto& t : engine.texts)
			if (t.text == "o")
				return t.x;
		return -1;
	};

	FakePlayerMove player{ game };
	const auto start = [&](double speed) {
		player.on_ground = false;
		player.z = 100000; // Doesn't land.
		player.vz = 0;
		player.vx = speed;
		player.vy = 0;
	};

	// Different frame rates, speeds, sides and ducking have different best angles.
	for (const double dt : { 0.01, 0.004, 0.001 })
		for (const double speed : { 320.0, 600.0, 1500.0 })
			for (const int side : { FakePlayerMove::LEFT, FakePlayerMove::RIGHT })
				for (const bool ducking : { false, true }) {
					game.manager->Load("strafe-guide");
					player.dt = dt;
					player.ducking = ducking;
					const int count = static_cast<int>(0.5 / dt);

					start(speed);
					const double best = player.Strafe(count, 0, side);
					CHECK(best > 0);
					CHECK(drew("Good 100%") || drew("Good 99%"));
					CHECK(std::abs(mark() - 318) <= 1);

					start(speed);
					CHECK(player.Strafe(count, -6, side) < best);
					CHECK(drew("Too slow"));
					CHECK(mark() < 310);

					start(speed);
					CHECK(player.Strafe(count, 6, side) < best);
					CHECK(drew("Too fast"));
					CHECK(mark() > 326);
				}

	// The percentage is the part of the possible speed which the player really gained.
	{
		game.manager->Load("strafe-guide");
		player.dt = 0.01;
		player.ducking = false;
		start(600);
		const double gained = player.Strafe(60, -1);
		start(600);
		const double part = gained / player.Strafe(60, 0);
		start(600);
		player.Strafe(60, -1);
		game.Hud();
		int percent = -1;
		for (const auto& t : engine.texts)
			if (const auto space = t.text.find(' '); t.text.back() == '%')
				percent = std::atoi(t.text.c_str() + space);
		CHECK(Near(percent, part * 100, 2));
	}

	// No strafe without the keys, and the text goes away.
	for (int i = 0; i < 60; ++i)
		player.Move(0, 0);
	game.Hud();
	CHECK(engine.texts.empty());
	start(400);
	for (int i = 0; i < 60; ++i)
		player.Move(FakePlayerMove::FORWARD, 0);
	game.Hud();
	CHECK(engine.texts.empty());

	// Jumps.
	player.LandAndJump(0, false);
	CHECK(drew("1 FOG") && drew("Perfect"));
	CHECK(Near(player.Speed(), 400)); // 1 FOG has no friction.
	player.LandAndJump(1, false);
	CHECK(drew("2 FOG") && drew("Too late by 1 frame"));
	CHECK(player.Speed() < 400);
	player.LandAndJump(4, true);
	CHECK(drew("5 FOG") && drew("Too late by 4 frames"));
	// The closer press is shown.
	player.LandAndJump(-2, false, 3);
	CHECK(drew("4 FOG") && drew("Too early by 2 frames"));
	player.LandAndJump(-5, false, 2);
	CHECK(drew("3 FOG") && drew("Too late by 2 frames"));
	// An early press doesn't matter if the jump was perfect.
	player.LandAndJump(-3, false, 0);
	CHECK(drew("1 FOG") && drew("Perfect"));
	// Held from before the landing, so there's no jump.
	CHECK(!player.LandAndJump(-1, true));
	for (int i = 0; i < 60; ++i)
		player.Move(FakePlayerMove::JUMP, 0);
	CHECK(drew("No jump") && drew("Too early by 1 frame"));
	// Standing for long before the jump.
	for (int i = 0; i < 250; ++i)
		player.Move(0, 0);
	player.Move(FakePlayerMove::JUMP, 0);
	CHECK(!player.on_ground);
	game.Hud();
	CHECK(engine.texts.empty());

	// Pausing on the ground doesn't add frames.
	player.LandAndJump(-20, false, -20);
	player.on_ground = true;
	game.manager->Load("strafe-guide");
	player.on_ground = false;
	player.z = 0.1;
	player.vz = -100;
	player.old_buttons = 0;
	player.Publish(0, 0);
	player.Move(0, 0);
	CHECK(player.on_ground);
	for (int i = 0; i < 50; ++i)
		game.manager->Dispatch(Event::FRAME);
	player.Move(FakePlayerMove::JUMP, 0);
	CHECK(drew("1 FOG"));

	// Ducktap: the player is moved up without a jump.
	player.z = 0.1;
	player.vz = -100;
	player.Move(0, 0);
	player.Move(FakePlayerMove::DUCK, 0);
	player.on_ground = false;
	player.z = 18;
	player.Move(0, 0);
	CHECK(drew("2 FOG") && drew("Ducktap"));

	engine.cvars["bxt_hud_jump_guide"] = "0";
	start(600);
	player.Strafe(20, 0);
	CHECK(drew("Good") && !drew("2 FOG"));
	engine.cvars["bxt_hud_strafe_guide"] = "0";
	game.Hud();
	CHECK(engine.texts.empty());

	// Without a server and in the menu.
	engine.cvars["bxt_hud_strafe_guide"] = engine.cvars["bxt_hud_jump_guide"] = "1";
	engine.active = false;
	game.manager->Dispatch(Event::FRAME);
	game.manager->Dispatch(Event::MAP, "c1a0");
	game.Hud();
	CHECK(engine.texts.empty());
	CHECK(game.manager->GetLoaded().size() == 1);

	// The time it takes in one frame.
	engine.active = true;
	start(600);
	const auto begin = std::chrono::steady_clock::now();
	for (int i = 0; i < 1000; ++i) {
		player.Strafe(1, 0);
		game.Hud();
	}
	const std::chrono::duration<double, std::micro> time = std::chrono::steady_clock::now() - begin;
	std::cout << "Strafe guide: " << time.count() / 1000 << " microseconds per frame\n";
}

static void TestStrafeGuideStats()
{
	// Bunnyhops for some seconds and returns the distance.
	struct Run
	{
		Game game;
		FakePlayerMove player{ game };
		double distance = 0;

		Run()
		{
			game.Copy("strafe-guide");
			game.manager->SetEnabled(true);
			player.vx = 320;
			player.Publish(0, 0);
		}
		void Hop(double seconds, int fog, double degrees)
		{
			int ground = 0;
			for (int i = 0; i < seconds / player.dt; ++i) {
				ground = player.on_ground ? ground + 1 : 0;
				distance += player.Speed() * player.dt;
				const bool jump = ground == fog;
				if (player.on_ground && !jump)
					player.Move(0, 0);
				else
					player.Strafe(1, degrees, FakePlayerMove::LEFT | (jump ? FakePlayerMove::JUMP : 0));
			}
		}
		std::string Stats()
		{
			game.engine.console.clear();
			game.manager->OnCommand({ "bxt_strafe_guide_stats" });
			return game.engine.console;
		}
		// Reads the numbers of the first line with this map.
		void Lost(const char* map, double& fog, double& strafes)
		{
			const auto text = Stats();
			const auto at = text.find(std::string(map) + ": ");
			fog = strafes = -1;
			if (at != std::string::npos)
				std::sscanf(text.c_str() + text.find('(', at), "(FOG %lf s, strafes %lf s)", &fog, &strafes);
		}
	};
	double fog, strafes;

	{
		Run run;
		CHECK(run.Stats().find("There are no jumps") != std::string::npos);
	}

	Run perfect;
	perfect.Hop(5, 1, 0);
	perfect.Lost("c1a0", fog, strafes);
	CHECK(fog >= 0 && fog < 0.02 && strafes >= 0 && strafes < 0.02);
	CHECK(perfect.Stats().find("100% with 1 FOG, average 1.0 FOG, 0 too early, 0 too late, strafes 100%") != std::string::npos);

	// Compares the estimate with a perfect run which needs less time for the same distance.
	const auto real_loss = [](double seconds, double distance) {
		Run run;
		int moves = 0;
		int ground = 0;
		while (run.distance < distance) {
			ground = run.player.on_ground ? ground + 1 : 0;
			run.distance += run.player.Speed() * run.player.dt;
			run.player.Strafe(1, 0, FakePlayerMove::LEFT | (ground == 1 ? FakePlayerMove::JUMP : 0));
			++moves;
		}
		return seconds - moves * run.player.dt;
	};

	Run bad_fog;
	bad_fog.Hop(5, 4, 0);
	bad_fog.Lost("c1a0", fog, strafes);
	double real = real_loss(5, bad_fog.distance);
	std::cout << "Bad FOG: estimated " << fog << " + " << strafes << ", real " << real << "\n";
	CHECK(real > 0.2 && std::fabs(fog - real) < real * 0.35 && strafes < 0.05);

	Run bad_strafes;
	bad_strafes.Hop(5, 1, -2);
	bad_strafes.Lost("c1a0", fog, strafes);
	real = real_loss(5, bad_strafes.distance);
	std::cout << "Bad strafes: estimated " << fog << " + " << strafes << ", real " << real << "\n";
	CHECK(real > 0.2 && std::fabs(strafes - real) < real * 0.35 && fog < 0.05);

	// Stopping isn't lost time.
	Run stop;
	stop.Hop(2, 1, 0);
	for (int i = 0; i < 300; ++i)
		stop.player.Move(0, 0);
	stop.Lost("c1a0", fog, strafes);
	CHECK(fog < 0.02 && strafes < 0.02);

	// Another map, the total, saving and the timer.
	auto& game = bad_fog.game;
	game.Hud();
	CHECK(!game.engine.Drew("Last map: c1a0"));
	game.manager->Dispatch(Event::MAP, "c1a0"); // Loading a save on the same map.
	game.Hud();
	CHECK(!game.engine.Drew("Last map: c1a0"));
	game.manager->Dispatch(Event::MAP, "c1a1");
	game.Hud();
	CHECK(game.engine.Drew("Last map: c1a0") && game.engine.Drew("Time lost: 0.94 s") && game.engine.Drew("Too early: 0, too late: 6"));
	// It stays for 10 seconds, even if the game time jumps while loading.
	game.engine.time += 500;
	const auto show = [&](int frames) {
		for (int i = 0; i < frames; ++i) {
			game.engine.time += 0.125f;
			game.Hud();
		}
		return game.engine.Drew("Last map: c1a0");
	};
	CHECK(show(78));
	CHECK(!show(4));
	// Nothing happened on this map. Then it's turned off.
	game.manager->Dispatch(Event::MAP, "c1a2");
	CHECK(!show(1) && !game.engine.Drew("Last map: c1a1"));
	game.manager->Dispatch(Event::MAP, "c1a0");
	game.manager->Dispatch(Event::MAP, "c1a1");
	CHECK(show(1));
	game.engine.cvars["bxt_hud_strafe_guide_map_stats"] = "0";
	CHECK(!show(1));
	bad_fog.player.Publish(0, 0);
	bad_fog.Hop(3, 3, 0);
	const auto text = bad_fog.Stats();
	CHECK(text.find("c1a0: ") < text.find("c1a1: ") && text.find("c1a1: ") < text.find("All maps: "));
	std::cout << text;
	std::string file;
	const auto path = game.folder / "strafe-guide" / "stats.txt";
	game.engine.console.clear();
	game.manager->Dispatch(Event::TIMER, "stop");
	CHECK(game.engine.console.empty());
	game.engine.cvars["bxt_strafe_guide_stats_auto"] = "1";
	game.manager->Dispatch(Event::TIMER, "stop");
	CHECK(game.engine.Has("All maps: ") && !ReadFile(path, file));
	game.engine.cvars["bxt_strafe_guide_stats_auto"] = "2";
	game.manager->Dispatch(Event::TIMER, "stop");
	CHECK(ReadFile(path, file) && file.find("BXT timer 1:01.500") != std::string::npos && file.find("All maps: ") != std::string::npos);

	// The settings and the stats are both in the plugin's folder, and stay there after restarting the game.
	game.manager->OnEngineUnload();
	game.engine.cvars.clear();
	game.engine.commands.clear();
	game.manager = std::make_unique<Manager>(game.engine, game.folder);
	game.manager->Restore();
	CHECK(game.manager->AnyLoaded() && game.engine.cvars["bxt_strafe_guide_stats_auto"] == "2");
	std::string after;
	CHECK(ReadFile(path, after) && after == file);

	game.manager->Dispatch(Event::TIMER, "reset");
	CHECK(bad_fog.Stats().find("There are no jumps") != std::string::npos);
	CHECK(game.manager->AnyLoaded());

	// Scrolling: presses every this many frames.
	const auto scroll = [](int every, int count, int length = 1) {
		Run run;
		run.player.on_ground = false;
		run.player.z = 100000;
		for (int i = 0; i < every * count + 20; ++i)
			run.player.Move(i < every * count && i % every < length ? FakePlayerMove::JUMP : 0, 0);
		run.game.Hud();
		std::string result;
		for (const auto& t : run.game.engine.texts)
			result += t.text + "\n";
		return result;
	};
	CHECK(scroll(2, 10) == "Scroll good\n50 per second\n");
	CHECK(scroll(3, 10) == "Scroll good\n33 per second\n");
	CHECK(scroll(6, 10) == "Scroll too slow\n17 per second\n");
	CHECK(scroll(4, 10, 3) == "Scroll too fast\n76 per second, 20 of 30 ignored\n");
	CHECK(scroll(2, 2).empty()); // Too short.
	CHECK(scroll(12, 5, 8).empty()); // A key.
	CHECK(scroll(1, 50).empty()); // Holding a key.
}

// Memory of a fake server library with the functions and objects that the plugin looks for. The state is the offset
// of m_MonsterState, which is different in the versions of the game.
static void TestHlinspect(uint32_t state, uint8_t active_sound)
{
	Game game;
	auto& engine = game.engine;
	std::vector<uint8_t> memory(0x20000);
	const auto base = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(memory.data()));
	engine.memory = reinterpret_cast<uintptr_t>(memory.data());
	engine.memory_size = memory.size();
	const auto put = [&](uint32_t offset, auto value) { std::memcpy(&memory[offset], &value, sizeof(value)); };
	const auto put_vector = [&](uint32_t offset, Vec3 value) { put(offset, value); };
	const auto code = [&](uint32_t offset, std::initializer_list<int> bytes) {
		for (const int byte : bytes)
			memory[offset++] = static_cast<uint8_t>(byte);
	};

	// CBaseMonster::ChangeSchedule.
	code(0x1000, { 0x8B, 0x44, 0x24, 0x04, 0x33, 0xD2, 0x89, 0x81 });
	put(0x1008, state + 0xc);
	for (const uint32_t i : { 0, 1, 2, 3 }) {
		code(0x100C + i * 6, { 0x89, 0x91 });
		put(0x100E + i * 6, std::array<uint32_t, 4>{ state + 0x10, state + 8, 0xF0, 0x268 }[i]);
	}
	// CBaseMonster::RouteNew.
	code(0x1100, { 0x33, 0xC0, 0x89, 0x81, 0, 0, 0, 0, 0x89, 0x81, 0, 0, 0, 0, 0xC3, 0x90, 0x8B, 0x81, 0, 0, 0, 0, 0xC1, 0xE0, 0x04 });
	put(0x1104, state + 0x14 + 0xc);
	put(0x110A, state + 0x98);
	// CSoundEnt::ActiveList.
	code(0x1200, { 0xA1, 0, 0, 0, 0, 0x85, 0xC0, 0x75, 0x04, 0x83, 0xC8, 0xFF, 0xC3, 0x8B, 0x40, active_sound, 0xC3 });
	put(0x1201, base + 0x2000);

	// Two sounds, the second one is the last.
	put(0x2000, base + 0x3000);
	put(0x3000 + active_sound, 5);
	const auto pool = 0x3000 + active_sound + 12;
	put_vector(pool + 5 * 0x20, { 1, 2, 3 });
	put(pool + 5 * 0x20 + 0xc, 1 | 32);
	put(pool + 5 * 0x20 + 0x18, 0);
	put_vector(pool, { 4, 5, 6 });
	put(pool + 0xc, 4);
	put(pool + 0x18, -1);

	// A monster in a script, with a schedule and a route of two points.
	const uint32_t monster = 0x5000, script = 0x6000;
	put(monster + state, 2);
	put(monster + state + 0xc, base + 0x7000);
	put(monster + state + 0x10, 1);
	put(monster + state + 0x124, base + script);
	put(monster + state + 0xb0, 5);
	put(monster + state + 0x98, 1);
	const auto route = monster + state + 0x14;
	put(route + 0xc, 1);
	put_vector(route + 0x10, { 10, 0, 0 });
	put(route + 0x1c, 1 << 5);
	put_vector(route + 0x20, { 20, 0, 0 });
	put(route + 0x2c, 1 << 7);
	put(route + 0x3c, 1 << 7);
	put(0x7000, base + 0x7100);
	put(0x7004, 2);
	put(0x7010, base + 0x7200);
	put(0x7108, 18);
	put(0x710C, 0.5f);
	std::memcpy(&memory[0x7200], "Chase Enemy", 12);
	put(script + state + 0x13c, 64.0f);
	put(script + state + 0x158, 1);

	// Three nodes with two links, one of them through a door.
	engine.world_graph = base + 0x8000;
	put(0x8000 + 0xc, base + 0x9000);
	put(0x8000 + 0x10, base + 0xA000);
	put(0x8000 + 0x18, 3);
	put(0x8000 + 0x1c, 2);
	for (const uint32_t i : { 0, 1, 2 })
		put_vector(0x9000 + i * 0x58, { i * 100.0f, 0, 0 });
	put(0xA004, 1);
	put(0xA018, 1);
	put(0xA01C, 2);
	put(0xA020, base + 0xB000);

	engine.entities.resize(6);
	engine.entities[1].Set(Field::classname, "player").Set(Field::origin, Vec3{});
	engine.entities[2].Set(Field::classname, "monster_scientist").Set(Field::origin, Vec3{ 5, 6, 7 })
		.Set(Field::angles, Vec3{ 0, 90, 0 }).Set(Field::mins, Vec3{ -16, -16, 0 }).Set(Field::maxs, Vec3{ 16, 16, 72 })
		.SetAddress(Field::private_data, base + monster);
	engine.entities[3].Set(Field::classname, "scripted_sequence").Set(Field::targetname, "script").Set(Field::origin, Vec3{ 9, 9, 9 })
		.SetAddress(Field::private_data, base + script);
	engine.entities[4].Set(Field::classname, "func_door").Set(Field::origin, Vec3{}).Set(Field::mins, Vec3{}).Set(Field::maxs, Vec3{ 1, 1, 1 })
		.SetAddress(Field::entvars, base + 0xB000);
	engine.entities[5].Set(Field::classname, "info_bigmomma").Set(Field::origin, Vec3{});

	game.Copy("hlinspect");
	game.manager->SetEnabled(true);
	CHECK(engine.Has("Loaded plugin hlinspect 1.0."));
	game.Hud();
	game.World();
	CHECK(engine.texts.empty() && engine.drawn.empty());

	engine.trace.entity = 3;
	game.manager->OnCommand({ "hli_npc_track_add" });
	CHECK(engine.Has("Aim at a monster."));
	engine.trace.entity = 2;
	game.manager->OnCommand({ "hli_npc_track_add" });
	game.manager->OnCommand({ "hli_npc_track_add" });
	game.Hud();
	CHECK(engine.texts.size() == 7);
	CHECK(engine.Drew("State: Combat") && engine.Drew("Schedule: Chase Enemy") && engine.Drew("Task: RunPath (0.5)"));
	CHECK(engine.Drew("0 90") && engine.Drew("5 6 7") && engine.Drew("Interruptible") && engine.Drew("In PVS"));
	engine.console.clear();
	game.manager->OnCommand({ "hli_npc_track_list" });
	CHECK(engine.console == "2: monster_scientist\n");
	game.manager->OnCommand({ "hli_npc_track_del" });

	engine.cvars["hli_sounds"] = "1";
	game.Hud();
	CHECK(engine.texts.size() == 2 && engine.Drew("Combat Danger") && engine.Drew("Player"));
	engine.cvars["hli_sounds"] = "0";

	const auto lines = [&] {
		std::vector<Vec3> found;
		for (const auto& drawn : engine.drawn)
			if (drawn.primitive == Primitive::LINES)
				found.insert(found.end(), drawn.vertices.begin(), drawn.vertices.end());
		return found;
	};
	engine.cvars["hli_routes"] = "1";
	game.World();
	CHECK(lines().size() == 4 && lines()[0].x == 5 && lines()[1].x == 10 && lines()[2].x == 10 && lines()[3].x == 20);
	engine.cvars["hli_routes"] = "0";

	engine.cvars["hli_sound_links"] = "1";
	game.World();
	CHECK(lines().size() == 2 && lines()[0].x == 5 && lines()[1].x == 1 && lines()[1].z == 3);
	engine.cvars["hli_sound_links"] = "0";

	engine.cvars["hli_nodes"] = "1";
	game.World();
	CHECK(lines().size() == 4 && lines()[1].x == 100 && lines()[3].x == 200);
	// Two parts for each of the three nodes, the links and the door.
	const auto with_links = engine.drawn.size();
	engine.cvars["hli_node_links"] = "0";
	game.World();
	CHECK(engine.drawn.size() == 6 && with_links == 8);
	engine.cvars["hli_nodes"] = "0";

	engine.cvars["hli_cine"] = "1";
	game.World();
	CHECK(lines().size() == 2 && lines()[0].x == 9 && lines()[1].x == 5);
	// Upside down, because it's interruptible.
	CHECK(engine.drawn[0].vertices[0].z == 29 && engine.drawn[1].vertices[0].z == 9);
	const auto without_radius = engine.drawn.size();
	game.manager->OnCommand({ "hli_cine_radius_nearest_add" });
	CHECK(engine.Has("Showing the radius of 3: scripted_sequence - script"));
	game.World();
	CHECK(engine.drawn.size() > without_radius);
	float top = 0;
	for (const auto& drawn : engine.drawn)
		for (const auto& vertex : drawn.vertices)
			top = std::max(top, vertex.z);
	CHECK(Near(top, 9 + 64));
	game.manager->OnCommand({ "hli_cine_radius_nearest_del" });
	game.World();
	CHECK(engine.drawn.size() == without_radius);
	game.manager->OnCommand({ "hli_cine_radius_all" });
	game.World();
	CHECK(engine.drawn.size() > without_radius);
	game.manager->OnCommand({ "hli_cine_radius_clear" });
	engine.cvars["hli_cine"] = "0";

	engine.cvars["hli_bbox"] = "1";
	engine.cvars["hli_bigmomma"] = "1";
	game.World();
	CHECK(engine.drawn.size() == 3);
	engine.console.clear();
	game.manager->OnCommand({ "hli_status" });
	CHECK(engine.Has("Monsters: Half-Life, m_MonsterState at 0x") && engine.Has("Routes: found") && engine.Has("Sounds: found"));

	// Everything on with broken pointers, with an unknown game library and without a server.
	for (const auto name : { "nodes", "node_links", "cine", "routes", "sounds", "sound_links" })
		engine.cvars["hli_" + std::string(name)] = "1";
	game.manager->OnCommand({ "hli_npc_track_add" });
	const auto all = [&] {
		game.Hud();
		game.World();
		CHECK(game.manager->AnyLoaded());
		if (!game.manager->AnyLoaded())
			std::cout << engine.console;
	};
	std::fill(memory.begin() + 0x2000, memory.end(), 0xFF);
	all();
	std::fill(memory.begin() + 0x2000, memory.end(), 0x7F);
	all();
	std::fill(memory.begin(), memory.end(), 0);
	engine.memory_size -= 0x1000;
	engine.console.clear();
	all();
	all();
	CHECK(engine.console.find("isn't supported") != std::string::npos);
	CHECK(engine.console.find("isn't supported") == engine.console.rfind("isn't supported"));
	engine.active = false;
	all();
	for (const auto name : { "npc_track_add", "npc_track_list", "npc_track_del", "cine_radius_nearest_add", "cine_radius_nearest_del", "status" })
		game.manager->OnCommand({ "hli_" + std::string(name) });
	CHECK(game.manager->AnyLoaded());
	if (!game.manager->AnyLoaded())
		std::cout << engine.console;
}

static void TestNative()
{
	Game game;
	auto& engine = game.engine;
	#ifdef _WIN32
	const std::string name = "native-example/plugin.dll";
	#else
	const std::string name = "native-example/plugin.so";
	#endif
	fs::create_directories(game.folder / "native-example");
	fs::copy_file(NATIVE_LIBRARY, game.folder / name);
	game.Write("broken/" + name.substr(name.find('/') + 1), "not a library");

	game.manager->SetEnabled(true);
	CHECK(engine.Has("Loaded plugin native-example."));
	CHECK(engine.Has("Plugin broken was turned off because of an error"));

	engine.player.velocity = { 3, 4, 0 };
	game.Hud();
	CHECK(engine.Drew("Speed: 5.0") && engine.Drew("Best: 5.0"));
	engine.player.velocity = {};
	game.Hud();
	CHECK(engine.Drew("Speed: 0.0") && engine.Drew("Best: 5.0"));
	game.manager->OnCommand({ "bxt_native_example_reset" });
	CHECK(engine.Has("The best speed was reset."));
	game.Hud();
	CHECK(engine.Drew("Best: 0.0"));
	engine.cvars["bxt_native_example_enabled"] = "0";
	game.Hud();
	CHECK(engine.texts.empty());

	CHECK(game.manager->Unload("native-example"));
	CHECK(game.manager->Load("native-example"));
	game.manager->OnEngineUnload();
	CHECK(!game.manager->AnyLoaded());
}

// How long the plugins take in a frame of a big map.
static void MeasureTime()
{
	Game game;
	auto& engine = game.engine;
	game.Copy("tankfird");
	engine.entities.resize(900);
	for (auto& entity : engine.entities)
		entity.Set(Field::classname, "func_wall").Set(Field::targetname, "name");
	game.manager->SetEnabled(true);
	engine.cvars["bxt_hud_entities_range"] = "1";

	constexpr int FRAMES = 300;
	const auto start = std::chrono::steady_clock::now();
	for (int i = 0; i < FRAMES; ++i)
		game.Hud();
	const std::chrono::duration<double, std::micro> time = std::chrono::steady_clock::now() - start;
	CHECK(!engine.texts.empty());
	std::cout << "Listing 900 entities: " << time.count() / FRAMES << " microseconds per frame\n";
}

int main()
{
	TestManager();
	TestRemembering();
	TestVariables();
	TestDecimalComma();
	TestAll();
	TestConflicts();
	TestSandbox();
	TestApi();
	TestMemory();
	TestFiles();
	TestCameraViews();
	TestCamera();
	TestSpeedMeter();
	TestTankfird();
	TestStrafeGuide();
	TestStrafeGuideStats();
	TestHlinspect(0x138, 0x24); // WON.
	TestHlinspect(0x16c, 0x58); // Steam.
	TestHlinspect(0x160, 0x58); // A version with other offsets.
	TestNative();
	MeasureTime();
	std::cout << checks - failures << " of " << checks << " checks passed\n";
	return failures != 0;
}
// [Plugins] Added end.
