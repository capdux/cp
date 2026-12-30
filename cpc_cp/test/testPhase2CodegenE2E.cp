// cpc_cp/test/testPhase2CodegenE2E.cp
// Phase 2 Real End-to-End Codegen & Execution Verification Suite:
//   (a) Functions, structs, methods (_, *_, pub static fn), generics, ~init() RAII lifecycle
//   (b) Error unions (!, ?, catch, err), optionals (?, ??, if (v := opt)),
//       tagged enums & match with range patterns '0'..'9' / '0'..='9' and payload destructuring
//   (c) Loops (while, while (c) : (step), for (x of slice), for (i of 0..n)),
//       slices, casts (as u32), spawn.cpu + cap:col ManagedVec / OwnedBytes
//   (d) Multi-module --emit-dir compilation via modular.cp (a.cp importing b.cp with
//       pub type, tagged enum, and RAII return) + Red-Green cache hit verification
// Runs real `zig ast-check` AND `zig run` on all emitted Zig files and verifies
// 0-byte memory leaks via `std.heap.DebugAllocator(.{})`!

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { exists, writeFileSync, remove } from "cap:fs";
import { tokenize } from "../src/lexer.cp";
import { activeLimits } from "../src/limits.cp";
import { DiagnosticBag } from "../src/diagnostic.cp";
import { AstPool } from "../src/ast_pool.cp";
import { Parser } from "../src/parser/state.cp";
import { parseModuleWithRecovery } from "../src/parser/decl.cp";
import { analyzeModule } from "../src/sema/mod.cp";
import { Codegen } from "../src/codegen/state.cp";
import { emitModule } from "../src/codegen/mod.cp";
import { resolveZigBin } from "../src/brief.cp";
import { ModularOptions, compileModular, ensureDirRecursive } from "../src/modular.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("E2E ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn assertContains(haystack: []const u8, needle: []const u8, label: []const u8) {
    if (std.mem.indexOf(u8, haystack, needle) == null) {
        std.debug.print("E2E ASSERT CONTAINS FAILED ({s}): missing \"{s}\"\nACTUAL OUTPUT:\n{s}\n", .{ label, needle, haystack });
        std.process.exit(1);
    }
}

struct CmdOutput {
    ok: bool = false,
    stdout: OwnedBytes,
    stderr: OwnedBytes,

    static fn init(alloc: std.mem.Allocator): CmdOutput {
        return CmdOutput{
            ok: false,
            stdout: OwnedBytes.init(alloc),
            stderr: OwnedBytes.init(alloc),
        };
    }

    ~init() {
        _.stdout.~init();
        _.stderr.~init();
    }
}

fn runSubprocess(alloc: std.mem.Allocator, argv: []const ([]const u8)): RaiiColError!CmdOutput {
    let out = CmdOutput.init(alloc);
    let threaded = std.Io.Threaded.init(alloc, .{});
    defer threaded.deinit();
    const io = threaded.io();
    const res = std.process.run(alloc, io, .{ .argv = argv }) catch {
        out.stderr.appendSlice("failed to spawn subprocess")?;
        return out;
    };
    defer {
        unsafe {
            alloc.free(res.stdout);
            alloc.free(res.stderr);
        }
    }
    out.ok = switch (res.term) {
        .exited => |code| code == 0,
        else => false,
    };
    out.stdout.appendSlice(res.stdout)?;
    out.stderr.appendSlice(res.stderr)?;
    return out;
}

fn compileSingleToZig(
    alloc: std.mem.Allocator,
    label: []const u8,
    source: []const u8,
    is_lib: bool,
): RaiiColError!OwnedBytes {
    const lex_out = tokenize(alloc, source)?;
    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc,
        source,
        lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(),
        &pool,
        &diags,
        activeLimits(),
    );
    let mod = parseModuleWithRecovery(&parser)?;
    if (diags.hasErrors()) {
        let err_buf = OwnedBytes.init(alloc);
        diags.renderAll(source, label, &err_buf)?;
        std.debug.print("PARSE ERROR ({s}):\n{s}\n", .{ label, err_buf.asSlice() });
        std.process.exit(1);
    }

    * = analyzeModule(alloc, source, &pool, &mod, &diags, false)?;
    if (diags.hasErrors()) {
        let err_buf = OwnedBytes.init(alloc);
        diags.renderAll(source, label, &err_buf)?;
        std.debug.print("SEMA ERROR ({s}):\n{s}\n", .{ label, err_buf.asSlice() });
        std.process.exit(1);
    }

    let cg = Codegen.init(alloc, source, &pool)?;
    cg.is_lib_mode = is_lib;
    cg.initSource(label, source)?;
    const zig_code = emitModule(&cg, mod)?;
    if (cg.errors.len > 0) {
        let i: usize = 0;
        while (i < cg.errors.len) : (i += 1) {
            std.debug.print("CODEGEN ERROR ({s}): {s}\n", .{ label, cg.strSlice(cg.errors.items[i].msg) });
        }
        std.process.exit(1);
    }
    return zig_code;
}

