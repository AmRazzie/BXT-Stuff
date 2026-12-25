// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
#pragma once

#include <string>
#include <vector>

// Lets native plugins put their own functions in front of the ones that Bunnymod XT hooks.
//
// The game calls HOOKED_name() of Bunnymod XT. When a plugin has a detour for it, that is called first, and the
// detour decides whether to call Bunnymod XT's code. HOOK_DECL and HOOK_DEF in stdafx.hpp make a HookPoint for every
// hook, so none of them needs its own code.

namespace Plugins
{
	class HookPoint
	{
	public:
		HookPoint(const char* class_name, const char* name, void* bxt, void* (*original)());

		// The first detour, or nullptr when there are no plugins for this function.
		void* detour = nullptr;

	private:
		friend class HookPoints;

		struct Detour
		{
			const void* owner;
			void* function;
			void** next; // Where the plugin keeps the function to call after its own.
		};

		void Link();

		const char* const class_name;
		const char* const name;
		void* const bxt; // Runs Bunnymod XT's code, and the game's function from there.
		void* (*const original)(); // The game's function, or nullptr if it wasn't found.
		std::vector<Detour> detours; // From the last one that is called to the first one.
		HookPoint* const next_point;
	};

	// Names have the module and the function, such as "client:V_CalcRefdef", "engine:R_Clear" or "server:PM_Move".
	class HookPoints
	{
	public:
		// Returns false if there's no such hook in this version of Bunnymod XT, or the owner already has one there.
		static bool Add(const void* owner, const std::string& name, void* function, void** next);
		static bool Remove(const void* owner, const std::string& name);
		static void RemoveAll(const void* owner);
		// The game's function without Bunnymod XT's code, or nullptr if this version of the game doesn't have it or its
		// library isn't loaded yet.
		static void* Original(const std::string& name);

	private:
		friend class HookPoint;

		static HookPoint* Find(const std::string& name);
		static HookPoint* first;
	};
}

// Used by HOOK_DECL.
#define PLUGINS_HOOK_DECL(ret, call, name, ...) \
	public: \
		static ret call PLUGINS_BXT_##name(__VA_ARGS__); \
		static void* PLUGINS_ORIG_##name();

// Used by HOOK_DEF, the parameters and the arguments are in parentheses.
#define PLUGINS_HOOK_DEF(class, ret, call, name, parameters, arguments) \
	ret call class::PLUGINS_BXT_##name parameters { \
		return class::GetInstance().HOOKED_##name##_Func arguments; \
	} \
	void* class::PLUGINS_ORIG_##name() { \
		return reinterpret_cast<void*>(class::GetInstance().ORIG_##name); \
	} \
	static Plugins::HookPoint class##_##name##_hook_point(#class, #name, \
		reinterpret_cast<void*>(&class::PLUGINS_BXT_##name), &class::PLUGINS_ORIG_##name);

#define PLUGINS_HOOK_CALL(class, name, arguments) \
	if (class##_##name##_hook_point.detour) \
		return reinterpret_cast<_##name>(class##_##name##_hook_point.detour) arguments;
// [Plugins] Added end.
