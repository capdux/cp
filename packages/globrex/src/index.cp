// Source: npm/globrex@0.1.2 (https://github.com/terkelg/globrex, MIT) | Upstream LOC: 271 -> CP LOC: 476 (175.6%)
//
// 1:1 pure CP port of globrex@0.1.2 (https://github.com/terkelg/globrex).
// Converts any glob pattern to a regular expression pattern string with
// optional extended globs, globstar, strict slashes, and filepath segment output.

const std = @import("std");

/// POSIX separator regex fragment.
pub const SEP_POSIX: []const u8 = "\\/";
/// Windows separator regex fragment.
pub const SEP_WIN: []const u8 = "\\\\+";
/// POSIX escaped separator for character classes.
pub const SEP_ESC_POSIX: []const u8 = "/";
/// Windows escaped separator for character classes.
pub const SEP_ESC_WIN: []const u8 = "\\\\";

/// Globstar regex fragment matching zero or more path segments.
pub const GLOBSTAR: []const u8 = "((?:[^/]*(?:/|$))*)";
/// Wildcard regex fragment matching a single path segment.
pub const WILDCARD: []const u8 = "([^/]*)";

/// POSIX globstar segment pattern.
pub const GLOBSTAR_SEGMENT_POSIX: []const u8 = "((?:[^/]*(?:/|$))*)";
/// Windows globstar segment pattern.
pub const GLOBSTAR_SEGMENT_WIN: []const u8 = "((?:[^\\\\]*(?:\\\\|$))*)";

/// POSIX wildcard segment pattern.
pub const WILDCARD_SEGMENT_POSIX: []const u8 = "([^/]*)";
/// Windows wildcard segment pattern.
pub const WILDCARD_SEGMENT_WIN: []const u8 = "([^\\\\]*)";

/// Configuration options for `globrex`.
pub struct GlobrexOptions {
    /// Support advanced ext globbing (`+(a|b)`, `!(a|b)`, `?(a|b)`, `*(a|b)`, `@(a|b)`, `{a,b}`, `[a-z]`).
    extended: bool = false,
    /// Support globstar (`**`) matching across path segments.
    globstar: bool = false,
    /// Be strict about multiple consecutive slashes (`//`). When false, consecutive `/` become `\/?`.
    strict: bool = false,
    /// Parse as filepath for extra path-related features (`path.regex`, `path.segments`, `path.globstar`).
    filepath: bool = false,
    /// RegExp flags string (e.g. `"g"`, `"i"`, `"gi"`). When `"g"` is absent, patterns are anchored with `^...$`.
    flags: []const u8 = "",
    /// Emulate Windows path separators (`\\+`) for `filepath` output.
    isWin: bool = false,
}

/// Returns the default `GlobrexOptions`.
pub fn defaultOptions(): GlobrexOptions {
    return GlobrexOptions{};
}

/// Path-specific regular expression output produced when `opts.filepath` is true.
pub struct GlobrexPathResult {
    /// Full filepath regex pattern string.
    regex: []u8,
    /// RegExp flags copied from options.
    flags: []u8,
    /// Per-segment regex pattern strings.
    segments: [][]u8,
    /// Globstar segment regex pattern string.
    globstar: []u8,

    /// Free all owned memory in this path result.
    pub fn deinit(allocator: std.mem.Allocator) {
        allocator.free(_.regex);
        allocator.free(_.flags);
        for (seg of _.segments) {
            allocator.free(seg);
        }
        allocator.free(_.segments);
        allocator.free(_.globstar);
    }
}

/// Result returned by `globrex`.
pub struct GlobrexResult {
    /// Compiled regular expression pattern string.
    regex: []u8,
    /// RegExp flags copied from options.
    flags: []u8,
    /// Optional filepath breakdown (present when `opts.filepath` is true).
    path: GlobrexPathResult? = null,

    /// Free all owned memory in this result.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.regex);
        allocator.free(_.flags);
        if (p_val := _.path) {
            let p = p_val;
            p.deinit(allocator);
            _.path = null;
        }
    }
}

/// Internal target filter for `add`.
enum AddOnly {
    Both,
    Regex,
    Path,
}

