// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
#include "../stdafx.hpp"

#include "manager.hpp"

#include <rapidjson/document.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

#include "native_plugin.hpp"
#include "script_plugin.hpp"

namespace Plugins
{
	namespace fs = std::filesystem;

	namespace
	{
		constexpr char SETTINGS_NAME[] = "settings.json";
		constexpr char ALL[] = "all";
		constexpr char SCRIPT_NAME[] = "main.lua";
		#ifdef _WIN32
		constexpr char LIBRARY_NAME[] = "plugin.dll";
		constexpr char OTHER_LIBRARY_NAME[] = "plugin.so";
		constexpr char THIS_SYSTEM[] = "Windows";
		#else
		constexpr char LIBRARY_NAME[] = "plugin.so";
		constexpr char OTHER_LIBRARY_NAME[] = "plugin.dll";
		constexpr char THIS_SYSTEM[] = "Linux";
		#endif

		bool Exists(const fs::path& path)
		{
			std::error_code ec;
			return fs::is_regular_file(path, ec);
		}
	}

	Manager::Manager(IEngine& engine, fs::path folder)
		: engine(engine)
		, folder(std::move(folder))
	{
		ReadSettings();
	}

	Manager::~Manager() = default;

	void Manager::Print(const std::string& text)
	{
		engine.Print(text + "\n");
	}

	Info Manager::ReadInfo(const fs::path& folder) const
	{
		Info info;
		info.folder = folder;
		info.name = folder.filename().u8string();

		for (const unsigned char c : info.name) {
			if (c >= 0x80 || (!std::isalnum(c) && c != '_' && c != '-')) {
				info.error = "the folder name can only have letters, digits, - and _";
				return info;
			}
		}
		if (Lower(info.name) == ALL) {
			info.error = "the commands use this name for all plugins, so rename the folder";
			return info;
		}

		const bool script = Exists(folder / SCRIPT_NAME);
		const bool library = Exists(folder / LIBRARY_NAME);
		if (script && library) {
			info.error = std::string("it has both ") + SCRIPT_NAME + " and " + LIBRARY_NAME;
			return info;
		}
		if (!script && !library) {
			if (Exists(folder / OTHER_LIBRARY_NAME)) {
				info.type = Type::NATIVE;
				info.error = std::string("it has no version for ") + THIS_SYSTEM;
				return info;
			}

			info.error = std::string("there's no ") + SCRIPT_NAME + " or " + LIBRARY_NAME + " in its folder";
			// Extracting an archive often makes a folder inside a folder.
			std::error_code ec;
			for (const auto& inner : fs::directory_iterator(folder, ec))
				if (Exists(inner.path() / SCRIPT_NAME) || Exists(inner.path() / LIBRARY_NAME)) {
					info.error += ". Move " + inner.path().filename().u8string() + " from it to bxt_plugins";
					break;
				}
			return info;
		}
		info.type = script ? Type::SCRIPT : Type::NATIVE;
		info.entry = folder / (script ? SCRIPT_NAME : LIBRARY_NAME);

		std::string json;
		if (ReadFile(folder / "plugin.json", json)) {
			rapidjson::Document document;
			document.Parse<rapidjson::kParseCommentsFlag | rapidjson::kParseTrailingCommasFlag>(json.c_str());
			if (document.HasParseError() || !document.IsObject()) {
				info.error = "plugin.json isn't valid JSON";
				return info;
			}

			const auto get = [&](const char* key) {
				const auto it = document.FindMember(key);
				return it != document.MemberEnd() && it->value.IsString() ? std::string(it->value.GetString()) : std::string();
			};
			info.version = get("version");
			info.author = get("author");
			info.description = get("description");

			const auto api = document.FindMember("api");
			if (api != document.MemberEnd() && (!api->value.IsInt() || api->value.GetInt() > API_VERSION))
				info.error = "it needs a newer version of Bunnymod XT";
		}

		return info;
	}

