// packages/wezterm-dynamic/src/error.cp
// Rich diagnostic errors, Jaro-Winkler field suggestions, and warning capture

import { Value, Object } from "./value.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub error DynamicError {
    InvalidVariantForType,
    UnknownFieldForStruct,
    Message,
    ArraySizeMismatch,
    NoConversion,
    CharFromWrongSizedString,
    IncorrectNumberOfEnumKeys,
    ErrorInField,
    ErrorInNestedField,
    InvalidFieldType,
    DeprecatedField,
    OutOfMemory,
}

pub enum UnknownFieldAction {
    Ignore,
    Warn,
    Deny,
}

pub struct FromDynamicOptions {
    unknown_fields: UnknownFieldAction,
    deprecated_fields: UnknownFieldAction,

    static fn defaultOptions(): FromDynamicOptions {
        return FromDynamicOptions {
            unknown_fields: UnknownFieldAction.Warn,
            deprecated_fields: UnknownFieldAction.Warn,
        };
    }

    fn flatten(): FromDynamicOptions {
        return FromDynamicOptions {
            unknown_fields: UnknownFieldAction.Ignore,
            deprecated_fields: _.deprecated_fields,
        };
    }
}

pub enum ErrorKind {
    InvalidVariantForType,
    UnknownFieldForStruct,
    Message,
    ArraySizeMismatch,
    NoConversion,
    CharFromWrongSizedString,
    IncorrectNumberOfEnumKeys,
    ErrorInField,
    ErrorInNestedField,
    InvalidFieldType,
    DeprecatedField,
}

pub struct ErrorDetail {
    kind: ErrorKind,
    type_name: string,
    field_name: string,
    source_type: string,
    dest_type: string,
    message: string,
    vec_size: usize,
    array_size: usize,
    num_keys: usize,

    static fn noConversion(src: string, dst: string): ErrorDetail {
        return ErrorDetail {
            kind: ErrorKind.NoConversion,
            type_name: "",
            field_name: "",
            source_type: src,
            dest_type: dst,
            message: "",
            vec_size: 0,
            array_size: 0,
            num_keys: 0,
        };
    }

    static fn unknownField(type_name: string, field_name: string, suggestion: string): ErrorDetail {
        return ErrorDetail {
            kind: ErrorKind.UnknownFieldForStruct,
            type_name: type_name,
            field_name: field_name,
            source_type: "",
            dest_type: "",
            message: suggestion,
            vec_size: 0,
            array_size: 0,
            num_keys: 0,
        };
    }

    static fn deprecatedField(type_name: string, field_name: string, reason: string): ErrorDetail {
        return ErrorDetail {
            kind: ErrorKind.DeprecatedField,
            type_name: type_name,
            field_name: field_name,
            source_type: "",
            dest_type: "",
            message: reason,
            vec_size: 0,
            array_size: 0,
            num_keys: 0,
        };
    }

    static fn arraySizeMismatch(vec_size: usize, array_size: usize): ErrorDetail {
        return ErrorDetail {
            kind: ErrorKind.ArraySizeMismatch,
            type_name: "",
            field_name: "",
            source_type: "",
            dest_type: "",
            message: "",
            vec_size: vec_size,
            array_size: array_size,
            num_keys: 0,
        };
    }

