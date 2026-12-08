// packages/memfs/src/volume_json.cp
// Flat & nested JSON serialization and deserialization (fromJSON, fromNestedJSON, toJSON, toJsonString, fromJsonString)
// Migrated from @jsonjoy.com/fs-core/lib/json.js & Superblock.js

const std = @import("std");
import { DEFAULT_DIR_MODE, SEP } from "./constants.cp";
import { FsError } from "./errors.cp";
import { resolvePath, joinPaths, dirname } from "./path_util.cp";
import { Superblock } from "./superblock.cp";
import { sbMkdirSync, sbWriteFileSync, MkdirOptions, WriteFileOptions } from "./volume_write.cp";

/// Owned key-value entry representing one file (`content != null`) or empty directory (`content == null`)
pub struct JsonFileEntry {
    pub path: []u8,
    pub content: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.path);
        _.path = &.{};
        if (c := _.content) {
            alloc.free(c);
            _.content = null;
        }
    }
}

/// Owned list of flat JSON filesystem entries returned by `toJSON`
pub struct DirectoryJson {
    pub entries: std.ArrayListUnmanaged(JsonFileEntry),

    pub static fn empty(): DirectoryJson {
        return DirectoryJson{
            .entries = std.ArrayListUnmanaged(JsonFileEntry).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Look up an entry's content by exact path. Returns null if not found or if it's an empty directory.
    pub fn get(path: []const u8): ([]const u8)? {
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].path, path)) {
                if (c := _.entries.items[i].content) {
                    return c;
                }
                return null;
            }
        }
        return null;
    }

    /// Check if `path` exists in this JSON snapshot (whether file or empty directory)
    pub fn contains(path: []const u8): bool {
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].path, path)) {
                return true;
            }
        }
        return false;
    }

    /// Serialize this DirectoryJson into a valid JSON object string
    pub fn toJsonString(alloc: std.mem.Allocator): ([]u8)! {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, '{');
        for (i of 0.._.entries.items.len) {
            if (i > 0) try out.append(alloc, ',');
            try appendJsonEscapedString(alloc, *out, _.entries.items[i].path);
            try out.append(alloc, ':');
            if (c := _.entries.items[i].content) {
                try appendJsonEscapedString(alloc, *out, c);
            } else {
                try out.appendSlice(alloc, "null");
            }
        }
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Borrowed input entry for `fromJSON`
pub struct FlatJsonPair {
    pub path: []const u8,
    pub content: ([]const u8)?,
}

/// Populate a Superblock from flat `{ path: content | null }` pairs relative to `cwd`
pub fn sbFromJSON(
    sb: *Superblock,
    entries: []const FlatJsonPair,
    cwd: []const u8,
): void! {
    const base = try resolvePath(sb.alloc, sb.cwd, if (cwd.len == 0) "/" else cwd);
    defer sb.alloc.free(base);

    for (i of 0..entries.len) {
        const pair = entries[i];
        const full = try joinPaths(sb.alloc, base, pair.path);
        defer sb.alloc.free(full);

        if (content := pair.content) {
            const parent_dir = dirname(full);
            if (!std.mem.eql(u8, parent_dir, "/") && !std.mem.eql(u8, parent_dir, ".")) {
                const created = try sbMkdirSync(sb, parent_dir, MkdirOptions{ .recursive = true, .mode = DEFAULT_DIR_MODE });
                if (c := created) sb.alloc.free(c);
            }
            try sbWriteFileSync(sb, full, content, WriteFileOptions{});
        } else {
            const created = try sbMkdirSync(sb, full, MkdirOptions{ .recursive = true, .mode = DEFAULT_DIR_MODE });
            if (c := created) sb.alloc.free(c);
        }
    }
}

/// Export all files (and empty directories if `include_empty_dirs` is true) under `root_paths`
/// as a flat `DirectoryJson` map.
pub fn sbToJSON(
    sb: *Superblock,
    root_paths: []const []const u8,
    as_relative_to: ([]const u8)?,
): DirectoryJson! {
    let result = DirectoryJson.empty();
    errdefer result.deinit(sb.alloc);

    if (root_paths.len == 0) {
        try exportLinkToJson(sb, sb.root_link_id, as_relative_to, *result);
        return result;
    }

    for (i of 0..root_paths.len) {
        const lid_opt: u64? = sb.resolveLinkId(root_paths[i], true, "toJSON") catch null;
        if (lid := lid_opt) {
            try exportLinkToJson(sb, lid, as_relative_to, *result);
        }
    }
    return result;
}

