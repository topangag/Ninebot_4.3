import sys
sys.path.append(sys.prefix+"/Lib/site-packages")
"""ASUKA-OS3-OS3919 (v51): VE decoder starvation fallback for theme backgrounds and custom boot animation (no freeze on OS3.1-V1-era themes) + OS3.9.18 features."""
import build_os2_v26 as pack
from build_os2_v26 import base, read_rom, OLD_V21_REAL

OUT = pack.OUT.parent / 'asuka-os3-v51'
SAFE_SLOT_BIN = OUT / 'Asuka-OS3-OS3919-SAFE-SLOT.bin'
STOCK_OS_ONLY_BIN = OUT / pack.STOCK_OS_ONLY_BIN.name

if __name__ == '__main__':
    import hashlib
    stock = base.KIT.parent / 'unpacked/tft_main/firmware_rv32.bin'
    if hashlib.sha256(stock.read_bytes()).hexdigest() != '06aa1058279661b3d5b52501406e9ecdab3339b4d4e768c31594db4d7379fff3':
        raise RuntimeError('CPU counters require verified stock 1945')

    original = pack.OUT / 'asuka_os26.rfs'
    asset_src = base.KIT / 'os2_v35'
    pack.OUT, pack.SRC = OUT, base.KIT / 'os3_v51'
    pack.SAFE_SLOT_BIN, pack.STOCK_OS_ONLY_BIN = SAFE_SLOT_BIN, STOCK_OS_ONLY_BIN
    pack.QEMU_BIN = OUT / 'simulator' / 'Asuka-OS3-OS3919-QEMU.sim'

    original_assets = pack.extract_asuka_only_files
    additions = ["ring.jpg", "ring_hint.png", "ring_row.png", "ring_sel.png", "ring_val.png", "ring_big.png"]
    additions.extend(sorted(p.name for p in asset_src.glob("hud*.png")))

    import base64, subprocess, json
    compact = {}
    def with_standby(root):
        files = read_rom(original.read_bytes()[128:])
        files.pop('skin/asuka_os/v_hint19.png', None)
        files['skin/asuka_os/v_cp29.jpg'] = (pack.SRC / 'v_cp29.jpg').read_bytes()
        files['skin/asuka_os/v_hint19.png'] = (pack.SRC / 'v_hint19.png').read_bytes()
        for name in additions:
            files["skin/asuka_os/" + name] = (asset_src / name).read_bytes()
        icons = [base64.b64encode(files[f"skin/asuka_os/lamp_{key}_1.png"]).decode()
                 for key in ("position", "low", "high", "fog")]
        encoded = subprocess.check_output(
            ["node", str(asset_src / "compact.cjs")],
            input=json.dumps(icons).encode()
        ).splitlines()
        assert len(encoded) == 6
        for i, data in enumerate(encoded):
            compact[f"skin/asuka_os/small{i}.png"] = base64.b64decode(data)
        for path in sorted(list(pack.SRC.glob("v39_*.png"))):
            compact["skin/asuka_os/" + path.name] = path.read_bytes()
        compact["skin/asuka_os/hud015.png"] = subprocess.check_output(["node", str(pack.SRC / "ready.cjs")])
        import runpy
        compact.update(runpy.run_path(str(pack.SRC / "menu_assets.py"))["assets"]())
        files.update(compact)
        return files

    pack.extract_asuka_only_files = with_standby

    import io, contextlib, tempfile, gzip, os
    from pathlib import Path
    original_pack = pack.pack_custom_container
    def isolated_pack(parts, dest):
        if dest != pack.QEMU_BIN:
            return original_pack(parts, dest)
        dest.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
            raw = Path(tmp) / "internal.stage"
            meta = original_pack(parts, raw)
            archive = raw.with_suffix(".gz")
            archive.write_bytes(gzip.compress(raw.read_bytes(), compresslevel=6, mtime=0))
            if hashlib.sha256(gzip.decompress(archive.read_bytes())).hexdigest() != meta["checksums"]["sha256"]:
                raise RuntimeError("sim archive mismatch")
            os.replace(archive, dest)
            meta["path"] = str(dest)
            return meta
    pack.pack_custom_container = isolated_pack
    output = io.StringIO()
    with contextlib.redirect_stdout(output):
        pack.main()
    print(output.getvalue().replace('Asuka OS 2.6', 'ASUKA-OS3-OS3919'))

    assets = read_rom((OUT / original.name).read_bytes()[128:])
    for name in additions:
        if name == "hud015.png": continue
        if assets.pop("skin/asuka_os/" + name) != (asset_src / name).read_bytes():
            raise RuntimeError(name)
    assert assets.pop('skin/asuka_os/v_cp29.jpg') == (pack.SRC / 'v_cp29.jpg').read_bytes()
    assert assets.pop('skin/asuka_os/v_hint19.png') == (pack.SRC / 'v_hint19.png').read_bytes()
    for path, data in compact.items():
        assert assets.pop(path) == data
    orig_assets = read_rom(original.read_bytes()[128:])
    orig_assets.pop('skin/asuka_os/v_hint19.png', None)
    if assets != orig_assets:
        raise RuntimeError('resource partition differs from V26')

    report = OUT / 'build_report.json'
    report.write_text(report.read_text('utf8').replace('Asuka OS 2.6', 'ASUKA-OS3-OS3919'), 'utf8')

    from offline_os3_v51 import seal
    seal()