    fn format(alloc: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            ErrorKind.InvalidVariantForType => std.fmt.allocPrint(alloc, "`{s}` is not a valid {s} variant. {s}", .{_.field_name, _.type_name, _.message}),
            ErrorKind.UnknownFieldForStruct => std.fmt.allocPrint(alloc, "`{s}` is not a valid {s} field. {s}", .{_.field_name, _.type_name, _.message}),
            ErrorKind.Message => unsafe { alloc.dupe(u8, _.message) },
            ErrorKind.ArraySizeMismatch => std.fmt.allocPrint(alloc, "Cannot coerce vec of size {d} to array of size {d}", .{_.vec_size, _.array_size}),
            ErrorKind.NoConversion => std.fmt.allocPrint(alloc, "Cannot convert `{s}` to `{s}`", .{_.source_type, _.dest_type}),
            ErrorKind.CharFromWrongSizedString => unsafe { alloc.dupe(u8, "Expected char to be a string with a single character") },
            ErrorKind.IncorrectNumberOfEnumKeys => std.fmt.allocPrint(alloc, "Expected a valid `{s}` variant name as single key in object, but there are {d} keys", .{_.type_name, _.num_keys}),
            ErrorKind.ErrorInField => std.fmt.allocPrint(alloc, "Error processing {s}::{s}: {s}", .{_.type_name, _.field_name, _.message}),
            ErrorKind.ErrorInNestedField => std.fmt.allocPrint(alloc, "Error processing {s} (types: {s}) {s}", .{_.field_name, _.type_name, _.message}),
            ErrorKind.InvalidFieldType => std.fmt.allocPrint(alloc, "`{s}` is not a valid type to use as a field name in `{s}`", .{_.source_type, _.type_name}),
            ErrorKind.DeprecatedField => std.fmt.allocPrint(alloc, "{s}::{s} is deprecated: {s}", .{_.type_name, _.field_name, _.message}),
        };
    }
}

/// Warning collector for capturing warnings during FromDynamic conversions.
pub struct WarningBuffer {
    alloc: std.mem.Allocator,
    messages: std.ArrayListUnmanaged([]u8),

    static fn init(alloc: std.mem.Allocator): WarningBuffer {
        return WarningBuffer { alloc: alloc, messages: std.ArrayListUnmanaged([]u8).empty };
    }

    fn push(*_, msg: []const u8): !void {
        const dup = try unsafe { _.alloc.dupe(u8, msg) };
        try _.messages.append(_.alloc, dup);
    }

    fn items(): []const []u8 {
        return _.messages.items;
    }

    fn len(): usize {
        return _.messages.items.len;
    }

    fn deinit(*_) {
        for (m of _.messages.items) {
            unsafe { _.alloc.free(m); }
        }
        _.messages.deinit(_.alloc);
    }
}

let g_warning_buf: *WarningBuffer? = null;

pub fn setWarningCollector(buf: *WarningBuffer?) {
    g_warning_buf = buf;
}

pub fn emitWarning(msg: []const u8) {
    if (wb := g_warning_buf) {
        wb.push(msg) catch {};
    }
}

/// Jaro-Winkler string similarity (0.0..=1.0) used for field name typo suggestions.
pub fn jaroWinkler(a: []const u8, b: []const u8): f64 {
    if (a.len == 0 && b.len == 0) return 1.0;
    if (a.len == 0 || b.len == 0) return 0.0;
    if (std.mem.eql(u8, a, b)) return 1.0;

    const max_len = @max(a.len, b.len);
    const match_dist: usize = if (max_len >= 2) (max_len / 2) - 1 else 0;

    let a_matched: [256]bool = [false; 256];
    let b_matched: [256]bool = [false; 256];
    const alen = @min(a.len, 256);
    const blen = @min(b.len, 256);

    let matches: usize = 0;
    for (i of 0..alen) {
        const iu: usize = @intCast(i);
        const start: usize = if (iu > match_dist) iu - match_dist else 0;
        const end: usize = @min(iu + match_dist + 1, blen);
        let ju: usize = start;
        while (ju < end) {
            if (!b_matched[ju] && a[iu] == b[ju]) {
                a_matched[iu] = true;
                b_matched[ju] = true;
                matches += 1;
                break;
            }
            ju += 1;
        }
    }
    if (matches == 0) return 0.0;

    let transpositions: usize = 0;
    let k: usize = 0;
    for (i of 0..alen) {
        if (!a_matched[i]) continue;
        while (k < blen && !b_matched[k]) {
            k += 1;
        }
        if (k < blen && a[i] != b[k]) transpositions += 1;
        k += 1;
    }

    const m: f64 = @floatFromInt(matches);
    const t: f64 = @floatFromInt(transpositions / 2);
    const jaro = (m / @as(f64, @floatFromInt(alen)) + m / @as(f64, @floatFromInt(blen)) + (m - t) / m) / 3.0;

    let prefix: usize = 0;
    const pmax = @min(@min(alen, blen), 4);
    while (prefix < pmax && a[prefix] == b[prefix]) {
        prefix += 1;
    }
    return jaro + @as(f64, @floatFromInt(prefix)) * 0.1 * (1.0 - jaro);
}

