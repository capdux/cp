// Type definitions for CP

import { exists, mkdir, readFileSync, writeFileSync } from "cap:fs";
import { Path } from "cap:path";
import { JSON, JsonField, JsonTag, JsonValue } from "cap:json";
export class ConfigstoreOptions {
    config_path: (&[]u8)?,
    global_config_path: bool,
    clear_invalid_config: bool,
}

export fn isSafeFilename(id: &[]u8): bool;
export fn getConfigDirectory(allocator: std.mem.Allocator, id: &[]u8, global_config_path: bool): ![]u8;
export fn emptyObject(): JsonValue;
export fn lookupDot(root: JsonValue, key: &[]u8): JsonValue?;
export fn setDot(allocator: std.mem.Allocator, root: JsonValue, key: &[]u8, value: JsonValue): !JsonValue;
export fn deleteDot(allocator: std.mem.Allocator, root: JsonValue, key: &[]u8): !JsonValue;
export class Configstore {
    allocator: std.mem.Allocator,
    file_path: []u8,
    clear_invalid_config: bool,
    arena: std.heap.ArenaAllocator,
    fn init(allocator: std.mem.Allocator, id: &[]u8, defaults: (&[]JsonField)?, options: ConfigstoreOptions): !Configstore;
    fn deinit();
    fn path(): &[]u8;
    fn all(): !JsonValue;
    fn setAll(val: JsonValue): !void;
    fn size(): !usize;
    fn get(key: &[]u8): !JsonValue?;
    fn has(key: &[]u8): !bool;
    fn set(key: &[]u8, val: JsonValue): !void;
    fn delete(key: &[]u8): !void;
    fn clear(): !void;
}

