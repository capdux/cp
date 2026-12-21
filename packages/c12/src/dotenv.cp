const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { exists, readFileSync } from "cap:fs";
import { joinPosix } from "cap:path";
import { strEq, startsWith, endsWith, trim } from "cap:ascii";

pub struct EnvEntry {
    pub key: []u8,
    pub value: []u8,
}

pub struct EnvMap {
    pub entries: std.ArrayList(EnvEntry),

    pub static fn init(): EnvMap {
        return EnvMap{ entries: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.entries.items.len) {
            unsafe { allocator.free(_.entries.items[i].key); }
            unsafe { allocator.free(_.entries.items[i].value); }
        }
        _.entries.deinit(allocator);
    }

    pub fn get(key: []const u8): ([]const u8)? {
        for (i of 0.._.entries.items.len) {
            if (strEq(_.entries.items[i].key, key)) return _.entries.items[i].value;
        }
        return null;
    }

    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        for (i of 0.._.entries.items.len) {
            if (strEq(_.entries.items[i].key, key)) {
                const dup_v = try unsafe { allocator.dupe(u8, value) };
                unsafe { allocator.free(_.entries.items[i].value); }
                _.entries.items[i].value = dup_v;
                return;
            }
        }
        const dup_k = try unsafe { allocator.dupe(u8, key) };
        errdefer { unsafe { allocator.free(dup_k); } }
        const dup_v = try unsafe { allocator.dupe(u8, value) };
        try _.entries.append(allocator, EnvEntry{ key: dup_k, value: dup_v });
    }
}

pub struct DotenvOptions {
    pub cwd: []const u8 = ".",
    pub file_names: []const []const u8 = [],
    pub interpolate: bool = true,
    pub expand_file_references: bool = false,
}

pub fn parseEnvSource(allocator: std.mem.Allocator, src: []const u8): !EnvMap {
    let map = EnvMap.init();
    errdefer map.deinit(allocator);

    let pos: usize = 0;
    while (pos < src.len) {
        let end = pos;
        while (end < src.len && src[end] != '\n') end += 1;
        const line_raw = if (end > pos && src[end - 1] == '\r') src[pos..(end - 1)] else src[pos..end];
        pos = if (end < src.len) end + 1 else src.len;

        let line = trim(line_raw);
        if (line.len == 0 || line[0] == '#') continue;
        if (startsWith(line, "export ") || startsWith(line, "export\t")) {
            line = trim(line[7..]);
        }
        const eq = std.mem.indexOfScalar(u8, line, '=') orelse continue;
        const key = trim(line[0..eq]);
        if (key.len == 0) continue;
        let val = trim(line[(eq + 1)..]);

        if (val.len >= 2 && ((val[0] == '"' && val[val.len - 1] == '"') || (val[0] == '\'' && val[val.len - 1] == '\''))) {
            const quote = val[0];
            const inner = val[1..(val.len - 1)];
            if (quote == '"') {
                let unesc = OwnedBytes.init(allocator);
                let i: usize = 0;
                while (i < inner.len) {
                    if (inner[i] == '\\' && i + 1 < inner.len) {
                        const nxt = inner[i + 1];
                        if (nxt == 'n') {
                            try unesc.appendByte('\n');
                            i += 2;
                            continue;
                        } else if (nxt == 'r') {
                            try unesc.appendByte('\r');
                            i += 2;
                            continue;
                        } else if (nxt == 't') {
                            try unesc.appendByte('\t');
                            i += 2;
                            continue;
                        } else if (nxt == '"' || nxt == '\\') {
                            try unesc.appendByte(nxt);
                            i += 2;
                            continue;
                        }
                    }
                    try unesc.appendByte(inner[i]);
                    i += 1;
                }
                try map.set(allocator, key, unesc.items);
                continue;
            }
            val = inner;
        } else {
            if (hash_idx := std.mem.indexOfScalar(u8, val, '#')) {
                val = trim(val[0..hash_idx]);
            }
        }
        try map.set(allocator, key, val);
    }
    return map;
}

