// SVG geometric shape builders (ellipse, rect, polyline, polygon) (npm/svg-pathdata@9.0.0)

const std = @import("std");
import { SVGCommand } from "./types.cp";
import { SVGPathData } from "./pathData.cp";

/// Creates an ellipse path centered at (cx, cy) with radii rx and ry.
pub fn createEllipse(alloc: std.mem.Allocator, rx: f64, ry: f64, cx: f64, cy: f64): !SVGPathData {
    const cmds: [4]SVGCommand = [
        SVGCommand.moveTo(false, cx + rx, cy),
        SVGCommand.arc(false, rx, ry, 0.0, 1, 1, cx - rx, cy),
        SVGCommand.arc(false, rx, ry, 0.0, 1, 1, cx + rx, cy),
        SVGCommand.closePath(),
    ];
    return try SVGPathData.fromCommands(alloc, &cmds);
}

/// Creates a rectangle path with optional rounded corners (rX, rY).
pub fn createRect(
    alloc: std.mem.Allocator,
    x: f64,
    y: f64,
    width: f64,
    height: f64,
    r_x: f64,
    r_y: f64,
): !SVGPathData {
    if (r_x == 0.0 or r_y == 0.0) {
        const cmds: [5]SVGCommand = [
            SVGCommand.moveTo(false, x, y),
            SVGCommand.lineTo(false, x + width, y),
            SVGCommand.lineTo(false, x + width, y + height),
            SVGCommand.lineTo(false, x, y + height),
            SVGCommand.closePath(),
        ];
        return try SVGPathData.fromCommands(alloc, &cmds);
    }

    const rx = if (r_x < width / 2.0) r_x else width / 2.0;
    const ry = if (r_y < height / 2.0) r_y else height / 2.0;
    const cmds: [10]SVGCommand = [
        SVGCommand.moveTo(false, x + rx, y),
        SVGCommand.lineTo(false, x + width - rx, y),
        SVGCommand.arc(false, rx, ry, 0.0, 0, 1, x + width, y + ry),
        SVGCommand.lineTo(false, x + width, y + height - ry),
        SVGCommand.arc(false, rx, ry, 0.0, 0, 1, x + width - rx, y + height),
        SVGCommand.lineTo(false, x + rx, y + height),
        SVGCommand.arc(false, rx, ry, 0.0, 0, 1, x, y + height - ry),
        SVGCommand.lineTo(false, x, y + ry),
        SVGCommand.arc(false, rx, ry, 0.0, 0, 1, x + rx, y),
        SVGCommand.closePath(),
    ];
    return try SVGPathData.fromCommands(alloc, &cmds);
}

/// Creates a polyline from flat coordinates [x1, y1, x2, y2, ...].
pub fn createPolyline(alloc: std.mem.Allocator, coords: []const f64): !SVGPathData {
    if (coords.len < 2) {
        return SVGPathData{ alloc: alloc };
    }
    let list: std.ArrayList(SVGCommand) = .empty;
    errdefer list.deinit(alloc);
    try list.append(alloc, SVGCommand.moveTo(false, coords[0], coords[1]));
    let i: usize = 2;
    while (i + 1 < coords.len) {
        try list.append(alloc, SVGCommand.lineTo(false, coords[i], coords[i + 1]));
        i += 2;
    }
    return SVGPathData{ alloc: alloc, commands: list };
}

/// Creates a closed polygon from flat coordinates [x1, y1, x2, y2, ...].
pub fn createPolygon(alloc: std.mem.Allocator, coords: []const f64): !SVGPathData {
    if (coords.len < 2) {
        return SVGPathData{ alloc: alloc };
    }
    let poly = try createPolyline(alloc, coords);
    errdefer poly.deinit();
    try poly.commands.append(alloc, SVGCommand.closePath());
    return poly;
}
