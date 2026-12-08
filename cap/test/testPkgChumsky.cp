// Comprehensive tests for packages/chumsky (crates.io/chumsky@0.14.2)
const std = @import("std");
import {
    SimpleSpan,
    Spanned,
    SourceMap,
    SpanContextRegistry,
    Either,
    MaybeRef,
    MaybeMut,
    CowStr,
    ParseMode,
    ParserExtra,
    ParseValue,
    EmptyErr,
    Cheap,
    Simple,
    RichPattern,
    RichReason,
    Rich,
    ErrorBag,
    SimpleState,
    RollbackState,
    TruncateState,
    ParserState,
    DebugNode,
    Input,
    StrInput,
    SliceInput,
    Stream,
    ChunkedStream,
    RepeatBounds,
    ContainerKind,
    Seq,
    ParserEngine,
    Parser,
    ParseResult,
    endOfInput,
    empty,
    anyToken,
    just,
    justByte,
    oneOf,
    oneOfRange,
    noneOf,
    choice,
    group,
    custom,
    mapParseI64,
    tryMapParseI64,
    foldAddInt,
    repeated,
    separatedBy,
    boxed,
    memoised,
    labelled,
    iterParser,
    counted,
    nestedIn,
    BalancedSliceParser,
    viaParser,
    skipUntil,
    nestedDelimiters,
    defaultRecoveryFallback,
    Recursive,
    Pratt,
    infix,
    prefix,
    postfix,
    assocLeft,
    assocRight,
    whitespace,
    inlineWhitespace,
    newline,
    digits,
    int,
    ident,
    unicodeIdent,
    keyword,
    quotedString,
    lineComment,
    blockComment,
    semanticIndentation,
    beU16,
    leU16,
    beU32,
    leU32,
    signedInt,
    floatLiteral,
    hexLiteral,
    regex,
    RegexEngine,
    RegexFlags,
    ExtensionRegistry,
    ExtDescriptor,
    Lexer,
    LexerConfig,
    KeywordDef,
    OperatorDef,
    TOK_IDENT,
    TOK_INT,
    TOK_INDENT,
    TOK_DEDENT,
    DiagnosticRenderer,
    RenderConfig,
    editDistance,
    suggestClosest,
    ByteSet,
    KeywordTrie,
    GrammarAnalyzer,
    AstArena,
    PredictionTable,
    EbnfGrammar,
    BinaryCursor,
    parseTlvStream,
    parseIndentBlocks,
    parseTokenTrees,
    IncrementalParser,
    buildJsonParser,
    buildCalcParser,
    buildSExprParser,
    parseCsv,
    parseIni,
    parseSemVer,
    GlobPattern,
    parseUri,
    parseDuration,
    buildBoolExprParser,
} from "../../packages/chumsky/src/index.cp";

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED:\n  actual:   '{s}'\n  expected: '{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn isPositiveInt(v: ParseValue): bool {
    return (v.asInt() ?? 0) > 0;
}

