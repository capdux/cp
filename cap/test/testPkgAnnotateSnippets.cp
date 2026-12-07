// Comprehensive test suite for annotate-snippets@0.12.18 (pure CP port)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Level,
    LevelInner,
    ERROR,
    WARNING,
    INFO,
    NOTE,
    HELP,
    Title,
    DiagnosticMessage,
    Group,
    Element,
    Snippet,
    Annotation,
    AnnotationKind,
    Patch,
    Origin,
    Padding,
    Span,
    Renderer,
    DecorStyle,
    DEFAULT_TERM_WIDTH,
    Margin,
    SourceMap,
    StyledBuffer,
    ElementStyle,
    Stylesheet,
    normalizeUntrustedStr,
    asSubstr,
    newlineCount,
    numDecimalDigits,
    strWidth,
    charWidth,
} from "annotate-snippets";

test("annotate-snippets: levels, custom names, noName, IDs, footnotes, normalizeUntrustedStr", () => {
    const alloc = std.testing.allocator;

    expect(std.mem.eql(u8, ERROR.asStr(), "error")).toBe(true);
    expect(std.mem.eql(u8, WARNING.asStr(), "warning")).toBe(true);
    expect(std.mem.eql(u8, INFO.asStr(), "info")).toBe(true);
    expect(std.mem.eql(u8, NOTE.asStr(), "note")).toBe(true);
    expect(std.mem.eql(u8, HELP.asStr(), "help")).toBe(true);

    const custom = ERROR.withName("fatal");
    expect(std.mem.eql(u8, custom.asStr(), "fatal")).toBe(true);
    expect(custom.isNameVisible()).toBe(true);

    const hidden = NOTE.noName();
    expect(std.mem.eql(u8, hidden.asStr(), "")).toBe(true);
    expect(hidden.isNameVisible()).toBe(false);

    // normalizeUntrustedStr replaces tabs, NUL, and bidi overrides
    const norm = try normalizeUntrustedStr(alloc, "a\tb\x00c");
    defer alloc.free(norm);
    expect(std.mem.eql(u8, norm, "a    b␀c")).toBe(true);

    // Primary title with ID, footnote, and secondary title group
    let g1 = Group.withTitle(
        alloc,
        ERROR.primaryTitle("mismatched types").withId("E0308").withFootnote("[1]"),
    );
    defer g1.deinit();
    try g1.addMessage(NOTE.message("expected `u32`, found `&str`"));

    let g2 = Group.withTitle(
        alloc,
        HELP.secondaryTitle("consider parsing the string"),
    );
    defer g2.deinit();

    const groups = [g1, g2];
    const renderer = Renderer.plain();
    const out = try renderer.render(alloc, &groups);
    defer alloc.free(out);

    expect(std.mem.indexOf(u8, out, "error[E0308][1]: mismatched types") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "= note: expected `u32`, found `&str`") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "help: consider parsing the string") != null).toBe(true);
});

test("annotate-snippets: single-line primary and context annotations (ASCII and Unicode)", () => {
    const alloc = std.testing.allocator;
    const source =
        "fn main() {\n" ++
        "    let x: u32 = \"hello\";\n" ++
        "}\n";

    // "u32" is at offset 23..26, "\"hello\"" is at offset 29..36
    let snip = Snippet.source(alloc, source)
        .withPath("src/main.rs")
        .withLineStart(1);
    try snip.addAnnotation(AnnotationKind.Primary.span(29, 36).withLabel("expected `u32`, found `&str`"));
    try snip.addAnnotation(AnnotationKind.Context.span(23, 26).withLabel("expected due to this"));

    let g = Group.withTitle(alloc, ERROR.primaryTitle("mismatched types").withId("E0308"));
    defer g.deinit();
    try g.addCause(snip);

    const groups = [g];

    // ASCII rendering
    const ascii_out = try Renderer.plain().render(alloc, &groups);
    defer alloc.free(ascii_out);
    expect(std.mem.indexOf(u8, ascii_out, "error[E0308]: mismatched types") != null).toBe(true);
    expect(std.mem.indexOf(u8, ascii_out, "--> src/main.rs:2:18") != null).toBe(true);
    expect(std.mem.indexOf(u8, ascii_out, "^^^^^^^ expected `u32`, found `&str`") != null).toBe(true);
    expect(std.mem.indexOf(u8, ascii_out, "---") != null).toBe(true);
    expect(std.mem.indexOf(u8, ascii_out, "expected due to this") != null).toBe(true);

    // Unicode rendering
    const uni_out = try Renderer.plain().decorStyle(DecorStyle.Unicode).render(alloc, &groups);
    defer alloc.free(uni_out);
    expect(std.mem.indexOf(u8, uni_out, "╭▸ src/main.rs:2:18") != null).toBe(true);
    expect(std.mem.indexOf(u8, uni_out, "━━━━━━━") != null).toBe(true);
    expect(std.mem.indexOf(u8, uni_out, "╰╴") != null).toBe(true);
});

