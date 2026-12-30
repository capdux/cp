// cpc_cp/test/testMigrateFull.cp
// End-to-end executable test suite for `cpc_cp/src/migrate/mod.cp`:
//   - Unit checks: bare npm import extraction, dir/file skip filters, `verifyAndAutofixCpFile`
//   - Full E2E TS+JS project directory migration (with `js_infer`, recursive `node_modules` dep,
//     `cap:fs`/`cap_modules/` import rewriting, `cap.json` + `migrate.md`, and `--verify`)
//   - Full E2E Rust project directory migration (with `Cargo.toml`, local path crate recursion,
//     `cap:json`/`cap_modules/` import rewriting, `build.rs`/`target/` skipping, and `--verify`)
//   - Single-file TS migration
// Verified with `std.heap.DebugAllocator(.{})` for exact 0-byte memory leaks!

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { exists, mkdir, writeFileSync } from "cap:fs";
import { isFilePath, joinPaths, readFileOwned } from "../src/resolver.cp";
import {
    MigrateLang,
    MigrateOptions,
    MigrateReport,
    VerifySummary,
    sanitizePkgDirName,
    extractBareNpmImportsFromSource,
    isSourceFile,
    shouldSkipDir,
    verifyAndAutofixCpFile,
    runMigrate
} from "../src/migrate/mod.cp";

const BASE_DIR: []const u8 = "/data/dev/cp/temp/cpc_cp_mig_test";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn assertEqUsize(actual: usize, expected: usize, label: []const u8) {
    if (actual != expected) {
        std.debug.print("ASSERT EQ FAILED ({s}): expected {d}, got {d}\n", .{ label, expected, actual });
        std.process.exit(1);
    }
}

fn assertEqStr(actual: []const u8, expected: []const u8, label: []const u8) {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT STR FAILED ({s}): expected \"{s}\", got \"{s}\"\n", .{ label, expected, actual });
        std.process.exit(1);
    }
}

fn assertContains(haystack: []const u8, needle: []const u8, label: []const u8) {
    if (std.mem.indexOf(u8, haystack, needle) == null) {
        std.debug.print("ASSERT CONTAINS FAILED ({s}): missing \"{s}\"\n--- ACTUAL ---\n{s}\n", .{ label, needle, haystack });
        std.process.exit(1);
    }
}

fn ensureDir(path: []const u8) {
    if (!exists(path)) mkdir(path);
}

fn cleanupTree(path: []const u8) {
    const io = std.Io.Threaded.global_single_threaded.io();
    std.Io.Dir.deleteTree(.cwd(), io, path) catch {};
}

// ============================================================================
// 1. Unit Helpers & Verify/Autofix Tests
// ============================================================================

