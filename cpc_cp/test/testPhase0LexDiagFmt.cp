// cpc_cp/test/testPhase0LexDiagFmt.cp
// Comprehensive executable test suite for Phase 0 frontend modules:
// limits.cp, lexer.cp, diagnostic.cp, strict.cp, and formatter.cp.
// Verified with std.heap.DebugAllocator for zero memory leaks.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { Span } from "../src/span.cp";
import { Token, TokenKind, tokenKindName } from "../src/token.cp";
import { Lexer, tokenize } from "../src/lexer.cp";
import {
    Severity,
    DiagnosticBag,
    levenshteinDistance,
    findClosestMatch,
    findStandardBuiltinImport,
} from "../src/diagnostic.cp";
import {
    DEFAULT_MAX_SOURCE_BYTES,
    DEFAULT_MAX_TOKENS,
    DEFAULT_MAX_EXPR_DEPTH,
    DEFAULT_MAX_TYPE_DEPTH,
    DEFAULT_MAX_STMT_DEPTH,
    DEFAULT_MAX_IMPORT_DEPTH,
    DEFAULT_MAX_DIAGNOSTICS,
    CompilerLimits,
    LimitKind,
    activeLimits,
    checkSourceSizeWith,
    checkTokenCountWith,
    checkImportDepthWith,
} from "../src/limits.cp";
import {
    collectStrictDiagnostics,
    collectStrictRaiiDiagnostics,
    scanPurityGates,
} from "../src/strict.cp";
import { formatSource, shouldSkipDir } from "../src/formatter.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn assertEqStr(actual: []const u8, expected: []const u8, label: []const u8) {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT STR FAILED ({s}):\n  actual:   \"{s}\"\n  expected: \"{s}\"\n", .{ label, actual, expected });
        std.process.exit(1);
    }
}

fn assertEqI128(actual: i128, expected: i128, label: []const u8) {
    if (actual != expected) {
        std.debug.print("ASSERT INT FAILED ({s}): actual={d}, expected={d}\n", .{ label, actual, expected });
        std.process.exit(1);
    }
}

fn assertEqUsize(actual: usize, expected: usize, label: []const u8) {
    if (actual != expected) {
        std.debug.print("ASSERT USIZE FAILED ({s}): actual={d}, expected={d}\n", .{ label, actual, expected });
        std.process.exit(1);
    }
}

fn testLimits(alloc: std.mem.Allocator): RaiiColError!void {
    const def = CompilerLimits.defaults();
    assertEqUsize(def.max_source_bytes, DEFAULT_MAX_SOURCE_BYTES, "default source bytes");
    assertEqUsize(def.max_tokens, DEFAULT_MAX_TOKENS, "default tokens");
    assertEqUsize(def.max_expr_depth, DEFAULT_MAX_EXPR_DEPTH, "default expr depth");
    assertEqUsize(def.max_type_depth, DEFAULT_MAX_TYPE_DEPTH, "default type depth");
    assertEqUsize(def.max_stmt_depth, DEFAULT_MAX_STMT_DEPTH, "default stmt depth");
    assertEqUsize(def.max_import_depth, DEFAULT_MAX_IMPORT_DEPTH, "default import depth");
    assertEqUsize(def.max_diagnostics, DEFAULT_MAX_DIAGNOSTICS, "default diagnostics");

    const act = activeLimits();
    assertTrue(act.max_expr_depth > 0 && act.max_source_bytes > 0, "activeLimits valid");

    assertEqStr(LimitKind.SourceBytes.envVar(), "CPC_MAX_SOURCE_BYTES", "envVar SourceBytes");
    assertEqStr(LimitKind.ExprDepth.label(), "expression nesting depth", "label ExprDepth");
    assertTrue(LimitKind.Diagnostics.suggestion().len > 10, "suggestion Diagnostics");

    let custom = CompilerLimits.defaults();
    custom.max_source_bytes = 100;
    custom.max_tokens = 50;
    custom.max_import_depth = 4;

    let bag = DiagnosticBag.init(alloc);
    assertTrue(checkSourceSizeWith(custom, &bag, 100)?, "source size at boundary");
    assertTrue(!checkSourceSizeWith(custom, &bag, 101)?, "source size exceeded");
    assertTrue(checkTokenCountWith(custom, &bag, 50)?, "token count at boundary");
    assertTrue(!checkTokenCountWith(custom, &bag, 51)?, "token count exceeded");
    assertTrue(checkImportDepthWith(custom, &bag, 4, null)?, "import depth at boundary");
    assertTrue(!checkImportDepthWith(custom, &bag, 5, Span.new(10, 20))?, "import depth exceeded");

    assertEqUsize(bag.count(), 3, "3 E0198 diagnostics");
    const pool = bag.pool.asSlice();
    assertEqStr(bag.items.items[0].codeText(pool), "E0198", "diag 0 code E0198");
    assertTrue(!bag.items.items[0].cause.isEmpty(), "diag 0 has cause");
    assertTrue(!bag.items.items[0].help.isEmpty(), "diag 0 has help");
    assertTrue(!bag.items.items[0].suggestion.isEmpty(), "diag 0 has suggestion");
    assertTrue(bag.items.items[2].has_span && bag.items.items[2].span.start == 10, "diag 2 span preserved");
}

