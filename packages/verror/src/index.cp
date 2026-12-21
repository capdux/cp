// Source: npm/verror@1.10.1 (https://github.com/joyent/node-verror, MIT) | Upstream LOC: 451 -> CP LOC: 467 (103.5%)
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Value passed to `sprintf` formatting in `VError` / `SError` / `WError`.
pub union(enum) SprintfArg {
    str: []const u8,
    int: i64,
    uint: u64,
    float: f64,
    boolean: bool,
    nil,
    undef,

    pub static fn s(val: []const u8): SprintfArg { return SprintfArg { str: val }; }
    pub static fn d(val: i64): SprintfArg { return SprintfArg { int: val }; }
    pub static fn u(val: u64): SprintfArg { return SprintfArg { uint: val }; }
    pub static fn f(val: f64): SprintfArg { return SprintfArg { float: val }; }
    pub static fn b(val: bool): SprintfArg { return SprintfArg { boolean: val }; }
    pub static fn nullArg(): SprintfArg { return SprintfArg.nil; }
    pub static fn undefArg(): SprintfArg { return SprintfArg.undef; }
}

/// Key-value informational property attached to an error (`jse_info`).
pub struct InfoEntry {
    pub key: []const u8,
    pub value: []const u8,

    pub static fn new(key: []const u8, value: []const u8): InfoEntry {
        return InfoEntry { key: key, value: value };
    }
}

pub enum VErrorKind {
    VError,
    SError,
    WError,
    MultiError,
}

pub struct VErrorOptions {
    pub name: ([]const u8)? = null,
    pub cause: (*const VError)? = null,
    pub strict: bool = false,
    pub skipCauseMessage: bool = false,
    pub info: []const InfoEntry = &.{},
    pub stack: ([]const u8)? = null,
}

fn appendEscapedJsonString(a: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(a, '"');
    for (i of 0..s.len) {
        const c = s[i];
        if (c == '"') {
            try out.appendSlice(a, "\\\"");
        } else if (c == '\\') {
            try out.appendSlice(a, "\\\\");
        } else if (c == '\n') {
            try out.appendSlice(a, "\\n");
        } else if (c == '\r') {
            try out.appendSlice(a, "\\r");
        } else if (c == '\t') {
            try out.appendSlice(a, "\\t");
        } else {
            try out.append(a, c);
        }
    }
    try out.append(a, '"');
}

fn formatArgString(a: std.mem.Allocator, out: *std.ArrayList(u8), arg: SprintfArg, strict: bool): !void {
    switch (arg) {
        .str => |v| try out.appendSlice(a, v),
        .int => |v| {
            const s = try std.fmt.allocPrint(a, "{d}", .{v});
            defer a.free(s);
            try out.appendSlice(a, s);
        },
        .uint => |v| {
            const s = try std.fmt.allocPrint(a, "{d}", .{v});
            defer a.free(s);
            try out.appendSlice(a, s);
        },
        .float => |v| {
            const s = try std.fmt.allocPrint(a, "{d}", .{v});
            defer a.free(s);
            try out.appendSlice(a, s);
        },
        .boolean => |v| try out.appendSlice(a, if (v) "true" else "false"),
        .nil => {
            if (strict) return error.StrictNullArgument;
            try out.appendSlice(a, "null");
        },
        .undef => {
            if (strict) return error.StrictUndefinedArgument;
            try out.appendSlice(a, "undefined");
        },
    }
}

fn formatArgInt(a: std.mem.Allocator, out: *std.ArrayList(u8), arg: SprintfArg, hex: bool, upper: bool): !void {
    let val: i64 = 0;
    switch (arg) {
        .int => |v| { val = v; },
        .uint => |v| { val = @as(i64, @intCast(v)); },
        .float => |v| { val = @as(i64, @intFromFloat(v)); },
        .boolean => |v| { val = if (v) 1 else 0; },
        else => return error.InvalidNumericArgument,
    }
    const s = if (hex) (if (upper) try std.fmt.allocPrint(a, "{X}", .{val}) else try std.fmt.allocPrint(a, "{x}", .{val}))
              else try std.fmt.allocPrint(a, "{d}", .{val});
    defer a.free(s);
    try out.appendSlice(a, s);
}