struct ParsedRef {
    key: []const u8,
    operator_colon_dash: bool,
    default_val: ([]u8)?,
    end: usize,
}

fn isWordChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

struct DefaultRead {
    value: []u8,
    end: usize,
}

fn readDefault(allocator: std.mem.Allocator, input: []const u8, start: usize): !DefaultRead? {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let depth: usize = 1;
    let i: usize = start;
    while (i < input.len) {
        const c = input[i];
        if (c == '\\' && i + 1 < input.len) {
            const nxt = input[i + 1];
            if (nxt == '{' || nxt == '}') {
                try out.append(allocator, nxt);
            } else {
                try out.append(allocator, c);
                try out.append(allocator, nxt);
            }
            i += 2;
            continue;
        }
        if (c == '$' && i + 1 < input.len && input[i + 1] == '{') {
            depth += 1;
            try out.appendSlice(allocator, "${");
            i += 2;
            continue;
        }
        if (c == '{') depth += 1;
        if (c == '}') {
            depth -= 1;
            if (depth == 0) {
                return DefaultRead{ value: try out.toOwnedSlice(allocator), end: i + 1 };
            }
        }
        try out.append(allocator, c);
        i += 1;
    }
    out.deinit(allocator);
    return null;
}

fn parseRef(allocator: std.mem.Allocator, input: []const u8, start: usize): !ParsedRef? {
    let idx = start + 1;
    if (idx >= input.len) return null;
    const braced = input[idx] == '{';
    if (braced) idx += 1;
    const name_start = idx;
    while (idx < input.len && (isWordChar(input[idx]) || (braced && input[idx] == ':'))) {
        idx += 1;
    }
    if (idx == name_start) return null;
    let key = input[name_start..idx];
    if (!braced) {
        return ParsedRef{ key: key, operator_colon_dash: false, default_val: null, end: idx };
    }
    if (idx < input.len && input[idx] == '}') {
        return ParsedRef{ key: key, operator_colon_dash: false, default_val: null, end: idx + 1 };
    }
    if (idx < input.len && input[idx] == '-') {
        let colon_dash = false;
        if (endsWith(key, ":")) {
            key = key[0..(key.len - 1)];
            colon_dash = true;
        }
        if (key.len == 0) return null;
        const def_opt = try readDefault(allocator, input, idx + 1);
        const def = def_opt orelse return null;
        return ParsedRef{ key: key, operator_colon_dash: colon_dash, default_val: def.value, end: def.end };
    }
    return ParsedRef{ key: key, operator_colon_dash: false, default_val: null, end: idx };
}

fn containsKey(parents: []const []const u8, key: []const u8): bool {
    for (i of 0..parents.len) {
        if (strEq(parents[i], key)) return true;
    }
    return false;
}

fn interpolateValue(
    allocator: std.mem.Allocator,
    raw_map: *const EnvMap,
    value: []const u8,
    parents: *std.ArrayList([]const u8)
): ![]u8 {
    let result: std.ArrayList(u8) = .empty;
    errdefer result.deinit(allocator);
    let idx: usize = 0;
    while (idx < value.len) {
        const ch = value[idx];
        if (ch == '\\' && idx + 1 < value.len && value[idx + 1] == '$') {
            try result.append(allocator, '$');
            idx += 2;
            continue;
        }
        if (ch != '$') {
            try result.append(allocator, ch);
            idx += 1;
            continue;
        }
        const ref_opt = try parseRef(allocator, value, idx);
        if (ref_opt == null) {
            try result.append(allocator, ch);
            idx += 1;
            continue;
        }
        const vref = ref_opt.?;
        defer if (dv := vref.default_val) unsafe { allocator.free(dv); }

        if (containsKey(parents.items, vref.key)) {
            if (dv := vref.default_val) {
                const sub = try interpolateValue(allocator, raw_map, dv, parents);
                defer { unsafe { allocator.free(sub); } }
                try result.appendSlice(allocator, sub);
                idx = vref.end;
                continue;
            }
            result.deinit(allocator);
            return try unsafe { allocator.dupe(u8, "") };
        }

        let resolved_owned: ([]u8)? = null;
        defer if (ro := resolved_owned) unsafe { allocator.free(ro); }

        if (raw_v := raw_map.get(vref.key)) {
            try parents.append(allocator, vref.key);
            resolved_owned = try interpolateValue(allocator, raw_map, raw_v, parents);
            * = parents.pop();
        }

        let use_default = false;
        if (vref.default_val != null) {
            if (resolved_owned == null) {
                use_default = true;
            } else if (vref.operator_colon_dash && resolved_owned.?.len == 0) {
                use_default = true;
            }
        }

        if (use_default) {
            const sub = try interpolateValue(allocator, raw_map, vref.default_val.?, parents);
            defer { unsafe { allocator.free(sub); } }
            try result.appendSlice(allocator, sub);
        } else if (ro := resolved_owned) {
            try result.appendSlice(allocator, ro);
        } else {
            try result.appendSlice(allocator, value[idx..vref.end]);
        }
        idx = vref.end;
    }
    return try result.toOwnedSlice(allocator);
}