fn testSpansEitherErrors(alloc: std.mem.Allocator): !void {
    const s1 = SimpleSpan.new(2, 6);
    const s2 = SimpleSpan.new(4, 10);
    try assertTrue(s1.len() == 4);
    try assertTrue(s1.contains(3) && !s1.contains(6));
    try assertTrue(s1.overlaps(s2));
    const u = s1.unionWith(s2);
    try assertTrue(u.start == 2 && u.end == 10);
    const inter = s1.intersection(s2).?;
    try assertTrue(inter.start == 4 && inter.end == 6);

    let sm = try SourceMap.initNamed(alloc, "test.cp", "alpha\nbeta\ngamma");
    defer sm.deinit(alloc);
    try assertTrue(sm.lineCount() == 3);
    const lc = sm.lineCol(8);
    try assertTrue(lc.line == 2 && lc.col == 3);
    try assertEqStr(sm.lineText(2).?, "beta");

    const e_left = Either(i32, string).left(42);
    try assertTrue(e_left.isLeft() && e_left.unwrapLeft() == 42);
    const e_flipped = e_left.flip();
    try assertTrue(e_flipped.isRight() && e_flipped.unwrapRight() == 42);

    let x: i32 = 10;
    const mr = MaybeRef(i32).fromVal(99);
    try assertTrue(mr.get() == 99);
    let mm = MaybeMut(i32).fromVal(x);
    mm.set(25);
    try assertTrue(mm.get() == 25);

    // Rich error merging (furthest span wins; same span unions expected)
    let r1 = try Rich.expectedOne(alloc, RichPattern.token("+"), RichPattern.byte('x'), SimpleSpan.new(5, 6));
    defer r1.deinit(alloc);
    let r2 = try Rich.expectedOne(alloc, RichPattern.token("-"), RichPattern.byte('x'), SimpleSpan.new(5, 6));
    defer r2.deinit(alloc);
    try r1.mergeWith(alloc, r2);
    try assertTrue(r1.expectedItems().len == 2);
    try r1.pushContext(alloc, RichPattern.label("expression"), SimpleSpan.new(0, 6));
    const formatted = try r1.format(alloc);
    defer alloc.free(formatted);
    try assertTrue(std.mem.indexOf(u8, formatted, "expression") != null);

    const renderer = DiagnosticRenderer.init(RenderConfig.plain());
    const rendered = try renderer.renderRich(alloc, r1, sm);
    defer alloc.free(rendered);
    try assertTrue(std.mem.indexOf(u8, rendered, "test.cp:") != null);

    try assertTrue(editDistance("kitten", "sitting") == 3);
    const kws: [3]string = ["return", "struct", "switch"];
    try assertEqStr(suggestClosest("retrn", kws[0..3], 2).?, "return");

    // RollbackState & TruncateState
    let rb = RollbackState(i32).init(1);
    defer rb.deinit(alloc);
    const cp0 = try rb.save(alloc);
    rb.set(99);
    try assertTrue(rb.get() == 99);
    rb.rewind(cp0);
    try assertTrue(rb.get() == 1);

    let ts = TruncateState(u8).init();
    defer ts.deinit(alloc);
    try ts.push(alloc, 'a');
    const tcp = ts.save();
    try ts.push(alloc, 'b');
    ts.rewind(tcp);
    try assertTrue(ts.len() == 1);
}

fn testPrimitivesAndCombinators(alloc: std.mem.Allocator): !void {
    let eng = ParserEngine.init(alloc);
    defer eng.deinit();

    // just + then + map + delimitedBy + separatedBy
    const raw_int = try int(*eng, 10);
    const p_int = try raw_int.map(mapParseI64);
    const raw_comma = try justByte(*eng, ',');
    const p_comma = try raw_comma.padded();
    const p_sep = try separatedBy(p_int, p_comma).atLeast(1).collectList();
    const p_lb = try justByte(*eng, '[');
    const p_rb = try justByte(*eng, ']');
    const p_list = try p_sep.delimitedBy(p_lb, p_rb);

    let res = try p_list.parse("[10, 20, 30]");
    defer res.deinit(alloc);
    try assertTrue(res.isOk());
    const items = res.getOutput().?.asList().?;
    try assertTrue(items.len == 3);
    try assertTrue(items[0].asInt().? == 10 && items[1].asInt().? == 20 && items[2].asInt().? == 30);

    // Check mode (zero-output syntax validation)
    let chk = try p_list.check("[1, 2, 3]");
    defer chk.deinit(alloc);
    try assertTrue(chk.isOk());

    // Failure case with Rich error
    let bad = try p_list.parse("[1, x]");
    defer bad.deinit(alloc);
    try assertTrue(!bad.hasOutput() && bad.hasErrors());

    // orElse, orNot, filter, foldl, slice, spanned, memoised, labelled
    const p_pos = try p_int.filter(isPositiveInt);
    let r_pos = try p_pos.parse("42");
    defer r_pos.deinit(alloc);
    try assertTrue(r_pos.isOk() && r_pos.getOutput().?.asInt().? == 42);

    let r_zero = try p_pos.parse("0");
    defer r_zero.deinit(alloc);
    try assertTrue(!r_zero.isOk());

    // foldl: sum of `+ N` terms
    const raw_plus = try justByte(*eng, '+');
    const p_plus = try raw_plus.padded();
    const p_plus_num = try p_plus.ignoreThen(p_int);
    const p_sum = try p_int.foldl(p_plus_num, foldAddInt);
    let r_sum = try p_sum.parse("1 + 2 + 3 + 4");
    defer r_sum.deinit(alloc);
    try assertTrue(r_sum.isOk() && r_sum.getOutput().?.asInt().? == 10);

    // Recovery viaParser
    const raw_ident = try ident(*eng);
    const p_fallback = try raw_ident.to(.Int(-1));
    const p_rec = try p_int.recoverVia(p_fallback);
    let r_rec = try p_rec.parse("oops");
    defer r_rec.deinit(alloc);
    try assertTrue(r_rec.hasOutput() && r_rec.hasErrors());
    try assertTrue(r_rec.getOutput().?.asInt().? == -1);

    // IterParser: count, fold, partition
    const p_int_pad = try p_int.padded();
    const ip = iterParser(p_int_pad);
    try assertTrue((try ip.countStr(alloc, "1 2 3 4")) == 4);
    let folded = (try ip.foldStr(alloc, "5 10 15", .Int(0), foldAddInt)).?;
    defer folded.deinit(alloc);
    try assertTrue(folded.asInt().? == 30);
}

