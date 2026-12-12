// cap/test/testPkgCraneliftIsle.cp — Comprehensive tests for cranelift-isle@0.138.1
import { test, expect } from "cap:test";
import {
    Prefix,
    Pos,
    LineMap,
    NamedSource,
    replacePrefixes,
    Files,
    Span,
    ErrorKind,
    IsleError,
    Errors,
    DisjointSets,
    StableSet,
    StableMap,
    TokenKind,
    Token,
    Lexer,
    DefKind,
    deinitDefs,
    parse,
    parseWithoutPos,
    lookupSpecOp,
    IntType,
    TYPE_ID_U32,
    TYPE_ID_BOOL,
    BUILTIN_TYPE_COUNT,
    TypeEnv,
    TermEnv,
    buildTrie,
    checkOverlap,
    checkRecursion,
    serialize,
    CodegenOptions,
    codegen,
    rustIntLiteral,
    printDefs,
    compile,
    compileSources,
} from "cranelift-isle";

const std = @import("std");

test("cranelift-isle: Files, LineMap, Pos, and Prefix replacement", () => {
    const alloc = std.testing.allocator;

    let lm_empty = try LineMap.fromStr(alloc, "");
    defer lm_empty.deinit(alloc);
    expect(lm_empty.len()).toBe(@as(usize, 0));
    expect(lm_empty.line(0)).toBe(@as(usize, 0));
    expect(lm_empty.line(100)).toBe(@as(usize, 0));

    let lm = try LineMap.fromStr(alloc, "line 0\nline 1\nline 2");
    defer lm.deinit(alloc);
    expect(lm.len()).toBe(@as(usize, 2));
    expect(lm.at(0)).toBe(@as(usize, 7));
    expect(lm.at(1)).toBe(@as(usize, 14));
    expect(lm.line(0)).toBe(@as(usize, 0));
    expect(lm.line(6)).toBe(@as(usize, 0));
    expect(lm.line(7)).toBe(@as(usize, 1));
    expect(lm.line(100)).toBe(@as(usize, 2));

    let prefixes: [1]Prefix = .{Prefix.init("/abs/src/", "<src>/")};
    const replaced = try replacePrefixes(alloc, &prefixes, "/abs/src/lower.isle");
    defer alloc.free(replaced);
    expect(std.mem.eql(u8, replaced, "<src>/lower.isle")).toBe(true);

    let sources: [1]NamedSource = .{NamedSource.init("lower.isle", "line0\nline1\n")};
    let files = try Files.fromNamesAndContents(alloc, &sources);
    defer files.deinit(alloc);
    expect(files.len()).toBe(@as(usize, 1));
    expect(std.mem.eql(u8, files.fileName(0).?, "lower.isle")).toBe(true);

    const p = Pos.new(0, 8);
    const pp = try p.prettyPrintLine(alloc, &files);
    defer alloc.free(pp);
    expect(std.mem.eql(u8, pp, "lower.isle line 1")).toBe(true);
});

test("cranelift-isle: Lexer tokens, nested block comments, symbols, and integer literals", () => {
    const alloc = std.testing.allocator;
    const src = ";; comment\n; another\r\n   \t(one two (; block ;) 23 (; nested (; block ;) ;) -568 0x10 0b1010 @)\n";
    const init_res = try Lexer.init(alloc, 0, src);
    expect(init_res.ok).toBe(true);
    let lexer = init_res.lexer.?;
    defer lexer.deinit(alloc);

    let kinds = std.ArrayListUnmanaged(TokenKind).empty;
    defer kinds.deinit(alloc);
    let ints = std.ArrayListUnmanaged(i128).empty;
    defer ints.deinit(alloc);

    while (true) {
        let next_res = try lexer.next(alloc);
        expect(next_res.ok).toBe(true);
        if (next_res.item != null) {
            defer next_res.item.?.deinit(alloc);
            const tok_kind = next_res.item.?.token.kind;
            try kinds.append(alloc, tok_kind);
            if (tok_kind == .Int) {
                try ints.append(alloc, next_res.item.?.token.int_val);
            }
        } else {
            break;
        }
    }

    // ( one two 23 -568 0x10 0b1010 @ ) => 9 tokens
    expect(kinds.items.len).toBe(@as(usize, 9));
    expect(kinds.items[0] == .LParen).toBe(true);
    expect(kinds.items[1] == .Symbol).toBe(true);
    expect(kinds.items[7] == .At).toBe(true);
    expect(kinds.items[8] == .RParen).toBe(true);

    expect(ints.items.len).toBe(@as(usize, 4));
    expect(ints.items[0]).toBe(@as(i128, 23));
    expect(ints.items[1]).toBe(@as(i128, -568));
    expect(ints.items[2]).toBe(@as(i128, 16));
    expect(ints.items[3]).toBe(@as(i128, 10));
});

