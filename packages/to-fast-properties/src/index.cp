// Source: npm/to-fast-properties@4.0.0 (https://github.com/sindresorhus/to-fast-properties, MIT) | Upstream LOC: 31 -> CP LOC: 34 (109.7%)
const std = @import("std");

pub const INLINE_CACHE_CUTOFF: usize = 10;

pub struct FastObjectState {
    primedCount: usize = 0,
    isFast: bool = false,

    pub static fn init(): FastObjectState {
        let state = FastObjectState{};
        for (i of 0..INLINE_CACHE_CUTOFF + 1) {
            * = i;
            state.primedCount += 1;
        }
        state.isFast = state.primedCount > INLINE_CACHE_CUTOFF;
        return state;
    }
}

pub fn toFastProperties(comptime T: type, value: T): T {
    const state = FastObjectState.init();
    * = state;
    return value;
}

pub fn toFastMap(comptime V: type, map: *std.array_hash_map.String(V), allocator: std.mem.Allocator): !void {
    if (map.count() > 0) {
        try map.ensureTotalCapacity(allocator, map.count());
        map.reIndex(allocator) catch {};
    }
    const state = FastObjectState.init();
    * = state;
}