fn exportLinkToJson(
    sb: *Superblock,
    link_id: u64,
    relative_prefix: ([]const u8)?,
    out: *DirectoryJson,
): void! {
    const link = sb.links.getPtr(link_id) ?? return;
    const node = sb.inodes.getPtr(link.node_ino) ?? return;

    if (node.isFile()) {
        const abs = try link.getPath(sb.alloc);
        errdefer sb.alloc.free(abs);
        const key = try formatExportKey(sb.alloc, abs, relative_prefix);
        sb.alloc.free(abs);
        const content_copy = try sb.alloc.dupe(u8, node.viewBytes());
        try out.entries.append(sb.alloc, JsonFileEntry{
            .path = key,
            .content = content_copy,
        });
        return;
    }

    if (node.isDirectory()) {
        if (link.isEmptyDir()) {
            if (!link.is_root) {
                const abs = try link.getPath(sb.alloc);
                errdefer sb.alloc.free(abs);
                const key = try formatExportKey(sb.alloc, abs, relative_prefix);
                sb.alloc.free(abs);
                try out.entries.append(sb.alloc, JsonFileEntry{
                    .path = key,
                    .content = null,
                });
            }
            return;
        }
        let child_names = try link.collectSortedChildNames(sb.alloc);
        defer {
            for (i of 0..child_names.items.len) {
                sb.alloc.free(child_names.items[i]);
            }
            child_names.deinit(sb.alloc);
        }
        for (i of 0..child_names.items.len) {
            const cname = child_names.items[i];
            const cid_opt = if (l := sb.links.getPtr(link_id)) l.getChildId(cname) else null;
            if (cid := cid_opt) {
                try exportLinkToJson(sb, cid, relative_prefix, out);
            }
        }
    }
}

fn formatExportKey(alloc: std.mem.Allocator, abs_path: []const u8, relative_prefix: ([]const u8)?): ([]u8)! {
    if (pref := relative_prefix) {
        if (pref.len > 0 && std.mem.startsWith(u8, abs_path, pref)) {
            let start = pref.len;
            if (start < abs_path.len && abs_path[start] == SEP) {
                start += 1;
            }
            return alloc.dupe(u8, abs_path[start..abs_path.len]);
        }
    }
    return alloc.dupe(u8, abs_path);
}

/// Export the filesystem directly to a JSON string
pub fn sbToJsonString(sb: *Superblock): ([]u8)! {
    let dj = try sbToJSON(sb, &.{}, null);
    defer dj.deinit(sb.alloc);
    return dj.toJsonString(sb.alloc);
}

/// Parse a JSON object string (supports both flat and nested directory objects!
/// e.g. `{"/a/b.txt": "hello", "/empty": null}` OR `{"dir": {"sub.txt": "world", "empty": null}}`)
/// and populate the Superblock relative to `cwd`.
pub fn sbFromJsonString(sb: *Superblock, json_text: []const u8, cwd: []const u8): void! {
    const base = try resolvePath(sb.alloc, sb.cwd, if (cwd.len == 0) "/" else cwd);
    defer sb.alloc.free(base);

    let parser = JsonObjParser{
        .src = json_text,
        .pos = 0,
    };
    parser.skipWs();
    if (parser.pos >= parser.src.len || parser.src[parser.pos] != '{') {
        return FsError.InvalidJson;
    }
    try parser.parseObjectInto(sb, base);
    parser.skipWs();
    if (parser.pos != parser.src.len) {
        return FsError.InvalidJson;
    }
}

