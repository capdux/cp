import {
    IntlMessageFormat,
    FormatValue,
    FormatsConfig,
    PluralType,
    selectPluralRule,
} from "../../packages/intl-messageformat/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    const cfg = FormatsConfig{};

    // 1. Simple argument interpolation
    const m1 = try IntlMessageFormat.init(alloc, "Hello, {name}!", "en-US", cfg);
    const r1 = try m1.format(alloc, &.{ FormatValue.str("name", "World") });
    try std.testing.expectEqualStrings("Hello, World!", r1);
    try std.testing.expectEqualStrings("en-US", m1.resolvedOptions().locale);

    // 2. Number styles: percent, integer, currency
    const m2 = try IntlMessageFormat.init(alloc, "Done: {p, number, percent} ({n, number, integer}) {c, number, currency}", "en-US", cfg);
    const r2 = try m2.format(alloc, &.{
        FormatValue.num("p", 0.75),
        FormatValue.num("n", 42.6),
        FormatValue.num("c", 19.5),
    });
    try std.testing.expectEqualStrings("Done: 75% (43) $19.50", r2);

    // 3. Plural with offset, exact match =0, and # replacement
    const m3 = try IntlMessageFormat.init(
        alloc,
        "{count, plural, offset:1 =0 {No photos} =1 {One photo} one {You and # other} other {You and # others}}",
        "en-US",
        cfg,
    );
    try std.testing.expectEqualStrings("No photos", try m3.format(alloc, &.{ FormatValue.int("count", 0) }));
    try std.testing.expectEqualStrings("One photo", try m3.format(alloc, &.{ FormatValue.int("count", 1) }));
    try std.testing.expectEqualStrings("You and 1 other", try m3.format(alloc, &.{ FormatValue.int("count", 2) }));
    try std.testing.expectEqualStrings("You and 4 others", try m3.format(alloc, &.{ FormatValue.int("count", 5) }));

    // 4. Select & selectordinal
    const m4 = try IntlMessageFormat.init(
        alloc,
        "{gender, select, female {She} male {He} other {They}} finished {place, selectordinal, one {#st} two {#nd} few {#rd} other {#th}}.",
        "en-US",
        cfg,
    );
    const r4 = try m4.format(alloc, &.{
        FormatValue.str("gender", "female"),
        FormatValue.int("place", 2),
    });
    try std.testing.expectEqualStrings("She finished 2nd.", r4);

    // 5. XML-like tags + apostrophe escaping
    const m5 = try IntlMessageFormat.init(alloc, "Click <b>{label}</b> '{raw}'!", "en-US", cfg);
    const r5 = try m5.format(alloc, &.{
        FormatValue.str("label", "here"),
        FormatValue.tag("b", "<strong>", "</strong>"),
    });
    try std.testing.expectEqualStrings("Click <strong>here</strong> {raw}!", r5);

    // 6. Missing value error & plural rule locales
    const miss = m1.format(alloc, &.{});
    try std.testing.expectError(error.MissingValue, miss);
    try std.testing.expectEqualStrings("few", selectPluralRule("ru", 3.0, PluralType.cardinal));
    try std.testing.expectEqualStrings("other", selectPluralRule("zh", 1.0, PluralType.cardinal));
}
