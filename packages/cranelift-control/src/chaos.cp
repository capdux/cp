// Chaos mode ControlPlane implementation with fuel limiting and Unstructured byte consumption.

const std = @import("std");

/// Lightweight byte-slice consumer mirroring `arbitrary::Unstructured`.
pub struct Unstructured {
    data: []const u8,

    pub static fn new(data: []const u8): Unstructured {
        return Unstructured { data: data };
    }

    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn takeRest(*_): []const u8 {
        const rest = _.data;
        _.data = "";
        return rest;
    }

    pub fn bytes(*_, count: usize): ([]const u8)? {
        if (_.data.len < count) {
            return null;
        }
        const out = _.data[0..count];
        _.data = _.data[count..];
        return out;
    }

    /// Consumes minimal bytes from the front to pick an index in `0..range_len`.
    pub fn chooseIndex(*_, range_len: usize): usize? {
        if (range_len == 0) {
            return null;
        }
        if (range_len == 1) {
            return 0;
        }
        const max_val: usize = range_len - 1;
        let acc: usize = 0;
        let mask: usize = 0;
        while (mask < max_val) {
            if (_.data.len == 0) {
                break;
            }
            const b = _.data[0];
            _.data = _.data[1..];
            acc = (acc << 8) | @as(usize, b);
            mask = (mask << 8) | 0xff;
        }
        if (mask == 0) {
            return null;
        }
        return acc % range_len;
    }

    /// Reads an arbitrary value of scalar/struct type `T` from the front bytes.
    pub fn arbitrary(*_, comptime T: type): T {
        const size = @sizeOf(T);
        if (size == 0) {
            return std.mem.zeroes(T);
        }
        if (T == bool) {
            if (_.data.len == 0) {
                return false;
            }
            const b = _.data[0];
            _.data = _.data[1..];
            return (b & 1) == 1;
        }
        let buf: [size]u8 = std.mem.zeroes([size]u8);
        const take = @min(size, _.data.len);
        @memcpy(buf[0..take], _.data[0..take]);
        _.data = _.data[take..];
        return std.mem.bytesToValue(T, &buf);
    }
}

/// The control plane of chaos mode.
pub struct ChaosControlPlane {
    alloc: std.mem.Allocator,
    data: std.ArrayList(u8),
    fuel: u8?,
    /// Reusable scratch buffer to avoid extra heap allocations when updating `data`.
    tmp: std.ArrayList(u8),

    pub static fn default(alloc: std.mem.Allocator): ChaosControlPlane {
        return ChaosControlPlane {
            alloc: alloc,
            data: std.ArrayList(u8).empty,
            fuel: null,
            tmp: std.ArrayList(u8).empty,
        };
    }

    pub static fn fromBytes(alloc: std.mem.Allocator, raw: []const u8): !ChaosControlPlane {
        let cp = ChaosControlPlane.default(alloc);
        try cp.data.appendSlice(alloc, raw);
        return cp;
    }

    pub fn deinit(*_) {
        _.data.deinit(_.alloc);
        _.tmp.deinit(_.alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !ChaosControlPlane {
        let out = try ChaosControlPlane.fromBytes(alloc, _.data.items);
        out.fuel = _.fuel;
        return out;
    }

    /// Set the fuel limit. Zero deactivates the fuel limit.
    pub fn setFuel(*_, fuel: u8) {
        if (fuel == 0) {
            _.fuel = null;
        } else {
            _.fuel = fuel;
        }
    }

    /// Tries to consume one unit of fuel; returns true if allowed.
    fn consumeFuel(*_): bool {
        if (f := _.fuel) {
            if (f == 0) {
                return false;
            }
            _.fuel = f - 1;
            return true;
        }
        return true;
    }

    /// Returns a pseudo-random boolean if constructed with arbitrary bytes.
    pub fn getDecision(*_): bool {
        if (!_.consumeFuel()) {
            return false;
        }
        if (_.data.items.len == 0) {
            return false;
        }
        const b = _.data.pop() ?? 0;
        return (b & 1) == 1;
    }

    fn updateRemaining(*_, rest: []const u8) {
        _.tmp.clearRetainingCapacity();
        _.tmp.appendSlice(_.alloc, rest) catch return;
        std.mem.swap(std.ArrayList(u8), &_.data, &_.tmp);
    }

    /// Returns an arbitrary value if constructed with arbitrary bytes, else default.
    pub fn getArbitrary(*_, comptime T: type): T {
        if (!_.consumeFuel() || _.data.items.len == 0) {
            return std.mem.zeroes(T);
        }
        let u = Unstructured.new(_.data.items);
        const res = u.arbitrary(T);
        _.updateRemaining(u.takeRest());
        return res;
    }

    /// Shuffles `slice` in-place using pseudo-random bytes from the control plane.
    pub fn shuffle(*_, comptime T: type, slice: []T) {
        if (!_.consumeFuel() || _.data.items.len == 0) {
            return;
        }
        let u = Unstructured.new(_.data.items);
        let start: usize = 0;
        while (slice.len - start > 1) {
            const rem = slice.len - start;
            if (idx := u.chooseIndex(rem)) {
                std.mem.swap(T, &slice[start], &slice[start + idx]);
                start += 1;
            } else {
                break;
            }
        }
        _.updateRemaining(u.takeRest());
    }

    /// Returns a newly allocated slice containing `items` in shuffled order.
    pub fn shuffled(*_, comptime T: type, alloc: std.mem.Allocator, items: []const T): ![]T {
        const out = try unsafe { alloc.dupe(T, items) };
        _.shuffle(T, out);
        return out;
    }
}