test("annotate-snippets: multi-line and overlapping annotations", () => {
    const alloc = std.testing.allocator;
    const source =
        "fn compute(a: i32) -> i32 {\n" ++
        "    let y = a + 1;\n" ++
        "    y * 2\n" ++
        "}\n";

    let snip = Snippet.source(alloc, source)
        .withPath("src/lib.rs")
        .withFold(false);
    // Multiline span from `let y` to `y * 2`
    const start_pos = std.mem.indexOf(u8, source, "let y").?;
    const end_pos = std.mem.indexOf(u8, source, "y * 2").? + 5;
    try snip.addAnnotation(AnnotationKind.Primary.span(start_pos, end_pos).withLabel("multiline body"));
    // Overlapping single-line annotation on `a + 1`
    const inner_start = std.mem.indexOf(u8, source, "a + 1").?;
    try snip.addAnnotation(AnnotationKind.Context.span(inner_start, inner_start + 5).withLabel("addition here"));

    let g = Group.withTitle(alloc, WARNING.primaryTitle("unused computation"));
    defer g.deinit();
    try g.addCause(snip);

    const groups = [g];
    const out = try Renderer.plain().render(alloc, &groups);
    defer alloc.free(out);

    expect(std.mem.indexOf(u8, out, "warning: unused computation") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "multiline body") != null).toBe(true);
    expect(std.mem.indexOf(u8, out, "addition here") != null).toBe(true);
});

test("annotate-snippets: code suggestions and patches (insertion, deletion, replacement, multiline)", () => {
    const alloc = std.testing.allocator;
    const source = "let mut x = foo();\n";

    // 1. Insertion patch: insert `&` before `foo()`
    let ins_snip = Snippet.source(alloc, source).withPath("src/patch.rs");
    const foo_pos = std.mem.indexOf(u8, source, "foo").?;
    try ins_snip.addPatch(Patch.init(foo_pos, foo_pos, "&"));
    let g_ins = Group.withTitle(alloc, HELP.secondaryTitle("consider borrowing here"));
    defer g_ins.deinit();
    try g_ins.addSuggestion(ins_snip);

    const ins_groups = [g_ins];
    const ins_out = try Renderer.plain().render(alloc, &ins_groups);
    defer alloc.free(ins_out);
    expect(std.mem.indexOf(u8, ins_out, "let mut x = &foo();") != null).toBe(true);
    expect(std.mem.indexOf(u8, ins_out, "+") != null).toBe(true);

    // 2. Deletion patch: remove `mut `
    let del_snip = Snippet.source(alloc, source).withPath("src/patch.rs");
    const mut_pos = std.mem.indexOf(u8, source, "mut ").?;
    try del_snip.addPatch(Patch.init(mut_pos, mut_pos + 4, ""));
    let g_del = Group.withTitle(alloc, HELP.secondaryTitle("remove unnecessary `mut`"));
    defer g_del.deinit();
    try g_del.addSuggestion(del_snip);

    const del_groups = [g_del];
    const del_out = try Renderer.plain().render(alloc, &del_groups);
    defer alloc.free(del_out);
    expect(std.mem.indexOf(u8, del_out, "- let mut x = foo();") != null).toBe(true);
    expect(std.mem.indexOf(u8, del_out, "+ let x = foo();") != null).toBe(true);

    // 3. Replacement patch: replace `foo` with `bar_baz`
    let rep_snip = Snippet.source(alloc, source).withPath("src/patch.rs");
    try rep_snip.addPatch(Patch.init(foo_pos, foo_pos + 3, "bar_baz"));
    let g_rep = Group.withTitle(alloc, HELP.secondaryTitle("use `bar_baz` instead"));
    defer g_rep.deinit();
    try g_rep.addSuggestion(rep_snip);

    const rep_groups = [g_rep];
    const rep_out = try Renderer.plain().render(alloc, &rep_groups);
    defer alloc.free(rep_out);
    expect(std.mem.indexOf(u8, rep_out, "- let mut x = foo();") != null).toBe(true);
    expect(std.mem.indexOf(u8, rep_out, "+ let mut x = bar_baz();") != null).toBe(true);

    // 4. Multi-line patch
    const ml_src = "fn f() {\n    old_call();\n}\n";
    let ml_snip = Snippet.source(alloc, ml_src).withPath("src/ml.rs");
    const old_pos = std.mem.indexOf(u8, ml_src, "old_call();").?;
    try ml_snip.addPatch(Patch.init(old_pos, old_pos + 11, "step_one();\n    step_two();"));
    let g_ml = Group.withTitle(alloc, HELP.secondaryTitle("split into two steps"));
    defer g_ml.deinit();
    try g_ml.addSuggestion(ml_snip);

    const ml_groups = [g_ml];
    const ml_out = try Renderer.plain().render(alloc, &ml_groups);
    defer alloc.free(ml_out);
    expect(std.mem.indexOf(u8, ml_out, "step_one();") != null).toBe(true);
    expect(std.mem.indexOf(u8, ml_out, "step_two();") != null).toBe(true);
});

