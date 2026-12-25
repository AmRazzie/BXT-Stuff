// [Plugins] Added: this whole file is new, it isn't in the original Bunnymod XT.
#pragma once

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

		// Loads a plugin, or reloads it if it's already loaded.
		bool Load(const std::string& name);
		// The plugin stays unloaded, also after restarting the game, until it's loaded with Load().
		bool Unload(const std::string& name);
		void PrintList();
		bool AnyLoaded() const { return !entries.empty(); }

		void Dispatch(Event event, const char* text = "");
		// The first argument is the command name.
		void OnCommand(const std::vector<std::string>& args);

		// Forgets the commands, for when the engine with everything registered in it goes away.
		void OnEngineUnload();

		// Used by the plugins.
		bool AddCommand(Plugin& plugin, const std::string& full_name, int handler);
		IEngine& Engine() const { return engine; }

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
		};
		struct Command
		{
			Plugin* plugin = nullptr; // Null after the plugin is unloaded.
			int handler = 0;
		};

		std::vector<Info> Scan() const;
		Info ReadInfo(const std::filesystem::path& folder) const;
		bool Load(const Info& info);
		void LoadAll();
		// Unloads the plugin if it's loaded, without remembering it.
		bool Remove(const std::string& name);
		void UnloadEntry(Entry& entry);
		void Fail(Entry& entry, const std::string& error);
		// Unloads the failed plugins once none of their code is running.
		void Sweep();
		Entry* Find(const std::string& name);
		void UnloadAll();
		void Print(const std::string& text);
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
		std::unordered_map<std::string, Command> commands;
		std::map<std::string, std::string> errors; // By plugin name, for the list.
	};
}