fn testPrattJsonSExprAndBinary(alloc: std.mem.Allocator): !void {
    let eng = ParserEngine.init(alloc);
    defer eng.deinit();

    // Pratt arithmetic calculator
    const calc = try buildCalcParser(*eng);
    let c1 = try calc.parse("2 + 3 * 4");
    defer c1.deinit(alloc);
    try assertTrue(c1.isOk() && c1.getOutput().?.asInt().? == 14);

    let c2 = try calc.parse("2 ^ 3 ^ 2");
    defer c2.deinit(alloc);
    try assertTrue(c2.isOk() && c2.getOutput().?.asInt().? == 512);

    let c3 = try calc.parse("-(3 + 2) + 5!");
    defer c3.deinit(alloc);
    try assertTrue(c3.isOk() && c3.getOutput().?.asInt().? == 115);

    // Boolean logic Pratt parser
    const bcalc = try buildBoolExprParser(*eng);
    let b1 = try bcalc.parse("not false and (true or false)");
    defer b1.deinit(alloc);
    try assertTrue(b1.isOk() && b1.getOutput().?.asBool().? == true);

    // Recursive RFC 8259 JSON parser
    const json_p = try buildJsonParser(*eng);
    let j1 = try json_p.parse("{\"name\": \"chumsky\", \"nums\": [1, 2, 3], \"ok\": true}");
    defer j1.deinit(alloc);
    try assertTrue(j1.isOk());

    // Recursive S-Expression parser
    const sexpr_p = try buildSExprParser(*eng);
    let sx = try sexpr_p.parse("(define (sq x) (* x x))");
    defer sx.deinit(alloc);
    try assertTrue(sx.isOk());

    // Grammar static analyzer & LL(1) prediction table
    let report = try GrammarAnalyzer.analyze(alloc, eng, calc.getId());
    defer report.deinit(alloc);
    try assertTrue(report.isValid() && report.pratt_nodes >= 1);

    let pred = try PredictionTable.compute(alloc, eng);
    defer pred.deinit(alloc);
    try assertTrue(pred.len() == eng.nodeCount());

    // Binary number parsers & BinaryCursor
    const p_be16 = try beU16(*eng);
    const be_bytes: [2]u8 = [0x12, 0x34];
    let bn = try p_be16.parseBytes(be_bytes[0..2]);
    defer bn.deinit(alloc);
    try assertTrue(bn.isOk() && bn.getOutput().?.asUInt().? == 0x1234);

    const bin_data: [6]u8 = [0xAA, 0x55, 0xAC, 0x02, 'h', 0];
    let cur = BinaryCursor.init(bin_data[0..6]);
    try assertTrue(cur.readBits(4).? == 0xA);
    try assertTrue(cur.readBits(4).? == 0xA);
    try assertTrue(cur.readU8().? == 0x55);
    try assertTrue(cur.readVarintU64().? == 300);
    try assertEqStr(cur.readCString().?, "h");
}