/// Internal options for `GlobrexBuilder.appendStr`.
struct AddOpts {
    split: bool = false,
    last: bool = false,
    only: AddOnly = AddOnly.Both,
}

/// Checks whether a RegExp flags string contains a specific flag byte (e.g. `'g'`).
pub fn hasFlag(flags: []const u8, flag: u8): bool {
    for (ch of flags) {
        if (ch == flag) return true;
    }
    return false;
}

/// Internal builder maintaining mutable buffers for `globrex`.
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
        for (seg of _.pathSegments.items) {
            _.allocator.free(seg);
        }
        _.pathSegments.deinit(_.allocator);
    }

    /// Helper function to build regex string and filepath segments.
    pub fn appendStr(*_, str: []const u8, addOpts: AddOpts) -> !void {
        if (addOpts.only != AddOnly.Path) {
            try _.regexBuf.appendSlice(_.allocator, str);
        }
        if (_.opts.filepath && addOpts.only != AddOnly.Regex) {
            if (std.mem.eql(u8, str, "\\/")) {
                try _.pathRegexBuf.appendSlice(_.allocator, _.sep);
            } else {
                try _.pathRegexBuf.appendSlice(_.allocator, str);
            }
            if (addOpts.split) {
                if (addOpts.last) {
                    try _.segmentBuf.appendSlice(_.allocator, str);
                }
                if (_.segmentBuf.items.len > 0) {
                    if (!_.hasGFlag) {
                        const anchored = try std.fmt.allocPrint(_.allocator, "^{s}$", .{_.segmentBuf.items});
                        try _.pathSegments.append(_.allocator, anchored);
                    } else {
                        const duped = try _.allocator.dupe(u8, _.segmentBuf.items);
                        try _.pathSegments.append(_.allocator, duped);
                    }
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

/// Convert any glob pattern to a regular expression object (pattern + flags + optional path segments).
///
/// Mirrors `globrex(glob, opts)` from npm `globrex@0.1.2`.
pub fn globrex(allocator: std.mem.Allocator, glob: []const u8, opts: GlobrexOptions) -> !GlobrexResult {
    let builder = GlobrexBuilder.init(allocator, opts);
    defer builder.deinit();

    // If we are doing extended matching, this boolean is true when we are inside
    // a group (eg {*.html,*.js}), and false otherwise.
    let inGroup: bool = false;
    let inRange: bool = false;

    // extglob stack. Keep track of scope
    let ext = std.ArrayList(u8).empty;
    defer ext.deinit(allocator);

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
            if (hasNext && n == '/' && !opts.strict) {
                try builder.regexBuf.append(allocator, '?');
            }
            continue;
        }

        if (c == '(') {
            if (ext.items.len > 0) {
                try builder.appendByte(c, AddOpts{});
                continue;
            }
            try builder.appendEscapedByte(c, AddOpts{});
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
                continue;
            }
            try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }

        if (c == '|') {
            if (ext.items.len > 0) {
                try builder.appendByte(c, AddOpts{});
                continue;
            }
            try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }

        if (c == '+') {
            if (hasNext && n == '(' && opts.extended) {
                try ext.append(allocator, c);
                continue;
            }
            try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }

        if (c == '@' && opts.extended) {
            if (hasNext && n == '(') {
                try ext.append(allocator, c);
                continue;
            }
        }

        if (c == '!') {
            if (opts.extended) {
                if (inRange) {
                    try builder.appendByte('^', AddOpts{});
                    continue;
                }
                if (hasNext && n == '(') {
                    try ext.append(allocator, c);
                    try builder.appendStr("(?!", AddOpts{});
                    i += 1;
                    continue;
                }
                try builder.appendEscapedByte(c, AddOpts{});
                continue;
            }
            try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }

        if (c == '?') {
            if (opts.extended) {
                if (hasNext && n == '(') {
                    try ext.append(allocator, c);
                } else {
                    try builder.appendByte('.', AddOpts{});
                }
                continue;
            }
            try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }

        if (c == '[') {
            if (inRange && hasNext && n == ':') {
                i += 1; // skip '[' so i points at ':'
                const valStart = i + 1;
                i += 1;
                while (i < glob.len && glob[i] != ':') {
                    i += 1;
                }
                const value = glob[valStart..i];
                if (std.mem.eql(u8, value, "alnum")) {
                    try builder.appendStr("(\\w|\\d)", AddOpts{});
                } else if (std.mem.eql(u8, value, "space")) {
                    try builder.appendStr("\\s", AddOpts{});
                } else if (std.mem.eql(u8, value, "digit")) {
                    try builder.appendStr("\\d", AddOpts{});
                }
                if (i < glob.len) {
                    i += 1; // skip last ']'
                }
                continue;
            }
            if (opts.extended) {
                inRange = true;
                try builder.appendByte(c, AddOpts{});
                continue;
            }
            try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }

        if (c == ']') {
            if (opts.extended) {
                inRange = false;
                try builder.appendByte(c, AddOpts{});
                continue;
            }
            try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }

        if (c == '{') {
            if (opts.extended) {
                inGroup = true;
                try builder.appendByte('(', AddOpts{});
                continue;
            }
            try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }

        if (c == '}') {
            if (opts.extended) {
                inGroup = false;
                try builder.appendByte(')', AddOpts{});
                continue;
            }
            try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }

        if (c == ',') {
            if (inGroup) {
                try builder.appendByte('|', AddOpts{});
                continue;
            }
            try builder.appendEscapedByte(c, AddOpts{});
            continue;
        }

        if (c == '*') {
            if (hasNext && n == '(' && opts.extended) {
                try ext.append(allocator, c);
                continue;
            }
            // Move over all consecutive "*"'s.
            // Also store the previous and next characters.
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
                // globstar is disabled, so treat any number of "*" as one
                try builder.appendStr(".*", AddOpts{});
            } else {
                // globstar is enabled, so determine if this is a globstar segment
                const isGlobstar =
                    starCount > 1 &&
                    (!hasPrev || prevChar == '/') &&
                    (!hasAfter || nextChar == '/');
                if (isGlobstar) {
                    // it's a globstar, so match zero or more path segments
                    try builder.appendStr(GLOBSTAR, AddOpts{ .only = AddOnly.Regex });
                    try builder.appendStr(builder.globstarSegment, AddOpts{
                        .only = AddOnly.Path,
                        .last = true,
                        .split = true,
                    });
                    i += 1; // move over the "/"
                } else {
                    // it's not a globstar, so only match one path segment
                    try builder.appendStr(WILDCARD, AddOpts{ .only = AddOnly.Regex });
                    try builder.appendStr(builder.wildcardSegment, AddOpts{ .only = AddOnly.Path });
                }
            }
            continue;
        }

        try builder.appendByte(c, AddOpts{});
    }

    // When regexp 'g' flag is specified don't constrain the regular expression with ^ & $
    const finalRegex = if (!builder.hasGFlag)
        try std.fmt.allocPrint(allocator, "^{s}$", .{builder.regexBuf.items})
    else
        try allocator.dupe(u8, builder.regexBuf.items);

    const finalFlags = try allocator.dupe(u8, opts.flags);

    let pathResult: GlobrexPathResult? = null;
    if (opts.filepath) {
        const finalSegment = if (!builder.hasGFlag)
            try std.fmt.allocPrint(allocator, "^{s}$", .{builder.segmentBuf.items})
        else
            try allocator.dupe(u8, builder.segmentBuf.items);
        try builder.pathSegments.append(allocator, finalSegment);

        const finalPathRegex = if (!builder.hasGFlag)
            try std.fmt.allocPrint(allocator, "^{s}$", .{builder.pathRegexBuf.items})
        else
            try allocator.dupe(u8, builder.pathRegexBuf.items);

        const finalGlobstar = if (!builder.hasGFlag)
            try std.fmt.allocPrint(allocator, "^{s}$", .{builder.globstarSegment})
        else
            try allocator.dupe(u8, builder.globstarSegment);

        const pathFlags = try allocator.dupe(u8, opts.flags);
        const ownedSegments = try builder.pathSegments.toOwnedSlice(allocator);

        pathResult = GlobrexPathResult{
            .regex = finalPathRegex,
            .flags = pathFlags,
            .segments = ownedSegments,
            .globstar = finalGlobstar,
        };
    }

    return GlobrexResult{
        .regex = finalRegex,
        .flags = finalFlags,
        .path = pathResult,
    };
}
