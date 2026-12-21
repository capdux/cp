// Source: npm/rc9@3.1.0 (https://github.com/unjs/rc9, MIT) | Upstream LOC: 189 -> CP LOC: 218 (115.3%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import * as fs from "cap:fs";
import { destr as parseDestr, DestrOptions } from "../../destr/src/index.cp";

pub const RcValue = std.json.Value;
pub const RcObject = std.json.ObjectMap;
pub struct RCOptions { pub name: []const u8 = ".conf", pub dir: []const u8 = ".", pub flat: bool = false }
pub const defaults = RCOptions{};

pub fn withDefaults(o: RCOptions): RCOptions { return RCOptions{ .name = if (o.name.len > 0) o.name else defaults.name, .dir = if (o.dir.len > 0) o.dir else defaults.dir, .flat = o.flat }; }
pub fn deinitValue(alloc: std.mem.Allocator, val: *RcValue) {
    switch (val.*) {
        .string, .number_string => |s| unsafe { alloc.free(s) },
        .array => |*arr| { for (item of arr.items) { let m = item; deinitValue(alloc, &m); } arr.deinit(); },
        .object => |*obj| deinitObject(alloc, obj),
        else => {},
    }
}

pub fn deinitObject(alloc: std.mem.Allocator, obj: *RcObject) {
    let it = obj.iterator();
    while (e := it.next()) { unsafe { alloc.free(e.key_ptr.*); } deinitValue(alloc, e.value_ptr); }
    obj.deinit(alloc);
}

fn cloneValue(alloc: std.mem.Allocator, val: RcValue): !RcValue {
    return switch (val) {
        .string => |s| RcValue{ .string = try unsafe { alloc.dupe(u8, s) } },
        .number_string => |s| RcValue{ .number_string = try unsafe { alloc.dupe(u8, s) } },
        .array => |arr| {
            let out = std.json.Array.init(alloc);
            errdefer { let v = RcValue{ .array = out }; deinitValue(alloc, &v); }
            for (item of arr.items) try out.append(try cloneValue(alloc, item));
            return RcValue{ .array = out };
        },
        .object => |obj| RcValue{ .object = try cloneObject(alloc, &obj) },
        else => val,
    };
}

fn cloneObject(alloc: std.mem.Allocator, obj: *const RcObject): !RcObject {
    let out: RcObject = .empty;
    errdefer deinitObject(alloc, &out);
    let it = obj.iterator();
    while (e := it.next()) try putOwned(alloc, &out, e.key_ptr.*, try cloneValue(alloc, e.value_ptr.*));
    return out;
}

fn putOwned(alloc: std.mem.Allocator, obj: *RcObject, key: []const u8, val: RcValue): !void {
    if (existing := obj.getPtr(key)) { deinitValue(alloc, existing); existing.* = val; return; }
    let k = try unsafe { alloc.dupe(u8, key) };
    errdefer { unsafe { alloc.free(k); } }
    try obj.put(alloc, k, val);
}

pub fn destr(alloc: std.mem.Allocator, raw: []const u8): !RcValue {
    let dv = parseDestr(alloc, raw, DestrOptions{}) catch return RcValue{ .string = try unsafe { alloc.dupe(u8, raw) } };
    defer dv.deinit();
    return switch (dv.kind) {
        .Null, .Undefined => RcValue.null,
        .Bool => RcValue{ .bool = dv.bool_val },
        .Number => {
            if (iv := (std.fmt.parseInt(i64, std.mem.trim(u8, raw, " \t\r\n"), 10) catch null)) return RcValue{ .integer = iv };
            return RcValue{ .float = dv.number_val };
        },
        .String => RcValue{ .string = try unsafe { alloc.dupe(u8, dv.string_val) } },
        .Json => cloneValue(alloc, dv.asJson().?),
    };
}

fn isUnsafeKey(k: []const u8): bool { return std.mem.eql(u8, k, "__proto__") || std.mem.eql(u8, k, "constructor") || std.mem.eql(u8, k, "prototype"); }
fn flattenInto(alloc: std.mem.Allocator, obj: *const RcObject, prefix: []const u8, out: *RcObject): !void {
    let it = obj.iterator();
    while (e := it.next()) {
        let full = if (prefix.len == 0) try unsafe { alloc.dupe(u8, e.key_ptr.*) } else try std.fmt.allocPrint(alloc, "{s}.{s}", .{ prefix, e.key_ptr.* });
        defer { unsafe { alloc.free(full); } }
        switch (e.value_ptr.*) {
            .object => |*sub| if (sub.count() > 0) try flattenInto(alloc, sub, full, out) else try putOwned(alloc, out, full, try cloneValue(alloc, e.value_ptr.*)),
            else => try putOwned(alloc, out, full, try cloneValue(alloc, e.value_ptr.*)),
        }
    }
}

