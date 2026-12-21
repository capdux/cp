const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { joinPosix, isAbsolutePosix } from "cap:path";
import { JSON, JsonValue, JsonField } from "cap:json";
import { strEq, startsWith, endsWith } from "cap:ascii";

pub const GLOB_ALL_PATTERN: []const u8 = "**/*";

pub const TS_EXTENSIONS: [4][]const u8 = [".ts", ".tsx", ".mts", ".cts"];
pub const JS_EXTENSIONS: [4][]const u8 = [".js", ".jsx", ".mjs", ".cjs"];
pub const TSJS_EXTENSIONS: [8][]const u8 = [".ts", ".tsx", ".mts", ".cts", ".js", ".jsx", ".mjs", ".cjs"];

pub fn isInNodeModules(dir: []const u8): bool {
    return std.mem.indexOf(u8, dir, "/node_modules/") != null ||
        std.mem.indexOf(u8, dir, "\\node_modules\\") != null ||
        endsWith(dir, "/node_modules") ||
        endsWith(dir, "\\node_modules");
}

pub fn native2posix(allocator: std.mem.Allocator, filename: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, filename.len) };
    for (i of 0..filename.len) {
        out[i] = if (filename[i] == '\\') '/' else filename[i];
    }
    return out;
}

pub fn posix2native(allocator: std.mem.Allocator, filename: []const u8): ![]u8 {
    return try unsafe { allocator.dupe(u8, filename) };
}

pub fn normalizeTsPath(allocator: std.mem.Allocator, raw_path: []const u8): ![]u8 {
    const is_abs = raw_path.len > 0 && raw_path[0] == '/';
    let segs = ManagedVec<[]const u8>.init(allocator);

    let pos: usize = 0;
    while (pos <= raw_path.len) {
        let end = pos;
        while (end < raw_path.len && raw_path[end] != '/' && raw_path[end] != '\\') {
            end += 1;
        }
        const seg = raw_path[pos..end];
        if (seg.len == 0 || strEq(seg, ".")) {
            // skip
        } else if (strEq(seg, "..")) {
            if (segs.items.len > 0 && !strEq(segs.items[segs.items.len - 1], "..")) {
                * = segs.pop();
            } else if (!is_abs) {
                try segs.push("..");
            }
        } else {
            try segs.push(seg);
        }
        if (end >= raw_path.len) break;
        pos = end + 1;
    }

    let out = OwnedBytes.init(allocator);
    if (is_abs) try out.appendByte('/');
    for (i of 0..segs.items.len) {
        if (i > 0) try out.appendByte('/');
        try out.appendSlice(segs.items[i]);
    }
    if (out.items.len == 0) {
        try out.appendByte(if (is_abs) '/' else '.');
    }
    return try out.toOwnedSlice();
}

pub fn resolve2posix(allocator: std.mem.Allocator, dir_opt: ([]const u8)?, filename: []const u8): ![]u8 {
    if (isAbsolutePosix(filename)) {
        return try normalizeTsPath(allocator, filename);
    }
    if (dir := dir_opt) {
        let buf: [4096]u8 = undefined;
        const parts: [2][]const u8 = [dir, filename];
        const joined = joinPosix(parts[0..], buf[0..]);
        return try normalizeTsPath(allocator, joined);
    }
    return try normalizeTsPath(allocator, filename);
}

pub fn relativeTsPath(allocator: std.mem.Allocator, from_dir: []const u8, to_dir: []const u8): ![]u8 {
    const norm_from = try normalizeTsPath(allocator, from_dir);
    defer { unsafe { allocator.free(norm_from); } }
    const norm_to = try normalizeTsPath(allocator, to_dir);
    defer { unsafe { allocator.free(norm_to); } }
    if (strEq(norm_from, norm_to)) return try unsafe { allocator.dupe(u8, "") };

    let f_segs: std.ArrayList([]const u8) = .empty;
    defer f_segs.deinit(allocator);
    let t_segs: std.ArrayList([]const u8) = .empty;
    defer t_segs.deinit(allocator);

    splitSegments(allocator, norm_from, &f_segs) catch return try unsafe { allocator.dupe(u8, "") };
    splitSegments(allocator, norm_to, &t_segs) catch return try unsafe { allocator.dupe(u8, "") };

    let common: usize = 0;
    while (common < f_segs.items.len && common < t_segs.items.len && strEq(f_segs.items[common], t_segs.items[common])) {
        common += 1;
    }

    let out = OwnedBytes.init(allocator);
    let first = true;
    let fi: usize = common;
    while (fi < f_segs.items.len) {
        if (!first) try out.appendByte('/');
        first = false;
        try out.appendSlice("..");
        fi += 1;
    }
    let ti: usize = common;
    while (ti < t_segs.items.len) {
        if (!first) try out.appendByte('/');
        first = false;
        try out.appendSlice(t_segs.items[ti]);
        ti += 1;
    }
    return try out.toOwnedSlice();
}

