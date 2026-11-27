# Resident Evil 6 — UI Speed Tweaks

Enough with pressing OK! Almost everything you do triggers a save and an OK prompt, and every menu makes you sit through a slow animation. This mod cuts that down so you get back to playing sooner.

An ASI mod for the Steam version of Resident Evil 6. It automatically confirms dialogs with a single OK button and removes fixed storage-message waits. Menu screens (title, main menu, Campaign, Extra Content, options, pause menu and skills) open and close faster: their entrance animations and the fades between screens play at 4× speed. Collections animations (the entrance from the title menu, tab changes and the transition into the figure viewer) play at 5× speed. Each feature and speed can be changed in a settings file.

[한국어](README.ko.md)

## Install

1. In Steam, right-click Resident Evil 6 and choose **Manage → Browse local files**.
2. With the game closed, copy `RE6.UISpeedTweaks.asi` next to `BH6.exe`. The game folder needs an x86 ASI loader.
3. Start the game. `RE6.UISpeedTweaks.log` next to `BH6.exe` says whether the mod was applied.

To uninstall the mod, close the game and remove `RE6.UISpeedTweaks.asi`.

## Settings

The first time the game starts with the mod, it creates `RE6.UISpeedTweaks.ini` next to `BH6.exe`. Open it in a text editor, change a value and restart the game. Speeds are multipliers, and `1` keeps the original speed.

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

## Build

With the i686 MinGW-w64 compiler on your PATH, run:

```sh
mkdir -p build
i686-w64-mingw32-gcc -std=c11 -Wall -Wextra -Werror -O2 -shared -static-libgcc -o build/RE6.UISpeedTweaks.asi src/ui_speed_tweaks.c
```
