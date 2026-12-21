from pathlib import Path
import ctypes as C
import re
import struct
import sys
import hashlib

folder = Path(__file__).parent
source = (folder / 'target_deck_patches.h').read_text(encoding='utf-8')
def array(name):
    content = re.search(r'\b' + name + r'\[.*?\]\s*=\s*\{(.*?)\};', source, re.S)[1]
    content = re.sub(r'//[^\n]*', '', content)
    return bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})\b', content))

expected, body = array('expected'), array('body')
expected115, body115 = array('expected115'), array('body115')
native = (folder / 'target_deck_native.c').read_text(encoding='utf-8')
def native_array(name):
    match = re.search(r'\b' + name + r'\[\]\s*=\s*\{(.*?)\};', native, re.S)
    assert match, name
    return bytes(int(x.strip(), 0) for x in match[1].split(',') if x.strip())

# Verify both replacement encodings target the reviewed nonmodal logger
# and leave the original failure-state store and comparison untouched.
def rel32(rva, data):
    return rva + len(data) + struct.unpack('<i', data[-4:])[0]

for name, addr, target in [
    ('step_lea115', 0x67961, 0x7e1810),
    ('step_original115', 0x67968, 0x250eb0),
    ('step_patch115', 0x67968, 0x250f20),
    ('step_lea114', 0x65783, 0x73af20),
    ('step_dialog114', 0x6578c, 0x22f5e0),
    ('step_log114', 0x657a0, 0x22f610),
]:
    assert rel32(addr, native_array(name)) == target, name
assert native_array('step_original115')[0] == native_array('step_patch115')[0] == 0xe8
assert len(native_array('step_original115')) == len(native_array('step_patch115')) == 5
assert native_array('step_original114') == bytes.fromhex('74 14')
assert native_array('step_patch114') == bytes.fromhex('eb 14')
assert 0x6578a + 2 + struct.unpack('b', native_array('step_patch114')[1:])[0] == 0x657a0
print('PASS: both mapgen recovery encodings preserve native failure flow and target nonmodal logging.')

if len(sys.argv) > 1:
    game = Path(sys.argv[1]).read_bytes()
    digest = hashlib.sha256(game).hexdigest()
    identities = {
        '9847f612b2ccd97f98a0d8dcddfdbae53e23bc24ad6531db8c5e56b8b0a93b90': ('114-B', 0x6b0fe9fc, 0x14a5000),
        'e22b6132eb136bc114be9705a97bef50509bf2f16b1dcb89abf5ac20ec6cf45c': ('116', 0x6b297a2e, 0x1569000),
    }
    assert digest in identities, 'Wrong EXE: expected exact 114-B or 116'
    label, timestamp, image_size = identities[digest]
    modern = label == '116'
    pe = struct.unpack_from('<I', game, 0x3c)[0]
    assert struct.unpack_from('<I', game, pe + 8)[0] == timestamp
    count = struct.unpack_from('<H', game, pe + 6)[0]
    optional = pe + 24
    assert struct.unpack_from('<I', game, optional + 56)[0] == image_size
    table = optional + struct.unpack_from('<H', game, pe + 20)[0]
    def at(rva, size):
        for i in range(count):
            virtual_size, start, raw_size, raw_offset = struct.unpack_from('<4I', game, table + i*40 + 8)
            if start <= rva and rva + size <= start + min(virtual_size, raw_size):
                offset = raw_offset + rva - start
                return game[offset:offset+size]
        raise AssertionError(f'RVA outside file-backed section: {rva:#x}')
    original = expected115 if modern else expected
    assert at(0x18799 if modern else 0x184f5, len(original)) == original
    all_guards = re.findall(r'TD_GUARD\("[^"]+",(0x[0-9a-f]+),(\w+)\)', native)
    assert len(all_guards) == 38, all_guards
    guards = [(addr, name) for addr, name in all_guards if name.endswith('115') == modern]
    loader = ('0x11c250', 'map_load_guard115') if modern else ('0x10c0d0', 'map_load_guard')
    assert len(guards) == 19 and loader in guards, guards
    assert len({addr for addr, name in guards}) == 19
    for addr, name in guards:
        data = original if name in ('expected', 'expected115') else native_array(name)
        assert at(int(addr, 16), len(data)) == data, (addr, name)
    hook_table = native.split('static TdHook hooks115[]={' if modern else 'static TdHook hooks114[]={', 1)[1].split('};', 1)[0]
    hooks = re.findall(r'\{"([^"]+)",(0x[0-9a-f]+),(\d+),\{([^}]+)\}', hook_table)
    assert len(hooks) == 4, hooks
    for name, addr, size, data in hooks:
        raw = bytes(int(x.strip(), 0) for x in data.split(','))
        assert len(raw) == int(size)
        assert at(int(addr, 16), len(raw)) == raw, name
    print(f'PASS: exact {label} EXE and all 18 native contract guards, the campaign map loader guard, and four hook entries.')
    step_windows = [
        (0x68ae1, 'step_default'), (0x67955, 'step_compare115'),
        (0x67961, 'step_lea115'), (0x67968, 'step_original115'),
        (0x6796d, 'step_failure115'), (0x250f3b, 'step_log_nonmodal'),
    ] if modern else [
        (0x661d3, 'step_default'), (0x65773, 'step_compare114'),
        (0x65783, 'step_lea114'), (0x6578a, 'step_original114'),
        (0x6578c, 'step_dialog114'), (0x65791, 'step_failure114'),
        (0x657a0, 'step_log114'), (0x657a5, 'step_failure114'),
        (0x22f62b, 'step_log_nonmodal'),
    ]
    for addr, name in step_windows:
        data = native_array(name)
        assert at(addr, len(data)) == data, (hex(addr), name)
    message = b'[Error][Mapgen] Generation hit the step limit (%d steps) on seed %u. Failing this building.\n\0'
    assert at(0x7e1810 if modern else 0x73af20, len(message)) == message
    print(f'PASS: exact {label} mapgen step-limit report, native failure stores and log routing guards.')

