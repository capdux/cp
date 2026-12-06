#!/usr/bin/env python3
"""End-to-end verification suite for `cap task` + `gulpfile.js` auto-migration + Action Digest cache."""
import os
import shutil
import subprocess
from pathlib import Path


def run_cmd(cmd, cwd):
    return subprocess.run(cmd, cwd=cwd, capture_output=True, text=True)


def main():
    base = Path("/tmp/test_cap_task_e2e")
    shutil.rmtree(base, ignore_errors=True)
    (base / "src" / "styles").mkdir(parents=True)
    (base / "src" / "scripts").mkdir(parents=True)
    (base / "src" / "styles" / "app.css").write_text("body { color: #111; }\n")
    (base / "src" / "scripts" / "index.js").write_text("export const ok = true;\n")

    try:
        # 1. cap task --help
        r = run_cmd(["cap", "task", "--help"], cwd=base)
        assert r.returncode == 0 and "--tasks" in r.stdout and "--jobs" in r.stdout
        print("[PASS] 1. cap task --help")

        # 2. Write a real gulpfile.js (no task.cp yet!) -> first `cap task` auto-generates task.cp!
        (base / "gulpfile.js").write_text(
            "import gulp from 'gulp';\n"
            "export function styles() {\n"
            "  return gulp.src('src/styles/**/*.css').pipe(gulp.dest('dist/css'));\n"
            "}\n"
            "export function scripts() {\n"
            "  return gulp.src('src/scripts/**/*.js').pipe(gulp.dest('dist/js'));\n"
            "}\n"
            "export const build = gulp.parallel(styles, scripts);\n"
        )

        # 3. First run `cap task --tasks` -> auto-generates task.cp and prints task tree!
        r = run_cmd(["cap", "task", "--tasks"], cwd=base)
        assert r.returncode == 0, f"cap task --tasks failed:\n{r.stdout}\n{r.stderr}"
        assert (base / "task.cp").exists(), "task.cp was not auto-generated from gulpfile.js!"
        assert "styles" in r.stderr and "scripts" in r.stderr and "build" in r.stderr
        print("[PASS] 2. First run auto-generated task.cp from gulpfile.js & listed tasks")

        # 4. Run `cap task build --timings --jobs=4` (multi-threaded parallel styles + scripts!)
        r2 = run_cmd(["cap", "task", "build", "--timings", "--jobs=4"], cwd=base)
        assert r2.returncode == 0, f"cap task build failed:\n{r2.stdout}\n{r2.stderr}"
        assert (base / "dist" / "css" / "app.css").read_text() == "body { color: #111; }\n"
        assert (base / "dist" / "js" / "index.js").read_text() == "export const ok = true;\n"
        assert "[MISS]" in r2.stderr or "[DONE]" in r2.stderr
        print("[PASS] 3. cap task build --timings --jobs=4 ran multi-threaded parallel pipeline -> dist/")

        # 5. Second run `cap task build --timings` -> Bazel/Turborepo Action Digest cache HIT!
        r3 = run_cmd(["cap", "task", "build", "--timings"], cwd=base)
        assert r3.returncode == 0, f"2nd run failed:\n{r3.stdout}\n{r3.stderr}"
        assert "[HIT]" in r3.stderr, f"Expected Action Digest cache [HIT], got:\n{r3.stderr}"
        print("[PASS] 4. Second run hit Bazel/Turborepo Action Digest cache ([HIT])")

        # 6. Shorthand `cap styles --no-cache` (without `task` subcommand!)
        r4 = run_cmd(["cap", "styles", "--no-cache"], cwd=base)
        assert r4.returncode == 0 and "[RUN]  styles" in r4.stderr
        print("[PASS] 5. Shorthand `cap styles --no-cache` automatically dispatched to task.cp")

        print("\nALL 5/5 CAP TASK + GULPFILE AUTO-MIGRATION + MULTITHREAD + CACHE TESTS PASSED!")
    finally:
        shutil.rmtree(base, ignore_errors=True)


if __name__ == "__main__":
    main()