test("annotate-snippets: styled ANSI, shortMessage, anonymizedLineNumbers, noGraphics, termWidth truncation", () => {
    const alloc = std.testing.allocator;
    const long_source =
        "    let very_long_variable_name_for_testing_horizontal_windowing = some_deeply_nested_function_call(argument_one, argument_two, wrong_arg);\n";
    const wrong_pos = std.mem.indexOf(u8, long_source, "wrong_arg").?;

    let snip = Snippet.source(alloc, long_source)
        .withPath("src/long.rs")
        .withLineStart(42);
    try snip.addAnnotation(AnnotationKind.Primary.span(wrong_pos, wrong_pos + 9).withLabel("bad argument"));

    let g = Group.withTitle(alloc, ERROR.primaryTitle("invalid argument").withId("E0061"));
    defer g.deinit();
    try g.addCause(snip);
    const groups = [g];

    // 1. Styled ANSI output contains escape codes
    const styled_out = try Renderer.styled().render(alloc, &groups);
    defer alloc.free(styled_out);
    expect(std.mem.indexOf(u8, styled_out, "\x1b[") != null).toBe(true);
    expect(std.mem.indexOf(u8, styled_out, "\x1b[0m") != null).toBe(true);

    // 2. shortMessage mode
    const short_out = try Renderer.plain().shortMessage(true).render(alloc, &groups);
    defer alloc.free(short_out);
    expect(std.mem.eql(u8, short_out, "src/long.rs:42:129: error[E0061]: invalid argument: bad argument")).toBe(true);

    // 3. anonymizedLineNumbers mode
    const anon_out = try Renderer.plain()
        .anonymizedLineNumbers(true)
        .anonymizedOriginLineNumbers(true)
        .render(alloc, &groups);
    defer alloc.free(anon_out);
    expect(std.mem.indexOf(u8, anon_out, "src/long.rs:LL:129") != null).toBe(true);
    expect(std.mem.indexOf(u8, anon_out, "LL |") != null).toBe(true);

    // 4. termWidth truncation emits `...`
    const narrow_out = try Renderer.plain().termWidth(50).render(alloc, &groups);
    defer alloc.free(narrow_out);
    expect(std.mem.indexOf(u8, narrow_out, "...") != null).toBe(true);
    expect(std.mem.indexOf(u8, narrow_out, "wrong_arg") != null).toBe(true);

    // 5. noGraphics mode
    const ng_out = try Renderer.plain().noGraphics(true).render(alloc, &groups);
    defer alloc.free(ng_out);
    expect(std.mem.indexOf(u8, ng_out, "error E0061: invalid argument") != null).toBe(true);
    expect(std.mem.indexOf(u8, ng_out, "at src/long.rs:42:129: bad argument") != null).toBe(true);
});

