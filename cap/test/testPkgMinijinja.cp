// Comprehensive tests for packages/minijinja (crates.io/minijinja@3.1.0)
const std = @import("std");
import {
    Environment,
    Template,
    CompiledExpression,
    SyntaxConfig,
    SyntaxConfigBuilder,
    SyntaxPreset,
    WhitespaceConfig,
    AutoEscape,
    UndefinedBehavior,
    Value,
    ValueKind,
    ContextBuilder,
    SeqBuilder,
    MjError,
    ErrorKind,
    Result,
    render,
    tokenize,
    parseTemplateSource,
    compileAstToInstructions,
    verifyInstructions,
    optimizeInstructions,
    InstructionStats,
    AstStats,
    formatAstTreeAlloc,
    analyzeTemplateSource,
    TemplateDepGraph,
    SandboxPolicy,
    validateTemplateSafety,
    TemplateCache,
    diffRenderedOutputs,
    htmlEquiv,
    LocaleCatalog,
    PluralRule,
    interpolateGettextAlloc,
    renderBatch,
    BatchErrorPolicy,
    TemplateSchema,
    FieldSpec,
    SchemaFieldType,
    extractTemplateDoc,
    lookupJsonPointer,
    queryWildcard,
    flattenMapValue,
    SourceMap,
    formatBraceAlloc,
    formatOrdinalAlloc,
    formatCompactNumberAlloc,
    CivilDateTime,
    formatRelativeSecondsAlloc,
    migrateTemplateSyntax,
    safeJoinTemplatePath,
    valueFromJson,
    valueToJson,
} from "../../packages/minijinja/src/index.cp";

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERTION FAILED:\n--- actual ---\n{s}\n--- expected ---\n{s}\n--------------\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn assertEqI64(actual: i64, expected: i64): !void {
    if (actual != expected) {
        std.debug.print("ASSERTION FAILED: actual={d}, expected={d}\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn assertEqUsize(actual: usize, expected: usize): !void {
    if (actual != expected) {
        std.debug.print("ASSERTION FAILED: actual={d}, expected={d}\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn assertTrue(cond: bool): !void {
    if (!cond) return error.TestAssertionFailed;
}

fn testBasicVariablesAndExpressions(alloc: std.mem.Allocator): !void {
    let cb = try ContextBuilder.init(alloc);
    defer cb.deinit();
    try cb.str("name", "MiniJinja");
    try cb.int("a", 6);
    try cb.int("b", 7);
    let ctx = cb.build();
    defer ctx.deinit(alloc);

    const r1 = render(alloc, "Hello {{ name }}! {{ a * b }}", ctx);
    try assertTrue(r1.isOk());
    const out1 = r1.unwrap();
    defer alloc.free(out1);
    try assertEqStr(out1, "Hello MiniJinja! 42");

    // Arithmetic, precedence, string concat (~), ternary if/else, slicing
    const r2 = render(alloc, "{{ 2 + 3 * 4 }} | {{ 10 // 3 }} | {{ 2 ** 8 }} | {{ 'a' ~ '-' ~ 1 }} | {{ 'yes' if a < b else 'no' }}", ctx);
    try assertTrue(r2.isOk());
    const out2 = r2.unwrap();
    defer alloc.free(out2);
    try assertEqStr(out2, "14 | 3 | 256 | a-1 | yes");

    // Standalone compiled expression
    let env = Environment.init(alloc);
    defer env.deinit();
    const expr_res = env.compileExpression("(a + b) * 2");
    try assertTrue(expr_res.isOk());
    let expr = expr_res.unwrap();
    defer expr.deinit(alloc);
    const val_res = expr.eval(alloc, ctx);
    try assertTrue(val_res.isOk());
    let v = val_res.unwrap();
    defer v.deinit(alloc);
    try assertEqI64(v.asI64().?, 26);
}

fn testControlFlowAndLoops(alloc: std.mem.Allocator): !void {
    let env = Environment.init(alloc);
    defer env.deinit();

    let cb = try ContextBuilder.init(alloc);
    defer cb.deinit();
    const items: [3][]const u8 = ["alpha", "beta", "gamma"];
    try cb.strList("items", items[0..3]);
    try cb.int("score", 85);
    let ctx = cb.build();
    defer ctx.deinit(alloc);

    // if / elif / else
    const r_if = env.renderStr("{% if score >= 90 %}A{% elif score >= 80 %}B{% else %}C{% endif %}", ctx);
    try assertTrue(r_if.isOk());
    const out_if = r_if.unwrap();
    defer alloc.free(out_if);
    try assertEqStr(out_if, "B");

    // for loop + loop.* attributes + loop.cycle
    const r_for = env.renderStr("{% for it in items %}{{ loop.index }}:{{ it }}({{ loop.cycle('odd', 'even') }}){% if not loop.last %}, {% endif %}{% endfor %}", ctx);
    try assertTrue(r_for.isOk());
    const out_for = r_for.unwrap();
    defer alloc.free(out_for);
    try assertEqStr(out_for, "1:alpha(odd), 2:beta(even), 3:gamma(odd)");

    // for ... else on empty list
    const r_else = env.renderStr("{% for x in [] %}item{% else %}empty{% endfor %}", ctx);
    try assertTrue(r_else.isOk());
    const out_else = r_else.unwrap();
    defer alloc.free(out_else);
    try assertEqStr(out_else, "empty");

    // for with filter, break, continue
    const r_bc = env.renderStr("{% for i in range(10) %}{% if i == 2 %}{% continue %}{% endif %}{% if i == 5 %}{% break %}{% endif %}{{ i }}{% endfor %}", ctx);
    try assertTrue(r_bc.isOk());
    const out_bc = r_bc.unwrap();
    defer alloc.free(out_bc);
    try assertEqStr(out_bc, "0134");

    // with & set (inline, block, tuple unpack)
    const r_ws = env.renderStr("{% with x = 10 %}{% set a, b = [1, 2] %}{% set greeting %}hi {{ x + a + b }}{% endset %}{{ greeting | upper }}{% endwith %}", ctx);
    try assertTrue(r_ws.isOk());
    const out_ws = r_ws.unwrap();
    defer alloc.free(out_ws);
    try assertEqStr(out_ws, "HI 13");
}

fn testFiltersAndTests(alloc: std.mem.Allocator): !void {
    let env = Environment.init(alloc);
    defer env.deinit();

    let cb = try ContextBuilder.init(alloc);
    defer cb.deinit();
    const nums: [5]i64 = [3, 1, 4, 1, 5];
    try cb.intList("nums", nums[0..5]);
    try cb.str("raw_html", "<script>alert('x')</script>");
    let ctx = cb.build();
    defer ctx.deinit(alloc);

    // String & collection filters
    const r1 = env.renderStr("{{ '  hello world  ' | trim | title }} | {{ nums | unique | sort | join('-') }} | {{ nums | sum }} | {{ nums | min }}/{{ nums | max }}", ctx);
    try assertTrue(r1.isOk());
    const out1 = r1.unwrap();
    defer alloc.free(out1);
    try assertEqStr(out1, "Hello World | 1-3-4-5 | 14 | 1/5");

    // Default, replace, split, reverse, length, batch, zip, tojson, slugify, clamp
    const r2 = env.renderStr("{{ missing | default('fallback') }} | {{ 'a-b-c' | split('-') | reverse | join(':') }} | {{ 'Hello, CP World!' | slugify }} | {{ 150 | clamp(0, 100) }}", ctx);
    try assertTrue(r2.isOk());
    const out2 = r2.unwrap();
    defer alloc.free(out2);
    try assertEqStr(out2, "fallback | c:b:a | hello-cp-world | 100");

    // Built-in tests: defined, undefined, odd, even, divisibleby, startingwith, endingwith, in, select, reject
    const r3 = env.renderStr("{{ nums is sequence }}|{{ missing is undefined }}|{{ 4 is even }}|{{ 9 is divisibleby(3) }}|{{ 'hello' is startingwith('he') }}|{{ [1, 2, 3, 4] | select('even') | join(',') }}", ctx);
    try assertTrue(r3.isOk());
    const out3 = r3.unwrap();
    defer alloc.free(out3);
    try assertEqStr(out3, "true|true|true|true|true|2,4");

    // Filter block
    const r4 = env.renderStr("{% filter upper %}hello {{ 'world' }}{% endfilter %}", ctx);
    try assertTrue(r4.isOk());
    const out4 = r4.unwrap();
    defer alloc.free(out4);
    try assertEqStr(out4, "HELLO WORLD");
}

fn testFunctionsMacrosAndCallBlocks(alloc: std.mem.Allocator): !void {
    let env = Environment.init(alloc);
    defer env.deinit();
    let ctx = try Value.emptyMap(alloc);
    defer ctx.deinit(alloc);

    // namespace mutation across loop
    const r_ns = env.renderStr("{% set ns = namespace(total=0) %}{% for i in range(1, 6) %}{% set ns.total = ns.total + i %}{% endfor %}{{ ns.total }}", ctx);
    try assertTrue(r_ns.isOk());
    const out_ns = r_ns.unwrap();
    defer alloc.free(out_ns);
    try assertEqStr(out_ns, "15");

    // joiner & cycler & dict
    const r_jc = env.renderStr("{% set sep = joiner(', ') %}{% set cy = cycler('A', 'B') %}{% for i in range(3) %}{{ sep() }}{{ cy.next() }}{% endfor %}|{{ dict(k=42).k }}", ctx);
    try assertTrue(r_jc.isOk());
    const out_jc = r_jc.unwrap();
    defer alloc.free(out_jc);
    try assertEqStr(out_jc, "A, B, A|42");

    // macro with default arguments & call block
    const r_mac = env.renderStr("{% macro box(title='Info') %}[{{ title }}:{{ caller() }}]{% endmacro %}{% call box('Alert') %}OK{% endcall %}", ctx);
    try assertTrue(r_mac.isOk());
    const out_mac = r_mac.unwrap();
    defer alloc.free(out_mac);
    try assertEqStr(out_mac, "[Alert:OK]");
}

fn testInheritanceIncludeAndImport(alloc: std.mem.Allocator): !void {
    let env = Environment.init(alloc);
    defer env.deinit();

    const add_base = env.addTemplate("base.html", "<title>{% block title %}Base{% endblock %}</title><main>{% block body %}Default{% endblock %}</main>");
    try assertTrue(add_base.isOk());

    const add_child = env.addTemplate("child.html", "{% extends 'base.html' %}{% block title %}{{ super() }} - Child{% endblock %}{% block body %}Hello <b>{{ user }}</b>{% endblock %}");
    try assertTrue(add_child.isOk());

    const add_part = env.addTemplate("partial.txt", "PART:{{ user }}");
    try assertTrue(add_part.isOk());

    const add_macros = env.addTemplate("macros.html", "{% macro greet(who) %}Hi {{ who }}!{% endmacro %}");
    try assertTrue(add_macros.isOk());

    const add_page = env.addTemplate("page.txt", "{% import 'macros.html' as m %}{% include 'partial.txt' %}|{{ m.greet(user) }}");
    try assertTrue(add_page.isOk());

    let cb = try ContextBuilder.init(alloc);
    defer cb.deinit();
    try cb.str("user", "<Alice>");
    let ctx = cb.build();
    defer ctx.deinit(alloc);

    // Child template extends base.html with HTML auto-escaping + super()
    const child_tpl = env.getTemplate("child.html");
    try assertTrue(child_tpl.isOk());
    const child_res = child_tpl.unwrap().render(alloc, ctx);
    try assertTrue(child_res.isOk());
    const child_out = child_res.unwrap();
    defer alloc.free(child_out);
    try assertEqStr(child_out, "<title>Base - Child</title><main>Hello <b>&lt;Alice&gt;</b></main>");

    // Include & import
    const page_tpl = env.getTemplate("page.txt");
    try assertTrue(page_tpl.isOk());
    const page_res = page_tpl.unwrap().render(alloc, ctx);
    try assertTrue(page_res.isOk());
    const page_out = page_res.unwrap();
    defer alloc.free(page_out);
    try assertEqStr(page_out, "PART:<Alice>|Hi <Alice>!");
}

fn testAutoEscapeWhitespaceSyntaxFuelAndErrors(alloc: std.mem.Allocator): !void {
    let env = Environment.init(alloc);
    defer env.deinit();

    let cb = try ContextBuilder.init(alloc);
    defer cb.deinit();
    try cb.str("val", "<b>hi</b>");
    let ctx = cb.build();
    defer ctx.deinit(alloc);

    // HTML auto-escaping + safe filter + autoescape block
    const r_esc = env.renderNamedStr("index.html", "{{ val }}|{{ val | safe }}|{% autoescape false %}{{ val }}{% endautoescape %}", ctx);
    try assertTrue(r_esc.isOk());
    const out_esc = r_esc.unwrap();
    defer alloc.free(out_esc);
    try assertEqStr(out_esc, "&lt;b&gt;hi&lt;&#x2f;b&gt;|<b>hi</b>|<b>hi</b>");

    // Whitespace control (`{{-`, `-}}`) and raw blocks
    const r_ws = env.renderStr("a  {{- 'X' -}}  b|{% raw %}{{ not_eval }}{% endraw %}", ctx);
    try assertTrue(r_ws.isOk());
    const out_ws = r_ws.unwrap();
    defer alloc.free(out_ws);
    try assertEqStr(out_ws, "aXb|{{ not_eval }}");

    // Custom syntax delimiters (Brackets preset: `[[ ]]` / `[% %]`)
    let env_custom = Environment.init(alloc);
    defer env_custom.deinit();
    const syn_res = env_custom.setSyntax(SyntaxPreset.toSyntaxConfig(SyntaxPreset.Brackets));
    try assertTrue(syn_res.isOk());
    const r_syn = env_custom.renderStr("[% if true %][[ val ]][% endif %]", ctx);
    try assertTrue(r_syn.isOk());
    const out_syn = r_syn.unwrap();
    defer alloc.free(out_syn);
    try assertEqStr(out_syn, "<b>hi</b>");

    // Fuel limit exhaustion
    let env_fuel = Environment.init(alloc);
    defer env_fuel.deinit();
    env_fuel.setFuel(15);
    const r_fuel = env_fuel.renderStr("{% for i in range(100) %}{{ i }}{% endfor %}", ctx);
    try assertTrue(r_fuel.isErr());
    let fuel_err = r_fuel.unwrapErr();
    defer fuel_err.deinit(alloc);
    try assertTrue(fuel_err.kind() == ErrorKind.OutOfFuel);

    // Strict undefined behavior
    let env_strict = Environment.init(alloc);
    defer env_strict.deinit();
    env_strict.setUndefinedBehavior(UndefinedBehavior.Strict);
    const r_strict = env_strict.renderStr("{{ missing_var }}", ctx);
    try assertTrue(r_strict.isErr());
    let undef_err = r_strict.unwrapErr();
    defer undef_err.deinit(alloc);
    try assertTrue(undef_err.kind() == ErrorKind.UndefinedError);
}

fn testOptimizerAnalyzerSandboxCacheAndExtras(alloc: std.mem.Allocator): !void {
    // Compiler optimizer & verifier
    const ast_res = parseTemplateSource(alloc, "{{ 10 + 20 }} hello", SyntaxConfig.default(), WhitespaceConfig.default());
    try assertTrue(ast_res.isOk());
    let arena = ast_res.unwrap();
    defer arena.deinit(alloc);
    const ins_res = compileAstToInstructions(alloc, &arena, "opt.txt", "{{ 10 + 20 }} hello");
    try assertTrue(ins_res.isOk());
    let instrs = ins_res.unwrap();
    defer instrs.deinit(alloc);
    const ver = verifyInstructions(&instrs);
    try assertTrue(ver.isValid());
    const opt_rep = try optimizeInstructions(alloc, *instrs);
    try assertTrue(opt_rep.folded_constants >= 1);

    // Static analyzer & sandbox
    const an_res = analyzeTemplateSource(alloc, "{% block main %}{{ x | upper }}{% endblock %}", SyntaxConfig.default(), WhitespaceConfig.default());
    try assertTrue(an_res.isOk());
    let an = an_res.unwrap();
    defer an.deinit(alloc);
    try assertTrue(an.blocks_defined.contains("main"));
    try assertTrue(an.filters_used.contains("upper"));

    let policy = SandboxPolicy.strict();
    defer policy.deinit(alloc);
    const sb_res = validateTemplateSafety(alloc, "{{ obj.__class__ }}", &policy, SyntaxConfig.default(), WhitespaceConfig.default());
    try assertTrue(sb_res.isOk());
    let sb = sb_res.unwrap();
    defer sb.deinit(alloc);
    try assertTrue(!sb.isSafe());

    // TemplateCache content-hash deduplication
    let cache = TemplateCache.init(alloc, 16);
    defer cache.deinit();
    const up1 = cache.upsertTemplate("t.txt", "hello {{ x }}");
    try assertTrue(up1.isOk() && up1.unwrap() == true);
    const up2 = cache.upsertTemplate("t.txt", "hello {{ x }}");
    try assertTrue(up2.isOk() && up2.unwrap() == false);

    // DateTime, i18n, schema, JSON pointer
    const dt = CivilDateTime.fromUnixSeconds(0);
    const dt_s = try dt.formatStrftimeAlloc(alloc, "%Y-%m-%d %H:%M:%S");
    defer alloc.free(dt_s);
    try assertEqStr(dt_s, "1970-01-01 00:00:00");

    let cat = try LocaleCatalog.init(alloc, "en", PluralRule.English);
    defer cat.deinit(alloc);
    try cat.addPlural(alloc, "", "%(n)d item", "%(n)d item", "%(n)d items", "%(n)d items");
    try assertEqStr(cat.ngettext("%(n)d item", "%(n)d items", 2), "%(n)d items");

    const j_res = valueFromJson(alloc, "{\"users\":[{\"name\":\"Ada\"}]}");
    try assertTrue(j_res.isOk());
    let jv = j_res.unwrap();
    defer jv.deinit(alloc);
    const jp_res = lookupJsonPointer(alloc, jv, "/users/0/name");
    try assertTrue(jp_res.isOk());
    let jp = jp_res.unwrap();
    defer jp.deinit(alloc);
    try assertEqStr(jp.asStr().?, "Ada");

    // Path traversal guard
    const bad_p = safeJoinTemplatePath(alloc, "/srv/tpl", "../etc/passwd");
    try assertTrue(bad_p.isErr());
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    try testBasicVariablesAndExpressions(alloc);
    try testControlFlowAndLoops(alloc);
    try testFiltersAndTests(alloc);
    try testFunctionsMacrosAndCallBlocks(alloc);
    try testInheritanceIncludeAndImport(alloc);
    try testAutoEscapeWhitespaceSyntaxFuelAndErrors(alloc);
    try testOptimizerAnalyzerSandboxCacheAndExtras(alloc);

    std.debug.print("testPkgMinijinja: ALL TESTS PASSED\n", .{});
}