fn testHelpersAndAutofix(alloc: std.mem.Allocator): RaiiColError!void {
    const san = sanitizePkgDirName(alloc, "@scope/my pkg")?;
    assertEqStr(san.asSlice(), "scope__my_pkg", "sanitizePkgDirName");

    const sample_js =
        "import fs from \"node:fs\";\n" ++
        "import chalk from 'chalk';\n" ++
        "import { helper } from \"./local.mjs\";\n" ++
        "import { sub } from \"@scope/pkg/sub/path\";\n" ++
        "const ms = require(\"ms\");\n" ++
        "export { foo } from \"is-odd\";\n" ++
        "const dyn = await import(\"is-even/index.js\");\n";
    const pkgs = extractBareNpmImportsFromSource(alloc, sample_js)?;
    assertEqUsize(pkgs.count(), 6, "bare npm import count");
    assertEqStr(pkgs.get(0), "node:fs", "bare[0]");
    assertEqStr(pkgs.get(1), "chalk", "bare[1]");
    assertEqStr(pkgs.get(2), "@scope/pkg", "bare[2]");
    assertEqStr(pkgs.get(3), "ms", "bare[3]");
    assertEqStr(pkgs.get(4), "is-odd", "bare[4]");
    assertEqStr(pkgs.get(5), "is-even", "bare[5]");

    assertTrue(shouldSkipDir("node_modules", false), "skip node_modules");
    assertTrue(shouldSkipDir("target", false), "skip target");
    assertTrue(shouldSkipDir(".git", false), "skip .git");
    assertTrue(shouldSkipDir("tests", false), "skip tests when !include_tests");
    assertTrue(!shouldSkipDir("tests", true), "keep tests when include_tests");
    assertTrue(isSourceFile(MigrateLang.Ts, "src/app.ts", false), "app.ts is source");
    assertTrue(!isSourceFile(MigrateLang.Ts, "src/types.d.ts", false), "d.ts skipped");
    assertTrue(!isSourceFile(MigrateLang.Ts, "src/app.test.ts", false), "test.ts skipped");
    assertTrue(isSourceFile(MigrateLang.Rs, "src/lib.rs", false), "lib.rs is source");
    assertTrue(!isSourceFile(MigrateLang.Rs, "build.rs", false), "build.rs skipped");

    let vs = VerifySummary.init(alloc);
    vs.total_files = 5;
    vs.clean_files = 4;
    vs.auto_fixed_files = 2;
    const fmt_line = vs.formatLine(alloc)?;
    assertEqStr(fmt_line.asSlice(), "verified: 4/5 clean, 2 auto-fixed", "VerifySummary.formatLine");

    // Verify clean file
    const vdir = joinPaths(alloc, BASE_DIR, "verify_unit")?;
    ensureDir(vdir.asSlice());
    const clean_file = joinPaths(alloc, vdir.asSlice(), "clean.cp")?;
    writeFileSync(clean_file.asSlice(), "export fn add(a: i32, b: i32): i32 {\n    return a + b;\n}\n");
    const crep = verifyAndAutofixCpFile(alloc, clean_file.asSlice(), "clean.cp")?;
    assertTrue(crep.ok && crep.clean && crep.parse_ok, "clean file verifies cleanly");
    assertEqUsize(crep.initial_errors, 0, "clean initial_errors");
    assertEqUsize(crep.cp_lines, 3, "clean cp_lines");

    // Verify mechanical autofix (`var` -> `let` & `if y > 10` -> `if (y > 10)`)
    const fix_file = joinPaths(alloc, vdir.asSlice(), "fixme.cp")?;
    writeFileSync(
        fix_file.asSlice(),
        "export fn clamp(x: i32): i32 {\n    var y: i32 = x;\n    if y > 10 {\n        return 10;\n    }\n    return y;\n}\n",
    );
    const frep = verifyAndAutofixCpFile(alloc, fix_file.asSlice(), "fixme.cp")?;
    assertTrue(frep.ok, "autofix ok");
    assertTrue(frep.initial_errors >= 2, "autofix initial_errors >= 2");
    assertTrue(frep.fixes_applied >= 2, "autofix applied >= 2");
    assertTrue(frep.clean && frep.parse_ok, "autofix becomes clean");
    const fixed_disk = readFileOwned(alloc, fix_file.asSlice()).?;
    assertContains(fixed_disk.asSlice(), "let y: i32 = x;", "autofixed let");
    assertContains(fixed_disk.asSlice(), "if (y > 10)", "autofixed if parens");
}

// ============================================================================
// 2. End-to-End TypeScript + JavaScript Project Migration
// ============================================================================