fn splitSegments(allocator: std.mem.Allocator, p: []const u8, out: *std.ArrayList([]const u8)): !void {
    let pos: usize = 0;
    while (pos < p.len) {
        while (pos < p.len && p[pos] == '/') pos += 1;
        if (pos >= p.len) break;
        let end = pos;
        while (end < p.len && p[end] != '/') end += 1;
        try out.append(allocator, p[pos..end]);
        pos = end;
    }
}

pub fn hasTsExtension(filename: []const u8, allow_js: bool): bool {
    const exts: []const []const u8 = if (allow_js) TSJS_EXTENSIONS[0..] else TS_EXTENSIONS[0..];
    for (i of 0..exts.len) {
        if (endsWith(filename, exts[i])) return true;
    }
    return false;
}

// Match a resolved tsconfig glob pattern against a posix path.
// Supports '?' (non-slash char), '*' (non-slash chars), '**/' (zero or more segments).
fn matchGlobCore(pat: []const u8, pi: usize, txt: []const u8, ti: usize): bool {
    let p = pi;
    let t = ti;
    while (p < pat.len) {
        if (pat[p] == '*') {
            if (p + 2 < pat.len && pat[p + 1] == '*' && pat[p + 2] == '/') {
                // '**/': zero or more path segments
                if (matchGlobCore(pat, p + 3, txt, t)) return true;
                let scan = t;
                while (scan < txt.len) {
                    if (txt[scan] == '/') {
                        if (matchGlobCore(pat, p + 3, txt, scan + 1)) return true;
                    }
                    scan += 1;
                }
                return false;
            }
            if (p + 1 < pat.len && pat[p + 1] == '*') {
                // trailing '**'
                if (p + 2 == pat.len) return true;
                let scan = t;
                while (scan <= txt.len) {
                    if (matchGlobCore(pat, p + 2, txt, scan)) return true;
                    scan += 1;
                }
                return false;
            }
            // single '*': matches zero or more non-'/' characters
            let scan = t;
            while (true) {
                if (matchGlobCore(pat, p + 1, txt, scan)) return true;
                if (scan >= txt.len || txt[scan] == '/') break;
                scan += 1;
            }
            return false;
        }
        if (t >= txt.len) return false;
        if (pat[p] == '?') {
            if (txt[t] == '/') return false;
            p += 1;
            t += 1;
            continue;
        }
        if (pat[p] != txt[t]) return false;
        p += 1;
        t += 1;
    }
    return t == txt.len;
}

pub fn isGlobMatch(allocator: std.mem.Allocator, filename: []const u8, dir: []const u8, patterns: []const []const u8, allow_js: bool): !bool {
    for (pi of 0..patterns.len) {
        const raw_pat = patterns[pi];
        let has_wildcard = false;
        let has_ext = false;
        let has_slash = false;
        let last_wc: usize = raw_pat.len;
        let last_slash: usize = 0;

        let k: usize = raw_pat.len;
        while (k > 0) {
            k -= 1;
            const c = raw_pat[k];
            if (!has_wildcard && (c == '*' || c == '?')) {
                last_wc = k;
                has_wildcard = true;
            }
            if (!has_slash) {
                if (c == '.') {
                    has_ext = true;
                } else if (c == '/') {
                    last_slash = k;
                    has_slash = true;
                }
            }
            if (has_wildcard && has_slash) break;
        }

        let eff_owned: ([]u8)? = null;
        defer if (eo := eff_owned) unsafe { allocator.free(eo); }
        let eff_pat = raw_pat;

        if (!has_ext && (!has_wildcard || (has_slash && last_wc < last_slash))) {
            const sep = if (endsWith(raw_pat, "/")) "" else "/";
            const built = try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ raw_pat, sep, GLOB_ALL_PATTERN });
            eff_owned = built;
            eff_pat = built;
            has_wildcard = true;
        }

        if (endsWith(eff_pat, "*") && !hasTsExtension(filename, allow_js)) {
            continue;
        }

        if (strEq(eff_pat, GLOB_ALL_PATTERN)) {
            let prefix_buf: [4096]u8 = undefined;
            const pref = std.fmt.bufPrint(&prefix_buf, "{s}/", .{dir}) catch continue;
            if (startsWith(filename, pref)) return true;
            continue;
        }

        const resolved_pat = try resolve2posix(allocator, dir, eff_pat);
        defer { unsafe { allocator.free(resolved_pat); } }

        if (!has_wildcard) {
            if (strEq(filename, resolved_pat)) return true;
            continue;
        }

        if (matchGlobCore(resolved_pat, 0, filename, 0)) return true;
    }
    return false;
}

