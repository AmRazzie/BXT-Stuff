// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
#include "../stdafx.hpp"

#include "hook_points.hpp"

namespace Plugins
{
	// The hook points are made before main() in any order, so this can't need a constructor.
	HookPoint* HookPoints::first = nullptr;

	HookPoint::HookPoint(const char* class_name, const char* name, void* bxt, void* (*original)())
		: class_name(class_name)
		, name(name)
		, bxt(bxt)
		, original(original)
		, next_point(HookPoints::first)
	{
		HookPoints::first = this;
	}

	void HookPoint::Link()
	{
		void* next = bxt;
		for (const auto& entry : detours) {
			*entry.next = next;
			next = entry.function;
		}
		detour = detours.empty() ? nullptr : next;
	}

	HookPoint* HookPoints::Find(const std::string& name)
	{
		static const std::pair<const char*, const char*> modules[] = {
			{ "engine:", "HwDLL" }, { "client:", "ClientDLL" }, { "server:", "ServerDLL" }, { "sdl:", "SDL" },
		};
		for (const auto& module : modules) {
			const auto length = std::strlen(module.first);
			if (name.compare(0, length, module.first))
				continue;
			for (auto point = first; point; point = point->next_point)
				if (!std::strcmp(point->class_name, module.second) && name.compare(length, std::string::npos, point->name) == 0)
					return point;
		}
		return nullptr;
	}

	bool HookPoints::Add(const void* owner, const std::string& name, void* function, void** next)
	{
		const auto point = Find(name);
		if (!point || !function || !next)
			return false;
		for (const auto& entry : point->detours)
			if (entry.owner == owner)
				return false;

		point->detours.push_back({ owner, function, next });
		point->Link();
		return true;
	}

	bool HookPoints::Remove(const void* owner, const std::string& name)
	{
		const auto point = Find(name);
		if (!point)
			return false;
		const auto it = std::find_if(point->detours.begin(), point->detours.end(), [&](const auto& entry) {
			return entry.owner == owner;
		});
		if (it == point->detours.end())
			return false;

		// The plugin can still be inside of its detour, so what it calls next has to stay valid.
		*it->next = point->bxt;
		point->detours.erase(it);
		point->Link();
		return true;
	}

	void HookPoints::RemoveAll(const void* owner)
	{
		for (auto point = first; point; point = point->next_point)
			for (const auto& entry : point->detours)
				if (entry.owner == owner) {
					*entry.next = point->bxt;
					point->detours.erase(point->detours.begin() + (&entry - point->detours.data()));
					point->Link();
					break;
				}
	}

	void* HookPoints::Original(const std::string& name)
	{
		const auto point = Find(name);
		return point ? point->original() : nullptr;
	}
}
// [Plugins] Added end.
