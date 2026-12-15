from pathlib import Path
import ctypes as C
import json
from xml.etree import ElementTree

from scenario_flags import scenario_flags

folder = Path(__file__).parent
dll = C.CDLL(str(folder / 'build/test_intel.dll'))


class FixtureMission(C.Structure):
    _fields_ = [
        ('template_index', C.c_uint32), ('scenario_flags', C.c_uint32),
        ('weight', C.c_int), ('density', C.c_int),
    ]


pool = json.loads((folder / 'map_pool.json').read_text(encoding='utf-8'))
indices = {row['file']: index for index, row in enumerate(pool)}
campaign = ElementTree.parse(folder / 'package/campaigns/tod_small_blocks_combined.xml')
entries = [
    FixtureMission(
        indices[entry.attrib['baseMap']], scenario_flags(entry.attrib['scenarioType'].split(',')),
        int(entry.attrib['pickWeight']), int(entry.attrib['dangerLevel']),
    )
    for entry in campaign.findall('./tod/location/map')
]
missions = (FixtureMission * len(entries))(*entries)
dll.run_intel_tests.argtypes = [C.c_uint32, C.c_int, C.POINTER(FixtureMission), C.c_int, C.POINTER(C.c_uint32)]
dll.run_intel_tests.restype = C.c_int
cases = 0
seen_new_scenarios = C.c_uint32()
for seed in range(1, 151):
    for mode in range(3):
        line = dll.run_intel_tests(seed, mode, missions, len(missions), C.byref(seen_new_scenarios))
        assert not line, f'seed {seed}, mode {mode}, C assertion at line {line}'
        cases += 1
assert seen_new_scenarios.value == scenario_flags(('BOMB', 'RAID', 'RESCUE'))
print(f'PASS: {cases} native policy simulations over 8 weeks each; capture guarantees, refusal, wins/failures, reloads, continuation, unique files/pins, reward scope, other tours.')

dll.run_repair_tests.restype = C.c_int
line=dll.run_repair_tests()
assert not line, f'reward repair regression at C line {line}'
print('PASS: zero-reward random abductions repaired before rendering; existing rewards, completed missions, other objectives, countdowns, intel balance and other tours preserved; repeat pass makes no writes.')

dll.run_unopened_capture_test.restype = C.c_int
line = dll.run_unopened_capture_test()
assert not line, f'unopened capture reward regression at C line {line}'
print('PASS: unopened mixed-objective maps resolve before display and only actual unplayed captures gain intel.')

dll.run_ironman_tests.restype = C.c_int
line=dll.run_ironman_tests()
assert not line, f'Ironman reward regression at C line {line}'
print('PASS: Ironman target honors doubled to 2; normal targets 1; legacy and hidden targets repaired; completed rewards, intel, countdowns, reserve recognition and other tours preserved; no repeated doubling.')

for name in ['run_size_migration_tests', 'run_footprint_tests']:
    test=getattr(dll,name);test.restype=C.c_int
    line=test()
    assert not line, f'{name} failed at C line {line}'
print('PASS: 60/30/10 quotas, weekly compact apartment, 1024m2 pool, larger non-repeating locked targets, old-reserve migration and final-area guard (including unrestricted side lengths).')

dll.run_optional_flag_tests.restype=C.c_int
line=dll.run_optional_flag_tests()
assert not line, f'optional flag regression at C line {line}'
print('PASS: intel cost identifies targets independently of flags/reward/danger; existing targets normalized without dates/reward/balance changes; other campaigns untouched.')

if hasattr(dll,'run_native_adapter_tests'):
    dll.run_native_adapter_tests.restype=C.c_int
    line=dll.run_native_adapter_tests()
    assert not line, f'native adapter regression at C line {line}'
    print('PASS: managed pre/original/post ordering; heap-backed generation lifetime; caller outputs preserved; render mask restored; next-day post; ProcGenScratch 303 tour; unrelated tours pass through.')
    dll.run_native_rollover_tests.restype=C.c_int
    line=dll.run_native_rollover_tests()
    assert not line, f'native rollover date-window regression at C line {line}'
    print('PASS: 114-B relative and 115 absolute day models select native candidates across three weeks; source windows unchanged, allocation bounded.')

dll.run_schedule_shortfall_tests.restype=C.c_int
line=dll.run_schedule_shortfall_tests()
assert not line, f"shortfall repair assertion at C line {line}"
print("PASS: empty, truncated and one-per-day engine schedules receive 2 ordinary missions per day, capture guarantees, valid templates and bounded allocation.")

dll.run_114_layout_tests.restype=C.c_int
line=dll.run_114_layout_tests()
assert not line, f'campaign ABI adapter regression at C line {line}'
print('PASS: independent enemy-group lists, final-seed native picker contract, legacy flag reset on new binding, and bounded map lookup.')