pub fn getJsonField(val: JsonValue, key: []const u8): JsonValue? {
    if (val.tag != .Object) return null;
    for (i of 0..val.obj_val.len) {
        if (strEq(val.obj_val[i].key, key)) return val.obj_val[i].value;
    }
    return null;
}

pub fn hasJsonField(val: JsonValue, key: []const u8): bool {
    return getJsonField(val, key) != null;
}

pub fn setJsonField(allocator: std.mem.Allocator, obj: JsonValue, key: []const u8, value: JsonValue): !JsonValue {
    let fields: std.ArrayList(JsonField) = .empty;
    errdefer fields.deinit(allocator);
    let replaced = false;
    if (obj.tag == .Object) {
        for (i of 0..obj.obj_val.len) {
            if (strEq(obj.obj_val[i].key, key)) {
                try fields.append(allocator, JsonField{ key: key, value: value });
                replaced = true;
            } else {
                try fields.append(allocator, obj.obj_val[i]);
            }
        }
    }
    if (!replaced) {
        try fields.append(allocator, JsonField{ key: key, value: value });
    }
    return JsonValue{ tag: .Object, obj_val: try fields.toOwnedSlice(allocator) };
}

pub fn cloneJsonValue(allocator: std.mem.Allocator, val: JsonValue): !JsonValue {
    if (val.tag == .Object) {
        let fields = try unsafe { allocator.alloc(JsonField, val.obj_val.len) };
        for (i of 0..val.obj_val.len) {
            fields[i] = JsonField{
                key: try unsafe { allocator.dupe(u8, val.obj_val[i].key) },
                value: try cloneJsonValue(allocator, val.obj_val[i].value),
            };
        }
        return JsonValue{ tag: .Object, obj_val: fields };
    }
    if (val.tag == .Array) {
        let items = try unsafe { allocator.alloc(JsonValue, val.arr_val.len) };
        for (i of 0..val.arr_val.len) {
            items[i] = try cloneJsonValue(allocator, val.arr_val[i]);
        }
        return JsonValue{ tag: .Array, arr_val: items };
    }
    if (val.tag == .String) {
        return JsonValue{ tag: .String, str_val: try unsafe { allocator.dupe(u8, val.str_val) } };
    }
    return val;
}

// Replace ${configDir} prefix tokens recursively in all string values.
pub fn replaceConfigDirTokens(allocator: std.mem.Allocator, val: JsonValue, config_dir: []const u8): !JsonValue {
    if (val.tag == .String) {
        if (startsWith(val.str_val, "${configDir}")) {
            const rest = val.str_val[12..];
            const replaced = try std.fmt.allocPrint(allocator, "{s}{s}", .{ config_dir, rest });
            return JsonValue{ tag: .String, str_val: replaced };
        }
        return val;
    }
    if (val.tag == .Array) {
        let items = try unsafe { allocator.alloc(JsonValue, val.arr_val.len) };
        for (i of 0..val.arr_val.len) {
            items[i] = try replaceConfigDirTokens(allocator, val.arr_val[i], config_dir);
        }
        return JsonValue{ tag: .Array, arr_val: items };
    }
    if (val.tag == .Object) {
        let fields = try unsafe { allocator.alloc(JsonField, val.obj_val.len) };
        for (i of 0..val.obj_val.len) {
            fields[i] = JsonField{
                key: val.obj_val[i].key,
                value: try replaceConfigDirTokens(allocator, val.obj_val[i].value, config_dir),
            };
        }
        return JsonValue{ tag: .Object, obj_val: fields };
    }
    return val;
}
