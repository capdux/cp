// lib/bundler/bundleManifest.cp
// CapPage / WIA-compatible `cap.bundle.json` Named Module Dictionary Emitter (`{ "<name>": { "id": ..., "h": "...", "m": "..." } }`)
// Replaces Rspack/Webpack named chunk manifest plugin for pure-CP nodeless frontend builds.

const std = @import("std");
import * as crypto from "cap:crypto";
import { OwnedBytes, ManagedVec } from "cap:col";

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
    pub entries: ManagedVec<CapBundleModuleEntry>,
    pub next_id: u32,

    pub static fn init(allocator: std.mem.Allocator): CapBundleManifest {
        return CapBundleManifest{
            .allocator = allocator,
            .entries = ManagedVec<CapBundleModuleEntry>.init(allocator),
            .next_id = 1,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            unsafe {
                _.allocator.free(_.entries.items[i].name);
                _.allocator.free(_.entries.items[i].hash);
                _.allocator.free(_.entries.items[i].module_path);
            }
            i += 1;
        }
        _.entries.deinit();
    }

    /// Add or update a named module entry with explicit `(id, hash, module_path)`.
    pub fn setModule(*_, name: []const u8, id: u32, hash: []const u8, module_path: []const u8): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                const new_hash = try unsafe { _.allocator.dupe(u8, hash) };
                errdefer {
                    unsafe { _.allocator.free(new_hash); }
                }
                const new_path = try unsafe { _.allocator.dupe(u8, module_path) };
                unsafe {
                    _.allocator.free(_.entries.items[i].hash);
                    _.allocator.free(_.entries.items[i].module_path);
                }
                _.entries.items[i].id = id;
                _.entries.items[i].hash = new_hash;
                _.entries.items[i].module_path = new_path;
                return;
            }
            i += 1;
        }
        const dup_name = try unsafe { _.allocator.dupe(u8, name) };
        errdefer {
            unsafe { _.allocator.free(dup_name); }
        }
        const dup_hash = try unsafe { _.allocator.dupe(u8, hash) };
        errdefer {
            unsafe { _.allocator.free(dup_hash); }
        }
        const dup_path = try unsafe { _.allocator.dupe(u8, module_path) };
        errdefer {
            unsafe { _.allocator.free(dup_path); }
        }
        _.entries.push(CapBundleModuleEntry{
            .name = dup_name,
            .id = id,
            .hash = dup_hash,
            .module_path = dup_path,
        }) catch return error.OutOfMemory;
        if (id >= _.next_id) _.next_id = id + 1;
    }

    /// Add a named module with auto-incrementing numeric ID and 8-char SHA-256 content hash computed from `content`.
    pub fn addModuleFromContent(*_, name: []const u8, module_path: []const u8, content: []const u8): !u32 {
        const assigned_id = _.next_id;
        _.next_id += 1;
        const short_hash = try computeShortHash(_.allocator, content, 8);
        defer {
            unsafe { _.allocator.free(short_hash); }
        }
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
        let out = OwnedBytes.init(alloc);
        defer out.deinit();

        out.appendByte('{') catch return error.OutOfMemory;
        if (pretty and _.entries.items.len > 0) out.appendByte('\n') catch return error.OutOfMemory;

        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            if (i > 0) {
                out.appendByte(',') catch return error.OutOfMemory;
                if (pretty) out.appendByte('\n') catch return error.OutOfMemory;
            }
            if (pretty) out.appendSlice("  ") catch return error.OutOfMemory;
            try appendJsonEscaped(&out, e.name);
            out.appendSlice(if (pretty) ": {\"id\": " else ":{\"id\":") catch return error.OutOfMemory;
            out.appendFmt("{d}", .{e.id}) catch return error.OutOfMemory;
            out.appendSlice(if (pretty) ", \"h\": " else ",\"h\":") catch return error.OutOfMemory;
            try appendJsonEscaped(&out, e.hash);
            out.appendSlice(if (pretty) ", \"m\": " else ",\"m\":") catch return error.OutOfMemory;
            try appendJsonEscaped(&out, e.module_path);
            out.appendByte('}') catch return error.OutOfMemory;
            i += 1;
        }

        if (pretty and _.entries.items.len > 0) out.appendByte('\n') catch return error.OutOfMemory;
        out.appendByte('}') catch return error.OutOfMemory;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }
}

/// Compute a lowercase hex SHA-256 prefix of length `hex_len` (default 8) using `cap:crypto`.
pub fn computeShortHash(allocator: std.mem.Allocator, content: []const u8, hex_len: usize): ![]u8 {
    const full_hex = crypto.sha256(content);
    const want = if (hex_len > full_hex.len) full_hex.len else hex_len;
    return unsafe { allocator.dupe(u8, full_hex[0..want]) };
}

fn appendJsonEscaped(out: *OwnedBytes, s: []const u8): !void {
    out.appendByte('"') catch return error.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        switch (ch) {
            '"' => out.appendSlice("\\\"") catch return error.OutOfMemory,
            '\\' => out.appendSlice("\\\\") catch return error.OutOfMemory,
            '\n' => out.appendSlice("\\n") catch return error.OutOfMemory,
            '\r' => out.appendSlice("\\r") catch return error.OutOfMemory,
            '\t' => out.appendSlice("\\t") catch return error.OutOfMemory,
            else => out.appendByte(ch) catch return error.OutOfMemory,
        }
        i += 1;
    }
    out.appendByte('"') catch return error.OutOfMemory;
}
