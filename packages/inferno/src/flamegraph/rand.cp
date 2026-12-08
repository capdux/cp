// packages/inferno/src/flamegraph/rand.cp
// Deterministic XorShift64 PRNG for flamegraph color jitter,
// mirroring `inferno::flamegraph::rand`.

/// 64-bit XorShift PRNG matching `inferno::flamegraph::rand::XorShift64`.
pub struct XorShift64 {
    pub a: u64,

    pub static fn init(seed: u64): XorShift64 {
        return XorShift64 { a: seed };
    }

    pub fn next(*_): u64 {
        let x = _.a;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        _.a = x;
        return x;
    }

    /// Returns a uniform `f64` in `[0.0, 1.0)` using the top 53 bits.
    pub fn nextF64(*_): f64 {
        return sampleUniform(_.next());
    }

    /// Returns a uniform `f32` in `[0.0, 1.0)`.
    pub fn nextF32(*_): f32 {
        return _.nextF64() as f32;
    }
}

/// Convert a 64-bit random integer into a uniform `[0.0, 1.0)` double (53-bit precision).
pub fn sampleUniform(value: u64): f64 {
    const precision: u6 = 53;
    const shift_amt: u6 = 11;
    const scale: f64 = 1.0 / @as(f64, @floatFromInt(@as(u64, 1) << precision));
    const shifted = value >> shift_amt;
    return scale * @as(f64, @floatFromInt(shifted));
}
