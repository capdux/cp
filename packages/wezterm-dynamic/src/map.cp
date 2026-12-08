// packages/wezterm-dynamic/src/map.cp
// Map wrapper over ordered Value->Value mapping

import { Value, Object, ObjectEntry } from "./value.cp";
const std = @import("std");

/// Ordered map of dynamic Value keys to Value values (mirrors wezterm_dynamic::Map).
pub struct DynamicMap {
    inner: Object,

    static fn init(): DynamicMap {
        return DynamicMap { inner: Object.init() };
    }

    static fn fromObject(obj: Object): DynamicMap {
        return DynamicMap { inner: obj };
    }

    fn len(): usize {
        return _.inner.len();
    }

    fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    fn entries(): []const ObjectEntry {
        return _.inner.entries();
    }

    fn insert(*_, alloc: std.mem.Allocator, key: Value, val: Value): !Value? {
        return _.inner.insert(alloc, key, val);
    }

    fn insertStr(*_, alloc: std.mem.Allocator, key_str: []const u8, val: Value): !Value? {
        return _.inner.insertStr(alloc, key_str, val);
    }

    fn get(key: *const Value): Value? {
        return _.inner.get(key);
    }

    fn getByStr(key_str: []const u8): Value? {
        return _.inner.getByStr(key_str);
    }

    fn remove(*_, alloc: std.mem.Allocator, key: *const Value): Value? {
        return _.inner.remove(alloc, key);
    }

    fn cmp(other: DynamicMap): i32 {
        return _.inner.cmp(other.inner);
    }

    fn eql(other: DynamicMap): bool {
        return _.inner.eql(other.inner);
    }

    fn clone(alloc: std.mem.Allocator): !DynamicMap {
        return DynamicMap { inner: try _.inner.clone(alloc) };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }
}
