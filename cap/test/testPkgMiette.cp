// Comprehensive test suite for miette@7.6.0 (pure CP port of crates.io/miette)
const std = @import("std");
import {
    VERSION,
    MIETTE_VERSION,
    Severity,
    SourceOffset,
    SourceSpan,
    LabeledSpan,
    MietteSpanContents,
    MietteError,
    MietteErrorKind,
    SourceCodeError,
    NamedSource,
    StringSource,
    ByteSliceSource,
    SourceCode,
    LineIndex,
    MietteDiagnostic,
    DiagnosticChain,
    Chain,
    RelatedIter,
    GraphicalTheme,
    ThemeCharacters,
    ThemeStyles,
    RgbColors,
    Style,
    Highlighter,
    BlankHighlighter,
    SyntectHighlighter,
    HighlightTheme,
    LanguageKind,
    TokenKind,
    GraphicalReportHandler,
    NarratableReportHandler,
    JSONReportHandler,
    DebugReportHandler,
    MietteHandler,
    MietteHandlerOpts,
    Report,
    WrapErr,
    Context,
    IntoDiagnostic,
    PanicHook,
    PanicLocation,
    setHook,
    setHandlerHook,
    isHookInstalled,
    resetHook,
    setPanicHook,
    isPanicHookInstalled,
    miette,
    diagnostic,
    renderGraphical,
    renderGraphicalAscii,
    renderNarratable,
    renderJson,
    renderDebug,
} from "../../packages/miette/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8): !void {
    if (!cond) {
        std.debug.print("ASSERTION FAILED: {s}\n", .{msg});
        return error.TestFailed;
    }
}