	std::vector<Info> Manager::Scan() const
	{
		std::vector<Info> found;

		std::error_code ec;
		for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
			std::error_code type_ec;
			// Folders starting with a dot are made by other programs, like .git.
			if (it->is_directory(type_ec) && it->path().filename().u8string()[0] != '.')
				found.push_back(ReadInfo(it->path()));
		}

		std::sort(found.begin(), found.end(), [](const Info& a, const Info& b) { return a.name < b.name; });

		for (size_t i = 1; i < found.size(); ++i)
			for (size_t j = 0; j < i; ++j)
				if (found[i].error.empty() && found[j].error.empty() && Lower(found[i].name) == Lower(found[j].name))
					found[i].error = "its name only differs in upper and lower case from " + found[j].name;

		return found;
	}

	void Manager::ReadVariables(Entry& entry)
	{
		std::string json;
		if (!ReadFile(entry.plugin->info.folder / SETTINGS_NAME, json))
			return;

		rapidjson::Document document;
		document.Parse(json.c_str());
		if (document.HasParseError() || !document.IsObject()) {
			Print("Couldn't read the settings of " + entry.plugin->info.name + ", so its variables have their default values.");
			return;
		}
		for (const auto& member : document.GetObject())
			if (member.value.IsString())
				entry.saved[member.name.GetString()] = member.value.GetString();
	}

	void Manager::SaveVariables(Entry& entry)
	{
		// Variables that the plugin didn't add this time, for example because of an error, keep their saved values.
		auto values = entry.saved;
		for (const auto& variable : entry.variables) {
			const auto value = engine.CVarString(variable.second.cvar);
			if (value == variable.second.default_value)
				values.erase(variable.first);
			else
				values[variable.first] = value;
		}
		if (values == entry.saved)
			return;
		entry.saved = std::move(values);

		rapidjson::StringBuffer buffer;
		rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);
		writer.StartObject();
		for (const auto& value : entry.saved) {
			writer.Key(value.first.c_str());
			writer.String(value.second.c_str());
		}
		writer.EndObject();

		const auto path = entry.plugin->info.folder / SETTINGS_NAME;
		std::ofstream file(path, std::ios::binary | std::ios::trunc);
		file << buffer.GetString() << '\n';
		file.close();
		if (!file && !entry.save_failed) {
			entry.save_failed = true;
			Print("Couldn't save " + path.u8string() + ", so its variables won't be remembered after restarting the game.");
		}
	}

	void Manager::Reset(const std::string& name)
	{
		if (Lower(name) == ALL) {
			for (const auto& info : Scan())
				if (Lower(info.name) != ALL)
					Reset(info.name);
			return;
		}

		if (const auto entry = Find(name)) {
			for (const auto& variable : entry->variables)
				engine.CVarSet(variable.second.cvar, variable.second.default_value);
			// Also forgets the variables that the plugin doesn't have anymore.
			entry->saved.clear();
			std::error_code ec;
			fs::remove(entry->plugin->info.folder / SETTINGS_NAME, ec);
			SaveVariables(*entry);
			Print("The variables of " + entry->plugin->info.name + " have their default values again.");
			return;
		}

		for (const auto& info : Scan()) {
			if (Lower(info.name) != Lower(name))
				continue;
			std::error_code ec;
			fs::remove(info.folder / SETTINGS_NAME, ec);
			for (auto& owner : value_owners)
				if (owner.second == info.name)
					owner.second.clear();
			Print("The variables of " + info.name + " will have their default values when it's loaded.");
			return;
		}
		Print("There's no plugin " + name + " in " + folder.u8string());
	}

	void Manager::ReadSettings()
	{
		std::string json;
		if (!ReadFile(folder / SETTINGS_NAME, json))
			return;

		rapidjson::Document document;
		document.Parse(json.c_str());
		if (document.HasParseError() || !document.IsObject())
			return;

		const auto names = document.FindMember("unloaded");
		if (names != document.MemberEnd() && names->value.IsArray())
			for (const auto& name : names->value.GetArray())
				if (name.IsString())
					unloaded.insert(Lower(name.GetString()));

		const auto enable = document.FindMember("enabled");
		enable_at_start = enable != document.MemberEnd() && enable->value.IsBool() && enable->value.GetBool();
	}

	void Manager::SaveSettings(bool enable_next_time)
	{
		rapidjson::StringBuffer buffer;
		rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);
		writer.StartObject();
		writer.Key("enabled");
		writer.Bool(enable_next_time);
		writer.Key("unloaded");
		writer.StartArray();
		for (const auto& name : unloaded)
			writer.String(name.c_str());
		writer.EndArray();
		writer.EndObject();

		std::ofstream file(folder / SETTINGS_NAME, std::ios::binary | std::ios::trunc);
		file << buffer.GetString() << '\n';
		file.close();
		if (!file)
			Print("Couldn't save " + (folder / SETTINGS_NAME).u8string() + ", so this won't be remembered after restarting the game.");
	}

	void Manager::Restore()
	{
		if (restored)
			return;
		restored = true;

		// On Windows this keeps the numbers of Bunnymod XT's own variables right too.
		const DecimalPoint decimal_point;

		if (enable_at_start && !enabled)
			SetEnabled(true);
	}

	void Manager::SetEnabled(bool enable)
	{
		if (enable == enabled) {
			Print(enabled ? "Plugins are already on." : "Plugins are already off.");
			return;
		}

		enabled = enable;
		errors.clear();

		if (!enable) {
			UnloadAll();
			conflicts.clear();
			SaveSettings(false);
			Print("Plugins are off.");
			return;
		}

		std::error_code ec;
		if (!fs::is_directory(folder, ec)) {
			fs::create_directories(folder, ec);
			if (ec) {
				Print("Couldn't create the plugin folder " + folder.u8string() + ": " + ec.message());
				return;
			}
		}

		// If a native plugin crashes the game while loading, plugins will be off the next time.
		SaveSettings(false);
		LoadAll();
		SaveSettings(true);
	}

	void Manager::LoadAll()
	{
		const auto found = Scan();
		for (const auto& info : found)
			if (!unloaded.count(Lower(info.name)))
				Load(info);

		ResolveConflicts();

		if (found.empty())
			Print("Plugins are on, but there are none in " + folder.u8string());
	}

	Manager::Entry* Manager::Find(const std::string& name)
	{
		for (auto& entry : entries)
			if (Lower(entry->plugin->info.name) == Lower(name))
				return entry.get();
		return nullptr;
	}

	const std::string* Manager::Shared(const std::string& name)
	{
		const auto entry = Find(name);
		return entry && !entry->failed ? entry->plugin->shared.get() : nullptr;
	}

	bool Manager::Load(const std::string& name)
	{
		if (!enabled) {
			Print("Plugins are off. Turn them on with bxt_plugins_enable 1.");
			return false;
		}
		if (Lower(name) == ALL) {
			LoadEverything();
			return true;
		}

		for (const auto& info : Scan())
			if (Lower(info.name) == Lower(name)) {
				if (depth == 0 && unloaded.erase(Lower(name)))
					SaveSettings(true);
				const bool loaded = Load(info);
				if (depth == 0)
					ResolveConflicts();
				return loaded;
			}

		Print("There's no plugin " + name + " in " + folder.u8string());
		return false;
	}

	bool Manager::Load(const Info& info)
	{
		if (depth > 0) {
			Print("Plugins can't be loaded from inside of another plugin.");
			return false;
		}

		Remove(info.name);

		if (!info.error.empty()) {
			errors[info.name] = info.error;
			Print("Plugin " + info.name + " can't be loaded: " + info.error + ".");
			return false;
		}
		errors.erase(info.name);

		auto entry = std::make_unique<Entry>();
		if (info.type == Type::SCRIPT)
			entry->plugin = std::make_unique<ScriptPlugin>(*this, info);
		else
			entry->plugin = std::make_unique<NativePlugin>(*this, info);
		auto& added = *entry;
		entries.push_back(std::move(entry));

		std::string error;
		++depth;
		new_conflict.reset();
		ReadVariables(added);
		const bool loaded = added.plugin->Load(error) && !new_conflict;
		--depth;

		if (!loaded) {
			Fail(added, error);
			Sweep();
			return false;
		}

		added.loaded = true;
		Print("Loaded plugin " + info.name + (info.version.empty() ? "" : " " + info.version) + ".");
		if (on_change)
			on_change({ info.name, info.version, added.plugin->hash }, true);
		return true;
	}

	void Manager::UnloadEntry(Entry& entry)
	{
		// Failed plugins are in an unknown state, so don't run their code again.
		if (!entry.failed) {
			std::string error;
			++depth;
			if (!entry.plugin->OnEvent(Event::UNLOAD, "", error))
				Print("Plugin " + entry.plugin->info.name + " had an error while unloading: " + error);
			--depth;
		}

		new_conflict.reset();
		SaveVariables(entry);

		for (auto& command : commands)
			if (command.second.plugin == entry.plugin.get())
				command.second.plugin = nullptr;
		for (auto& name : names)
			if (name.second == entry.plugin.get())
				name.second = nullptr;

		const Loaded loaded{ entry.plugin->info.name, entry.plugin->info.version, entry.plugin->hash };
		entry.plugin.reset();
		if (entry.loaded && on_change)
			on_change(loaded, false);
	}

	void Manager::LoadEverything()
	{
		if (depth > 0) {
			Print("Plugins can't be loaded from inside of another plugin.");
			return;
		}

		UnloadAll();
		conflicts.clear();
		unloaded.clear();
		// Like in SetEnabled(), in case a native plugin crashes the game while loading.
		SaveSettings(false);
		LoadAll();
		SaveSettings(true);
	}

	void Manager::UnloadEverything()
	{
		if (depth > 0) {
			Print("Plugins can't be unloaded from inside of another plugin.");
			return;
		}

		UnloadAll();
		conflicts.clear();
		for (const auto& info : Scan())
			unloaded.insert(Lower(info.name));
		SaveSettings(enabled || (!restored && enable_at_start));
		Print("Unloaded all plugins.");
	}

	bool Manager::Unload(const std::string& name)
	{
		if (Lower(name) == ALL) {
			UnloadEverything();
			return true;
		}

		const auto found = Scan();
		const bool exists = std::any_of(found.begin(), found.end(), [&](const Info& info) {
			return Lower(info.name) == Lower(name);
		});
		const bool removed = Remove(name);

		if (depth > 0)
			return false;

		// A plugin with an error isn't loaded, but this keeps it from being tried again.
		const bool remember = exists && unloaded.insert(Lower(name)).second;
		if (remember)
			SaveSettings(enabled || (!restored && enable_at_start));
		Print(removed || remember ? "Unloaded plugin " + name + "." : "Plugin " + name + " isn't loaded.");
		ResolveConflicts();
		return removed || remember;
	}

	bool Manager::Remove(const std::string& name)
	{
		auto entry = Find(name);
		if (!entry)
			return false;

		if (depth > 0) {
			Print("Plugins can't be unloaded from inside of another plugin.");
			return false;
		}

		UnloadEntry(*entry);
		entries.erase(std::find_if(entries.begin(), entries.end(), [&](const auto& e) { return e.get() == entry; }));
		return true;
	}

	void Manager::UnloadAll()
	{
		// In the reverse order of loading.
		while (!entries.empty()) {
			UnloadEntry(*entries.back());
			entries.pop_back();
		}
	}

	void Manager::Fail(Entry& entry, const std::string& error)
	{
		entry.failed = true;
		if (new_conflict) {
			// The player is asked about it later, when all plugins are loaded.
			errors[new_conflict->plugin] = "it uses " + new_conflict->name + " like " + new_conflict->other;
			conflicts.push_back(*new_conflict);
			new_conflict.reset();
			return;
		}
		errors[entry.plugin->info.name] = error;
		Print("Plugin " + entry.plugin->info.name + " was turned off because of an error: " + error);
	}

	void Manager::Sweep()
	{
		if (depth > 0)
			return;

		for (size_t i = entries.size(); i-- > 0;)
			if (entries[i]->failed) {
				UnloadEntry(*entries[i]);
				entries.erase(entries.begin() + i);
			}
	}

	void Manager::SweepAndResolve()
	{
		if (depth > 0)
			return;
		Sweep();
		ResolveConflicts();
	}

	void Manager::Dispatch(Event event, const char* text)
	{
		if (entries.empty())
			return;

		bool failed = false;
		++depth;
		// The list can't change while depth is above zero.
		for (auto& entry : entries) {
			if (entry->failed)
				continue;

			if (event == Event::WORLD) {
				// Every plugin starts with the same settings, no matter what the previous one did.
				engine.SetRenderMode(RenderMode::ADD);
				engine.SetColor({ 1, 1, 1, 1 });
				engine.SetLineWidth(1);
			}

			std::string error;
			if (!entry->plugin->OnEvent(event, text, error) || new_conflict) {
				Fail(*entry, error);
				failed = true;
			}
		}
		--depth;

		if (event == Event::FRAME && depth == 0) {
			// The values can change in many ways, so check them once a second.
			const auto now = std::chrono::steady_clock::now();
			if (now - last_save >= std::chrono::seconds(1)) {
				last_save = now;
				for (auto& entry : entries)
					SaveVariables(*entry);
			}
		}

		if (failed)
			SweepAndResolve();
		else if (event == Event::MAP && depth == 0)
			PrintConflict(); // It's easy to miss among everything that is printed when the game starts.
	}

	bool Manager::Claim(Plugin& plugin, const std::string& name, std::string& error)
	{
		const bool sign = name[0] == '+' || name[0] == '-';
		const auto rest = name.substr(sign ? 1 : 0);
		// Names starting with a digit would mix up with the choices in Choose().
		if (rest.empty() || rest.size() > 64 || std::isdigit(static_cast<unsigned char>(rest[0]))
			|| !std::all_of(rest.begin(), rest.end(), [](unsigned char c) { return c < 0x80 && (std::isalnum(c) || c == '_'); })) {
			error = "names can only have letters, digits and _, and can't start with a digit";
			return false;
		}

		auto& owner = names[Lower(name)];
		if (owner && owner != &plugin) {
			error = name + " is also used by the plugin " + owner->info.name;
			if (!new_conflict)
				new_conflict = std::make_unique<Conflict>(Conflict{ plugin.info.name, owner->info.name, name });
			return false;
		}
		owner = &plugin;
		return true;
	}

	bool Manager::AddCommand(Plugin& plugin, const std::string& name, int handler, std::string& error)
	{
		if (!Claim(plugin, name, error))
			return false;

		const auto key = Lower(name);
		if (!commands.count(key) && !engine.RegisterCommand(name)) {
			names.erase(key);
			error = "couldn't add the command " + name + ", the game or Bunnymod XT already uses this name";
			return false;
		}
		commands[key] = { &plugin, handler };
		return true;
	}

	CVar* Manager::AddCVar(Plugin& plugin, const std::string& name, const std::string& default_value, std::string& error)
	{
		if (name[0] == '+' || name[0] == '-') {
			error = "names of variables can't start with + or -";
			return nullptr;
		}
		if (!Claim(plugin, name, error))
			return nullptr;

		const auto key = Lower(name);
		const auto cvar = commands.count(key) ? nullptr : engine.RegisterCVar(name, default_value);
		if (!cvar) {
			if (!commands.count(key) || !commands[key].plugin)
				names.erase(key);
			error = "couldn't add the variable " + name + ", the game or Bunnymod XT already uses this name";
			return nullptr;
		}

		const auto entry = Find(plugin.info.name);
		// After reloading the plugin the variable still has its value.
		auto& owner = value_owners[key];
		if (owner != plugin.info.name) {
			owner = plugin.info.name;
			const auto saved = entry->saved.find(name);
			const auto& value = saved != entry->saved.end() ? saved->second : default_value;
			if (engine.CVarString(cvar) != value)
				engine.CVarSet(cvar, value);
		}
		entry->variables[name] = { cvar, default_value };
		return cvar;
	}

	void Manager::ResolveConflicts()
	{
		const auto pending = std::move(conflicts);
		conflicts.clear();
		for (const auto& conflict : pending) {
			if (Find(conflict.plugin) || unloaded.count(Lower(conflict.plugin)))
				continue;
			if (Find(conflict.other)) {
				conflicts.push_back(conflict);
				continue;
			}
			for (const auto& info : Scan())
				if (info.name == conflict.plugin)
					Load(info);
		}
		PrintConflict();
	}

	void Manager::PrintConflict()
	{
		if (conflicts.empty())
			return;

		if (!choices_registered) {
			engine.RegisterCommand("1");
			engine.RegisterCommand("2");
			choices_registered = true;
		}

		const auto& conflict = conflicts.front();
		Print("");
		Print("PLUGIN CONFLICT: " + conflict.other + " and " + conflict.plugin + " both use " + conflict.name
			+ ", so only one of them can be loaded.");
		Print("Type a number to choose which plugin to disable:");
		Print("  1 - disable " + conflict.other + " (loaded now)");
		Print("  2 - disable " + conflict.plugin + " (not loaded now)");
	}

	void Manager::Choose(int number)
	{
		if (conflicts.empty()) {
			Print("There are no plugin conflicts to choose from.");
			return;
		}

		const auto name = number == 1 ? conflicts.front().other : conflicts.front().plugin;
		Print("Disabled plugin " + name + ". You can load it again with bxt_plugin_load " + name + ".");
		Unload(name);
	}

	void Manager::OnCommand(const std::vector<std::string>& args)
	{
		if (args.empty())
			return;

		if (args[0] == "1" || args[0] == "2") {
			if (depth == 0)
				Choose(args[0] == "1" ? 1 : 2);
			return;
		}

		// The engine ignores the case of commands.
		const auto it = commands.find(Lower(args[0]));
		if (it == commands.end())
			return;

		const auto command = it->second;
		if (!command.plugin) {
			Print("The plugin with the command " + args[0] + " isn't loaded.");
			return;
		}

		for (auto& entry : entries) {
			if (entry->plugin.get() != command.plugin || entry->failed)
				continue;

			std::string error;
			++depth;
			const bool ok = entry->plugin->OnCommand(command.handler, { args.begin() + 1, args.end() }, error);
			--depth;
			if (!ok || new_conflict) {
				Fail(*entry, error);
				SweepAndResolve();
			}
			return;
		}
	}

	void Manager::OnEngineUnload()
	{
		// This isn't saved, because the player didn't turn the plugins off.
		enable_at_start = enabled || (!restored && enable_at_start);
		restored = false;
		enabled = false;
		errors.clear();
		UnloadAll();
		commands.clear();
		names.clear();
		value_owners.clear();
		conflicts.clear();
		choices_registered = false;
	}

	std::vector<Manager::Loaded> Manager::GetLoaded() const
	{
		std::vector<Loaded> loaded;
		for (const auto& entry : entries)
			if (!entry->failed)
				loaded.push_back({ entry->plugin->info.name, entry->plugin->info.version, entry->plugin->hash });
		return loaded;
	}

	void Manager::PrintList()
	{
		Print(std::string("Plugins are ") + (enabled ? "on" : "off") + ". Folder: " + folder.u8string());

		const auto found = Scan();
		for (const auto& info : found) {
			auto line = info.name;
			if (!info.version.empty())
				line += " " + info.version;
			if (!info.author.empty())
				line += " by " + info.author;
			line += info.type == Type::SCRIPT ? " (script): " : " (native): ";

			const auto error = errors.find(info.name);
			if (Find(info.name))
				line += "loaded";
			else if (unloaded.count(Lower(info.name)))
				line += "unloaded, load it with bxt_plugin_load " + info.name;
			else if (!info.error.empty())
				line += "can't be loaded, " + info.error;
			else if (error != errors.end())
				line += "error, " + error->second;
			else
				line += "not loaded";

			Print("- " + line);
			if (!info.description.empty())
				Print("    " + info.description);
		}
		if (found.empty())
			Print("There are no plugins in the folder.");
		PrintConflict();
	}
}
// [Plugins] Added end.