fn testRegexLexerEbnfFormats(alloc: std.mem.Allocator): !void {
    // RegexEngine
    const re = RegexEngine.compile("^(foo|bar)[0-9]+$");
    try assertTrue(re.isFullMatch("foo42"));
    try assertTrue(re.isFullMatch("bar7"));
    try assertTrue(!re.isFullMatch("baz9"));

    // Lexer + TokenTree
    const kw_defs: [1]KeywordDef = [KeywordDef.init("fn", 100)];
    const op_defs: [1]OperatorDef = [OperatorDef.init("->", 101)];
    const lx = Lexer.init(LexerConfig.defaultConfig().withKeywords(kw_defs[0..1]).withOperators(op_defs[0..1]));
    let lex_res = try lx.tokenize(alloc, "fn add(a, b) -> (a + b)");
    defer lex_res.deinit(alloc);
    try assertTrue(!lex_res.hasErrors() && lex_res.len() >= 8);

    let tt = try parseTokenTrees(alloc, lex_res.spanned.items);
    defer tt.deinit(alloc);
    try assertTrue(!tt.hasErrors() && tt.len() >= 4);

    // EBNF dynamic grammar compiler
    let ebnf = (try EbnfGrammar.parse(alloc, "digit = '0'..'9'; num = digit+;")).?;
    defer ebnf.deinit(alloc);
    let eng2 = ParserEngine.init(alloc);
    defer eng2.deinit();
    const compiled = (try ebnf.compile(alloc, *eng2, "num")).?;
    let er = try compiled.parse("98765");
    defer er.deinit(alloc);
    try assertTrue(er.isOk());

    // CSV, INI, SemVer, Glob, URI, Duration, ByteSet, KeywordTrie
    let csv = try parseCsv(alloc, "a,b,c\n1,\"two,2\",3\n", ',');
    defer csv.deinit(alloc);
    try assertTrue(csv.rowCount() == 2);
    try assertEqStr(csv.cell(1, 1).?, "two,2");

    let ini = try parseIni(alloc, "[server]\nhost = 127.0.0.1\nport = 8080\n");
    defer ini.deinit(alloc);
    try assertEqStr(ini.get("server", "host").?, "127.0.0.1");

    const sv = parseSemVer("0.14.2-alpha.1+build.9").?;
    try assertTrue(sv.major == 0 && sv.minor == 14 && sv.patch == 2);
    try assertEqStr(sv.pre, "alpha.1");

    let glob = try GlobPattern.compile(alloc, "src/**/*.cp");
    defer glob.deinit(alloc);
    try assertTrue(glob.matches("src/parser/core.cp"));
    try assertTrue(!glob.matches("src/parser/core.rs"));

    const uri = parseUri("https://codeberg.org:443/zesterer/chumsky?ref=main#top").?;
    try assertEqStr(uri.scheme, "https");
    try assertEqStr(uri.host, "codeberg.org");
    try assertTrue(uri.port.? == 443);

    const dur = parseDuration("1h30m").?;
    try assertTrue(dur.asSecs() == 5400);

    const bs = ByteSet.asciiDigits();
    try assertTrue(bs.contains('5') && !bs.contains('a') && bs.count() == 10);

    let trie = KeywordTrie.init();
    defer trie.deinit(alloc);
    try trie.insert(alloc, "for", 1);
    try trie.insert(alloc, "forall", 2);
    try assertTrue(trie.matchKeyword("forall x", 0).?.tag == 2);
    try assertTrue(trie.matchKeyword("format", 0) == null);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testSpansEitherErrors(alloc);
    try testPrimitivesAndCombinators(alloc);
    try testPrattJsonSExprAndBinary(alloc);
    try testRegexLexerEbnfFormats(alloc);
    std.debug.print("PASS: testPkgChumsky\n", .{});
}