fn formatArgJson(a: std.mem.Allocator, out: *std.ArrayList(u8), arg: SprintfArg): !void {
    switch (arg) {
        .str => |v| try appendEscapedJsonString(a, out, v),
        .int => |v| {
            const s = try std.fmt.allocPrint(a, "{d}", .{v});
            defer a.free(s);
            try out.appendSlice(a, s);
        },
        .uint => |v| {
            const s = try std.fmt.allocPrint(a, "{d}", .{v});
            defer a.free(s);
            try out.appendSlice(a, s);
        },
        .float => |v| {
            const s = try std.fmt.allocPrint(a, "{d}", .{v});
            defer a.free(s);
            try out.appendSlice(a, s);
        },
        .boolean => |v| try out.appendSlice(a, if (v) "true" else "false"),
        .nil => try out.appendSlice(a, "null"),
        .undef => try out.appendSlice(a, "undefined"),
    }
}

/// Format a printf-style message (`%s`, `%d`, `%i`, `%u`, `%f`, `%x`, `%X`, `%j`, `%%`).
pub fn sprintf(allocator: std.mem.Allocator, fmt: []const u8, args: []const SprintfArg, strict: bool): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let argIdx: usize = 0;
    let i: usize = 0;

    while (i < fmt.len) {
        if (fmt[i] != '%' or i + 1 >= fmt.len) {
            try out.append(allocator, fmt[i]);
            i += 1;
            continue;
        }
        i += 1;
        if (fmt[i] == '%') {
            try out.append(allocator, '%');
            i += 1;
            continue;
        }
        // Skip optional flags/width/precision digits
        while (i < fmt.len and (fmt[i] == '-' or fmt[i] == '+' or fmt[i] == ' ' or fmt[i] == '0' or fmt[i] == '.')) {
            i += 1;
        }
        while (i < fmt.len and fmt[i] >= '0' and fmt[i] <= '9') {
            i += 1;
        }
        if (i < fmt.len and fmt[i] == '.') {
            i += 1;
            while (i < fmt.len and fmt[i] >= '0' and fmt[i] <= '9') i += 1;
        }
        if (i >= fmt.len) break;
        const spec = fmt[i];
        i += 1;

        if (argIdx >= args.len) {
            if (strict) return error.TooFewArguments;
            try out.append(allocator, '%');
            try out.append(allocator, spec);
            continue;
        }
        const arg = args[argIdx];
        argIdx += 1;

        if (spec == 's') {
            try formatArgString(allocator, &out, arg, strict);
        } else if (spec == 'd' or spec == 'i' or spec == 'u') {
            try formatArgInt(allocator, &out, arg, false, false);
        } else if (spec == 'x') {
            try formatArgInt(allocator, &out, arg, true, false);
        } else if (spec == 'X') {
            try formatArgInt(allocator, &out, arg, true, true);
        } else if (spec == 'f' or spec == 'g') {
            try formatArgString(allocator, &out, arg, strict);
        } else if (spec == 'j') {
            try formatArgJson(allocator, &out, arg);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, spec);
        }
    }

    return out.toOwnedSlice(allocator);
}

fn defaultNameForKind(kind: VErrorKind): []const u8 {
    return switch (kind) {
        .VError => "VError",
        .SError => "VError",
        .WError => "WError",
        .MultiError => "MultiError",
    };
}

/// Rich structured, chained error (covers `VError`, `SError`, `WError`, and `MultiError`).
pub struct VError {
    pub kind: VErrorKind,
    pub name: []u8,
    pub shortMessage: []u8,
    pub message: []u8,
    pub stack: []u8,
    pub causePtr: (*const VError)?,
    pub infoEntries: []InfoEntry,
    pub multiErrors: []*const VError,