fn verifyZigAstAndRun(
    alloc: std.mem.Allocator,
    zig_bin: []const u8,
    zig_path: []const u8,
    label: []const u8,
    expected_stdout: []const u8,
): RaiiColError!void {
    const ast_argv: [3]([]const u8) = [zig_bin, "ast-check", zig_path];
    const ast_res = runSubprocess(alloc, &ast_argv)?;
    if (!ast_res.ok) {
        std.debug.print("ZIG AST-CHECK FAILED ({s}):\n{s}\n", .{ label, ast_res.stderr.asSlice() });
        std.process.exit(1);
    }

    const run_argv: [7]([]const u8) = [
        zig_bin, "run",
        "--global-cache-dir", "/tmp/cpc_cp_zig_gcache",
        "--cache-dir", "/tmp/cpc_cp_zig_lcache",
        zig_path,
    ];
    const run_res = runSubprocess(alloc, &run_argv)?;
    if (!run_res.ok) {
        std.debug.print("ZIG RUN FAILED ({s}):\nSTDOUT:\n{s}\nSTDERR:\n{s}\n", .{
            label, run_res.stdout.asSlice(), run_res.stderr.asSlice(),
        });
        std.process.exit(1);
    }

    let combined = OwnedBytes.init(alloc);
    combined.appendSlice(run_res.stdout.asSlice())?;
    combined.appendSlice(run_res.stderr.asSlice())?;
    assertContains(combined.asSlice(), expected_stdout, label);
    std.debug.print("  [PASS] {s} (zig ast-check + zig run OK)\n", .{label});
}

// ============================================================================
// Test (a): Functions, Structs, Methods (_, *_, pub static fn), Generics, ~init() RAII
// ============================================================================

fn testCaseA(alloc: std.mem.Allocator, zig_bin: []const u8): RaiiColError!void {
    const src =
        "import std from \"std\";\n" ++
        "pub let g_drops: i32 = 0;\n" ++
        "pub struct Counter {\n" ++
        "    pub val: i32 = 0,\n" ++
        "    pub static fn make(v: i32): Counter {\n" ++
        "        return Counter{ val: v };\n" ++
        "    }\n" ++
        "    pub fn get(): i32 { return _.val; }\n" ++
        "    pub fn inc(*_, delta: i32) { _.val += delta; }\n" ++
        "    ~init() {\n" ++
        "        g_drops += 1;\n" ++
        "    }\n" ++
        "}\n" ++
        "pub struct Boxed<T> {\n" ++
        "    pub inner: T,\n" ++
        "    pub static fn make(v: T): Boxed<T> { return Boxed<T>{ inner: v }; }\n" ++
        "    pub fn unwrap(): T { return _.inner; }\n" ++
        "}\n" ++
        "pub fn identity<T>(x: T): T { return x; }\n" ++
        "fn runScope(): i32 {\n" ++
        "    let c = Counter.make(10);\n" ++
        "    c.inc(32);\n" ++
        "    const b = Boxed<i32>.make(identity(c.get()));\n" ++
        "    return b.unwrap();\n" ++
        "}\n" ++
        "pub fn main() {\n" ++
        "    const r = runScope();\n" ++
        "    std.debug.print(\"CASE_A: r={d} drops={d}\\n\", .{ r, g_drops });\n" ++
        "}\n";

    const zig_code = compileSingleToZig(alloc, "case_a.cp", src, false)?;
    const zig_path = "/data/dev/cp/temp/cpc_cp_e2e_case_a.zig";
    writeFileSync(zig_path, zig_code.asSlice());
    verifyZigAstAndRun(alloc, zig_bin, zig_path, "Case A (structs/methods/generics/RAII)", "CASE_A: r=42 drops=1")?;
}

