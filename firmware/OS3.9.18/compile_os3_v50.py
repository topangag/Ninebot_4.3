import sys, types
sys.path.append(sys.prefix+"/Lib/site-packages")
sys.path.append(r"C:\Users\张铭宇\Desktop\Code\carplay\.venv-sandbox\Lib\site-packages")
for _mod_name in ("cv2", "turbojpeg"):
    if _mod_name not in sys.modules:
        try:
            __import__(_mod_name)
        except ImportError:
            _m = types.ModuleType(_mod_name)
            _m.__getattr__ = lambda _n: object
            sys.modules[_mod_name] = _m
import os, re, subprocess, pathlib, struct, datetime, runpy

kit_dir = pathlib.Path(__file__).resolve().parent
log_path = kit_dir / "os3_v50_build.log"
llvm_bin = pathlib.Path(r"C:\openfruit\toolchains\llvm\23.1.6\bin")
clang = llvm_bin / "clang.exe"
lld = llvm_bin / "ld.lld.exe"
objcopy = llvm_bin / "llvm-objcopy.exe"
nm = llvm_bin / "llvm-nm.exe"
size_tool = llvm_bin / "llvm-size.exe"
libgcc = pathlib.Path(r"C:\Users\张铭宇\.platformio\packages\toolchain-riscv32-esp\lib\gcc\riscv32-esp-elf\14.2.0\rv32imac_zicsr_zifencei\ilp32\libgcc.a")

def log(msg):
    with open(log_path, "a", encoding="utf-8") as lf:
        lf.write(msg + "\n")

log_path.write_text(f"START {datetime.datetime.now().isoformat()}\n", encoding="utf-8")

def run_cmd(cmd, cwd=None):
    res = subprocess.run([str(c) for c in cmd], cwd=cwd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"Command failed ({res.returncode}): {cmd}\nSTDOUT:\n{res.stdout}\nSTDERR:\n{res.stderr}")
    return res.stdout.strip()