struct JsonObjParser {
    src: []const u8,
    pos: usize,

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                _.pos += 1;
            } else {
                break;
            }
        }
    }

    fn parseObjectInto(*_, sb: *Superblock, dir_abs: []const u8): void! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '{') {
            return FsError.InvalidJson;
        }
        _.pos += 1;
        _.skipWs();
        if (_.pos < _.src.len && _.src[_.pos] == '}') {
            _.pos += 1;
            // Empty nested object creates an empty directory
            if (!std.mem.eql(u8, dir_abs, "/")) {
                const c = try sbMkdirSync(sb, dir_abs, MkdirOptions{ .recursive = true, .mode = DEFAULT_DIR_MODE });
                if (p := c) sb.alloc.free(p);
            }
            return;
        }

        while (true) {
            _.skipWs();
            const key = try _.parseString(sb.alloc);
            defer sb.alloc.free(key);

            _.skipWs();
            if (_.pos >= _.src.len || _.src[_.pos] != ':') {
                return FsError.InvalidJson;
            }
            _.pos += 1;
            _.skipWs();

            const entry_path = if (key.len > 0 && key[0] == SEP)
                try resolvePath(sb.alloc, "/", key)
            else
                try joinPaths(sb.alloc, dir_abs, key);
            defer sb.alloc.free(entry_path);

            if (_.pos >= _.src.len) {
                return FsError.InvalidJson;
            }
            const ch = _.src[_.pos];
            if (ch == '"') {
                const val = try _.parseString(sb.alloc);
                defer sb.alloc.free(val);
                const parent_dir = dirname(entry_path);
                if (!std.mem.eql(u8, parent_dir, "/") && !std.mem.eql(u8, parent_dir, ".")) {
                    const c = try sbMkdirSync(sb, parent_dir, MkdirOptions{ .recursive = true, .mode = DEFAULT_DIR_MODE });
                    if (p := c) sb.alloc.free(p);
                }
                try sbWriteFileSync(sb, entry_path, val, WriteFileOptions{});
            } else if (ch == '{') {
                try _.parseObjectInto(sb, entry_path);
            } else if (ch == 'n') {
                if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos..(_.pos + 4)], "null")) {
                    _.pos += 4;
                    const c = try sbMkdirSync(sb, entry_path, MkdirOptions{ .recursive = true, .mode = DEFAULT_DIR_MODE });
                    if (p := c) sb.alloc.free(p);
                } else {
                    return FsError.InvalidJson;
                }
            } else {
                return FsError.InvalidJson;
            }

            _.skipWs();
            if (_.pos >= _.src.len) {
                return FsError.InvalidJson;
            }
            if (_.src[_.pos] == ',') {
                _.pos += 1;
                continue;
            }
            if (_.src[_.pos] == '}') {
                _.pos += 1;
                break;
            }
            return FsError.InvalidJson;
        }
    }

    fn parseString(*_, alloc: std.mem.Allocator): ([]u8)! {
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return FsError.InvalidJson;
        }
        _.pos += 1;
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') {
                return out.toOwnedSlice(alloc);
            }
            if (c == '\\') {
                if (_.pos >= _.src.len) return FsError.InvalidJson;
                const esc = _.src[_.pos];
                _.pos += 1;
                switch (esc) {
                    '"' => try out.append(alloc, '"'),
                    '\\' => try out.append(alloc, '\\'),
                    '/' => try out.append(alloc, '/'),
                    'b' => try out.append(alloc, 0x08),
                    'f' => try out.append(alloc, 0x0C),
                    'n' => try out.append(alloc, '\n'),
                    'r' => try out.append(alloc, '\r'),
                    't' => try out.append(alloc, '\t'),
                    'u' => {
                        if (_.pos + 4 > _.src.len) return FsError.InvalidJson;
                        const cp = parseHex4(_.src[_.pos..(_.pos + 4)]) ?? return FsError.InvalidJson;
                        _.pos += 4;
                        if (cp < 0x80) {
                            try out.append(alloc, cp as u8);
                        } else if (cp < 0x800) {
                            try out.append(alloc, (0xC0 | (cp >> 6)) as u8);
                            try out.append(alloc, (0x80 | (cp & 0x3F)) as u8);
                        } else {
                            try out.append(alloc, (0xE0 | (cp >> 12)) as u8);
                            try out.append(alloc, (0x80 | ((cp >> 6) & 0x3F)) as u8);
                            try out.append(alloc, (0x80 | (cp & 0x3F)) as u8);
                        }
                    },
                    else => return FsError.InvalidJson,
                }
            } else {
                try out.append(alloc, c);
            }
        }
        return FsError.InvalidJson;
    }
}

fn parseHex4(s: []const u8): u16? {
    if (s.len != 4) return null;
    let val: u16 = 0;
    for (i of 0..4) {
        const ch = s[i];
        let d: u16 = 0;
        if (ch >= '0' && ch <= '9') {
            d = ch - '0';
        } else if (ch >= 'a' && ch <= 'f') {
            d = ch - 'a' + 10;
        } else if (ch >= 'A' && ch <= 'F') {
            d = ch - 'A' + 10;
        } else {
            return null;
        }
        val = (val << 4) | d;
    }
    return val;
}

/// Append a JSON-quoted and escaped string into `out`
pub fn appendJsonEscapedString(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    text: []const u8,
): void! {
    try out.append(alloc, '"');
    for (i of 0..text.len) {
        const c = text[i];
        switch (c) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            0x08 => try out.appendSlice(alloc, "\\b"),
            0x0C => try out.appendSlice(alloc, "\\f"),
            else => {
                if (c < 0x20) {
                    const hex = "0123456789abcdef";
                    try out.appendSlice(alloc, "\\u00");
                    try out.append(alloc, hex[c >> 4]);
                    try out.append(alloc, hex[c & 0x0F]);
                } else {
                    try out.append(alloc, c);
                }
            },
        }
    }
    try out.append(alloc, '"');
}
