// cap/test/testPkgAskamaParser.cp — Comprehensive unit tests for askama-parser package
import { test, expect } from "cap:test";
import {
    Span,
    Whitespace,
    Syntax,
    SyntaxBuilder,
    isRustKeyword,
    stripCommonPath,
    IntKind,
    FloatKind,
    parseNumLit,
    parseStrLit,
    parseCharLit,
    TargetArena,
    parseTarget,
    ExprArena,
    parseExpr,
    NodeKind,
    parseTemplate,
    parseTemplateWithSyntax,
    TemplateStats,
    formatExprSexp,
    formatTargetSexp,
    applyWhitespaceControl,
    validateAst,
    collectDependencies,
    collectVariables,
} from "askama-parser";

const std = @import("std");

test("askama-parser: literals (int/hex/bin/float/str/raw-str/char) and syntax utilities", () => {
    expect(isRustKeyword("match")).toBe(true);
    expect(isRustKeyword("async")).toBe(true);
    expect(isRustKeyword("askama")).toBe(false);
    expect(std.mem.eql(u8, stripCommonPath("a/b/c.html", "a/b/d.html"), "d.html")).toBe(true);

    const nHex = parseNumLit("0xFF_u32", 0);
    expect(nHex.isOk() and nHex.lit.isInt() and nHex.lit.radix == 16).toBe(true);
    expect(nHex.lit.intSuffix.? == .U32).toBe(true);
    expect(nHex.lit.toU64().? == 255).toBe(true);

    const nFlt = parseNumLit("3.14e-2f64", 0);
    expect(nFlt.isOk() and nFlt.lit.isFloat() and nFlt.lit.floatSuffix.? == .F64).toBe(true);

    const sRaw = parseStrLit("r#\"hello \"world\"\"#", 0);
    expect(sRaw.isOk() and sRaw.lit.isRaw and sRaw.lit.rawHashes == 1).toBe(true);
    expect(std.mem.eql(u8, sRaw.lit.content, "hello \"world\"")).toBe(true);

    const cLit = parseCharLit("'\\u{1F600}'", 0);
    expect(cLit.isOk() and std.mem.eql(u8, cLit.lit.content, "\\u{1F600}")).toBe(true);

    let sb = SyntaxBuilder.init("custom");
    sb.exprStart = "[[";
    sb.exprEnd = "]]";
    const syn = sb.build() orelse unreachable;
    expect(std.mem.eql(u8, syn.exprStart, "[[") and std.mem.eql(u8, syn.blockStart, "{%")).toBe(true);
});

test("askama-parser: Rust/Jinja expression precedence, filters, ranges, calls, and patterns", () => {
    let exprs = ExprArena.init(std.heap.page_allocator);
    defer exprs.deinit();
    let targets = TargetArena.init(std.heap.page_allocator);
    defer targets.deinit();

    let sexp = std.ArrayListUnmanaged(u8).empty;
    defer sexp.deinit(std.heap.page_allocator);

    // Operator precedence: 1 + 2 * 3 -> (+ 1 (* 2 3))
    const e1 = parseExpr(&exprs, &targets, "1 + 2 * 3", 0, 0);
    expect(e1.isOk()).toBe(true);
    expect(formatExprSexp(&exprs, &targets, e1.id, &sexp, std.heap.page_allocator)).toBe(true);
    expect(std.mem.eql(u8, sexp.items, "(+ 1 (* 2 3))")).toBe(true);

    // Filter chain + method call: user.name | trim | truncate(10)
    sexp.clearRetainingCapacity();
    const e2 = parseExpr(&exprs, &targets, "user.name | trim | truncate(10)", 0, 0);
    expect(e2.isOk()).toBe(true);
    expect(formatExprSexp(&exprs, &targets, e2.id, &sexp, std.heap.page_allocator)).toBe(true);
    expect(std.mem.eql(u8, sexp.items, "(filter truncate (filter trim (attr user name)) 10)")).toBe(true);

    // Let condition pattern: let Some(Point { x, y: val }) = opt
    sexp.clearRetainingCapacity();
    const e3 = parseExpr(&exprs, &targets, "let Some(Point { x, y: val }) = opt", 0, 0);
    expect(e3.isOk()).toBe(true);
    expect(formatExprSexp(&exprs, &targets, e3.id, &sexp, std.heap.page_allocator)).toBe(true);
    expect(std.mem.eql(u8, sexp.items, "(let (tuple Some (struct Point x:x y:val)) opt)")).toBe(true);

    // Or-pattern: 1 | 2 | 3
    sexp.clearRetainingCapacity();
    const t1 = parseTarget(&targets, "1 | 2 | 3", 0, 0);
    expect(t1.isOk()).toBe(true);
    expect(formatTargetSexp(&targets, t1.id, &sexp, std.heap.page_allocator)).toBe(true);
    expect(std.mem.eql(u8, sexp.items, "(or 1 2 3)")).toBe(true);
});

