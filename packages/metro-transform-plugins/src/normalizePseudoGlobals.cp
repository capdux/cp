// addParamsToDefineCall, normalizePseudoGlobals, and getTransformPluginCacheKeyFiles.

const std = @import("std");
import { Program, Scope, TransformPluginError, appendQuotedString } from "./ast.cp";

pub enum DefineParamKind {
    Undefined,
    RawJson,
    String,
    Int,
    Bool,
}

pub struct DefineParam {
    pub kind: DefineParamKind = DefineParamKind.Undefined;
    pub str_val: []const u8 = "";
    pub int_val: i64 = 0;
    pub bool_val: bool = false;

    pub static fn undef(): DefineParam {
        return DefineParam{ kind: DefineParamKind.Undefined };
    }

    pub static fn rawJson(json: []const u8): DefineParam {
        return DefineParam{ kind: DefineParamKind.RawJson, str_val: json };
    }

    pub static fn str(s: []const u8): DefineParam {
        return DefineParam{ kind: DefineParamKind.String, str_val: s };
    }

    pub static fn integer(v: i64): DefineParam {
        return DefineParam{ kind: DefineParamKind.Int, int_val: v };
    }

    pub static fn boolean(v: bool): DefineParam {
        return DefineParam{ kind: DefineParamKind.Bool, bool_val: v };
    }
}

/// Append serialized parameters before the final `)` of a Metro `__d(...)` call.
pub fn addParamsToDefineCall(allocator: std.mem.Allocator, code: []const u8, params_to_add: []const DefineParam): ![]u8 {
    const idx_opt = std.mem.lastIndexOfScalar(u8, code, ')');
    const idx = idx_opt orelse code.len;
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, code[0..idx]);
    try out.append(allocator, ',');
    let i: usize = 0;
    while (i < params_to_add.len) : (i += 1) {
        if (i > 0) try out.append(allocator, ',');
        const p = params_to_add[i];
        switch (p.kind) {
            DefineParamKind.Undefined => try out.appendSlice(allocator, "undefined"),
            DefineParamKind.RawJson => try out.appendSlice(allocator, p.str_val),
            DefineParamKind.String => try appendQuotedString(allocator, &out, p.str_val),
            DefineParamKind.Int => {
                const s = try std.fmt.allocPrint(allocator, "{d}", .{p.int_val});
                defer { unsafe { allocator.free(s); } }
                try out.appendSlice(allocator, s);
            },
            DefineParamKind.Bool => try out.appendSlice(allocator, if (p.bool_val) "true" else "false"),
        }
    }
    try out.appendSlice(allocator, code[idx..]);
    return out.toOwnedSlice(allocator);
}

pub struct NormalizePseudoGlobalsOptions {
    pub reserved_names: []const []const u8 = &.{};
}

fn isAlpha(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z');
}

fn isUpper(c: u8): bool {
    return c >= 'A' and c <= 'Z';
}

fn isLower(c: u8): bool {
    return c >= 'a' and c <= 'z';
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' and c <= 'Z') return c + 32;
    return c;
}

fn containsStr(list: []const []const u8, target: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item, target)) return true;
    }
    return false;
}

/// Extract the next unique single-letter short name from a Metro pseudoglobal name
/// matching upstream regex `/^[^A-Za-z]*([A-Za-z])|([A-Z])[a-z]|([A-Z])[A-Z]+$/g`.
pub fn getShortName(allocator: std.mem.Allocator, full_name: []const u8, used_names: *std.ArrayList([]const u8)): ![]u8 {
    let candidates = std.ArrayList(u8).empty;
    defer candidates.deinit(allocator);

    // 1. First alphabetic character (^[^A-Za-z]*([A-Za-z]))
    let idx: usize = 0;
    while (idx < full_name.len and !isAlpha(full_name[idx])) : (idx += 1) {}
    if (idx < full_name.len) {
        try candidates.append(allocator, toLowerAscii(full_name[idx]));
        idx += 1;
    }

    // 2. Subsequent CamelCase transitions ([A-Z][a-z]) or trailing uppercase runs ([A-Z][A-Z]+$)
    while (idx < full_name.len) : (idx += 1) {
        if (isUpper(full_name[idx])) {
            if (idx + 1 < full_name.len and isLower(full_name[idx + 1])) {
                try candidates.append(allocator, toLowerAscii(full_name[idx]));
                idx += 1;
            } else if (idx + 1 < full_name.len and isUpper(full_name[idx + 1])) {
                let all_upper = true;
                let j = idx + 1;
                while (j < full_name.len) : (j += 1) {
                    if (!isUpper(full_name[j])) {
                        all_upper = false;
                        break;
                    }
                }
                if (all_upper) {
                    try candidates.append(allocator, toLowerAscii(full_name[idx]));
                    break;
                }
            }
        }
    }

    if (candidates.items.len == 0) {
        return TransformPluginError.ReferenceError;
    }

    for (ch of candidates.items) {
        let buf: [1]u8 = .{ch};
        if (!containsStr(used_names.items, buf[0..1])) {
            const owned = try unsafe { allocator.dupe(u8, buf[0..1]) };
            try used_names.append(allocator, owned);
            return owned;
        }
    }
    return TransformPluginError.ReferenceError;
}

/// Normalize Metro's `__d(function(global, _$$_REQUIRE, _$$_IMPORT_DEFAULT, _$$_IMPORT_ALL, module, exports, _dependencyMap) { ... })`
/// parameter list into deterministic single-letter names (`g`, `r`, `i`, `a`, `m`, `e`, `d`), avoiding reserved names and collisions.
pub fn normalizePseudoGlobals(
    allocator: std.mem.Allocator,
    program: *Program,
    options: NormalizePseudoGlobalsOptions,
): ![][]u8 {
    let renamed = std.ArrayList([]u8).empty;
    errdefer {
        for (s of renamed.items) unsafe { allocator.free(s); }
        renamed.deinit(allocator);
    }

    let used_short_names = std.ArrayList([]const u8).empty;
    defer {
        for (s of used_short_names.items) unsafe { allocator.free(s); }
        used_short_names.deinit(allocator);
    }

    for (full_name of program.define_params.items) {
        if (containsStr(options.reserved_names, full_name)) {
            continue;
        }
        const short_name = try getShortName(allocator, full_name, &used_short_names);
        if (containsStr(options.reserved_names, short_name)) {
            return TransformPluginError.ReferenceError;
        }
        let unused_name: []u8 = undefined;
        if (program.scope.isNameUsed(short_name)) {
            unused_name = try program.scope.generateUid(allocator, short_name);
            try program.scope.references.append(allocator, short_name);
            try program.scope.uids.append(allocator, short_name);
        } else {
            unused_name = try unsafe { allocator.dupe(u8, short_name) };
        }
        try renamed.append(allocator, unused_name);
    }
    return renamed.toOwnedSlice(allocator);
}

pub const TRANSFORM_PLUGIN_CACHE_KEY_FILES: [6][]const u8 = [
    "src/index.cp",
    "src/constantFolding.cp",
    "src/importExportPlugin.cp",
    "src/inlinePlugin.cp",
    "src/inlineRequiresPlugin.cp",
    "src/normalizePseudoGlobals.cp",
];

pub fn getTransformPluginCacheKeyFiles(): []const []const u8 {
    return TRANSFORM_PLUGIN_CACHE_KEY_FILES[0..];
}
