// [Plugins] Added: this whole file is new, it isn't in the original Bunnymod XT.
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

		std::string Lower(std::string s)
		{
			std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
				return static_cast<char>(std::tolower(c));
			});
			return s;
		}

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

		info.prefix = "bxt_";
		for (const unsigned char c : info.name) {
			if (c >= 0x80 || (!std::isalnum(c) && c != '_' && c != '-')) {
				info.error = "the folder name can only have letters, digits, - and _";
				return info;
			}
			info.prefix += c == '-' ? '_' : static_cast<char>(std::tolower(c));
		}
		info.prefix += '_';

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
				if (found[i].error.empty() && found[j].error.empty() && found[i].prefix == found[j].prefix)
					found[i].error = "its name is too similar to " + found[j].name;

		return found;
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

	bool Manager::Load(const std::string& name)
	{
		if (!enabled) {
			Print("Plugins are off. Turn them on with bxt_plugins_enable 1.");
			return false;
		}

		for (const auto& info : Scan())
			if (Lower(info.name) == Lower(name)) {
				if (depth == 0 && unloaded.erase(Lower(name)))
					SaveSettings(true);
				return Load(info);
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
		const bool loaded = added.plugin->Load(error);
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

		for (auto& command : commands)
			if (command.second.plugin == entry.plugin.get())
				command.second.plugin = nullptr;

		const Loaded loaded{ entry.plugin->info.name, entry.plugin->info.version, entry.plugin->hash };
		entry.plugin.reset();
		if (entry.loaded && on_change)
			on_change(loaded, false);
	}

	bool Manager::Unload(const std::string& name)
	{
		const auto found = Scan();
		const bool exists = std::any_of(found.begin(), found.end(), [&](const Info& info) {
			return Lower(info.name) == Lower(name);
		});
		const bool removed = Remove(name);

		// A plugin with an error isn't loaded, but this keeps it from being tried again.
		if (depth > 0 || !exists || !unloaded.insert(Lower(name)).second)
			return removed;
		SaveSettings(enabled || (!restored && enable_at_start));
		return true;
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
			if (!entry->plugin->OnEvent(event, text, error)) {
				Fail(*entry, error);
				failed = true;
			}
		}
		--depth;

		if (failed)
			Sweep();
	}

	bool Manager::AddCommand(Plugin& plugin, const std::string& full_name, int handler)
	{
		auto it = commands.find(full_name);
		if (it == commands.end()) {
			if (!engine.RegisterCommand(full_name))
				return false;
			it = commands.emplace(full_name, Command()).first;
		}

		it->second = { &plugin, handler };
		return true;
	}

	void Manager::OnCommand(const std::vector<std::string>& args)
	{
		if (args.empty())
			return;

		// The engine ignores the case of commands.
		const auto it = std::find_if(commands.begin(), commands.end(), [name = Lower(args[0])](const auto& command) {
			return Lower(command.first) == name;
		});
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
			if (!ok) {
				Fail(*entry, error);
				Sweep();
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
			else if (!info.error.empty())
				line += "can't be loaded, " + info.error;
			else if (error != errors.end())
				line += "error, " + error->second;
			else if (unloaded.count(Lower(info.name)))
				line += "unloaded, load it with bxt_plugin_load " + info.name;
			else
				line += "not loaded";

			Print("- " + line);
			if (!info.description.empty())
				Print("    " + info.description);
		}
		if (found.empty())
			Print("There are no plugins in the folder.");
	}
}
