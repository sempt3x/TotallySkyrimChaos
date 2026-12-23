#include "Config.h"

#include <fstream>

namespace Chaos
{
	namespace
	{
		std::string Trim(std::string_view a_str)
		{
			const auto first = a_str.find_first_not_of(" \t\r\n");
			if (first == std::string_view::npos) {
				return {};
			}
			const auto last = a_str.find_last_not_of(" \t\r\n");
			return std::string(a_str.substr(first, last - first + 1));
		}

		std::string Lower(std::string a_str)
		{
			std::ranges::transform(a_str, a_str.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return a_str;
		}

		std::optional<float> ParseFloat(const std::string& a_value)
		{
			try {
				return std::stof(a_value);
			} catch (...) {
				return std::nullopt;
			}
		}

		std::optional<int> ParseInt(const std::string& a_value, bool a_strictDecimal = false)
		{
			try {
				std::size_t end{};
				const int value = std::stoi(a_value, &end, a_strictDecimal ? 10 : 0);
				if (a_strictDecimal && end != a_value.size()) {
					return std::nullopt;
				}
				return value;
			} catch (...) {
				return std::nullopt;
			}
		}

		std::optional<bool> ParseBool(const std::string& a_value)
		{
			const auto v = Lower(a_value);
			if (v == "1" || v == "true" || v == "yes" || v == "on" || v == "ja") {
				return true;
			}
			if (v == "0" || v == "false" || v == "no" || v == "off" || v == "nein") {
				return false;
			}
			return std::nullopt;
		}

		// "MeinKanal", "#meinkanal" or "https://www.twitch.tv/meinkanal" -> "meinkanal"
		std::string NormalizeChannel(std::string a_value)
		{
			a_value = Lower(Trim(a_value));
			if (const auto slash = a_value.find_last_of('/'); slash != std::string::npos) {
				a_value.erase(0, slash + 1);
			}
			if (a_value.starts_with('#') || a_value.starts_with('@')) {
				a_value.erase(0, 1);
			}
			const bool valid = !a_value.empty() && a_value.size() <= 25 &&
			                   std::ranges::all_of(a_value, [](unsigned char c) { return std::isalnum(c) || c == '_'; });
			return valid ? a_value : std::string{};
		}

		// "de", "deutsch", "en", "english", ... -> "de" / "en" / "auto"
		std::string ParseLanguage(const std::string& a_value)
		{
			const auto v = Lower(a_value);
			if (v == "de" || v == "deutsch" || v == "german" || v == "ger") {
				return "de";
			}
			if (v == "en" || v == "english" || v == "englisch" || v == "eng") {
				return "en";
			}
			if (!v.empty() && v != "auto") {
				logger::warn("INI: unknown sLanguage '{}', using the game's language", a_value);
			}
			return "auto";
		}

		// sLanguage:General of Skyrim.ini, e.g. "ENGLISH" or "GERMAN"
		std::string GameLanguage()
		{
			const auto setting = RE::GetINISetting("sLanguage:General");
			const auto value = setting ? setting->GetString() : nullptr;
			return value ? Lower(value) : std::string{};
		}

		std::optional<std::uint32_t> ParseColor(std::string a_value)
		{
			if (a_value.starts_with('#')) {
				a_value.erase(0, 1);
			} else if (a_value.starts_with("0x") || a_value.starts_with("0X")) {
				a_value.erase(0, 2);
			}
			try {
				return static_cast<std::uint32_t>(std::stoul(a_value, nullptr, 16)) & 0xFFFFFF;
			} catch (...) {
				return std::nullopt;
			}
		}
	}

	Config& Config::Get()
	{
		static Config singleton;
		return singleton;
	}

