// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Extended interchange codecs for TOML: `.env` (dotenv) <-> TOML, INI <-> TOML, and CLI `--key=value` overlay parser.

const std = @import("std");
import { TomlValue, TomlTable } from "./map.cp";
import { parseEnvScalar, flattenTable, FlattenedEntry } from "./query.cp";
import { setTablePath } from "./value.cp";

/// Compile-time feature gate for extended TOML interchange codecs (dotenv, INI, CLI flags).
const FEATURE_TOML_CODEC_EXTRA: bool = true;

/// Parses a `.env` (dotenv) document into a flat `TomlTable`.
///
/// Supports `#` comments, `export KEY=VALUE` prefixes, single/double quoted values, and empty lines.
@cfg(FEATURE_TOML_CODEC_EXTRA)
pub fn parseDotenvToToml(allocator: std.mem.Allocator, input: []const u8, infer_types: bool): !TomlTable {
    let tbl = TomlTable.new();
    errdefer tbl.deinit(allocator);

    let pos: usize = 0;
    while (pos < input.len) {
        let line_start = pos;
        while (pos < input.len and input[pos] != '\n') {
            pos += 1;
        }
        let line_end = pos;
        if (pos < input.len and input[pos] == '\n') {
            pos += 1;
        }
        if (line_end > line_start and input[line_end - 1] == '\r') {
            line_end -= 1;
        }
        let line = trimAsciiWs(input[line_start..line_end]);
        if (line.len == 0 or line[0] == '#') {
            continue;
        }
        // Strip optional leading `export `
        if (std.mem.startsWith(u8, line, "export ")) {
            line = trimAsciiWs(line[7..line.len]);
        }
        let eq_opt = findByte(line, '=');
        if (eq_pos := eq_opt) {
            let key = trimAsciiWs(line[0..eq_pos]);
            let raw_val = trimAsciiWs(line[eq_pos + 1..line.len]);
            if (key.len == 0) {
                continue;
            }
            let unquoted = stripQuotes(raw_val);
            let kdup = try allocator.dupe(u8, key);
            let val: TomlValue = if (infer_types and raw_val.len == unquoted.len) {
                try parseEnvScalar(allocator, unquoted)
            } else {
                TomlValue.fromString(try allocator.dupe(u8, unquoted))
            };
            if (old := try tbl.insert(allocator, kdup, val)) {
                let mut_old = old;
                mut_old.deinit(allocator);
            }
        }
    }
    return tbl;
}

