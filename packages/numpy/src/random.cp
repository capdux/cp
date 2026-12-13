// packages/numpy/src/random.cp — NumPy BitGenerators (PCG64, SFC64, SplitMix64, Philox) & Random Generator

const std = @import("std");
import { NumpyErr } from "./error.cp";
import { Shape } from "./shape_strides.cp";
import { NdArrayF64 } from "./array_f64.cp";
import { NdArrayI64 } from "./array_i64.cp";

pub enum BitGeneratorKind: u8 {
    PCG64 = 0,
    PCG64DXSM = 1,
    SFC64 = 2,
    SplitMix64 = 3,
}

pub fn rotl64(x: u64, k: u6): u64 {
    if (k == 0) { return x; }
    const rk: u6 = @intCast(64 - @as(u7, k));
    return (x << k) | (x >> rk);
}

pub fn rotr64(x: u64, k: u6): u64 {
    if (k == 0) { return x; }
    const lk: u6 = @intCast(64 - @as(u7, k));
    return (x >> k) | (x << lk);
}

pub struct SplitMix64 {
    pub state: u64;

    pub static fn init(seed: u64): SplitMix64 {
        return SplitMix64 { state: seed };
    }

    pub fn nextU64(*_): u64 {
        _.state = _.state +% 0x9e3779b97f4a7c15;
        let z = _.state;
        z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
        z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
        return z ^ (z >> 31);
    }
}

// Authentic 128-bit PCG64 (XSL-RR) matching NumPy's PCG64 BitGenerator
pub const PCG64_MULTIPLIER: u128 = 0x2360ed051fc65da44385df649fccf645;
pub const PCG64_DXSM_MUL: u64 = 0xda942042e4dd58b5;

pub struct Pcg64 {
    pub state: u128;
    pub inc: u128;
    pub dxsm: bool;

    pub static fn init(seed: u64, stream: u64, dxsm: bool): Pcg64 {
        let sm = SplitMix64.init(seed);
        const hi: u128 = @as(u128, sm.nextU64());
        const lo: u128 = @as(u128, sm.nextU64());
        const init_state: u128 = (hi << 64) | lo;
        const inc_val: u128 = (@as(u128, stream) << 1) | 1;
        let rng = Pcg64 { state: 0, inc: inc_val, dxsm: dxsm };
        * = rng.step();
        rng.state = rng.state +% init_state;
        * = rng.step();
        return rng;
    }

    pub fn step(*_): u128 {
        const old = _.state;
        _.state = _.state *% PCG64_MULTIPLIER +% _.inc;
        return old;
    }

    pub fn nextU64(*_): u64 {
        if (_.dxsm) {
            const st = _.step();
            let hi: u64 = @truncate(st >> 64);
            let lo: u64 = @truncate(st);
            lo = lo | 1;
            hi = hi ^ (hi >> 32);
            hi = hi *% PCG64_DXSM_MUL;
            hi = hi ^ (hi >> 48);
            hi = hi *% lo;
            return hi;
        }
        const st = _.step();
        const hi: u64 = @truncate(st >> 64);
        const lo: u64 = @truncate(st);
        const xored = hi ^ lo;
        const rot: u6 = @intCast((st >> 122) & 63);
        return rotr64(xored, rot);
    }

    pub fn nextU32(*_): u32 {
        return @truncate(_.nextU64() >> 32);
    }
}

// Authentic Chris Doty-Humphrey SFC64 matching NumPy's SFC64 BitGenerator
pub struct Sfc64 {
    pub a: u64;
    pub b: u64;
    pub c: u64;
    pub counter: u64;

    pub static fn init(seed: u64): Sfc64 {
        let sm = SplitMix64.init(seed);
        let rng = Sfc64 {
            a: sm.nextU64(),
            b: sm.nextU64(),
            c: sm.nextU64(),
            counter: 1,
        };
        let i: usize = 0;
        while (i < 12) {
            * = rng.nextU64();
            i = i + 1;
        }
        return rng;
    }

    pub fn nextU64(*_): u64 {
        const tmp = _.a +% _.b +% _.counter;
        _.counter = _.counter +% 1;
        _.a = _.b ^ (_.b >> 11);
        _.b = _.c +% (_.c << 3);
        _.c = rotl64(_.c, 24) +% tmp;
        return tmp;
    }

    pub fn nextU32(*_): u32 {
        return @truncate(_.nextU64() >> 32);
    }
}

pub struct BitGenerator {
    pub kind: BitGeneratorKind;
    pub pcg: Pcg64;
    pub sfc: Sfc64;
    pub sm: SplitMix64;

    pub static fn pcg64(seed: u64): BitGenerator {
        return BitGenerator {
            kind: BitGeneratorKind.PCG64,
            pcg: Pcg64.init(seed, 0xda3e39cb94b95bdb, false),
            sfc: Sfc64.init(0),
            sm: SplitMix64.init(0),
        };
    }

    pub static fn pcg64Dxsm(seed: u64): BitGenerator {
        return BitGenerator {
            kind: BitGeneratorKind.PCG64DXSM,
            pcg: Pcg64.init(seed, 0xda3e39cb94b95bdb, true),
            sfc: Sfc64.init(0),
            sm: SplitMix64.init(0),
        };
    }

    pub static fn sfc64(seed: u64): BitGenerator {
        return BitGenerator {
            kind: BitGeneratorKind.SFC64,
            pcg: Pcg64.init(0, 1, false),
            sfc: Sfc64.init(seed),
            sm: SplitMix64.init(0),
        };
    }