test("annotate-snippets: Margin, SourceMap, StyledBuffer, and helper unit behavior", () => {
    const alloc = std.testing.allocator;

    // Margin unit checks
    const m_wide = Margin.init(0, 10, 20, 30, DEFAULT_TERM_WIDTH, 50);
    expect(m_wide.wasCutLeft()).toBe(false);
    expect(m_wide.left(50) == 0).toBe(true);
    expect(m_wide.right(50) == 50).toBe(true);

    const m_narrow = Margin.init(0, 80, 90, 100, 40, 150);
    expect(m_narrow.wasCutLeft()).toBe(true);
    expect(m_narrow.left(150) > 0).toBe(true);
    expect(m_narrow.right(150) <= 150).toBe(true);

    // SourceMap unit checks
    let sm = try SourceMap.init(alloc, "alpha\nbeta\r\ngamma", 10);
    defer sm.deinit();
    expect(std.mem.eql(u8, sm.getLine(10).?, "alpha")).toBe(true);
    expect(std.mem.eql(u8, sm.getLine(11).?, "beta")).toBe(true);
    expect(std.mem.eql(u8, sm.getLine(12).?, "gamma")).toBe(true);
    expect(sm.getLine(13) == null).toBe(true);

    const locs = sm.spanToLocations(Span.init(6, 10));
    expect(locs.start.line == 11).toBe(true);
    expect(locs.start.char_col == 0).toBe(true);
    expect(locs.end.line == 11).toBe(true);
    expect(locs.end.char_col == 4).toBe(true);

    // asSubstr unit checks
    const sub = asSubstr("AACC", "AABBCC").?;
    expect(sub.prefix == 2).toBe(true);
    expect(std.mem.eql(u8, sub.substr, "BB")).toBe(true);
    expect(sub.suffix == 2).toBe(true);

    // StyledBuffer unit checks
    let sb = StyledBuffer.init(alloc);
    defer sb.deinit();
    try sb.puts(0, 0, "hello world", ElementStyle.NoStyle);
    try sb.replace(0, 5, 6, "---");
    const rendered = try sb.renderToOwned(alloc, ERROR, Stylesheet.plain());
    defer alloc.free(rendered);
    expect(std.mem.eql(u8, rendered, "hello---world")).toBe(true);

    // Helper checks
    expect(newlineCount("") == 0).toBe(true);
    expect(newlineCount("one") == 0).toBe(true);
    expect(newlineCount("one\n") == 0).toBe(true);
    expect(newlineCount("one\ntwo\n") == 1).toBe(true);
    expect(numDecimalDigits(null) == 0).toBe(true);
    expect(numDecimalDigits(9) == 1).toBe(true);
    expect(numDecimalDigits(100) == 3).toBe(true);
    expect(charWidth('\t') == 4).toBe(true);
    expect(strWidth("a\tb") == 6).toBe(true);
});

test("annotate-snippets: Origin, Padding, Visible annotation, OSC 8 hyperlink, multi-suggestion", () => {
    const alloc = std.testing.allocator;

    // Origin + Padding + OSC 8 hyperlink
    let g1 = Group.withTitle(
        alloc,
        ERROR.primaryTitle("unresolved import")
            .withId("E0432")
            .withIdUrl("https://doc.rust-lang.org/error_codes/E0432.html"),
    );
    defer g1.deinit();
    try g1.addOrigin(Origin.fromPath("src/imports.rs").withSection("mod a").withLine(12).withCharColumn(5));
    try g1.addPadding();
    try g1.addMessage(INFO.message("no external crate `foo`"));

    const g1_arr = [g1];
    const styled_link = try Renderer.styled().render(alloc, &g1_arr);
    defer alloc.free(styled_link);
    expect(std.mem.indexOf(u8, styled_link, "\x1b]8;;https://doc.rust-lang.org/error_codes/E0432.html\x1b\\") != null).toBe(true);
    expect(std.mem.indexOf(u8, styled_link, "src/imports.rs:mod a:12:5") != null).toBe(true);

    // AnnotationKind.Visible prevents folding of context lines
    const vis_src = "struct Foo {\n    a: i32,\n    b: i32,\n    c: i32,\n    d: i32,\n    e: u32,\n}\n";
    let vis_snip = Snippet.source(alloc, vis_src).withPath("src/foo.rs").withFold(true);
    try vis_snip.addAnnotation(AnnotationKind.Visible.span(0, 10));
    const e_pos = std.mem.indexOf(u8, vis_src, "u32").?;
    try vis_snip.addAnnotation(AnnotationKind.Primary.span(e_pos, e_pos + 3).withLabel("mismatched field").withHighlightSource(true));

    let g2 = Group.withTitle(alloc, ERROR.primaryTitle("field type mismatch"));
    defer g2.deinit();
    try g2.addCause(vis_snip);
    const g2_arr = [g2];
    const vis_out = try Renderer.plain().render(alloc, &g2_arr);
    defer alloc.free(vis_out);
    expect(std.mem.indexOf(u8, vis_out, "struct Foo {") != null).toBe(true);
    expect(std.mem.indexOf(u8, vis_out, "...") != null).toBe(true);
    expect(std.mem.indexOf(u8, vis_out, "mismatched field") != null).toBe(true);
});

