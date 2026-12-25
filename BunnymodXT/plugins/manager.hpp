// [Plugins] Added: this whole file is new, it isn't in the original Bunnymod XT.
#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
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

		// Turning the plugins on loads everything in the folder, turning them off unloads everything.
		void SetEnabled(bool enable);
		bool IsEnabled() const { return enabled; }

		// Loads a plugin, or reloads it if it's already loaded.
		bool Load(const std::string& name);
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
		void UnloadEntry(Entry& entry);
		void Fail(Entry& entry, const std::string& error);
		// Unloads the failed plugins once none of their code is running.
		void Sweep();
		Entry* Find(const std::string& name);
		void UnloadAll();
		void Print(const std::string& text);

		IEngine& engine;
		const std::filesystem::path folder;
		bool enabled = false;
		int depth = 0; // How many calls into plugins are running.
		std::vector<std::unique_ptr<Entry>> entries;
		std::unordered_map<std::string, Command> commands;
		std::map<std::string, std::string> errors; // By plugin name, for the list.
	};
}