/// Serializes a `TomlTable` into `.env` (`UPPER_SNAKE_KEY=value`) format.
@cfg(FEATURE_TOML_CODEC_EXTRA)
pub fn tomlToDotenv(allocator: std.mem.Allocator, table: *const TomlTable, prefix: []const u8): ![]u8 {
    let flat: std.ArrayListUnmanaged(FlattenedEntry) = .{};
    defer {
        let i: usize = 0;
        while (i < flat.items.len) {
            allocator.free(flat.items[i].path);
            flat.items[i].value.deinit(allocator);
            i += 1;
        }
        flat.deinit(allocator);
    }
    try flattenTable(allocator, table, "__", true, &flat);

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < flat.items.len) {
        let entry = &flat.items[i];
        if (prefix.len > 0) {
            try out.appendSlice(allocator, prefix);
        }
        // Uppercase key
        let k: usize = 0;
        while (k < entry.path.len) {
            let c = entry.path[k];
            if (c >= 'a' and c <= 'z') {
                try out.append(allocator, c - 32);
            } else if (c == '-' or c == '.') {
                try out.append(allocator, '_');
            } else {
                try out.append(allocator, c);
            }
            k += 1;
        }
        try out.append(allocator, '=');
        try writeDotenvScalar(allocator, &entry.value, &out);
        try out.append(allocator, '\n');
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

fn writeDotenvScalar(allocator: std.mem.Allocator, val: *const TomlValue, out: *std.ArrayListUnmanaged(u8)): !void {
    switch (val.kind) {
        .String => {
            let needs_quotes = false;
            let i: usize = 0;
            while (i < val.str_val.len) {
                let c = val.str_val[i];
                if (c == ' ' or c == '\t' or c == '\n' or c == '#' or c == '"') {
                    needs_quotes = true;
                    break;
                }
                i += 1;
            }
            if (!needs_quotes) {
                try out.appendSlice(allocator, val.str_val);
            } else {
                try out.append(allocator, '"');
                let j: usize = 0;
                while (j < val.str_val.len) {
                    let c = val.str_val[j];
                    if (c == '"') {
                        try out.appendSlice(allocator, "\\\"");
                    } else if (c == '\n') {
                        try out.appendSlice(allocator, "\\n");
                    } else if (c == '\\') {
                        try out.appendSlice(allocator, "\\\\");
                    } else {
                        try out.append(allocator, c);
                    }
                    j += 1;
                }
                try out.append(allocator, '"');
            }
        },
        .Boolean => {
            if (val.bool_val) { try out.appendSlice(allocator, "true"); } else { try out.appendSlice(allocator, "false"); }
        },
        .Integer => {
            let tmp: [32]u8 = undefined;
            let s = std.fmt.bufPrint(&tmp, "{d}", .{val.int_val}) catch return error.OutOfMemory;
            try out.appendSlice(allocator, s);
        },
        .Float => {
            let tmp: [64]u8 = undefined;
            let s = std.fmt.bufPrint(&tmp, "{d}", .{val.float_val}) catch return error.OutOfMemory;
            try out.appendSlice(allocator, s);
        },
        .Datetime => {
            let s = try val.datetime_val.toTomlString(allocator);
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        },
        else => try out.appendSlice(allocator, ""),
    }
}

/// Parses a classic INI document (`[section]`, `key = value`, `;` and `#` comments) into a `TomlTable`.
@cfg(FEATURE_TOML_CODEC_EXTRA)
pub fn parseIniToToml(allocator: std.mem.Allocator, input: []const u8, infer_types: bool): !TomlTable {
    let root = TomlTable.new();
    errdefer root.deinit(allocator);

    let current_section: []const u8 = "";
    let pos: usize = 0;
    while (pos < input.len) {
        let line_start = pos;
        while (pos < input.len and input[pos] != '\n') {
            pos += 1;
        }
        let line_end = pos;
        if (pos < input.len and input[pos] == '\n') {
            pos += 1;
        }
        if (line_end > line_start and input[line_end - 1] == '\r') {
            line_end -= 1;
        }
        let line = trimAsciiWs(input[line_start..line_end]);
        if (line.len == 0 or line[0] == ';' or line[0] == '#') {
            continue;
        }
        if (line[0] == '[' and line[line.len - 1] == ']') {
            current_section = trimAsciiWs(line[1..line.len - 1]);
            continue;
        }
        if (eq_pos := findByte(line, '=')) {
            let key = trimAsciiWs(line[0..eq_pos]);
            let raw_val = trimAsciiWs(line[eq_pos + 1..line.len]);
            if (key.len == 0) {
                continue;
            }
            let unquoted = stripQuotes(raw_val);
            let val: TomlValue = if (infer_types and raw_val.len == unquoted.len) {
                try parseEnvScalar(allocator, unquoted)
            } else {
                TomlValue.fromString(try allocator.dupe(u8, unquoted))
            };
            if (current_section.len == 0) {
                let kdup = try allocator.dupe(u8, key);
                if (old := try root.insert(allocator, kdup, val)) {
                    let mut_old = old;
                    mut_old.deinit(allocator);
                }
            } else {
                let full_path = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ current_section, key });
                defer allocator.free(full_path);
                try setTablePath(allocator, &root, full_path, val);
            }
        }
    }
    return root;
}

/// Applies CLI override arguments (`--set section.key=value` or `key=value`) into `table`. Returns count applied.
@cfg(FEATURE_TOML_CODEC_EXTRA)
pub fn applyCliOverrides(
    allocator: std.mem.Allocator,
    table: *TomlTable,
    args: []const []const u8,
): !usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < args.len) {
        let arg = args[i];
        let spec = arg;
        if (std.mem.startsWith(u8, spec, "--")) {
            spec = spec[2..spec.len];
        }
        if (eq_pos := findByte(spec, '=')) {
            let key_path = trimAsciiWs(spec[0..eq_pos]);
            let raw_val = trimAsciiWs(spec[eq_pos + 1..spec.len]);
            if (key_path.len > 0) {
                let val = try parseEnvScalar(allocator, stripQuotes(raw_val));
                try setTablePath(allocator, table, key_path, val);
                count += 1;
            }
        }
        i += 1;
    }
    return count;
}

fn trimAsciiWs(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end and (s[start] == ' ' or s[start] == '\t')) {
        start += 1;
    }
    while (end > start and (s[end - 1] == ' ' or s[end - 1] == '\t')) {
        end -= 1;
    }
    return s[start..end];
}

fn findByte(s: []const u8, target: u8): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == target) {
            return i;
        }
        i += 1;
    }
    return null;
}

fn stripQuotes(s: []const u8): []const u8 {
    if (s.len >= 2) {
        if ((s[0] == '"' and s[s.len - 1] == '"') or (s[0] == '\'' and s[s.len - 1] == '\'')) {
            return s[1..s.len - 1];
        }
    }
    return s;
}