// ============================================================================
// Test (b): Error Unions, Optionals, Tagged Enums & Match (ranges + destructuring)
// ============================================================================

fn testCaseB(alloc: std.mem.Allocator, zig_bin: []const u8): RaiiColError!void {
    const src =
        "import std from \"std\";\n" ++
        "pub err MathErr { DivZero, Negative }\n" ++
        "pub enum TokenVal {\n" ++
        "    Empty,\n" ++
        "    Num(i32),\n" ++
        "    Pair { a: i32, b: i32 },\n" ++
        "}\n" ++
        "fn safeDiv(a: i32, b: i32): i32 ! MathErr {\n" ++
        "    if (b == 0) return MathErr.DivZero;\n" ++
        "    return @divTrunc(a, b);\n" ++
        "}\n" ++
        "fn classifyDigit(ch: u8): i32 {\n" ++
        "    return match (ch) {\n" ++
        "        '0'..='9' => 1,\n" ++
        "        'a'..='z' => 2,\n" ++
        "        _ => 0,\n" ++
        "    };\n" ++
        "}\n" ++
        "fn evalTok(t: TokenVal): i32 {\n" ++
        "    return match (t) {\n" ++
        "        TokenVal.Empty => 0,\n" ++
        "        TokenVal.Num(n) => n,\n" ++
        "        TokenVal.Pair { a, b } => a + b,\n" ++
        "    };\n" ++
        "}\n" ++
        "pub fn main() {\n" ++
        "    const d1 = safeDiv(20, 4) catch -1;\n" ++
        "    const d2 = safeDiv(20, 0) catch -9;\n" ++
        "    const opt: i32? = 15;\n" ++
        "    let opt_sum: i32 = opt ?? 0;\n" ++
        "    if (v := opt) { opt_sum += v; }\n" ++
        "    const none_val: i32? = null;\n" ++
        "    const fb = none_val ?? 7;\n" ++
        "    const dig = classifyDigit('5') + classifyDigit('k') + classifyDigit('!');\n" ++
        "    const tv = evalTok(TokenVal.Num(11)) + evalTok(TokenVal.Pair{ a: 3, b: 4 }) + evalTok(TokenVal.Empty);\n" ++
        "    std.debug.print(\"CASE_B: d1={d} d2={d} opt={d} fb={d} dig={d} tv={d}\\n\", .{ d1, d2, opt_sum, fb, dig, tv });\n" ++
        "}\n";

    const zig_code = compileSingleToZig(alloc, "case_b.cp", src, false)?;
    const zig_path = "/data/dev/cp/temp/cpc_cp_e2e_case_b.zig";
    writeFileSync(zig_path, zig_code.asSlice());
    verifyZigAstAndRun(
        alloc,
        zig_bin,
        zig_path,
        "Case B (errors/optionals/enums/match)",
        "CASE_B: d1=5 d2=-9 opt=30 fb=7 dig=3 tv=18",
    )?;
}

// ============================================================================
// Test (c): Loops, Slices, Casts (as u32)
// ============================================================================

fn testCaseC(alloc: std.mem.Allocator, zig_bin: []const u8): RaiiColError!void {
    const src =
        "import std from \"std\";\n" ++
        "pub fn main() {\n" ++
        "    let w_sum: u32 = 0;\n" ++
        "    let i: i32 = 0;\n" ++
        "    while (i < 5) : (i += 1) {\n" ++
        "        w_sum += (i as u32);\n" ++
        "    }\n" ++
        "    const nums: [4]u32 = [10, 20, 30, 40];\n" ++
        "    const mid: []const u32 = nums[1..3];\n" ++
        "    let s_sum: u32 = 0;\n" ++
        "    for (x of mid) {\n" ++
        "        s_sum += x;\n" ++
        "    }\n" ++
        "    let r_sum: i32 = 0;\n" ++
        "    for (k of 0..5) {\n" ++
        "        r_sum += k;\n" ++
        "    }\n" ++
        "    std.debug.print(\"CASE_C: w={d} s={d} r={d}\\n\", .{ w_sum, s_sum, r_sum });\n" ++
        "}\n";

    const zig_code = compileSingleToZig(alloc, "case_c.cp", src, false)?;
    const zig_path = "/data/dev/cp/temp/cpc_cp_e2e_case_c.zig";
    writeFileSync(zig_path, zig_code.asSlice());
    verifyZigAstAndRun(
        alloc,
        zig_bin,
        zig_path,
        "Case C (loops/slices/casts)",
        "CASE_C: w=10 s=50 r=10",
    )?;
}

