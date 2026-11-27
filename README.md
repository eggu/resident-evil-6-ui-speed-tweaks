# Resident Evil 6 — UI Speed Tweaks

An ASI mod for the Steam version of Resident Evil 6. It automatically confirms dialogs with a single OK button and removes fixed storage-message waits. Menu screens (title, main menu, Campaign, Extra Content, options, pause menu and skills) open and close faster: their entrance animations play at 10× speed and the fades between screens are shorter. Collections animations (the entrance from the title menu, tab changes and the transition into the figure viewer) play at 10× speed.

[한국어](README.ko.md)

## Install

1. In Steam, right-click Resident Evil 6 and choose **Manage → Browse local files**.
2. With the game closed, copy `RE6.UISpeedTweaks.asi` next to `BH6.exe`. The game folder needs an x86 ASI loader.
3. Start the game. `RE6.UISpeedTweaks.log` next to `BH6.exe` says whether the mod was applied.

To uninstall the mod, close the game and remove `RE6.UISpeedTweaks.asi`.

## Known limitations

- The first time a menu such as Chapter Select, Skill Settings, Agent Hunt or The Mercenaries opens, the game loads its data. That wait is not shortened.
- The Continue and Skill Settings screens keep their normal animation speed.

## Build

With the i686 MinGW-w64 compiler on your PATH, run:

```sh
mkdir -p build
i686-w64-mingw32-gcc -std=c11 -Wall -Wextra -Werror -O2 -shared -static-libgcc -o build/RE6.UISpeedTweaks.asi src/ui_speed_tweaks.c
```
