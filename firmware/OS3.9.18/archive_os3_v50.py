import hashlib, json, os, shutil, subprocess, sys
from pathlib import Path

root = Path(r"C:\Users\张铭宇\Desktop\Code\carplay")
kit = root / r"runtime\ninebot-field-logs\n3-ota-20261216\tft-1945\firmware_kit"
candidates = [
    kit.parent / "asuka-os3-v50",
    kit / "asuka-os3-v50",
    kit / "out" / "asuka-os3-v50",
]
out = next((p for p in candidates if (p / "Asuka-OS3-OS3918-SAFE-SLOT.bin").is_file()), None)
if out is None:
    for p in (kit.parent).rglob("Asuka-OS3-OS3918-SAFE-SLOT.bin"):
        out = p.parent
        break
assert out is not None, "Asuka-OS3-OS3918-SAFE-SLOT.bin not found"

bin_path = out / "Asuka-OS3-OS3918-SAFE-SLOT.bin"
sha = hashlib.sha256(bin_path.read_bytes()).hexdigest()
size = bin_path.stat().st_size

arch = root / r"local-versions\firmware\asuka-os3\OS3.9.18"
arch.mkdir(parents=True, exist_ok=True)
shutil.copy2(bin_path, arch / bin_path.name)
shutil.copy2(out / "build_report.json", arch / "build_report.json")
sim = out / "simulator" / "Asuka-OS3-OS3918-QEMU.sim"
if sim.is_file():
    (arch / "simulator").mkdir(exist_ok=True)
    shutil.copy2(sim, arch / "simulator" / sim.name)

# Run all 6 C host unit tests cleanly
clang = r"C:\openfruit\toolchains\llvm\23.1.6\bin\clang.exe"
src = kit / "os3_v50"
sdk = kit / "sdk"
tmp = kit / "build" / "asuka-os3-v50" / "host_tests"
tmp.mkdir(parents=True, exist_ok=True)
tests = [
    "os3_hw_test",
    "os39_router_test",
    "os38_owner_test",
    "projection_guard_test",
    "os34_stage1_test",
    "os39_meta_test",
]
results = []
for t in tests:
    exe = tmp / f"{t}.exe"
    subprocess.run([clang, "-O2", "-Wall", "-Wextra", f"-I{src}", f"-I{sdk}", str(src / f"{t}.c"), "-o", str(exe)], check=True)
    r = subprocess.run([str(exe)], capture_output=True, text=True, check=True)
    results.append(f"PASS {t}: {r.stdout.strip()}")

summary = {
    "bin_path": str(arch / bin_path.name),
    "size_bytes": size,
    "sha256": sha,
    "tests": results,
}
(kit / "os3_v50_archive.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
print("ARCHIVE_OK", size, sha)
for line in results:
    print(line)
