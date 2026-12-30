// cpc_cp/test/testPhase0Parser.cp
// Comprehensive end-to-end Phase 0 test suite exercising:
//   lexer -> parser -> AST dump -> strict / strict-raii -> formatter -> diagnostic (--brief / --fix)
// across complex CP constructs with DebugAllocator 0-byte leak verification.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { tokenize } from "../src/lexer.cp";
import { activeLimits } from "../src/limits.cp";
import { DiagnosticBag } from "../src/diagnostic.cp";
import { AstPool } from "../src/ast_pool.cp";
import { dumpModule } from "../src/ast_dump.cp";
import { collectStrictDiagnostics, collectStrictRaiiDiagnostics } from "../src/strict.cp";
import { formatSource } from "../src/formatter.cp";
import { Parser } from "../src/parser/state.cp";
import { parseModuleWithRecovery } from "../src/parser/decl.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn assertContains(haystack: []const u8, needle: []const u8, label: []const u8) {
    if (std.mem.indexOf(u8, haystack, needle) == null) {
        std.debug.print("ASSERT CONTAINS FAILED ({s}): missing \"{s}\"\n--- ACTUAL ---\n{s}\n", .{ label, needle, haystack });
        std.process.exit(1);
    }
}

fn assertEqUsize(actual: usize, expected: usize, label: []const u8) {
    if (actual != expected) {
        std.debug.print("ASSERT USIZE FAILED ({s}): actual={d}, expected={d}\n", .{ label, actual, expected });
        std.process.exit(1);
    }
}

fn parseAndDump(alloc: std.mem.Allocator, src: []const u8, expect_ok: bool, label: []const u8): RaiiColError!OwnedBytes {
    const lex_out = tokenize(alloc, src)?;
    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc,
        src,
        lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(),
        &pool,
        &diags,
        activeLimits(),
    );
    const mod = parseModuleWithRecovery(&parser)?;
    if (expect_ok && diags.hasErrors()) {
        let err_buf = OwnedBytes.init(alloc);
        diags.renderAll(src, label, &err_buf)?;
        std.debug.print("UNEXPECTED PARSE ERRORS in {s}:\n{s}\n", .{ label, err_buf.asSlice() });
        std.process.exit(1);
    }
    return dumpModule(alloc, &pool, src, mod);
}

fn testComplexConstructsAndDump(alloc: std.mem.Allocator): RaiiColError!void {
    const src =
        "import std from \"std\";\n" ++
        "import { OwnedBytes, ManagedVec } from \"cap:col\";\n" ++
        "\n" ++
        "pub err DemoErr {\n" ++
        "    BadInput,\n" ++
        "    Overflow,\n" ++
        "}\n" ++
        "\n" ++
        "pub trait Measurable<T> {\n" ++
        "    fn measure(): usize;\n" ++
        "}\n" ++
        "\n" ++
        "@arena\n" ++
        "pub struct BoxedItem<T> {\n" ++
        "    pub value: T,\n" ++
        "    pub tag: u32 = 0,\n" ++
        "    pub static fn init(v: T): BoxedItem<T> {\n" ++
        "        return BoxedItem<T>{ value: v, tag: 1 };\n" ++
        "    }\n" ++
        "    ~init() {\n" ++
        "        * = _.tag;\n" ++
        "    }\n" ++
        "}\n" ++
        "\n" ++
        "pub class Worker {\n" ++
        "    count: u32 = 0,\n" ++
        "    pub fn bump(*_, delta: u32): u32 {\n" ++
        "        _.count += delta;\n" ++
        "        return _.count;\n" ++
        "    }\n" ++
        "    ~init() {}\n" ++
        "}\n" ++
        "\n" ++
        "impl Measurable<u32> for Worker {\n" ++
        "    fn measure(): usize {\n" ++
        "        return _.count as usize;\n" ++
        "    }\n" ++
        "}\n" ++
        "\n" ++
        "pub fn exerciseAll(items: []const u32, opt_val: u32?): DemoErr!u32 {\n" ++
        "    let match: u32 = 42;\n" ++
        "    let acc: u32 = match;\n" ++
        "    for (x of items) {\n" ++
        "        acc += x;\n" ++
        "    }\n" ++
        "    if (v := opt_val) {\n" ++
        "        acc += v;\n" ++
        "    }\n" ++
        "    const ch: u8 = '5';\n" ++
        "    const kind: u32 = match (ch) {\n" ++
        "        '0'..='9' => 1,\n" ++
        "        'a'..='z' => 2,\n" ++
        "        else => 0,\n" ++
        "    };\n" ++
        "    const a: i32 = 7;\n" ++
        "    const fallback_n: u32 = fallible() catch (a as u32);\n" ++
        "    const safe_n: u32 = fallible() catch (err) {\n" ++
        "        * = err;\n" ++
        "        return 0;\n" ++
        "    };\n" ++
        "    const task = spawn.cpu(() => acc + kind + fallback_n + safe_n);\n" ++
        "    * = task;\n" ++
        "    zig {\n" ++
        "        const _z = 1;\n" ++
        "        _ = _z;\n" ++
        "    }\n" ++
        "    return acc + kind;\n" ++
        "}\n";

    const dumped = parseAndDump(alloc, src, true, "complex_constructs")?;
    assertContains(dumped.asSlice(), "Module", "dump has Module");
    assertContains(dumped.asSlice(), "DemoErr", "dump has error set");
    assertContains(dumped.asSlice(), "Measurable", "dump has trait");
    assertContains(dumped.asSlice(), "BoxedItem", "dump has generic struct");
    assertContains(dumped.asSlice(), "Worker", "dump has class");
    assertContains(dumped.asSlice(), "exerciseAll", "dump has fn");

    // Formatter round-trip & idempotency
    const fmt1 = formatSource(alloc, src)?;
    const fmt2 = formatSource(alloc, fmt1.asSlice())?;
    assertTrue(std.mem.eql(u8, fmt1.asSlice(), fmt2.asSlice()), "formatter idempotent on complex constructs");
}

