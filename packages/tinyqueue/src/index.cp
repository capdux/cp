// Source: npm/tinyqueue@3.0.0 (https://github.com/mourner/tinyqueue, ISC) | Upstream LOC: 71 -> CP LOC: 79 (111.3%)
const std = @import("std");

pub fn defaultCompare(comptime T: type, a: T, b: T): i32 {
    return if (a < b) -1 else if (a > b) 1 else 0;
}

pub fn TinyQueue(comptime T: type, comptime compare: fn (T, T) i32): type {
    return struct {
        const Self = @This();
        data: std.ArrayList(T) = .empty;
        length: usize = 0;

        pub static fn init(): Self { return Self{}; }

        pub static fn initFromSlice(alloc: std.mem.Allocator, items: []const T): !Self {
            let q = Self{};
            errdefer q.deinit(alloc);
            try q.data.appendSlice(alloc, items);
            q.length = q.data.items.len;
            if (q.length > 1) {
                let i: usize = q.length >> 1;
                while (i > 0) { i -= 1; q.down(i); }
            }
            return q;
        }

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.data.deinit(alloc);
            _.length = 0;
        }

        pub fn push(*_, alloc: std.mem.Allocator, item: T): !void {
            try _.data.append(alloc, item);
            const pos = _.length;
            _.length += 1;
            _.up(pos);
        }

        pub fn pop(*_): T? {
            if (_.length == 0) return null;
            const top = _.data.items[0];
            const bottom = _.data.pop().?;
            _.length -= 1;
            if (_.length > 0) { _.data.items[0] = bottom; _.down(0); }
            return top;
        }

        pub fn peek(): T? { return if (_.length == 0) null else _.data.items[0]; }

        fn up(*_, pos_in: usize) {
            let pos = pos_in;
            const item = _.data.items[pos];
            while (pos > 0) {
                const parent = (pos - 1) >> 1;
                const current = _.data.items[parent];
                if (compare(item, current) >= 0) break;
                _.data.items[pos] = current;
                pos = parent;
            }
            _.data.items[pos] = item;
        }

        fn down(*_, pos_in: usize) {
            let pos = pos_in;
            const half_len = _.length >> 1;
            const item = _.data.items[pos];
            while (pos < half_len) {
                let best = (pos << 1) + 1;
                const right = best + 1;
                if (right < _.length && compare(_.data.items[right], _.data.items[best]) < 0) best = right;
                if (compare(_.data.items[best], item) >= 0) break;
                _.data.items[pos] = _.data.items[best];
                pos = best;
            }
            _.data.items[pos] = item;
        }
    };
}