kernel = C.WinDLL('kernel32', use_last_error=True)
kernel.VirtualAlloc.argtypes = [C.c_void_p, C.c_size_t, C.c_ulong, C.c_ulong]
kernel.VirtualAlloc.restype = C.c_void_p
kernel.VirtualProtect.argtypes = [C.c_void_p, C.c_size_t, C.c_ulong, C.POINTER(C.c_ulong)]
kernel.VirtualFree.argtypes = [C.c_void_p, C.c_size_t, C.c_ulong]
kernel.GetCurrentProcess.restype = C.c_void_p
kernel.FlushInstructionCache.argtypes = [C.c_void_p, C.c_void_p, C.c_size_t]
allocations = []
def executable(code):
    address = kernel.VirtualAlloc(None, len(code), 0x3000, 4)
    assert address
    allocations.append(address)
    C.memmove(address, code, len(code))
    previous = C.c_ulong()
    assert kernel.VirtualProtect(address, len(code), 0x20, C.byref(previous))
    assert kernel.FlushInstructionCache(kernel.GetCurrentProcess(), address, len(code))
    return address

try:
    for label, code, wrapper_pre, wrapper_post, suffix in [
        ('114-B', body,
         '41 54 48 83 ec 60 41 89 d0 41 89 cc 44 89 64 24 4c 48 b8',
         'ff d0 44 89 e0 8b 54 24 4c c1 e2 08 09 d0 48 83 c4 60 41 5c c3', ''),
        ('116', body115,
         '41 54 48 83 ec 60 41 89 d0 41 89 cb 44 89 5c 24 50 48 b8',
         'ff d0 44 89 d8 8b 54 24 50 c1 e2 08 09 d0 48 83 c4 60 41 5c c3', '115'),
    ]:
        stub = executable(code + b'\xc3')
        # The wrapper initializes the native count register and stack local.
        # CALL shifts the local by 8 bytes: 0x4c/0x50 -> 0x54/0x58.
        wrapper = bytes.fromhex(wrapper_pre) + struct.pack('<Q', stub) + bytes.fromhex(wrapper_post)
        function = C.CFUNCTYPE(C.c_int, C.c_int, C.c_int)(executable(wrapper))
        cases = 0
        for cap in [0, 1, 2, 3, 4, 203, 303, 999]:
            for count in range(6):
                result = function(count, cap)
                want = 3 if cap == 303 else max(2, count) if cap == 203 else min(count, cap) if cap else count
                assert result == want | (want << 8), (label, count, cap, result, want)
                cases += 1
        print(f'PASS: {cases} native machine-code cases ({label}); original caps preserved, opt-in minimum enforced.')
        for name, delta in [('capacity_original',21),('capacity_patch',28)]:
            instruction = native_array(name + suffix)
            assert len(instruction) == (4 if suffix else 3)
            # Preserve the nonvolatile R15 register in the 116 wrapper.
            prefix = bytes.fromhex('41 57 41 89 cf' if suffix else '89 c8')
            tail = bytes.fromhex('44 89 f8 41 5f c3' if suffix else 'c3')
            cap_func = C.CFUNCTYPE(C.c_int, C.c_int)(executable(prefix + instruction + tail))
            for old_count in [0,1,21,28,140,1000]:
                assert cap_func(old_count) == old_count + delta
        print(f'PASS: 12 capacity machine-code cases ({label}); native old_count+21 and patched old_count+28.')
finally:
    for allocation in reversed(allocations):
        kernel.VirtualFree(allocation, 0, 0x8000)
