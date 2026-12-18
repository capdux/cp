// Tests for interpolator (crates.io/interpolator@0.5.0)
const std = @import("std");
import { test, expect, expectEqual } from "cap:test";
import {
    Context,
    ContextBuilder,
    ListBuilder,
    Entry,
    Formattable,
    FormatOptions,
    ErrorDetail,
    Template,
    format,
    formatWithDetails,
    formatWithOptions,
    formatEntries,
    formatPositional,
    checkContextForTemplate,
    describePlaceholder,
} from "interpolator";

test("interpolator: named, positional, alignment, sign, zero-pad, radix, float precision", () => {
    const alloc = std.testing.allocator;
    let b = ContextBuilder.init(alloc);
    defer b.deinit();

    try b.putInt("value", 12);
    try b.putInt("hex", 255);
    try b.putFloat("pi", 3.14159);
    try b.putStr("name", "CP");
    try b.putPointer("ptr", 0x1a2b);

    const s1 = try b.format("{value:+05} | {hex:#06x} | {hex:X} | {hex:b} | {hex:o}");
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "+0012 | 0x00ff | FF | 11111111 | 377")).toBe(true);

    const s2 = try b.format("{pi:.2} | {name:*^6} | {ptr:p} | {{escaped}}");
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "3.14 | **CP** | 0x1a2b | {escaped}")).toBe(true);

    const pos_items: [2]Formattable = [Formattable.fromStr("world"), Formattable.fromI32(42)];
    const s3 = try formatPositional(alloc, "hello {0}, answer={1} (auto={}, {})", &pos_items);
    defer alloc.free(s3);
    expect(std.mem.eql(u8, s3, "hello world, answer=42 (auto=world, 42)")).toBe(true);
});

test("interpolator: :i iter formatting with ranges, negative index, and outer context", () => {
    const alloc = std.testing.allocator;
    let lb = ListBuilder.init(alloc);
    defer lb.deinit();
    try lb.pushStr("hello");
    try lb.pushStr("hi");
    try lb.pushStr("hey");

    let b = ContextBuilder.init(alloc);
    defer b.deinit();
    try b.putList("items", lb.items.items);
    try b.putChar("outside", '!');

    const out = try b.format("Greetings: {items:i..-1(`{}{outside}`)(, )} and `{items:i-1}{outside}`");
    defer alloc.free(out);
    expect(std.mem.eql(u8, out, "Greetings: `hello!`, `hi!` and `hey!`")).toBe(true);
});

test("interpolator: error diagnostics, feature gating, and compiled Template inspection", () => {
    const alloc = std.testing.allocator;
    let ctx = Context.init(alloc);
    defer ctx.deinit(alloc);
    try ctx.put("only_display", Formattable.display("abc"));

    // Missing trait impl: Debug on display-only value
    let detail: ErrorDetail = undefined;
    const res = formatWithDetails(alloc, "{only_display:?}", &ctx, &detail);
    expect(res == error.MissingTraitImpl).toBe(true);
    expect(detail.toError() == error.MissingTraitImpl).toBe(true);

    // Feature gating: displayOnly rejects :x
    const gated = formatWithOptions(alloc, "{only_display:x}", &ctx, FormatOptions.displayOnly(), &detail);
    expect(gated == error.UnsupportedOption).toBe(true);

    // Compiled template & pre-validation
    let tmpl = try Template.compile(alloc, "Hi {user:>4}, code={code:#x}!", null);
    defer tmpl.deinit(alloc);
    expectEqual(tmpl.placeholderCount(), @as(usize, 2));

    try ctx.put("user", Formattable.fromStr("Al"));
    try ctx.put("code", Formattable.fromI32(16));
    try checkContextForTemplate(alloc, tmpl, &ctx, null);

    const rendered = try tmpl.render(alloc, &ctx, null);
    defer alloc.free(rendered);
    expect(std.mem.eql(u8, rendered, "Hi   Al, code=0x10!")).toBe(true);

    const desc = try describePlaceholder(alloc, tmpl.segments.items[1].placeholder);
    defer alloc.free(desc);
    expect(std.mem.eql(u8, desc, "{user:>4}")).toBe(true);

    const entries: [1]Entry = [Entry.new("k", Formattable.fromBool(true))];
    const e_out = try formatEntries(alloc, "flag={k}", &entries);
    defer alloc.free(e_out);
    expect(std.mem.eql(u8, e_out, "flag=true")).toBe(true);
});
