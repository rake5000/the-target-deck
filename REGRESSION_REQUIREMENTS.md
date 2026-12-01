# Target Deck compatibility regression requirements

Baseline: v6.1.0, DK2 1.13. Port scope is DK2 1.14 only; retain the old release separately. Do not change the campaign XML, settings, pool or identity.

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
