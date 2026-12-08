// Source: crates.io/atomic-polyfill@1.0.3 (https://github.com/embassy-rs/atomic-polyfill, MIT OR Apache-2.0) | Upstream LOC: 473 -> CP LOC: 399 (84.4%)
// Portable atomic types (`AtomicBool`, `AtomicU8/16/32/64/Usize`, `AtomicI8/16/32/64/Isize`, `AtomicPtr`, `Ordering`, fences).

const std = @import("std");

pub const Ordering = enum {
    relaxed,
    release,
    acquire,
    acq_rel,
    seq_cst,
};

pub fn CompareExchangeResult(comptime T: type): type {
    return struct {
        pub ok: bool,
        pub value: T,

        pub fn isOk(): bool {
            return _.ok;
        }

        pub fn isErr(): bool {
            return !_.ok;
        }
    };
}

pub fn fence(order: Ordering) {
    let dummy = std.atomic.Value(u8).init(0);
    switch (order) {
        .relaxed => { * = dummy.rmw(.Xchg, 0, .monotonic); },
        .release => { * = dummy.rmw(.Xchg, 0, .release); },
        .acquire => { * = dummy.rmw(.Xchg, 0, .acquire); },
        .acq_rel => { * = dummy.rmw(.Xchg, 0, .acq_rel); },
        .seq_cst => { * = dummy.rmw(.Xchg, 0, .seq_cst); },
    }
}

pub fn compilerFence(order: Ordering) {
    * = order;
    asm volatile ("" ::: .{ .memory = true });
}

pub fn spinLoopHint() {
    std.atomic.spinLoopHint();
}

pub struct AtomicBool {
    pub inner: std.atomic.Value(bool),

    pub static fn init(v: bool): AtomicBool {
        return AtomicBool{ .inner = std.atomic.Value(bool).init(v) };
    }

    pub fn load(order: Ordering): bool {
        return switch (order) {
            .relaxed => _.inner.load(.monotonic),
            .acquire => _.inner.load(.acquire),
            else => _.inner.load(.seq_cst),
        };
    }

    pub fn store(*_, val: bool, order: Ordering) {
        switch (order) {
            .relaxed => _.inner.store(val, .monotonic),
            .release => _.inner.store(val, .release),
            else => _.inner.store(val, .seq_cst),
        }
    }

    pub fn swap(*_, val: bool, order: Ordering): bool {
        return switch (order) {
            .relaxed => _.inner.swap(val, .monotonic),
            .release => _.inner.swap(val, .release),
            .acquire => _.inner.swap(val, .acquire),
            .acq_rel => _.inner.swap(val, .acq_rel),
            .seq_cst => _.inner.swap(val, .seq_cst),
        };
    }

    pub fn compareExchange(*_, current: bool, new_val: bool, success: Ordering, failure: Ordering): CompareExchangeResult(bool) {
        * = success;
        * = failure;
        if (prev := _.inner.cmpxchgStrong(current, new_val, .seq_cst, .seq_cst)) {
            return CompareExchangeResult(bool){ .ok = false, .value = prev };
        }
        return CompareExchangeResult(bool){ .ok = true, .value = current };
    }

    pub fn compareExchangeWeak(*_, current: bool, new_val: bool, success: Ordering, failure: Ordering): CompareExchangeResult(bool) {
        * = success;
        * = failure;
        if (prev := _.inner.cmpxchgWeak(current, new_val, .seq_cst, .seq_cst)) {
            return CompareExchangeResult(bool){ .ok = false, .value = prev };
        }
        return CompareExchangeResult(bool){ .ok = true, .value = current };
    }

    pub fn fetchAnd(*_, val: bool, order: Ordering): bool {
        const cur = _.load(.seq_cst);
        * = _.swap(cur and val, order);
        return cur;
    }

    pub fn fetchNand(*_, val: bool, order: Ordering): bool {
        const cur = _.load(.seq_cst);
        * = _.swap(!(cur and val), order);
        return cur;
    }

    pub fn fetchOr(*_, val: bool, order: Ordering): bool {
        const cur = _.load(.seq_cst);
        * = _.swap(cur or val, order);
        return cur;
    }

    pub fn fetchXor(*_, val: bool, order: Ordering): bool {
        const cur = _.load(.seq_cst);
        * = _.swap(cur != val, order);
        return cur;
    }

    pub fn intoInner(): bool {
        return _.inner.raw;
    }
}