fn testLexerBasicAndKeywords(alloc: std.mem.Allocator): RaiiColError!void {
    const src = "let x: i32 = 42; // line comment\n/* block * comment */ pub fn main() { return null; }";
    const out = tokenize(alloc, src)?;
    assertEqUsize(out.error_count as usize, 0, "no lexer errors");
    const toks = out.tokens.items;
    const pool = out.string_pool.asSlice();

    assertTrue(toks[0].kind == TokenKind.Let, "tok 0 Let");
    assertTrue(toks[1].kind == TokenKind.Ident, "tok 1 Ident");
    assertEqStr(toks[1].text(src, pool), "x", "tok 1 text x");
    assertTrue(toks[2].kind == TokenKind.Colon, "tok 2 Colon");
    assertTrue(toks[3].kind == TokenKind.I32, "tok 3 I32");
    assertTrue(toks[4].kind == TokenKind.Assign, "tok 4 Assign");
    assertTrue(toks[5].kind == TokenKind.IntLiteral, "tok 5 IntLiteral");
    assertEqI128(toks[5].int_val, 42, "tok 5 val 42");
    assertTrue(toks[6].kind == TokenKind.Semicolon, "tok 6 Semicolon");
    assertTrue(toks[7].kind == TokenKind.Pub, "tok 7 Pub");
    assertTrue(toks[8].kind == TokenKind.Fn, "tok 8 Fn");
    assertTrue(toks[toks.len - 1].kind == TokenKind.Eof, "final token is Eof");
    assertEqUsize(toks[toks.len - 1].span.start as usize, src.len, "Eof span at source.len");
}