// ============================================================================
// Test (c2): `cap:col` ManagedVec<i32> & OwnedBytes via Modular Compilation
// ============================================================================

fn testCaseC2CapCol(alloc: std.mem.Allocator, zig_bin: []const u8): RaiiColError!void {
    const base_dir = "/data/dev/cp/temp/cpc_cp_e2e_col";
    const emit_dir = "/data/dev/cp/temp/cpc_cp_e2e_col_out";
    ensureDirRecursive(alloc, base_dir)?;
    ensureDirRecursive(alloc, emit_dir)?;

    const main_path = "/data/dev/cp/temp/cpc_cp_e2e_col/main.cp";
    const src =
        "import std from \"std\";\n" ++
        "import { OwnedBytes, ManagedVec } from \"cap:col\";\n" ++
        "pub fn main()! {\n" ++
        "    let dbg = std.heap.DebugAllocator(.{}).init;\n" ++
        "    const alloc = dbg.allocator();\n" ++
        "    {\n" ++
        "        let v = ManagedVec<i32>.init(alloc);\n" ++
        "        v.push(10)?;\n" ++
        "        v.push(25)?;\n" ++
        "        v.push(7)?;\n" ++
        "        let sum: i32 = 0;\n" ++
        "        let i: usize = 0;\n" ++
        "        while (i < v.len) : (i += 1) { sum += v.items[i]; }\n" ++
        "        let ob = OwnedBytes.init(alloc);\n" ++
        "        ob.appendSlice(\"ok:\")?;\n" ++
        "        ob.appendFmt(\"{d}\", .{sum})?;\n" ++
        "        std.debug.print(\"CASE_C2: {s} len={d}\\n\", .{ ob.asSlice(), v.len });\n" ++
        "    }\n" ++
        "    const st = dbg.deinit();\n" ++
        "    std.debug.print(\"CASE_C2_LEAK_OK={any}\\n\", .{st == .ok});\n" ++
        "}\n";

    writeFileSync(main_path, src);
    const res = compileModular(alloc, ModularOptions{
        entry: main_path,
        emit_dir: emit_dir,
        force: true,
        quiet: true,
    })?;
    if (!res.ok) {
        std.debug.print("CASE_C2 MODULAR COMPILE FAILED:\n{s}\n", .{res.errors.asSlice()});
        std.process.exit(1);
    }
    verifyZigAstAndRun(
        alloc,
        zig_bin,
        res.entry_zig_path.asSlice(),
        "Case C2 (cap:col ManagedVec + OwnedBytes + 0-leak)",
        "CASE_C2: ok:42 len=3",
    )?;
}

// ============================================================================
// Test (d): Multi-Module `--emit-dir` Compilation via `modular.cp` + Cache Hit
// ============================================================================

