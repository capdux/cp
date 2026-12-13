// cap/test/testPkgAskama.cp — Comprehensive unit tests for askama package
import { test, expect } from "cap:test";
import {
    ValuesStore,
    Template,
    TemplateConfig,
    TemplateRegistry,
    renderTemplate,
    renderTemplateWithConfig,
    escapeHtml,
    escapeHtmlNamed,
    EscaperKind,
    escape,
    truncate,
    center,
    pluralize,
    wordcount,
    linebreaks,
    linebreaksbr,
    paragraphbreaks,
    capitalize,
    title,
    upper,
    lower,
    replace,
    reverseStr,
    indent,
    filesizeformat,
    urlencode,
    urlencodeStrict,
    jsonFilter,
    uniqueStrs,
    rejectStrs,
    strEq,
} from "askama";

test("askama: HTML escaping, text filters, humansize, urlencode, and json filter", () => {
    expect(strEq(escapeHtml("<script>alert(\"x\" & 'y')</script>").asSlice(), "&#60;script&#62;alert(&#34;x&#34; &#38; &#39;y&#39;)&#60;/script&#62;")).toBe(true);
    expect(strEq(escapeHtmlNamed("<b>A & B</b>").asSlice(), "&lt;b&gt;A &amp; B&lt;/b&gt;")).toBe(true);
    expect(strEq(escape("<a>", EscaperKind.Text).asSlice(), "<a>")).toBe(true);

    expect(strEq(upper("hello").asSlice(), "HELLO")).toBe(true);
    expect(strEq(lower("WORLD").asSlice(), "world")).toBe(true);
    expect(strEq(capitalize("hELLO wORLD").asSlice(), "Hello world")).toBe(true);
    expect(strEq(title("hello askama world").asSlice(), "Hello Askama World")).toBe(true);
    expect(strEq(truncate("hello world", 5).asSlice(), "hello...")).toBe(true);
    expect(strEq(center("hi", 6).asSlice(), "  hi  ")).toBe(true);
    expect(strEq(pluralize(1, "item", "items"), "item")).toBe(true);
    expect(strEq(pluralize(3, "item", "items"), "items")).toBe(true);
    expect(wordcount("  one   two\tthree\nfour ") == 4).toBe(true);
    expect(strEq(replace("a-b-c", "-", "_").asSlice(), "a_b_c")).toBe(true);
    expect(strEq(reverseStr("abcde").asSlice(), "edcba")).toBe(true);
    expect(strEq(linebreaksbr("a\nb").asSlice(), "a<br/>b")).toBe(true);
    expect(strEq(linebreaks("a\nb\n\nc").asSlice(), "<p>a<br/>b</p><p>c</p>")).toBe(true);
    expect(strEq(paragraphbreaks("a\nb\n\nc").asSlice(), "<p>a\nb</p><p>c</p>")).toBe(true);

    expect(strEq(filesizeformat(512, 2).asSlice(), "512 B")).toBe(true);
    expect(strEq(filesizeformat(1500, 2).asSlice(), "1.5 kB")).toBe(true);
    expect(strEq(filesizeformat(2500000, 2).asSlice(), "2.5 MB")).toBe(true);

    expect(strEq(urlencode("a/b c?d=1").asSlice(), "a/b%20c%3Fd%3D1")).toBe(true);
    expect(strEq(urlencodeStrict("a/b").asSlice(), "a%2Fb")).toBe(true);

    expect(strEq(indent("line1\nline2", 2, false, false).asSlice(), "line1\n  line2")).toBe(true);

    let arr: [4][]const u8 = ["a", "b", "a", "c"];
    const u = uniqueStrs(arr[0 .. 4]);
    expect(u.len == 3).toBe(true);
    const r = rejectStrs(arr[0 .. 4], "a");
    expect(r.len == 2).toBe(true);

    let vals = ValuesStore.new();
    const sid = vals.addStr("<script>");
    expect(strEq(jsonFilter(vals, sid).asSlice(), "\"\\u003cscript\\u003e\"")).toBe(true);
});

test("askama: full Jinja2 template rendering with auto-escape, filters, if/elif/else, for loop, let, comments", () => {
    let vals = ValuesStore.new();
    vals.setStr("title", "Askama <CP>");
    vals.setStr("raw_html", "<b>bold</b>");
    vals.setInt("count", 2);
    vals.setUint("size", 1500);
    let items: [3]usize = [
        vals.addStr("alpha"),
        vals.addStr("beta"),
        vals.addStr("gamma"),
    ];
    vals.setRoot("items", vals.addList(items[0 .. 3]));

    const tpl = "{# header #}<h1>{{ title }}</h1>{{ raw_html | safe }} {% if count == 2 %}{{ count }} item{{ count | pluralize(\"\", \"s\") }}{% else %}other{% endif %} ({{ size | filesizeformat }}) [{% for x in items %}{{ loop.index }}:{{ x | upper }}{% if not loop.last %},{% endif %}{% endfor %}]";
    const res = renderTemplate(tpl, *vals);
    expect(res.ok).toBe(true);
    const expected = "<h1>Askama &#60;CP&#62;</h1><b>bold</b> 2 items (1.5 kB) [1:ALPHA,2:BETA,3:GAMMA]";
    expect(strEq(res.value.asSlice(), expected)).toBe(true);
});

test("askama: TemplateRegistry with include, whitespace trimming, and default filter", () => {
    let reg = TemplateRegistry.new();
    reg.register("badge", "[{{ label | default(\"N/A\") | trim | upper }}]");
    reg.register("page", "Start  {%- include \"badge\" -%}  End");

    let vals = ValuesStore.new();
    vals.setStr("label", "  ok  ");
    const r1 = reg.render("page", *vals);
    expect(r1.ok).toBe(true);
    expect(strEq(r1.value.asSlice(), "Start[OK]End")).toBe(true);

    let vals2 = ValuesStore.new();
    const r2 = reg.render("page", *vals2);
    expect(r2.ok).toBe(true);
    expect(strEq(r2.value.asSlice(), "Start[N/A]End")).toBe(true);
});