test("cranelift-isle: DisjointSets merge, find, inSameSet, and removeSetOf", () => {
    const alloc = std.testing.allocator;
    let sets = DisjointSets<u16>.empty();
    defer sets.deinit(alloc);

    expect(sets.isEmpty()).toBe(true);
    try sets.merge(alloc, 1, 2);
    try sets.merge(alloc, 1, 3);
    try sets.merge(alloc, 2, 4);
    try sets.merge(alloc, 5, 6);

    expect(sets.len()).toBe(@as(usize, 6));
    expect(sets.inSameSet(2, 3)).toBe(true);
    expect(sets.inSameSet(1, 4)).toBe(true);
    expect(sets.inSameSet(3, 4)).toBe(true);
    expect(sets.inSameSet(4, 5)).toBe(false);
    expect(sets.findMut(10) == null).toBe(true);

    let removed = try sets.removeSetOf(alloc, 4);
    defer removed.deinit(alloc);
    expect(removed.items.len).toBe(@as(usize, 4));
    expect(removed.items[0]).toBe(@as(u16, 1));
    expect(removed.items[1]).toBe(@as(u16, 2));
    expect(removed.items[2]).toBe(@as(u16, 3));
    expect(removed.items[3]).toBe(@as(u16, 4));
    expect(sets.len()).toBe(@as(usize, 2));
});

test("cranelift-isle: Parser & Printer round-trip for types, decls, extractors, rules, externs, converters", () => {
    const alloc = std.testing.allocator;
    const src =
        "(type UImm8 (primitive UImm8))\n" ++
        "(type Expr (enum (Const (val u32)) (Add (lhs Expr) (rhs Expr))))\n" ++
        "(decl simplify (Expr) Expr)\n" ++
        "(decl pure add_u32 (u32 u32) u32)\n" ++
        "(extern constructor add_u32 ctor_add_u32)\n" ++
        "(rule 1 (simplify (Expr.Add (Expr.Const a) (Expr.Const b))) (Expr.Const (add_u32 a b)))\n" ++
        "(rule 0 (simplify x) x)\n";

    const lex_res = try Lexer.init(alloc, 0, src);
    expect(lex_res.ok).toBe(true);
    let parse_res = try parse(alloc, lex_res.lexer.?);
    defer parse_res.deinit(alloc);
    expect(parse_res.ok).toBe(true);
    expect(parse_res.defs.items.len).toBe(@as(usize, 7));
    expect(parse_res.defs.items[0].kind == .Type).toBe(true);
    expect(parse_res.defs.items[1].kind == .Type).toBe(true);
    expect(parse_res.defs.items[2].kind == .Decl).toBe(true);
    expect(parse_res.defs.items[4].kind == .Extern).toBe(true);
    expect(parse_res.defs.items[5].kind == .Rule).toBe(true);
    expect(parse_res.defs.items[5].rule.prio.?).toBe(@as(i64, 1));

    const printed = try printDefs(alloc, parse_res.defs.items, 80);
    defer alloc.free(printed);
    expect(std.mem.indexOf(u8, printed, "(type UImm8 (primitive UImm8))") != null).toBe(true);
    expect(std.mem.indexOf(u8, printed, "(extern constructor add_u32 ctor_add_u32)") != null).toBe(true);
});