	void Config::Load()
	{
		const auto path = std::filesystem::current_path() / "Data" / "SKSE" / "Plugins" / "TotallySkyrimChaos.ini";

		std::ifstream file(path);
		if (!file) {
			logger::warn("Config {} not found, using defaults", path.string());
			return;
		}

		std::string section;
		std::string line;
		while (std::getline(file, line)) {
			auto text = Trim(line);
			if (text.empty() || text[0] == ';' || text[0] == '#') {
				continue;
			}
			if (text.front() == '[' && text.back() == ']') {
				section = Lower(Trim(std::string_view(text).substr(1, text.size() - 2)));
				continue;
			}

			const auto eq = text.find('=');
			if (eq == std::string::npos) {
				continue;
			}
			const auto key = Lower(Trim(std::string_view(text).substr(0, eq)));
			auto       value = Trim(std::string_view(text).substr(eq + 1));
			// inline comment: "key = value ; comment"
			if (const auto sc = value.find(" ;"); sc != std::string::npos) {
				value = Trim(std::string_view(value).substr(0, sc));
			}

			if (section == "general") {
				if (key == "feffectinterval") {
					effectInterval = std::max(3.0f, ParseFloat(value).value_or(effectInterval));
				} else if (key == "ftimedduration") {
					timedDuration = std::max(1.0f, ParseFloat(value).value_or(timedDuration));
				} else if (key == "fshortduration") {
					shortDuration = std::max(1.0f, ParseFloat(value).value_or(shortDuration));
				} else if (key == "finstantdisplaytime") {
					instantDisplayTime = std::max(1.0f, ParseFloat(value).value_or(instantDisplayTime));
				} else if (key == "bstartenabled") {
					startEnabled = ParseBool(value).value_or(startEnabled);
				} else if (key == "btriggercircles") {
					triggerCircles = ParseBool(value).value_or(triggerCircles);
				} else if (key == "slanguage") {
					language = ParseLanguage(value);
				} else if (key == "ichaosinscenes") {
					chaosInScenes = std::clamp(ParseInt(value).value_or(chaosInScenes), 0, 2);
				} else if (key.starts_with("ihotkey")) {
					logger::warn("INI: '{}' is no longer used, hotkeys are now set in [Hotkeys]", key);
				}
			} else if (section == "hotkeys") {
				Hotkey* target = key == "stoggle"       ? &hotkeyToggle :
				                 key == "snexteffect"   ? &hotkeyNext :
				                 key == "stestmode"     ? &hotkeyTest :
				                 key == "stwitchlogin"  ? &hotkeyLogin :
				                 key == "sstreamermode" ? &hotkeyStreamerMode :
				                 key == "splayerreset"  ? &hotkeyPlayerReset :
				                 key == "seffectmenu"   ? &hotkeyEffectMenu :
				                                          nullptr;
				if (target) {
					if (const auto hotkey = Hotkey::Parse(value)) {
						if (target == &hotkeyPlayerReset && hotkey->IsQuickSaveOrLoad()) {
							logger::warn("INI: F5 and F9 are reserved, disabling player reset");
							*target = {};
						} else {
							*target = *hotkey;
						}
					} else {
						logger::warn("INI: unknown key '{}' for {}, keeping {}", value, key, target->DisplayName());
					}
				}
			} else if (section == "twitch") {
				if (key == "benabled") {
					twitchEnabled = ParseBool(value).value_or(twitchEnabled);
				} else if (key == "schannel") {
					twitchChannel = NormalizeChannel(value);
					if (!value.empty() && twitchChannel.empty()) {
						logger::warn("INI: '{}' is not a valid Twitch channel name", value);
					}
				} else if (key == "bproportionalvoting") {
					proportionalVoting = ParseBool(value).value_or(proportionalVoting);
				} else if (key == "ivoteeffectcount") {
					voteEffectCount = std::clamp(ParseInt(value, true).value_or(3), 2, 8);
				} else if (key == "brandomeffectoption") {
					randomEffectOption = ParseBool(value).value_or(randomEffectOption);
				} else if (key == "balternatevotenumbers") {
					alternateVoteNumbers = ParseBool(value).value_or(alternateVoteNumbers);
				} else if (key == "brandomvotenumbers") {
					randomVoteNumbers = ParseBool(value).value_or(randomVoteNumbers);
				} else if (key == "bchatmessages") {
					chatMessages = ParseBool(value).value_or(chatMessages);
				} else if (key == "bchatwinnermessage") {
					chatWinnerMessage = ParseBool(value).value_or(chatWinnerMessage);
				} else if (key == "bopenbrowserforlogin") {
					openBrowserForLogin = ParseBool(value).value_or(openBrowserForLogin);
				} else if (key == "sclientid") {
					// empty = keep the mod's own Client ID; players may use their own Twitch app instead
					if (const auto id = Trim(value); !id.empty()) {
						if (std::ranges::all_of(id, [](unsigned char c) { return std::isalnum(c); })) {
							clientId = id;
						} else {
							logger::warn("INI: sClientId contains invalid characters, using the mod's own Client ID");
						}
					}
				}
			} else if (section == "ui") {
				if (key == "bstreamermode") {
					streamerMode = ParseBool(value).value_or(streamerMode);
				} else if (key == "fscale") {
					uiScale = std::clamp(ParseFloat(value).value_or(uiScale), 0.25f, 4.0f);
				} else if (key == "sfontfile") {
					fontFile = value;
				} else if (key == "bshowtimerbar") {
					showTimerBar = ParseBool(value).value_or(showTimerBar);
				} else if (key == "bshoweffectlist") {
					showEffectList = ParseBool(value).value_or(showEffectList);
				} else if (key == "bshowvotepanel") {
					showVotePanel = ParseBool(value).value_or(showVotePanel);
				} else if (key == "bvotepanelright") {
					votePanelRight = ParseBool(value).value_or(votePanelRight);
				} else if (key == "saccentcolor") {
					accentColor = ParseColor(value).value_or(accentColor);
				}
			} else if (section == "effects") {
				if (const auto weight = ParseInt(value)) {
					effectWeights[key] = std::max(0, *weight);
				}
			}
		}

		const auto gameLanguage = GameLanguage();
		logger::info("Trigger circles: {}", triggerCircles ? "on" : "off");
		english = language == "en" || (language == "auto" && gameLanguage != "german");
		logger::info("Language: {} (sLanguage = {}, game language '{}')", english ? "English" : "German", language, gameLanguage);

		logger::info("Config loaded: interval {}s, timed {}s, short {}s, {} effect overrides, scenes: {}",
			effectInterval, timedDuration, shortDuration, effectWeights.size(),
			chaosInScenes == 0 ? "pause" : chaosInScenes == 1 ? "safe effects only" : "all effects");
		logger::info("Hotkeys: pause/resume [{}], next effect [{}], test mode [{}], Twitch login [{}], streamer mode [{}], player reset [{}], effect menu [{}]",
			hotkeyToggle.DisplayName(), hotkeyNext.DisplayName(), hotkeyTest.DisplayName(), hotkeyLogin.DisplayName(),
			hotkeyStreamerMode.DisplayName(), hotkeyPlayerReset.DisplayName(), hotkeyEffectMenu.DisplayName());
		if (VotingEnabled()) {
			logger::info("Twitch voting: channel #{}, up to {} effects, {} voting{}{}", twitchChannel, voteEffectCount,
				proportionalVoting ? "proportional" : "majority",
				randomEffectOption ? ", random-effect option" : "",
				randomVoteNumbers ? ", random numbers" : alternateVoteNumbers ? ", alternating numbers" : ", fixed numbers");
		} else {
			logger::info("Twitch voting off ({})", twitchEnabled ? "no channel set" : "disabled");
		}
	}

	int Config::WeightFor(std::string_view a_id, int a_default) const
	{
		const auto it = effectWeights.find(Lower(std::string(a_id)));
		return it != effectWeights.end() ? it->second : a_default;
	}
}