/// Formats "Did you mean `...`?" and alternative field suggestions.
pub fn possibleMatches(alloc: std.mem.Allocator, used: []const u8, possible: []const string): ![]u8 {
    let suggestions = ManagedVec<string>.init(alloc);
    let others = ManagedVec<string>.init(alloc);

    for (name of possible) {
        if (jaroWinkler(used, name) > 0.8) {
            try suggestions.push(name);
        } else {
            try others.push(name);
        }
    }

    let out = OwnedBytes.init(alloc);

    if (suggestions.items.len == 1) {
        try out.appendSlice("Did you mean `");
        try out.appendSlice(suggestions.items[0]);
        try out.appendSlice("`?");
    } else if (suggestions.items.len > 1) {
        try out.appendSlice("Did you mean one of ");
        for (i of 0..suggestions.items.len) {
            if (i > 0) try out.appendSlice(", ");
            try out.appendByte('`');
            try out.appendSlice(suggestions.items[i]);
            try out.appendByte('`');
        }
        try out.appendByte('?');
    }

    if (others.items.len > 0) {
        if (others.items.len > 5) {
            try out.appendSlice(" There are too many alternatives to list here; consult the documentation!");
        } else {
            if (suggestions.items.len == 0) {
                try out.appendSlice("Possible alternatives are ");
            } else if (suggestions.items.len == 1) {
                try out.appendSlice(" The other option is ");
            } else {
                try out.appendSlice(" Other alternatives are ");
            }
            for (i of 0..others.items.len) {
                if (i > 0) try out.appendSlice(", ");
                try out.appendByte('`');
                try out.appendSlice(others.items[i]);
                try out.appendByte('`');
            }
        }
    }
    return out.toOwnedSlice();
}

/// Validates unknown fields in an Object according to FromDynamicOptions.
pub fn raiseUnknownFields(alloc: std.mem.Allocator, options: FromDynamicOptions, type_name: string, obj: *const Object, possible: []const string): void ! DynamicError {
    if (options.unknown_fields == UnknownFieldAction.Ignore) return;

    let unknown_count: usize = 0;
    for (entry of obj.entries()) {
        switch (entry.key) {
            Value.String => |s| {
                let found = false;
                for (p of possible) {
                    if (std.mem.eql(u8, s, p)) {
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    unknown_count += 1;
                    const sugg = possibleMatches(alloc, s, possible) catch return error.OutOfMemory;
                    defer { unsafe { alloc.free(sugg); } }
                    const detail = ErrorDetail.unknownField(type_name, s, sugg);
                    const msg = detail.format(alloc) catch return error.OutOfMemory;
                    defer { unsafe { alloc.free(msg); } }
                    if (options.unknown_fields == UnknownFieldAction.Warn) {
                        emitWarning(msg);
                    } else if (options.unknown_fields == UnknownFieldAction.Deny) {
                        emitWarning(msg);
                        return error.UnknownFieldForStruct;
                    }
                }
            },
            else => {
                unknown_count += 1;
                if (options.unknown_fields == UnknownFieldAction.Deny) {
                    return error.InvalidFieldType;
                }
            },
        }
    }
    * = unknown_count;
}

/// Handles deprecated field notifications according to FromDynamicOptions.
pub fn raiseDeprecatedField(alloc: std.mem.Allocator, options: FromDynamicOptions, type_name: string, field_name: string, reason: string): void ! DynamicError {
    if (options.deprecated_fields == UnknownFieldAction.Ignore) return;
    const detail = ErrorDetail.deprecatedField(type_name, field_name, reason);
    const msg = detail.format(alloc) catch return error.OutOfMemory;
    defer { unsafe { alloc.free(msg); } }
    if (options.deprecated_fields == UnknownFieldAction.Deny) {
        return error.DeprecatedField;
    }
    emitWarning(msg);
}
