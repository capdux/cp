// Source: npm/flow-enums-runtime@0.0.6 (https://github.com/facebook/flow, MIT) | Upstream LOC: 115 -> CP LOC: 124 (107.8%)
// Meta Flow Enums runtime: explicit value enums and Mirrored string enums.

const std = @import("std");

pub struct EnumEntry {
    name: []const u8,
    value: []const u8,
}

// FlowEnum represents an immutable Flow Enum with O(1) reverse map lookup
// (for explicit-value enums) or direct identity lookup (for Mirrored enums).
pub struct FlowEnum {
    allocator: std.mem.Allocator,
    mirrored: bool,
    names: std.ArrayList([]const u8),
    values: std.ArrayList([]const u8),
    forward_map: std.StringHashMap([]const u8),
    reverse_map: std.StringHashMap([]const u8),

    pub static fn init(allocator: std.mem.Allocator, entries: []const EnumEntry): !FlowEnum {
        let names = std.ArrayList([]const u8).empty;
        errdefer names.deinit(allocator);
        let values = std.ArrayList([]const u8).empty;
        errdefer values.deinit(allocator);
        let forward_map = std.StringHashMap([]const u8).init(allocator);
        errdefer forward_map.deinit();
        let reverse_map = std.StringHashMap([]const u8).init(allocator);
        errdefer reverse_map.deinit();

        for (entry of entries) {
            if (!forward_map.contains(entry.name)) {
                try names.append(allocator, entry.name);
                try values.append(allocator, entry.value);
                try forward_map.put(entry.name, entry.value);
                try reverse_map.put(entry.value, entry.name);
            }
        }

        return FlowEnum{
            allocator: allocator,
            mirrored: false,
            names: names,
            values: values,
            forward_map: forward_map,
            reverse_map: reverse_map,
        };
    }

    // Mirrored enum (string enum with no member initializers):
    // keys and values are identical.
    pub static fn mirroredInit(allocator: std.mem.Allocator, member_names: []const []const u8): !FlowEnum {
        let names = std.ArrayList([]const u8).empty;
        errdefer names.deinit(allocator);
        let values = std.ArrayList([]const u8).empty;
        errdefer values.deinit(allocator);
        let forward_map = std.StringHashMap([]const u8).init(allocator);
        errdefer forward_map.deinit();
        let reverse_map = std.StringHashMap([]const u8).init(allocator);
        errdefer reverse_map.deinit();

        for (name of member_names) {
            if (!forward_map.contains(name)) {
                try names.append(allocator, name);
                try values.append(allocator, name);
                try forward_map.put(name, name);
            }
        }

        return FlowEnum{
            allocator: allocator,
            mirrored: true,
            names: names,
            values: values,
            forward_map: forward_map,
            reverse_map: reverse_map,
        };
    }

    pub fn deinit(*_) {
        _.names.deinit(_.allocator);
        _.values.deinit(_.allocator);
        _.forward_map.deinit();
        _.reverse_map.deinit();
    }

    pub fn get(name: []const u8): ([]const u8)? {
        return _.forward_map.get(name);
    }

    pub fn isValid(x: []const u8): bool {
        if (_.mirrored) {
            return _.forward_map.contains(x);
        }
        return _.reverse_map.contains(x);
    }

    pub fn cast(x: []const u8): ([]const u8)? {
        if (_.isValid(x)) {
            return x;
        }
        return null;
    }

    pub fn members(): []const []const u8 {
        return _.values.items;
    }

    pub fn getName(value: []const u8): ([]const u8)? {
        if (_.mirrored) {
            if (_.forward_map.contains(value)) return value;
            return null;
        }
        return _.reverse_map.get(value);
    }
}

pub fn createEnum(allocator: std.mem.Allocator, entries: []const EnumEntry): !FlowEnum {
    return FlowEnum.init(allocator, entries);
}

pub fn Mirrored(allocator: std.mem.Allocator, member_names: []const []const u8): !FlowEnum {
    return FlowEnum.mirroredInit(allocator, member_names);
}