pub fn flatten(alloc: std.mem.Allocator, target: *const RcObject): !RcObject {
    let out: RcObject = .empty; errdefer deinitObject(alloc, &out);
    try flattenInto(alloc, target, "", &out);
    return out;
}
fn setPath(alloc: std.mem.Allocator, cur: *RcObject, path: []const u8, val: RcValue): !void {
    if (dot := std.mem.indexOfScalar(u8, path, '.')) {
        let seg = path[0..dot];
        if (isUnsafeKey(seg)) return;
        if (slot := cur.getPtr(seg)) {
            if (slot.* != .object) { deinitValue(alloc, slot); slot.* = RcValue{ .object = .empty }; }
            return setPath(alloc, &slot.object, path[dot + 1 ..], val);
        }
        try putOwned(alloc, cur, seg, RcValue{ .object = .empty });
        return setPath(alloc, &cur.getPtr(seg).?.object, path[dot + 1 ..], val);
    }
    if (!isUnsafeKey(path)) try putOwned(alloc, cur, path, try cloneValue(alloc, val));
}

pub fn unflatten(alloc: std.mem.Allocator, target: *const RcObject): !RcObject {
    let out: RcObject = .empty; errdefer deinitObject(alloc, &out);
    let it = target.iterator();
    while (e := it.next()) try setPath(alloc, &out, e.key_ptr.*, e.value_ptr.*);
    return out;
}

pub fn defu(alloc: std.mem.Allocator, source: *const RcObject, base: *const RcObject): !RcObject {
    let out = try cloneObject(alloc, source);
    errdefer deinitObject(alloc, &out);
    let it = base.iterator();
    while (e := it.next()) {
        if (existing := out.getPtr(e.key_ptr.*)) {
            if (existing.* == .object && e.value_ptr.* == .object) {
                let merged = try defu(alloc, &existing.object, &e.value_ptr.object);
                deinitObject(alloc, &existing.object);
                existing.object = merged;
            }
        } else {
            try putOwned(alloc, &out, e.key_ptr.*, try cloneValue(alloc, e.value_ptr.*));
        }
    }
    return out;
}

pub fn parse(alloc: std.mem.Allocator, contents: []const u8, options: RCOptions): !RcObject {
    let cfg: RcObject = .empty;
    errdefer deinitObject(alloc, &cfg);
    let lines = std.mem.splitAny(u8, contents, "\r\n");
    while (raw_line := lines.next()) {
        let line = std.mem.trim(u8, raw_line, " \t");
        if (line.len == 0) continue;
        let eq = std.mem.indexOfScalar(u8, line, '=') orelse continue;
        let key = std.mem.trim(u8, line[0..eq], " \t");
        if (key.len == 0 || std.mem.indexOfAny(u8, key, " \t") != null || isUnsafeKey(key)) continue;
        let val = try destr(alloc, std.mem.trim(u8, line[eq + 1 ..], " \t"));
        if (std.mem.endsWith(u8, key, "[]")) {
            let nkey = key[0 .. key.len - 2];
            if (existing := cfg.getPtr(nkey)) { if (existing.* == .array) { try existing.array.append(val); continue; } }
            let arr = std.json.Array.init(alloc);
            try arr.append(val);
            try putOwned(alloc, &cfg, nkey, RcValue{ .array = arr });
        } else try putOwned(alloc, &cfg, key, val);
    }
    if (options.flat) return cfg;
    let nested = try unflatten(alloc, &cfg);
    deinitObject(alloc, &cfg);
    return nested;
}

pub fn serialize(alloc: std.mem.Allocator, config: *const RcObject): ![]u8 {
    let flat = try flatten(alloc, config);
    defer deinitObject(alloc, &flat);
    let out = OwnedBytes.init(alloc);
    let it = flat.iterator();
    while (e := it.next()) {
        if (out.items.len > 0) try out.appendByte('\n');
        let j = try std.json.Stringify.valueAlloc(alloc, e.value_ptr.*, .{});
        defer { unsafe { alloc.free(j); } }
        try out.appendSlice(e.key_ptr.*); try out.appendByte('='); try out.appendSlice(j);
    }
    return out.toOwnedSlice();
}