test("askama-parser: full template parsing (extends, blocks, if/elif/else, for, match, macro, raw, nested comments)", () => {
    const tpl =
        "{% extends \"base.html\" %}\n" ++
        "{% import \"macros.html\" as ui %}\n" ++
        "{# outer {# nested comment #} outer #}\n" ++
        "{% macro badge(label, style=\"info\") %}<span class=\"{{ style }}\">{{ label }}</span>{% endmacro %}\n" ++
        "{% block content %}\n" ++
        "  {%- if user.is_admin && count > 0 -%}\n" ++
        "    <h1>Hello {{ user.name | upper }}!</h1>\n" ++
        "  {% elif count == 0 %}\n" ++
        "    <p>Empty</p>\n" ++
        "  {% else %}\n" ++
        "    <p>Guest</p>\n" ++
        "  {% endif %}\n" ++
        "  {% for (idx, item) in items.iter().enumerate() if idx < 5 %}\n" ++
        "    {% if idx == 3 %}{% continue %}{% endif %}\n" ++
        "    <li>{{ item }}</li>\n" ++
        "  {% else %}\n" ++
        "    <li>None</li>\n" ++
        "  {% endfor %}\n" ++
        "  {% match status %}\n" ++
        "    {% when Ok(v) %}{{ v }}\n" ++
        "    {% when Err(_) %}error\n" ++
        "  {% endmatch %}\n" ++
        "  {% raw %}{{ not_parsed }}{% endraw %}\n" ++
        "  {% include \"footer.html\" %}\n" ++
        "  {% call ui::badge(\"new\") %}\n" ++
        "{% endblock %}\n";

    let res = parseTemplate(tpl, std.heap.page_allocator);
    expect(res.isOk()).toBe(true);
    let ast = res.ast orelse unreachable;
    defer ast.deinit();

    expect(std.mem.eql(u8, ast.extendsPath() orelse "", "base.html")).toBe(true);
    expect(ast.blockCount() == 1).toBe(true);
    expect(ast.macroCount() == 1).toBe(true);
    expect(ast.findBlock("content") != null).toBe(true);
    expect(ast.findMacro("badge") != null).toBe(true);

    const stats = TemplateStats.collect(&ast);
    expect(stats.commentNodes == 1).toBe(true);
    expect(stats.ifNodes == 2).toBe(true);
    expect(stats.loopNodes == 1).toBe(true);
    expect(stats.matchNodes == 1).toBe(true);
    expect(stats.includeCount == 1).toBe(true);
    expect(stats.importCount == 1).toBe(true);
    expect(stats.hasExtends).toBe(true);

    let deps = collectDependencies(&ast, std.heap.page_allocator);
    defer deps.deinit();
    expect(deps.totalDeps() == 3).toBe(true);

    let report = validateAst(&ast, std.heap.page_allocator);
    defer report.deinit();
    expect(report.isValid()).toBe(true);

    let vars = collectVariables(&ast, std.heap.page_allocator);
    defer vars.deinit(std.heap.page_allocator);
    expect(vars.items.len >= 4).toBe(true);
});

test("askama-parser: validation errors (break outside loop, duplicate blocks) & whitespace control", () => {
    const badTpl = "{% break %}{% block a %}1{% endblock %}{% block a %}2{% endblock %}";
    let res = parseTemplate(badTpl, std.heap.page_allocator);
    expect(res.isOk()).toBe(true);
    let ast = res.ast orelse unreachable;
    defer ast.deinit();

    let report = validateAst(&ast, std.heap.page_allocator);
    defer report.deinit();
    expect(report.isValid()).toBe(false);
    expect(report.errorCount() == 2).toBe(true);

    expect(std.mem.eql(u8, applyWhitespaceControl(.Suppress, "  \n  "), "")).toBe(true);
    expect(std.mem.eql(u8, applyWhitespaceControl(.Minimize, "  \n  "), "\n")).toBe(true);
    expect(std.mem.eql(u8, applyWhitespaceControl(.Minimize, "   "), " ")).toBe(true);
    expect(std.mem.eql(u8, applyWhitespaceControl(.Preserve, " \t "), " \t ")).toBe(true);

    // Unclosed block -> parse error
    const unclosed = "{% if true %}hello";
    const errRes = parseTemplate(unclosed, std.heap.page_allocator);
    expect(errRes.isErr()).toBe(true);
    expect(errRes.err.?.isKind(.UnclosedBlock)).toBe(true);
});
