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
native = (folder / 'target_deck_native.c').read_text(encoding='utf-8')
def native_array(name):
    match = re.search(r'\b' + name + r'\[\]\s*=\s*\{(.*?)\};', native, re.S)
    assert match, name
    return bytes(int(x.strip(), 0) for x in match[1].split(',') if x.strip())

if len(sys.argv) > 1:
    game = Path(sys.argv[1]).read_bytes()
    assert hashlib.sha256(game).hexdigest() == '9847f612b2ccd97f98a0d8dcddfdbae53e23bc24ad6531db8c5e56b8b0a93b90', 'Wrong 114-B EXE'
    pe = struct.unpack_from('<I', game, 0x3c)[0]
    assert struct.unpack_from('<I', game, pe + 8)[0] == 0x6b0fe9fc
    count = struct.unpack_from('<H', game, pe + 6)[0]
    optional = pe + 24
    assert struct.unpack_from('<I', game, optional + 56)[0] == 0x14a5000
    table = optional + struct.unpack_from('<H', game, pe + 20)[0]
    def at(rva, size):
        for i in range(count):
            virtual_size, start, raw_size, raw_offset = struct.unpack_from('<4I', game, table + i*40 + 8)
            if start <= rva and rva + size <= start + min(virtual_size, raw_size):
                offset = raw_offset + rva - start
                return game[offset:offset+size]
        raise AssertionError(f'RVA outside file-backed section: {rva:#x}')
    assert at(0x184f5, len(expected)) == expected
    guards = re.findall(r'TD_GUARD\("[^"]+",(0x[0-9a-f]+),(\w+)\)', native)
    assert len(guards) == 19 and ('0x10c0d0', 'map_load_guard') in guards, guards
    for addr, name in guards:
        data = expected if name == 'expected' else native_array(name)
        assert at(int(addr, 16), len(data)) == data, (addr, name)
    hooks = re.findall(r'\{"([^"]+)",(0x[0-9a-f]+),(\d+),\{([^}]+)\}', native)
    assert len(hooks) == 4, hooks
    for name, addr, size, data in hooks:
        raw = bytes(int(x.strip(), 0) for x in data.split(','))
        assert len(raw) == int(size)
        assert at(int(addr, 16), len(raw)) == raw, name
    print('PASS: exact 114-B EXE and all 18 native contract guards, the campaign map loader guard, and four hook entries.')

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
    stub = executable(body + b'\xc3')
    # Save R12; reproduce the native initialized stack local (stub RSP+0x54
    # is wrapper RSP+0x4c after CALL), then return both results.
    wrapper = bytes.fromhex('41 54 48 83 ec 60 41 89 d0 41 89 cc 44 89 64 24 4c 48 b8')
    wrapper += struct.pack('<Q', stub)
    wrapper += bytes.fromhex('ff d0 44 89 e0 8b 54 24 4c c1 e2 08 09 d0 48 83 c4 60 41 5c c3')
    function = C.CFUNCTYPE(C.c_int, C.c_int, C.c_int)(executable(wrapper))
    cases = 0
    for cap in [0, 1, 2, 3, 4, 203, 303, 999]:
        for count in [1, 2, 3]:
            result = function(count, cap)
            want = 3 if cap == 303 else max(2, count) if cap == 203 else min(count, cap) if cap else count
            assert result == want | (want << 8), (count, cap, result, want)
            cases += 1
    print(f'PASS: {cases} native machine-code cases; original caps preserved, opt-in minimum enforced.')
    # Exercise exact same-size allocation instruction in isolation too.
    for name, delta in [('capacity_original',21),('capacity_patch',28)]:
        cap_func = C.CFUNCTYPE(C.c_int, C.c_int)(executable(b'\x89\xc8' + native_array(name) + b'\xc3'))
        for old_count in [0,1,21,28,140,1000]:
            assert cap_func(old_count) == old_count + delta
    print('PASS: 12 capacity machine-code cases; native old_count+21 and patched old_count+28.')
finally:
    for allocation in reversed(allocations):
        kernel.VirtualFree(allocation, 0, 0x8000)