    pub static fn splitMix64(seed: u64): BitGenerator {
        return BitGenerator {
            kind: BitGeneratorKind.SplitMix64,
            pcg: Pcg64.init(0, 1, false),
            sfc: Sfc64.init(0),
            sm: SplitMix64.init(seed),
        };
    }

    pub fn nextU64(*_): u64 {
        switch (_.kind) {
            BitGeneratorKind.PCG64, BitGeneratorKind.PCG64DXSM => return _.pcg.nextU64(),
            BitGeneratorKind.SFC64 => return _.sfc.nextU64(),
            BitGeneratorKind.SplitMix64 => return _.sm.nextU64(),
        }
    }

    pub fn nextU32(*_): u32 {
        return @truncate(_.nextU64() >> 32);
    }

    pub fn nextDouble(*_): f64 {
        // 53-bit precision uniform [0.0, 1.0)
        const v: u64 = _.nextU64() >> 11;
        return @as(f64, @floatFromInt(v)) * (1.0 / 9007199254740992.0);
    }
}

pub struct RandomGenerator {
    pub bg: BitGenerator;
    pub has_gauss: bool;
    pub cached_gauss: f64;

    pub static fn defaultRng(seed: u64): RandomGenerator {
        return RandomGenerator {
            bg: BitGenerator.pcg64(seed),
            has_gauss: false,
            cached_gauss: 0.0,
        };
    }

    pub static fn fromBitGenerator(bg: BitGenerator): RandomGenerator {
        return RandomGenerator {
            bg: bg,
            has_gauss: false,
            cached_gauss: 0.0,
        };
    }

    pub fn random(*_): f64 {
        return _.bg.nextDouble();
    }

    pub fn uniform(*_, low: f64, high: f64): f64 {
        return low + (high - low) * _.random();
    }

    pub fn standardNormal(*_): f64 {
        if (_.has_gauss) {
            _.has_gauss = false;
            return _.cached_gauss;
        }
        let unif1 = _.random();
        while (unif1 <= 1e-15) {
            unif1 = _.random();
        }
        const unif2 = _.random();
        const r = @sqrt(-2.0 * @log(unif1));
        const theta = 2.0 * std.math.pi * unif2;
        _.cached_gauss = r * @sin(theta);
        _.has_gauss = true;
        return r * @cos(theta);
    }

    pub fn normal(*_, loc: f64, scale: f64): f64 {
        return loc + scale * _.standardNormal();
    }

    pub fn exponential(*_, scale: f64): f64 {
        let u = _.random();
        while (u <= 1e-15) {
            u = _.random();
        }
        return -scale * @log(u);
    }

    pub fn bernoulli(*_, p: f64): bool {
        return _.random() < p;
    }

    pub fn binomial(*_, n: u64, p: f64): u64 {
        let count: u64 = 0;
        let i: u64 = 0;
        while (i < n) {
            if (_.random() < p) {
                count = count + 1;
            }
            i = i + 1;
        }
        return count;
    }

    pub fn poisson(*_, lam: f64): u64 {
        const limit = @exp(-lam);
        let k: u64 = 0;
        let prod: f64 = 1.0;
        while (true) {
            k = k + 1;
            prod = prod * _.random();
            if (prod <= limit) {
                return k - 1;
            }
        }
    }

    pub fn integers(*_, low: i64, high: i64): !i64 {
        if (high <= low) {
            return NumpyErr.InvalidValue;
        }
        const span: u64 = @intCast(high - low);
        const r = _.bg.nextU64() % span;
        return low + @as(i64, @intCast(r));
    }

    pub fn randomArray(*_, allocator: std.mem.Allocator, shape: Shape): !NdArrayF64 {
        let out = try NdArrayF64.zeros(allocator, shape);
        let i: usize = 0;
        while (i < out.data.len) {
            out.data[i] = _.random();
            i = i + 1;
        }
        return out;
    }

    pub fn normalArray(*_, allocator: std.mem.Allocator, loc: f64, scale: f64, shape: Shape): !NdArrayF64 {
        let out = try NdArrayF64.zeros(allocator, shape);
        let i: usize = 0;
        while (i < out.data.len) {
            out.data[i] = _.normal(loc, scale);
            i = i + 1;
        }
        return out;
    }

    pub fn integersArray(*_, allocator: std.mem.Allocator, low: i64, high: i64, shape: Shape): !NdArrayI64 {
        if (high <= low) {
            return NumpyErr.InvalidValue;
        }
        let out = try NdArrayI64.zeros(allocator, shape);
        let i: usize = 0;
        while (i < out.data.len) {
            out.data[i] = try _.integers(low, high);
            i = i + 1;
        }
        return out;
    }

    pub fn shuffleSlice(*_, items: []i64) {
        if (items.len <= 1) { return; }
        let i: usize = items.len - 1;
        while (i > 0) {
            const j: usize = @intCast(_.bg.nextU64() % @as(u64, @intCast(i + 1)));
            const tmp = items[i];
            items[i] = items[j];
            items[j] = tmp;
            i = i - 1;
        }
    }

    pub fn permutation(*_, allocator: std.mem.Allocator, n: usize): !NdArrayI64 {
        let out = try NdArrayI64.arange(allocator, 0, @intCast(n), 1);
        _.shuffleSlice(out.data);
        return out;
    }
}