fn envOr(name: [:0]const u8, fallback: []const u8): []const u8 {
    if (ptr := std.c.getenv(name)) { let s = std.mem.span(ptr); if (s.len > 0) return s; }
    return fallback;
}
fn userDir(): []const u8 { return envOr("XDG_CONFIG_HOME", envOr("HOME", ".")); }
fn joinPath(alloc: std.mem.Allocator, dir: []const u8, name: []const u8): ![]u8 {
    if (name.len > 0 && name[0] == '/') return unsafe { alloc.dupe(u8, name) };
    if (dir.len == 0 || std.mem.eql(u8, dir, ".")) return unsafe { alloc.dupe(u8, name) };
    if (dir[dir.len - 1] == '/') return std.fmt.allocPrint(alloc, "{s}{s}", .{ dir, name });
    return std.fmt.allocPrint(alloc, "{s}/{s}", .{ dir, name });
}
pub fn userConfigDir(alloc: std.mem.Allocator): ![]u8 {
    if (ptr := std.c.getenv("XDG_CONFIG_HOME")) { let s = std.mem.span(ptr); if (s.len > 0) return unsafe { alloc.dupe(u8, s) }; }
    return joinPath(alloc, envOr("HOME", "."), ".config");
}
pub fn parseFile(alloc: std.mem.Allocator, path: []const u8, o: RCOptions): !RcObject { return if (fs.exists(path)) parse(alloc, fs.readFileSync(path), o) else .empty; }

pub fn read(alloc: std.mem.Allocator, options: RCOptions): !RcObject {
    let o = withDefaults(options);
    let p = try joinPath(alloc, o.dir, o.name); defer unsafe { alloc.free(p); }
    return parseFile(alloc, p, o);
}
pub fn readUser(alloc: std.mem.Allocator, options: RCOptions): !RcObject { let o = withDefaults(options); return read(alloc, .{ .name = o.name, .dir = userDir(), .flat = o.flat }); }
pub fn readUserConfig(alloc: std.mem.Allocator, options: RCOptions): !RcObject {
    let o = withDefaults(options); let d = try userConfigDir(alloc); defer unsafe { alloc.free(d); }
    return read(alloc, .{ .name = o.name, .dir = d, .flat = o.flat });
}
pub fn write(alloc: std.mem.Allocator, config: *const RcObject, options: RCOptions): !void {
    let o = withDefaults(options); let p = try joinPath(alloc, o.dir, o.name); defer unsafe { alloc.free(p); }
    if (idx := std.mem.lastIndexOfScalar(u8, p, '/')) { let par = if (idx == 0) "/" else p[0..idx]; if (!fs.exists(par)) fs.mkdir(par); }
    let body = try serialize(alloc, config); defer unsafe { alloc.free(body); }
    fs.writeFileSync(p, body);
}
pub fn writeUser(alloc: std.mem.Allocator, config: *const RcObject, options: RCOptions): !void { let o = withDefaults(options); return write(alloc, config, .{ .name = o.name, .dir = userDir(), .flat = o.flat }); }
pub fn writeUserConfig(alloc: std.mem.Allocator, config: *const RcObject, options: RCOptions): !void {
    let o = withDefaults(options); let d = try userConfigDir(alloc); defer unsafe { alloc.free(d); }
    return write(alloc, config, .{ .name = o.name, .dir = d, .flat = o.flat });
}
pub fn update(alloc: std.mem.Allocator, config: *const RcObject, options: RCOptions): !RcObject {
    let o = withDefaults(options);
    let prep = if (!o.flat) try unflatten(alloc, config) else try cloneObject(alloc, config); defer deinitObject(alloc, &prep);
    let existing = try read(alloc, o); defer deinitObject(alloc, &existing);
    let merged = try defu(alloc, &prep, &existing);
    try write(alloc, &merged, o);
    return merged;
}
pub fn updateUser(alloc: std.mem.Allocator, config: *const RcObject, options: RCOptions): !RcObject { let o = withDefaults(options); return update(alloc, config, .{ .name = o.name, .dir = userDir(), .flat = o.flat }); }
pub fn updateUserConfig(alloc: std.mem.Allocator, config: *const RcObject, options: RCOptions): !RcObject {
    let o = withDefaults(options); let d = try userConfigDir(alloc); defer unsafe { alloc.free(d); }
    return update(alloc, config, .{ .name = o.name, .dir = d, .flat = o.flat });
}