fn testLexerLiteralsAndSpecialIdents(alloc: std.mem.Allocator): RaiiColError!void {
    const src =
        "0xFF_00n 0b1010_0101 0o755n 1_000_000n " ++
        "'a' '\\n' '\\r' '\\t' '\\0' '\\\\' '\\'' '\\x41' '\\u{1F600}' '中' " ++
        "3.14_15 .5 .25e-2 1_000e+3 123..456 78.foo " ++
        "@\"quoted ident\" $foo ${bar} #priv a$b zig __zig__ " ++
        "\"hello \\\"cp\\\"\" `tmpl ${x}`";
    const out = tokenize(alloc, src)?;
    assertEqUsize(out.error_count as usize, 0, "literals zero errors");
    const toks = out.tokens.items;
    const pool = out.string_pool.asSlice();

    // Ints
    assertEqI128(toks[0].int_val, 0xFF00, "hex int");
    assertEqI128(toks[1].int_val, 0b10100101, "bin int");
    assertEqI128(toks[2].int_val, 0o755, "oct int");
    assertEqI128(toks[3].int_val, 1000000, "dec int");

    // Chars -> IntLiteral
    assertEqI128(toks[4].int_val, 'a', "char a");
    assertEqI128(toks[5].int_val, '\n', "char nl");
    assertEqI128(toks[6].int_val, '\r', "char cr");
    assertEqI128(toks[7].int_val, '\t', "char tab");
    assertEqI128(toks[8].int_val, 0, "char nul");
    assertEqI128(toks[9].int_val, '\\', "char backslash");
    assertEqI128(toks[10].int_val, '\'', "char quote");
    assertEqI128(toks[11].int_val, 0x41, "char hex 41");
    assertEqI128(toks[12].int_val, 0x1F600, "char unicode emoji");
    assertEqI128(toks[13].int_val, 0x4E2D, "char CJK 中");

    // Floats & dot disambiguation
    assertTrue(toks[14].kind == TokenKind.FloatLiteral && toks[14].float_val > 3.141 && toks[14].float_val < 3.142, "float 3.14_15");
    assertTrue(toks[15].kind == TokenKind.FloatLiteral && toks[15].float_val == 0.5, "float .5");
    assertTrue(toks[16].kind == TokenKind.FloatLiteral && toks[16].float_val > 0.0024 && toks[16].float_val < 0.0026, "float .25e-2");
    assertTrue(toks[17].kind == TokenKind.FloatLiteral && toks[17].float_val == 1000000.0, "float 1_000e+3");

    // 123..456 -> Int, DotDot, Int
    assertTrue(toks[18].kind == TokenKind.IntLiteral && toks[18].int_val == 123, "123 before ..");
    assertTrue(toks[19].kind == TokenKind.DotDot, "DotDot");
    assertTrue(toks[20].kind == TokenKind.IntLiteral && toks[20].int_val == 456, "456 after ..");

    // 78.foo -> Int, Dot, Ident
    assertTrue(toks[21].kind == TokenKind.IntLiteral && toks[21].int_val == 78, "78 before .foo");
    assertTrue(toks[22].kind == TokenKind.Dot, "Dot");
    assertTrue(toks[23].kind == TokenKind.Ident, "Ident foo");
    assertEqStr(toks[23].text(src, pool), "foo", "text foo");

    // Special idents & ZigEscape
    assertTrue(toks[24].kind == TokenKind.Ident, "quoted zig ident");
    assertEqStr(toks[24].text(src, pool), "@\"quoted ident\"", "quoted zig ident text");
    assertTrue(toks[25].kind == TokenKind.Ident, "$foo");
    assertEqStr(toks[25].text(src, pool), "$foo", "$foo text");
    assertTrue(toks[26].kind == TokenKind.Ident, "${bar}");
    assertEqStr(toks[26].text(src, pool), "${bar}", "${bar} text");
    assertTrue(toks[27].kind == TokenKind.Ident, "#priv");
    assertEqStr(toks[27].text(src, pool), "#priv", "#priv text");
    assertTrue(toks[28].kind == TokenKind.Ident, "a$b");
    assertEqStr(toks[28].text(src, pool), "a$b", "a$b text");
    assertTrue(toks[29].kind == TokenKind.ZigEscape, "zig -> ZigEscape");
    assertTrue(toks[30].kind == TokenKind.ZigEscape, "__zig__ -> ZigEscape");

    // Strings
    assertTrue(toks[31].kind == TokenKind.StringLiteral, "string literal");
    assertEqStr(toks[31].text(src, pool), "hello \\\"cp\\\"", "string raw body");
    assertTrue(toks[32].kind == TokenKind.TemplateStringRaw, "template literal");
    assertEqStr(toks[32].text(src, pool), "tmpl ${x}", "template raw body");
}

