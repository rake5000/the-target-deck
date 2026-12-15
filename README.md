# THE TARGET DECK

Native module source for THE TARGET DECK v6.2.4, a procedural Tour of Duty for Door Kickers 2. The module schedules daily missions, selects compact procedural maps, and handles intel and locked targets. It targets the exact Windows x64 game builds 114-B (the 1.14 silent update) and 115 (1.15) with DK2 Modloader API 3. The 115 port uses the pinned static research and has been confirmed in-game by the author, including week continuation and nonmodal building-generation recovery. The manifest advertises 115; the native loader checks the exact profile independently. Other executable identities are rejected. The validated 114-A source is retained at commit 02fbcec71994b042d7c1d240d1bf4e27d4af32ae.

## Release notes

Version 6.2.4 routes the procedural building step-limit report to the normal game log rather than a blocking dialog on exact 114-B and 115. The existing 4,000,000-step limit and native failure/retry behavior are unchanged. This affects all building generation while the module is loaded, including editor preview. Unrelated errors still behave normally. Repeated failures remain in the game log; there is no verified finite native retry cap. Confirmed working in-game on 115. The 114-B patch is based on static research.

Version 6.2.3-dev addresses the reported DK2 1.15 day-8 template-filtering failure by translating temporary weekly candidate ranges to absolute campaign days in the 115 adapter. The 114-B profile retains its relative ranges. Added a three-week regression model for each native date convention; week continuation confirmed in-game on 115.

Version 6.2.2-dev adds a separate DK2 1.15 native profile for campaign hooks, map loading, enemy selection, and the daily scheduler. The 114-B profile remains intact. Campaign identity, assets, policies and serialized fields are unchanged. The regression fixture checks either exact executable and exercises both scheduler and capacity instruction variants.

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
