# Resident Evil 6 — UI Speed Tweaks

Enough with pressing OK! Almost everything you do triggers a save and an OK prompt, and every menu makes you sit through a slow animation. This mod cuts that down so you get back to playing sooner.

An ASI mod for the Steam version of Resident Evil 6. It confirms messages that have a single OK button and removes the fixed wait of save and load messages. Menu screens (title, main menu, Campaign, Extra Content, options, pause menu and skills) open and close faster: their entrance animations and the fades between screens play at 4× speed. Collections animations (the entrance from the title menu, tab changes and the transition into the figure viewer) play at 5× speed. Each feature and speed can be changed in a settings file.

[한국어](README.ko.md)

## Supported environment

The current Steam PC version of Resident Evil 6 (`BH6.exe` file version 1.0.6.165). The executable is the same with or without the DLCs; the game shows 1.1.0 with all DLCs and 1.0.6 without them. Tested without the DLCs. A 32-bit ASI loader that loads ASI files from the game folder is required. It works in a Windows or Wine installation. On older patches and other builds the mod makes no changes, and its log says so.

## Installation

1. Exit the game.
2. In Steam, right-click Resident Evil 6 and choose **Manage → Browse local files**.
3. Copy `RE6.UISpeedTweaks.asi` and `RE6.UISpeedTweaks.ini` from the package next to `BH6.exe`. When updating, keep your existing `RE6.UISpeedTweaks.ini` if you have changed it.
4. Start the game. `RE6.UISpeedTweaks.log` next to `BH6.exe` says whether the mod was applied and which settings it read.

The package does not include an ASI loader. If you do not already use one, put the **Win32** `dinput8.dll` from [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) next to `BH6.exe`. Back up any existing `dinput8.dll` instead of overwriting it.

## Settings

Edit `RE6.UISpeedTweaks.ini` with a text editor, then restart the game. If the file is missing, the mod creates it with the defaults. Speeds are multipliers, and `1` keeps the original speed.

| Section | Key | Default | Range | What it changes |
|---|---|---|---|---|
| `[Menu]` | `AnimationSpeed` | 4 | 1–10 | Menu screen entrance and exit animations |
| `[Menu]` | `TransitionFadeSpeed` | 4 | 1–4 | Fades between menu screens, such as Campaign to Chapter Select |
| `[Collection]` | `TransitionSpeed` | 5 | 1–10 | Collections animations |
| `[Dialog]` | `AutoConfirmSingleOK` | 1 | 0–1 | Confirms messages that have a single OK button |
| `[Save]` | `SkipMessageWait` | 1 | 0–1 | Skips the fixed wait of save and load messages |

A value outside its range is set to the nearest allowed value. `RE6.UISpeedTweaks.log` lists the values in use.

## Known limitations

- The first time a menu such as Chapter Select, Skill Settings, Agent Hunt or The Mercenaries opens, the game loads its data. That wait is not shortened.
- The Continue and Skill Settings screens keep their normal animation speed.

## Removal

Exit the game and delete `RE6.UISpeedTweaks.asi`. The `.ini` and `.log` files can be deleted too. The mod does not modify the game executable or save files.

## Build

Requires Python 3.10+ and `i686-w64-mingw32-gcc`:

```sh
python3 build.py
```

The package is written to `dist/RE6-UI-Speed-Tweaks-1.0.0.zip`. Building does not need the game.

## License

[MIT](LICENSE)