pub fn AtomicInt(comptime T: type): type {
    return struct {
        pub inner: std.atomic.Value(T),

        pub static fn init(v: T): @This() {
            return .{ .inner = std.atomic.Value(T).init(v) };
        }

        pub fn load(order: Ordering): T {
            return switch (order) {
                .relaxed => _.inner.load(.monotonic),
                .acquire => _.inner.load(.acquire),
                else => _.inner.load(.seq_cst),
            };
        }

        pub fn store(*_, val: T, order: Ordering) {
            switch (order) {
                .relaxed => _.inner.store(val, .monotonic),
                .release => _.inner.store(val, .release),
                else => _.inner.store(val, .seq_cst),
            }
        }

        pub fn swap(*_, val: T, order: Ordering): T {
            return switch (order) {
                .relaxed => _.inner.swap(val, .monotonic),
                .release => _.inner.swap(val, .release),
                .acquire => _.inner.swap(val, .acquire),
                .acq_rel => _.inner.swap(val, .acq_rel),
                .seq_cst => _.inner.swap(val, .seq_cst),
            };
        }

        pub fn compareExchange(*_, current: T, new_val: T, success: Ordering, failure: Ordering): CompareExchangeResult(T) {
            * = success;
            * = failure;
            if (prev := _.inner.cmpxchgStrong(current, new_val, .seq_cst, .seq_cst)) {
                return CompareExchangeResult(T){ .ok = false, .value = prev };
            }
            return CompareExchangeResult(T){ .ok = true, .value = current };
        }

        pub fn compareExchangeWeak(*_, current: T, new_val: T, success: Ordering, failure: Ordering): CompareExchangeResult(T) {
            * = success;
            * = failure;
            if (prev := _.inner.cmpxchgWeak(current, new_val, .seq_cst, .seq_cst)) {
                return CompareExchangeResult(T){ .ok = false, .value = prev };
            }
            return CompareExchangeResult(T){ .ok = true, .value = current };
        }

        pub fn fetchAdd(*_, val: T, order: Ordering): T {
            return switch (order) {
                .relaxed => _.inner.fetchAdd(val, .monotonic),
                .release => _.inner.fetchAdd(val, .release),
                .acquire => _.inner.fetchAdd(val, .acquire),
                .acq_rel => _.inner.fetchAdd(val, .acq_rel),
                .seq_cst => _.inner.fetchAdd(val, .seq_cst),
            };
        }

        pub fn fetchSub(*_, val: T, order: Ordering): T {
            return switch (order) {
                .relaxed => _.inner.fetchSub(val, .monotonic),
                .release => _.inner.fetchSub(val, .release),
                .acquire => _.inner.fetchSub(val, .acquire),
                .acq_rel => _.inner.fetchSub(val, .acq_rel),
                .seq_cst => _.inner.fetchSub(val, .seq_cst),
            };
        }

        pub fn fetchAnd(*_, val: T, order: Ordering): T {
            return switch (order) {
                .relaxed => _.inner.rmw(.And, val, .monotonic),
                .release => _.inner.rmw(.And, val, .release),
                .acquire => _.inner.rmw(.And, val, .acquire),
                .acq_rel => _.inner.rmw(.And, val, .acq_rel),
                .seq_cst => _.inner.rmw(.And, val, .seq_cst),
            };
        }

        pub fn fetchNand(*_, val: T, order: Ordering): T {
            return switch (order) {
                .relaxed => _.inner.rmw(.Nand, val, .monotonic),
                .release => _.inner.rmw(.Nand, val, .release),
                .acquire => _.inner.rmw(.Nand, val, .acquire),
                .acq_rel => _.inner.rmw(.Nand, val, .acq_rel),
                .seq_cst => _.inner.rmw(.Nand, val, .seq_cst),
            };
        }

        pub fn fetchOr(*_, val: T, order: Ordering): T {
            return switch (order) {
                .relaxed => _.inner.rmw(.Or, val, .monotonic),
                .release => _.inner.rmw(.Or, val, .release),
                .acquire => _.inner.rmw(.Or, val, .acquire),
                .acq_rel => _.inner.rmw(.Or, val, .acq_rel),
                .seq_cst => _.inner.rmw(.Or, val, .seq_cst),
            };
        }

        pub fn fetchXor(*_, val: T, order: Ordering): T {
            return switch (order) {
                .relaxed => _.inner.rmw(.Xor, val, .monotonic),
                .release => _.inner.rmw(.Xor, val, .release),
                .acquire => _.inner.rmw(.Xor, val, .acquire),
                .acq_rel => _.inner.rmw(.Xor, val, .acq_rel),
                .seq_cst => _.inner.rmw(.Xor, val, .seq_cst),
            };
        }

        pub fn fetchMax(*_, val: T, order: Ordering): T {
            return switch (order) {
                .relaxed => _.inner.rmw(.Max, val, .monotonic),
                .release => _.inner.rmw(.Max, val, .release),
                .acquire => _.inner.rmw(.Max, val, .acquire),
                .acq_rel => _.inner.rmw(.Max, val, .acq_rel),
                .seq_cst => _.inner.rmw(.Max, val, .seq_cst),
            };
        }

        pub fn fetchMin(*_, val: T, order: Ordering): T {
            return switch (order) {
                .relaxed => _.inner.rmw(.Min, val, .monotonic),
                .release => _.inner.rmw(.Min, val, .release),
                .acquire => _.inner.rmw(.Min, val, .acquire),
                .acq_rel => _.inner.rmw(.Min, val, .acq_rel),
                .seq_cst => _.inner.rmw(.Min, val, .seq_cst),
            };
        }

        pub fn fetchUpdate(
            *_,
            set_order: Ordering,
            fetch_order: Ordering,
            ctx: anytype,
            f: *const fn (@TypeOf(ctx), T) T?,
        ): CompareExchangeResult(T) {
            let prev = _.load(fetch_order);
            while (true) {
                if (next := f(ctx, prev)) {
                    const res = _.compareExchangeWeak(prev, next, set_order, fetch_order);
                    if (res.ok) return CompareExchangeResult(T){ .ok = true, .value = prev };
                    prev = res.value;
                } else {
                    return CompareExchangeResult(T){ .ok = false, .value = prev };
                }
            }
        }

        pub fn intoInner(): T {
            return _.inner.raw;
        }
    };
}

