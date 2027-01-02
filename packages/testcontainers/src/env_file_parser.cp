// Docker Compose .env file parser with quote unescaping, comment stripping, and export prefix handling.

const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import { OwnedBytes } from "cap:col";
import { StringKV } from "./image.cp";
import { EnvMap } from "./env_sources.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Parses `.env` file text into an `EnvMap` (supporting `export KEY=VAL`,
/// single/double quotes, escape sequences inside double quotes, and `#` comments).
pub fn parseDotEnv(alloc: std.mem.Allocator, content: []const u8): EnvMap! {
    let env = EnvMap.init();
    errdefer env.deinit(alloc);

    let pos: usize = 0;
    while (pos < content.len) {
        let end = pos;
        while (end < content.len && content[end] != '\n') : (end += 1) {}
        let line = std.mem.trim(u8, content[pos..end], " \t\r");
        pos = if (end < content.len) end + 1 else content.len;
        if (line.len == 0 || line[0] == '#') continue;

        if (startsWith(line, "export ")) {
            line = std.mem.trimStart(u8, line[7..], " \t");
        }
        const eq = std.mem.indexOfScalar(u8, line, '=') orelse continue;
        const key = std.mem.trim(u8, line[0..eq], " \t");
        if (key.len == 0) continue;

        const raw_val = std.mem.trim(u8, line[eq + 1 ..], " \t");
        const val = parseEnvValue(alloc, raw_val)?;
        defer freeBytes(alloc, val);
        env.set(alloc, key, val)?;
    }
    return env;
}

fn parseEnvValue(alloc: std.mem.Allocator, raw: []const u8): ([]u8)! {
    if (raw.len >= 2 && raw[0] == '\'' && raw[raw.len - 1] == '\'') {
        return dupeBytes(alloc, raw[1 .. raw.len - 1]);
    }
    if (raw.len >= 2 && raw[0] == '"' && raw[raw.len - 1] == '"') {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        const inner = raw[1 .. raw.len - 1];
        let i: usize = 0;
        while (i < inner.len) {
            if (inner[i] == '\\' && i + 1 < inner.len) {
                i += 1;
                switch (inner[i]) {
                    'n' => out.appendByte('\n')?,
                    'r' => out.appendByte('\r')?,
                    't' => out.appendByte('\t')?,
                    '"' => out.appendByte('"')?,
                    '\\' => out.appendByte('\\')?,
                    else => out.appendByte(inner[i])?,
                }
                i += 1;
            } else {
                out.appendByte(inner[i])?;
                i += 1;
            }
        }
        return out.toOwnedSlice();
    }
    // Unquoted value: strip trailing inline `# comment` preceded by whitespace
    let effective = raw;
    for (i of 1..raw.len) {
        if (raw[i] == '#' && (raw[i - 1] == ' ' || raw[i - 1] == '\t')) {
            effective = std.mem.trimEnd(u8, raw[0..i], " \t");
            break;
        }
    }
    return dupeBytes(alloc, effective);
}

/// Format an `EnvMap` back into `.env` file lines (`KEY=VALUE\n`).
pub fn formatDotEnv(alloc: std.mem.Allocator, env: *const EnvMap): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    for (kv of env.vars.items) {
        out.appendFmt("{s}={s}\n", .{ kv.key, kv.value })?;
    }
    return out.toOwnedSlice();
}