fn contains(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn testProtocolAndSpans(): !void {
    try assertTrue(std.mem.eql(u8, VERSION, "7.6.0"), "VERSION == 7.6.0");
    try assertTrue(std.mem.eql(u8, MIETTE_VERSION, "7.6.0"), "MIETTE_VERSION == 7.6.0");

    // Severity ordering & parsing
    try assertTrue(Severity.Advice.cmp(Severity.Warning) < 0, "Advice < Warning");
    try assertTrue(Severity.Warning.cmp(Severity.Error) < 0, "Warning < Error");
    try assertTrue(Severity.parse("Warning").?.equals(Severity.Warning), "parse Warning");
    try assertTrue(std.mem.eql(u8, Severity.Error.asLowerStr(), "error"), "error lower");

    // SourceOffset.fromLocation (upstream protocol.rs test vector)
    const src = "f\n\noo\r\nbar";
    try assertTrue(SourceOffset.fromLocation(src, 1, 1).offset() == 0, "loc 1:1 == 0");
    try assertTrue(SourceOffset.fromLocation(src, 1, 2).offset() == 1, "loc 1:2 == 1");
    try assertTrue(SourceOffset.fromLocation(src, 2, 1).offset() == 2, "loc 2:1 == 2");
    try assertTrue(SourceOffset.fromLocation(src, 3, 1).offset() == 3, "loc 3:1 == 3");
    try assertTrue(SourceOffset.fromLocation(src, 4, 1).offset() == 7, "loc 4:1 == 7");
    try assertTrue(SourceOffset.fromLocation(src, 5, 1).offset() == src.len, "out of range -> len");

    // SourceSpan geometry
    const sp1 = SourceSpan.fromRange(2, 6);
    const sp2 = SourceSpan.fromTuple(4, 5);
    try assertTrue(sp1.offset() == 2 && sp1.len() == 4 && sp1.end() == 6, "sp1 range");
    try assertTrue(sp1.overlaps(sp2), "sp1 overlaps sp2");
    const merged = sp1.merge(sp2);
    try assertTrue(merged.offset() == 2 && merged.end() == 9, "merged 2..9");
    const inter = sp1.intersect(sp2).?;
    try assertTrue(inter.offset() == 4 && inter.end() == 6, "intersect 4..6");

    // LabeledSpan builders
    const l1 = LabeledSpan.at(sp1, "bad token");
    try assertTrue(std.mem.eql(u8, l1.label().?, "bad token"), "l1 label");
    try assertTrue(!l1.primary(), "l1 not primary");
    const l2 = LabeledSpan.newPrimaryWithSpan("root cause", sp2);
    try assertTrue(l2.primary(), "l2 primary");

    // MietteError metadata
    const oob = MietteError.outOfBounds();
    try assertTrue(std.mem.eql(u8, oob.code(), "miette::span_out_of_bounds"), "oob code");
    try assertTrue(oob.help() != null, "oob has help");
}

fn testSourceAndLineIndex(alloc: std.mem.Allocator): !void {
    const code_txt = "foo\nbar\nbaz\n";
    const ss = StringSource.new(code_txt);
    const cont = try ss.readSpan(SourceSpan.fromTuple(4, 4), 0, 0);
    try assertTrue(std.mem.eql(u8, cont.data(), "bar\n"), "middle span data");
    try assertTrue(cont.line() == 1 && cont.column() == 0, "middle line=1 col=0");

    // CRLF handling
    const crlf = StringSource.new("foo\r\nbar\r\nbaz\r\n");
    const crlf_cont = try crlf.readSpan(SourceSpan.fromTuple(5, 5), 0, 0);
    try assertTrue(std.mem.eql(u8, crlf_cont.data(), "bar\r\n"), "crlf data");
    try assertTrue(crlf_cont.line() == 1, "crlf line=1");

    // Context lines via NamedSource
    const named = NamedSource.new("example.rs", "aaa\nfoo\nbar\nbaz\nzzz\n").withLanguage("Rust");
    const ctx_cont = try named.readSpanWithContext(SourceSpan.fromTuple(8, 3), 1, 1);
    try assertTrue(std.mem.eql(u8, ctx_cont.name().?, "example.rs"), "named source name");
    try assertTrue(std.mem.eql(u8, ctx_cont.language().?, "Rust"), "named source lang");
    try assertTrue(contains(ctx_cont.data(), "foo\nbar\nbaz\n"), "context includes before/after");

    // ByteSliceSource out-of-bounds error
    const bs = ByteSliceSource.new("abc");
    let got_oob = false;
    * = bs.readSpan(SourceSpan.fromTuple(10, 2), 0, 0) catch {
        got_oob = true;
    };
    try assertTrue(got_oob, "oob returns error");

    // LineIndex binary search
    let lidx = try LineIndex.build(alloc, "line1\nline2\nline3");
    defer lidx.deinit(alloc);
    try assertTrue(lidx.lineCount() == 3, "lineCount == 3");
    try assertTrue(lidx.lineForOffset(0) == 0, "off 0 -> line 0");
    try assertTrue(lidx.lineForOffset(7) == 1, "off 7 -> line 1");
    try assertTrue(std.mem.eql(u8, lidx.lineText("line1\nline2\nline3", 2).?, "line3"), "line 2 text");
}

fn testGraphicalReportHandler(alloc: std.mem.Allocator): !void {
    const src_text = "fn main() {\n    let x = 1 + \"two\";\n    println!(\"{}\", x);\n}\n";
    const named = NamedSource.new("src/main.rs", src_text).withLanguage("Rust");

    let diag = MietteDiagnostic.new("type mismatch in binary addition")
        .withCode("E0308")
        .withSeverity(Severity.Error)
        .withUrl("https://doc.rust-lang.org/error_codes/E0308.html")
        .withHelp("parse the string literal into an integer or convert `1` to a string")
        .withNamedSource(named);
    defer diag.deinit(alloc);

    // Two labels on line 2 (overlapping/multiple single-line labels)
    try diag.addLabel(alloc, LabeledSpan.newPrimaryWithSpan("integer operand", SourceSpan.fromTuple(24, 1)));
    try diag.addLabel(alloc, LabeledSpan.at(SourceSpan.fromTuple(28, 5), "expected integer, found string"));

    // 1. Unicode + ANSI + SyntectHighlighter
    const gh_unicode = GraphicalReportHandler.newThemed(GraphicalTheme.unicode())
        .withLinks(true)
        .withSyntaxHighlighting(Highlighter.syntect());
    const out_unicode = try gh_unicode.renderReport(alloc, &diag);
    defer alloc.free(out_unicode);

    try assertTrue(contains(out_unicode, "E0308"), "unicode has code");
    try assertTrue(contains(out_unicode, "type mismatch in binary addition"), "unicode has message");
    try assertTrue(contains(out_unicode, "src/main.rs:2:13"), "unicode has file:line:col");
    try assertTrue(contains(out_unicode, "integer operand"), "unicode has primary label");
    try assertTrue(contains(out_unicode, "expected integer, found string"), "unicode has second label");
    try assertTrue(contains(out_unicode, "help:"), "unicode has help");
    try assertTrue(contains(out_unicode, "\x1b]8;;https://doc.rust-lang.org"), "unicode has OSC-8 link");
    try assertTrue(contains(out_unicode, "╭─["), "unicode box top");

    // 2. ASCII monochrome theme (`GraphicalTheme.none()`)
    const gh_ascii = GraphicalReportHandler.newThemed(GraphicalTheme.none()).withLinks(false);
    const out_ascii = try gh_ascii.renderReport(alloc, &diag);
    defer alloc.free(out_ascii);

    try assertTrue(contains(out_ascii, ",-[src/main.rs:2:13]"), "ascii box top");
    try assertTrue(contains(out_ascii, "`----"), "ascii box bottom");
    try assertTrue(contains(out_ascii, "https://doc.rust-lang.org/error_codes/E0308.html"), "ascii text url");
    try assertTrue(!contains(out_ascii, "\x1b["), "ascii monochrome has no ANSI escapes");

    // 3. Multi-line span + multi-line label + related diagnostics
    const multi_src = NamedSource.new("multi.cp", "fn calc() {\n    let a = 1;\n    let b = 2;\n    return a + b;\n}\n");
    let multi_diag = MietteDiagnostic.new("unreachable block detected")
        .withCode("cp::lint::unreachable")
        .withSeverity(Severity.Warning)
        .withNamedSource(multi_src);
    defer multi_diag.deinit(alloc);

    try multi_diag.addLabel(alloc, LabeledSpan.at(SourceSpan.fromTuple(16, 26), "these two lines\nare never reached"));

    let rel_diag = MietteDiagnostic.new("related warning in helper")
        .withSeverity(Severity.Advice)
        .withHelp("consider removing dead code");
    try multi_diag.addRelated(alloc, rel_diag);

    const out_multi = try renderGraphicalAscii(alloc, &multi_diag);
    defer alloc.free(out_multi);

    try assertTrue(contains(out_multi, "these two lines"), "multi-line label line 1");
    try assertTrue(contains(out_multi, "are never reached"), "multi-line label line 2");
    try assertTrue(contains(out_multi, "Advice: "), "related sibling rendered");
    try assertTrue(contains(out_multi, "related warning in helper"), "related message rendered");

    // Nested related mode
    const gh_nested = GraphicalReportHandler.newThemed(GraphicalTheme.none())
        .withShowRelatedAsNested(true);
    const out_nested = try gh_nested.renderReport(alloc, &multi_diag);
    defer alloc.free(out_nested);
    try assertTrue(contains(out_nested, "`->"), "nested related arrow");
}

fn testNarratableJsonDebugHandlers(alloc: std.mem.Allocator): !void {
    const src = NamedSource.new("config.json", "{\"port\": \"bad\"}\n");
    let diag = MietteDiagnostic.new("invalid \"port\" value")
        .withCode("cfg::bad_port")
        .withSeverity(Severity.Error)
        .withHelp("use an integer between 1 and 65535")
        .withNamedSource(src);
    defer diag.deinit(alloc);
    try diag.addLabel(alloc, LabeledSpan.at(SourceSpan.fromTuple(9, 5), "expected u16"));
    try diag.addCauseMessage(alloc, "invalid digit found in string");

    // NarratableReportHandler
    const nar_out = try renderNarratable(alloc, &diag);
    defer alloc.free(nar_out);
    try assertTrue(contains(nar_out, "Diagnostic severity: error"), "narratable severity");
    try assertTrue(contains(nar_out, "Caused by: invalid digit found in string"), "narratable cause");
    try assertTrue(contains(nar_out, "Begin snippet for config.json"), "narratable snippet header");
    try assertTrue(contains(nar_out, "expected u16"), "narratable label");
    try assertTrue(contains(nar_out, "diagnostic code: cfg::bad_port"), "narratable code");

    // JSONReportHandler
    const json_out = try renderJson(alloc, &diag);
    defer alloc.free(json_out);
    try assertTrue(contains(json_out, "\"message\": \"invalid \\\"port\\\" value\""), "json escaped message");
    try assertTrue(contains(json_out, "\"code\": \"cfg::bad_port\""), "json code");
    try assertTrue(contains(json_out, "\"severity\": \"error\""), "json severity");
    try assertTrue(contains(json_out, "\"causes\": [\"invalid digit found in string\"]"), "json causes");
    try assertTrue(contains(json_out, "\"filename\": \"config.json\""), "json filename");
    try assertTrue(contains(json_out, "\"offset\": 9,\"length\": 5"), "json label span");

    // DebugReportHandler
    const dbg_out = try renderDebug(alloc, &diag);
    defer alloc.free(dbg_out);
    try assertTrue(contains(dbg_out, "Diagnostic { message:"), "debug struct header");
    try assertTrue(contains(dbg_out, "code: \"cfg::bad_port\""), "debug code");
    try assertTrue(contains(dbg_out, "NOTE: If you're looking for the fancy error reports"), "debug note");
}

fn testReportHooksAndHighlighter(alloc: std.mem.Allocator): !void {
    // Report wrapping & cause chain traversal
    let base_rep = miette("disk full");
    defer base_rep.deinit(alloc);
    let wrapped = try base_rep.wrapErr(alloc, "failed to flush WAL");
    defer wrapped.deinit(alloc);

    try assertTrue(std.mem.eql(u8, wrapped.message(), "failed to flush WAL"), "wrapped outer msg");
    try assertTrue(std.mem.eql(u8, wrapped.rootCause(), "disk full"), "rootCause == disk full");

    let ch = wrapped.chain();
    defer ch.deinit(alloc);
    try assertTrue(ch.len() == 2, "chain len == 2");
    const last = (try ch.nextBack(alloc)).?;
    try assertTrue(std.mem.eql(u8, last.message(), "disk full"), "nextBack == disk full");

    // MietteHandlerOpts & global hook
    resetHook();
    try assertTrue(!isHookInstalled(), "hook reset");
    const custom_h = MietteHandlerOpts.new()
        .forceGraphical(true)
        .unicode(false)
        .color(false)
        .width(100)
        .contextLines(2)
        .build();
    try setHandlerHook(custom_h);
    try assertTrue(isHookInstalled(), "hook installed");

    // Second install must fail with InstallError.AlreadyInstalled
    let second_failed = false;
    setHandlerHook(custom_h) catch {
        second_failed = true;
    };
    try assertTrue(second_failed, "second setHandlerHook fails");

    // PanicHook formatting
    setPanicHook();
    try assertTrue(isPanicHookInstalled(), "panic hook flag set");
    const ph = PanicHook.new();
    const panic_txt = try ph.formatPanic(alloc, "index out of bounds", PanicLocation.new("main.cp", 42, 7));
    defer alloc.free(panic_txt);
    try assertTrue(contains(panic_txt, "Main thread panicked."), "panic outer");
    try assertTrue(contains(panic_txt, "main.cp:42:7"), "panic location");
    try assertTrue(contains(panic_txt, "index out of bounds"), "panic msg");
    resetHook();

    // SyntectHighlighter tokenization & ANSI output
    const hl = SyntectHighlighter.defaultHighlighter();
    const rs_contents = MietteSpanContents.newNamed("test.rs", "pub fn add(a: u32) -> u32 { return a + 42; }", SourceSpan.fromTuple(0, 44), 0, 0, 1);
    let state = hl.startState(rs_contents);
    try assertTrue(state.lang == LanguageKind.Rust, "detected Rust from .rs");
    let tokens = try state.highlightLine(alloc, "pub fn add(a: u32) -> u32 { /* block */ return 42; }");
    defer tokens.deinit(alloc);
    try assertTrue(tokens.items.len > 5, "syntect produced multiple tokens");
    try assertTrue(tokens.items[0].token_kind == TokenKind.Keyword, "first token is keyword pub");

    let ansi_out: std.ArrayList(u8) = std.ArrayList(u8).empty;
    defer ansi_out.deinit(alloc);
    try tokens.items[0].renderTo(alloc, &ansi_out);
    try assertTrue(contains(ansi_out.items, "\x1b[38;2;"), "syntect emits truecolor ANSI");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testProtocolAndSpans();
    try testSourceAndLineIndex(alloc);
    try testGraphicalReportHandler(alloc);
    try testNarratableJsonDebugHandlers(alloc);
    try testReportHooksAndHighlighter(alloc);
    std.debug.print("ALL MIETTE TESTS PASSED!\n", .{});
}
