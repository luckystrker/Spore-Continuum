# Spore Continuum

**Experimental source and tests · Steam Galactic Adventures 3.1.0.29 · Windows x86 game module**

Spore Continuum is an unofficial mod that connects decisions across all five stages. The code includes creature combat, village management, planetary strategy, direct spaceship control and a separate save profile.

**0.2 is a development build.** It compiles locally. Gameplay, native UI rendering and save compatibility still need verification inside GA. There is no playable release attached. Use disposable profiles when testing. The repository contains no game files, extracted graphics, SDK binaries or save data.

[English controls](PLAY.en.md) · [Управление на русском](PLAY.md) · [Game module](src/tribe/Tribe.cpp) · [Tests](tests/Offline.ps1)

## Run the standalone checks

From a clean checkout on drive C, use PowerShell 7.2 or newer. The build script targets the x86 compiler from Visual Studio Build Tools 18 with MSVC 14.50.35717 and Windows SDK 10.0.22621.0.

```powershell
.\tests\Offline.ps1 -Target Source
```

This checks module conflicts, localization and asset declarations, simulates village jobs and save recovery, exercises gameplay rules, and routes commands through an in-memory model of the UI. Outputs go to `.lab/quality`. This target runs without Spore, Steam, the ModAPI SDK, a network connection or a visible window. It does not render Spore.

## Build the game library

The full build currently targets the exact installation path `C:\SteamLibrary\steamapps\common\spore\SporeContinuum`. The loader, executable checks and private save paths are tied to that configuration. Only the standalone checks support other checkout locations.

1. Review [the dependency versions and file hashes](config/tribe.json). The game library uses [Spore ModAPI](https://github.com/Spore-Community/Spore-ModAPI/tree/cd08919a6260ce7e1b1c1ac391cedccdd173e1df). A separate local build of [Launcher Kit 1.5.14](https://github.com/Spore-Community/ModAPI-Launcher-Kit/tree/v1.5.14) is used for play.
2. Run `.\tools\PrepareSdk.ps1` to fetch the pinned SDK and import library, then `.\tools\BuildBase.ps1` to build the SDK base library locally.
3. Run `.\tests\Offline.ps1 -Target Game` to compile the mod into `.lab/quality`. The historical file name `Continuum.Tribe.dll` covers all five stages. `-Target Panels` exercises the additional stage logic against test data.
4. The full `-Target All` suite also needs a prepared local game copy, Node.js, .NET Framework 4.8 and the VS 2022 Build Tools C# compiler. Preparing the copy uses the scripts in [tools](tools) for the Kit, native libraries and local staging. Staging replaces the local play files. The offline checks never perform that step.

Game artwork, buttons and typefaces are resolved from the user's installation at run time. The [native UI checks](tests/NativeUI.cjs) read local layout and font metadata. They cannot establish how the game looks or feels.

## Русский

Spore Continuum — неофициальная модификация для пяти этапов Spore Galactic Adventures. Здесь опубликованы исходники и тесты экспериментальной версии 0.2. Игровое прохождение, вид панелей в движке и повторную загрузку сохранений ещё предстоит проверить. Готовой сборки для игроков пока нет.

Для проверки без игры выполни `.\tests\Offline.ps1 -Target Source` из отдельной копии на диске C. Нужны PowerShell 7.2+, MSVC 14.50.35717 с компилятором x86 и Windows SDK 10.0.22621.0. Отчёты сохраняются в `.lab/quality`. Полная сборка привязана к указанному выше пути Steam GA. [Управление и быстрый запуск](PLAY.md) описывают поведение, предусмотренное кодом.
