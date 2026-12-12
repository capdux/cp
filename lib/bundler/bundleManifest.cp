// lib/bundler/bundleManifest.cp
// CapPage / WIA-compatible `cap.bundle.json` Named Module Dictionary Emitter (`{ "<name>": { "id": ..., "h": "...", "m": "..." } }`)
// Replaces Rspack/Webpack named chunk manifest plugin for pure-CP nodeless frontend builds.

const std = @import("std");
import * as crypto from "cap:crypto";

/// Single module entry inside `cap.bundle.json`.
pub struct CapBundleModuleEntry {
    pub name: []u8,
    pub id: u32,
    pub hash: []u8,
    pub module_path: []u8,
}

/// Named module dictionary builder serializing to `cap.bundle.json`.
pub struct CapBundleManifest {
    pub allocator: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(CapBundleModuleEntry),
    pub next_id: u32,

    pub static fn init(allocator: std.mem.Allocator): CapBundleManifest {
        return CapBundleManifest{
            .allocator = allocator,
            .entries = .empty,
            .next_id = 1,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.allocator.free(_.entries.items[i].name);
            _.allocator.free(_.entries.items[i].hash);
            _.allocator.free(_.entries.items[i].module_path);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    /// Add or update a named module entry with explicit `(id, hash, module_path)`.
    pub fn setModule(*_, name: []const u8, id: u32, hash: []const u8, module_path: []const u8): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                _.allocator.free(_.entries.items[i].hash);
                _.allocator.free(_.entries.items[i].module_path);
                _.entries.items[i].id = id;
                _.entries.items[i].hash = try _.allocator.dupe(u8, hash);
                _.entries.items[i].module_path = try _.allocator.dupe(u8, module_path);
                return;
            }
            i += 1;
        }
        try _.entries.append(_.allocator, CapBundleModuleEntry{
            .name = try _.allocator.dupe(u8, name),
            .id = id,
            .hash = try _.allocator.dupe(u8, hash),
            .module_path = try _.allocator.dupe(u8, module_path),
        });
        if (id >= _.next_id) _.next_id = id + 1;
    }

    /// Add a named module with auto-incrementing numeric ID and 8-char SHA-256 content hash computed from `content`.
    pub fn addModuleFromContent(*_, name: []const u8, module_path: []const u8, content: []const u8): !u32 {
        const assigned_id = _.next_id;
        _.next_id += 1;
        const short_hash = try computeShortHash(_.allocator, content, 8);
        defer _.allocator.free(short_hash);
        try _.setModule(name, assigned_id, short_hash, module_path);
        return assigned_id;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn find(name: []const u8): CapBundleModuleEntry? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) return _.entries.items[i];
            i += 1;
        }
        return null;
    }

    /// Serialize the named module dictionary to `cap.bundle.json` format (`{"<name>":{"id":1,"h":"a1b2c3d4","m":"page/home/index.js"}}`).
    pub fn toJson(pretty: bool): ![]u8 {
        const alloc = _.allocator;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        try out.append(alloc, '{');
        if (pretty and _.entries.items.len > 0) try out.append(alloc, '\n');

        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            if (i > 0) {
                try out.append(alloc, ',');
                if (pretty) try out.append(alloc, '\n');
            }
            if (pretty) try out.appendSlice(alloc, "  ");
            try appendJsonEscaped(alloc, &out, e.name);
            try out.appendSlice(alloc, if (pretty) ": {\"id\": " else ":{\"id\":");
            const id_str = try std.fmt.allocPrint(alloc, "{d}", .{e.id});
            defer alloc.free(id_str);
            try out.appendSlice(alloc, id_str);
            try out.appendSlice(alloc, if (pretty) ", \"h\": " else ",\"h\":");
            try appendJsonEscaped(alloc, &out, e.hash);
            try out.appendSlice(alloc, if (pretty) ", \"m\": " else ",\"m\":");
            try appendJsonEscaped(alloc, &out, e.module_path);
            try out.append(alloc, '}');
            i += 1;
        }

        if (pretty and _.entries.items.len > 0) try out.append(alloc, '\n');
        try out.append(alloc, '}');
        return out.toOwnedSlice(alloc);
    }
}

/// Compute a lowercase hex SHA-256 prefix of length `hex_len` (default 8) using `cap:crypto`.
pub fn computeShortHash(allocator: std.mem.Allocator, content: []const u8, hex_len: usize): ![]u8 {
    const full_hex = crypto.sha256(content);
    const want = if (hex_len > full_hex.len) full_hex.len else hex_len;
    return allocator.dupe(u8, full_hex[0..want]);
}

fn appendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try out.append(alloc, '"');
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        switch (ch) {
            '"' => try out.appendSlice(alloc, "\\\""),
            '\\' => try out.appendSlice(alloc, "\\\\"),
            '\n' => try out.appendSlice(alloc, "\\n"),
            '\r' => try out.appendSlice(alloc, "\\r"),
            '\t' => try out.appendSlice(alloc, "\\t"),
            else => try out.append(alloc, ch),
        }
        i += 1;
    }
    try out.append(alloc, '"');
}
