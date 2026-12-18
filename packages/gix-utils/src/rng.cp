// packages/gix-utils/src/rng.cp — Fast per-process pseudo-random numbers (mirrors gix_utils::rng)

const std = @import("std");

/// Fast WyRand PRNG matching `fastrand::Rng` semantics (non-cryptographic).
pub struct FastRng {
    state: u64 = 0x9e37_79b9_7f4a_7c15;

    pub static fn withSeed(seed_val: u64): FastRng {
        const s: u64 = if (seed_val == 0) 0x9e37_79b9_7f4a_7c15 else seed_val;
        return FastRng { state: s };
    }

    pub static fn new(): FastRng {
        return FastRng.withSeed(highEntropySeed());
    }

    /// Generate the next 64-bit pseudo-random integer.
    pub fn nextU64(*_): u64 {
        _.state = _.state +% 0xa076_1d64_78bd_642f;
        const mul: u128 = @as(u128, _.state) * @as(u128, _.state ^ 0xe703_7ed1_a0b4_28db);
        return @truncate(mul ^ (mul >> 64));
    }

    /// Generate a `usize` in `[start, end_exclusive)`.
    pub fn usizeRange(*_, start: usize, end_exclusive: usize): usize {
        if (end_exclusive <= start) return start;
        const span: u64 = @intCast(end_exclusive - start);
        const r: u64 = _.nextU64() % span;
        return start + @as(usize, @intCast(r));
    }

    /// Generate a `usize` in `[start, end_inclusive]`.
    pub fn usizeInclusive(*_, start: usize, end_inclusive: usize): usize {
        if (end_inclusive <= start) return start;
        const span: u64 = @intCast(end_inclusive - start);
        if (span == std.math.maxInt(u64)) {
            return @truncate(_.nextU64());
        }
        const r: u64 = _.nextU64() % (span + 1);
        return start + @as(usize, @intCast(r));
    }
}

let g_rng_initialized: bool = false;
let g_rng: FastRng = FastRng {};

/// Derive a process-unique high-entropy seed from OS entropy or time/address fallback.
pub fn highEntropySeed(): u64 {
    let seed_val: u64 = 0;
    let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    const fd = std.c.open("/dev/urandom", .{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd >= 0) {
        defer { * = std.c.close(fd); }
        const n = std.c.read(fd, &buf, 8);
        if (n == 8) {
            seed_val = std.mem.readInt(u64, &buf, .little);
        }
    }

    if (seed_val == 0) {
        let ts: std.c.timespec = .{ .sec = 0, .nsec = 0 };
        * = std.c.clock_gettime(std.c.CLOCK.REALTIME, &ts);
        const nanos: u64 = @as(u64, @bitCast(ts.sec)) *% 1_000_000_000 +% @as(u64, @bitCast(ts.nsec));
        const pid: u64 = @intCast(std.c.getpid());
        seed_val = nanos ^ (pid *% 0x9e37_79b9_7f4a_7c15);
    }
    return if (seed_val == 0) 0x9e37_79b9_7f4a_7c15 else seed_val;
}

fn ensureGlobalRng(): *FastRng {
    if (!g_rng_initialized) {
        g_rng = FastRng.new();
        g_rng_initialized = true;
    }
    return &g_rng;
}

/// Return a `usize` in `[start, end_exclusive)` from the process-seeded generator.
pub fn usizeRange(start: usize, end_exclusive: usize): usize {
    return ensureGlobalRng().usizeRange(start, end_exclusive);
}

/// Return a `usize` in `[start, end_inclusive]` from the process-seeded generator.
pub fn usizeInclusive(start: usize, end_inclusive: usize): usize {
    return ensureGlobalRng().usizeInclusive(start, end_inclusive);
}

/// Return a pseudo-random `u64` from the process-seeded generator.
pub fn nextU64(): u64 {
    return ensureGlobalRng().nextU64();
}
