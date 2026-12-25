// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
#include "../stdafx.hpp"

#include "plugin.hpp"

#include "manager.hpp"

#include <clocale>
#include <locale.h>

namespace Plugins
{
	Event EventByName(const std::string& name)
	{
		static const std::unordered_map<std::string, Event> events = {
			{ "hud", Event::HUD },
			{ "world", Event::WORLD },
			{ "frame", Event::FRAME },
			{ "map", Event::MAP },
			{ "timer", Event::TIMER },
			{ "stuck", Event::STUCK },
			{ "unload", Event::UNLOAD },
		};

		auto it = events.find(name);
		return it == events.end() ? Event::COUNT : it->second;
	}

	Plugin::Plugin(Manager& manager, Info info)
		: info(std::move(info))
		, hash(0xCBF29CE484222325) // FNV-1a.
		, manager(manager)
	{
	}

	IEngine& Plugin::Engine() const
	{
		return manager.Engine();
	}

	void Plugin::AddToHash(const std::string& contents)
	{
		for (const unsigned char c : contents) {
			hash ^= c;
			hash *= 0x100000001B3;
		}
	}

#ifdef _WIN32
	DecimalPoint::DecimalPoint()
	{
		// From then on other threads can't change it for this thread, so this isn't undone.
		if (_configthreadlocale(0) != _ENABLE_PER_THREAD_LOCALE) {
			_configthreadlocale(_ENABLE_PER_THREAD_LOCALE);
			std::setlocale(LC_ALL, "C");
		}
	}

	DecimalPoint::~DecimalPoint() = default;
#else
	DecimalPoint::DecimalPoint()
	{
		static const locale_t c_locale = newlocale(LC_ALL_MASK, "C", nullptr);
		if (c_locale)
			previous = uselocale(c_locale);
	}

	DecimalPoint::~DecimalPoint()
	{
		if (previous)
			uselocale(static_cast<locale_t>(previous));
	}
#endif

	std::string Lower(std::string s)
	{
		std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
			return static_cast<char>(std::tolower(c));
		});
		return s;
	}

	bool ReadFile(const std::filesystem::path& path, std::string& contents)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file)
			return false;

		std::ostringstream out;
		out << file.rdbuf();
		contents = out.str();
		return !file.bad();
	}

	bool FindPattern(IEngine& engine, const std::string& module, const std::string& pattern, uintptr_t& address)
	{
		address = 0;

		std::vector<uint8_t> bytes;
		std::vector<bool> known;
		std::istringstream in(pattern);
		std::string token;
		while (in >> token) {
			if (token == "?" || token == "??") {
				bytes.push_back(0);
				known.push_back(false);
				continue;
			}
			if (token.size() != 2
				|| !std::isxdigit(static_cast<unsigned char>(token[0]))
				|| !std::isxdigit(static_cast<unsigned char>(token[1])))
				return false;
			bytes.push_back(static_cast<uint8_t>(std::stoi(token, nullptr, 16)));
			known.push_back(true);
		}
		if (bytes.empty() || !known[0])
			return false;

		uintptr_t base;
		size_t size;
		if (!engine.Module(module, base, size))
			return true;

		// Parts of a module can be unreadable, so go page by page. Every chunk also includes
		// the start of the next page for the matches that cross into it.
		constexpr size_t PAGE = 0x1000;
		std::vector<uint8_t> chunk(PAGE + bytes.size() - 1);
		for (size_t offset = 0; offset < size; offset += PAGE) {
			auto length = std::min(chunk.size(), size - offset);
			if (!engine.ReadMemory(base + offset, chunk.data(), length)) {
				length = std::min(PAGE, size - offset);
				if (!engine.ReadMemory(base + offset, chunk.data(), length))
					continue;
			}

			for (size_t i = 0; i < PAGE && i + bytes.size() <= length; ++i) {
				if (chunk[i] != bytes[0])
					continue;
				size_t matched = 1;
				while (matched < bytes.size() && (!known[matched] || chunk[i + matched] == bytes[matched]))
					++matched;
				if (matched == bytes.size()) {
					address = base + offset + i;
					return true;
				}
			}
		}

		return true;
	}
}
// [Plugins] Added end.