try:
    ver = run_cmd([clang, "--version"]).splitlines()[0]
    log(f"clang_ver={ver}")
    log(f"libgcc={libgcc} exists={libgcc.is_file()}")

    sys.path.insert(0, str(kit_dir))
    import build_asuka_os as base

    def compile_with_clang(unpacked_dir, build_dir, src_path):
        build_dir.mkdir(parents=True, exist_ok=True)
        reloc_obj = build_dir / "boot_reloc.o"
        reloc_elf = build_dir / "boot_reloc.elf"
        reloc_bin = build_dir / "boot_reloc.bin"
        run_cmd([clang, "--target=riscv32-unknown-elf", "-march=rv32i_zifencei", "-mabi=ilp32", "-c", base.SDK / "boot_reloc.S", "-o", reloc_obj])
        run_cmd([lld, "-Ttext=0x4036CD00", reloc_obj, "-o", reloc_elf])
        run_cmd([objcopy, "-O", "binary", reloc_elf, reloc_bin])
        stub = bytearray(reloc_bin.read_bytes())
        if len(stub) != base.STUB_SIZE or struct.unpack_from("<I", stub, base.STUB_MAGIC_OFF)[0] != base.STUB_MAGIC:
            raise RuntimeError(f"Unexpected boot_reloc.bin layout: len={len(stub):#x}")

        obj_path = build_dir / "asuka_os_frontend.o"
        c_res = subprocess.run([
            str(clang), "--target=riscv32-unknown-elf", "-march=rv32imac", "-mabi=ilp32", "-Oz",
            "-mrelax", "-msave-restore", "-fomit-frame-pointer", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
            "-fmerge-all-constants", "-mllvm", "-enable-machine-outliner=always",
            "-Wall", "-Wextra", "-ffreestanding", "-fno-builtin", "-fno-common",
            "-fdata-sections", "-ffunction-sections", f"-I{base.SDK}",
            "-c", str(src_path), "-o", str(obj_path),
        ], capture_output=True, text=True)
        if c_res.stderr.strip():
            log(f"CLANG WARNINGS ({src_path.name}):\n{c_res.stderr.strip()}")
        if c_res.returncode != 0:
            raise RuntimeError(f"clang failed ({c_res.returncode}):\n{c_res.stdout}\n{c_res.stderr}")

        mod_elf = build_dir / "custom_module.elf"
        mod_bin = build_dir / "custom_module.bin"
        mod_map = build_dir / "custom_module.map"
        link_cmd = [lld, "--relax", "--gc-sections", "--icf=all", f"-Map={mod_map}", f"-T{base.SDK / 'linker.ld'}", obj_path, libgcc, "-o", mod_elf]
        run_cmd(link_cmd)
        run_cmd([objcopy, "-O", "binary", mod_elf, mod_bin])

        nm_out = run_cmd([nm, "-n", mod_elf])
        size_out = run_cmd([size_tool, mod_elf])
        if "40660000 T custom_lvgl_hook" not in nm_out:
            raise RuntimeError(f"Entry point custom_lvgl_hook must be at 0x40660000!\n{nm_out}")

        payload = bytearray(mod_bin.read_bytes())
        if len(payload) % 4 != 0:
            payload.extend(bytes(4 - (len(payload) % 4)))
        if len(payload) > base.CUSTOM_MAX_BYTES:
            raise RuntimeError(f"Custom payload too large ({len(payload)} > {base.CUSTOM_MAX_BYTES})")
        struct.pack_into("<I", stub, base.STUB_PAYLOAD_SIZE_OFF, len(payload))

        fw = bytearray((unpacked_dir / "tft_main" / "firmware_rv32.bin").read_bytes())
        if len(fw) != base.ORIGINAL_FW_SIZE:
            raise RuntimeError(f"Unexpected base firmware_rv32.bin size: {len(fw):#x}")
        if bytes(fw[0x48:0x54]) != base.EXPECT_START_0048:
            raise RuntimeError("Hook check failed at 0x40000048")
        if bytes(fw[0x1E2798:0x1E279C]) != base.EXPECT_HEAP_1E2798:
            raise RuntimeError("Hook check failed at 0x401E2798")
        if bytes(fw[0x512E0:0x512E8]) != base.EXPECT_LVGL_512E0:
            raise RuntimeError("Hook check failed at 0x400512E0")

        fw[0x48:0x54] = base.PATCH_START_0048
        fw[0x1E2798:0x1E279C] = base.PATCH_HEAP_1E2798
        fw[0x512E0:0x512E8] = base.PATCH_LVGL_512E0

        bypass_report = {}
        for off, name, expect, repl in base.STOCK_UI_BYPASS_PATCHES:
            actual = bytes(fw[off : off + len(expect)])
            if actual != expect:
                raise RuntimeError(f"Stock-UI bypass check failed at {hex(0x40000000 + off)} ({name})")
            fw[off : off + len(repl)] = repl
            bypass_report[name] = f"{hex(0x40000000 + off)}: {expect.hex()} -> {repl.hex()}"

        fw.extend(bytes(base.APPEND_OFFSET - len(fw)))
        fw.extend(stub)
        fw.extend(payload)

        out_fw = build_dir / "custom_firmware_rv32.bin"
        out_fw.write_bytes(fw)
        import hashlib as _hl
        log(f"COMPILED {src_path.name}: module_bytes={len(payload)} size=\n{size_out}")
        return out_fw, {
            "gcc_version": ver,
            "custom_module_bytes": len(payload),
            "size_summary": size_out,
            "stock_ui_bypasses": bypass_report,
            "custom_firmware_size": len(fw),
            "custom_firmware_sha256": _hl.sha256(fw).hexdigest(),
        }

    base.compile_clean_slate_firmware = compile_with_clang
    os.chdir(str(kit_dir))
    runpy.run_path(str(kit_dir / "build_os3_v50.py"), run_name="__main__")
    out = kit_dir / "build/asuka-os3-v47"
    report_text = (out / "build_report.json").read_text("utf8")
    headroom = [int(x) for x in re.findall(r'"remaining_bytes":\s*(\d+)', report_text)]
    log(f"headroom={headroom}")
    if len(headroom) != 2 or headroom[0] < 1000:
        raise RuntimeError(f"ASUKA-OS3-OS3916 RAM budget failed: {headroom}")
    log("BUILD_SUCCESS")
    print("BUILD_SUCCESS headroom=", headroom)
except Exception as e:
    import traceback
    log("ERROR:\n" + traceback.format_exc())
    print("BUILD_ERROR:", e)
    sys.exit(1)

