// Source: npm/globrex@0.1.2 (https://github.com/terkelg/globrex, MIT) | Upstream LOC: 271 -> CP LOC: 302 (111.4%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const SEP_POSIX: []const u8 = "\\/";
pub const SEP_WIN: []const u8 = "\\\\+";
pub const SEP_ESC_POSIX: []const u8 = "/";
pub const SEP_ESC_WIN: []const u8 = "\\\\";
pub const GLOBSTAR: []const u8 = "((?:[^/]*(?:/|$))*)";
pub const WILDCARD: []const u8 = "([^/]*)";
pub const GLOBSTAR_SEGMENT_POSIX: []const u8 = "((?:[^/]*(?:/|$))*)";
pub const GLOBSTAR_SEGMENT_WIN: []const u8 = "((?:[^\\\\]*(?:\\\\|$))*)";
pub const WILDCARD_SEGMENT_POSIX: []const u8 = "([^/]*)";
pub const WILDCARD_SEGMENT_WIN: []const u8 = "([^\\\\]*)";

pub struct GlobrexOptions {
    extended: bool = false,
    globstar: bool = false,
    strict: bool = false,
    filepath: bool = false,
    flags: []const u8 = "",
    isWin: bool = false,
}

pub fn defaultOptions(): GlobrexOptions { return GlobrexOptions{}; }

pub struct GlobrexPathResult {
    regex: []u8,
    flags: []u8,
    segments: [][]u8,
    globstar: []u8,

    pub fn deinit(allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.regex); }
        unsafe { allocator.free(_.flags); }
        for (seg of _.segments) unsafe { allocator.free(seg); }
        unsafe { allocator.free(_.segments); }
        unsafe { allocator.free(_.globstar); }
    }
}

pub struct GlobrexResult {
    regex: []u8,
    flags: []u8,
    path: GlobrexPathResult? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.regex); }
        unsafe { allocator.free(_.flags); }
        if (p_val := _.path) {
            let p = p_val;
            p.deinit(allocator);
            _.path = null;
        }
    }
}

enum AddOnly { Both, Regex, Path }

struct AddOpts {
    split: bool = false,
    last: bool = false,
    only: AddOnly = AddOnly.Both,
}

pub fn hasFlag(flags: []const u8, flag: u8): bool {
    return std.mem.indexOfScalar(u8, flags, flag) != null;
}

fn formatPattern(allocator: std.mem.Allocator, s: []const u8, hasGFlag: bool) -> ![]u8 {
    return if (!hasGFlag) try std.fmt.allocPrint(allocator, "^{s}$", .{s}) else try unsafe { allocator.dupe(u8, s) };
}

struct GlobrexBuilder {
    allocator: std.mem.Allocator,
    opts: GlobrexOptions,
    hasGFlag: bool,
    sep: []const u8,
    globstarSegment: []const u8,
    wildcardSegment: []const u8,
    regexBuf: std.ArrayList(u8),
    segmentBuf: std.ArrayList(u8),
    pathRegexBuf: std.ArrayList(u8),
    pathSegments: std.ArrayList([]u8),