fn testZeroErrorWipingWithRangePattern(alloc: std.mem.Allocator): RaiiColError!void {
    // Deliberate syntax error BEFORE a match with range patterns `'0'..='9'` and speculative lookahead.
    // Because ParserSnapshot.restore NEVER truncates `diags`, the earlier error MUST survive!
    const src =
        "fn brokenBeforeMatch(c: u8): u32 {\n" ++
        "    if c == 'a' {\n" ++
        "        return 1;\n" ++
        "    }\n" ++
        "    return match (c) {\n" ++
        "        '0'..='9' => 10,\n" ++
        "        'a'..='f' => 20,\n" ++
        "        else => 0,\n" ++
        "    };\n" ++
        "}\n";

    const lex_out = tokenize(alloc, src)?;
    let pool = AstPool.init(alloc);
    let diags = DiagnosticBag.init(alloc);
    let parser = Parser.init(
        alloc,
        src,
        lex_out.tokens.asSlice(),
        lex_out.string_pool.asSlice(),
        &pool,
        &diags,
        activeLimits(),
    );
    * = parseModuleWithRecovery(&parser)?;
    diags.markCascades(src);

    assertTrue(diags.hasErrors(), "earlier missing-paren syntax error must NOT be wiped by later match/range lookahead");

    let brief_out = OwnedBytes.init(alloc);
    diags.renderBriefText(src, "wiping_test.cp", null, &brief_out)?;
    assertContains(brief_out.asSlice(), "wiping_test.cp", "brief output contains filename");

    // Auto-fix should repair `if c == 'a'` into `if (c == 'a')`!
    let fixed = OwnedBytes.init(alloc);
    const applied = diags.applyFixes(src, &fixed)?;
    assertTrue(applied >= 1, "diagnostic --fix applied at least 1 edit");
    assertContains(fixed.asSlice(), "if (c == 'a')", "auto-fix added parens around condition");

    // Re-parse fixed source: should have 0 errors!
    const lex_fixed = tokenize(alloc, fixed.asSlice())?;
    let pool2 = AstPool.init(alloc);
    let diags2 = DiagnosticBag.init(alloc);
    let parser2 = Parser.init(
        alloc,
        fixed.asSlice(),
        lex_fixed.tokens.asSlice(),
        lex_fixed.string_pool.asSlice(),
        &pool2,
        &diags2,
        activeLimits(),
    );
    * = parseModuleWithRecovery(&parser2)?;
    assertEqUsize(diags2.count(), 0, "re-parse after --fix has 0 errors");
}

fn testStrictAndRaiiPipeline(alloc: std.mem.Allocator): RaiiColError!void {
    const impure =
        "fn bad(alloc: std.mem.Allocator) {\n" ++
        "    var x: u32 = 1;\n" ++
        "    const buf = alloc.alloc(u8, 16) catch return;\n" ++
        "    * = x;\n" ++
        "    * = buf;\n" ++
        "}\n";

    let diags = DiagnosticBag.init(alloc);
    const strict_n = collectStrictDiagnostics(alloc, impure, &diags)?;
    const raii_n = collectStrictRaiiDiagnostics(alloc, impure, &diags)?;
    assertTrue(strict_n >= 1, "strict detects var");
    assertTrue(raii_n >= 1, "strict-raii detects raw alloc.alloc");

    let json_out = OwnedBytes.init(alloc);
    diags.markCascades(impure);
    diags.renderBriefJson(impure, null, &json_out)?;
    assertContains(json_out.asSlice(), "\"status\":\"error\"", "brief json reports error");
}

pub fn main()! {
    let dba: std.heap.DebugAllocator(.{}) = .{};
    const alloc = dba.allocator();

    testComplexConstructsAndDump(alloc)?;
    testZeroErrorWipingWithRangePattern(alloc)?;
    testStrictAndRaiiPipeline(alloc)?;

    const leak_status = dba.deinit();
    assertTrue(leak_status == .ok, "DebugAllocator zero memory leaks");
    std.debug.print("PASS: cpc_cp Phase 0 end-to-end parser/dump/strict/fmt/diag/fix — 0 leaks!\n", .{});
}
