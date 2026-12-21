// Source: npm/configstore@8.0.0 (https://github.com/sindresorhus/configstore, BSD-2-Clause) | Upstream LOC: 128 -> CP LOC: 144 (112.5%)
const std = @import("std");
import { exists, mkdir, readFileSync, writeFileSync } from "cap:fs";
import { Path } from "cap:path";
import { JSON, JsonField, JsonTag, JsonValue } from "cap:json";

pub const ConfigstoreError = error{ InvalidId, InvalidJson };

pub struct ConfigstoreOptions {
    pub config_path: ([]const u8)? = null,
    pub global_config_path: bool = false,
    pub clear_invalid_config: bool = true,
}

pub fn isSafeFilename(id: []const u8): bool {
    if (id.len == 0 or std.mem.eql(u8, id, ".") or std.mem.eql(u8, id, "..")) return false;
    for (c of id) {
        if (c == '/' or c == '\\' or c == 0) return false;
    }
    return true;
}

pub fn getConfigDirectory(allocator: std.mem.Allocator, id: []const u8, global_config_path: bool): ([]u8)! {
    if (!isSafeFilename(id)) return ConfigstoreError.InvalidId;
    let base_dir: []const u8 = "/tmp";
    if (raw_xdg := std.c.getenv("XDG_CONFIG_HOME")) { const xdg = std.mem.span(raw_xdg); if (xdg.len > 0) base_dir = xdg; }
    let joined_buf: [4096]u8 = undefined;
    if (global_config_path) {
        const parts: [3][]const u8 = [base_dir, id, "config.json"];
        return try std.fs.path.join(allocator, &parts);
    }
    const file_name = try std.fmt.allocPrint(allocator, "{s}.json", .{id});
    defer { unsafe { allocator.free(file_name); } }
    const parts: [3][]const u8 = [base_dir, "configstore", file_name];
    return try std.fs.path.join(allocator, &parts);
}

fn emptyObject(): JsonValue { return JsonValue{ tag: JsonTag.Object, obj_val: &.{} }; }

fn lookupDot(root: JsonValue, key: []const u8): JsonValue? {
    let cur = root;
    let it = std.mem.splitScalar(u8, key, '.');
    while (seg := it.next()) {
        if (cur.tag != JsonTag.Object) return null;
        if (next_val := cur.get(seg)) cur = next_val else return null;
    }
    return cur;
}

fn setDot(allocator: std.mem.Allocator, root: JsonValue, key: []const u8, value: JsonValue): JsonValue! {
    const base = if (root.tag == JsonTag.Object) root else emptyObject();
    const dot_pos = std.mem.indexOfScalar(u8, key, '.');
    let head: []const u8 = key;
    let new_child: JsonValue = value;
    if (idx := dot_pos) {
        head = key[0..idx];
        new_child = try setDot(allocator, base.get(head) orelse emptyObject(), key[idx + 1 ..], value);
    }
    let out: std.ArrayList(JsonField) = .empty;
    let replaced = false;
    for (field of base.obj_val) {
        if (std.mem.eql(u8, field.key, head)) {
            try out.append(allocator, JsonField{ key: try unsafe { allocator.dupe(u8, head) }, value: new_child });
            replaced = true;
        } else {
            try out.append(allocator, field);
        }
    }
    if (!replaced) try out.append(allocator, JsonField{ key: try unsafe { allocator.dupe(u8, head) }, value: new_child });
    return JsonValue{ tag: JsonTag.Object, obj_val: try out.toOwnedSlice(allocator) };
}

fn deleteDot(allocator: std.mem.Allocator, root: JsonValue, key: []const u8): JsonValue! {
    if (root.tag != JsonTag.Object) return root;
    const dot_pos = std.mem.indexOfScalar(u8, key, '.');
    let head: []const u8 = key;
    if (idx := dot_pos) head = key[0..idx];
    let out: std.ArrayList(JsonField) = .empty;
    for (field of root.obj_val) {
        if (std.mem.eql(u8, field.key, head)) {
            if (idx := dot_pos) {
                const updated = try deleteDot(allocator, field.value, key[idx + 1 ..]);
                try out.append(allocator, JsonField{ key: field.key, value: updated });
            }
        } else {
            try out.append(allocator, field);
        }
    }
    return JsonValue{ tag: JsonTag.Object, obj_val: try out.toOwnedSlice(allocator) };
}

pub struct Configstore {
    pub allocator: std.mem.Allocator,
    pub file_path: []u8,
    pub clear_invalid_config: bool = true,
    arena: std.heap.ArenaAllocator,

    pub static fn init(allocator: std.mem.Allocator, id: []const u8, defaults: ([]const JsonField)?, options: ConfigstoreOptions): Configstore! {
        let resolved: []u8 = undefined;
        if (p := options.config_path) { resolved = try unsafe { allocator.dupe(u8, p) }; } else { resolved = try getConfigDirectory(allocator, id, options.global_config_path); }
        let store = Configstore{ allocator: allocator, file_path: resolved, clear_invalid_config: options.clear_invalid_config, arena: std.heap.ArenaAllocator.init(allocator) };
        if (defs := defaults) {
            let merged = try store.all();
            for (d of defs) {
                if (lookupDot(merged, d.key) == null) merged = try setDot(store.arena.allocator(), merged, d.key, d.value);
            }
            try store.setAll(merged);
        }
        return store;
    }

    pub fn deinit(*_) { _.arena.deinit(); unsafe { _.allocator.free(_.file_path); } }

    pub fn path(): []const u8 { return _.file_path; }

    pub fn all(*_): JsonValue! {
        if (!exists(_.file_path)) return emptyObject();
        const raw = readFileSync(_.file_path);
        if (raw.len == 0) return emptyObject();
        const parsed = JSON.parse(_.arena.allocator(), raw) catch {
            if (_.clear_invalid_config) {
                writeFileSync(_.file_path, "");
                return emptyObject();
            }
            return ConfigstoreError.InvalidJson;
        };
        return if (parsed.tag == JsonTag.Object) parsed else emptyObject();
    }

    pub fn setAll(val: JsonValue): void! {
        const dir = std.fs.path.dirname(_.file_path) ?? "";
        if (dir.len > 0 and !exists(dir)) mkdir(dir);
        const text = try JSON.stringifyPretty(_.allocator, val, 2);
        defer { unsafe { _.allocator.free(text); } }
        writeFileSync(_.file_path, text);
    }

    pub fn size(*_): usize! { const a = try _.all(); return a.len(); }
    pub fn get(*_, key: []const u8): (JsonValue?)! { return lookupDot(try _.all(), key); }
    pub fn has(*_, key: []const u8): bool! { return (try _.get(key)) != null; }
    pub fn set(*_, key: []const u8, val: JsonValue): void! { try _.setAll(try setDot(_.arena.allocator(), try _.all(), key, val)); }
    pub fn delete(*_, key: []const u8): void! { try _.setAll(try deleteDot(_.arena.allocator(), try _.all(), key)); }
    pub fn clear(): void! { try _.setAll(emptyObject()); }
}