fn testTsProjectE2E(alloc: std.mem.Allocator): RaiiColError!void {
    const src_dir = joinPaths(alloc, BASE_DIR, "ts_app")?;
    const out_dir = joinPaths(alloc, BASE_DIR, "ts_out")?;
    const src_sub = joinPaths(alloc, src_dir.asSlice(), "src")?;
    const nm_dir = joinPaths(alloc, src_dir.asSlice(), "node_modules")?;
    const dep_dir = joinPaths(alloc, nm_dir.asSlice(), "tiny-helper")?;
    const dep_src = joinPaths(alloc, dep_dir.asSlice(), "src")?;
    const git_dir = joinPaths(alloc, src_dir.asSlice(), ".git")?;

    ensureDir(src_dir.asSlice());
    ensureDir(src_sub.asSlice());
    ensureDir(nm_dir.asSlice());
    ensureDir(dep_dir.asSlice());
    ensureDir(dep_src.asSlice());
    ensureDir(git_dir.asSlice());

    // Local node_modules dependency for Tier 3 recursive conversion
    const dep_pkg = joinPaths(alloc, dep_dir.asSlice(), "package.json")?;
    writeFileSync(dep_pkg.asSlice(), "{\"name\": \"tiny-helper\", \"version\": \"1.2.0\"}");
    const dep_idx = joinPaths(alloc, dep_src.asSlice(), "index.ts")?;
    writeFileSync(
        dep_idx.asSlice(),
        "export function triple(n: number): number {\n  return n * 3;\n}\n",
    );

    // Main TS+JS project
    const app_pkg = joinPaths(alloc, src_dir.asSlice(), "package.json")?;
    writeFileSync(
        app_pkg.asSlice(),
        "{\"name\": \"demo-ts-app\", \"version\": \"1.0.0\", \"dependencies\": {\"tiny-helper\": \"^1.2.0\", \"chalk\": \"^5.0.0\"}, \"devDependencies\": {\"vitest\": \"^1.0.0\"}}",
    );
    const math_ts = joinPaths(alloc, src_sub.asSlice(), "math.ts")?;
    writeFileSync(
        math_ts.asSlice(),
        "import { triple } from \"tiny-helper\";\n" ++
        "import fs from \"node:fs\";\n" ++
        "export function sum(a: number, b: number): number {\n" ++
        "  return a + b;\n" ++
        "}\n",
    );
    const legacy_js = joinPaths(alloc, src_sub.asSlice(), "legacy.js")?;
    writeFileSync(
        legacy_js.asSlice(),
        "/**\n * @param {number} x\n * @returns {number}\n */\n" ++
        "exports.inc = function(x) {\n" ++
        "  return x + 1;\n" ++
        "};\n",
    );
    // Skipped files inside `.git` and `node_modules`
    const git_skip = joinPaths(alloc, git_dir.asSlice(), "skip.ts")?;
    writeFileSync(git_skip.asSlice(), "export const bad = 1;\n");

    const report = runMigrate(alloc, MigrateOptions{
        lang: MigrateLang.Ts,
        src_dir: src_dir.asSlice(),
        out_dir: out_dir.asSlice(),
        recursive_deps: true,
        max_depth: 2,
        verify: true,
        include_tests: false,
    })?;

    assertTrue(report.ok, "TS runMigrate ok");
    assertTrue(report.has_verify, "TS has_verify");
    assertEqStr(report.summary.project_name.asSlice(), "demo-ts-app", "TS project_name");
    assertEqUsize(report.summary.files.len, 2, "TS migrated 2 files (math.ts + legacy.js)");
    assertEqUsize(report.verify.total_files, 2, "TS verify total_files == 2");
    assertTrue(report.verify.clean_files >= 1, "TS verify clean_files >= 1");

    const out_math = joinPaths(alloc, out_dir.asSlice(), "src/math.cp")?;
    const out_legacy = joinPaths(alloc, out_dir.asSlice(), "src/legacy.cp")?;
    const out_dep = joinPaths(alloc, out_dir.asSlice(), "cap_modules/tiny-helper/src/index.cp")?;
    const out_capjson = joinPaths(alloc, out_dir.asSlice(), "cap.json")?;
    const out_migmd = joinPaths(alloc, out_dir.asSlice(), "migrate.md")?;
    const out_git_skip = joinPaths(alloc, out_dir.asSlice(), ".git/skip.cp")?;

    assertTrue(isFilePath(out_math.asSlice()), "src/math.cp exists");
    assertTrue(isFilePath(out_legacy.asSlice()), "src/legacy.cp exists");
    assertTrue(isFilePath(out_dep.asSlice()), "cap_modules/tiny-helper/src/index.cp exists");
    assertTrue(isFilePath(out_capjson.asSlice()), "TS cap.json exists");
    assertTrue(isFilePath(out_migmd.asSlice()), "TS migrate.md exists");
    assertTrue(!isFilePath(out_git_skip.asSlice()), ".git/skip.cp was skipped");

    const math_cp = readFileOwned(alloc, out_math.asSlice()).?;
    assertContains(math_cp.asSlice(), "cap_modules/tiny-helper/src/index.cp", "TS Tier 3 import rewritten");
    assertContains(math_cp.asSlice(), "cap:fs", "TS node:fs rewritten to cap:fs");

    const legacy_cp = readFileOwned(alloc, out_legacy.asSlice()).?;
    assertContains(legacy_cp.asSlice(), "fn inc(", "JS CJS->ESM + js_infer converted");

    const cap_json = readFileOwned(alloc, out_capjson.asSlice()).?;
    assertContains(cap_json.asSlice(), "\"demo-ts-app\"", "TS cap.json project name");
    assertContains(cap_json.asSlice(), "file:./cap_modules/tiny-helper", "TS cap.json Tier 3 dep");

    const mig_md = readFileOwned(alloc, out_migmd.asSlice()).?;
    assertContains(mig_md.asSlice(), "demo-ts-app", "TS migrate.md title");
    assertContains(mig_md.asSlice(), "tiny-helper", "TS migrate.md Tier 3 entry");

    // Single-file TS migration
    const single_out = joinPaths(alloc, BASE_DIR, "single_out/math_one.cp")?;
    const srep = runMigrate(alloc, MigrateOptions{
        lang: MigrateLang.Ts,
        src_dir: math_ts.asSlice(),
        out_dir: single_out.asSlice(),
        recursive_deps: false,
        max_depth: 1,
        verify: false,
        include_tests: false,
    })?;
    assertTrue(srep.ok, "single-file TS migrate ok");
    assertEqUsize(srep.summary.files.len, 1, "single-file count == 1");
    assertTrue(isFilePath(single_out.asSlice()), "single output .cp exists");
}

