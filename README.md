# Totally Skyrim Chaos

**[English](#english)** · **[Deutsch](#deutsch)**

![Lydia Invasion running (top right) while chat votes on the next effect](docs/images/lydia-invasion.jpg)

| ![Vote panel during a dragon fight](docs/images/vote-dragon.jpg) | ![Chat has voted: Slow Motion leads with 100%](docs/images/vote-slow-motion.jpg) |
|---|---|
| Vote panel during a dragon fight · *Abstimmung mitten im Drachenkampf* | Chat has voted, the leading option is highlighted · *Der Chat hat abgestimmt, die führende Option leuchtet* |

---

## English

A chaos mod in the style of the GTA V chaos mod for **Skyrim Anniversary Edition 1.7.104** (SKSE plugin).
Every 30 seconds something random happens, or something Twitch chat voted for. A timer bar runs along the top,
the active effects with their remaining time are on the right, the vote panel on the left, all in the look of
Skyrim's menus: white and grey on black, letter-spaced capitals, fading lines and diamonds.
In-game texts, chat messages and the config tool are available in **English and German**.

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
| General | Language (Deutsch/English), time between effects, effect durations, chaos active right away, scenes |
| Effects | Turn every effect on or off and weight it, with its share in percent |
| Keys | Click a key and press the new one; warns about F5/F9, duplicates and game keys |
| Twitch | Channel, voting mode, vote numbers, chat messages, **"Sign in with Twitch"**, own Client ID |
| Display | Streamer mode, size, timer bar, effect list, vote panel, font, bar colour |

| ![Config tool: General page](docs/images/config-general.png) | ![Config tool: Effects page](docs/images/config-effects.png) |
|---|---|
| *General:* language, timing, scenes | *Effects:* turn on/off and weight every effect |
| ![Config tool: Twitch page](docs/images/config-twitch.png) | ![Config tool: Display page](docs/images/config-display.png) |
| *Twitch:* channel, voting mode, chat messages | *Display:* size, bars, font and colour |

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
`sFontFile`.

### Controls

| Key | Function |
|---|---|
| **End** | Pause / resume chaos |
| **Page Down** | Trigger the next effect right away (ends a running vote) |
| **Page Up** | Test mode: trigger all effects one after another |
| **Insert** | Twitch: sign in again / switch account (only with chat messages) |
| **Ctrl+F10** | Switch the chaos HUD between the game and [OBS only](#streamer-mode-in-obs) for this session |

The keys can be changed by name in `SKSE\Plugins\TotallySkyrimChaos.ini` under `[Hotkeys]`, e.g. `sToggle = F7`,
`sNextEffect = Ctrl+N` or `sTestMode = none`. F5 and F9 are quicksave and quickload in Skyrim, so don't use them.
The keys do nothing while the console (`~`) is open.

### Twitch voting

1. Enter the channel name in the INI under `[Twitch]`: `sChannel = yourchannel`
2. Start the game. The vote panel with three effects appears on the left.
3. Type the digit shown next to an effect into chat, by itself. Each viewer has one vote per round and can
   change it with a new message.
4. When the timer at the top runs out, the winner starts (ties are decided by chance) and a new vote begins.

The mod only reads the public chat, anonymously and encrypted (`wss://irc-ws.chat.twitch.tv`). That needs no
login, password or token. If the connection drops, it reconnects by itself. The bottom line of the vote panel shows
the status, details are in the log.

Options in `[Twitch]`:

| Setting | Effect |
|---|---|
| `bProportionalVoting = 1` | Chance matches the share of votes instead of "majority wins" |
| `bRandomEffectOption = 1` | Adds “Random effect” as a fourth choice |
| `bAlternateVoteNumbers = 1` | Alternates 1–3 and 4–6, or 1–4 and 5–8 with four choices |
| `bRandomVoteNumbers = 1` | Draws digits from 1–9, excluding the previous round’s digits. Overrides alternating numbers |

Under **Twitch → Vote numbers**, choose **Fixed**, **Alternating** or **Random**. New configurations use
**Alternating**. Both changing modes ignore late votes from the previous round. An older INI with
`bAlternateVoteNumbers = 0` keeps fixed numbers starting at 1 until you change it.

Without a channel, the mod picks the effects itself as before.

#### Streamer mode in OBS

By default, the timer, effects and vote panel appear in the game. To share them with viewers, enable
**Capture third-party overlays** in OBS Game Capture for `SkyrimSE.exe` and check the preview.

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

The vote panel then shows "Signed in as …". The mod renews the login by itself and checks it every hour. A token is
never shown or typed anywhere. When you sign in again, the old login is revoked at Twitch.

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

### Effects (31)

**Instant:** A Dragon! Again?! · Ambush! · Angry Mob · Chicken Army · It's Raining Cheese · Instant Death ·
Empty Pockets · Fast Travel to Nowhere · Tripped Over Your Own Feet · Divine Mercy · 1000 Septims! ·
Tax Audit: Bankrupt · Butterfingers · FUS RO DAH! · Sudden Weather Change

**Timed:** Lydia Invasion · Speedrun · Snail's Pace · Moon Jump · Giant Dragonborn · Pocket-Sized · Frozen Solid ·
Fisheye · Invincible · Slow Motion · Double Speed · Where's the HUD? · Peace, Love and Sweetrolls · Weather Disco ·
Earthquake · Giants and Dwarves

Every effect has a weight in the INI (`0` = off).

### Safety rules

- During scenes and cutscenes (e.g. the cart ride into Helgen) chaos pauses so no quests break. `iChaosInScenes`
  changes that, e.g. for chaos from the very first second of a new game: `1` = only harmless effects there
  (healing, gold, speed, weather, slow motion, fisheye, earthquake, …), `2` = all effects (can break scenes and
  quests, save first). Chaos always pauses in character creation.
- *Empty Pockets* leaves quest items and hidden items of other mods in the inventory.
- *Butterfingers* never drops quest weapons.
- Enemies only attack you, not the townspeople.
- If you save while an effect is running (e.g. *Speedrun*, *Giant Dragonborn*, *Lydia Invasion*), the mod remembers
  it in the SKSE co-save and undoes the change after loading: two seconds after the loading screen, once the world
  is fully set up.
- *Instant Death*, *Empty Pockets* and *Tax Audit* are permanent on purpose. If you don't want that, set them to `0`
  in the INI.

### Testing

1. Start a new game or use a **test save**.
2. Start the game through SKSE (in MO2: `skse64_loader`).
3. Check the log: `Documents\My Games\Skyrim Special Edition\SKSE\TotallySkyrimChaos.log`
   (list of all effects, spawn pools, overlay status and every triggered effect).
4. Go through all effects one by one with **Page Up**.
5. Enter your Twitch channel, type a displayed number in chat and check the percentages. Switch with
   **Ctrl+F10** and check that the vote is preserved in the OBS preview.

After configuring CMake you can also run the voting, OBS and configuration tests without Skyrim.

```powershell
cmake --build build --config Release --target TSCVotingTests
.\build\Release\TSCVotingTests.exe
dotnet run --project tests/ConfigTool/IniTests.csproj -c Release
```

**Crash:** if the game crashes, the mod writes a crash report at the end of `TotallySkyrimChaos.log` (block
`CRASH`): type of error, module and location, call stack with the mod's function names (from
`TotallySkyrimChaos.pdb`, which is why it sits next to the DLL) and which effect was running. An installed crash
logger (e.g. Crash Logger SSE) keeps working. The log is overwritten on the next game start, so back it up first.

### Project structure

```
src/
  main.cpp              SKSE entry point, messages (data loaded, save loaded)
  Controller.*          Timer, weighted random pick, vote rounds, hotkeys, co-save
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
  CrashLog.*            Crash report in the log (call stack with function names from the PDB)
  Effects/
    Effect.h            Base class
    SpawnEffects.cpp    Dragon, monsters, mob, chickens, cheese, Lydia
    PlayerEffects.cpp   Death, inventory, teleport, speed, size, freeze, FOV, ...
    WorldEffects.cpp    Fus Ro Dah, weather, slow motion, HUD, pacifism, earthquake, ...
data/SKSE/Plugins/TotallySkyrimChaos.ini
data/SKSE/Plugins/TotallySkyrimChaos/Fonts/   Barlow Condensed (SIL Open Font License)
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
Alle 30 Sekunden passiert etwas Zufälliges oder etwas, das der Twitch-Chat ausgewählt hat. Oben läuft eine
Timer-Leiste, rechts stehen die aktiven Effekte mit ihren Restzeiten, links das Abstimmungsfeld, alles im
Look der Skyrim-Menüs: weiß und grau auf Schwarz, gesperrte Großbuchstaben, auslaufende Linien und Rauten.
Texte im Spiel, Chatnachrichten und Konfig-Tool gibt es auf **Deutsch und Englisch**.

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
| Allgemein | Sprache (Deutsch/English), Zeit zwischen Effekten, Effektdauern, Chaos sofort aktiv, Szenen |
| Effekte | jeden Effekt an/aus schalten und gewichten, mit Anteil in Prozent |
| Tasten | Taste anklicken und neue Taste drücken; warnt bei F5/F9, doppelten und Spieltasten |
| Twitch | Kanal, Abstimmungsart, Abstimmungszahlen, Chatnachrichten, **„Mit Twitch anmelden“**, eigene Client-ID |
| Anzeige | Streamer-Modus, Größe, Timer-Leiste, Effektliste, Abstimmungsfeld, Schrift, Farbe der Leisten |

| ![Konfig-Tool: Seite Allgemein](docs/images/config-general.png) | ![Konfig-Tool: Seite Effekte](docs/images/config-effects.png) |
|---|---|
| *Allgemein:* Sprache, Zeiten, Szenen | *Effekte:* jeden Effekt an/aus schalten und gewichten |
| ![Konfig-Tool: Seite Twitch](docs/images/config-twitch.png) | ![Konfig-Tool: Seite Anzeige](docs/images/config-display.png) |
| *Twitch:* Kanal, Abstimmungsart, Chatnachrichten | *Anzeige:* Größe, Leisten, Schrift und Farbe |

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
wählen, eine eigene Schrift über `sFontFile`.

### Steuerung

| Taste | Funktion |
|---|---|
| **Ende** | Chaos pausieren / fortsetzen |
| **Bild ab** | Sofort den nächsten Effekt auslösen (beendet eine laufende Abstimmung) |
| **Bild auf** | Testmodus: alle Effekte der Reihe nach auslösen |
| **Einfg** | Twitch: neu anmelden / Konto wechseln (nur mit Chatnachrichten) |
| **Strg+F10** | Für diese Spielsitzung zwischen der Chaos-Anzeige im Spiel und [nur in OBS](#streamer-modus-in-obs) wechseln |

Die Tasten lassen sich in `SKSE\Plugins\TotallySkyrimChaos.ini` unter `[Hotkeys]` mit Namen ändern, z. B.
`sToggle = F7`, `sNextEffect = Strg+N` oder `sTestMode = keine`. F5 und F9 sind in Skyrim Schnellspeichern
und Schnellladen, die solltest du nicht verwenden. In der Konsole (`^`) reagieren die Tasten nicht.

### Twitch-Abstimmung

1. In der INI unter `[Twitch]` den Kanalnamen eintragen: `sChannel = deinkanal`
2. Spiel starten. Links erscheint das Abstimmungsfeld mit drei Effekten.
3. Wer abstimmt, schreibt die angezeigte Ziffer neben dem gewünschten Effekt allein in den Chat.
   Jeder Zuschauer hat eine Stimme pro Runde und kann sie durch eine neue Nachricht ändern.
4. Läuft der Timer oben ab, startet der Gewinner (bei Gleichstand entscheidet der Zufall) und eine neue
   Abstimmung beginnt.

Die Mod liest nur den öffentlichen Chat, anonym und verschlüsselt (`wss://irc-ws.chat.twitch.tv`). Dafür braucht
es weder Login noch Passwort oder Token. Bricht die Verbindung ab, verbindet sie sich von selbst neu. Den Status
zeigt die unterste Zeile im Abstimmungsfeld, Details stehen im Log.

Optionen in `[Twitch]`:

| Einstellung | Wirkung |
|---|---|
| `bProportionalVoting = 1` | Chance entspricht dem Stimmenanteil statt „Mehrheit gewinnt“ |
| `bRandomEffectOption = 1` | Ergänzt „Zufälliger Effekt“ als vierte Auswahl |
| `bAlternateVoteNumbers = 1` | Wechselt zwischen 1–3 und 4–6, bei vier Optionen zwischen 1–4 und 5–8 |
| `bRandomVoteNumbers = 1` | Zieht Ziffern aus 1–9 ohne die der letzten Runde. Hat Vorrang vor dem Wechsel |

Unter **Twitch → Abstimmungszahlen** wählst du **Fest**, **Im Wechsel** oder **Zufällig**.
Neue Konfigurationen nutzen **Im Wechsel**. Bei beiden wechselnden Varianten zählen verspätete Stimmen
aus der vorigen Runde nicht mit. Eine ältere INI mit `bAlternateVoteNumbers = 0` behält feste Zahlen ab 1,
bis du die Auswahl änderst.

Ist kein Kanal eingetragen, wählt die Mod die Effekte wie bisher selbst aus.

#### Streamer-Modus in OBS

Standardmäßig siehst du Timer, Effekte und Abstimmung im Spiel. Damit auch deine Zuschauer sie sehen,
aktiviere in der OBS-Spielaufnahme für `SkyrimSE.exe` **Drittanbieter-Overlays aufnehmen** und prüfe die Vorschau.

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

Im Abstimmungsfeld steht dann „Angemeldet als …“. Die Mod erneuert die Anmeldung selbst und prüft sie stündlich.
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

### Effekte (31)

**Sofort:** Ein Drache! Schon wieder?! · Hinterhalt! · Wütender Mob · Hühner-Armee · Käseregen ·
Sofort tot · Taschen geleert · Schnellreise ins Ungewisse · Über die eigenen Füße gestolpert ·
Göttliche Gnade · 1000 Septime! · Steuerprüfung: Bankrott · Butterfinger · FUS RO DAH! · Wetterumschwung

**Zeitgesteuert:** Lydia-Invasion · Speedrun · Schneckentempo · Mondsprung · Riesen-Drachenblut ·
Taschenformat · Eingefroren · Fischauge · Unverwundbar · Zeitlupe · Doppelte Geschwindigkeit ·
Wo ist das HUD? · Friede, Freude, Süßrolle · Wetter-Disco · Erdbeben · Riesen und Zwerge

Jeder Effekt hat in der INI eine Gewichtung (`0` = aus).

### Sicherheitsregeln

- Während Szenen und Zwischensequenzen (z. B. Karrenfahrt in Helgen) pausiert das Chaos, damit keine Quests kaputtgehen.
  Mit `iChaosInScenes` lässt sich das ändern, z. B. für Chaos ab der ersten Sekunde eines neuen Spiels:
  `1` = dort nur harmlose Effekte (Heilung, Gold, Tempo, Wetter, Zeitlupe, Fischauge, Erdbeben, …),
  `2` = alle Effekte (kann Szenen und Quests kaputt machen, vorher speichern). In der Charaktererstellung
  pausiert das Chaos immer.
- *Taschen geleert* lässt Questgegenstände und versteckte Gegenstände anderer Mods im Inventar.
- *Butterfinger* lässt Quest-Waffen nie fallen.
- Gegner greifen gezielt nur dich an, nicht die Stadtbewohner.
- Wird während eines Effekts gespeichert (z. B. *Speedrun*, *Riesen-Drachenblut*, *Lydia-Invasion*),
  merkt sich die Mod das im SKSE-Co-Save und macht die Änderung nach dem Laden rückgängig: zwei Sekunden
  nach dem Ladebildschirm, wenn die Welt fertig aufgebaut ist.
- *Sofort tot*, *Taschen geleert* und *Steuerprüfung* sind absichtlich endgültig. Wer das nicht will,
  setzt sie in der INI auf `0`.

### Testen

1. Neuen Spielstand oder **Test-Speicherstand** anlegen.
2. Spiel über SKSE (in MO2: `skse64_loader`) starten.
3. Log prüfen: `Dokumente\My Games\Skyrim Special Edition\SKSE\TotallySkyrimChaos.log`
   (Liste aller Effekte, Spawn-Pools, Overlay-Status und jeder ausgelöste Effekt).
4. Mit **Bild auf** alle Effekte nacheinander durchgehen.
5. Eigenen Twitch-Kanal eintragen, eine angezeigte Zahl im Chat schreiben und die Prozentbalken prüfen.
   Mit **Strg+F10** wechseln und in der OBS-Vorschau prüfen, ob die Stimme erhalten bleibt.

Nach der CMake-Konfiguration kannst du Abstimmung, OBS-Ausgabe und Einstellungen auch ohne Skyrim testen.

```powershell
cmake --build build --config Release --target TSCVotingTests
.\build\Release\TSCVotingTests.exe
dotnet run --project tests/ConfigTool/IniTests.csproj -c Release
```

**Absturz:** Stürzt das Spiel ab, schreibt die Mod einen Absturzbericht ans Ende von `TotallySkyrimChaos.log`
(Block `CRASH`): Fehlerart, Modul und Stelle, Aufrufliste mit Funktionsnamen der Mod (aus
`TotallySkyrimChaos.pdb`, die deshalb neben der DLL liegt) und welcher Effekt gerade lief. Ein installierter
Crash-Logger (z. B. Crash Logger SSE) arbeitet trotzdem weiter. Das Log wird beim nächsten Spielstart
überschrieben, also vorher sichern.

### Projektstruktur

```
src/
  main.cpp              SKSE-Einstiegspunkt, Nachrichten (Daten geladen, Spielstand geladen)
  Controller.*          Timer, gewichtete Zufallsauswahl, Abstimmungsrunden, Hotkeys, Co-Save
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
  CrashLog.*            Absturzbericht im Log (Aufrufliste mit Funktionsnamen aus der PDB)
  Effects/
    Effect.h            Basisklasse
    SpawnEffects.cpp    Drache, Monster, Mob, Hühner, Käse, Lydia
    PlayerEffects.cpp   Tod, Inventar, Teleport, Tempo, Größe, Einfrieren, FOV, ...
    WorldEffects.cpp    Fus Ro Dah, Wetter, Zeitlupe, HUD, Pazifismus, Erdbeben, ...
data/SKSE/Plugins/TotallySkyrimChaos.ini
data/SKSE/Plugins/TotallySkyrimChaos/Fonts/   Barlow Condensed (SIL Open Font License)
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
