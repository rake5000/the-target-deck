from pathlib import Path
import ctypes as C
import re
import struct
import sys

folder = Path(__file__).parent
source = (folder / 'target_deck_patches.h').read_text(encoding='utf-8')
def array(name):
    content = re.search(r'\b' + name + r'\[.*?\]\s*=\s*\{(.*?)\};', source, re.S)[1]
    content = re.sub(r'//[^\n]*', '', content)
    return bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})\b', content))

expected, body = array('expected'), array('body')
if len(sys.argv) > 1:
    game = Path(sys.argv[1]).read_bytes()
    assert game[0x19994 - 0xc00:0x199a7 - 0xc00] == expected
    pe = struct.unpack_from('<I', game, 0x3c)[0]
    assert struct.unpack_from('<I', game, pe + 8)[0] == 0x6b0f18c3
    assert game[0x1953d-0xc00:0x19541-0xc00] == bytes.fromhex('41 83 c7 15')
    assert game[0x19549-0xc00:0x1954e-0xc00] == bytes.fromhex('b8 d0 00 00 00')
    assert game[0x199a7-0xc00:0x199b3-0xc00] == bytes.fromhex('85 db 0f 84 45 06 00 00 45 8b 56 38')
    print('PASS: daily-count patch matches the supplied game executable.')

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
    # Save ebx; set the exact live register inputs; call the actual machine-code
    # thunk; return both its ebx count and the count written to the stack slot.
    wrapper = bytes.fromhex('53 48 83 ec 60 41 89 d0 89 cb 89 5c 24 48 48 b8')
    wrapper += struct.pack('<Q', stub)
    wrapper += bytes.fromhex('ff d0 89 d8 8b 54 24 48 c1 e2 08 09 d0 48 83 c4 60 5b c3')
    function = C.CFUNCTYPE(C.c_int, C.c_int, C.c_int)(executable(wrapper))
    cases = 0
    for cap in [0, 1, 2, 3, 4, 203, 303, 999]:
        for count in [1, 2, 3]:
            result = function(count, cap)
            want = 3 if cap == 303 else max(2, count) if cap == 203 else min(count, cap) if cap else count
            assert result == want | (want << 8), (count, cap, result, want)
            cases += 1
    print(f'PASS: {cases} native machine-code cases; original caps preserved, opt-in minimum enforced.')
finally:
    for allocation in reversed(allocations):
        kernel.VirtualFree(allocation, 0, 0x8000)
