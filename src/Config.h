#pragma once

#include "Hotkey.h"

#include <cstdint>
#include <unordered_map>

namespace Chaos
{
	// Settings from Data/SKSE/Plugins/TotallySkyrimChaos.ini
	struct Config
	{
		// [General]
		float effectInterval{ 30.0f };      // seconds between two effects
		float timedDuration{ 90.0f };       // "normal" timed effects
		float shortDuration{ 30.0f };       // "short" timed effects
		float instantDisplayTime{ 12.0f };  // how long instant effects stay in the list
		bool  startEnabled{ true };
		bool  triggerCircles{ false };
		// Language of the HUD and chat messages: "auto" (the game's language), "de" or "en"
		std::string language{ "auto" };
		bool        english{ false };  // resolved from language when the INI is loaded
		// Scenes and cutscenes that take away the player's controls (Helgen cart ride, execution, scripted talks):
		// 0 = chaos pauses, 1 = only effects that cannot break a scene, 2 = every effect (may break quests)
		int chaosInScenes{ 0 };

		// [Hotkeys] - defaults avoid Skyrim's own keys (F5 quicksave, F9 quickload),
		// Home (ReShade / ENB) and anything a player presses while playing.
		Hotkey hotkeyToggle{ 0x23 };  // Ende: pause / resume chaos
		Hotkey hotkeyNext{ 0x22 };    // Bild ab: next effect now (ends the vote early)
		Hotkey hotkeyTest{ 0x21 };    // Bild auf: test mode, effects in fixed order
		Hotkey hotkeyLogin{ 0x2D };   // Einfg: Twitch login / switch account
		Hotkey hotkeyStreamerMode{ 0x79, true };  // Ctrl+F10: switch the HUD between game and OBS
		Hotkey hotkeyEffectMenu{ 0x76, true };    // Ctrl+F7: pick one particular effect
		Hotkey hotkeyPlayerReset{ 0x77, true };   // Ctrl+F8: recover the player, including after death

		// [Twitch]
		bool        twitchEnabled{ true };
		std::string twitchChannel;               // login name, empty = no voting
		bool        proportionalVoting{ false };  // false: most votes wins, true: chance = share of votes
		int         voteEffectCount{ 3 };         // number of named effects, before the optional random choice
		bool        randomEffectOption{ false };  // adds "Zufälliger Effekt" as an extra option
		bool        alternateVoteNumbers{ true };  // alternate two groups of the configured size
		bool        randomVoteNumbers{ false };    // overrides alternation, excludes the previous round's numbers
		bool        chatMessages{ false };        // post vote options into chat (needs a login)
		bool        chatWinnerMessage{ true };    // also post the winner
		std::string clientId{ "j9cmefqswt6ukk7caoy63k2ffbvixg" };  // Client ID of the mod's Twitch application (public, not a secret)
		bool        openBrowserForLogin{ true };

		[[nodiscard]] bool VotingEnabled() const { return twitchEnabled && !twitchChannel.empty(); }
		[[nodiscard]] bool ChatMessagesEnabled() const { return VotingEnabled() && chatMessages; }

		// [UI]
		bool          streamerMode{ false };
		float         uiScale{ 1.2f };
		std::string   fontFile;  // empty = the mod's own font (SKSE/Plugins/TotallySkyrimChaos/Fonts)
		bool          showTimerBar{ true };
		bool          showEffectList{ true };
		bool          showVotePanel{ true };
		bool          votePanelRight{ false };
		std::uint32_t accentColor{ kDefaultAccent };  // RRGGBB

		static constexpr std::uint32_t kDefaultAccent{ 0xE8E3D6 };  // the off-white of Skyrim's menus

		// [Effects] effect id -> weight (0 = disabled)
		std::unordered_map<std::string, int> effectWeights;

		static Config& Get();

		void Load();

		[[nodiscard]] int WeightFor(std::string_view a_id, int a_default) const;
	};
}
