// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
#pragma once

#include <chrono>
#include <map>

#include "plugin.hpp"

struct lua_State;

namespace Plugins
{
	// A plugin written in Luau, running in its own virtual machine without access to files or other programs.
	class ScriptPlugin : public Plugin
	{
	public:
		ScriptPlugin(Manager& manager, Info info);
		~ScriptPlugin() override;

		bool Load(std::string& error) override;
		bool OnEvent(Event event, const char* text, std::string& error) override;
		bool OnCommand(int handler, const std::vector<std::string>& args, std::string& error) override;

	private:
		friend struct ScriptApi;

		static void* Allocate(void* self, void* pointer, size_t old_size, size_t new_size);
		static void Interrupt(lua_State* L, int gc);

		bool LoadUnprotected(std::string& error);
		bool CallEventHandler(int function, Event event, const char* text, std::string& error);
		// Calls the function with the arguments, both on the stack.
		bool Call(int arguments, int results, std::chrono::milliseconds limit, std::string& error);
		// Compiles a file from the plugin's folder and pushes it as a function, or an error message.
		bool Compile(lua_State* L, const std::filesystem::path& path, const std::string& name);

		lua_State* L = nullptr; // The main state, where the libraries are.
		lua_State* thread = nullptr; // Where the plugin runs, with its own globals.
		size_t memory = 0;
		std::chrono::steady_clock::time_point deadline;
		std::chrono::milliseconds current_limit{ 0 };

		std::array<std::vector<int>, static_cast<size_t>(Event::COUNT)> handlers; // References to functions.
		std::vector<int> commands; // Same.
		Event current_event = Event::COUNT;
		std::vector<Vec3> vertices; // Kept between the calls to not allocate it every time.
	};
}
// [Plugins] Added end.
