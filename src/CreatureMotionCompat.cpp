#include "CreatureMotionCompat.h"
#include "Config.h"

#ifndef WIN32_LEAN_AND_MEAN
#	define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#	define NOMINMAX
#endif
#include <Windows.h>

#include <shared_mutex>

namespace CreatureMotionCompat
{
	namespace
	{
		// Creature Motion's own INI path (relative to the game folder, so MO2's virtual Data folder applies).
		constexpr const char* kIniPath = "Data/SKSE/Plugins/CreatureMotion.ini";

		enum Move
		{
			kFlight,
			kBurrow,
			kCrawl,
			kLeap,
			kMoves
		};

		// Per move: the switch key inside each creature's own section, and the per-race list section
		// (key = race editor ID, or its form ID as 8 hex digits when it has none; false = that race is off).
		constexpr const char* kSwitch[kMoves] = { "bFlight", "bBurrow", "bCrawl", "bLeap" };
		constexpr const char* kList[kMoves] = { "FlightCreatures", "BurrowCreatures", "CrawlCreatures", "LeapCreatures" };

		struct Kind
		{
			const char* skeleton;  // matched against the race's skeleton and behaviour paths (lower case, backslashes)
			const char* race;      // or against the race editor ID (lower case)
			const char* section;   // Creature Motion's section for this creature
		};

		// The creature lists of Creature Motion 1.3.0, in its own matching order (read from CreatureMotion.dll).
		constexpr Kind kFlightKinds[] = {
			{ "\\chaurusflyer\\", nullptr, "Hunter" },
			{ "\\icewraith\\", nullptr, "IceWraith" },
			{ "\\witchlight\\", nullptr, "Wisp" },
			{ "\\wisp\\", nullptr, "Wispmother" },
			{ "\\netch\\", nullptr, "Netch" },
			{ "\\hmdaedra\\", nullptr, "Seeker" },
			{ "\\atronachflame\\", nullptr, "FlameAtronach" },
			{ "\\dragonpriest\\", nullptr, "DragonPriest" },
			{ "\\atronachstorm\\", nullptr, "StormAtronach" },
			{ "\\soulwisp\\", nullptr, "SoulWisp" },
			{ "\\vampirelord\\", nullptr, "VampireLord" },
		};
		constexpr Kind kBurrowKinds[] = {
			{ "\\mudcrab\\", nullptr, "Mudcrab" },
			{ "\\scrib\\", nullptr, "AshHopper" },
			{ "\\chaurus\\", nullptr, "Chaurus" },
			{ nullptr, "ashspawn", "AshSpawn" },
		};
		constexpr Kind kCrawlKinds[] = {
			{ "\\chaurus\\", nullptr, "Chaurus" },
			{ "\\frostbitespider\\", nullptr, "FrostbiteSpider" },
			{ "\\dwarvenspider\\", nullptr, "DwarvenSpider" },
			{ "\\scrib\\", nullptr, "AshHopper" },
			{ "\\mudcrab\\", nullptr, "Mudcrab" },
		};
		constexpr Kind kLeapKinds[] = {
			{ "\\scrib\\", nullptr, "AshHopper" },
		};

		struct KindList
		{
			const Kind* kinds;
			std::size_t count;
		};

		constexpr KindList kKinds[kMoves] = {
			{ kFlightKinds, std::size(kFlightKinds) },
			{ kBurrowKinds, std::size(kBurrowKinds) },
			{ kCrawlKinds, std::size(kCrawlKinds) },
			{ kLeapKinds, std::size(kLeapKinds) },
		};

		// Same reading rules as Creature Motion's own INI reader: case-sensitive section and key names, ';' starts a
		// comment, a value is true when it starts with t, 1 or y.
		class Ini
		{
		public:
			bool Load(const std::filesystem::path& a_path)
			{
				std::ifstream file(a_path);
				if (!file) {
					return false;
				}
				std::string raw, section;
				while (std::getline(file, raw)) {
					const auto text = Trim(raw);
					if (text.empty() || text.front() == ';' || text.front() == '#') {
						continue;
					}
					if (text.size() > 2 && text.front() == '[' && text.back() == ']') {
						section = text.substr(1, text.size() - 2);
						continue;
					}
					if (const auto eq = text.find('='); eq != std::string::npos) {
						auto value = Trim(text.substr(eq + 1));
						if (const auto c = value.find(';'); c != std::string::npos) {
							value = Trim(value.substr(0, c));
						}
						m_values[section + '\x1f' + Trim(text.substr(0, eq))] = value;
					}
				}
				return true;
			}

