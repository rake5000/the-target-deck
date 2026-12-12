# THE TARGET DECK

Native module source for THE TARGET DECK v6.1.2, a procedural Tour of Duty for Door Kickers 2. The module schedules daily missions, selects compact procedural maps, and handles intel and locked targets. It targets the Windows x64 game build 114-B (the 1.14 silent update) with DK2 Modloader 2.0.2 or newer (tested with 2.0.2). Earlier executable builds are deliberately rejected by this native module. The validated 114-A source is retained at commit 02fbcec71994b042d7c1d240d1bf4e27d4af32ae.

## Release notes

Version 6.2.1-dev fixes missing intel on generated Abduction missions whose maps had not been opened yet. When the campaign screen opens, the Deck loads eligible mission headers and awards one intel on victory for actual Abduction missions.

Version 6.2.0-dev expands the pool to 50 maps and adds Bomb Defusal, Raid on Stronghold, and VIP Rescue to regular missions. The 35 new map and objective pairings use enemy groups and danger settings from explicit base-game campaign entries. The campaign keeps its existing identity. Existing generated missions retain their map and objective.

Version 6.1.2 is a compatibility update; campaign mechanics, map pool, intel rules and save format are unchanged. The 6.1.2-dev implementation passed the automated 114-B validation and all ten local functional checks, including week continuation with one recoverable procedural-generation warning requiring Ignore. The engine retried successfully; the cause and frequency of such warnings have not been established. No generator workaround is included.

## Build and test

Install Zig 0.16.0 and, for tests, 64-bit Python 3. Run this in PowerShell:

```powershell
.\build.ps1 -RunTests
```

The build produces `build/Rake5000TargetDeck.dll`. Tests run independently of the game. For an additional executable check, pass `-GameExecutable` with the path to your copy of DoorKickers2.exe.

The campaign package provides the XML and artwork and references separate Workshop map packs. The supplied table contains only template metadata. To try the DLL, copy it into the campaign package's `native` directory with the game closed, then restart with [DK2 Modloader](https://github.com/gabrweu/doorkickers-modloader) installed.

## Map pool changes

The tracked `map_pool.json` records in-game template paths, exact XML byte hashes, family identifiers, areas, size classes, objective flags, and weights for the 50 templates. Run `python generate_pool.py` after updating it. The tests verify that `td_pool.h` matches. Update the campaign XML in `package/campaigns` in tandem when changing the pool. The build stages it alongside the DLL. Re-inventorying the original maps requires the base game and the corresponding Workshop packs.

## License

Rake5000's native source, tests, and build tools use PolyForm Noncommercial 1.0.0. The bundled DK2 Modloader SDK header retains its MIT license.
