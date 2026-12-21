const std = @import("std");

/// Batched queue that flushes on item count limit or elapsed time limit (matching thingies/TimedQueue.js).
pub fn TimedQueue(comptime T: type): type {
    return struct {
        allocator: std.mem.Allocator,
        pub item_limit: usize = 100,
        pub time_limit_ms: i64 = 5000,
        first_push_ms: i64? = null,
        items: std.ArrayList(T) = std.ArrayList(T).empty,

        pub static fn init(allocator: std.mem.Allocator, item_limit: usize, time_limit_ms: i64): @This() {
            return @This() {
                allocator: allocator,
                item_limit: if (item_limit == 0) 1 else item_limit,
                time_limit_ms: time_limit_ms,
            };
        }

        pub fn deinit(*_) {
            _.items.deinit(_.allocator);
        }

        pub fn len(): usize {
            return _.items.items.len;
        }

        pub fn push(*_, item: T, now_ms: i64): !bool {
            if (_.first_push_ms == null) _.first_push_ms = now_ms;
            try _.items.append(_.allocator, item);
            return _.shouldFlush(now_ms);
        }

        pub fn shouldFlush(now_ms: i64): bool {
            if (_.items.items.len == 0) return false;
            if (_.items.items.len >= _.item_limit) return true;
            if (t0 := _.first_push_ms) {
                return now_ms - t0 >= _.time_limit_ms;
            }
            return false;
        }

        pub fn flush(*_): ![]T {
            const batch = try _.items.toOwnedSlice(_.allocator);
            _.first_push_ms = null;
            return batch;
        }
    };
}

/// Batched reducer that folds pushed items into a single state until flush (matching thingies/TimedState.js).
pub fn TimedState(comptime S: type, comptime T: type): type {
    return struct {
        pub item_limit: usize = 100,
        pub time_limit_ms: i64 = 5000,
        initial: S,
        state: S,
        length: usize = 0,
        first_push_ms: i64? = null,
        reducer: *const fn (S, T) S,

        pub static fn init(initial: S, reducer: *const fn (S, T) S, item_limit: usize, time_limit_ms: i64): @This() {
            return @This() {
                item_limit: if (item_limit == 0) 1 else item_limit,
                time_limit_ms: time_limit_ms,
                initial: initial,
                state: initial,
                reducer: reducer,
            };
        }

        pub fn push(*_, item: T, now_ms: i64): bool {
            if (_.first_push_ms == null) _.first_push_ms = now_ms;
            _.length += 1;
            _.state = _.reducer(_.state, item);
            return _.shouldFlush(now_ms);
        }

        pub fn shouldFlush(now_ms: i64): bool {
            if (_.length == 0) return false;
            if (_.length >= _.item_limit) return true;
            if (t0 := _.first_push_ms) {
                return now_ms - t0 >= _.time_limit_ms;
            }
            return false;
        }

        pub fn flush(*_): S {
            const out = _.state;
            _.state = _.initial;
            _.length = 0;
            _.first_push_ms = null;
            return out;
        }

        pub fn current(): S {
            return _.state;
        }
    };
}

/// Keyed TTL lock manager (matching thingies/Locks.js).
pub struct Locks {
    allocator: std.mem.Allocator,
    pub prefix: []const u8 = "lock-",
    store: std.StringHashMapUnmanaged(i64) = std.StringHashMapUnmanaged(i64).empty,

    pub static fn init(allocator: std.mem.Allocator, prefix: []const u8): Locks {
        return Locks {
            allocator: allocator,
            prefix: prefix,
        };
    }

    pub fn deinit(*_) {
        let it = _.store.keyIterator();
        while (k := it.next()) {
            unsafe { _.allocator.free(k.*); }
        }
        _.store.deinit(_.allocator);
    }

    fn makeKey(id: []const u8): ![]u8 {
        return try std.fmt.allocPrint(_.allocator, "{s}{s}", .{ _.prefix, id });
    }

    /// Acquires lock `id` for `ms` milliseconds. Returns expiry token if acquired, null if already locked.
    pub fn acquire(*_, id: []const u8, ms: i64, now: i64): !i64? {
        if (ms <= 0) return null;
        const key = try _.makeKey(id);
        defer { unsafe { _.allocator.free(key); } }

        if (until := _.store.get(key)) {
            if (until > now) return null;
        }
        const next_until = now + ms;
        if (_.store.getPtr(key) != null) {
            let ptr = _.store.getPtr(key).?;
            ptr.* = next_until;
        } else {
            const owned = try unsafe { _.allocator.dupe(u8, key) };
            errdefer { unsafe { _.allocator.free(owned); } }
            try _.store.put(_.allocator, owned, next_until);
        }
        return next_until;
    }

    pub fn isLocked(id: []const u8, now: i64): !bool {
        const key = try _.makeKey(id);
        defer { unsafe { _.allocator.free(key); } }
        const until = _.store.get(key) orelse return false;
        return until > now;
    }

    pub fn release(*_, id: []const u8, token: i64): !bool {
        const key = try _.makeKey(id);
        defer { unsafe { _.allocator.free(key); } }
        const until = _.store.get(key) orelse return false;
        if (until != token) return false;
        if (kv := _.store.fetchRemove(key)) {
            unsafe { _.allocator.free(kv.key); }
            return true;
        }
        return false;
    }
}

/// Bounded concurrency limiter / code mutex (matching thingies/concurrency.js & codeMutex.js).
pub struct ConcurrencyLimiter {
    pub limit: usize,
    pub in_flight: usize = 0,

    pub static fn init(limit: usize): ConcurrencyLimiter {
        return ConcurrencyLimiter { limit: if (limit == 0) 1 else limit };
    }

    pub static fn mutex(): ConcurrencyLimiter {
        return ConcurrencyLimiter { limit: 1 };
    }

    pub fn tryAcquire(*_): bool {
        if (_.in_flight >= _.limit) return false;
        _.in_flight += 1;
        return true;
    }

    pub fn release(*_) {
        if (_.in_flight > 0) _.in_flight -= 1;
    }

    pub fn available(): usize {
        return if (_.in_flight >= _.limit) 0 else _.limit - _.in_flight;
    }
}