    pub static fn init(allocator: std.mem.Allocator, opts: GlobrexOptions): GlobrexBuilder {
        return GlobrexBuilder{
            .allocator = allocator,
            .opts = opts,
            .hasGFlag = hasFlag(opts.flags, 'g'),
            .sep = if (opts.isWin) SEP_WIN else SEP_POSIX,
            .globstarSegment = if (opts.isWin) GLOBSTAR_SEGMENT_WIN else GLOBSTAR_SEGMENT_POSIX,
            .wildcardSegment = if (opts.isWin) WILDCARD_SEGMENT_WIN else WILDCARD_SEGMENT_POSIX,
            .regexBuf = std.ArrayList(u8).empty,
            .segmentBuf = std.ArrayList(u8).empty,
            .pathRegexBuf = std.ArrayList(u8).empty,
            .pathSegments = std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.regexBuf.deinit(_.allocator);
        _.segmentBuf.deinit(_.allocator);
        _.pathRegexBuf.deinit(_.allocator);
        for (seg of _.pathSegments.items) unsafe { _.allocator.free(seg); }
        _.pathSegments.deinit(_.allocator);
    }

    pub fn appendStr(*_, str: []const u8, addOpts: AddOpts) -> !void {
        if (addOpts.only != AddOnly.Path) try _.regexBuf.appendSlice(_.allocator, str);
        if (_.opts.filepath && addOpts.only != AddOnly.Regex) {
            const pstr = if (std.mem.eql(u8, str, "\\/")) _.sep else str;
            try _.pathRegexBuf.appendSlice(_.allocator, pstr);
            if (addOpts.split) {
                if (addOpts.last) try _.segmentBuf.appendSlice(_.allocator, str);
                if (_.segmentBuf.items.len > 0) {
                    try _.pathSegments.append(_.allocator, try formatPattern(_.allocator, _.segmentBuf.items, _.hasGFlag));
                }
                _.segmentBuf.clearRetainingCapacity();
            } else {
                try _.segmentBuf.appendSlice(_.allocator, str);
            }
        }
    }

    pub fn appendByte(*_, ch: u8, addOpts: AddOpts) -> !void {
        const buf: [1]u8 = [ch];
        try _.appendStr(buf[0..1], addOpts);
    }

    pub fn appendEscapedByte(*_, ch: u8, addOpts: AddOpts) -> !void {
        const buf: [2]u8 = ['\\', ch];
        try _.appendStr(buf[0..2], addOpts);
    }
}

pub fn globrex(allocator: std.mem.Allocator, glob: []const u8, opts: GlobrexOptions) -> !GlobrexResult {
    let builder = GlobrexBuilder.init(allocator, opts);
    defer builder.deinit();

    let inGroup: bool = false;
    let inRange: bool = false;
    let ext = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < glob.len) : (i += 1) {
        const c = glob[i];
        const hasNext = (i + 1) < glob.len;
        const n: u8 = if (hasNext) glob[i + 1] else 0;

        if (c == '\\' || c == '$' || c == '^' || c == '.' || c == '=') {
            try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }
        if (c == '/') {
            try builder.appendEscapedByte(c, AddOpts{ .split = true });
            if (hasNext && n == '/' && !opts.strict) try builder.regexBuf.append(allocator, '?');
            continue;
        }
        if (c == '(' || c == '|') {
            if (ext.items.len > 0) try builder.appendByte(c, AddOpts{}) else try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }
        if (c == ')') {
            if (ext.items.len > 0) {
                try builder.appendByte(c, AddOpts{});
                const extType = ext.pop() ?? 0;
                if (extType == '@') {
                    try builder.appendStr("{1}", AddOpts{});
                } else if (extType == '!') {
                    try builder.appendStr("([^\\/]*)", AddOpts{});
                } else {
                    try builder.appendByte(extType, AddOpts{});
                }
            } else {
                try builder.appendEscapedByte(c, AddOpts{});
            }
            continue;
        }
        if (c == '+') {
            if (hasNext && n == '(' && opts.extended) {
                try ext.appendByte(c);
            } else {
                try builder.appendEscapedByte(c, AddOpts{});
            }
            continue;
        }
        if (c == '@' && opts.extended && hasNext && n == '(') {
            try ext.appendByte(c);
            continue;
        }
        if (c == '!') {
            if (opts.extended) {
                if (inRange) {
                    try builder.appendByte('^', AddOpts{});
                    continue;
                }
                if (hasNext && n == '(') {
                    try ext.appendByte(c);
                    try builder.appendStr("(?!", AddOpts{});
                    i += 1;
                    continue;
                }
            }
            try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }
        if (c == '?') {
            if (opts.extended) {
                if (hasNext && n == '(') try ext.appendByte(c) else try builder.appendByte('.', AddOpts{});
            } else {
                try builder.appendEscapedByte(c, AddOpts{});
            }
            continue;
        }
        if (c == '[') {
            if (inRange && hasNext && n == ':') {
                i += 2;
                const valStart = i;
                while (i < glob.len && glob[i] != ':') i += 1;
                const value = glob[valStart..i];
                if (std.mem.eql(u8, value, "alnum")) {
                    try builder.appendStr("(\\w|\\d)", AddOpts{});
                } else if (std.mem.eql(u8, value, "space")) {
                    try builder.appendStr("\\s", AddOpts{});
                } else if (std.mem.eql(u8, value, "digit")) {
                    try builder.appendStr("\\d", AddOpts{});
                }
                if (i < glob.len) i += 1;
                continue;
            }
            if (opts.extended) {
                inRange = true;
                try builder.appendByte(c, AddOpts{});
            } else {
                try builder.appendEscapedByte(c, AddOpts{});
            }
            continue;
        }
        if (c == ']') {
            if (opts.extended) { inRange = false; try builder.appendByte(c, AddOpts{}); } else try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }
        if (c == '{') {
            if (opts.extended) { inGroup = true; try builder.appendByte('(', AddOpts{}); } else try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }
        if (c == '}') {
            if (opts.extended) { inGroup = false; try builder.appendByte(')', AddOpts{}); } else try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }
        if (c == ',') {
            if (inGroup) try builder.appendByte('|', AddOpts{}) else try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }
        if (c == '*') {
            if (hasNext && n == '(' && opts.extended) {
                try ext.appendByte(c);
                continue;
            }
            const hasPrev = i > 0;
            const prevChar: u8 = if (hasPrev) glob[i - 1] else 0;
            let starCount: usize = 1;
            while ((i + 1) < glob.len && glob[i + 1] == '*') {
                starCount += 1;
                i += 1;
            }
            const hasAfter = (i + 1) < glob.len;
            const nextChar: u8 = if (hasAfter) glob[i + 1] else 0;

            if (!opts.globstar) {
                try builder.appendStr(".*", AddOpts{});
            } else if (starCount > 1 && (!hasPrev || prevChar == '/') && (!hasAfter || nextChar == '/')) {
                try builder.appendStr(GLOBSTAR, AddOpts{ .only = AddOnly.Regex });
                try builder.appendStr(builder.globstarSegment, AddOpts{ .only = AddOnly.Path, .last = true, .split = true });
                i += 1;
            } else {
                try builder.appendStr(WILDCARD, AddOpts{ .only = AddOnly.Regex });
                try builder.appendStr(builder.wildcardSegment, AddOpts{ .only = AddOnly.Path });
            }
            continue;
        }

        try builder.appendByte(c, AddOpts{});
    }

    const finalRegex = try formatPattern(allocator, builder.regexBuf.items, builder.hasGFlag);
    const finalFlags = try unsafe { allocator.dupe(u8, opts.flags) };

    let pathResult: GlobrexPathResult? = null;
    if (opts.filepath) {
        try builder.pathSegments.append(allocator, try formatPattern(allocator, builder.segmentBuf.items, builder.hasGFlag));
        pathResult = GlobrexPathResult{
            .regex = try formatPattern(allocator, builder.pathRegexBuf.items, builder.hasGFlag),
            .flags = try unsafe { allocator.dupe(u8, opts.flags) },
            .segments = try builder.pathSegments.toOwnedSlice(allocator),
            .globstar = try formatPattern(allocator, builder.globstarSegment, builder.hasGFlag),
        };
    }

    return GlobrexResult{ .regex = finalRegex, .flags = finalFlags, .path = pathResult };
}
