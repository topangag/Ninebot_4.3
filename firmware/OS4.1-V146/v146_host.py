from pathlib import Path as P
import os, subprocess as sp, concurrent.futures as cf, json

kit = P(__file__).resolve().parent
os.chdir(kit)
src_dir = kit / "os3_v146"
out = kit / "build" / os.environ.get("V146_OUT_SUBDIR", "asuka-os3-v146-host")
out.mkdir(parents=True, exist_ok=True)

clang = P(r"C:\openfruit\toolchains\llvm\23.1.6\bin\clang.exe")
cc = [str(clang)] if clang.is_file() else ["gcc"]

def check(f):
    exe = out / ("host_" + f.stem + ".exe")
    cmd = cc + ["-std=gnu11", "-O2", "-w", f"-I{src_dir}", str(f), "-o", str(exe)]
    if cc[0] == "gcc":
        cmd.append("-lm")
    r = sp.run(cmd, capture_output=True)
    if not r.returncode:
        r = sp.run([str(exe)], cwd=kit / "fixtures" if f.stem=="v94_fx_test" else kit, capture_output=True, timeout=20)
    if r.returncode:
        msg = (r.stderr or r.stdout).decode(errors="replace")[:300]
        print(f"FAIL {f.name} rc={r.returncode}: {msg}", flush=True)
        return (f.name, False, msg)
    return (f.name, True, r.stdout.decode(errors="replace").strip()[:120])

tests = [p for p in sorted(src_dir.glob("*test.c")) if p.name != "v137_log_test.c"]
with cf.ThreadPoolExecutor(6) as pool:
    results = list(pool.map(check, tests))

passed = [n for n, ok, _ in results if ok]
failed = [(n, m) for n, ok, m in results if not ok]
(out / "v146_host.json").write_text(json.dumps({
    "version": "V146",
    "source_dir": str(src_dir),
    "build_dir": str(out),
    "passed": len(passed),
    "total": len(results),
    "failed": failed,
}, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
print(f"V146_HOST PASS {len(passed)} of {len(results)}")
assert not failed, f"Host tests failed: {failed}"
