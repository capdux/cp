// Tests for protobuf-support (crates.io/protobuf-support@3.7.2)
const std = @import("std");
import {
    Loc,
    ParserLanguage,
    StrLit,
    TokenKind,
    Lexer,
    Tokenizer,
    jsonName,
    escapeBytes,
    quoteBytes,
    decodeStrLitBytes,
    decodeStrLitUtf8,
    formatProtobufFloat,
    parseProtobufFloat,
    negU64,
    TopoNode,
    toposort,
} from "protobuf-support";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. jsonName
    const j1 = try jsonName(alloc, "foo_bar_baz");
    defer alloc.free(j1);
    if (!std.mem.eql(u8, j1, "fooBarBaz")) return error.JsonNameMismatch;

    const j2 = try jsonName(alloc, "_leading_underscore");
    defer alloc.free(j2);
    if (!std.mem.eql(u8, j2, "LeadingUnderscore")) return error.JsonNameMismatch2;

    // 2. escapeBytes / quoteBytes / decodeStrLitBytes / decodeStrLitUtf8
    const esc1 = try escapeBytes(alloc, "a\r\n\t '\"\\");
    defer alloc.free(esc1);
    if (!std.mem.eql(u8, esc1, "a\\r\\n\\t \\'\\\"\\\\")) return error.EscapeMismatch;

    const esc2 = try escapeBytes(alloc, "你好");
    defer alloc.free(esc2);
    if (!std.mem.eql(u8, esc2, "\\344\\275\\240\\345\\245\\275")) return error.EscapeUtf8Mismatch;

    const dec_utf8 = try decodeStrLitUtf8(alloc, StrLit.init(esc2));
    defer alloc.free(dec_utf8);
    if (!std.mem.eql(u8, dec_utf8, "你好")) return error.DecodeUtf8Mismatch;

    const dec_hex = try decodeStrLitBytes(alloc, StrLit.init("aaa\\x01\\xCDbbb"));
    defer alloc.free(dec_hex);
    const expected_hex = "aaa\x01\xcdbbb";
    if (!std.mem.eql(u8, dec_hex, expected_hex)) return error.DecodeHexMismatch;

    const quoted = try quoteBytes(alloc, "hi");
    defer alloc.free(quoted);
    if (!std.mem.eql(u8, quoted, "\"hi\"")) return error.QuoteMismatch;

    // 3. float & int helpers
    const f_str = try formatProtobufFloat(alloc, 10.0);
    defer alloc.free(f_str);
    if (!std.mem.eql(u8, f_str, "10")) return error.FloatFormatMismatch;
    if (!std.math.isNan(try parseProtobufFloat("nan"))) return error.FloatNanMismatch;
    if (!std.math.isInf(try parseProtobufFloat("inf"))) return error.FloatInfMismatch;
    if ((try parseProtobufFloat("3.25")) != 3.25) return error.FloatValMismatch;

    if ((try negU64(42)) != -42) return error.NegMismatch;
    if ((try negU64(0x8000_0000_0000_0000)) != std.math.minInt(i64)) return error.NegMinMismatch;

    // 4. Protobuf Tokenizer (comments, idents, ints, floats, strings, symbols)
    const proto_src =
        \\// header comment
        \\syntax = "proto3";
        \\/* block */
        \\message Foo {
        \\  int32 id = 0x10;
        \\  double ratio = 1.5e2;
        \\  string name = "hello " "world";
        \\}
    ;
    let tok = Tokenizer.init(proto_src, .Proto);
    defer tok.deinit(alloc);

    try tok.nextIdentExpectEq(alloc, "syntax");
    try tok.nextSymbolExpectEq(alloc, '=');
    const syntax_lit = try tok.nextStrLit(alloc);
    defer alloc.free(syntax_lit.escaped);
    if (!std.mem.eql(u8, syntax_lit.escaped, "proto3")) return error.SyntaxLitMismatch;
    try tok.nextSymbolExpectEq(alloc, ';');

    try tok.nextIdentExpectEq(alloc, "message");
    const msg_name = try tok.nextIdent(alloc);
    defer alloc.free(msg_name);
    if (!std.mem.eql(u8, msg_name, "Foo")) return error.MsgNameMismatch;
    try tok.nextSymbolExpectEq(alloc, '{');

    try tok.nextIdentExpectEq(alloc, "int32");
    const f1 = try tok.nextIdent(alloc);
    defer alloc.free(f1);
    try tok.nextSymbolExpectEq(alloc, '=');
    const v1 = try tok.nextIntLit(alloc);
    if (v1 != 16) return error.HexIntMismatch;
    try tok.nextSymbolExpectEq(alloc, ';');

    try tok.nextIdentExpectEq(alloc, "double");
    const f2 = try tok.nextIdent(alloc);
    defer alloc.free(f2);
    try tok.nextSymbolExpectEq(alloc, '=');
    const v2 = try tok.nextFloatLit(alloc);
    if (v2 != 150.0) return error.FloatLitMismatch;
    try tok.nextSymbolExpectEq(alloc, ';');

    try tok.nextIdentExpectEq(alloc, "string");
    const f3 = try tok.nextIdent(alloc);
    defer alloc.free(f3);
    try tok.nextSymbolExpectEq(alloc, '=');
    const v3 = try tok.nextStrLit(alloc);
    defer alloc.free(v3.escaped);
    if (!std.mem.eql(u8, v3.escaped, "hello world")) return error.ConcatStrMismatch;
    try tok.nextSymbolExpectEq(alloc, ';');
    try tok.nextSymbolExpectEq(alloc, '}');
    if (!(try tok.syntaxEof(alloc))) return error.ExpectedEof;

    // 5. JSON number tokenization
    let jtok = Tokenizer.init("-12.34e+5", .Json);
    defer jtok.deinit(alloc);
    if (!(try jtok.lookaheadIsJsonNumber(alloc))) return error.ExpectedJsonNum;
    const jnum = try jtok.nextSome(alloc);
    defer jnum.deinit(alloc);
    if (!std.mem.eql(u8, jnum.text, "-12.34e+5")) return error.JsonNumMismatch;

    // 6. Topological sort + cycle detection
    const d1: [2][]const u8 = ["2", "3"];
    const d2: [1][]const u8 = ["3"];
    const d3: [0][]const u8 = [];
    const nodes: [3]TopoNode = [
        TopoNode { key: "1", deps: &d1 },
        TopoNode { key: "2", deps: &d2 },
        TopoNode { key: "3", deps: &d3 },
    ];
    const sorted = try toposort(alloc, &nodes);
    defer alloc.free(sorted);
    if (sorted.len != 3) return error.TopoLenMismatch;
    if (!std.mem.eql(u8, sorted[0], "3") || !std.mem.eql(u8, sorted[1], "2") || !std.mem.eql(u8, sorted[2], "1")) {
        return error.TopoOrderMismatch;
    }

    const c1: [1][]const u8 = ["2"];
    const c2: [1][]const u8 = ["1"];
    const cyc_nodes: [2]TopoNode = [
        TopoNode { key: "1", deps: &c1 },
        TopoNode { key: "2", deps: &c2 },
    ];
    let got_cycle = false;
    * = toposort(alloc, &cyc_nodes) catch {
        got_cycle = true;
    };
    if (!got_cycle) return error.ExpectedCycle;
}
