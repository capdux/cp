// Type definitions for CP

import {  } from "cap:fs";
export class FlattenOptions {
    delimiter: &[]u8,
    maxDepth: usize?,
    safe: bool,
}

export class UnflattenOptions {
    delimiter: &[]u8,
    overwrite: bool,
    object: bool,
}

export class RCOptions {
    name: (&[]u8)?,
    dir: (&[]u8)?,
    flat: bool?,
}

export class ResolvedRCOptions {
    name: &[]u8,
    dir: &[]u8,
    flat: bool,
}

export class RcEntry {
    key: []u8,
    value: RcValue,
}

export class RcObject {
    entries: std.ArrayListUnmanaged(RcEntry),
    fn init(): RcObject;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn get(_: auto, key: &[]u8): (&RcValue)?;
    fn getPtr(_: auto, key: &[]u8): (&mut RcValue)?;
    fn has(key: &[]u8): bool;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, val: RcValue): !void;
    fn setString(_: auto, allocator: std.mem.Allocator, key: &[]u8, s: &[]u8): !void;
    fn setInt(_: auto, allocator: std.mem.Allocator, key: &[]u8, n: i64): !void;
    fn setBool(_: auto, allocator: std.mem.Allocator, key: &[]u8, b: bool): !void;
    fn clone(allocator: std.mem.Allocator): !RcObject;
}

export union RcValue {
    null_val: void,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    string_val: []u8,
    array_val: std.ArrayListUnmanaged(RcValue),
    object_val: RcObject,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !RcValue;
    fn isEmptyContainer(): bool;
}

export fn withDefaults(options: RCOptions): ResolvedRCOptions;
export fn withDefaultsName(name: &[]u8): ResolvedRCOptions;
export fn trimWhitespace(s: &[]u8): &[]u8;
export fn fromJsonValue(allocator: std.mem.Allocator, jv: std.json.Value): !RcValue;
export fn destr(allocator: std.mem.Allocator, raw: &[]u8): !RcValue;
export fn writeJsonValue(allocator: std.mem.Allocator, val: &RcValue, out: &mut std.ArrayListUnmanaged(u8)): !void;
export fn flattenStep(allocator: std.mem.Allocator, obj: &RcObject, prev: (&[]u8)?, current_depth: usize, opts: FlattenOptions, output: &mut RcObject): !void;
export fn flattenArrayStep(allocator: std.mem.Allocator, arr: &std.ArrayListUnmanaged(RcValue), prev: &[]u8, current_depth: usize, opts: FlattenOptions, output: &mut RcObject): !void;
export fn flatten(allocator: std.mem.Allocator, target: &RcObject, opts: FlattenOptions): !RcObject;
export fn parseArrayIndex(seg: &[]u8): usize?;
export fn ensureArrayLen(allocator: std.mem.Allocator, arr: &mut std.ArrayListUnmanaged(RcValue), idx: usize): !void;
export fn unflatten(allocator: std.mem.Allocator, target: &RcObject, opts: UnflattenOptions): !RcObject;
export fn insertPath(allocator: std.mem.Allocator, obj: &mut RcObject, segs: &[]&[]u8, depth: usize, val: &RcValue, opts: UnflattenOptions): !void;
export fn insertPathArray(allocator: std.mem.Allocator, arr: &mut std.ArrayListUnmanaged(RcValue), segs: &[]&[]u8, depth: usize, val: &RcValue, opts: UnflattenOptions): !void;
export fn defu(allocator: std.mem.Allocator, source: &RcObject, defaults_obj: &RcObject): !RcObject;
export fn parse(allocator: std.mem.Allocator, contents: &[]u8, options: RCOptions): !RcObject;
export fn parseFile(allocator: std.mem.Allocator, path: &[]u8, options: RCOptions): !RcObject;
export fn joinDirName(allocator: std.mem.Allocator, dir: &[]u8, name: &[]u8): ![]u8;
export fn dirnameSlice(path: &[]u8): &[]u8;
export fn getEnvSlice(name: [:0:const]u8): (&[]u8)?;
export fn homeDir(): &[]u8;
export fn userConfigDir(allocator: std.mem.Allocator): ![]u8;
export fn read(allocator: std.mem.Allocator, options: RCOptions): !RcObject;
export fn readUser(allocator: std.mem.Allocator, options: RCOptions): !RcObject;
export fn readUserConfig(allocator: std.mem.Allocator, options: RCOptions): !RcObject;
export fn serialize(allocator: std.mem.Allocator, config: &RcObject): ![]u8;
export fn writeInternal(allocator: std.mem.Allocator, config: &RcObject, resolved: ResolvedRCOptions): !void;
export fn write(allocator: std.mem.Allocator, config: &RcObject, options: RCOptions): !void;
export fn writeUser(allocator: std.mem.Allocator, config: &RcObject, options: RCOptions): !void;
export fn writeUserConfig(allocator: std.mem.Allocator, config: &RcObject, options: RCOptions): !void;
export fn updateInternal(allocator: std.mem.Allocator, config: &RcObject, resolved: ResolvedRCOptions): !RcObject;
export fn update(allocator: std.mem.Allocator, config: &RcObject, options: RCOptions): !RcObject;
export fn updateUser(allocator: std.mem.Allocator, config: &RcObject, options: RCOptions): !RcObject;
export fn updateUserConfig(allocator: std.mem.Allocator, config: &RcObject, options: RCOptions): !RcObject;
