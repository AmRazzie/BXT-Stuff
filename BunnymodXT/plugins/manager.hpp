// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "plugin.hpp"

namespace Plugins
{
	// Finds plugins in the folder, loads and unloads them and passes events and commands to them.
	// Everything happens on the game's main thread.
	class Manager
	{
	public:
		Manager(IEngine& engine, std::filesystem::path folder);
		~Manager();

		// Turns the plugins on if they were on when the game was closed. Does nothing after the first call.
		void Restore();
		// Turning the plugins on loads everything in the folder except for the plugins the player has unloaded.
		// Turning them off unloads everything. Both are remembered for the next time the game is started.
		void SetEnabled(bool enable);
		bool IsEnabled() const { return enabled; }

		// In the three functions below the name can also be "all".
		// Loads a plugin, or reloads it if it's already loaded.
		bool Load(const std::string& name);
		// The plugin stays unloaded, also after restarting the game, until it's loaded with Load().
		bool Unload(const std::string& name);
		// Sets all variables of the plugin to their default values.
		void Reset(const std::string& name);
		void PrintList();
		bool AnyLoaded() const { return !entries.empty(); }

		void Dispatch(Event event, const char* text = "");
		// The first argument is the command name.
		void OnCommand(const std::vector<std::string>& args);

		// Forgets the commands, for when the engine with everything registered in it goes away.
		void OnEngineUnload();

		// Used by the plugins.
		// Names of commands and variables belong to one loaded plugin at a time. If another plugin wants one, it isn't
		// loaded, and the player chooses which of the two to disable. These return false or null with the reason in
		// error.
		bool AddCommand(Plugin& plugin, const std::string& name, int handler, std::string& error);
		CVar* AddCVar(Plugin& plugin, const std::string& name, const std::string& default_value, std::string& error);
		IEngine& Engine() const { return engine; }
		// The text that a loaded plugin shares with the others, or null.
		const std::string* Shared(const std::string& name);

		struct Loaded
		{
			std::string name;
			std::string version;
			uint64_t hash;
		};
		std::vector<Loaded> GetLoaded() const;

		// Called after a plugin is loaded or unloaded.
		std::function<void(const Loaded& plugin, bool loaded)> on_change;

	private:
		struct Entry
		{
			std::unique_ptr<Plugin> plugin;
			bool loaded = false; // Whether it has finished loading.
			bool failed = false;

			struct Variable
			{
				CVar* cvar;
				std::string default_value;
			};
			std::map<std::string, Variable> variables; // By name.
			std::map<std::string, std::string> saved; // Changed values from the plugin's settings file, by name.
			bool save_failed = false;
		};
		struct Command
		{
			Plugin* plugin = nullptr; // Null after the plugin is unloaded.
			int handler = 0;
		};
		struct Conflict
		{
			std::string plugin; // The one that couldn't be loaded.
			std::string other; // The loaded one.
			std::string name; // What both of them use.
		};

		std::vector<Info> Scan() const;
		Info ReadInfo(const std::filesystem::path& folder) const;
		bool Load(const Info& info);
		void LoadAll();
		void LoadEverything();
		void UnloadEverything();
		// Unloads the plugin if it's loaded, without remembering it.
		bool Remove(const std::string& name);
		void UnloadEntry(Entry& entry);
		void Fail(Entry& entry, const std::string& error);
		bool Claim(Plugin& plugin, const std::string& name, std::string& error);
		// Loads the plugins that were waiting for a plugin which isn't loaded anymore, and asks about the rest.
		void ResolveConflicts();
		void PrintConflict();
		void Choose(int number);
		// Unloads the failed plugins once none of their code is running.
		void Sweep();
		void SweepAndResolve();
		Entry* Find(const std::string& name);
		void UnloadAll();
		void Print(const std::string& text);
		// Every plugin has a file in its folder with the variables that aren't at their default values.
		void ReadVariables(Entry& entry);
		void SaveVariables(Entry& entry);
		void ReadSettings();
		void SaveSettings(bool enable_next_time);

		IEngine& engine;
		const std::filesystem::path folder;
		bool enabled = false;
		bool restored = false;
		bool enable_at_start = false; // Whether Restore() turns the plugins on.
		std::set<std::string> unloaded; // Lowercase names of the plugins that the player has unloaded.
		int depth = 0; // How many calls into plugins are running.
		std::vector<std::unique_ptr<Entry>> entries;
		std::unordered_map<std::string, Command> commands; // By lowercase name.
		std::unordered_map<std::string, Plugin*> names; // Lowercase names of the commands and variables in use.
		// Which plugin the value of a variable comes from, by lowercase name. Variables stay in the engine with their
		// values after the plugin is unloaded.
		std::unordered_map<std::string, std::string> value_owners;
		std::chrono::steady_clock::time_point last_save;
		std::unique_ptr<Conflict> new_conflict; // From the plugin that is running now.
		std::vector<Conflict> conflicts; // The player is asked about the first one.
		bool choices_registered = false;
		std::map<std::string, std::string> errors; // By plugin name, for the list.
	};
}
// [Plugins] Added end.
