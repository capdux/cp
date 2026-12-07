// High-level chainable SVGPathData container (npm/svg-pathdata@9.0.0)

const std = @import("std");
import { SVGCommand, Bounds } from "./types.cp";
import { encodeSVGPath } from "./encoder.cp";
import { SVGPathDataParser } from "./parser.cp";
import {
    roundCommands,
    toAbsCommands,
    toRelCommands,
    normalizeHVZCommands,
    normalizeSTCommands,
    qtToCCommands,
    sanitizeCommands,
    matrixCommands,
    rotateCommands,
    translateCommands,
    scaleCommands,
    skewXCommands,
    skewYCommands,
    xAxisSymmetryCommands,
    yAxisSymmetryCommands,
    aToCCommands,
    annotateArcsCommands,
    calculateBounds,
    removeCollinearCommands,
    reversePathCommands,
} from "./transformers.cp";

/// Parse an SVG path string into a newly allocated slice of `SVGCommand`.
pub fn parseSVGPath(alloc: std.mem.Allocator, path: []const u8): ![]SVGCommand {
    let parser = SVGPathDataParser.init(alloc);
    defer parser.deinit();
    let cmds: std.ArrayList(SVGCommand) = .empty;
    errdefer cmds.deinit(alloc);
    try parser.parse(path, &cmds);
    try parser.finish(&cmds);
    return try cmds.toOwnedSlice(alloc);
}

/// Owning, chainable SVGPathData representation with full transformation methods.
pub struct SVGPathData {
    alloc: std.mem.Allocator,
    commands: std.ArrayList(SVGCommand) = .empty,

    pub static fn parse(alloc: std.mem.Allocator, path: []const u8): !SVGPathData {
        let parser = SVGPathDataParser.init(alloc);
        defer parser.deinit();
        let cmds: std.ArrayList(SVGCommand) = .empty;
        errdefer cmds.deinit(alloc);
        try parser.parse(path, &cmds);
        try parser.finish(&cmds);
        return SVGPathData{ alloc: alloc, commands: cmds };
    }

    pub static fn fromCommands(alloc: std.mem.Allocator, cmds: []const SVGCommand): !SVGPathData {
        let list: std.ArrayList(SVGCommand) = .empty;
        errdefer list.deinit(alloc);
        try list.appendSlice(alloc, cmds);
        return SVGPathData{ alloc: alloc, commands: list };
    }

    pub fn deinit(*_) {
        _.commands.deinit(_.alloc);
    }

    pub fn slice(): []const SVGCommand {
        return _.commands.items;
    }

    pub fn encode(): ![]u8 {
        return try encodeSVGPath(_.alloc, _.commands.items);
    }

    pub fn getBounds(): !Bounds {
        return try calculateBounds(_.alloc, _.commands.items);
    }

    pub fn round(*_, round_val: f64): *SVGPathData {
        roundCommands(_.commands.items, round_val);
        return _;
    }

    pub fn toAbs(*_): !*SVGPathData {
        try toAbsCommands(_.commands.items);
        return _;
    }

    pub fn toRel(*_): !*SVGPathData {
        try toRelCommands(_.commands.items);
        return _;
    }

    pub fn normalizeHVZ(*_, norm_z: bool, norm_h: bool, norm_v: bool, norm_c: bool): !*SVGPathData {
        try normalizeHVZCommands(_.commands.items, norm_z, norm_h, norm_v, norm_c);
        return _;
    }

    pub fn normalizeST(*_): !*SVGPathData {
        try normalizeSTCommands(_.commands.items);
        return _;
    }

    pub fn qtToC(*_): !*SVGPathData {
        try qtToCCommands(_.commands.items);
        return _;
    }

    pub fn aToC(*_): !*SVGPathData {
        const next = try aToCCommands(_.alloc, _.commands.items);
        _.commands.deinit(_.alloc);
        _.commands = std.ArrayList(SVGCommand).fromOwnedSlice(next);
        return _;
    }

    pub fn sanitize(*_, eps: f64): !*SVGPathData {
        const next = try sanitizeCommands(_.alloc, _.commands.items, eps);
        _.commands.deinit(_.alloc);
        _.commands = std.ArrayList(SVGCommand).fromOwnedSlice(next);
        return _;
    }

    pub fn translate(*_, dx: f64, dy: f64): !*SVGPathData {
        try translateCommands(_.commands.items, dx, dy);
        return _;
    }

    pub fn scale(*_, sx: f64, sy: f64): !*SVGPathData {
        try scaleCommands(_.commands.items, sx, sy);
        return _;
    }

    pub fn rotate(*_, angle_rad: f64, x: f64, y: f64): !*SVGPathData {
        try rotateCommands(_.commands.items, angle_rad, x, y);
        return _;
    }

    pub fn matrix(*_, a: f64, b: f64, c: f64, d: f64, e: f64, f: f64): !*SVGPathData {
        try matrixCommands(_.commands.items, a, b, c, d, e, f);
        return _;
    }

    pub fn skewX(*_, angle_rad: f64): !*SVGPathData {
        try skewXCommands(_.commands.items, angle_rad);
        return _;
    }

    pub fn skewY(*_, angle_rad: f64): !*SVGPathData {
        try skewYCommands(_.commands.items, angle_rad);
        return _;
    }

    pub fn xSymmetry(*_, x_offset: f64): !*SVGPathData {
        try xAxisSymmetryCommands(_.commands.items, x_offset);
        return _;
    }

    pub fn ySymmetry(*_, y_offset: f64): !*SVGPathData {
        try yAxisSymmetryCommands(_.commands.items, y_offset);
        return _;
    }

    pub fn annotateArcs(*_): !*SVGPathData {
        try annotateArcsCommands(_.commands.items);
        return _;
    }

    pub fn reverse(*_, preserve_subpath_order: bool): !*SVGPathData {
        const next = try reversePathCommands(_.alloc, _.commands.items, preserve_subpath_order);
        _.commands.deinit(_.alloc);
        _.commands = std.ArrayList(SVGCommand).fromOwnedSlice(next);
        return _;
    }

    pub fn removeCollinear(*_): !*SVGPathData {
        const next = try removeCollinearCommands(_.alloc, _.commands.items);
        _.commands.deinit(_.alloc);
        _.commands = std.ArrayList(SVGCommand).fromOwnedSlice(next);
        return _;
    }
}