fn testLexerMultilineAndOperators(alloc: std.mem.Allocator): RaiiColError!void {
    const ml_src = "const s =\n    \\\\line \"1\"\n    \\\\line \\2\n;";
    const ml_out = tokenize(alloc, ml_src)?;
    assertEqUsize(ml_out.error_count as usize, 0, "multiline zero errors");
    assertTrue(ml_out.tokens.items[3].kind == TokenKind.StringLiteral, "multiline string token");
    assertTrue(ml_out.tokens.items[3].in_pool, "multiline string stored in pool");
    assertEqStr(
        ml_out.tokens.items[3].text(ml_src, ml_out.string_pool.asSlice()),
        "line \\\"1\\\"\\nline \\\\2",
        "multiline string normalized exactly like lexer.rs",
    );

    const ops_src = "<<|= +%= -%= *%= +|= -|= *|= <<| <<= >>= ??= +% -% *% +| -| *| ?? ?. .? ... ..= .. => -> #{ := |> ++ && || == != <= >= << >> $ # @";
    const ops_out = tokenize(alloc, ops_src)?;
    assertEqUsize(ops_out.error_count as usize, 0, "ops zero errors");
    const expected_ops: [41]TokenKind = [
        TokenKind.SaturatingShlAssign,
        TokenKind.WrappingAddAssign,
        TokenKind.WrappingSubAssign,
        TokenKind.WrappingMulAssign,
        TokenKind.SaturatingAddAssign,
        TokenKind.SaturatingSubAssign,
        TokenKind.SaturatingMulAssign,
        TokenKind.SaturatingShl,
        TokenKind.ShlAssign,
        TokenKind.ShrAssign,
        TokenKind.QuestionQuestionAssign,
        TokenKind.WrappingAdd,
        TokenKind.WrappingSub,
        TokenKind.WrappingMul,
        TokenKind.SaturatingAdd,
        TokenKind.SaturatingSub,
        TokenKind.SaturatingMul,
        TokenKind.QuestionQuestion,
        TokenKind.QuestionDot,
        TokenKind.DotQuestion,
        TokenKind.DotDotDot,
        TokenKind.DotDotEq,
        TokenKind.DotDot,
        TokenKind.FatArrow,
        TokenKind.Arrow,
        TokenKind.HashLBrace,
        TokenKind.ColonAssign,
        TokenKind.Pipeline,
        TokenKind.PlusPlus,
        TokenKind.AmpAmp,
        TokenKind.PipePipe,
        TokenKind.Eq,
        TokenKind.NotEq,
        TokenKind.LessEq,
        TokenKind.GreaterEq,
        TokenKind.Shl,
        TokenKind.Shr,
        TokenKind.Dollar,
        TokenKind.Hash,
        TokenKind.At,
        TokenKind.Eof,
    ];
    assertEqUsize(ops_out.tokens.len, expected_ops.len, "operator token count");
    let i: usize = 0;
    while (i < expected_ops.len) : (i += 1) {
        assertTrue(ops_out.tokens.items[i].kind == expected_ops[i], tokenKindName(expected_ops[i]));
    }

    // Unknown token + Lexer.resetAt
    const err_src = "let \x01 = 1;";
    const err_out = tokenize(alloc, err_src)?;
    assertEqUsize(err_out.error_count as usize, 1, "unknown byte increments error_count");
    assertTrue(err_out.tokens.items[1].kind == TokenKind.Error, "unknown byte emits Error token");

    let lex = Lexer.init("let a = 1; const b = 2;");
    let tmp_pool = OwnedBytes.init(alloc);
    lex.resetAt("let a = 1; const b = 2;", 11);
    const t_const = lex.nextToken(&tmp_pool)?;
    assertTrue(t_const.kind == TokenKind.Const, "resetAt jumps to const");
}