    pub static fn initWithKind(
        allocator: std.mem.Allocator,
        kind: VErrorKind,
        options: VErrorOptions,
        fmt: []const u8,
        args: []const SprintfArg,
    ): !VError {
        const strict = options.strict or (kind == VErrorKind.SError);
        const skipCause = options.skipCauseMessage or (kind == VErrorKind.WError);
        const errNameSrc = options.name orelse defaultNameForKind(kind);

        const nameBuf = try unsafe { allocator.dupe(u8, errNameSrc) };
        errdefer { unsafe { allocator.free(nameBuf); } }

        const shortMsg = if (fmt.len == 0) try unsafe { allocator.dupe(u8, "") }
                         else try sprintf(allocator, fmt, args, strict);
        errdefer { unsafe { allocator.free(shortMsg); } }

        let fullMsg: []u8 = undefined;
        if (c := options.cause) {
            if (!skipCause) {
                fullMsg = try std.fmt.allocPrint(allocator, "{s}: {s}", .{ shortMsg, c.message });
            } else {
                fullMsg = try unsafe { allocator.dupe(u8, shortMsg) };
            }
        } else {
            fullMsg = try unsafe { allocator.dupe(u8, shortMsg) };
        }
        errdefer { unsafe { allocator.free(fullMsg); } }

        const stackBuf = if (st := options.stack) try unsafe { allocator.dupe(u8, st) }
                         else if (fullMsg.len > 0) try std.fmt.allocPrint(allocator, "{s}: {s}", .{ nameBuf, fullMsg })
                         else try unsafe { allocator.dupe(u8, nameBuf) };
        errdefer { unsafe { allocator.free(stackBuf); } }

        let infoCopy = try unsafe { allocator.alloc(InfoEntry, options.info.len) };
        errdefer { unsafe { allocator.free(infoCopy); } }
        let copiedCount: usize = 0;
        errdefer {
            for (j of 0..copiedCount) {
                unsafe { allocator.free(infoCopy[j].key); }
                unsafe { allocator.free(infoCopy[j].value); }
            }
        }
        for (i of 0..options.info.len) {
            const k = try unsafe { allocator.dupe(u8, options.info[i].key) };
            errdefer { unsafe { allocator.free(k); } }
            const v = try unsafe { allocator.dupe(u8, options.info[i].value) };
            infoCopy[i] = InfoEntry { key: k, value: v };
            copiedCount += 1;
        }

        const emptyMulti = try unsafe { allocator.alloc(*const VError, 0) };
        return VError {
            kind: kind,
            name: nameBuf,
            shortMessage: shortMsg,
            message: fullMsg,
            stack: stackBuf,
            causePtr: options.cause,
            infoEntries: infoCopy,
            multiErrors: emptyMulti,
        };
    }

    pub static fn init(allocator: std.mem.Allocator, options: VErrorOptions, fmt: []const u8, args: []const SprintfArg): !VError {
        return VError.initWithKind(allocator, VErrorKind.VError, options, fmt, args);
    }

    pub static fn fromMessage(allocator: std.mem.Allocator, msg: []const u8): !VError {
        const args: [1]SprintfArg = [SprintfArg.s(msg)];
        return VError.initWithKind(allocator, VErrorKind.VError, VErrorOptions {}, "%s", &args);
    }

    pub static fn withCause(allocator: std.mem.Allocator, causeErr: *const VError, fmt: []const u8, args: []const SprintfArg): !VError {
        return VError.initWithKind(allocator, VErrorKind.VError, VErrorOptions { cause: causeErr }, fmt, args);
    }

    pub static fn newSError(allocator: std.mem.Allocator, options: VErrorOptions, fmt: []const u8, args: []const SprintfArg): !VError {
        return VError.initWithKind(allocator, VErrorKind.SError, options, fmt, args);
    }

    pub static fn newWError(allocator: std.mem.Allocator, options: VErrorOptions, fmt: []const u8, args: []const SprintfArg): !VError {
        return VError.initWithKind(allocator, VErrorKind.WError, options, fmt, args);
    }

    pub static fn newMultiError(allocator: std.mem.Allocator, errs: []const *const VError): !VError {
        if (errs.len == 0) return error.EmptyErrorList;
        const suffix: []const u8 = if (errs.len == 1) "" else "s";
        const fmtArgs: [2]SprintfArg = [SprintfArg.u(errs.len), SprintfArg.s(suffix)];
        let err = try VError.initWithKind(
            allocator,
            VErrorKind.MultiError,
            VErrorOptions { cause: errs[0] },
            "first of %u error%s",
            &fmtArgs,
        );
        errdefer err.deinit(allocator);
        unsafe { allocator.free(err.multiErrors); }
        let listCopy = try unsafe { allocator.alloc(*const VError, errs.len) };
        for (i of 0..errs.len) {
            listCopy[i] = errs[i];
        }
        err.multiErrors = listCopy;
        return err;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.shortMessage); }
        unsafe { allocator.free(_.message); }
        unsafe { allocator.free(_.stack); }
        for (i of 0.._.infoEntries.len) {
            unsafe { allocator.free(_.infoEntries[i].key); }
            unsafe { allocator.free(_.infoEntries[i].value); }
        }
        unsafe { allocator.free(_.infoEntries); }
        unsafe { allocator.free(_.multiErrors); }
    }

    pub fn cause(): (*const VError)? {
        return _.causePtr;
    }

    pub fn setCause(*_, c: *const VError) {
        _.causePtr = c;
    }

    pub fn errors(): []const *const VError {
        return _.multiErrors;
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice(_.name);
        if (_.message.len > 0) {
            try out.appendSlice(": ");
            try out.appendSlice(_.message);
        }
        if (_.kind == VErrorKind.WError) {
            if (c := _.causePtr) {
                if (c.message.len > 0) {
                    const cs = try c.toString(allocator);
                    defer { unsafe { allocator.free(cs); } }
                    try out.appendSlice("; caused by ");
                    try out.appendSlice(cs);
                }
            }
        }
        return out.toOwnedSlice();
    }
}

