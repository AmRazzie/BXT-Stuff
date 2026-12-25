// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
#pragma once

#include <memory>

#include "bxt_plugin.h"
#include "plugin.hpp"

namespace Plugins
{
	// A plugin in a dynamic library, see bxt_plugin.h.
	class NativePlugin : public Plugin
	{
	public:
		NativePlugin(Manager& manager, Info info);
		~NativePlugin() override;

		bool Load(std::string& error) override;
		bool OnEvent(Event event, const char* text, std::string& error) override;
		bool OnCommand(int handler, const std::vector<std::string>& args, std::string& error) override;

	private:
		friend struct NativeApi;

		struct EventHandler
		{
			bxt_event_fn function;
			void* user;
		};
		struct CommandHandler
		{
			bxt_command_fn function;
			void* user;
		};
		struct Hook
		{
			void* target;
			void* original;
			void** out;
		};

		bxt_plugin* Handle() { return reinterpret_cast<bxt_plugin*>(this); }

		void* library = nullptr;
		std::array<std::vector<EventHandler>, static_cast<size_t>(Event::COUNT)> handlers;
		std::vector<CommandHandler> commands;
		std::vector<std::unique_ptr<Hook>> hooks;
	};
}
// [Plugins] Added end.
