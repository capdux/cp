// Nested dot-path variable store for binary (lib/vars.js)
const std = @import("std");

pub enum VarTag {
    Null,
    Uint,
    Int,
    Buffer,
    Map,
}

pub struct VarValue {
    pub tag: VarTag = .Null,
    pub uint_val: u64 = 0,
    pub int_val: i64 = 0,
    pub buf_val: []const u8 = "",
    pub map_val: (*Vars)? = null,

    pub static fn nullVal(): VarValue {
        return VarValue { tag: .Null };
    }

    pub static fn fromUint(v: u64): VarValue {
        return VarValue { tag: .Uint, uint_val: v };
    }

    pub static fn fromInt(v: i64): VarValue {
        return VarValue { tag: .Int, int_val: v };
    }

    pub static fn fromBuffer(b: []const u8): VarValue {
        return VarValue { tag: .Buffer, buf_val: b };
    }

    pub static fn fromMap(m: *Vars): VarValue {
        return VarValue { tag: .Map, map_val: m };
    }

    pub fn isNull(): bool {
        return _.tag == .Null;
    }

    pub fn asUint(): u64? {
        return if (_.tag == .Uint) _.uint_val else null;
    }

    pub fn asInt(): i64? {
        return if (_.tag == .Int) _.int_val else null;
    }

    pub fn asBuffer(): ([]const u8)? {
        return if (_.tag == .Buffer) _.buf_val else null;
    }

    pub fn asMap(): (*Vars)? {
        return if (_.tag == .Map) _.map_val else null;
    }

    pub fn asSize(): usize? {
        return switch (_.tag) {
            .Uint => @intCast(_.uint_val),
            .Int => if (_.int_val >= 0) @intCast(_.int_val) else null,
            else => null,
        };
    }
}

pub struct Vars {
    alloc: std.mem.Allocator,
    entries: std.StringHashMapUnmanaged(VarValue) = .{},

    pub static fn init(alloc: std.mem.Allocator): Vars {
        return Vars { alloc: alloc };
    }

    pub fn deinit(*_) {
        _.clear();
        _.entries.deinit(_.alloc);
    }

    pub fn clear(*_) {
        let it = _.entries.iterator();
        while (entry := it.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            if (entry.value_ptr.tag == .Map) {
                if (child := entry.value_ptr.map_val) {
                    child.deinit();
                    unsafe { _.alloc.destroy(child); }
                }
            }
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn count(): usize {
        return _.entries.count();
    }

    fn ensureChild(*_, seg: []const u8): !*Vars {
        if (existing := _.entries.get(seg)) {
            if (existing.tag == .Map) {
                if (m := existing.map_val) return m;
            }
        }
        let child = try unsafe { _.alloc.create(Vars) };
        child.* = Vars.init(_.alloc);
        const dup_key = try unsafe { _.alloc.dupe(u8, seg) };
        if (old := _.entries.fetchRemove(seg)) {
            unsafe { _.alloc.free(old.key); }
            if (old.value.tag == .Map) {
                if (om := old.value.map_val) { om.deinit(); unsafe { _.alloc.destroy(om); } }
            }
        }
        try _.entries.put(_.alloc, dup_key, VarValue.fromMap(child));
        return child;
    }

    pub fn set(*_, name: []const u8, value: VarValue): !void {
        let node: *Vars = _;
        let rest = name;
        while (dot := std.mem.indexOfScalar(u8, rest, '.')) {
            const seg = rest[0..dot];
            node = try node.ensureChild(seg);
            rest = rest[dot + 1..];
        }
        if (old := node.entries.fetchRemove(rest)) {
            unsafe { node.alloc.free(old.key); }
            if (old.value.tag == .Map) {
                if (om := old.value.map_val) { om.deinit(); unsafe { node.alloc.destroy(om); } }
            }
        }
        const dup_key = try unsafe { node.alloc.dupe(u8, rest) };
        try node.entries.put(node.alloc, dup_key, value);
    }

    pub fn get(name: []const u8): VarValue? {
        let cur_entries = &_.entries;
        let rest = name;
        while (dot := std.mem.indexOfScalar(u8, rest, '.')) {
            const seg = rest[0..dot];
            const found = cur_entries.get(seg) orelse return null;
            if (found.tag != .Map) return null;
            const next_node = found.map_val orelse return null;
            cur_entries = &next_node.entries;
            rest = rest[dot + 1..];
        }
        return cur_entries.get(rest);
    }

    pub fn ensureSub(*_, key: []const u8): !*Vars {
        let node: *Vars = _;
        let rest = key;
        while (dot := std.mem.indexOfScalar(u8, rest, '.')) {
            node = try node.ensureChild(rest[0..dot]);
            rest = rest[dot + 1..];
        }
        return try node.ensureChild(rest);
    }

    pub fn getUint(name: []const u8): u64? {
        const v = _.get(name) ?? return null;
        return v.asUint();
    }

    pub fn getInt(name: []const u8): i64? {
        const v = _.get(name) ?? return null;
        return v.asInt();
    }

    pub fn getBuffer(name: []const u8): ([]const u8)? {
        const v = _.get(name) ?? return null;
        return v.asBuffer();
    }

    pub fn getSub(name: []const u8): (*Vars)? {
        const v = _.get(name) ?? return null;
        return v.asMap();
    }
}