/// Return the immediate cause of `err`, or `null` if none.
pub fn cause(err: *const VError): (*const VError)? {
    return err.causePtr;
}

/// Collect merged `info` properties across the entire cause chain (outer overrides inner).
pub fn info(allocator: std.mem.Allocator, err: *const VError): ![]InfoEntry {
    let entries = std.ArrayList(InfoEntry).empty;
    errdefer entries.deinit(allocator);
    try collectInfoRecursive(allocator, &entries, err);
    return entries.toOwnedSlice(allocator);
}

fn collectInfoRecursive(allocator: std.mem.Allocator, entries: *std.ArrayList(InfoEntry), err: *const VError): !void {
    if (c := err.causePtr) {
        try collectInfoRecursive(allocator, entries, c);
    }
    for (i of 0..err.infoEntries.len) {
        const entry = err.infoEntries[i];
        let replaced = false;
        for (j of 0..entries.items.len) {
            if (std.mem.eql(u8, entries.items[j].key, entry.key)) {
                entries.items[j].value = entry.value;
                replaced = true;
                break;
            }
        }
        if (!replaced) {
            try entries.append(allocator, entry);
        }
    }
}

/// Look up a key inside a merged `[]const InfoEntry` slice.
pub fn infoGet(entries: []const InfoEntry, key: []const u8): ([]const u8)? {
    for (i of 0..entries.len) {
        if (std.mem.eql(u8, entries[i].key, key)) return entries[i].value;
    }
    return null;
}

/// Walk the cause chain starting at `err` and return the first error whose `name` matches.
pub fn findCauseByName(err: *const VError, targetName: []const u8): (*const VError)? {
    if (targetName.len == 0) return null;
    let cur: (*const VError)? = err;
    while (node := cur) {
        if (std.mem.eql(u8, node.name, targetName)) return node;
        cur = node.causePtr;
    }
    return null;
}

/// Return `true` if `err` or any error in its cause chain has `name == targetName`.
pub fn hasCauseWithName(err: *const VError, targetName: []const u8): bool {
    return findCauseByName(err, targetName) != null;
}

/// Build the full stacked trace string across the entire cause chain.
pub fn fullStack(allocator: std.mem.Allocator, err: *const VError): ![]u8 {
    if (c := err.causePtr) {
        const sub = try fullStack(allocator, c);
        defer { unsafe { allocator.free(sub); } }
        return std.fmt.allocPrint(allocator, "{s}\ncaused by: {s}", .{ err.stack, sub });
    }
    return unsafe { allocator.dupe(u8, err.stack) };
}

pub union(enum) ErrorListResult {
    none,
    single: *const VError,
    multi: VError,
}

/// Collapse an error slice: 0 -> `.none`, 1 -> `.single`, 2+ -> `.multi` (`MultiError`).
pub fn errorFromList(allocator: std.mem.Allocator, errs: []const *const VError): !ErrorListResult {
    if (errs.len == 0) return ErrorListResult.none;
    if (errs.len == 1) return ErrorListResult { single: errs[0] };
    const m = try VError.newMultiError(allocator, errs);
    return ErrorListResult { multi: m };
}

/// Invoke `visitor(ctx, e)` for each error in a `MultiError`, or once for a single error.
pub fn errorForEach(comptime Ctx: type, err: *const VError, ctx: *Ctx, visitor: *const fn (*Ctx, *const VError) void) {
    if (err.kind == VErrorKind.MultiError) {
        for (i of 0..err.multiErrors.len) {
            visitor(ctx, err.multiErrors[i]);
        }
    } else {
        visitor(ctx, err);
    }
}
