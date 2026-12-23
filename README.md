# Totally Skyrim Chaos

**[English](#english)** · **[Deutsch](#deutsch)**

## English

A chaos mod in the style of the GTA V chaos mod for **Skyrim Anniversary Edition 1.7.104** (SKSE plugin).
By default, a new effect starts every 30 seconds. Twitch chat can vote for it, or the mod can pick one at random.
The top bar shows the time until the next effect. Voting choices appear on the left by default.
On the right, each timed effect has its own bar showing how much time is left.
In-game texts, chat messages and the config tool are available in **English and German**.

### Four rounds in Whiterun

These screenshots show the German HUD. Click any image to open it at full resolution (2560 × 1440).

| [![An oversized guard walks past the tree in Whiterun](docs/images/giants-and-dwarves.jpg)](docs/images/giants-and-dwarves.jpg) | [![A view beneath Whiterun with two separate effect timers on the right](docs/images/noclip.jpg)](docs/images/noclip.jpg) |
|---|---|
| **Giants and Dwarves** is active. Type `5` in chat to vote for **Noclip**. | **Noclip** takes you beneath the streets. Now `3` is a vote for **Chicken Army**. |
| [![Chickens crowd the street and perch on a stone wall](docs/images/chicken-army.jpg)](docs/images/chicken-army.jpg) | [![The Dragonborn stands by the tree in underwear, with a chicken nearby](docs/images/stripped-bare.jpg)](docs/images/stripped-bare.jpg) |
| **Chicken Army** takes over Whiterun. This time, `5` is a vote for **Stripped Bare**. | **Stripped Bare** leaves you in your underwear. At least one chicken sticks around. |

### Requirements (game)

| | |
|---|---|
| Skyrim | Special Edition + Anniversary Upgrade, **1.7.104** (Steam) |
| SKSE64 | **2.3.1** or newer |
| Address Library for SKSE Plugins | **v13** ("All in One", contains `versionlib-1-7-104-0.bin`) |
| Mod manager | Mod Organizer 2 |

There is no `.esp`, so the mod does not take up a plugin slot.

### Installation

Download `TotallySkyrimChaos-<version>.zip` from the [releases](https://github.com/sempt3x/TotallySkyrimChaos/releases)
and install it in MO2 with *"Install a new mod from an archive"*.

**Updating with the zip:** if you install a new version over the old one in MO2, MO2 also replaces
`TotallySkyrimChaos.ini`. Write down your channel, keys and weights first (or back up the INI) and enter them again
in the config tool afterwards. The Twitch login is not stored in the INI and is kept.

### Building

Requirements: Visual Studio 2026 with the C++ workload (it includes CMake and vcpkg), git and the .NET 10 SDK for
the config tool (comes with Visual Studio; without it only the plugin is built).

```powershell
git submodule update --init --recursive   # only the first time / after cloning
.\build.ps1
```

Output:

- `build\mod\SKSE\Plugins\TotallySkyrimChaos.dll` (+ `.pdb` and `.ini`)
- `build\mod\TotallySkyrimChaos-Konfig.exe` (config tool, self-contained, about 60 MB)
- `dist\TotallySkyrimChaos-<version>.zip`: install it in MO2 with *"Install a new mod from an archive"*

Build straight into an MO2 mod folder (press F5 in MO2 afterwards):

```powershell
.\build.ps1 -DeployDir "C:\Path\to\MO2\mods\Totally Skyrim Chaos"
```

When deploying, the INI is only created if it does not exist yet, so your own changes are kept.

The first build takes longer (vcpkg packages and CommonLibSSE-NG, about 15 minutes), after that only seconds.

### Settings (config tool)

**`TotallySkyrimChaos-Konfig.exe`** is in the mod folder. In MO2: right-click the mod → *"Open in Explorer"* →
double-click the .exe. Best used while the game is closed, because changes take effect the next time the game starts.

| Page | Contents |
|---|---|
| General | Language (Deutsch/English), timing, chaos on load, trigger circles, scenes, log folder |
| Effects | Turn every effect on or off and weight it, with its share in percent |
| Keys | Click a key and press the new one; warns about F5/F9, duplicates and game keys |
| Twitch | Channel, effects per vote, voting mode, vote numbers, chat messages, **"Sign in with Twitch"**, own Client ID |
| Display | Streamer mode, size, timer bar, effect list, vote panel, font, bar colour |
| [Installation](docs/images/config-installation.png) | MO2 setup and updates, open the mod folder, check for the DLL, INI, OBS page and fonts |

| ![Config tool: General page](docs/images/config-general.png) | ![Config tool: Effects page](docs/images/config-effects.png) |
|---|---|
| *General:* language, timing, scenes | *Effects:* turn on/off and weight every effect |
| ![Config tool: Twitch page](docs/images/config-twitch.png) | ![Config tool: Display page](docs/images/config-display.png) |
| *Twitch* shows eight effects plus the random choice | *Display:* size, bars, font and colour |

**Save** (or Ctrl+S) writes to `SKSE\Plugins\TotallySkyrimChaos.ini`. Comments and the order of the INI are kept,
only the lines you changed are touched. The tool is a single .exe (WPF on .NET 10, runtime included), so nothing
has to be installed. If it is not in the mod folder, it asks for the INI.

You can still edit the INI directly (MO2: right-click the mod → *"Information…"* → *"INI Files"*).

The tool looks like a Skyrim menu and uses the language chosen under *General → Language* (with *Automatic*, the
language of Windows). A change applies in the tool immediately and in the game from the next start.

### Language and look

| INI (`[General]`) | |
|---|---|
| `sLanguage = auto` | Language of the game: German Skyrim = German, otherwise English |
| `sLanguage = en` / `de` | Always English / always German (also `english`, `deutsch`, …) |

The language applies to effect names, timer bar, vote panel, in-game notices and the messages in Twitch chat. The
tool writes key names in the chosen language into the INI (`Page Down` or `Bild ab`); the plugin understands both.

The in-game display uses the bundled font **Barlow Condensed** (similar to Skyrim's menu font Futura Condensed),
bars with pointed ends like Skyrim's health and magicka bars and the white of Skyrim's menus
(`sAccentColor = E8E3D6`). Gold (`D9B56A`) or other colours can be picked under *Display*, your own font via
`sFontFile`. Active effects use [Barlow Semi Condensed ExtraBold](https://github.com/google/fonts/tree/main/ofl/barlowsemicondensed)
by default. At 1080p and a scale of 1.0, names are 31 px and the bars showing time left are 12 px high.
**Display → Size** defaults to **1.2** in game and in OBS. An existing `[UI]` value for `fScale` takes precedence.
Voting choices use Barlow Condensed Bold.
The numbers scale with the resolution independently of the layout zoom. Each choice gets its own translucent
strip showing only the number and effect name, for example **3: Slow Motion**.
Under **Display → Vote position**, choose **Left** (default) or **Right** for both the game and OBS.
On the right the choices appear above the active effects. The corresponding `[UI]` key is `bVotePanelRight`
(`0` for left, `1` for right).

### Controls

| Key | Function |
|---|---|
| **End** | Pause / resume chaos |
| **Page Down** | Trigger the next effect right away (ends a running vote) |
| **Page Up** | Test mode: trigger all effects one after another |
| **Ctrl+F7** | [Effect menu](#effect-menu): start or stop a particular effect |
| **Ctrl+F8** | Reset the player and camera, including after death before the loading screen |
| **Insert** | Twitch: sign in again / switch account (only with chat messages) |
| **Ctrl+F10** | Switch the chaos HUD between the game and [OBS only](#streamer-mode-in-obs) for this session |

The keys can be changed by name in `SKSE\Plugins\TotallySkyrimChaos.ini` under `[Hotkeys]`, e.g. `sToggle = F7`,
`sNextEffect = Ctrl+N` or `sTestMode = none`. F5 and F9 are quicksave and quickload in Skyrim, so don't use them.
The keys do nothing while the console (`~`) is open.

### Effect menu

**Ctrl+F7** (`sEffectMenu`) opens a list of all effects in the game, including those with weight `0`.
Select with **Up/Down**, page with **Left/Right** and press **Enter** to start the effect. Pressing **Enter** on a
running timed effect ends it. You can keep walking and fighting meanwhile. The countdown and trigger circles wait
until you close the menu with **Ctrl+F7**. If an effect cannot start, the menu tells you why. Conflict rules still
apply. *Every NPC Dies* asks you to press **Enter** twice. The menu never appears in OBS browser source output.

### Reset player

Press **Ctrl+F8** on foot to end active chaos effects, cancel delayed repeats and refill health, stamina
and magicka. After death, press it **before Skyrim starts loading a save**. The mod revives the existing
character with inventory reset disabled. *Stripped Bare* returns the items it stored. Items already dropped,
spent or destroyed stay that way.

The mod uses a recent nearby spot where you stood on the ground in the same cell, if available.
It restores the last normal first- or third-person view and checks the camera again after the transition.
The shortcut also works while chaos is paused. It does not save, reload or end a Twitch vote.
Changing saves cancels the reset. Try it on a separate save first.

Change or clear the shortcut under **Keys → Reset player** or set `sPlayerReset` under `[Hotkeys]`.
F5 and F9 are reserved, including with modifiers.

### Invisible trigger circles

Turn on **General → Trigger circles → Enable invisible trigger circles** in the config tool and restart Skyrim.
This is **off by default**, including with an older INI. The switch is `bTriggerCircles = 1` under `[General]`.

The mod randomly places invisible circles outdoors, including in cities. Entering or running through one
starts an extra effect from your enabled effects. The current Twitch vote stays open. Each circle triggers once.
Loading a save generates new locations. Circles are inactive while chaos is paused, during scripted scenes
and in interiors.

### Twitch voting

1. Enter the channel name in the INI under `[Twitch]`: `sChannel = yourchannel`
2. Under **Twitch → Effects per vote**, choose **2 to 8** effects (default **3**). Save and start the game.
   If fewer distinct effects are available, the list will be shorter.
3. Type the number shown next to an effect into chat, by itself. Each viewer has one vote per round and can
   change it with a new message.
4. When the timer at the top runs out, the winner starts (ties are decided by chance) and a new vote begins.

The mod only reads the public chat, anonymously and encrypted (`wss://irc-ws.chat.twitch.tv`). That needs no
login, password or token. If the connection drops, the mod reconnects automatically. Connection details are in
the log.

Options in `[Twitch]`:

| Setting | Effect |
|---|---|
| `bProportionalVoting = 1` | Chance matches the share of votes instead of "majority wins" |
| `iVoteEffectCount = 3` | Offers up to 3 named effects per round. Choose a value from 2 to 8 |
| `bRandomEffectOption = 1` | Adds “Random effect” to the configured choices, for a maximum of 9 options |
| `bAlternateVoteNumbers = 1` | Alternates two groups of numbers, e.g. 1–6 and 7–12 with six choices |
| `bRandomVoteNumbers = 1` | Skips the previous round’s numbers. Draws from 1–9 for up to four choices and up to twice the configured number of choices for larger votes. Overrides alternating numbers |

Under **Twitch → Vote numbers**, choose **Fixed**, **Alternating** or **Random**. New configurations use
**Alternating**. Both changing modes ignore late votes from the previous round. An older INI with
`bAlternateVoteNumbers = 0` keeps fixed numbers starting at 1 until you change it. The preview includes
the optional random choice. With eight effects plus that choice, the second group runs from **10 to 18**.

If an effect appears in two of the last three rounds, it sits out the next **two or three rounds** at random.
All displayed effects count, even with zero votes. Each counts once per round. Without Twitch, the same rule
applies to regular random draws. Extra circle effects and test mode do not advance the count. If no other
effect can start, a resting one can return early. A weight of `0` still excludes an effect from these draws.

#### Streamer mode in OBS

By default, the timer, effects and vote panel appear in the game. To share them with viewers, enable
**Capture third-party overlays** in OBS Game Capture for `SkyrimSE.exe` and check the preview.

| ![OBS preview with voting choices on the left](docs/images/vote-options-left.png) | ![OBS preview with voting choices above the active effects on the right](docs/images/vote-options-right.png) |
|---|---|
| **Left** (default) | **Right**, above the active effects |

To keep the choices a surprise and show the chaos HUD only to viewers, follow these steps.

1. Open the installed mod folder in MO2. Add `SKSE\Plugins\TotallySkyrimChaos\OBS.html` to OBS as a
   **Browser** source with **Local file** enabled. Set the width and height to the game resolution and place
   the source above Game Capture.
2. Select **Display → Streamer mode → Stream only (OBS)** in the config tool, save, start Skyrim and load a character.
3. Check the preview. **Ctrl+F10** switches modes during play and keeps the current vote and timer running.

The browser source goes transparent in normal mode, during loading and shortly after the game closes.
It reads `OBS-state.json` next to `OBS.html` and uses the bundled font. Keep the folder writable.
The INI defaults are `bStreamerMode = 0` under `[UI]` and `sStreamerMode = Strg+F10` under `[Hotkeys]`.
If you read chat, turn off optional chat messages to avoid seeing the choices and winner there.

#### Chat messages (optional, with Twitch login)

Reading anonymously is enough for voting. If the mod should also **write** the options and the winner **into chat**,
it needs a login. A token is never entered by hand:

| What | Who | Where |
|---|---|---|
| **Client ID** | built into the mod | nothing to do. Not a password, the same for all users |
| **Login (token)** | every streamer themselves | via the browser, stored encrypted per Windows user in `Documents\My Games\Skyrim Special Edition\SKSE\TotallySkyrimChaos_TwitchLogin.dat` |

**Sign in with the config tool (easiest):** page *Twitch* → **"Sign in with Twitch"**. The browser opens
`twitch.tv/activate`. Sign in there with the account that should write (your own channel or a bot account) and
click **Authorize**. The tool turns chat messages on; then **Save**. You can also sign out and switch accounts there.

**Or in game:**

1. Set `bChatMessages = 1` in the INI.
2. Start the game. The browser opens `twitch.tv/activate`. Click **Authorize** with the account you want.
3. Switch account or sign in again: **Insert** key (`sTwitchLogin`). Sign out: delete the `.dat` file.

You can check the signed-in account in the configuration tool. The mod renews the login automatically and checks
it every hour. A token is never shown or typed anywhere. Signing in again revokes the old login at Twitch.

The login code is deliberately not shown in game. Otherwise a viewer could see it on stream and link their own
account. If no browser opens, the link is in the SKSE log.

**Own Client ID (optional):** the mod brings its own Client ID. If you'd rather use your own Twitch application
(the authorization page then shows your app's name, and you don't depend on the mod author's app):

1. Turn on two-factor authentication for your Twitch account (Twitch requires it for developers).
2. Register an application at <https://dev.twitch.tv/console/apps>: Redirect URL `http://localhost:3000`,
   Category *Game Integration*, Client Type **Public**.
3. Enter the Client ID in the INI at `sClientId =`. No client secret is needed.

After changing the Client ID, the mod notices on the next start that the stored login belongs to the old Client ID
and opens the login in the browser once.

### Effects (63)

**Instant**

A Dragon! Again?! · Ambush! · Angry Mob · Chicken Army · It's Raining Cheese · Instant Death ·
Fast Travel to Nowhere · Where Am I? · Jail Time · Tripped Over Your Own Feet ·
Divine Mercy · 1000 Septims! · Ultimate Wealth · Tax Audit: Bankrupt · Butterfingers · FUS RO DAH! ·
Sudden Weather Change · Every NPC Dies · Wild Beasts · Surprise Colleagues · Half the Wait · Twice the Wait ·
5 Healing Potions · 5 Stamina Potions · 5 Magicka Potions · 5 Poison Bottles

**Timed**

Lydia Invasion · Speedrun · Snail's Pace · Moon Jump · Giant Dragonborn · Pocket-Sized · Frozen Solid ·
Fisheye · Invincible · Invisible · Slow Motion · Double Speed · Where's the HUD? · Peace, Love and Sweetrolls · Weather Disco ·
Earthquake · Giants and Dwarves · Off Balance · Teleport Terror · Slow Poison · Infinite Stamina · Infinite Magicka ·
Reversed Keys · Swim Anywhere · Noclip · One Punch Man · Lag Spike · Fake Loading Screen · Black Screen ·
White Screen · Double Trouble · NPCs Ignore You · Everyone Attacks You · Women Swarm You · Men Swarm You ·
Battle Music · Run for Your Lives! · Stripped Bare

Each effect has a weight in the INI. A value of `0` removes it from the draw and voting.

The mod skips effects that conflict with an active one. This also applies to test hotkeys, trigger circles
and repeats. If a Twitch option becomes incompatible during the vote, the mod checks the next option when
voting ends. If nothing fits, no effect starts. For example, **Fake Loading Screen** and **Reversed Keys**
cannot run together. **Peace, Love and Sweetrolls** prevents new ambushes.

- Each potion or poison effect adds five bottles of a randomly chosen variety to your inventory for later use.
  **Double Trouble** gives you two stacks of five, which can be different varieties. You can adjust the four
  effects independently in the config tool under *Player*.
- **Wild Beasts** spawns one to three random attackers, including sabre cats, bears, wolves, trolls and frostbite
  spiders. **Ambush!** keeps its wider pool.
- **Surprise Colleagues** (`surprise_colleagues`) brings a mixed crowd of hostile monsters: 10 to 14 outdoors, 7 to 9
  indoors. Each kind appears once before any repeats. Strong ones can be among them at any level.
- Spawn effects stop once **40 living spawned characters** are near you. That also covers repeated starts from the
  effect menu. Defeat some of them or move on to make room.
- **Battle Music** requests Skyrim's combat music for the configured short duration, even outside combat.
  **Run for Your Lives!** makes nearby NPCs flee from you for 15 seconds. Scripted scenes take priority.
- **Half the Wait** and **Twice the Wait** change only the countdown to the next effect, including the Twitch
  voting window. A 30-second round becomes 15 or 60 seconds. With **Double Trouble**, both adjustments apply
  immediately to the same round, giving 7.5 or 120 seconds. Skipping the round also clears the adjustment.
- **Double Trouble** triggers other instant effects again after 0.65 seconds if they can still run.
  New timed effects run once for twice their duration. Effects already running keep their remaining time.
- **Reversed Keys** swaps forward/back and left/right on the keyboard. Pausing or ending the effect restores the
  bindings. **Fake Loading Screen** blocks gameplay controls for six seconds while combat continues. Black and
  white screens leave controls available. All three cover the game in OBS mode too. **Lag Spike** simulates stutter
  with short bursts of slow motion.
- **Fast Travel to Nowhere** picks one of 16 outdoor destinations using Skyrim's `coc` command, such as
  `WhiterunOrigin`, `SolitudeOrigin` or `RiverwoodBridge`. It skips your current cell and the previous target.
- **Where Am I?** picks a nearby reachable point. **Teleport Terror** jumps every 1.5 seconds for 12 seconds and
  returns you to the start. **Noclip** disables collision for 15 seconds. **Off Balance** repeatedly knocks you
  down without applying damage directly. Falls and enemies are still dangerous.
- **Slow Poison** deals 3 damage per second. The two infinite resource effects continuously refill the respective
  bar. **Swim Anywhere** plays the swimming animation on land and restarts it when you land after a jump.
  Animation mods and camera perspective can affect what you see.
- **Noclip** and **Swim Anywhere** resume after fast travel for the time left on their timers.
- **Women Swarm You** and **Men Swarm You** make nearby adults come running, surround you and follow you for
  20 seconds. Temporary extras fill the crowd up to about 16 people outdoors and 10 indoors, so it also works in
  the wilderness. The extras are harmless and disappear afterwards. Everyone else returns to their routine.
- **Invincible** (`god_mode`) protects against damage. Its timer appears only after Skyrim confirms God Mode.
  Opening menus and moving through doors keep protection active. **End** pauses it along with chaos.
  While protected, you cannot roll **Slow Poison**, **Instant Death**, **Infinite Stamina** or **Infinite Magicka**.
  If one of those timers is already running, **Invincible** waits until it ends before becoming eligible again.
  Turning on God Mode with `tgm` ends those timers on the next gameplay tick. **5 Poison Bottles** remains available.
- **Invisible** (`invisible`) hides you from NPCs and
  silences movement for the normal duration (90 seconds by default). Opening doors, picking up items and
  attacking, including a sneak kill, leave the effect running. You may still see a faint outline of your character.
- **NPCs Ignore You** (`ignored`) blocks detection, interrupts attacks on you and prevents new bounties for
  the short duration (30 seconds by default). Existing bounties remain, and you can still pay them off.
  It runs separately from **Invisible** and **Jail Time**. A quest can still force a reaction. Deaths,
  stolen item ownership and quest consequences persist.
- **Everyone Attacks You** provokes nearby NPCs for 15 seconds. When the effect ends, previously friendly NPCs
  stop attacking and resume their routines. New bounties incurred during this window are removed in each hold.
  Pre-existing bounties and enemies remain. Deaths and quest consequences are permanent.
- **Chicken Army** and **It's Raining Cheese** spawn 30 chickens and 50 cheese wheels respectively in waves.
  **Ultimate Wealth** adds 500,000 septims. **Jail Time** sends you to a hold's jail and adds a bounty of
  500 septims if you had none there. Skyrim handles confiscation and release.

### Saves and lasting consequences

**Use a separate save.** *Every NPC Dies* (`kill_all_npcs`) is off by default. Switch it on individually in the
config tool or give it a positive weight in the INI. *All on* skips it. It targets living NPCs currently managed
by Skyrim, including quest NPCs. Unloaded NPCs outside the process lists are beyond its reach. *One Punch Man*
can also kill quest NPCs with a single melee hit. Deaths can permanently break quests.

- *Stripped Bare* (`clear_inventory`) stores your inventory for the short effect duration (30 seconds by default).
  You get the original items back, including equipped gear, favorites and number keys. You keep anything you
  pick up during the effect. Quest items and hidden items stay with you. If the mod cannot find a matching
  variant, it skips that selection. Other copies keep their own equipment, favorite and hotkey settings.
- If you save during *Stripped Bare*, keep the matching SKSE co-save and the mod installed. Loading that save
  returns the stored items after the loading screen. Earlier versions deleted items permanently and cannot
  recover them from an affected save.
- Chaos pauses during character creation and by default during scripted scenes. For `iChaosInScenes`, use `1`
  for a limited selection or `2` for all effects, which can break quests.
- The SKSE co-save records temporary changes such as speed, clones and the start of *Teleport Terror*.
  The mod undoes these changes about two seconds after loading.
- When you start a new game or load a save (including **F9**), the mod checks God Mode immediately and
  again over the first five seconds of gameplay. It turns off manual God Mode even if chaos is paused.
  A new **Invincible** effect can still run. The mod also removes excess health, stamina and magicka from
  earlier refills. Missing points, base stats and equipment bonuses stay unchanged.

### Testing

1. Start a new game or use a **test save**.
2. Start the game through SKSE (in MO2: `skse64_loader`).
3. Check the log: `Documents\My Games\Skyrim Special Edition\SKSE\TotallySkyrimChaos.log`
   (list of all effects, spawn pools, overlay status and every triggered effect).
4. On a disposable save, cycle through available effects with **Page Up**. This ignores weights except for
   *Every NPC Dies*, which requires explicit activation. Test pausing with **End** and saving during *Teleport Terror*.
5. Enter your Twitch channel, type a displayed number in chat and switch with **Ctrl+F10**. Check that the
   numbers, names and position match in the OBS preview and that the chosen effect starts when the timer expires.
6. Look for `Vote #` in the log to check which effects were offered, and `random_teleport: coc` for the
   destination. With circles enabled, explore outdoors and look for `Trigger circle:` when an extra effect starts.
7. Test **Ctrl+F8** while alive and just after death, once in each camera view. Check movement, camera switching,
   equipped gear, favorites and enchanted items. Look for `Player reset:` in the log.
8. For a targeted test, open the effect menu with **Ctrl+F7** and start the effect with **Enter**. With **Invisible**,
   cross a loading door, loot a container and make a sneak kill. Check detection again after the timer expires.
9. With **NPCs Ignore You**, test theft and assault in sight of a guard, with and without a prior bounty.
   Compare both balances before and after the effect. Repeat with **F5** and **F9** during the effect.
10. With **Invincible**, look for `God mode verified on` before `Started ... god_mode`. Check health after a hit
    and after going through a loading door. Pause and resume with **End**. Verify that damage works again after
    `God mode verified off` at expiry and after reloading a save with **F9**.
11. Enable only **Invincible** and **Slow Poison**. Press **Page Down** several times. Only one timer should run.
    During **Slow Poison**, turn on `tgm`, close the console and check that the timer disappears. Turn `tgm` off
    and check that poison damage does not resume.
12. Equip two copies of the same weapon with different enchantments and number keys. Pick up a plain copy
    during **Stripped Bare**. Check both hands, enchantments, favorites and number keys after the effect.
    Repeat with **F5** and **F9** during the effect. Look for `clear_inventory: skipped selection` in the log.

After configuring CMake you can test effect logic, voting, OBS, configuration and crash reporting without Skyrim.

```powershell
cmake --build build --config Release --target TSCVotingTests TSCCrashLogTests
.\build\Release\TSCVotingTests.exe
.\build\Release\TSCCrashLogTests.exe
dotnet run --project tests/ConfigTool/IniTests.csproj -c Release
```

### Finding a crash report

In the config tool, choose **General → Diagnostics → Open log folder**.

- `TotallySkyrimChaos-crash.log` contains the latest crash the mod captured. Check the timestamp, exception,
  fault location and call stack. The report lists up to 16 recent events and the mod step on the failing thread
  when available. The last effect alone does not establish the cause. Keep `TotallySkyrimChaos.pdb` beside the
  DLL so the report can include function names and line numbers.
- `TotallySkyrimChaos.log` records the current session. After restarting, look in `TotallySkyrimChaos.1.log`
  for the previous session. The mod keeps up to five previous logs. They can contain local paths, Twitch names
  and a temporary sign-in link if the browser did not open. Remove those details before sharing a session log.

A freeze or forced shutdown can leave no new report. Check the last entries in the matching session log
and any other installed crash logger. The mod forwards the exception to the previous handler.

### Project structure

```
src/
  main.cpp              SKSE entry point, messages (data loaded, save loaded)
  Controller.*          Timer, vote rounds, hotkeys, co-save
  EffectSelection.h     Weighted draws and cooldowns for repeated choices
  TriggerCircles.h      Outdoor circle locations and movement checks
  PlayerReset.*         Recovery after death, ground position and camera
  Hotkey.*              Key names from the INI ("Page Down", "Ctrl+K", "Bild ab", ...)
  Lang.h                German/English: Tr("deutsch", "english")
  Twitch/
    TwitchChat.*        Chat connection (WinHTTP WebSocket), anonymous or signed in, reconnect, messages
    TwitchAuth.*        Twitch login (device code), validate/renew/revoke, encrypted storage (DPAPI)
    Http.*              Small HTTPS helper
    VoteBox.*           Vote counting (thread-safe)
  Overlay.*             Hook on IDXGISwapChain::Present, Dear ImGui setup
  HUD.*                 Timer bar, effect list and vote panel in the style of Skyrim's menus
  HUDTypes.h            Data the controller hands to the HUD every frame
  StreamOverlay.*       Live data for the local OBS browser source
  Game.*                Helpers (spawning, console commands, nearby actors, spawn pools)
  Config.*              INI parsing
  CrashLog.*            Recent events and crash reports with call stacks and PDB symbols
  Effects/
    Effect.h            Base class
    SpawnEffects.cpp    Dragon, monsters, mob, chickens, cheese, Lydia
    PlayerEffects.cpp   Death, wealth, balance, speed, size, FOV
    InventoryEffect.cpp Temporary storage, equipment and favorites
    ActorEffects.cpp    Resources, poison, NPCs, combat, animations
    Stealth.*           Player detection, invisibility, movement noise and bounties
    ControlEffects.cpp  Input, screens, lag, double effects
    TravelEffects.cpp   Local teleports, jail, noclip
    WorldEffects.cpp    Fus Ro Dah, weather, slow motion, HUD, pacifism, earthquake, ...
data/SKSE/Plugins/TotallySkyrimChaos.ini
data/SKSE/Plugins/TotallySkyrimChaos/Fonts/   Barlow Condensed & Semi Condensed (SIL Open Font License)
data/SKSE/Plugins/TotallySkyrimChaos/OBS.html  Viewer-only overlay
tools/ConfigTool/       Config tool (C#, WPF, .NET 10)
  Theme.xaml            Skyrim menu look (colours, lines, buttons, switches)
  Core/Strings.cs       All texts of the tool in German and English (Core/Loc.cs switches)
  Controls/             Tracked (letter-spaced capitals), SkyrimDialog, SettingRow
  Core/IniFile.cs       Edits the INI without changing comments or order
  Core/HotkeyText.cs    Key names like src/Hotkey.cpp
  Core/TwitchLogin.cs   Device code login and the same encrypted file as the plugin
  Model/EffectCatalog.cs  List of effects (name, duration, default weight)
lib/commonlibsse-ng     Git submodule (alandtse/CommonLibSSE-NG, branch ng)
docs/images/            Screenshots for this README
THIRD-PARTY-NOTICES.md  Authors and licenses of the bundled libraries and the font
```

To add a new effect: derive a class from `Chaos::Effect`, implement `Start()` (and `Stop()` for timed effects) and
register it in `Add...Effects()` with a German and an English name. Then add a line to the INI under `[Effects]` and
to `tools/ConfigTool/Model/EffectCatalog.cs` (if it is missing there, the tool still shows the effect under "More").

### Planned

- More effects

### Credits

- **Development:** [sempt3x](https://github.com/sempt3x) together with Claude (Anthropic).
- **Idea:** inspired by [Chaos Mod V](https://github.com/gta-chaos-mod/ChaosModV) for GTA V.
- **Libraries:** [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG), [Dear ImGui](https://github.com/ocornut/imgui),
  [MinHook](https://github.com/TsudaKageyu/minhook), [nlohmann/json](https://github.com/nlohmann/json),
  [spdlog](https://github.com/gabime/spdlog), [DirectXTK](https://github.com/microsoft/DirectXTK),
  [DirectXMath](https://github.com/microsoft/DirectXMath) and [rapidcsv](https://github.com/d99kris/rapidcsv).
  Authors and full license texts: [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).
- **Font:** [Barlow](https://github.com/jpt/barlow) by The Barlow Project Authors (SIL Open Font License 1.1).
- **Config tool:** built on [.NET](https://github.com/dotnet/runtime) and [WPF](https://github.com/dotnet/wpf) by the
  .NET Foundation and Contributors (MIT), both bundled into the .exe.
- **Required, not included:** [SKSE64](https://skse.silverlock.org/) by the SKSE team and
  [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444) by meh321.
- **Screenshots:** taken in game with this mod.

The Elder Scrolls V: Skyrim is a trademark of ZeniMax Media Inc. / Bethesda Softworks, Twitch is a trademark of
Twitch Interactive, Inc. This is an unofficial fan mod and is not affiliated with or endorsed by them.

### License

GPL-3.0-or-later (required by CommonLibSSE-NG), see `LICENSE`. The licenses of the bundled libraries and the font
are in [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md). Both files are also in the zip, under
`SKSE/Plugins/TotallySkyrimChaos/`.

Font: Barlow, Copyright 2017 The Barlow Project Authors (https://github.com/jpt/barlow), under the SIL Open Font
License 1.1 (`SKSE/Plugins/TotallySkyrimChaos/Fonts/OFL.txt`). It is also embedded in the config tool.

Config tool: contains the .NET 10 runtime and WPF, Copyright (c) .NET Foundation and Contributors, under the MIT
license. The license and the notices of the components inside the .NET runtime are in the zip as
`SKSE/Plugins/TotallySkyrimChaos/DOTNET-LICENSE.txt` and `DOTNET-THIRD-PARTY-NOTICES.txt`.

---

## Deutsch

Eine Chaos-Mod im Stil der GTA-V-Chaos-Mod für **Skyrim Anniversary Edition 1.7.104** (SKSE-Plugin).
Standardmäßig startet alle 30 Sekunden ein neuer Effekt. Der Twitch-Chat kann darüber abstimmen oder die Mod
wählt ihn zufällig aus. Der Balken oben zeigt die Zeit bis zum nächsten Effekt. Die Abstimmung steht standardmäßig
links. Rechts hat jeder zeitlich begrenzte Effekt einen eigenen Balken für die Restzeit.
Texte im Spiel, Chatnachrichten und Konfig-Tool gibt es auf **Deutsch und Englisch**.

### Vier Runden in Weißlauf

Klicke auf ein Bild, um es in voller Auflösung (2560 × 1440) zu öffnen.

| [![Eine riesige Wache geht am Baum in Weißlauf vorbei](docs/images/giants-and-dwarves.jpg)](docs/images/giants-and-dwarves.jpg) | [![Blick unter Weißlauf mit zwei getrennten Restzeitbalken rechts](docs/images/noclip.jpg)](docs/images/noclip.jpg) |
|---|---|
| **Riesen und Zwerge** läuft. Mit `5` im Chat stimmst du für **Noclip**. | **Noclip** bringt dich unter die Straßen der Stadt. Jetzt steht die `3` für **Hühner-Armee**. |
| [![Hühner tummeln sich auf der Straße und auf einer Steinmauer](docs/images/chicken-army.jpg)](docs/images/chicken-army.jpg) | [![Das Drachenblut steht in Unterwäsche am Baum, daneben ein Huhn](docs/images/stripped-bare.jpg)](docs/images/stripped-bare.jpg) |
| Die **Hühner-Armee** übernimmt Weißlauf. Diesmal stimmst du mit `5` für **Nackter Wahnsinn**. | **Nackter Wahnsinn** lässt dir nur die Unterwäsche. Ein Huhn leistet dir noch Gesellschaft. |

### Voraussetzungen (Spiel)

| | |
|---|---|
| Skyrim | Special Edition + Anniversary-Upgrade, **1.7.104** (Steam) |
| SKSE64 | **2.3.1** oder neuer |
| Address Library for SKSE Plugins | **v13** („All in One“, enthält `versionlib-1-7-104-0.bin`) |
| Mod-Manager | Mod Organizer 2 |

Eine eigene `.esp` gibt es nicht. Die Mod belegt also keinen Plugin-Slot.

### Installation

`TotallySkyrimChaos-<Version>.zip` unter [Releases](https://github.com/sempt3x/TotallySkyrimChaos/releases)
herunterladen und in MO2 über *„Mod aus Archiv installieren“* einspielen.

**Update über die Zip:** Installierst du eine neue Version in MO2 über die alte, ersetzt MO2 auch die
`TotallySkyrimChaos.ini`. Notiere dir vorher Kanal, Tasten und Gewichtungen (oder sichere die INI) und trage sie
danach im Konfig-Tool wieder ein. Die Twitch-Anmeldung liegt nicht in der INI und bleibt erhalten.

### Bauen

Voraussetzungen: Visual Studio 2026 mit C++-Workload (darin sind CMake und vcpkg enthalten), git und das
.NET 10 SDK für das Konfig-Tool (ist bei Visual Studio dabei; fehlt es, wird nur das Plugin gebaut).

```powershell
git submodule update --init --recursive   # nur beim ersten Mal / nach dem Klonen
.\build.ps1
```

Ergebnis:

- `build\mod\SKSE\Plugins\TotallySkyrimChaos.dll` (+ `.pdb` und `.ini`)
- `build\mod\TotallySkyrimChaos-Konfig.exe` (Konfig-Tool, eigenständig, etwa 60 MB)
- `dist\TotallySkyrimChaos-<Version>.zip`: in MO2 über *„Mod aus Archiv installieren“* einspielen

Direkt in einen MO2-Mod-Ordner bauen (danach in MO2 einmal F5 drücken):

```powershell
.\build.ps1 -DeployDir "C:\Pfad\zu\MO2\mods\Totally Skyrim Chaos"
```

Die INI wird beim Deploy nur angelegt, wenn sie noch nicht existiert. Eigene Änderungen bleiben also erhalten.

Der erste Build dauert länger (vcpkg-Pakete und CommonLibSSE-NG, ca. 15 Minuten), danach nur noch Sekunden.

### Einstellungen (Konfig-Tool)

Im Mod-Ordner liegt **`TotallySkyrimChaos-Konfig.exe`**. In MO2: Rechtsklick auf die Mod → *„Im Explorer öffnen“*
→ Doppelklick auf die .exe. Am besten bei geschlossenem Spiel, denn Änderungen gelten ab dem nächsten Spielstart.

| Seite | Inhalt |
|---|---|
| Allgemein | Sprache (Deutsch/English), Zeiten, Chaos beim Laden, Triggerkreise, Szenen, Log-Ordner |
| Effekte | jeden Effekt an/aus schalten und gewichten, mit Anteil in Prozent |
| Tasten | Taste anklicken und neue Taste drücken; warnt bei F5/F9, doppelten und Spieltasten |
| Twitch | Kanal, Effekte pro Abstimmung, Abstimmungsart, Abstimmungszahlen, Chatnachrichten, **„Mit Twitch anmelden“**, eigene Client-ID |
| Anzeige | Streamer-Modus, Größe, Timer-Leiste, Effektliste, Abstimmungsfeld, Schrift, Farbe der Leisten |
| [Installation](docs/images/config-installation.png) | Anleitung für MO2 und Updates, Mod-Ordner öffnen, DLL, INI, OBS-Seite und Schriften auf Vollständigkeit prüfen |

| ![Konfig-Tool: Seite Allgemein](docs/images/config-general.png) | ![Konfig-Tool: Seite Effekte](docs/images/config-effects.png) |
|---|---|
| *Allgemein:* Sprache, Zeiten, Szenen | *Effekte:* jeden Effekt an/aus schalten und gewichten |
| ![Konfig-Tool: Seite Twitch](docs/images/config-twitch.png) | ![Konfig-Tool: Seite Anzeige](docs/images/config-display.png) |
| *Twitch* zeigt acht Effekte plus Zufallsoption | *Anzeige:* Größe, Leisten, Schrift und Farbe |

Die Screenshots zeigen das Tool auf Englisch. Auf Deutsch sieht es genauso aus.

**Speichern** (oder Strg+S) schreibt in `SKSE\Plugins\TotallySkyrimChaos.ini`. Kommentare und Reihenfolge der INI
bleiben erhalten, es ändern sich nur die Zeilen, die du geändert hast. Das Tool ist eine einzelne .exe
(WPF auf .NET 10, Laufzeit enthalten), es muss also nichts installiert werden. Liegt es nicht im Mod-Ordner, fragt es
nach der INI.

Die INI lässt sich weiterhin auch direkt bearbeiten (MO2: Rechtsklick auf die Mod → *„Informationen…“* →
*„INI-Dateien“*).

Das Tool sieht aus wie ein Skyrim-Menü und spricht die Sprache, die unter *Allgemein → Sprache* gewählt ist
(bei *Automatisch* die Sprache von Windows). Ein Wechsel gilt im Tool sofort, im Spiel ab dem nächsten Start.

### Sprache und Aussehen

| INI (`[General]`) | |
|---|---|
| `sLanguage = auto` | Sprache des Spiels: deutsches Skyrim = Deutsch, sonst Englisch |
| `sLanguage = de` / `en` | immer Deutsch / immer Englisch (auch `deutsch`, `english`, …) |

Die Sprache gilt für Effektnamen, Timer-Leiste, Abstimmungsfeld, Hinweise im Spiel und die Nachrichten im
Twitch-Chat. Tastennamen schreibt das Tool in der gewählten Sprache in die INI (`Bild ab` oder `Page Down`);
das Plugin versteht beide.

Die Anzeige im Spiel nutzt die mitgelieferte Schrift **Barlow Condensed** (ähnlich Skyrims Menüschrift
Futura Condensed), Leisten mit spitzen Enden wie Skyrims Lebens- und Magieleiste und das Weiß der
Skyrim-Menüs (`sAccentColor = E8E3D6`). Gold (`D9B56A`) oder andere Farben lassen sich unter *Anzeige*
wählen, eine eigene Schrift über `sFontFile`. Aktive Effekte erscheinen standardmäßig in
[Barlow Semi Condensed ExtraBold](https://github.com/google/fonts/tree/main/ofl/barlowsemicondensed).
Bei 1080p und einer Skalierung von 1,0 beträgt die Schriftgröße 31 Pixel. Die Balken für die Restzeit sind 12 Pixel hoch.
Unter **Anzeige → Größe** ist für Spiel und OBS **1,2** voreingestellt. Ein gespeicherter Wert für `fScale`
im Abschnitt `[UI]` hat Vorrang.
Die Abstimmungsoptionen nutzen Barlow Condensed Bold.
Die Größe der Zahlen richtet sich unabhängig vom Layout-Zoom nach der Auflösung. Jede Option steht auf einem
eigenen halbtransparenten Streifen und zeigt nur Zahl und Effektname, zum Beispiel **3: Zeitlupe**.
Unter **Anzeige → Position der Abstimmung** wählst du **Links** (Standard) oder **Rechts** für Spiel und OBS.
Rechts stehen die Optionen über den aktiven Effekten. In der INI entspricht das dem Eintrag `bVotePanelRight`
unter `[UI]` (`0` für links, `1` für rechts).

### Steuerung

| Taste | Funktion |
|---|---|
| **Ende** | Chaos pausieren / fortsetzen |
| **Bild ab** | Sofort den nächsten Effekt auslösen (beendet eine laufende Abstimmung) |
| **Bild auf** | Testmodus: alle Effekte der Reihe nach auslösen |
| **Strg+F7** | [Effektmenü](#effektmenü): einen bestimmten Effekt starten oder beenden |
| **Strg+F8** | Spieler und Kamera zurücksetzen, auch nach dem Tod vor dem Ladebildschirm |
| **Einfg** | Twitch: neu anmelden / Konto wechseln (nur mit Chatnachrichten) |
| **Strg+F10** | Für diese Spielsitzung zwischen der Chaos-Anzeige im Spiel und [nur in OBS](#streamer-modus-in-obs) wechseln |

Die Tasten lassen sich in `SKSE\Plugins\TotallySkyrimChaos.ini` unter `[Hotkeys]` mit Namen ändern, z. B.
`sToggle = F7`, `sNextEffect = Strg+N` oder `sTestMode = keine`. F5 und F9 sind in Skyrim Schnellspeichern
und Schnellladen, die solltest du nicht verwenden. In der Konsole (`^`) reagieren die Tasten nicht.

### Effektmenü

**Strg+F7** (`sEffectMenu`) öffnet im Spiel eine Liste aller Effekte, auch derer mit Gewichtung `0`.
Mit **Pfeil hoch/runter** wählst du aus, mit **Pfeil links/rechts** blätterst du. **Enter** startet den Effekt.
Läuft ein Zeiteffekt schon, beendet **Enter** ihn. Du kannst dabei weiter laufen und kämpfen. Countdown und
Triggerkreise warten, bis du das Menü mit **Strg+F7** schließt. Kann ein Effekt nicht starten, nennt das Menü den
Grund. Die Konfliktregeln gelten weiterhin. Bei *Jeder NPC stirbt* musst du **Enter** zweimal drücken.
In der OBS-Browserquelle erscheint das Menü nicht.

### Spieler zurücksetzen

Drücke zu Fuß **Strg+F8**, um laufende Chaos-Effekte und ausstehende Wiederholungen zu beenden und
Gesundheit, Ausdauer und Magicka aufzufüllen. Drücke die Kombination nach dem Tod **vor dem automatischen
Laden**. Die Mod belebt die vorhandene Figur wieder, ohne ihr Inventar zurückzusetzen. *Nackter Wahnsinn*
gibt die eingelagerten Gegenstände zurück. Bereits weggeworfene, verbrauchte oder zerstörte Dinge bleiben weg.

Falls möglich, setzt die Mod dich an eine nahe Stelle in derselben Zelle zurück, an der du zuletzt auf dem
Boden standest. Sie stellt die letzte normale Ego- oder Außenansicht wieder her und prüft die Kamera nach
dem Übergang erneut. Die Taste funktioniert auch bei pausiertem Chaos. Sie speichert und lädt keinen Spielstand.
Eine Twitch-Abstimmung bleibt offen. Beim Wechsel des Spielstands bricht der Reset ab.
Teste das zuerst mit einem separaten Spielstand.

Unter **Tasten → Spieler zurücksetzen** kannst du die Kombination ändern oder löschen. In der INI heißt sie
`sPlayerReset` unter `[Hotkeys]`. F5 und F9 bleiben auch mit Zusatztasten gesperrt.

### Unsichtbare Triggerkreise

Wähle im Konfig-Tool **Allgemein → Triggerkreise → Unsichtbare Triggerkreise aktivieren** und starte Skyrim neu.
Die Funktion ist **standardmäßig aus**, auch mit einer älteren INI. Der Schalter entspricht
`bTriggerCircles = 1` unter `[General]`.

Die Mod verteilt unsichtbare Kreise zufällig im Freien, auch in Städten. Wenn du einen Kreis betrittst oder
durchläufst, startet ein zusätzlicher Effekt aus deiner aktivierten Auswahl. Die Twitch-Abstimmung läuft weiter.
Nach erfolgreicher Auslösung ist der Kreis verbraucht. Beim Laden eines Spielstands verteilt die Mod die Kreise
neu. Bei pausiertem Chaos, während geskripteter Szenen und in Innenräumen bleiben sie inaktiv.

### Twitch-Abstimmung

1. In der INI unter `[Twitch]` den Kanalnamen eintragen: `sChannel = deinkanal`
2. Unter **Twitch → Effekte pro Abstimmung** zwischen **2 und 8** Effekten wählen (Standard **3**).
   Speichern und das Spiel starten. Sind weniger unterschiedliche Effekte verfügbar, fällt die Auswahl kleiner aus.
3. Wer abstimmt, schreibt die angezeigte Zahl neben dem gewünschten Effekt allein in den Chat.
   Jeder Zuschauer hat eine Stimme pro Runde und kann sie durch eine neue Nachricht ändern.
4. Läuft der Timer oben ab, startet der Gewinner (bei Gleichstand entscheidet der Zufall) und eine neue
   Abstimmung beginnt.

Die Mod liest nur den öffentlichen Chat, anonym und verschlüsselt (`wss://irc-ws.chat.twitch.tv`). Dafür braucht
es weder Login noch Passwort oder Token. Bricht die Verbindung ab, verbindet sich die Mod automatisch neu.
Verbindungsdetails stehen im Log.

Optionen in `[Twitch]`:

| Einstellung | Wirkung |
|---|---|
| `bProportionalVoting = 1` | Chance entspricht dem Stimmenanteil statt „Mehrheit gewinnt“ |
| `iVoteEffectCount = 3` | Bietet pro Runde bis zu 3 benannte Effekte an. Einstellbar von 2 bis 8 |
| `bRandomEffectOption = 1` | Ergänzt „Zufälliger Effekt“ zusätzlich zu den eingestellten Effekten, insgesamt bis zu 9 Optionen |
| `bAlternateVoteNumbers = 1` | Wechselt zwischen zwei Zahlengruppen, zum Beispiel 1–6 und 7–12 bei sechs Optionen |
| `bRandomVoteNumbers = 1` | Lässt die Zahlen der letzten Runde aus. Zieht bei bis zu vier Optionen aus 1–9, ab fünf bis zur doppelten Optionszahl. Hat Vorrang vor dem Wechsel |

Unter **Twitch → Abstimmungszahlen** wählst du **Fest**, **Im Wechsel** oder **Zufällig**.
Neue Konfigurationen nutzen **Im Wechsel**. Bei beiden wechselnden Varianten zählen verspätete Stimmen
aus der vorigen Runde nicht mit. Eine ältere INI mit `bAlternateVoteNumbers = 0` behält feste Zahlen ab 1,
bis du die Auswahl änderst. Die Vorschau berücksichtigt auch „Zufälliger Effekt“. Bei acht Effekten plus
Zufallsoption reicht die zweite Zahlengruppe von **10 bis 18**.

Steht ein Effekt in zwei der letzten drei Runden zur Wahl, pausiert er für die nächsten **zwei oder drei Runden**.
Die Länge der Pause bestimmt der Zufall. Jeder Vorschlag zählt einmal pro Runde, auch ohne Stimmen.
Ohne Twitch gilt dieselbe Regel für die reguläre Zufallsauswahl. Triggerkreise und Testmodus zählen keine
zusätzlichen Runden. Kann sonst kein Effekt starten, darf ein pausierter Effekt früher zurückkehren.
Ein Gewicht von `0` schließt den Effekt weiterhin von der Auslosung aus.

#### Streamer-Modus in OBS

Standardmäßig siehst du Timer, Effekte und Abstimmung im Spiel. Damit auch deine Zuschauer sie sehen,
aktiviere in der OBS-Spielaufnahme für `SkyrimSE.exe` **Drittanbieter-Overlays aufnehmen** und prüfe die Vorschau.

| ![OBS-Vorschau mit den Abstimmungsoptionen links](docs/images/vote-options-left.png) | ![OBS-Vorschau mit der Abstimmung rechts über den aktiven Effekten](docs/images/vote-options-right.png) |
|---|---|
| **Links** (Standard) | **Rechts** über den aktiven Effekten |

Wenn du dich überraschen lassen möchtest, kannst du die Chaos-Anzeige nur im Stream einblenden.

1. Öffne in MO2 den installierten Mod-Ordner. Füge in OBS eine **Browserquelle** mit **Lokale Datei** hinzu
   und wähle `SKSE\Plugins\TotallySkyrimChaos\OBS.html`. Stelle Breite und Höhe auf die Spielauflösung ein
   und lege die Quelle über die Spielaufnahme.
2. Wähle im Konfig-Tool **Anzeige → Streamer-Modus → Nur im Stream (OBS)**, speichere, starte Skyrim und lade einen Spielstand.
3. Prüfe die Vorschau. Mit **Strg+F10** wechselst du während des Spiels die Ansicht. Stimmen und Timer bleiben erhalten.

Die Browserquelle wird im normalen Modus, beim Laden und kurz nach Spielende transparent. Sie liest
`OBS-state.json` neben `OBS.html` und nutzt die mitgelieferte Schrift. Der Ordner muss beschreibbar sein.
In der INI sind `bStreamerMode = 0` unter `[UI]` und `sStreamerMode = Strg+F10` unter `[Hotkeys]` voreingestellt.
Wenn du den Chat mitliest, schalte die optionalen Chatnachrichten aus, damit du dort keine Optionen oder Gewinner siehst.

#### Chatnachrichten (optional, mit Twitch-Anmeldung)

Zum Abstimmen reicht das anonyme Lesen. Soll die Mod die Optionen und den Gewinner auch **in den Chat schreiben**,
braucht sie eine Anmeldung. Ein Token wird dabei nie von Hand eingetragen:

| Was | Wer | Wo |
|---|---|---|
| **Client-ID** | ist in die Mod eingebaut | nichts zu tun. Kein Passwort, für alle Nutzer gleich |
| **Anmeldung (Token)** | jeder Streamer selbst | per Browser, gespeichert verschlüsselt pro Windows-Benutzer in `Dokumente\My Games\Skyrim Special Edition\SKSE\TotallySkyrimChaos_TwitchLogin.dat` |

**Anmelden im Konfig-Tool (einfachster Weg):** Seite *Twitch* → **„Mit Twitch anmelden“**. Der Browser öffnet
`twitch.tv/activate`. Dort mit dem Konto anmelden, das schreiben soll (eigener Kanal oder ein Bot-Konto), und
**Autorisieren** klicken. Das Tool schaltet die Chatnachrichten ein; danach **Speichern**. Abmelden und
Konto wechseln gehen dort auch.

**Oder im Spiel:**

1. In der INI `bChatMessages = 1` setzen.
2. Spiel starten. Der Browser öffnet `twitch.tv/activate`. Mit dem gewünschten Konto **Autorisieren** klicken.
3. Konto wechseln oder neu anmelden: Taste **Einfg** (`sTwitchLogin`). Abmelden: die `.dat`-Datei löschen.

Das angemeldete Konto siehst du im Konfigurationstool. Die Mod erneuert die Anmeldung selbst und prüft sie stündlich.
Ein Token wird nirgends angezeigt oder eingetippt. Beim Neu-Anmelden wird die alte Anmeldung bei Twitch widerrufen.

Der Anmeldecode wird absichtlich nicht im Spiel angezeigt. Sonst könnte ein Zuschauer ihn im Stream sehen
und sein eigenes Konto verknüpfen. Falls sich kein Browser öffnet, steht der Link im SKSE-Log.

**Eigene Client-ID (optional):** Die Mod bringt ihre Client-ID mit. Wer lieber eine eigene Twitch-Anwendung
benutzt (dann steht beim Autorisieren dein App-Name, und du hängst nicht an der App des Mod-Autors):

1. Im Twitch-Konto die Zwei-Faktor-Authentifizierung aktivieren (Twitch verlangt das für Entwickler).
2. Auf <https://dev.twitch.tv/console/apps> eine Anwendung registrieren: Redirect URL `http://localhost:3000`,
   Category *Game Integration*, Client Type **Public**.
3. Die Client-ID in der INI bei `sClientId =` eintragen. Ein Client Secret wird nicht gebraucht.

Nach einem Wechsel der Client-ID erkennt die Mod beim nächsten Start, dass die gespeicherte Anmeldung zur alten
Client-ID gehört, und öffnet einmal die Anmeldung im Browser.

### Effekte (63)

**Sofort**

Ein Drache! Schon wieder?! · Hinterhalt! · Wütender Mob · Hühner-Armee · Käseregen · Sofort tot ·
Schnellreise ins Ungewisse · Wo bin ich? · Knastleben · Über die eigenen Füße gestolpert ·
Göttliche Gnade · 1000 Septime! · Ultimativer Reichtum · Steuerprüfung: Bankrott · Butterfinger · FUS RO DAH! ·
Wetterumschwung · Jeder NPC stirbt · Wilde Bestien · Überraschungs-Kollegen · Halbe Wartezeit · Doppelte Wartezeit ·
5 Heiltränke · 5 Ausdauertränke · 5 Magickatränke · 5 Giftfläschchen

**Zeitgesteuert**

Lydia-Invasion · Speedrun · Schneckentempo · Mondsprung · Riesen-Drachenblut · Taschenformat · Eingefroren ·
Fischauge · Unverwundbar · Unsichtbar · Zeitlupe · Doppelte Geschwindigkeit · Wo ist das HUD? · Friede, Freude, Süßrolle ·
Wetter-Disco · Erdbeben · Riesen und Zwerge · Gleichgewicht · Teleport-Terror · Schleichendes Gift ·
Unendliche Ausdauer · Unendliche Magicka · Tasten vertauscht · Überall schwimmen · Noclip ·
One Punch Man · Lag des Todes · Ladebildschirm · Schwarzer Bildschirm · Weißer Bildschirm · Doppelt hält besser ·
NPCs ignorieren dich · Alle gegen dich · Frauenschwarm · Männerschwarm · Kampfmusik · Rette sich, wer kann! · Nackter Wahnsinn

Jeder Effekt hat eine Gewichtung in der INI. Bei `0` nimmt er weder an der Auslosung noch an der Abstimmung teil.

Die Mod überspringt Effekte, die mit einem laufenden Effekt in Konflikt stehen. Das gilt auch für die
Testtaste, Triggerkreise und Wiederholungen. Wird eine Twitch-Option während der Abstimmung unvereinbar,
prüft die Mod bei der Auswertung die nächste Option. Passt kein Effekt, startet keiner. So laufen etwa
**Ladebildschirm** und **Tasten vertauscht** getrennt. **Friede, Freude, Süßrolle** verhindert neue Hinterhalte.

- Jeder Trank- oder Gifteffekt legt fünf Fläschchen einer zufällig gewählten Sorte ins Inventar. Du entscheidest,
  wann du sie benutzt. Mit **Doppelt hält besser** erhältst du zweimal fünf Fläschchen. Die Sorten können sich
  dabei unterscheiden. Im Konfig-Tool kannst du die vier Effekte unter *Spieler* einzeln gewichten.
- **Wilde Bestien** lässt ein bis drei zufällige Angreifer erscheinen, darunter Säbelzahntiger, Bären, Wölfe,
  Trolle und Frostbissspinnen. **Hinterhalt!** behält seine größere Auswahl.
- **Überraschungs-Kollegen** (`surprise_colleagues`) schickt dir eine bunt gemischte Gruppe feindlicher Monster:
  im Freien 10 bis 14, in Innenräumen 7 bis 9. Jede Art kommt einmal vor, bevor sich eine wiederholt.
  Auch auf niedriger Stufe können starke Gegner dabei sein.
- Spawn-Effekte hören auf, sobald **40 lebende erzeugte Figuren** in deiner Nähe sind. Das gilt auch, wenn du sie im
  Effektmenü mehrmals startest. Besiege einige davon oder geh weiter, dann ist wieder Platz.
- **Kampfmusik** fordert auch außerhalb eines Kampfes Skyrims Kampfmusik für die eingestellte kurze Dauer an.
  Bei **Rette sich, wer kann!** fliehen NPCs in der Nähe 15 Sekunden lang vor dir. Geskriptete Szenen haben Vorrang.
- **Halbe Wartezeit** und **Doppelte Wartezeit** ändern nur die Zeit bis zum nächsten Effekt, einschließlich
  der Twitch-Abstimmung. Aus 30 Sekunden werden 15 oder 60 Sekunden. Mit **Doppelt hält besser** wird die
  Wartezeit sofort zweimal angepasst, also auf 7,5 oder 120 Sekunden. Auch beim Überspringen der Runde verfällt die Änderung.
- **Doppelt hält besser** löst andere Soforteffekte nach 0,65 Sekunden erneut aus, sofern das dann noch
  möglich ist. Neue Zeiteffekte starten einmal mit doppelter Dauer. Bereits laufende Effekte behalten ihre Restzeit.
- **Tasten vertauscht** tauscht auf der Tastatur vorwärts mit rückwärts und links mit rechts. Beim Pausieren und
  am Ende gilt wieder die bisherige Belegung. **Ladebildschirm** sperrt die Spielsteuerung für sechs Sekunden,
  während der Kampf weiterläuft. Beim schwarzen und weißen Bildschirm kannst du weitersteuern. Alle drei verdecken
  das Spiel auch im OBS-Modus. **Lag des Todes** simuliert Ruckler durch kurze Zeitlupen.
- **Schnellreise ins Ungewisse** wählt eines von 16 Zielen im Freien über Skyrims `coc`-Funktion,
  etwa `WhiterunOrigin`, `SolitudeOrigin` oder `RiverwoodBridge`. Die aktuelle Zelle und das letzte Ziel fallen aus der Auswahl.
- **Wo bin ich?** wählt einen erreichbaren Punkt in der Nähe. **Teleport-Terror** versetzt dich zwölf Sekunden
  lang alle 1,5 Sekunden und bringt dich am Ende zum Ausgangspunkt zurück. **Noclip** schaltet die Kollision
  für 15 Sekunden aus. Bei **Gleichgewicht** fällst du immer wieder um. Der Effekt selbst zieht dir keine
  Lebenspunkte ab. Stürze und Gegner bleiben gefährlich.
- **Schleichendes Gift** verursacht drei Schadenspunkte pro Sekunde. **Unendliche Ausdauer** und **Unendliche
  Magicka** füllen den jeweiligen Balken laufend auf. **Überall schwimmen** spielt an Land die Schwimmanimation
  ab und startet sie nach einem Sprung bei der Landung erneut. Animationsmods und Kameraperspektive können
  die Darstellung beeinflussen.
- **Noclip** und **Überall schwimmen** laufen nach einer Schnellreise für die verbleibende Zeit weiter.
- Bei **Frauenschwarm** und **Männerschwarm** laufen erwachsene NPCs aus der Nähe zu dir, umringen dich und
  folgen dir 20 Sekunden lang. Vorübergehende Zusatzfiguren füllen den Schwarm im Freien auf etwa 16 und in
  Innenräumen auf 10 Personen auf. So klappt es auch in der Wildnis. Die Zusatzfiguren sind harmlos und
  verschwinden danach wieder. Alle anderen kehren zu ihrem Alltag zurück.
- **Unverwundbar** (`god_mode`) schützt vor Schaden. Der Timer erscheint erst, wenn Skyrim den God Mode bestätigt.
  In Menüs und beim Wechsel durch Türen bleibt der Schutz erhalten. **Ende** pausiert ihn zusammen mit dem Chaos.
  Während des Schutzes sind **Schleichendes Gift**, **Sofort tot**, **Unendliche Ausdauer** und **Unendliche
  Magicka** gesperrt. Läuft bereits einer dieser Timer, kommt **Unverwundbar** erst nach dessen Ablauf wieder
  infrage. Schaltest du den God Mode mit `tgm` ein, enden diese Timer, sobald das Spiel weiterläuft.
  **5 Giftfläschchen** bleibt verfügbar.
- **Unsichtbar** (`invisible`) verbirgt dich vor NPCs
  und macht deine Schritte für die normale Dauer lautlos (standardmäßig 90 Sekunden). Auch wenn du durch eine Tür
  gehst, Beute aufnimmst, angreifst oder jemanden heimlich tötest, bleibt die Tarnung aktiv. Du selbst kannst
  noch schwache Umrisse deiner Figur sehen.
- **NPCs ignorieren dich** (`ignored`) verhindert für die kurze Dauer (standardmäßig 30 Sekunden) die Entdeckung
  und neues Kopfgeld. Angriffe auf dich werden unterbrochen. Bestehende Kopfgelder bleiben erhalten und du kannst
  sie weiterhin bezahlen. Der Effekt läuft getrennt von **Unsichtbar** und **Knastleben**. Quests können weiterhin
  Reaktionen auslösen. Todesfälle, die Kennzeichnung gestohlener Gegenstände und Questfolgen bleiben bestehen.
- **Alle gegen dich** provoziert für 15 Sekunden NPCs in der Nähe. Danach beenden die zuvor friedlichen NPCs
  ihre Angriffe und nehmen ihren Alltag wieder auf. Die Mod entfernt in jedem Fürstentum das während dieser
  Zeit hinzugekommene Kopfgeld. Frühere Kopfgelder und Feindschaften bleiben bestehen. Todesfälle und
  mögliche Folgen für Quests bleiben dauerhaft.
- **Hühner-Armee** lässt 30 Hühner erscheinen, **Käseregen** 50 Käseräder, jeweils in Wellen.
  **Ultimativer Reichtum** gibt dir 500.000 Septime. **Knastleben** schickt dich ins Gefängnis und setzt
  gegebenenfalls ein fehlendes Kopfgeld auf 500 Septime. Beschlagnahmung und Entlassung regelt Skyrim.

### Spielstände und dauerhafte Folgen

**Nutze einen separaten Spielstand.** *Jeder NPC stirbt* (`kill_all_npcs`) ist standardmäßig aus. Aktiviere den
Effekt einzeln im Konfig-Tool oder gib ihm in der INI ein positives Gewicht. „Alle an“ überspringt ihn.
Er erfasst lebende NPCs, die Skyrim gerade verwaltet, einschließlich Questfiguren. Ungeladene Figuren außerhalb
der Prozesslisten erreicht er nicht. Auch *One Punch Man* kann Questfiguren mit einem Nahkampftreffer töten.
Todesfälle können Quests dauerhaft unspielbar machen.

- *Nackter Wahnsinn* (`clear_inventory`) lagert dein Inventar für die kurze Effektdauer aus (standardmäßig
  30 Sekunden). Danach bekommst du die Originalgegenstände zurück. Die Mod legt die bisherige Ausrüstung
  wieder an und stellt Favoriten und Zahlentasten wieder her. Neue Beute, Questgegenstände und versteckte
  Gegenstände behältst du. Findet die Mod die gespeicherte Variante nicht mehr, überspringt sie diese
  Zuordnung. Kein anderes Exemplar übernimmt dadurch die Hand, den Favoritenstatus oder die Zahlentaste.
- Wenn du während *Nackter Wahnsinn* speicherst, behalte den zugehörigen SKSE-Co-Save und die Mod.
  Beim Laden erhältst du die eingelagerten Gegenstände nach dem Ladebildschirm zurück. Gegenstände,
  die ältere Versionen dauerhaft gelöscht haben, lassen sich aus diesem Spielstand nicht wiederherstellen.
- In der Charaktererstellung und standardmäßig in geskripteten Szenen pausiert das Chaos. Mit `iChaosInScenes`
  kannst du in Szenen eine begrenzte Auswahl (`1`) oder alle Effekte (`2`) erlauben. Letzteres kann Quests zerstören.
- Im SKSE-Co-Save merkt sich die Mod vorübergehende Änderungen wie Tempo, Klone und den Startpunkt von
  *Teleport-Terror*. Sie macht diese etwa zwei Sekunden nach dem Laden rückgängig.
- Beim Spielstart und nach jedem Laden (auch **F9**) prüft die Mod den God Mode sofort und mehrmals in
  den ersten fünf Spielsekunden. Sie schaltet auch einen manuell aktivierten God Mode aus, selbst wenn
  das Chaos pausiert ist. Ein neu ausgelöster Effekt **Unverwundbar** bleibt aktiv. Hat ein Auffülleffekt
  Gesundheit, Ausdauer oder Magicka über das Maximum erhöht, entfernt die Mod den Überschuss. Fehlende
  Punkte, Grundwerte und Ausrüstungsboni bleiben unverändert.

### Testen

1. Neuen Spielstand oder **Test-Speicherstand** anlegen.
2. Spiel über SKSE (in MO2: `skse64_loader`) starten.
3. Log prüfen: `Dokumente\My Games\Skyrim Special Edition\SKSE\TotallySkyrimChaos.log`
   (Liste aller Effekte, Spawn-Pools, Overlay-Status und jeder ausgelöste Effekt).
4. Mit **Bild auf** auf einem Testspielstand die verfügbaren Effekte durchgehen. Die Taste ignoriert die
   Gewichtungen. Nur *Jeder NPC stirbt* erfordert eine ausdrückliche Aktivierung. Prüfe auch das Pausieren
   mit **Ende** und das Speichern während *Teleport-Terror*.
5. Eigenen Twitch-Kanal eintragen, eine angezeigte Zahl im Chat schreiben und mit **Strg+F10** wechseln.
   In OBS Zahlen, Namen und Position prüfen und nach Ablauf des Timers den gewählten Effekt kontrollieren.
6. Im Log zeigen `Vote #` die Vorschläge und `random_teleport: coc` das Teleportziel. Mit aktivierten Kreisen
   im Freien umherlaufen und beim Start eines zusätzlichen Effekts nach `Trigger circle:` suchen.
7. **Strg+F8** lebend und direkt nach dem Tod in beiden Perspektiven testen. Bewegung, Kamerawechsel, Ausrüstung,
   Favoriten und verzauberte Gegenstände prüfen. Im Log nach `Player reset:` suchen.
8. Für einen gezielten Test mit **Strg+F7** das Effektmenü öffnen und den Effekt mit **Enter** starten. Mit **Unsichtbar**
   durch eine Tür mit Ladebildschirm gehen, eine Truhe plündern und einen Schleichangriff mit Todesfolge ausführen.
   Nach Ablauf des Timers die Erkennung erneut prüfen.
9. Mit **NPCs ignorieren dich** vor einer Wache stehlen und jemanden angreifen, einmal mit und einmal ohne
   bestehendes Kopfgeld. Beträge vor und nach dem Effekt vergleichen. Mit **F5** und **F9** während des Effekts wiederholen.
10. Bei **Unverwundbar** muss im Log `God mode verified on` vor `Started ... god_mode` stehen. Lebenspunkte nach einem
    Treffer und nach einer Tür mit Ladebildschirm prüfen. Mit **Ende** pausieren und fortsetzen. Nach Ablauf
    (`God mode verified off`) und nach dem Schnellladen mit **F9** muss Schaden wieder möglich sein.
11. Nur **Unverwundbar** und **Schleichendes Gift** aktivieren. Mehrmals **Bild ab** drücken. Es darf immer
    nur ein Timer laufen. Während **Schleichendes Gift** mit `tgm` den God Mode einschalten und die Konsole
    schließen. Der Gifttimer muss verschwinden. Nach erneutem `tgm` darf der Giftschaden nicht wieder einsetzen.
12. Zwei unterschiedlich verzauberte Exemplare derselben Waffe anlegen und ihnen verschiedene Zahlentasten
    zuweisen. Während **Nackter Wahnsinn** ein unverzaubertes Exemplar aufnehmen. Nach Ablauf beide Hände,
    Verzauberungen, Favoriten und Tasten prüfen. Den Test mit **F5** und **F9** während des Effekts wiederholen.
    Im Log zeigt `clear_inventory: skipped selection` eine übersprungene Zuordnung an.

Nach der CMake-Konfiguration kannst du Effektlogik, Abstimmung, OBS-Ausgabe, Einstellungen und Absturzberichte ohne Skyrim testen.

```powershell
cmake --build build --config Release --target TSCVotingTests TSCCrashLogTests
.\build\Release\TSCVotingTests.exe
.\build\Release\TSCCrashLogTests.exe
dotnet run --project tests/ConfigTool/IniTests.csproj -c Release
```

### Absturzbericht finden

Wähle im Konfig-Tool **Allgemein → Diagnose → Log-Ordner öffnen**.

- `TotallySkyrimChaos-crash.log` enthält den letzten erfassten Absturz. Prüfe Zeitstempel, Fehlerart,
  Fehlerstelle und Aufrufliste. Der Bericht zeigt bis zu 16 vorherige Ereignisse und, falls bekannt,
  den Arbeitsschritt der Mod im betroffenen Thread. Der letzte Effekt allein belegt keine Ursache.
  Lass die `TotallySkyrimChaos.pdb` neben der DLL liegen, damit Funktionsnamen und Zeilennummern erscheinen können.
- `TotallySkyrimChaos.log` protokolliert die laufende Sitzung. Nach einem Neustart findest du die vorherige
  Sitzung in `TotallySkyrimChaos.1.log`. Die Mod bewahrt bis zu fünf frühere Protokolle auf. Diese können lokale
  Pfade, Twitch-Namen und bei ausgebliebenem Browserstart einen temporären Anmeldelink enthalten.
  Entferne diese Angaben, bevor du ein Sitzungsprotokoll weitergibst.

Wenn das Spiel einfriert oder zwangsweise beendet wird, kann ein neuer Bericht fehlen. Prüfe dann die letzten
Einträge der betreffenden Sitzung und die Berichte weiterer installierter Crash-Logger. Die Mod reicht den
Fehler an den vorherigen Handler weiter.

### Projektstruktur

```
src/
  main.cpp              SKSE-Einstiegspunkt, Nachrichten (Daten geladen, Spielstand geladen)
  Controller.*          Timer, Abstimmungsrunden, Hotkeys, Co-Save
  EffectSelection.h     Gewichtete Auswahl und Pausen bei Wiederholungen
  TriggerCircles.h      Verteilung und Betreten der Kreise im Freien
  PlayerReset.*         Wiederbelebung, Bodenposition und Kamera
  Hotkey.*              Tastennamen aus der INI ("Bild ab", "Strg+K", "Page Down", ...)
  Lang.h                Deutsch/Englisch: Tr("deutsch", "english")
  Twitch/
    TwitchChat.*        Chat-Verbindung (WinHTTP-WebSocket), anonym oder angemeldet, Neuverbinden, Nachrichten
    TwitchAuth.*        Twitch-Anmeldung (Device-Code), Prüfen/Erneuern/Widerrufen, verschlüsselte Speicherung (DPAPI)
    Http.*              Kleiner HTTPS-Helfer
    VoteBox.*           Stimmenzählung (thread-sicher)
  Overlay.*             Hook auf IDXGISwapChain::Present, Dear-ImGui-Initialisierung
  HUD.*                 Timer-Leiste, Effektliste und Abstimmungsfeld im Stil der Skyrim-Menüs
  HUDTypes.h            Daten, die der Controller pro Frame an das HUD gibt
  StreamOverlay.*       Live-Daten für die lokale OBS-Browserquelle
  Game.*                Hilfsfunktionen (Spawnen, Konsolenbefehle, Actors in der Nähe, Spawn-Pools)
  Config.*              INI-Einlesen
  CrashLog.*            Letzte Ereignisse und Absturzberichte mit Aufrufliste und PDB-Symbolen
  Effects/
    Effect.h            Basisklasse
    SpawnEffects.cpp    Drache, Monster, Mob, Hühner, Käse, Lydia
    PlayerEffects.cpp   Tod, Reichtum, Gleichgewicht, Tempo, Größe, FOV
    InventoryEffect.cpp Zwischenlagerung, Ausrüstung und Favoriten
    ActorEffects.cpp    Ressourcen, Gift, NPCs, Kampf, Animationen
    Stealth.*           Spielererkennung, Unsichtbarkeit, Bewegungsgeräusche und Kopfgeld
    ControlEffects.cpp  Steuerung, Bildschirme, Lag, doppelte Effekte
    TravelEffects.cpp   Lokale Teleports, Gefängnis, Noclip
    WorldEffects.cpp    Fus Ro Dah, Wetter, Zeitlupe, HUD, Pazifismus, Erdbeben, ...
data/SKSE/Plugins/TotallySkyrimChaos.ini
data/SKSE/Plugins/TotallySkyrimChaos/Fonts/   Barlow Condensed & Semi Condensed (SIL Open Font License)
data/SKSE/Plugins/TotallySkyrimChaos/OBS.html  Anzeige nur für Zuschauer
tools/ConfigTool/       Konfig-Tool (C#, WPF, .NET 10)
  Theme.xaml            Skyrim-Menü-Look (Farben, Linien, Knöpfe, Schalter)
  Core/Strings.cs       alle Texte des Tools auf Deutsch und Englisch (Core/Loc.cs schaltet um)
  Controls/             Tracked (gesperrte Großbuchstaben), SkyrimDialog, SettingRow
  Core/IniFile.cs       INI bearbeiten, ohne Kommentare und Reihenfolge zu verändern
  Core/HotkeyText.cs    Tastennamen wie src/Hotkey.cpp
  Core/TwitchLogin.cs   Device-Code-Anmeldung und dieselbe verschlüsselte Datei wie das Plugin
  Model/EffectCatalog.cs  Liste der Effekte (Name, Dauer, Standardgewicht)
lib/commonlibsse-ng     Git-Submodul (alandtse/CommonLibSSE-NG, Branch ng)
docs/images/            Screenshots für diese README
THIRD-PARTY-NOTICES.md  Autoren und Lizenzen der eingebauten Bibliotheken und der Schrift
```

Einen neuen Effekt fügst du so hinzu: Klasse von `Chaos::Effect` ableiten, `Start()` (und bei
zeitgesteuerten Effekten `Stop()`) implementieren und in `Add...Effects()` eintragen, mit deutschem und
englischem Namen. Danach eine Zeile in der INI unter `[Effects]` und in
`tools/ConfigTool/Model/EffectCatalog.cs` ergänzen (fehlt sie dort, zeigt das Tool den Effekt trotzdem unter
„Weitere“ an).

### Geplant

- Weitere Effekte

### Mitwirkende und Quellen

- **Entwicklung:** [sempt3x](https://github.com/sempt3x) zusammen mit Claude (Anthropic).
- **Idee:** inspiriert von [Chaos Mod V](https://github.com/gta-chaos-mod/ChaosModV) für GTA V.
- **Bibliotheken:** [CommonLibSSE-NG](https://github.com/alandtse/CommonLibSSE-NG), [Dear ImGui](https://github.com/ocornut/imgui),
  [MinHook](https://github.com/TsudaKageyu/minhook), [nlohmann/json](https://github.com/nlohmann/json),
  [spdlog](https://github.com/gabime/spdlog), [DirectXTK](https://github.com/microsoft/DirectXTK),
  [DirectXMath](https://github.com/microsoft/DirectXMath) und [rapidcsv](https://github.com/d99kris/rapidcsv).
  Autoren und vollständige Lizenztexte: [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).
- **Schrift:** [Barlow](https://github.com/jpt/barlow) von The Barlow Project Authors (SIL Open Font License 1.1).
- **Konfig-Tool:** gebaut mit [.NET](https://github.com/dotnet/runtime) und [WPF](https://github.com/dotnet/wpf) von der
  .NET Foundation and Contributors (MIT), beide in der .exe enthalten.
- **Benötigt, nicht enthalten:** [SKSE64](https://skse.silverlock.org/) vom SKSE-Team und
  [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444) von meh321.
- **Screenshots:** im Spiel mit dieser Mod aufgenommen.

The Elder Scrolls V: Skyrim ist eine Marke von ZeniMax Media Inc. / Bethesda Softworks, Twitch eine Marke von
Twitch Interactive, Inc. Dies ist eine inoffizielle Fan-Mod, die nicht mit ihnen verbunden ist und nicht von ihnen
unterstützt wird.

### Lizenz

GPL-3.0-or-later (vorgegeben durch CommonLibSSE-NG), siehe `LICENSE`. Die Lizenzen der eingebauten Bibliotheken und
der Schrift stehen in [`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md). Beide Dateien liegen auch in der Zip, unter
`SKSE/Plugins/TotallySkyrimChaos/`.

Schrift: Barlow, Copyright 2017 The Barlow Project Authors (https://github.com/jpt/barlow), unter der SIL Open
Font License 1.1 (`SKSE/Plugins/TotallySkyrimChaos/Fonts/OFL.txt`). Sie steckt auch im Konfig-Tool.

Konfig-Tool: enthält die .NET-10-Laufzeit und WPF, Copyright (c) .NET Foundation and Contributors, unter der
MIT-Lizenz. Die Lizenz und die Hinweise zu den Komponenten in der .NET-Laufzeit liegen in der Zip als
`SKSE/Plugins/TotallySkyrimChaos/DOTNET-LICENSE.txt` und `DOTNET-THIRD-PARTY-NOTICES.txt`.
