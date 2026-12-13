# Totally Skyrim Chaos

Eine Chaos-Mod im Stil der GTA-V-Chaos-Mod für **Skyrim Anniversary Edition 1.7.104** (SKSE-Plugin).
Alle 30 Sekunden passiert etwas Zufälliges oder etwas, das der Twitch-Chat ausgewählt hat. Oben läuft eine
Timer-Leiste, rechts stehen die aktiven Effekte mit ihren Restzeiten, links das Abstimmungsfeld, alles im
Look der Skyrim-Menüs: weiß und grau auf Schwarz, gesperrte Großbuchstaben, auslaufende Linien und Rauten.
Texte im Spiel, Chatnachrichten und Konfig-Tool gibt es auf **Deutsch und Englisch**.

*English:* A chaos mod in the style of the GTA V chaos mod for Skyrim AE 1.7.104. Every 30 seconds something
random happens, or something Twitch chat voted for. All texts are available in English: set
`sLanguage = en` in the INI or pick *English* in the config tool (`auto` follows the game's language).

## Voraussetzungen (Spiel)

| | |
|---|---|
| Skyrim | Special Edition + Anniversary-Upgrade, **1.7.104** (Steam) |
| SKSE64 | **2.3.1** oder neuer |
| Address Library for SKSE Plugins | **v13** („All in One“, enthält `versionlib-1-7-104-0.bin`) |
| Mod-Manager | Mod Organizer 2 |

Eine eigene `.esp` gibt es nicht. Die Mod belegt also keinen Plugin-Slot.

## Bauen

Voraussetzungen: Visual Studio 2026 mit C++-Workload (darin sind CMake und vcpkg enthalten), git und das
.NET SDK für das Konfig-Tool (ist bei Visual Studio dabei; fehlt es, wird nur das Plugin gebaut).

```powershell
git submodule update --init --recursive   # nur beim ersten Mal / nach dem Klonen
.\build.ps1
```

Ergebnis:

- `build\mod\SKSE\Plugins\TotallySkyrimChaos.dll` (+ `.pdb` und `.ini`)
- `build\mod\TotallySkyrimChaos-Konfig.exe` (Konfig-Tool)
- `dist\TotallySkyrimChaos-0.4.2.zip`: in MO2 über *„Mod aus Archiv installieren“* einspielen

Direkt in einen MO2-Mod-Ordner bauen (danach in MO2 einmal F5 drücken):

```powershell
.\build.ps1 -DeployDir "C:\Pfad\zu\MO2\mods\Totally Skyrim Chaos"
```

Die INI wird beim Deploy nur angelegt, wenn sie noch nicht existiert. Eigene Änderungen bleiben also erhalten.

**Update über die Zip:** Installierst du eine neue Version in MO2 über die alte, ersetzt MO2 auch die
`TotallySkyrimChaos.ini`. Notiere dir vorher Kanal, Tasten und Gewichtungen (oder sichere die INI) und trage sie
danach im Konfig-Tool wieder ein. Die Twitch-Anmeldung liegt nicht in der INI und bleibt erhalten.

Der erste Build dauert länger (vcpkg-Pakete und CommonLibSSE-NG, ca. 15 Minuten), danach nur noch Sekunden.

## Einstellungen (Konfig-Tool)

Im Mod-Ordner liegt **`TotallySkyrimChaos-Konfig.exe`**. In MO2: Rechtsklick auf die Mod → *„Im Explorer öffnen“*
→ Doppelklick auf die .exe. Am besten bei geschlossenem Spiel, denn Änderungen gelten ab dem nächsten Spielstart.

| Seite | Inhalt |
|---|---|
| Allgemein | Sprache (Deutsch/English), Zeit zwischen Effekten, Effektdauern, Chaos sofort aktiv, Szenen |
| Effekte | jeden Effekt an/aus schalten und gewichten, mit Anteil in Prozent |
| Tasten | Taste anklicken und neue Taste drücken; warnt bei F5/F9, doppelten und Spieltasten |
| Twitch | Kanal, Abstimmungsart, Chatnachrichten, **„Mit Twitch anmelden“**, eigene Client-ID |
| Anzeige | Größe, Timer-Leiste, Effektliste, Abstimmungsfeld, Schrift, Farbe der Leisten |

**Speichern** (oder Strg+S) schreibt in `SKSE\Plugins\TotallySkyrimChaos.ini`. Kommentare und Reihenfolge der INI
bleiben erhalten, es ändern sich nur die Zeilen, die du geändert hast. Das Tool braucht .NET Framework 4.8, das in
Windows 10 und 11 enthalten ist. Liegt es nicht im Mod-Ordner, fragt es nach der INI.

Die INI lässt sich weiterhin auch direkt bearbeiten (MO2: Rechtsklick auf die Mod → *„Informationen…“* →
*„INI-Dateien“*).

Das Tool sieht aus wie ein Skyrim-Menü und spricht die Sprache, die unter *Allgemein → Sprache* gewählt ist
(bei *Automatisch* die Sprache von Windows). Ein Wechsel gilt im Tool sofort, im Spiel ab dem nächsten Start.

## Sprache und Aussehen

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

## Steuerung

| Taste | Funktion |
|---|---|
| **Ende** | Chaos pausieren / fortsetzen |
| **Bild ab** | Sofort den nächsten Effekt auslösen (beendet eine laufende Abstimmung) |
| **Bild auf** | Testmodus: alle Effekte der Reihe nach auslösen |
| **Einfg** | Twitch: neu anmelden / Konto wechseln (nur mit Chatnachrichten) |

Die Tasten lassen sich in `SKSE\Plugins\TotallySkyrimChaos.ini` unter `[Hotkeys]` mit Namen ändern, z. B.
`sToggle = F7`, `sNextEffect = Strg+N` oder `sTestMode = keine`. F5 und F9 sind in Skyrim Schnellspeichern
und Schnellladen, die solltest du nicht verwenden. In der Konsole (`^`) reagieren die Tasten nicht.

## Twitch-Abstimmung

1. In der INI unter `[Twitch]` den Kanalnamen eintragen: `sChannel = deinkanal`
2. Spiel starten. Links erscheint das Abstimmungsfeld mit drei Effekten.
3. Der Chat schreibt `1`, `2` oder `3`. Jeder Zuschauer hat eine Stimme pro Runde und kann sie durch
   eine neue Nachricht ändern. Nur Nachrichten, die aus der Zahl allein bestehen, zählen.
4. Läuft der Timer oben ab, startet der Gewinner (bei Gleichstand entscheidet der Zufall) und eine neue
   Abstimmung beginnt.

Die Mod liest nur den öffentlichen Chat, anonym und verschlüsselt (`wss://irc-ws.chat.twitch.tv`). Dafür braucht
es weder Login noch Passwort oder Token. Bricht die Verbindung ab, verbindet sie sich von selbst neu. Den Status
zeigt die unterste Zeile im Abstimmungsfeld, Details stehen im Log.

Optionen in `[Twitch]`:

| Einstellung | Wirkung |
|---|---|
| `bProportionalVoting = 1` | Chance entspricht dem Stimmenanteil statt „Mehrheit gewinnt“ |
| `bRandomEffectOption = 1` | vierte Option „Zufälliger Effekt“ (1, 2, 3 oder 4) |
| `bAlternateVoteNumbers = 1` | jede zweite Runde 4, 5, 6, damit verspätete Stimmen nicht falsch zählen |

Ist kein Kanal eingetragen, wählt die Mod die Effekte wie bisher selbst aus.

### Chatnachrichten (optional, mit Twitch-Anmeldung)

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
Ein Token wird nirgends angezeigt oder eingetippt.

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

## Effekte (31)

**Sofort:** Ein Drache! Schon wieder?! · Hinterhalt! · Wütender Mob · Hühner-Armee · Käseregen ·
Sofort tot · Taschen geleert · Schnellreise ins Ungewisse · Über die eigenen Füße gestolpert ·
Göttliche Gnade · 1000 Septime! · Steuerprüfung: Bankrott · Butterfinger · FUS RO DAH! · Wetterumschwung

**Zeitgesteuert:** Lydia-Invasion · Speedrun · Schneckentempo · Mondsprung · Riesen-Drachenblut ·
Taschenformat · Eingefroren · Fischauge · Unverwundbar · Zeitlupe · Doppelte Geschwindigkeit ·
Wo ist das HUD? · Friede, Freude, Süßrolle · Wetter-Disco · Erdbeben · Riesen und Zwerge

Jeder Effekt hat in der INI eine Gewichtung (`0` = aus).

## Sicherheitsregeln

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

## Testen

1. Neuen Spielstand oder **Test-Speicherstand** anlegen.
2. Spiel über SKSE (in MO2: `skse64_loader`) starten.
3. Log prüfen: `Dokumente\My Games\Skyrim Special Edition\SKSE\TotallySkyrimChaos.log`
   (Liste aller Effekte, Spawn-Pools, Overlay-Status und jeder ausgelöste Effekt).
4. Mit **Bild auf** alle Effekte nacheinander durchgehen.
5. Twitch: eigenen Kanal in der INI eintragen, im eigenen Chat (Browser) `1`, `2` oder `3` schreiben und
   prüfen, ob die Prozentbalken reagieren.

**Absturz:** Stürzt das Spiel ab, schreibt die Mod einen Absturzbericht ans Ende von `TotallySkyrimChaos.log`
(Block `CRASH`): Fehlerart, Modul und Stelle, Aufrufliste mit Funktionsnamen der Mod (aus
`TotallySkyrimChaos.pdb`, die deshalb neben der DLL liegt) und welcher Effekt gerade lief. Ein installierter
Crash-Logger (z. B. Crash Logger SSE) arbeitet trotzdem weiter. Das Log wird beim nächsten Spielstart
überschrieben, also vorher sichern.

## Projektstruktur

```
src/
  main.cpp              SKSE-Einstiegspunkt, Nachrichten (Daten geladen, Spielstand geladen)
  Controller.*          Timer, gewichtete Zufallsauswahl, Abstimmungsrunden, Hotkeys, Co-Save
  Hotkey.*              Tastennamen aus der INI ("Bild ab", "Strg+K", "Page Down", ...)
  Lang.h                Deutsch/Englisch: Tr("deutsch", "english")
  Twitch/
    TwitchChat.*        Chat-Verbindung (WinHTTP-WebSocket), anonym oder angemeldet, Neuverbinden, Nachrichten
    TwitchAuth.*        Twitch-Anmeldung (Device-Code), Prüfen/Erneuern, verschlüsselte Speicherung (DPAPI)
    Http.*              Kleiner HTTPS-Helfer
    VoteBox.*           Stimmenzählung (thread-sicher)
  Overlay.*             Hook auf IDXGISwapChain::Present, Dear-ImGui-Initialisierung
  HUD.*                 Timer-Leiste, Effektliste und Abstimmungsfeld im Stil der Skyrim-Menüs
  HUDTypes.h            Daten, die der Controller pro Frame an das HUD gibt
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
tools/ConfigTool/       Konfig-Tool (C#, WPF, .NET Framework 4.8)
  Theme.xaml            Skyrim-Menü-Look (Farben, Linien, Knöpfe, Schalter)
  Core/Strings.cs       alle Texte des Tools auf Deutsch und Englisch (Core/Loc.cs schaltet um)
  Controls/             Tracked (gesperrte Großbuchstaben), SkyrimDialog, SettingRow
  Core/IniFile.cs       INI bearbeiten, ohne Kommentare und Reihenfolge zu verändern
  Core/HotkeyText.cs    Tastennamen wie src/Hotkey.cpp
  Core/TwitchLogin.cs   Device-Code-Anmeldung und dieselbe verschlüsselte Datei wie das Plugin
  Model/EffectCatalog.cs  Liste der Effekte (Name, Dauer, Standardgewicht)
lib/commonlibsse-ng     Git-Submodul (alandtse/CommonLibSSE-NG, Branch ng)
```

Einen neuen Effekt fügst du so hinzu: Klasse von `Chaos::Effect` ableiten, `Start()` (und bei
zeitgesteuerten Effekten `Stop()`) implementieren und in `Add...Effects()` eintragen, mit deutschem und
englischem Namen. Danach eine Zeile in der INI unter `[Effects]` und in
`tools/ConfigTool/Model/EffectCatalog.cs` ergänzen (fehlt sie dort, zeigt das Tool den Effekt trotzdem unter
„Weitere“ an).

## Geplant

- OBS-Browserquelle für das Abstimmungsfeld
- Weitere Effekte

## Lizenz

GPL-3.0-or-later (vorgegeben durch CommonLibSSE-NG), siehe `LICENSE`.

Schrift: Barlow, Copyright 2017 The Barlow Project Authors (https://github.com/jpt/barlow), unter der SIL Open
Font License 1.1 (`SKSE/Plugins/TotallySkyrimChaos/Fonts/OFL.txt`). Sie steckt auch im Konfig-Tool.