pub fn interpolateEnv(allocator: std.mem.Allocator, target: *EnvMap): !void {
    let snapshot = EnvMap.init();
    defer snapshot.deinit(allocator);
    for (i of 0..target.entries.items.len) {
        try snapshot.set(allocator, target.entries.items[i].key, target.entries.items[i].value);
    }
    let parents: std.ArrayList([]const u8) = .empty;
    defer parents.deinit(allocator);
    for (i of 0..target.entries.items.len) {
        const key = target.entries.items[i].key;
        const val = snapshot.get(key) orelse continue;
        parents.clearRetainingCapacity();
        try parents.append(allocator, key);
        const expanded = try interpolateValue(allocator, &snapshot, val, &parents);
        unsafe { allocator.free(target.entries.items[i].value); }
        target.entries.items[i].value = expanded;
    }
}

pub fn loadDotenv(allocator: std.mem.Allocator, options: DotenvOptions, base_env: (*const EnvMap)?): !EnvMap {
    let env = EnvMap.init();
    errdefer env.deinit(allocator);
    let dotenv_keys = ManagedVec<[]const u8>.init(allocator);

    if (be := base_env) {
        for (i of 0..be.entries.items.len) {
            try env.set(allocator, be.entries.items[i].key, be.entries.items[i].value);
        }
    }

    const default_files: [1][]const u8 = [".env"];
    const files = if (options.file_names.len > 0) options.file_names else default_files[0..];
    let path_buf: [4096]u8 = undefined;

    for (fi of 0..files.len) {
        const parts: [2][]const u8 = [options.cwd, files[fi]];
        const full = joinPosix(parts[0..], path_buf[0..]);
        if (!exists(full)) continue;
        const src = readFileSync(full);
        let parsed = try parseEnvSource(allocator, src);
        defer parsed.deinit(allocator);
        for (ei of 0..parsed.entries.items.len) {
            const k = parsed.entries.items[ei].key;
            const v = parsed.entries.items[ei].value;
            if (env.has(k) && !containsKey(dotenv_keys.items, k)) continue;
            try env.set(allocator, k, v);
            if (!containsKey(dotenv_keys.items, k)) {
                try dotenv_keys.push(env.entries.items[env.entries.items.len - 1].key);
            }
        }
    }

    if (options.expand_file_references) {
        const n = env.entries.items.len;
        for (i of 0..n) {
            const k = env.entries.items[i].key;
            if (endsWith(k, "_FILE") && k.len > 5) {
                const target_key = k[0..(k.len - 5)];
                if (!env.has(target_key)) {
                    const fpath = env.entries.items[i].value;
                    if (fpath.len > 0 && exists(fpath)) {
                        const content = trim(readFileSync(fpath));
                        try env.set(allocator, target_key, content);
                    }
                }
            }
        }
    }

    if (options.interpolate) {
        try interpolateEnv(allocator, &env);
    }
    return env;
}