fn testDiagnosticsBriefJsonAndFix(alloc: std.mem.Allocator): RaiiColError!void {
    // 1. AI-First 3-part render + dedup + cascade folding + --brief + --json
    const src = "fn demo() {\n    var x = 1;\n    var y = 2;\n    unknown_sym;\n}\n";
    let bag = DiagnosticBag.init(alloc);

    const p1 = std.mem.indexOf(u8, src, "var x").?;
    const d1 = bag.add("E0103", "abolished 'var' keyword")?;
    bag.setSpan(d1, Span.fromUsize(p1, p1 + 3));
    bag.setCause(d1, "CP uses 'let' for mutable variables.")?;
    bag.setHelp(d1, "replace 'var' with 'let'.")?;
    bag.setSuggestion(d1, "let x = 1;")?;

    const p2 = std.mem.indexOf(u8, src, "var y").?;
    const d2 = bag.add("E0103", "abolished 'var' keyword")?;
    bag.setSpan(d2, Span.fromUsize(p2, p2 + 3));
    bag.setCause(d2, "CP uses 'let' for mutable variables.")?;
    bag.setHelp(d2, "replace 'var' with 'let'.")?;
    bag.setSuggestion(d2, "let y = 2;")?;

    const p3 = std.mem.indexOf(u8, src, "unknown_sym").?;
    const d3 = bag.add("E0206", "undefined symbol 'unknown_sym'")?;
    bag.setSpan(d3, Span.fromUsize(p3, p3 + 11));

    bag.markCascades(src);
    assertTrue(!bag.items.items[0].has_cascade, "d1 is root");
    assertTrue(!bag.items.items[1].has_cascade, "d2 is root");
    assertTrue(bag.items.items[2].has_cascade && bag.items.items[2].cascade_of == 1, "E0206 folded as cascade of d2");

    let rendered = OwnedBytes.init(alloc);
    bag.renderAll(src, "demo.cp", &rendered)?;
    assertTrue(std.mem.indexOf(u8, rendered.asSlice(), "error[E0103]: abolished 'var' keyword") != null, "render header");
    assertTrue(std.mem.indexOf(u8, rendered.asSlice(), "--> demo.cp:2:5") != null, "render file:line:col");
    assertTrue(std.mem.indexOf(u8, rendered.asSlice(), "^^^") != null, "render carets");
    assertTrue(std.mem.indexOf(u8, rendered.asSlice(), "= cause: CP uses 'let'") != null, "render cause");

    let brief_txt = OwnedBytes.init(alloc);
    bag.renderBriefText(src, "demo.cp", null, &brief_txt)?;
    assertTrue(std.mem.indexOf(u8, brief_txt.asSlice(), "3 errors (2 root, 1 cascades folded, 2 auto-fixable with --fix)") != null, "brief summary counts");
    assertTrue(std.mem.indexOf(u8, brief_txt.asSlice(), "[E0103] (2x, lines: 2, 3)") != null, "brief group lines");

    let brief_json = OwnedBytes.init(alloc);
    bag.renderBriefJson(src, null, &brief_json)?;
    assertTrue(std.mem.indexOf(u8, brief_json.asSlice(), "\"cascades_hidden\":1") != null, "brief json cascades_hidden");
    assertTrue(std.mem.indexOf(u8, brief_json.asSlice(), "\"lines\":[2,3]") != null, "brief json lines");

    let full_json = OwnedBytes.init(alloc);
    bag.renderJson(src, "demo.cp", &full_json)?;
    assertTrue(std.mem.indexOf(u8, full_json.asSlice(), "\"status\":\"error\"") != null, "json status error");
    assertTrue(std.mem.indexOf(u8, full_json.asSlice(), "\"cascade_of\":1") != null, "json cascade_of");

    // 2. --fix in-place patching
    let fixed = OwnedBytes.init(alloc);
    const applied = bag.applyFixes(src, &fixed)?;
    assertEqUsize(applied, 2, "2 var->let fixes applied");
    assertTrue(std.mem.indexOf(u8, fixed.asSlice(), "let x = 1;") != null, "fixed x");
    assertTrue(std.mem.indexOf(u8, fixed.asSlice(), "let y = 2;") != null, "fixed y");

    // Test E0131 (dec), E0132 ([]u8?), E0204 (nearest const->let), E0101 (missing parens)
    const src2 = "const x = 1;\nfn f() {\n    const x = 2;\n    x = 3;\n    let dec: [4]u8 = undefined;\n    let s: []u8? = null;\n}\n";
    let bag2 = DiagnosticBag.init(alloc);
    const assign_pos = std.mem.indexOf(u8, src2, "x = 3").?;
    const df1 = bag2.add("E0204", "cannot assign to const variable 'x'")?;
    bag2.setSpan(df1, Span.fromUsize(assign_pos, assign_pos + 1));

    const dec_pos = std.mem.indexOf(u8, src2, "dec").?;
    const df2 = bag2.add("E0131", "'dec' is reserved")?;
    bag2.setSpan(df2, Span.fromUsize(dec_pos, dec_pos + 3));

    const sl_pos = std.mem.indexOf(u8, src2, "[]u8?").?;
    const df3 = bag2.add("E0132", "optional-element slice")?;
    bag2.setSpan(df3, Span.fromUsize(sl_pos, sl_pos + 5));

    let fixed2 = OwnedBytes.init(alloc);
    const applied2 = bag2.applyFixes(src2, &fixed2)?;
    assertEqUsize(applied2, 3, "3 fixes applied on src2");
    assertTrue(std.mem.indexOf(u8, fixed2.asSlice(), "const x = 1;\nfn f() {\n    let x = 2;") != null, "nearest const->let");
    assertTrue(std.mem.indexOf(u8, fixed2.asSlice(), "let dec_buf: [4]u8") != null, "dec->dec_buf");
    assertTrue(std.mem.indexOf(u8, fixed2.asSlice(), "let s: ([]u8)? = null;") != null, "[]u8?->([]u8)?");

    // 3. pushFromCompilerErrorMsg whole-word span matching
    const src3 = "pub fn relative_to_common_path_buf() {}\nfn f() { const common_path = 1; }\n";
    let bag3 = DiagnosticBag.init(alloc);
    const idx3 = bag3.pushFromCompilerErrorMsg(
        "CP Compile Error: Cannot return reference to local variable 'common_path'",
        src3,
    )?;
    assertTrue(bag3.items.items[idx3 as usize].has_span, "fallback span found");
    const expected_start = std.mem.indexOf(u8, src3, "const common_path").? + "const ".len;
    assertEqUsize(bag3.items.items[idx3 as usize].span.start as usize, expected_start, "whole-word ident match");

    // 4. Levenshtein & standard builtin lookup
    assertEqUsize(levenshteinDistance(alloc, "kitten", "sitting")?, 3, "levenshtein kitten->sitting");
    const cands: [3]([]const u8) = [ "println", "printf", "split" ];
    if (best := findClosestMatch(alloc, "printlm", &cands, 2)?) {
        assertEqStr(best, "println", "closest match println");
    } else {
        assertTrue(false, "expected closest match");
    }
    if (mod := findStandardBuiltinImport("HttpServer")) {
        assertEqStr(mod, "cap:http", "builtin HttpServer -> cap:http");
    } else {
        assertTrue(false, "expected cap:http");
    }
}

