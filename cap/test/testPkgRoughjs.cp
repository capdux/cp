import {
    RoughGenerator,
    RoughSVG,
    RoughOptions,
    RoughPoint,
    RoughFillStyle,
    opsToPath,
} from "../../packages/roughjs/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    const gen = RoughGenerator.init(RoughOptions{ .seed = 42 });

    // 1. Line determinism with same seed
    const l1 = try gen.line(alloc, 10, 10, 110, 10, null);
    const l2 = try gen.line(alloc, 10, 10, 110, 10, null);
    const p1 = try opsToPath(alloc, l1.sets[0], -1);
    const p2 = try opsToPath(alloc, l2.sets[0], -1);
    try std.testing.expectEqualStrings(p1, p2);
    try std.testing.expect(std.mem.indexOf(u8, p1, "M") != null);
    try std.testing.expect(std.mem.indexOf(u8, p1, "C") != null);

    // 2. Filled rectangle with hachure, solid, cross-hatch, zigzag, dashed, dots
    const styles: [7]RoughFillStyle = .{
        RoughFillStyle.hachure,
        RoughFillStyle.solid,
        RoughFillStyle.cross_hatch,
        RoughFillStyle.zigzag,
        RoughFillStyle.dashed,
        RoughFillStyle.dots,
        RoughFillStyle.zigzag_line,
    };
    for (st of styles) {
        const r = try gen.rectangle(alloc, 10, 20, 80, 60, RoughOptions{
            .seed = 7,
            .fill = "red",
            .fill_style = st,
            .hachure_gap = 8.0,
        });
        try std.testing.expectEqual(@as(usize, 2), r.sets.len);
        try std.testing.expect(r.sets[0].ops.len > 0);
        try std.testing.expect(r.sets[1].ops.len > 0);
    }

    // 3. Circle, ellipse, arc, curve, polygon
    const c = try gen.circle(alloc, 50, 50, 40, RoughOptions{ .seed = 9, .fill = "blue" });
    try std.testing.expectEqualStrings("circle", c.shape);
    try std.testing.expectEqual(@as(usize, 2), c.sets.len);

    const a = try gen.arc(alloc, 50, 50, 60, 60, 0.0, 3.14159, true, null);
    try std.testing.expect(a.sets[0].ops.len > 4);

    const tri: [3]RoughPoint = .{
        RoughPoint.init(0, 0),
        RoughPoint.init(50, 0),
        RoughPoint.init(25, 45),
    };
    const poly = try gen.polygon(alloc, &tri, RoughOptions{ .seed = 3, .fill = "green" });
    try std.testing.expectEqual(@as(usize, 2), poly.sets.len);

    const crv = try gen.curve(alloc, &tri, null);
    try std.testing.expect(crv.sets[0].ops.len > 0);

    // 4. SVG path parsing + RoughSVG markup generation
    const svg = RoughSVG.init(RoughOptions{ .seed = 11 });
    const markup = try svg.path(alloc, "M 0 0 L 40 0 L 40 40 Z", null);
    try std.testing.expect(std.mem.startsWith(u8, markup, "<g><path d=\""));
    try std.testing.expect(std.mem.endsWith(u8, markup, "</g>"));
}
