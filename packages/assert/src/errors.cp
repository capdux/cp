// Node.js internal/errors.js port for npm/assert@2.1.0
const std = @import("std");

pub const ErrorCode = enum {
    ERR_AMBIGUOUS_ARGUMENT,
    ERR_INVALID_ARG_TYPE,
    ERR_INVALID_ARG_VALUE,
    ERR_INVALID_RETURN_VALUE,
    ERR_MISSING_ARGS,
    ERR_ASSERTION,
};

pub fn errorCodeName(code: ErrorCode): []const u8 {
    return switch (code) {
        .ERR_AMBIGUOUS_ARGUMENT => "ERR_AMBIGUOUS_ARGUMENT",
        .ERR_INVALID_ARG_TYPE => "ERR_INVALID_ARG_TYPE",
        .ERR_INVALID_ARG_VALUE => "ERR_INVALID_ARG_VALUE",
        .ERR_INVALID_RETURN_VALUE => "ERR_INVALID_RETURN_VALUE",
        .ERR_MISSING_ARGS => "ERR_MISSING_ARGS",
        .ERR_ASSERTION => "ERR_ASSERTION",
    };
}

pub fn errorBaseName(code: ErrorCode): []const u8 {
    return switch (code) {
        .ERR_AMBIGUOUS_ARGUMENT => "TypeError",
        .ERR_INVALID_ARG_TYPE => "TypeError",
        .ERR_INVALID_ARG_VALUE => "TypeError",
        .ERR_INVALID_RETURN_VALUE => "TypeError",
        .ERR_MISSING_ARGS => "TypeError",
        .ERR_ASSERTION => "AssertionError",
    };
}

pub struct NodeError {
    code: ErrorCode,
    name: []const u8,
    msg: []u8,
    owned: bool = true,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned) {
            alloc.free(_.msg);
            _.owned = false;
        }
    }

    pub fn codeString(): []const u8 {
        return errorCodeName(_.code);
    }

    pub fn formatHeader(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{s} [{s}]: {s}", .{
            _.name,
            errorCodeName(_.code),
            _.msg,
        });
    }
}

pub fn formatAmbiguousArgument(alloc: std.mem.Allocator, arg: []const u8, reason: []const u8): !NodeError {
    const msg = try std.fmt.allocPrint(alloc, "The \"{s}\" argument is ambiguous. {s}", .{ arg, reason });
    return NodeError {
        code: .ERR_AMBIGUOUS_ARGUMENT,
        name: "TypeError",
        msg: msg,
        owned: true,
    };
}

pub fn formatInvalidArgType(
    alloc: std.mem.Allocator,
    name: []const u8,
    expected_types: []const []const u8,
    actual_desc: []const u8,
): !NodeError {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    const is_prop = std.mem.indexOf(u8, name, ".") != null;
    if (is_prop) {
        try buf.appendSlice(alloc, "The \"");
        try buf.appendSlice(alloc, name);
        try buf.appendSlice(alloc, "\" property must be ");
    } else {
        try buf.appendSlice(alloc, "The \"");
        try buf.appendSlice(alloc, name);
        try buf.appendSlice(alloc, "\" argument must be ");
    }

    if (expected_types.len == 0) {
        try buf.appendSlice(alloc, "of valid type");
    } else if (expected_types.len == 1) {
        try buf.appendSlice(alloc, "of type ");
        try buf.appendSlice(alloc, expected_types[0]);
    } else if (expected_types.len == 2) {
        try buf.appendSlice(alloc, "one of type ");
        try buf.appendSlice(alloc, expected_types[0]);
        try buf.appendSlice(alloc, " or ");
        try buf.appendSlice(alloc, expected_types[1]);
    } else {
        try buf.appendSlice(alloc, "one of type ");
        for (i of 0..expected_types.len) {
            if (i > 0) {
                if (i == expected_types.len - 1) try buf.appendSlice(alloc, ", or ");
                else try buf.appendSlice(alloc, ", ");
            }
            try buf.appendSlice(alloc, expected_types[i]);
        }
    }

    try buf.appendSlice(alloc, ". Received ");
    try buf.appendSlice(alloc, actual_desc);

    return NodeError {
        code: .ERR_INVALID_ARG_TYPE,
        name: "TypeError",
        msg: try buf.toOwnedSlice(alloc),
        owned: true,
    };
}

pub fn formatInvalidArgValue(
    alloc: std.mem.Allocator,
    name: []const u8,
    value_desc: []const u8,
    reason: []const u8,
): !NodeError {
    const eff_reason = if (reason.len == 0) "is invalid" else reason;
    const is_prop = std.mem.indexOf(u8, name, ".") != null;
    const kind = if (is_prop) "property" else "argument";
    const msg = try std.fmt.allocPrint(
        alloc,
        "The {s} '{s}' {s}. Received {s}",
        .{ kind, name, eff_reason, value_desc },
    );
    return NodeError {
        code: .ERR_INVALID_ARG_VALUE,
        name: "TypeError",
        msg: msg,
        owned: true,
    };
}

pub fn formatInvalidReturnValue(
    alloc: std.mem.Allocator,
    expected_desc: []const u8,
    name: []const u8,
    actual_desc: []const u8,
): !NodeError {
    const msg = try std.fmt.allocPrint(
        alloc,
        "Expected {s} to be returned from the \"{s}\" function but got {s}.",
        .{ expected_desc, name, actual_desc },
    );
    return NodeError {
        code: .ERR_INVALID_RETURN_VALUE,
        name: "TypeError",
        msg: msg,
        owned: true,
    };
}

pub fn formatMissingArgs(alloc: std.mem.Allocator, args: []const []const u8): !NodeError {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    if (args.len == 0) {
        try buf.appendSlice(alloc, "Required argument must be specified");
    } else if (args.len == 1) {
        try buf.appendSlice(alloc, "The \"");
        try buf.appendSlice(alloc, args[0]);
        try buf.appendSlice(alloc, "\" argument must be specified");
    } else if (args.len == 2) {
        try buf.appendSlice(alloc, "The \"");
        try buf.appendSlice(alloc, args[0]);
        try buf.appendSlice(alloc, "\" and \"");
        try buf.appendSlice(alloc, args[1]);
        try buf.appendSlice(alloc, "\" arguments must be specified");
    } else {
        try buf.appendSlice(alloc, "The ");
        for (i of 0..args.len) {
            if (i > 0) {
                if (i == args.len - 1) try buf.appendSlice(alloc, ", and ");
                else try buf.appendSlice(alloc, ", ");
            }
            try buf.appendSlice(alloc, "\"");
            try buf.appendSlice(alloc, args[i]);
            try buf.appendSlice(alloc, "\"");
        }
        try buf.appendSlice(alloc, " arguments must be specified");
    }

    return NodeError {
        code: .ERR_MISSING_ARGS,
        name: "TypeError",
        msg: try buf.toOwnedSlice(alloc),
        owned: true,
    };
}
