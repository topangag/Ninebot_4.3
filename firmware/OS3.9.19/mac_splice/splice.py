"""Replace the compiled custom module inside an Asuka SAFE-SLOT OTA and repack.

usage: splice.py BASE_OTA MODULE_BIN OUT_OTA [--version-string X]
       splice.py BASE_OTA --roundtrip      (re-encrypt original; must be byte-exact)
"""
import hashlib, os, struct, subprocess, sys, zlib
sys.path.insert(0, os.path.join(os.environ.get('EMULATOR', '../../../../ninebot-43-emulator'), 'emulator'))
from container_reader import decode_ninebot_tea
from rom import partitions_with_headers, _parse_fdt_props, extract_fit_program

APPEND_OFFSET = 0x36CD00
STUB_SIZE = 0x60
STUB_PAYLOAD_SIZE_OFF = 0x58
STUB_MAGIC_OFF = 0x5C
STUB_MAGIC = 0x4E33524C
CUSTOM_MAX_BYTES = 0x1FF00
TEA = os.environ.get('TEA', './tea_enc')


def encrypt(plain: bytes) -> bytes:
    return subprocess.run([TEA], input=plain, capture_output=True, check=True).stdout


def fdt_prop_offset(fdt: bytes, node: str, prop: str) -> int:
    """Return byte offset of the value of node/prop inside the FDT."""
    _, totalsize, off_struct, off_strings, _, _, _, _, size_strings, size_struct = struct.unpack_from('>10I', fdt, 0)
    strings = fdt[off_strings:off_strings + size_strings]
    pos, end, stack = off_struct, off_struct + size_struct, []
    while pos < end:
        tok, = struct.unpack_from('>I', fdt, pos); pos += 4
        if tok == 1:
            nul = fdt.index(0, pos); stack.append(fdt[pos:nul].decode()); pos = (nul + 4) & ~3
        elif tok == 2:
            stack.pop()
        elif tok == 3:
            ln, no = struct.unpack_from('>II', fdt, pos); pos += 8
            name = strings[no:strings.index(0, no)].decode()
            if '/' + '/'.join(s for s in stack if s) == node and name == prop:
                return pos
            pos = (pos + ln + 3) & ~3
        elif tok == 9:
            break
    raise KeyError(node + ':' + prop)


def pack(parts) -> bytes:
    plain = bytearray()
    for i, (hdr_tpl, payload) in enumerate(parts):
        hdr = bytearray(hdr_tpl)
        off = len(plain)
        if i == len(parts) - 1:
            next_off, gap = 0, 0
        else:
            end_off = off + len(hdr) + len(payload)
            next_off = (end_off + 127) & ~127
            gap = next_off - end_off
        write_crc = struct.unpack_from('<I', hdr_tpl, 16)[0] != 0
        struct.pack_into('<I', hdr, 12, len(payload))
        if write_crc:
            struct.pack_into('<I', hdr, 16, zlib.crc32(payload) & 0xFFFFFFFF)
        struct.pack_into('<I', hdr, 20, next_off)
        struct.pack_into('<I', hdr, 24, len(hdr))
        hdr[28:44] = hashlib.md5(payload).digest()
        plain += hdr + payload + bytes(gap)
    rem = (len(plain) + 4) % 8
    if rem:
        plain += bytes(8 - rem)
    return encrypt(bytes(plain))


def checksums(blob: bytes) -> dict:
    s = sum(blob) & 0xFFFFFFFF
    inv = (~s) & 0xFFFFFFFF
    sinv = inv - (1 << 32) if inv >= 1 << 31 else inv
    prod = (sinv * 17) & 0xFFFFFFFF
    sprod = prod - (1 << 32) if prod >= 1 << 31 else prod
    return {'size': len(blob), 'packets_128b': (len(blob) + 127) // 128, 'iap_crc': f'0x{inv:08x}',
            'app_check_code': abs(sprod) % 100000000, 'md5': hashlib.md5(blob).hexdigest(),
            'sha256': hashlib.sha256(blob).hexdigest()}


def main():
    base_path = sys.argv[1]
    raw = open(base_path, 'rb').read()
    dec = decode_ninebot_tea(raw)
    parsed = list(partitions_with_headers(dec))
    # sanity: padding of the original plain container to the TEA block size
    if sys.argv[2] == '--roundtrip':
        out = pack([(h, p) for _, h, _, p in parsed])
        print('roundtrip byte-exact:', out == raw, len(out), len(raw))
        return
    module = bytearray(open(sys.argv[2], 'rb').read())
    if len(module) % 4:
        module += bytes(4 - len(module) % 4)
    if len(module) > CUSTOM_MAX_BYTES:
        raise SystemExit(f'module too large {len(module)}')

    name, hdr0, _, fit = parsed[0]
    assert name == 'RAW TFT' and fit[:4] == b'\xd0\x0d\xfe\xed'
    code, _ = extract_fit_program(fit)
    stub = bytearray(code[APPEND_OFFSET:APPEND_OFFSET + STUB_SIZE])
    assert struct.unpack_from('<I', stub, STUB_MAGIC_OFF)[0] == STUB_MAGIC
    old_len = struct.unpack_from('<I', stub, STUB_PAYLOAD_SIZE_OFF)[0]
    assert len(code) == APPEND_OFFSET + STUB_SIZE + old_len
    struct.pack_into('<I', stub, STUB_PAYLOAD_SIZE_OFF, len(module))
    new_code = bytes(code[:APPEND_OFFSET]) + bytes(stub) + bytes(module)

    totalsize = _parse_fdt_props(fit)['totalsize']
    data_start = (totalsize + 3) & ~3
    trailer = len(fit) - data_start - len(code)
    hdr = bytearray(fit[:data_start])
    ds = fdt_prop_offset(hdr, '/images/seg0', 'data-size')
    hv = fdt_prop_offset(hdr, '/images/seg0/hash-1', 'value')
    struct.pack_into('>I', hdr, ds, len(new_code))
    hdr[hv:hv + 16] = hashlib.md5(new_code).digest()
    body = bytes(hdr) + new_code
    pad = (-len(body)) % 128 if trailer else 0
    new_fit = body + bytes(pad)
    assert extract_fit_program(new_fit)[0] == new_code

    parts = [(hdr0, new_fit)] + [(h, p) for _, h, _, p in parsed[1:]]
    blob = pack(parts)
    re = list(partitions_with_headers(decode_ninebot_tea(blob)))
    assert extract_fit_program(re[0][3])[0] == new_code
    for a, b in zip(re[1:], parsed[1:]):
        assert a[3] == b[3] and a[2] == b[2]
    open(sys.argv[3], 'wb').write(blob)
    print('module', old_len, '->', len(module))
    for k, v in checksums(blob).items():
        print(f'{k}: {v}')


if __name__ == '__main__':
    main()