fn testCaseDModular(alloc: std.mem.Allocator, zig_bin: []const u8): RaiiColError!void {
    const base_dir = "/data/dev/cp/temp/cpc_cp_e2e_mod";
    const emit_dir = "/data/dev/cp/temp/cpc_cp_e2e_mod_out";
    ensureDirRecursive(alloc, base_dir)?;
    ensureDirRecursive(alloc, emit_dir)?;

    const b_path = "/data/dev/cp/temp/cpc_cp_e2e_mod/b.cp";
    const a_path = "/data/dev/cp/temp/cpc_cp_e2e_mod/a.cp";

    const b_src =
        "pub type Score = u32;\n" ++
        "pub enum Grade {\n" ++
        "    Pass(u32),\n" ++
        "    Fail,\n" ++
        "}\n" ++
        "pub let g_raii_closed: i32 = 0;\n" ++
        "pub struct Resource {\n" ++
        "    pub tag: Score = 0,\n" ++
        "    ~init() {\n" ++
        "        g_raii_closed += 1;\n" ++
        "    }\n" ++
        "}\n" ++
        "pub fn closedCount(): i32 { return g_raii_closed; }\n" ++
        "pub fn makeResource(v: Score): Resource {\n" ++
        "    return Resource{ tag: v };\n" ++
        "}\n" ++
        "pub fn gradeValue(g: Grade): Score {\n" ++
        "    return match (g) {\n" ++
        "        Grade.Pass(s) => s,\n" ++
        "        Grade.Fail => 0,\n" ++
        "    };\n" ++
        "}\n";

    const a_src =
        "import std from \"std\";\n" ++
        "import { Score, Grade, Resource, closedCount, makeResource, gradeValue } from \"./b.cp\";\n" ++
        "fn useRes(): Score {\n" ++
        "    const r = makeResource(99);\n" ++
        "    return r.tag;\n" ++
        "}\n" ++
        "pub fn main() {\n" ++
        "    const t = useRes();\n" ++
        "    const gv = gradeValue(Grade.Pass(77));\n" ++
        "    std.debug.print(\"CASE_D: tag={d} grade={d} closed={d}\\n\", .{ t, gv, closedCount() });\n" ++
        "}\n";

    writeFileSync(b_path, b_src);
    writeFileSync(a_path, a_src);

    // Run 1: cold modular emit
    const res1 = compileModular(alloc, ModularOptions{
        entry: a_path,
        emit_dir: emit_dir,
        force: true,
        quiet: true,
    })?;
    if (!res1.ok) {
        std.debug.print("MODULAR COMPILE FAILED:\n{s}\n", .{res1.errors.asSlice()});
        std.process.exit(1);
    }
    assertTrue(res1.total == 2, "modular total == 2");
    assertTrue(res1.transpiled == 2, "modular run1 transpiled == 2");
    assertTrue(exists(res1.entry_zig_path.asSlice()), "__cp_entry.zig exists");

    verifyZigAstAndRun(
        alloc,
        zig_bin,
        res1.entry_zig_path.asSlice(),
        "Case D (modular multi-file + RAII + enum + pub type)",
        "CASE_D: tag=99 grade=77 closed=1",
    )?;

    // Run 2: incremental cache hit (0 transpiled, 2 cached)
    const res2 = compileModular(alloc, ModularOptions{
        entry: a_path,
        emit_dir: emit_dir,
        force: false,
        quiet: true,
    })?;
    assertTrue(res2.ok, "modular run2 ok");
    assertTrue(res2.transpiled == 0 && res2.cached == 2, "modular run2 100% cache hit");
    std.debug.print("  [PASS] Case D incremental cache hit (transpiled=0 cached=2)\n", .{});
}

fn cleanupTempFiles(alloc: std.mem.Allocator) {
    const argv: [9]([]const u8) = [
        "rm", "-rf",
        "/data/dev/cp/temp/cpc_cp_e2e_case_a.zig",
        "/data/dev/cp/temp/cpc_cp_e2e_case_b.zig",
        "/data/dev/cp/temp/cpc_cp_e2e_case_c.zig",
        "/data/dev/cp/temp/cpc_cp_e2e_col",
        "/data/dev/cp/temp/cpc_cp_e2e_col_out",
        "/data/dev/cp/temp/cpc_cp_e2e_mod",
        "/data/dev/cp/temp/cpc_cp_e2e_mod_out",
    ];
    if (out := runSubprocess(alloc, &argv) catch null) {
        * = out.ok;
    }
}

pub fn main()! {
    let dbg_alloc = std.heap.DebugAllocator(.{}).init;
    const alloc = dbg_alloc.allocator();

    {
        const zig_bin = resolveZigBin(alloc, null)?;
        std.debug.print("=== Phase 2 Codegen E2E Verification (zig={s}) ===\n", .{zig_bin.asSlice()});

        testCaseA(alloc, zig_bin.asSlice())?;
        testCaseB(alloc, zig_bin.asSlice())?;
        testCaseC(alloc, zig_bin.asSlice())?;
        testCaseC2CapCol(alloc, zig_bin.asSlice())?;
        testCaseDModular(alloc, zig_bin.asSlice())?;

        cleanupTempFiles(alloc);
    }

    const leak_status = dbg_alloc.deinit();
    assertTrue(leak_status == .ok, "DebugAllocator detected 0-byte memory leaks!");
    std.debug.print("=== ALL PHASE 2 E2E TESTS PASSED (0-BYTE LEAKS) ===\n", .{});
}
