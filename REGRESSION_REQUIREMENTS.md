# Target Deck compatibility regression requirements

Baseline: v6.1.0, DK2 1.13. Current port scope is exact DK2 114-B and 115; retain the earlier releases separately. Do not change the campaign XML, settings, pool or identity.

## Policy invariants from source and existing executable fixtures

- Target Deck only: 2-3 ordinary missions per day, even on empty/truncated/one-per-day native schedules; 21 ordinary + 7 extra allocation slots maximum.
- Force exactly one capture objective on days 1 and 4 of each week, grant one intel for capture, and repair random capture rewards before render without rewriting completed missions or other tours.
- Preserve 60/30/10 largest-remainder map-size quota, weekly compact apartment, weighted template families and uniqueness fallback; no final terrain above 1024 m2 for the current pool.
- Seven unplayed locked targets, one active; 640-1024 m2, density 10, clear-map objective, two intel cost, one honor or two for Ironman. Refusal keeps seed/file and target; win or failure retires it; reveal next day, never immediately. Legacy oversize reserves migrate only when extending.
- Preserve existing pin lifetimes, deterministic placement, unique filenames, dates on save/reload and across continuation, existing rewards and completed results. Normalize unplayed special optional flags to prevent operation side-mission warnings.
- Other tours pass through except documented apartment 303 experiment (three distinct objectives per day); vanilla caps remain unchanged.
- Hooks preserve native call order, register outputs, caller state and temporary render mask restoration.

## 1.14-specific validation

- Exact PE identity; verify all hook and patch instructions and continuation. Native map and mission strides must match actual build.
- Filtered mission records have independent enemy-group list backing; source stays unchanged; release temporary copies on success and all fallback paths.
- Use native enemy-group picker with selected template group IDs/count and the final seed; empty list follows vanilla unrestricted selection. Untouched saved maps retain legacy filter state. New maps use new group field, not a guessed old bitmask conversion.
- Recover bounds-checked map pointer lookup from native filename lookup; validate null/negative/out-of-range behavior. Keep the existing StaticString filename hash at 0x200, not the separate mapFileHash.
- Require exact-source build, policy fixtures, patch fixtures, exact-game guards, offline ready marker and DLL checksum before deployment. Campaign generation, rewards, enemy groups, saves and progression still require in-game testing.

## 114-B additions

- Preserve the 114-A policy source and fixtures; current target is exact 114-B, not every integer-version-114 executable.
- Both arrays use the same old_count+28 allocation. The daily scheduler uses R12D, R8D, and [RSP+0x54]; keep the native zero-cap path and exact continuation. Execute the actual replacement bytes in the fixture, including the independent capacity instruction.
- Selected campaign/map/result/list layouts and the native enemy-picker call have been corroborated in the new build. Revalidate exact guards before enabling hooks; reject 114-A and earlier builds. The picker takes borrowed group IDs/count/final seed and returns a group ID; neither the picker nor its helper takes ownership. Map lookup still uses the original list offsets.
- Use the exact EXE/PDB hash-pair deployment manifest, including source and validation commit SHA, successful regression/guard/ready results and DLL hash. No older artifact may qualify merely because it targets 114.
- In-game testing remains necessary for campaign creation, generated enemies, save compatibility and continuation, UI/reward repair and interactions with the other modules.

## Local 114-B verification (6.1.2-dev)

Source 3e6de191923bf799081d60d53054531df1aabe96; validation run 46904128514. User confirmed nine clean passes: initialization, existing campaign load, new campaign generation, daily mission count, capture guarantees, procedural maps/enemy groups, capture rewards/locked targets, skipped target persistence, save/reload. Week continuation completed after a recoverable procedural building-generation warning and manual Ignore; this is a qualified pass, not a clean pass. Release 6.1.2 changes version strings and documentation only. Retain the issue as an open observation; no speculative generator changes.

## 115 additions (6.2.2-dev)

- Use the exact 115 EXE/PDB identity from pinned research `78a6a0254010dd4c62761f8251c925eb8b65a8c9`. Preserve the 114-B path. Verify all 18 native contract guards plus the campaign map loader guard and four independent hook entries against the selected executable.
- Both allocation arrays use R15D +21 in vanilla, patched to +28. The scheduler uses R11D count, R8D cap and [RSP+0x58] count local; [RSP+0x54] is a byte flag, not a count. Preserve zero cap and signed minimum semantics, exact continuation and restoration on partial failure.
- The enemy picker helper is inlined; guard its native call, entry and nonzero-count selection block rather than an obsolete helper call. The map list offsets and campaign layouts are shared with 114-B. Preserve independent copied lists, final seed selection, missing-map recovery and existing saves.
- The manifest advertises 115. The ready marker is emitted only after all guards, four hooks and both scheduler patches are installed. Run the existing policy fixture and both native thunk fixtures locally, with the selected exact EXE. No runtime loading or save compatibility claim until user validation.

## 115 week continuation (6.2.3-dev)

- User observed day 8 native scheduling reject 226 candidates via `fromDay/untilDay` and zero for lack of free space. Existing fixtures checked relative days only. The 115 adapter now offsets only temporary cloned windows by the previous campaign duration; 114-B retains its existing relative dates. This is a targeted inference from the observed failure, pending native confirmation.
- Model both native date conventions across three weeks through the actual generation pre/post adapter. Require native candidates before shortfall repair, both capture-day selections, unchanged source dates, and bounded new map count. Validate continuing the existing week-one save in game.

## Building generation recovery (6.2.4-dev)

- Research: dk2-symbol-checks `78c4b94`, `handover/115/building-step-limit.md`. Preserve the 4,000,000-step default, failure state 3, native cleanup/retry, and other dialogs. Only the exact step-limit report becomes nonmodal. Guard the selected build's symbols, literal, comparison, branch/call and failure stores. If optional guards fail, keep the native dialog and report the unavailable feature separately from core readiness.
- Verify original instruction windows and replacement relative targets on both builds; restore only owned patch bytes on unload. Existing scheduler guard counts and installer marker stay intact. The patch also covers editor preview. Verify actual generation completes without a step-limit modal; inspect the native game log for the failed seed and recovery. No finite outer retry bound has been established; repeated failures remain logged, not silently discarded. No new retry controller or speculative cap increase.

## Release 6.2.4

Author confirmed 115 week continuation and step-limit recovery in-game on the development builds. Review of the saved campaigns confirmed the second revealed target remains locked until sufficient intel is earned; no additional intel fix was necessary. Release changes version metadata and documentation only. No fresh build, regression execution or 114-B runtime validation was initiated as part of promotion.
