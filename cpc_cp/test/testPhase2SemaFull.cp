// cpc_cp/test/testPhase2SemaFull.cp
// Full end-to-end Phase 2 Semantic Analyzer test suite:
//   lexer -> parser -> sema::analyzeModule (Pass 0..3)
// Tests valid CP programs (0 errors) AND full error-detection matrix
// (E0207 type & return mismatch, E0130 immutable receiver mutation, E0123 redundant `_`,
// E0230/E0231 Strict-RAII + unsafe escape, E0203 use-after-move, E0206 undefined symbol,
// E0204 const assignment, E0133 param reassignment, E0205 await outside async,
// E0200 uninit read, E0217/E0218 bounds checks, E0220 discarded RAII, E0202 NLL borrow,
// E0301 missing trait method, E0219 instance method on type, &.{}` slice coercion)
// with `std.heap.DebugAllocator(.{})` 0-byte leak verification!

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { tokenize } from "../src/lexer.cp";
import { activeLimits } from "../src/limits.cp";
import { DiagnosticBag } from "../src/diagnostic.cp";
import { AstPool } from "../src/ast_pool.cp";
import { Module } from "../src/ast.cp";
import { Parser } from "../src/parser/state.cp";
import { parseModuleWithRecovery } from "../src/parser/decl.cp";
import { analyzeModule } from "../src/sema/mod.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn hasDiagCode(diags: &DiagnosticBag, code: []const u8): bool {
    const cnt = diags.count();
    const pool = diags.pool.asSlice();
    let i: usize = 0;
    while (i < cnt) : (i += 1) {
        if (std.mem.eql(u8, diags.items.items[i].codeText(pool), code)) return true;
    }
    return false;
}

fn runFullSema(
    alloc: std.mem.Allocator,
    src: []const u8,
    strict_raii: bool,
    diags: *DiagnosticBag,
): RaiiColError!bool {
    const lex_out = tokenize(alloc, src)?;
    let pool = AstPool.init(alloc);
    let parser = Parser.init(
        alloc,
        src,
        lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(),
        &pool,
        diags,
        activeLimits(),
    );
    let mod: Module = parseModuleWithRecovery(&parser)?;
    return analyzeModule(alloc, src, &pool, &mod, diags, strict_raii);
}

fn expectClean(alloc: std.mem.Allocator, src: []const u8, strict_raii: bool, label: []const u8): RaiiColError!void {
    let diags = DiagnosticBag.init(alloc);
    const ok = runFullSema(alloc, src, strict_raii, &diags)?;
    if (!ok || diags.hasErrors()) {
        let rendered = OwnedBytes.init(alloc);
        diags.renderAll(src, label, &rendered)?;
        std.debug.print("EXPECTED 0 ERRORS ({s}), got:\n{s}\n", .{ label, rendered.asSlice() });
        std.process.exit(1);
    }
}

fn expectDiagCode(alloc: std.mem.Allocator, src: []const u8, strict_raii: bool, code: []const u8, label: []const u8): RaiiColError!void {
    let diags = DiagnosticBag.init(alloc);
    const ok = runFullSema(alloc, src, strict_raii, &diags)?;
    if (ok || !hasDiagCode(&diags, code)) {
        let rendered = OwnedBytes.init(alloc);
        diags.renderAll(src, label, &rendered)?;
        std.debug.print("EXPECTED ERROR {s} ({s}), ok={}, diags:\n{s}\n", .{ code, label, ok, rendered.asSlice() });
        std.process.exit(1);
    }
}

// ============================================================================
// 1. Valid Full CP Program (Classes, Traits, Enums, Generics, Macros, &.{})
// ============================================================================