// ============================================================================
// 3. End-to-End Rust Project Migration
// ============================================================================

fn testRustProjectE2E(alloc: std.mem.Allocator): RaiiColError!void {
    const rs_root = joinPaths(alloc, BASE_DIR, "rs_ws")?;
    const app_dir = joinPaths(alloc, rs_root.asSlice(), "rs_app")?;
    const app_src = joinPaths(alloc, app_dir.asSlice(), "src")?;
    const app_target = joinPaths(alloc, app_dir.asSlice(), "target")?;
    const util_dir = joinPaths(alloc, rs_root.asSlice(), "rs_util_crate")?;
    const util_src = joinPaths(alloc, util_dir.asSlice(), "src")?;
    const out_dir = joinPaths(alloc, BASE_DIR, "rs_out")?;

    ensureDir(rs_root.asSlice());
    ensureDir(app_dir.asSlice());
    ensureDir(app_src.asSlice());
    ensureDir(app_target.asSlice());
    ensureDir(util_dir.asSlice());
    ensureDir(util_src.asSlice());

    // Local path crate dependency
    const util_cargo = joinPaths(alloc, util_dir.asSlice(), "Cargo.toml")?;
    writeFileSync(
        util_cargo.asSlice(),
        "[package]\nname = \"my-util\"\nversion = \"0.3.0\"\n",
    );
    const util_lib = joinPaths(alloc, util_src.asSlice(), "lib.rs")?;
    writeFileSync(
        util_lib.asSlice(),
        "pub fn double_val(v: i32) -> i32 {\n    return v * 2;\n}\n",
    );

    // Main Rust crate
    const app_cargo = joinPaths(alloc, app_dir.asSlice(), "Cargo.toml")?;
    writeFileSync(
        app_cargo.asSlice(),
        "[package]\nname = \"demo-rs-app\"\nversion = \"0.2.0\"\n\n" ++
        "[dependencies]\nserde = \"1.0\"\nmy-util = { path = \"../rs_util_crate\" }\n\n" ++
        "[dev-dependencies]\ncriterion = \"0.5\"\n",
    );
    const app_lib = joinPaths(alloc, app_src.asSlice(), "lib.rs")?;
    writeFileSync(
        app_lib.asSlice(),
        "use serde::Deserialize;\n" ++
        "use my_util::double_val;\n\n" ++
        "pub struct Point {\n    pub x: i32,\n    pub y: i32,\n}\n\n" ++
        "pub fn add_points(a: i32, b: i32) -> i32 {\n    return a + b;\n}\n",
    );
    // Skipped build.rs and target/gen.rs
    const build_rs = joinPaths(alloc, app_dir.asSlice(), "build.rs")?;
    writeFileSync(build_rs.asSlice(), "fn main() {}\n");
    const target_rs = joinPaths(alloc, app_target.asSlice(), "gen.rs")?;
    writeFileSync(target_rs.asSlice(), "pub fn ignored() {}\n");

    const report = runMigrate(alloc, MigrateOptions{
        lang: MigrateLang.Rs,
        src_dir: app_dir.asSlice(),
        out_dir: out_dir.asSlice(),
        recursive_deps: true,
        max_depth: 2,
        verify: true,
        include_tests: false,
    })?;

    assertTrue(report.ok, "RS runMigrate ok");
    assertTrue(report.has_verify, "RS has_verify");
    assertEqStr(report.summary.project_name.asSlice(), "demo-rs-app", "RS project_name");
    assertEqUsize(report.summary.files.len, 1, "RS migrated 1 file (src/lib.rs)");
    assertEqUsize(report.verify.total_files, 1, "RS verify total_files == 1");
    assertTrue(report.summary.files.items[0].parse_ok, "RS src/lib.cp parses cleanly");

    const out_lib = joinPaths(alloc, out_dir.asSlice(), "src/lib.cp")?;
    const out_dep = joinPaths(alloc, out_dir.asSlice(), "cap_modules/my-util/src/lib.cp")?;
    const out_capjson = joinPaths(alloc, out_dir.asSlice(), "cap.json")?;
    const out_migmd = joinPaths(alloc, out_dir.asSlice(), "migrate.md")?;
    const out_build = joinPaths(alloc, out_dir.asSlice(), "build.cp")?;
    const out_target = joinPaths(alloc, out_dir.asSlice(), "target/gen.cp")?;

    assertTrue(isFilePath(out_lib.asSlice()), "RS src/lib.cp exists");
    assertTrue(isFilePath(out_dep.asSlice()), "RS cap_modules/my-util/src/lib.cp exists");
    assertTrue(isFilePath(out_capjson.asSlice()), "RS cap.json exists");
    assertTrue(isFilePath(out_migmd.asSlice()), "RS migrate.md exists");
    assertTrue(!isFilePath(out_build.asSlice()), "RS build.rs skipped");
    assertTrue(!isFilePath(out_target.asSlice()), "RS target/ skipped");

    const lib_cp = readFileOwned(alloc, out_lib.asSlice()).?;
    assertContains(lib_cp.asSlice(), "from \"cap:json\";", "RS serde -> cap:json");
    assertContains(lib_cp.asSlice(), "cap_modules/my-util/src/index.cp", "RS Tier 3 crate import rewritten");
    assertContains(lib_cp.asSlice(), "pub struct Point {", "RS struct migrated");

    const cap_json = readFileOwned(alloc, out_capjson.asSlice()).?;
    assertContains(cap_json.asSlice(), "\"demo-rs-app\"", "RS cap.json project name");
    assertContains(cap_json.asSlice(), "file:./cap_modules/my-util", "RS cap.json Tier 3 dep");

    const mig_md = readFileOwned(alloc, out_migmd.asSlice()).?;
    assertContains(mig_md.asSlice(), "demo-rs-app", "RS migrate.md title");
    assertContains(mig_md.asSlice(), "serde", "RS migrate.md Tier 1 serde");
}

pub fn main()! {
    cleanupTree(BASE_DIR);
    ensureDir(BASE_DIR);
    defer cleanupTree(BASE_DIR);

    let gpa = std.heap.DebugAllocator(.{}){};
    const alloc = gpa.allocator();

    {
        testHelpersAndAutofix(alloc)?;
        testTsProjectE2E(alloc)?;
        testRustProjectE2E(alloc)?;
    }

    const leak_status = gpa.deinit();
    assertTrue(leak_status == .ok, "DebugAllocator detected memory leak!");
    std.debug.print("PASS testMigrateFull: all TS+JS & Rust E2E migration tests passed with 0-byte leaks!\n", .{});
}
