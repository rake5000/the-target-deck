# THE TARGET DECK

Native module source for THE TARGET DECK v6.1.2-dev, a procedural Tour of Duty for Door Kickers 2. The module schedules daily missions, selects compact procedural maps, and handles intel and locked targets. It targets the Windows x64 game build 114-B (the 1.14 silent update) with DK2 Modloader 2.0.2 (development candidate; not yet validated in-game). The 1.13 release remains on main; the validated 114-A source is retained at commit 02fbcec71994b042d7c1d240d1bf4e27d4af32ae.

## Build and test

Install Zig 0.16.0 and, for tests, 64-bit Python 3. Run this in PowerShell:

```powershell
.\build.ps1 -RunTests
```

The build produces `build/Rake5000TargetDeck.dll`. Tests run independently of the game. For an additional executable check, pass `-GameExecutable` with the path to your copy of DoorKickers2.exe.

The campaign package provides the XML and artwork and references separate Workshop map packs. The supplied table contains only template metadata. To try the DLL, copy it into the campaign package's `native` directory with the game closed, then restart with [DK2 Modloader](https://github.com/gabrweu/doorkickers-modloader) installed.

## Map pool changes

The tracked `map_pool.json` records in-game template paths, exact XML byte hashes, family identifiers, areas, size classes, objective flags, and weights for the 42 templates. Run `python generate_pool.py` after updating it. The tests verify that `td_pool.h` matches. Update the campaign XML in tandem when changing the pool. Re-inventorying the original maps requires the base game and the corresponding Workshop packs.

## License

Rake5000's native source, tests, and build tools use PolyForm Noncommercial 1.0.0. The bundled DK2 Modloader SDK header retains its MIT license.