test("cranelift-isle: Sema TypeEnv, TermEnv, Trie, Serialize, and Codegen end-to-end", () => {
    const alloc = std.testing.allocator;
    const src =
        "(type Expr (enum (Zero) (Const (val u32)) (Add (lhs u32) (rhs u32))))\n" ++
        "(decl lower (Expr) u32)\n" ++
        "(decl pure add_u32 (u32 u32) u32)\n" ++
        "(extern constructor add_u32 ctor_add_u32)\n" ++
        "(rule (lower (Expr.Zero)) 0)\n" ++
        "(rule (lower (Expr.Const v)) v)\n" ++
        "(rule (lower (Expr.Add a b)) (add_u32 a b))\n";

    let sources: [1]NamedSource = .{NamedSource.init("test.isle", src)};
    const opts = CodegenOptions.defaultOptions();
    let res = try compileSources(alloc, &sources, &opts);
    defer res.deinit(alloc);

    expect(res.ok).toBe(true);
    const code = res.codeSlice();
    expect(std.mem.indexOf(u8, code, "// GENERATED BY ISLE. DO NOT EDIT!") != null).toBe(true);
    expect(std.mem.indexOf(u8, code, "pub trait Context") != null).toBe(true);
    expect(std.mem.indexOf(u8, code, "fn ctor_add_u32(&mut self, arg0: u32, arg1: u32) -> u32;") != null).toBe(true);
    expect(std.mem.indexOf(u8, code, "pub enum Expr") != null).toBe(true);
    expect(std.mem.indexOf(u8, code, "pub fn constructor_lower<C: Context>") != null).toBe(true);
    expect(std.mem.indexOf(u8, code, "C::ctor_add_u32(ctx,") != null).toBe(true);
});

test("cranelift-isle: Overlap detection, recursion check, and rustIntLiteral", () => {
    const alloc = std.testing.allocator;

    // Overlap error: two rules with identical priority matching overlapping inputs.
    const overlap_src =
        "(decl f (u32) u32)\n" ++
        "(rule (f x) x)\n" ++
        "(rule (f 0) 1)\n";
    let ov_sources: [1]NamedSource = .{NamedSource.init("overlap.isle", overlap_src)};
    const opts = CodegenOptions.defaultOptions();
    let ov_res = try compileSources(alloc, &ov_sources, &opts);
    defer ov_res.deinit(alloc);
    expect(ov_res.ok).toBe(false);
    expect(ov_res.errors.len() > 0).toBe(true);
    expect(ov_res.errors.errors.items[0].kind == .OverlapError).toBe(true);

    // Recursion error: recursive term without `rec` attribute.
    const rec_src =
        "(decl loop_fn (u32) u32)\n" ++
        "(rule (loop_fn x) (loop_fn x))\n";
    let rec_sources: [1]NamedSource = .{NamedSource.init("rec.isle", rec_src)};
    let rec_res = try compileSources(alloc, &rec_sources, &opts);
    defer rec_res.deinit(alloc);
    expect(rec_res.ok).toBe(false);
    expect(rec_res.errors.len() > 0).toBe(true);
    expect(rec_res.errors.errors.items[0].kind == .RecursionError).toBe(true);

    // Recursion allowed when `rec` is present.
    const rec_ok_src =
        "(decl rec loop_ok (u32) u32)\n" ++
        "(rule 1 (loop_ok 0) 0)\n" ++
        "(rule 0 (loop_ok x) (loop_ok x))\n";
    let rec_ok_sources: [1]NamedSource = .{NamedSource.init("rec_ok.isle", rec_ok_src)};
    let rec_ok_res = try compileSources(alloc, &rec_ok_sources, &opts);
    defer rec_ok_res.deinit(alloc);
    expect(rec_ok_res.ok).toBe(true);

    // rustIntLiteral wrapping semantics.
    const u8_lit = try rustIntLiteral(alloc, IntType.U8, -2);
    defer alloc.free(u8_lit);
    expect(std.mem.eql(u8, u8_lit, "0xfe_u8")).toBe(true);

    const i8_lit = try rustIntLiteral(alloc, IntType.I8, 255);
    defer alloc.free(i8_lit);
    expect(std.mem.eql(u8, i8_lit, "-1_i8")).toBe(true);

    const u64_lit = try rustIntLiteral(alloc, IntType.U64, 5);
    defer alloc.free(u64_lit);
    expect(std.mem.eql(u8, u64_lit, "0x5_u64")).toBe(true);
});
