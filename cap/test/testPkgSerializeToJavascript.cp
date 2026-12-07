// Tests for serialize-to-javascript (crates.io/serialize-to-javascript@0.1.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    FREEZE_REVIVER,
    RawValue,
    Options,
    Serialized,
    TemplateField,
    SerializedOnce,
    estimatedCapacity,
    escapeJsonParse,
    jsonEscape,
    raw,
    serialize,
    renderTemplate,
} from "serialize-to-javascript";

test("serialize-to-javascript: Serialized.new and escape single quotes/backslashes", () => {
    const alloc = std.testing.allocator;

    const rv = try RawValue.fromValidated("\"foo'bar\"");
    let ser = try Serialized.new(alloc, rv, Options.default());
    defer ser.deinit(alloc);
    expect(std.mem.eql(u8, ser.asStr(), "JSON.parse('\"foo\\'bar\"')")).toBe(true);

    const rv_bs = RawValue.fromRaw("\"a\\\\b'c\"");
    let ser_bs = try Serialized.new(alloc, rv_bs, Options.withFreeze(true));
    defer ser_bs.deinit(alloc);
    expect(std.mem.endsWith(u8, ser_bs.asStr(), FREEZE_REVIVER ++ ")")).toBe(true);
    expect(std.mem.indexOf(u8, ser_bs.asStr(), "\\\\\\\\") != null).toBe(true);

    expect(estimatedCapacity(rv, Options.default())).toBe(14 + rv.get().len);
    expect(estimatedCapacity(rv, Options.withFreeze(true))).toBe(14 + rv.get().len + FREEZE_REVIVER.len);
});

test("serialize-to-javascript: serialize primitives, raw, and XSS-safe jsonEscape", () => {
    const alloc = std.testing.allocator;

    let s_str = try serialize(alloc, "hello'world</script>", Options.default());
    defer s_str.deinit(alloc);
    expect(std.mem.indexOf(u8, s_str.asStr(), "</script>") == null).toBe(true);
    expect(std.mem.indexOf(u8, s_str.asStr(), "\\u003c/script\\u003e") != null).toBe(true);

    let s_num = try serialize(alloc, i32(42), Options.default());
    defer s_num.deinit(alloc);
    expect(std.mem.eql(u8, s_num.asStr(), "JSON.parse('42')")).toBe(true);

    let s_bool = try serialize(alloc, true, Options.default());
    defer s_bool.deinit(alloc);
    expect(std.mem.eql(u8, s_bool.asStr(), "JSON.parse('true')")).toBe(true);

    let r = try raw(alloc, "console.log('hi')");
    defer r.deinit(alloc);
    expect(std.mem.eql(u8, r.asStr(), "console.log('hi')")).toBe(true);

    const esc = try jsonEscape(alloc, "<tag>&'\"line\xe2\x80\xa8sep");
    defer alloc.free(esc);
    expect(std.mem.indexOf(u8, esc, "\\u003c") != null).toBe(true);
    expect(std.mem.indexOf(u8, esc, "\\u003e") != null).toBe(true);
    expect(std.mem.indexOf(u8, esc, "\\u0026") != null).toBe(true);
    expect(std.mem.indexOf(u8, esc, "\\u0027") != null).toBe(true);
    expect(std.mem.indexOf(u8, esc, "\\u2028") != null).toBe(true);
});

test("serialize-to-javascript: renderTemplate and SerializedOnce", () => {
    const alloc = std.testing.allocator;

    const tpl = "const k = __TEMPLATE_key__; const n = __TEMPLATE_len__; __RAW_script__;";
    const fields: [3]TemplateField = [
        TemplateField.jsonField("key", "\"asdf\""),
        TemplateField.jsonField("len", "4"),
        TemplateField.rawField("script", "console.log('ok')"),
    ];
    let rendered = try renderTemplate(alloc, tpl, &fields, Options.default());
    defer rendered.deinit(alloc);
    expect(std.mem.eql(
        u8,
        rendered.asStr(),
        "const k = JSON.parse('\"asdf\"'); const n = JSON.parse('4'); console.log('ok');",
    )).toBe(true);

    let once = try SerializedOnce.fromValue(alloc, "val'1");
    defer once.deinit(alloc);
    let js = try once.intoJavascriptStringLiteral(alloc, Options.default());
    defer js.deinit(alloc);
    expect(std.mem.eql(u8, js.asStr(), "JSON.parse('\"val\\'1\"')")).toBe(true);
});