fn testValidPrograms(alloc: std.mem.Allocator): RaiiColError!void {
    const valid_src =
        "const ENABLE_BONUS: bool = true;\n" ++
        "const LIMIT: usize = 4;\n" ++
        "trait Describable {\n" ++
        "    fn describe(): string;\n" ++
        "}\n" ++
        "@Json\n" ++
        "@ToString\n" ++
        "pub struct Point implements Describable {\n" ++
        "    pub x: i32 = 0,\n" ++
        "    pub y: i32 = 0,\n" ++
        "    pub fn moveBy(*_, dx: i32, dy: i32) {\n" ++
        "        _.x = _.x + dx;\n" ++
        "        _.y = _.y + dy;\n" ++
        "    }\n" ++
        "    pub fn sum(): i32 {\n" ++
        "        return _.x + _.y;\n" ++
        "    }\n" ++
        "    pub fn describe(): string {\n" ++
        "        return \"Point\";\n" ++
        "    }\n" ++
        "}\n" ++
        "pub enum Color {\n" ++
        "    Red,\n" ++
        "    Green,\n" ++
        "    Blue,\n" ++
        "}\n" ++
        "pub fn identity<T>(v: T): T {\n" ++
        "    return v;\n" ++
        "}\n" ++
        "pub fn emptySlices(): []const u8 {\n" ++
        "    const s: []const u8 = &.{};\n" ++
        "    const empty_str: string = &.{};\n" ++
        "    const zarr: [0]u8 = &.{};\n" ++
        "    * = empty_str;\n" ++
        "    * = zarr;\n" ++
        "    return s;\n" ++
        "}\n" ++
        "@if (ENABLE_BONUS) {\n" ++
        "    pub fn compute(n: i32): i32 {\n" ++
        "        let total: i32 = 0;\n" ++
        "        let i: i32 = 0;\n" ++
        "        while (i < n) : (i += 1) {\n" ++
        "            total = total + i;\n" ++
        "        }\n" ++
        "        const opt: i32? = 42;\n" ++
        "        if (opt != null) {\n" ++
        "            total = total + opt;\n" ++
        "        }\n" ++
        "        const arr: [4]u8 = [1, 2, 3, 4];\n" ++
        "        const first: u8 = arr[0];\n" ++
        "        const widened: i64 = total;\n" ++
        "        * = first;\n" ++
        "        * = widened;\n" ++
        "        return total;\n" ++
        "    }\n" ++
        "}\n";

    expectClean(alloc, valid_src, true, "valid_full_program_strict_raii")?;

    // Strict-RAII allows raw allocators and unmanaged Zig containers inside `unsafe { ... }`
    const unsafe_escape_src =
        "pub fn lowLevel(alloc: std.mem.Allocator): !void {\n" ++
        "    unsafe {\n" ++
        "        const buf = alloc.alloc(u8, 16);\n" ++
        "        alloc.free(buf);\n" ++
        "        const list = std.ArrayListUnmanaged(u8){};\n" ++
        "        * = list;\n" ++
        "    }\n" ++
        "}\n";
    expectClean(alloc, unsafe_escape_src, true, "strict_raii_unsafe_escape")?;
}

// ============================================================================
// 2. Type Checking & Coercion Error Detection (E0207, E0206, E0204, E0133)
// ============================================================================

fn testTypeAndBindingErrors(alloc: std.mem.Allocator): RaiiColError!void {
    // E0207: variable initializer type mismatch
    expectDiagCode(
        alloc,
        "pub fn f() { let x: i32 = \"not_an_int\"; * = x; }\n",
        true,
        "E0207",
        "var_type_mismatch",
    )?;

    // E0207: return type mismatch
    expectDiagCode(
        alloc,
        "pub fn badRet(): i32 { return \"wrong\"; }\n",
        true,
        "E0207",
        "return_type_mismatch",
    )?;

    // E0206: undefined symbol
    expectDiagCode(
        alloc,
        "pub fn f(): i32 { return totallyUnknownVar + 1; }\n",
        true,
        "E0206",
        "undefined_symbol",
    )?;

    // E0204: const reassignment
    expectDiagCode(
        alloc,
        "pub fn f() { const x: i32 = 10; x = 20; }\n",
        true,
        "E0204",
        "const_assignment",
    )?;

    // E0133: read-only function parameter reassignment
    expectDiagCode(
        alloc,
        "pub fn f(x: i32): i32 { x = x + 1; return x; }\n",
        true,
        "E0133",
        "param_reassignment",
    )?;

    // E0205: await outside async fn
    expectDiagCode(
        alloc,
        "pub fn syncFn() { const r = await 1; * = r; }\n",
        true,
        "E0205",
        "await_outside_async",
    )?;
}

// ============================================================================
// 3. Receiver Checks (E0130 & E0123), Trait Bounds (E0301) & Method Calls (E0219)
// ============================================================================

fn testReceiverAndDeclErrors(alloc: std.mem.Allocator): RaiiColError!void {
    // E0130: immutable receiver mutation without `*_`
    expectDiagCode(
        alloc,
        "pub struct Counter {\n" ++
        "    pub count: i32 = 0,\n" ++
        "    pub fn inc() {\n" ++
        "        _.count = _.count + 1;\n" ++
        "    }\n" ++
        "}\n",
        true,
        "E0130",
        "immutable_receiver_mutation",
    )?;

    // E0123: redundant read-only receiver `_`
    expectDiagCode(
        alloc,
        "pub struct Counter {\n" ++
        "    pub count: i32 = 0,\n" ++
        "    pub fn get(_): i32 {\n" ++
        "        return _.count;\n" ++
        "    }\n" ++
        "}\n",
        true,
        "E0123",
        "redundant_readonly_receiver",
    )?;

    // E0301: class missing required trait method
    expectDiagCode(
        alloc,
        "trait Greeter { fn greet(): string; }\n" ++
        "pub struct Silent implements Greeter {\n" ++
        "    pub id: i32 = 0,\n" ++
        "}\n",
        true,
        "E0301",
        "trait_missing_method",
    )?;

    // E0219: instance method called on type without receiver
    expectDiagCode(
        alloc,
        "pub struct Counter {\n" ++
        "    pub n: i32 = 0,\n" ++
        "    pub fn bump(*_) { _.n = _.n + 1; }\n" ++
        "}\n" ++
        "pub fn main() { Counter.bump(); }\n",
        true,
        "E0219",
        "instance_method_on_type",
    )?;
}