			bool Bool(const char* a_section, const std::string& a_key, bool a_default) const
			{
				const auto it = m_values.find(std::string(a_section) + '\x1f' + a_key);
				if (it == m_values.end() || it->second.empty()) {
					return a_default;
				}
				const char first = static_cast<char>(std::tolower(static_cast<unsigned char>(it->second.front())));
				return first == 't' || first == '1' || first == 'y';
			}

		private:
			static std::string Trim(const std::string& a_text)
			{
				const auto first = a_text.find_first_not_of(" \t\r\n");
				if (first == std::string::npos) {
					return {};
				}
				const auto last = a_text.find_last_not_of(" \t\r\n");
				return a_text.substr(first, last - first + 1);
			}

			std::unordered_map<std::string, std::string> m_values;
		};

		std::string Lower(const char* a_text)
		{
			std::string out = a_text ? a_text : "";
			for (auto& ch : out) {
				ch = ch == '/' ? '\\' : static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
			}
			return out;
		}

		// Which kind of a move this race is, the way Creature Motion decides it: male skeleton/behaviour first,
		// female only when the male one matched nothing.
		const Kind* KindOf(const RE::TESRace* a_race, const KindList& a_list)
		{
			for (const auto sex : { RE::SEX::kMale, RE::SEX::kFemale }) {
				const auto s = std::to_underlying(sex);
				const std::string texts[2] = { Lower(a_race->skeletonModels[s].GetModel()), Lower(a_race->behaviorGraphs[s].GetModel()) };
				for (const auto& text : texts) {
					for (std::size_t k = 0; k < a_list.count; ++k) {
						if (a_list.kinds[k].skeleton && text.find(a_list.kinds[k].skeleton) != std::string::npos) {
							return &a_list.kinds[k];
						}
					}
				}
				const std::string id = Lower(a_race->formEditorID.c_str());
				for (std::size_t k = 0; k < a_list.count; ++k) {
					if (a_list.kinds[k].race && id.find(a_list.kinds[k].race) != std::string::npos) {
						return &a_list.kinds[k];
					}
				}
			}
			return nullptr;
		}

		std::shared_mutex                     g_lock;
		std::unordered_set<const RE::TESRace*> g_owned;
		std::atomic<bool>                     g_active{ false };
	}

	void Reload()
	{
		std::unordered_set<const RE::TESRace*> owned;
		if (!::GetModuleHandleW(L"CreatureMotion.dll")) {
			std::unique_lock lk(g_lock);
			g_owned.clear();
			g_active = false;
			return;
		}

		Ini ini;
		if (!ini.Load(kIniPath)) {
			logger::warn("Creature Motion is loaded but {} could not be read: its default creatures are left to it", kIniPath);
		}
		auto* data = RE::TESDataHandler::GetSingleton();
		if (data) {
			for (const auto* race : data->GetFormArray<RE::TESRace>()) {
				if (!race) {
					continue;
				}
				const char*       edid = race->formEditorID.c_str();
				const std::string key = edid && *edid ? std::string(edid) : std::format("{:08X}", race->GetFormID());
				for (int move = 0; move < kMoves; ++move) {
					const auto* kind = KindOf(race, kKinds[move]);
					if (kind && ini.Bool(kind->section, kSwitch[move], true) && ini.Bool(kList[move], key, true)) {
						owned.insert(race);
						if (Config::Get().jump.log) {
							logger::info("CREATUREMOTION leaves '{}' ({}) to Creature Motion ({} on)", race->GetName(), key, kSwitch[move]);
						}
						break;
					}
				}
			}
		}
		logger::info("Creature Motion found: {} creature races it moves are left to it", owned.size());
		std::unique_lock lk(g_lock);
		g_owned = std::move(owned);
		g_active = true;
	}

	bool Owns(RE::Actor* a_actor)
	{
		if (!g_active.load(std::memory_order_relaxed) || !a_actor) {
			return false;
		}
		const auto* race = a_actor->GetRace();
		if (!race) {
			return false;
		}
		std::shared_lock lk(g_lock);
		return g_owned.contains(race);
	}
}