fn testStrictAndStrictRaii(alloc: std.mem.Allocator): RaiiColError!void {
    // 1. --strict checks (E0301..E0311)
    const dirty =
        "fn legacy(self: *Foo): void {\n" ++
        "    var a: ?i32 = null;\n" ++
        "    const b = a orelse 1;\n" ++
        "    if (a != null and b > 0 or false) {\n" ++
        "        const v = try callIt();\n" ++
        "    }\n" ++
        "    if (opt) |val| { * = this.x; * = self.y; }\n" ++
        "    zig { const z = 1; }\n" ++
        "}\n" ++
        "type Cb = fn(): void;\n";
    let bag = DiagnosticBag.init(alloc);
    const n_strict = collectStrictDiagnostics(alloc, dirty, &bag)?;
    assertTrue(n_strict >= 10, "strict detected all legacy constructs");

    let has_e0301 = false;
    let has_e0302 = false;
    let has_e0303 = false;
    let has_e0304 = false;
    let has_e0305 = false;
    let has_e0306 = false;
    let has_e0307 = false;
    let has_e0308 = false;
    let has_e0309 = false;
    let has_e0310 = false;
    let has_e0311 = false;
    let e0311_count: usize = 0;
    const pool = bag.pool.asSlice();
    let i: usize = 0;
    while (i < bag.items.len) : (i += 1) {
        const c = bag.items.items[i].codeText(pool);
        if (std.mem.eql(u8, c, "E0301")) has_e0301 = true;
        if (std.mem.eql(u8, c, "E0302")) has_e0302 = true;
        if (std.mem.eql(u8, c, "E0303")) has_e0303 = true;
        if (std.mem.eql(u8, c, "E0304")) has_e0304 = true;
        if (std.mem.eql(u8, c, "E0305")) has_e0305 = true;
        if (std.mem.eql(u8, c, "E0306")) has_e0306 = true;
        if (std.mem.eql(u8, c, "E0307")) has_e0307 = true;
        if (std.mem.eql(u8, c, "E0308")) has_e0308 = true;
        if (std.mem.eql(u8, c, "E0309")) has_e0309 = true;
        if (std.mem.eql(u8, c, "E0310")) has_e0310 = true;
        if (std.mem.eql(u8, c, "E0311")) { has_e0311 = true; e0311_count += 1; }
    }
    assertTrue(has_e0301 && has_e0302 && has_e0303 && has_e0304, "E0301..E0304");
    assertTrue(has_e0305 && has_e0306 && has_e0307 && has_e0308, "E0305..E0308");
    assertTrue(has_e0309 && has_e0310 && has_e0311, "E0309..E0311");
    assertEqUsize(e0311_count, 1, "anonymous fn(): void not flagged as E0311");

    // 2. --strict-raii checks (E0230, E0231, unsafe exemption)
    const raii_src =
        "fn bad(alloc: std.mem.Allocator) {\n" ++
        "    const buf = alloc.alloc(u8, 16);\n" ++
        "    let list: std.ArrayListUnmanaged(u8) = .{};\n" ++
        "    unsafe {\n" ++
        "        const ok_buf = alloc.alloc(u8, 8);\n" ++
        "        alloc.free(ok_buf);\n" ++
        "    }\n" ++
        "}\n" ++
        "unsafe fn lowLevel(gpa: std.mem.Allocator) {\n" ++
        "    const p = gpa.create(u32);\n" ++
        "    gpa.destroy(p);\n" ++
        "}\n";
    let bag_raii = DiagnosticBag.init(alloc);
    const n_raii = collectStrictRaiiDiagnostics(alloc, raii_src, &bag_raii)?;
    assertEqUsize(n_raii, 2, "exactly 2 strict-raii violations outside unsafe");
    assertEqStr(bag_raii.items.items[0].codeText(bag_raii.pool.asSlice()), "E0230", "E0230 detected");
    assertEqStr(bag_raii.items.items[1].codeText(bag_raii.pool.asSlice()), "E0231", "E0231 detected");

    // 3. PurityGates
    const clean_src = "pub fn add(a: i32, b: i32): i32 {\n    return a + b;\n}\n";
    const clean_gates = scanPurityGates(alloc, clean_src)?;
    assertTrue(clean_gates.isClean(true), "clean code passes all purity gates");

    const dirty_gates = scanPurityGates(alloc, raii_src)?;
    assertEqUsize(dirty_gates.raw_alloc as usize, 1, "purity raw_alloc == 1");
    assertEqUsize(dirty_gates.zig_unmanaged as usize, 1, "purity zig_unmanaged == 1");
    assertTrue(!dirty_gates.isClean(true), "dirty code fails strict_raii purity gate");
}

