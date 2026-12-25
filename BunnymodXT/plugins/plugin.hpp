// [Plugins] Added: this whole file is new, it isn't in the original Bunnymod XT.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "engine.hpp"

namespace Plugins
{
	class Manager;

	// For both scripts and native plugins. Increase it when adding something to either.
	constexpr int API_VERSION = 1;

	enum class Event
	{
		HUD,    // Drawing the HUD.
		WORLD,  // Drawing the transparent part of the world.
		FRAME,  // Every client frame.
		MAP,    // The server has loaded a map. The text is its name.
		TIMER,  // The BXT timer has changed. The text is "start", "stop" or "reset".
		STUCK,  // The player is stuck during the player movement.
		UNLOAD, // The plugin is about to be unloaded.
		COUNT
	};

	// Returns Event::COUNT if there's no such event.
	Event EventByName(const std::string& name);

	enum class Type
	{
		SCRIPT,
		NATIVE,
	};

	// What's known about a plugin from its folder, without loading it.
	struct Info
	{
		std::string name; // Folder name.
		std::string prefix; // What its variables and commands start with, for example bxt_speed_meter_.
		std::filesystem::path folder;
		std::filesystem::path entry;
		Type type = Type::SCRIPT;
		std::string version;
		std::string author;
		std::string description;
		std::string error; // Why it can't be loaded.
	};

	class Plugin
	{
	public:
		Plugin(Manager& manager, Info info);
		virtual ~Plugin() = default;

		// These return false if the plugin has failed, with the reason in error.
		virtual bool Load(std::string& error) = 0;
		virtual bool OnEvent(Event event, const char* text, std::string& error) = 0;
		virtual bool OnCommand(int handler, const std::vector<std::string>& args, std::string& error) = 0;

		// For the variables and commands. Returns an empty string if the name isn't allowed.
		std::string FullName(const std::string& name, bool command) const;
		IEngine& Engine() const;

		const Info info;
		// Of all files loaded by the plugin.
		uint64_t hash;

	protected:
		void AddToHash(const std::string& contents);

		Manager& manager;
	};

	bool ReadFile(const std::filesystem::path& path, std::string& contents);
	// Pattern is hexadecimal bytes separated by spaces, with ?? for any byte. Returns 0 if it's not found.
	// Returns false if the pattern is malformed.
	bool FindPattern(IEngine& engine, const std::string& module, const std::string& pattern, uintptr_t& address);
}
