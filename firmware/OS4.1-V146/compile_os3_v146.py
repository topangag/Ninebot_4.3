import sys, types
sys.path.append(sys.prefix + "/Lib/site-packages")
import os
sys.path.extend(filter(None, os.environ.get("ASUKA_PYTHONPATH", "").split(os.pathsep)))
for _mod_name in ("cv2", "turbojpeg"):
    if _mod_name not in sys.modules:
        try:
            __import__(_mod_name)
        except ImportError:
            _m = types.ModuleType(_mod_name)
            _m.__getattr__ = lambda _n: object
            sys.modules[_mod_name] = _m
import os, re, json, hashlib, subprocess, pathlib, struct, datetime, runpy

kit_dir = pathlib.Path(__file__).resolve().parent
out_subdir = os.environ.get("V146_OUT_SUBDIR", "asuka-os3-v146")
bonus_mode = int(os.environ.get("V139_DECOR_BONUS_MODE", "4"))
p2_opt = int(os.environ.get("V139_P2_OPT", "0"))
log_path = kit_dir / f"{out_subdir}_build.log"

llvm_bin = pathlib.Path(r"C:\openfruit\toolchains\llvm\23.1.6\bin")
clang = llvm_bin / "clang.exe"
lld = llvm_bin / "ld.lld.exe"
objcopy = llvm_bin / "llvm-objcopy.exe"
objdump = llvm_bin / "llvm-objdump.exe"
nm = llvm_bin / "llvm-nm.exe"
size_tool = llvm_bin / "llvm-size.exe"
libgcc = pathlib.Path.home() / pathlib.Path(r".platformio\packages\toolchain-riscv32-esp\lib\gcc\riscv32-esp-elf\14.2.0\rv32imac_zicsr_zifencei\ilp32\libgcc.a")

DEAD_TEXT_BASE = 0x40074900
DEAD_TEXT_END  = 0x4009DF80
DEAD_TEXT_MAX  = DEAD_TEXT_END - DEAD_TEXT_BASE  # 0x29680 (169,600 B)
DEAD_BSS_BASE  = 0x40428A20
DEAD_BSS_END   = 0x40429A20
DEAD_BSS_MAX   = DEAD_BSS_END - DEAD_BSS_BASE    # 0x1000 (4,096 B)

CALL_40074900 = bytes.fromhex("b7500740e7800090")

TFT_POOL_PATCHES = [
    (0x050EE4, "tft_pool_init",        bytes.fromhex("e78020b1"), bytes.fromhex("13000000")),
    (0x051334, "tft_pool_stat_used",   bytes.fromhex("e7808077"), bytes.fromhex("13050000")),
    (0x05133E, "tft_pool_stat_free",   bytes.fromhex("e780c078"), bytes.fromhex("13050000")),
    (0x051348, "tft_pool_stat_peak",   bytes.fromhex("e780007a"), bytes.fromhex("13050000")),
]

def log(msg):
    with open(log_path, "a", encoding="utf-8") as lf:
        lf.write(msg + "\n")