pub fn AtomicPtr(comptime T: type): type {
    return struct {
        pub inner: std.atomic.Value((*T)?),

        pub static fn init(p: (*T)?): @This() {
            return .{ .inner = std.atomic.Value((*T)?).init(p) };
        }

        pub fn load(order: Ordering): (*T)? {
            return switch (order) {
                .relaxed => _.inner.load(.monotonic),
                .acquire => _.inner.load(.acquire),
                else => _.inner.load(.seq_cst),
            };
        }

        pub fn store(*_, ptr_val: (*T)?, order: Ordering) {
            switch (order) {
                .relaxed => _.inner.store(ptr_val, .monotonic),
                .release => _.inner.store(ptr_val, .release),
                else => _.inner.store(ptr_val, .seq_cst),
            }
        }

        pub fn swap(*_, ptr_val: (*T)?, order: Ordering): (*T)? {
            return switch (order) {
                .relaxed => _.inner.swap(ptr_val, .monotonic),
                .release => _.inner.swap(ptr_val, .release),
                .acquire => _.inner.swap(ptr_val, .acquire),
                .acq_rel => _.inner.swap(ptr_val, .acq_rel),
                .seq_cst => _.inner.swap(ptr_val, .seq_cst),
            };
        }

        pub fn compareExchange(*_, current: (*T)?, new_val: (*T)?, success: Ordering, failure: Ordering): CompareExchangeResult((*T)?) {
            * = success;
            * = failure;
            if (prev := _.inner.cmpxchgStrong(current, new_val, .seq_cst, .seq_cst)) {
                return CompareExchangeResult((*T)?){ .ok = false, .value = prev };
            }
            return CompareExchangeResult((*T)?){ .ok = true, .value = current };
        }

        pub fn compareExchangeWeak(*_, current: (*T)?, new_val: (*T)?, success: Ordering, failure: Ordering): CompareExchangeResult((*T)?) {
            * = success;
            * = failure;
            if (prev := _.inner.cmpxchgWeak(current, new_val, .seq_cst, .seq_cst)) {
                return CompareExchangeResult((*T)?){ .ok = false, .value = prev };
            }
            return CompareExchangeResult((*T)?){ .ok = true, .value = current };
        }

        pub fn intoInner(): (*T)? {
            return _.inner.raw;
        }
    };
}

pub const AtomicU8 = AtomicInt(u8);
pub const AtomicU16 = AtomicInt(u16);
pub const AtomicU32 = AtomicInt(u32);
pub const AtomicU64 = AtomicInt(u64);
pub const AtomicUsize = AtomicInt(usize);
pub const AtomicI8 = AtomicInt(i8);
pub const AtomicI16 = AtomicInt(i16);
pub const AtomicI32 = AtomicInt(i32);
pub const AtomicI64 = AtomicInt(i64);
pub const AtomicIsize = AtomicInt(isize);

pub fn atomicBitSetU32(target: *AtomicU32, bit_index: u5, order: Ordering): bool {
    const mask: u32 = @as(u32, 1) << bit_index;
    const prev = target.fetchOr(mask, order);
    return (prev & mask) != 0;
}

pub fn atomicBitClearU32(target: *AtomicU32, bit_index: u5, order: Ordering): bool {
    const mask: u32 = @as(u32, 1) << bit_index;
    const prev = target.fetchAnd(~mask, order);
    return (prev & mask) != 0;
}

pub fn atomicBitToggleU32(target: *AtomicU32, bit_index: u5, order: Ordering): bool {
    const mask: u32 = @as(u32, 1) << bit_index;
    const prev = target.fetchXor(mask, order);
    return (prev & mask) != 0;
}

pub fn atomicSaturatingAddU32(target: *AtomicU32, delta: u32): u32 {
    let cur = target.load(.acquire);
    while (true) {
        const next = cur +| delta;
        const res = target.compareExchangeWeak(cur, next, .acq_rel, .acquire);
        if (res.ok) return cur;
        cur = res.value;
    }
}

pub fn atomicSaturatingSubU32(target: *AtomicU32, delta: u32): u32 {
    let cur = target.load(.acquire);
    while (true) {
        const next = cur -| delta;
        const res = target.compareExchangeWeak(cur, next, .acq_rel, .acquire);
        if (res.ok) return cur;
        cur = res.value;
    }
}

pub fn atomicAcquireFlag(flag: *AtomicBool): bool {
    return flag.compareExchange(false, true, .acquire, .relaxed).ok;
}

pub fn atomicReleaseFlag(flag: *AtomicBool) {
    flag.store(false, .release);
}
