// GraphQL query Variables (sorted by Name) and response Extensions map.
// Mirrors crates.io/async-graphql-value variables.rs and extensions.rs.
const std = @import("std");
import { Name } from "./name.cp";
import { ConstValue, ConstValueKind, ConstObjectEntry } from "./const_value.cp";
import { constValueFromJson, constValueToJson } from "./json_codec.cp";

/// Entry inside a sorted Variables map.
pub struct VariableEntry {
    name: Name,
    value: ConstValue,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.name.deinit(alloc);
        _.value.deinit(alloc);
    }
}

/// Variables of a GraphQL query (kept in deterministic lexicographical Name order like BTreeMap).
pub struct Variables {
    entries: std.ArrayListUnmanaged(VariableEntry),

    pub static fn init(): Variables {
        return Variables { entries: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit(alloc);
    }

    pub fn len(): usize { return _.entries.items.len; }
    pub fn isEmpty(): bool { return _.entries.items.len == 0; }

    pub fn insert(*_, alloc: std.mem.Allocator, name_str: []const u8, val: ConstValue): !void {
        let idx: usize = 0;
        while (idx < _.entries.items.len) {
            const ord = std.mem.order(u8, _.entries.items[idx].name.asStr(), name_str);
            if (ord == .eq) {
                _.entries.items[idx].value.deinit(alloc);
                _.entries.items[idx].value = val;
                return;
            }
            if (ord == .gt) break;
            idx += 1;
        }
        const n = try Name.init(alloc, name_str);
        try _.entries.insert(alloc, idx, VariableEntry { name: n, value: val });
    }

    pub fn get(name_str: []const u8): (*const ConstValue)? {
        const items = _.entries.items;
        let i: usize = 0;
        while (i < items.len) {
            if (items[i].name.eqlStr(name_str)) return &items[i].value;
            i += 1;
        }
        return null;
    }

    pub fn containsKey(name_str: []const u8): bool {
        return _.get(name_str) != null;
    }

    pub fn remove(*_, alloc: std.mem.Allocator, name_str: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].name.eqlStr(name_str)) {
                let removed = _.entries.orderedRemove(i);
                removed.deinit(alloc);
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Extract variables from a ConstValue (returns empty Variables if not an Object).
    pub static fn fromValue(alloc: std.mem.Allocator, val: *const ConstValue): !Variables {
        let vars = Variables.init();
        errdefer vars.deinit(alloc);
        if (val.kind != ConstValueKind.Object) return vars;
        let i: usize = 0;
        while (i < val.obj_val.items.len) {
            try vars.insert(alloc, val.obj_val.items[i].key.asStr(), try val.obj_val.items[i].value.clone(alloc));
            i += 1;
        }
        return vars;
    }

    /// Parse variables from a JSON string (returns empty Variables if not an object or invalid).
    pub static fn fromJson(alloc: std.mem.Allocator, json_str: []const u8): Variables {
        let cv = constValueFromJson(alloc, json_str) catch return Variables.init();
        defer cv.deinit(alloc);
        return Variables.fromValue(alloc, &cv) catch return Variables.init();
    }

    /// Convert Variables into a `ConstValue.Object`.
    pub fn toConstValue(alloc: std.mem.Allocator): !ConstValue {
        let obj = ConstValue.emptyObject();
        errdefer obj.deinit(alloc);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            let k = try _.entries.items[i].name.clone(alloc);
            errdefer k.deinit(alloc);
            let v = try _.entries.items[i].value.clone(alloc);
            try obj.obj_val.append(alloc, ConstObjectEntry { key: k, value: v });
            i += 1;
        }
        return obj;
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, '{');
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (i > 0) try out.appendSlice(alloc, ", ");
            try out.appendSlice(alloc, _.entries.items[i].name.asStr());
            try out.appendSlice(alloc, ": ");
            try _.entries.items[i].value.formatTo(alloc, &out);
            i += 1;
        }
        try out.append(alloc, '}');
        return try out.toOwnedSlice(alloc);
    }

    pub fn eql(other: *const Variables): bool {
        if (_.entries.items.len != other.entries.items.len) return false;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (!_.entries.items[i].name.eql(other.entries.items[i].name)) return false;
            if (!_.entries.items[i].value.eql(&other.entries.items[i].value)) return false;
            i += 1;
        }
        return true;
    }
}

/// GraphQL response extensions map (`HashMap<String, ConstValue>`).
pub struct Extensions {
    inner: ConstValue,

    pub static fn init(): Extensions {
        return Extensions { inner: ConstValue.emptyObject() };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    pub fn insert(*_, alloc: std.mem.Allocator, key: []const u8, val: ConstValue): !void {
        try _.inner.objectInsert(alloc, key, val);
    }

    pub fn get(key: []const u8): (*const ConstValue)? {
        return _.inner.objectGet(key);
    }

    pub fn len(): usize {
        return _.inner.obj_val.items.len;
    }

    pub fn isEmpty(): bool {
        return _.inner.obj_val.items.len == 0;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        return try constValueToJson(alloc, &_.inner);
    }
}