log_path.write_text(
    f"START {datetime.datetime.now().isoformat()} out_subdir={out_subdir} V139_DECOR_BONUS_MODE={bonus_mode} V139_P2_OPT={p2_opt}\n",
    encoding="utf-8",
)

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

    build_metrics = {}

    def verify_patched_disasm(fw_path, build_dir, mr_alloc_pc, mr_release_pc, lv_vsync_pc):
        elf_tmp = build_dir / "verify_patch.elf"
        run_cmd([
            objcopy, "-I", "binary", "-O", "elf32-littleriscv",
            "--change-section-address", ".data=0x40000000",
            "--set-section-flags", ".data=alloc,load,code",
            fw_path, elf_tmp,
        ])
        checks = [
            (0x40050EE4, 0x40050EE8, ["nop"]),
            (0x40050F92, 0x40050F9A, ["lui\tra, 0x40075", "jalr\t-0x700(ra)"]),
            (0x40051278, 0x40051282, ["li\ta0, 0x1", "lui\tra, 0x40075", "jalr\t-0x700(ra)"]),
            (0x400512E0, 0x400512E8, ["lui\tra, 0x40075", "jalr\t-0x700(ra)"]),
            (0x40051334, 0x40051338, ["li\ta0, 0x0"]),
            (0x4005133E, 0x40051342, ["li\ta0, 0x0"]),
            (0x40051348, 0x4005134C, ["li\ta0, 0x0"]),
            (0x401E2798, 0x401E279C, ["lui\ta1, 0x40660"]),
            (0x401AC26A, 0x401AC274, ["lui\tra,", "jalr\t", "mv\ts0, a1"]),
            (0x401ABB4A, 0x401ABB54, ["mv\ta0, s0", "lui\tra,", "jalr\t"]),
            (0x401AC99E, 0x401AC9AC, ["lw\ta0, 0x0(s0)", "addi\ta2, sp, 0x1c", "lui\tra,", "jalr\t", "j\t0x401ac900"]),
        ]
        for start, stop, needles in checks:
            out = run_cmd([
                objdump, "-d", "--mattr=+c,+m,+a",
                f"--start-address={hex(start)}", f"--stop-address={hex(stop)}",
                elf_tmp,
            ])
            log(f"DISASM {hex(start)}:\n{out}")
            for needle in needles:
                if needle not in out:
                    raise RuntimeError(f"Disassembly check failed at {hex(start)}: missing {needle!r}\n{out}")
        fw_bytes = fw_path.read_bytes()
        for off, shift, expected_pc, name in [
            (0x1AC26A, 0, mr_alloc_pc, "mr_alloc"),
            (0x1ABB4A, 2, mr_release_pc, "mr_release"),
            (0x1AC9A2, 0, lv_vsync_pc, "asuka_lv_pan_vsync"),
        ]:
            lui, jalr = struct.unpack_from("<II", fw_bytes, off + shift)
            assert (lui & 0xFFF) == 0x0B7 and (jalr & 0xFFFFF) == 0x80E7
            imm = struct.unpack("<i", struct.pack("<I", jalr))[0] >> 20
            target = (lui & ~0xFFF) + imm
            if target != expected_pc:
                raise RuntimeError(f"{name} target mismatch: {hex(target)} != {hex(expected_pc)}")
        elf_tmp.unlink(missing_ok=True)

    def compile_v146_with_clang(unpacked_dir, build_dir, src_path):
        build_dir.mkdir(parents=True, exist_ok=True)
        obj_path = build_dir / "asuka_os_frontend.o"
        c_res = subprocess.run([
            str(clang), "--target=riscv32-unknown-elf", "-march=rv32imac", "-mabi=ilp32", "-Oz",
            "-mllvm", "-enable-gvn-memdep=false", "-mllvm", "-riscv-enable-machine-combiner=true",
            "-mllvm", "-enable-gvn-hoist=true", "-mllvm", "-enable-gvn-sink", "-fno-jump-tables",
            "-mllvm", "-global-merge-on-const", "-mllvm", "-global-merge-max-offset=4095",
            "-mllvm", "-ir-outliner", "-mllvm", "-enable-misched=false", "-mllvm", "-enable-shrink-wrap=false",
            "-mrelax", "-msave-restore", "-fomit-frame-pointer", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
            "-fmerge-all-constants", "-mllvm", "-enable-machine-outliner=always",
            "-mllvm", "-machine-outliner-reruns=6", "-mllvm", "-inline-threshold=-20",
            "-Wall", "-Wextra", "-ffreestanding", "-fno-builtin", "-fno-common",
            "-fdata-sections", "-ffunction-sections", f"-I{base.SDK}",
            "-DV140_DIAG=1","-DV140_STATUS=1","-DV140_HOME=1","-DV140_PACE=0",
            f"-DV139_DECOR_BONUS_MODE={bonus_mode}u",
            f"-DV139_P2_OPT={p2_opt}u",
            "-c", str(src_path), "-o", str(obj_path),
        ], capture_output=True, text=True)
        if c_res.stderr.strip():
            log(f"CLANG WARNINGS ({src_path.name}):\n{c_res.stderr.strip()}")
        if c_res.returncode != 0:
            raise RuntimeError(f"clang failed ({c_res.returncode}):\n{c_res.stdout}\n{c_res.stderr}")

        mod_elf = build_dir / "custom_module.elf"
        mod_bin = build_dir / "custom_module.bin"
        mod_map = build_dir / "custom_module.map"
        link_cmd = [
            lld, "-u", "mr_alloc", "-u", "mr_release", "-u", "asuka_lv_pan_vsync",
            "--relax", "--gc-sections", "--icf=all",
            f"-Map={mod_map}", f"-T{base.SDK / 'linker_v131.ld'}",
            obj_path, libgcc, "-o", mod_elf,
        ]
        run_cmd(link_cmd)
        run_cmd([objcopy, "-O", "binary", mod_elf, mod_bin])

        nm_out = run_cmd([nm, "-n", mod_elf])
        size_out = run_cmd([size_tool, mod_elf])
        syms = {}
        for line in nm_out.splitlines():
            parts = line.split()
            if len(parts) >= 3:
                syms[parts[2]] = int(parts[0], 16)

        if syms.get("custom_lvgl_hook") != DEAD_TEXT_BASE:
            raise RuntimeError(f"custom_lvgl_hook must be at {hex(DEAD_TEXT_BASE)}, got {hex(syms.get('custom_lvgl_hook', 0))}")
        data_end = syms.get("_custom_data_end", 0)
        bss_start = syms.get("_custom_bss_start", 0)
        bss_end = syms.get("_custom_bss_end", 0)
        mr_alloc_pc = syms.get("mr_alloc", 0)
        mr_release_pc = syms.get("mr_release", 0)
        lv_vsync_pc = syms.get("asuka_lv_pan_vsync", 0)
        if not (DEAD_TEXT_BASE < mr_alloc_pc < data_end <= DEAD_TEXT_END):
            raise RuntimeError(f"mr_alloc out of DEAD_TEXT: {hex(mr_alloc_pc)} (data_end={hex(data_end)})")
        if not (DEAD_TEXT_BASE < mr_release_pc < data_end <= DEAD_TEXT_END):
            raise RuntimeError(f"mr_release out of DEAD_TEXT: {hex(mr_release_pc)} (data_end={hex(data_end)})")
        if not (DEAD_TEXT_BASE < lv_vsync_pc < data_end <= DEAD_TEXT_END):
            raise RuntimeError(f"asuka_lv_pan_vsync out of DEAD_TEXT: {hex(lv_vsync_pc)} (data_end={hex(data_end)})")
        if not (DEAD_BSS_BASE <= bss_start <= bss_end <= DEAD_BSS_END):
            raise RuntimeError(f".bss out of DEAD_BSS: {hex(bss_start)}..{hex(bss_end)}")

        payload = bytearray(mod_bin.read_bytes())
        if len(payload) % 4 != 0:
            payload.extend(bytes(4 - (len(payload) % 4)))
        if len(payload) > DEAD_TEXT_MAX:
            raise RuntimeError(f"Custom payload too large ({len(payload)} > {DEAD_TEXT_MAX})")

        stock_bytes = (unpacked_dir / "tft_main" / "firmware_rv32.bin").read_bytes()
        fw = bytearray(stock_bytes)
        if len(fw) != base.ORIGINAL_FW_SIZE:
            raise RuntimeError(f"Unexpected base firmware_rv32.bin size: {len(fw):#x}")

        if bytes(fw[0x48:0x54]) != base.EXPECT_START_0048:
            raise RuntimeError("Stock _start verification failed at 0x40000048")
        if bytes(fw[0x1E2798:0x1E279C]) != base.EXPECT_HEAP_1E2798:
            raise RuntimeError("Hook check failed at 0x401E2798")
        fw[0x1E2798:0x1E279C] = base.PATCH_HEAP_1E2798
        if bytes(fw[0x512E0:0x512E8]) != base.EXPECT_LVGL_512E0:
            raise RuntimeError("Hook check failed at 0x400512E0")
        fw[0x512E0:0x512E8] = CALL_40074900

        expect_sleep = bytes.fromhex("294597f01100e7804086")
        patch_sleep = bytes.fromhex("0545") + CALL_40074900
        if bytes(fw[0x51278:0x51282]) != expect_sleep:
            raise RuntimeError("Hook check failed at 0x40051278 (rt_thread_mdelay(10))")
        fw[0x51278:0x51282] = patch_sleep

        bypass_report = {}
        for off, name, expect, repl in base.STOCK_UI_BYPASS_PATCHES:
            actual = bytes(fw[off : off + len(expect)])
            if actual != expect:
                raise RuntimeError(f"Stock-UI bypass check failed at {hex(0x40000000 + off)} ({name})")
            new_repl = CALL_40074900 if off == 0x50F92 else repl
            fw[off : off + len(new_repl)] = new_repl
            bypass_report[name] = f"{hex(0x40000000 + off)}: {expect.hex()} -> {new_repl.hex()}"

        for off, name, expect, repl in TFT_POOL_PATCHES:
            actual = bytes(fw[off : off + len(expect)])
            if actual != expect:
                raise RuntimeError(f"tft_pool patch check failed at {hex(0x40000000 + off)} ({name})")
            fw[off : off + len(repl)] = repl
            bypass_report[name] = f"{hex(0x40000000 + off)}: {expect.hex()} -> {repl.hex()}"

        def call_sym(pc, name):
            assert DEAD_TEXT_BASE < pc < DEAD_TEXT_END
            log(f"{name}={pc:#x}")
            return struct.pack("<II", ((pc + 2048) & 0xFFFFF000) | 0xB7, ((pc & 4095) << 20) | 0x80E7)

        for off, expect, patch, name in [
            (0x1AC26A, "1304f5012285ef2039ef", call_sym(mr_alloc_pc, "mr_alloc") + bytes.fromhex("2e84"), "mr_alloc_hook"),
            (0x1ABB4A, "0945ef60b34023200400", bytes.fromhex("2285") + call_sym(mr_release_pc, "mr_release"), "mr_release_hook"),
            (0x1AC9A2, "93053964ef30422c", call_sym(lv_vsync_pc, "asuka_lv_pan_vsync"), "lv_vsync_hook"),
        ]:
            nbytes = len(bytes.fromhex(expect))
            if bytes(fw[off : off + nbytes]) != bytes.fromhex(expect):
                raise RuntimeError(f"Hook check failed at {hex(0x40000000 + off)} ({name})")
            fw[off : off + nbytes] = patch
            bypass_report[name] = f"{hex(0x40000000 + off)}: {expect} -> {patch.hex()}"

        fw_off = DEAD_TEXT_BASE - 0x40000000
        fw[fw_off : fw_off + len(payload)] = payload
        if len(fw) != base.ORIGINAL_FW_SIZE:
            raise RuntimeError(f"Patched firmware size drift: {len(fw)} != {base.ORIGINAL_FW_SIZE}")

        if bytes(fw[0x48:0x54]) != stock_bytes[0x48:0x54]:
            raise RuntimeError("Stock _start modified unexpectedly")
        if bytes(fw[0x6B952:0x74826]) != stock_bytes[0x6B952:0x74826]:
            raise RuntimeError("load_fonts + error stubs boundary violated!")
        if bytes(fw[0x9DF80:0x9E000]) != stock_bytes[0x9DF80:0x9E000]:
            raise RuntimeError("audio stubs boundary violated!")
        if bytes(fw[0x1E26DE:0x1E2798]) != stock_bytes[0x1E26DE:0x1E2798]:
            raise RuntimeError("global aicos_malloc/aicos_free violated!")

        out_fw = build_dir / "custom_firmware_rv32.bin"
        out_fw.write_bytes(fw)
        verify_patched_disasm(out_fw, build_dir, mr_alloc_pc, mr_release_pc, lv_vsync_pc)

        text_rem = DEAD_TEXT_MAX - len(payload)
        bss_used = bss_end - bss_start
        bss_rem = DEAD_BSS_MAX - bss_used
        build_metrics[build_dir.name] = dict(
            dead_text_capacity_bytes=DEAD_TEXT_MAX,
            dead_text_used_bytes=len(payload),
            dead_text_remaining_bytes=text_rem,
            dead_bss_capacity_bytes=DEAD_BSS_MAX,
            dead_bss_used_bytes=bss_used,
            dead_bss_remaining_bytes=bss_rem,
        )
        log(f"COMPILED {src_path.name}: module_bytes={len(payload)} dead_text_rem={text_rem} bss_used={bss_used} bss_rem={bss_rem}\n{size_out}")
        return out_fw, {
            "gcc_version": ver,
            "custom_module_bytes": len(payload),
            "dead_text_remaining_bytes": text_rem,
            "dead_bss_used_bytes": bss_used,
            "dead_bss_remaining_bytes": bss_rem,
            "size_summary": size_out,
            "stock_ui_bypasses": bypass_report,
            "custom_firmware_size": len(fw),
            "custom_firmware_sha256": hashlib.sha256(fw).hexdigest(),
        }

    assert bonus_mode == 4 and p2_opt == 0 and out_subdir == "asuka-os3-v146"
    base.compile_clean_slate_firmware = compile_v146_with_clang
    os.chdir(str(kit_dir))
    runpy.run_path(str(kit_dir / "build_os3_v146.py"), run_name="__main__")

    out = kit_dir / "build" / out_subdir
    rep_path = out / "build_report.json"
    rep = json.loads(rep_path.read_text("utf8"))
    rep["name"] = rep["name"].replace("Asuka OS 2.6 Safe-Slot", f"Asuka OS4.1 V146 Safe-Slot (mode={bonus_mode}, p2={p2_opt})")
    rep["v146_config"] = {
        "out_subdir": out_subdir,
        "V139_DECOR_BONUS_MODE": bonus_mode,
        "V139_P2_OPT": p2_opt,
        "HD_COVER": 1,
        "SLIDE_320K_FIX": 1,
        "MEM_EXPAND_BG_RTP_FIX": 1,
        "CMA_THRASH_FIX": 1,
    }
    rep["v146_config"].update(IRQ_GATE=1, DIAG=1, STATUS=1, HOME=1, PACE=0)
    headroom = []
    bss_headroom = []
    for key, bdir in [("safe_slot_candidate", "fw_real"), ("qemu_build", "fw_qemu")]:
        m = build_metrics[bdir]
        rep[key]["module_bytes"] = m["dead_text_used_bytes"]
        rep[key]["remaining_bytes"] = m["dead_text_remaining_bytes"]
        rep[key]["dead_text_capacity_bytes"] = m["dead_text_capacity_bytes"]
        rep[key]["dead_bss_used_bytes"] = m["dead_bss_used_bytes"]
        rep[key]["dead_bss_remaining_bytes"] = m["dead_bss_remaining_bytes"]
        rep[key]["dead_bss_capacity_bytes"] = m["dead_bss_capacity_bytes"]
        headroom.append(m["dead_text_remaining_bytes"])
        bss_headroom.append(m["dead_bss_remaining_bytes"])
    rep_path.write_text(json.dumps(rep, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    log(f"headroom={headroom} bss_headroom={bss_headroom}")
    if len(headroom) != 2 or min(headroom) < 28672:
        raise RuntimeError(f"ASUKA-OS4-OS41-V146 DEAD_TEXT budget failed (<28 KiB): {headroom}")
    if len(bss_headroom) != 2 or min(bss_headroom) < 1024:
        raise RuntimeError(f"ASUKA-OS4-OS41-V146 DEAD_BSS budget failed (<1 KiB): {bss_headroom}")
    log("BUILD_SUCCESS")
    print("BUILD_SUCCESS", out_subdir, f"mode={bonus_mode} p2={p2_opt}", "dead_text_headroom=", headroom, "dead_bss_headroom=", bss_headroom)
except Exception as e:
    import traceback
    log("ERROR:\n" + traceback.format_exc())
    print("BUILD_ERROR:", e)
    sys.exit(1)
