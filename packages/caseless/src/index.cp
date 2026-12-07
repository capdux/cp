// Source: npm/caseless@0.12.0 (https://github.com/mikeal/caseless, Apache-2.0) | Upstream LOC: 67 -> CP LOC: 72 (107.5%)
const std = @import("std");

pub const CaselessError = error{ HeaderNotFound, OutOfMemory };
pub struct HeaderEntry { pub key: []const u8, pub value: []const u8 }

pub struct Caseless {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(HeaderEntry),

    pub static fn init(allocator: std.mem.Allocator): Caseless { return Caseless { allocator: allocator, items: .empty }; }
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) { _.allocator.free(_.items.items[i].key); _.allocator.free(_.items.items[i].value); i += 1; }
        _.items.deinit(_.allocator);
    }
    fn findIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.items.items.len) { if (std.ascii.eqlIgnoreCase(_.items.items[i].key, name)) return i; i += 1; }
        return null;
    }
    pub fn has(name: []const u8): ([]const u8)? { return if (idx := _.findIndex(name)) _.items.items[idx].key else null; }
    pub fn get(name: []const u8): ([]const u8)? { return if (idx := _.findIndex(name)) _.items.items[idx].value else null; }
    pub fn count(): usize { return _.items.items.len; }
    pub fn set(*_, name: []const u8, value: []const u8, clobber: bool): !([]const u8)? {
        if (idx := _.findIndex(name)) {
            const existing = _.items.items[idx].key;
            const next = if (!clobber) try std.fmt.allocPrint(_.allocator, "{s},{s}", .{ _.items.items[idx].value, value }) else try _.allocator.dupe(u8, value);
            _.allocator.free(_.items.items[idx].value);
            _.items.items[idx].value = next;
            return existing;
        }
        const k = try _.allocator.dupe(u8, name); errdefer _.allocator.free(k);
        const v = try _.allocator.dupe(u8, value); errdefer _.allocator.free(v);
        try _.items.append(_.allocator, HeaderEntry { key: k, value: v });
        return null;
    }
    pub fn swap(*_, name: []const u8): CaselessError!bool {
        const idx = _.findIndex(name) orelse return CaselessError.HeaderNotFound;
        if (std.mem.eql(u8, _.items.items[idx].key, name)) return false;
        const k = _.allocator.dupe(u8, name) catch return CaselessError.OutOfMemory;
        _.allocator.free(_.items.items[idx].key);
        _.items.items[idx].key = k;
        return true;
    }
    pub fn del(*_, name: []const u8): bool {
        if (idx := _.findIndex(name)) {
            const rem = _.items.orderedRemove(idx);
            _.allocator.free(rem.key); _.allocator.free(rem.value);
            return true;
        }
        return false;
    }
}

pub fn caseless(allocator: std.mem.Allocator): Caseless { return Caseless.init(allocator); }

pub struct Httpified {
    pub inner: Caseless,
    pub fn deinit(*_) { _.inner.deinit(); }
    pub fn setHeader(*_, key: []const u8, value: ([]const u8)?, clobber: bool): !([]const u8)? { return if (v := value) try _.inner.set(key, v, clobber) else null; }
    pub fn hasHeader(key: []const u8): ([]const u8)? { return _.inner.has(key); }
    pub fn getHeader(key: []const u8): ([]const u8)? { return _.inner.get(key); }
    pub fn removeHeader(*_, key: []const u8): bool { return _.inner.del(key); }
    pub fn headers(): []const HeaderEntry { return _.inner.items.items; }
}

pub fn httpify(allocator: std.mem.Allocator, initial: []const HeaderEntry): !Httpified {
    let inner = Caseless.init(allocator); errdefer inner.deinit();
    let i: usize = 0; while (i < initial.len) { * = try inner.set(initial[i].key, initial[i].value, true); i += 1; }
    return Httpified { inner: inner };
}