fn testFormatter(alloc: std.mem.Allocator): RaiiColError!void {
    // 1. Basic indent + control-flow normalization + idempotency
    const input1 = "\r\n\r\nfn main() {   \r\nlet x: i32 = 1;\r\nif(x > 0) {\r\nwhile(x < 10) {\r\nx += 1;\r\n}\r\n} else{\r\nx = 0;\r\n}\r\n}\r\n\r\n\r\n";
    const expected1 = "fn main() {\n    let x: i32 = 1;\n    if (x > 0) {\n        while (x < 10) {\n            x += 1;\n        }\n    } else {\n        x = 0;\n    }\n}\n";
    const out1 = formatSource(alloc, input1)?;
    assertEqStr(out1.asSlice(), expected1, "formatter basic indent & keywords");
    const out1_again = formatSource(alloc, out1.asSlice())?;
    assertEqStr(out1_again.asSlice(), expected1, "formatter idempotent 1");

    // 2. Preserve comments, strings, multiline strings, template strings, and raw zig blocks
    const input2 =
        "// top comment with { brace\n" ++
        "fn demo() {\n" ++
        "/*\n" ++
        " * block comment with } and if(x)\n" ++
        " */\n" ++
        "let s: string = \"if(a) { else{ } \\\"escaped\\\"\";\n" ++
        "let c: u8 = '{';\n" ++
        "let ml =\n" ++
        "\\\\line 1 with if(x) {\n" ++
        "\\\\  line 2 preserved\n" ++
        ";\n" ++
        "zig {\n" ++
        "  const raw_zig = if(true) 1 else 2;\n" ++
        "    const keep_indent = raw_zig;\n" ++
        "}\n" ++
        "for(let i: i32 = 0; i < 3; i += 1) {\n" ++
        "// inline comment\n" ++
        "}\n" ++
        "}\n";
    const fmt2a = formatSource(alloc, input2)?;
    const fmt2b = formatSource(alloc, fmt2a.asSlice())?;
    assertEqStr(fmt2a.asSlice(), fmt2b.asSlice(), "formatter idempotent 2");
    assertTrue(std.mem.indexOf(u8, fmt2a.asSlice(), "    let s: string = \"if(a) { else{ } \\\"escaped\\\"\";") != null, "string preserved");
    assertTrue(std.mem.indexOf(u8, fmt2a.asSlice(), "  const raw_zig = if(true) 1 else 2;") != null, "zig raw line 1 preserved");
    assertTrue(std.mem.indexOf(u8, fmt2a.asSlice(), "    const keep_indent = raw_zig;") != null, "zig raw line 2 preserved");
    assertTrue(std.mem.indexOf(u8, fmt2a.asSlice(), "    for (let i: i32 = 0; i < 3; i += 1) {") != null, "for spacing normalized");
    assertTrue(std.mem.indexOf(u8, fmt2a.asSlice(), "    \\\\  line 2 preserved") != null, "multiline string preserved");

    // 3. Blank line collapsing + shouldSkipDir
    const input3 = "fn a() {}\n\n\n\nfn b() {}   ";
    const expected3 = "fn a() {}\n\nfn b() {}\n";
    const fmt3 = formatSource(alloc, input3)?;
    assertEqStr(fmt3.asSlice(), expected3, "blank line collapsing");
    assertTrue(shouldSkipDir(".cap") && shouldSkipDir("vendor") && !shouldSkipDir("src"), "shouldSkipDir");
}

pub fn main()! {
    let dba: std.heap.DebugAllocator(.{}) = .{};
    const alloc = dba.allocator();

    testLimits(alloc)?;
    testLexerBasicAndKeywords(alloc)?;
    testLexerLiteralsAndSpecialIdents(alloc)?;
    testLexerMultilineAndOperators(alloc)?;
    testDiagnosticsBriefJsonAndFix(alloc)?;
    testStrictAndStrictRaii(alloc)?;
    testFormatter(alloc)?;

    const leak_status = dba.deinit();
    assertTrue(leak_status == .ok, "DebugAllocator zero memory leaks");
    std.debug.print("PASS: cpc_cp Phase 0 (limits + lexer + diagnostic + strict + formatter) — 0 leaks!\n", .{});
}