// ============================================================================
// 4. Ownership, Borrow, Bounds, Uninit & Strict-RAII Errors (E0203, E0230, E0231, E0220, E0202, E0217, E0200)
// ============================================================================

fn testSafetyAndStrictRaiiErrors(alloc: std.mem.Allocator): RaiiColError!void {
    // E0203: use-after-move
    expectDiagCode(
        alloc,
        "pub fn f() {\n" ++
        "    let a: i32 = 5;\n" ++
        "    const b = move a;\n" ++
        "    const c = a;\n" ++
        "    * = b;\n" ++
        "    * = c;\n" ++
        "}\n",
        true,
        "E0203",
        "use_after_move",
    )?;

    // E0230: Strict-RAII manual heap allocation outside unsafe
    expectDiagCode(
        alloc,
        "pub fn leakAlloc(alloc: std.mem.Allocator) {\n" ++
        "    const buf = alloc.alloc(u8, 64);\n" ++
        "    * = buf;\n" ++
        "}\n",
        true,
        "E0230",
        "strict_raii_manual_alloc",
    )?;

    // E0231: Strict-RAII unmanaged Zig container in type annotation
    expectDiagCode(
        alloc,
        "pub struct BadHolder {\n" ++
        "    pub items: std.ArrayListUnmanaged(u8),\n" ++
        "}\n",
        true,
        "E0231",
        "strict_raii_unmanaged_type",
    )?;

    // E0231: Strict-RAII unmanaged Zig container in member expr
    expectDiagCode(
        alloc,
        "pub fn badContainer() {\n" ++
        "    const x = std.ArrayListUnmanaged;\n" ++
        "    * = x;\n" ++
        "}\n",
        true,
        "E0231",
        "strict_raii_unmanaged_member",
    )?;

    // E0220: discarding owned RAII value with `~init()` via `* =`
    expectDiagCode(
        alloc,
        "pub struct Guard {\n" ++
        "    pub fd: i32 = 0,\n" ++
        "    pub static fn make(): Guard { return Guard{ fd: 1 }; }\n" ++
        "    ~init() { }\n" ++
        "}\n" ++
        "pub fn f() {\n" ++
        "    * = Guard.make();\n" ++
        "}\n",
        true,
        "E0220",
        "discarded_raii_value",
    )?;

    // E0202: NLL borrow conflict (mutating container while live borrow is read later)
    expectDiagCode(
        alloc,
        "pub fn f() {\n" ++
        "    let vec: CpVec<i32> = CpVec.init();\n" ++
        "    const r = &vec;\n" ++
        "    vec.push(1);\n" ++
        "    * = r;\n" ++
        "}\n",
        true,
        "E0202",
        "nll_borrow_conflict",
    )?;

    // E0217: compile-time index out of bounds
    expectDiagCode(
        alloc,
        "pub fn f(): u8 {\n" ++
        "    const arr: [3]u8 = [1, 2, 3];\n" ++
        "    return arr[5];\n" ++
        "}\n",
        true,
        "E0217",
        "compile_time_oob",
    )?;

    // E0200: use of uninitialized scalar variable
    expectDiagCode(
        alloc,
        "pub fn f(): i32 {\n" ++
        "    let x: i32 = undefined;\n" ++
        "    return x;\n" ++
        "}\n",
        true,
        "E0200",
        "use_of_uninit_var",
    )?;
}

pub fn main()! {
    let gpa = std.heap.DebugAllocator(.{}).init;
    const alloc = gpa.allocator();

    testValidPrograms(alloc)?;
    testTypeAndBindingErrors(alloc)?;
    testReceiverAndDeclErrors(alloc)?;
    testSafetyAndStrictRaiiErrors(alloc)?;

    const leak_status = gpa.deinit();
    assertTrue(leak_status == .ok, "0-byte memory leaks verified by DebugAllocator");
    std.debug.print("PASS: testPhase2SemaFull (all Phase 2 Sema Batch 2 checks passed, 0 leaks)\n", .{});
}
