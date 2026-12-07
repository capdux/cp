// SVG PathData encoder (npm/svg-pathdata@9.0.0)

const std = @import("std");
import {
    SVGCommand,
    SvgPathError,
    CLOSE_PATH,
    MOVE_TO,
    HORIZ_LINE_TO,
    VERT_LINE_TO,
    LINE_TO,
    CURVE_TO,
    SMOOTH_CURVE_TO,
    QUAD_TO,
    SMOOTH_QUAD_TO,
    ARC,
} from "./types.cp";

const WSP: u8 = ' ';

fn appendNum(out: *std.ArrayList(u8), alloc: std.mem.Allocator, val_in: f64): !void {
    const val: f64 = if (val_in == 0.0) 0.0 else val_in;
    let buf: [64]u8 = undefined;
    const formatted = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return error.OutOfMemory;
    try out.appendSlice(alloc, formatted);
}

fn appendPair(out: *std.ArrayList(u8), alloc: std.mem.Allocator, a: f64, b: f64): !void {
    try appendNum(out, alloc, a);
    try out.append(alloc, WSP);
    try appendNum(out, alloc, b);
}

/// Encode a slice of `SVGCommand` values into an SVG path `d` string.
pub fn encodeSVGPath(alloc: std.mem.Allocator, commands: []const SVGCommand): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    for (cmd of commands) {
        if (cmd.cmd_type == CLOSE_PATH) {
            try out.append(alloc, 'z');
        } else if (cmd.cmd_type == HORIZ_LINE_TO) {
            try out.append(alloc, if (cmd.relative) 'h' else 'H');
            try appendNum(&out, alloc, cmd.x);
        } else if (cmd.cmd_type == VERT_LINE_TO) {
            try out.append(alloc, if (cmd.relative) 'v' else 'V');
            try appendNum(&out, alloc, cmd.y);
        } else if (cmd.cmd_type == MOVE_TO) {
            try out.append(alloc, if (cmd.relative) 'm' else 'M');
            try appendPair(&out, alloc, cmd.x, cmd.y);
        } else if (cmd.cmd_type == LINE_TO) {
            try out.append(alloc, if (cmd.relative) 'l' else 'L');
            try appendPair(&out, alloc, cmd.x, cmd.y);
        } else if (cmd.cmd_type == CURVE_TO) {
            try out.append(alloc, if (cmd.relative) 'c' else 'C');
            try appendPair(&out, alloc, cmd.x1, cmd.y1);
            try out.append(alloc, WSP);
            try appendPair(&out, alloc, cmd.x2, cmd.y2);
            try out.append(alloc, WSP);
            try appendPair(&out, alloc, cmd.x, cmd.y);
        } else if (cmd.cmd_type == SMOOTH_CURVE_TO) {
            try out.append(alloc, if (cmd.relative) 's' else 'S');
            try appendPair(&out, alloc, cmd.x2, cmd.y2);
            try out.append(alloc, WSP);
            try appendPair(&out, alloc, cmd.x, cmd.y);
        } else if (cmd.cmd_type == QUAD_TO) {
            try out.append(alloc, if (cmd.relative) 'q' else 'Q');
            try appendPair(&out, alloc, cmd.x1, cmd.y1);
            try out.append(alloc, WSP);
            try appendPair(&out, alloc, cmd.x, cmd.y);
        } else if (cmd.cmd_type == SMOOTH_QUAD_TO) {
            try out.append(alloc, if (cmd.relative) 't' else 'T');
            try appendPair(&out, alloc, cmd.x, cmd.y);
        } else if (cmd.cmd_type == ARC) {
            try out.append(alloc, if (cmd.relative) 'a' else 'A');
            try appendPair(&out, alloc, cmd.rX, cmd.rY);
            try out.append(alloc, WSP);
            try appendNum(&out, alloc, cmd.xRot);
            try out.append(alloc, WSP);
            try out.append(alloc, if (cmd.lArcFlag != 0) '1' else '0');
            try out.append(alloc, WSP);
            try out.append(alloc, if (cmd.sweepFlag != 0) '1' else '0');
            try out.append(alloc, WSP);
            try appendPair(&out, alloc, cmd.x, cmd.y);
        } else {
            return SvgPathError.UnknownCommandType;
        }
    }

    return try out.toOwnedSlice(alloc);
}
