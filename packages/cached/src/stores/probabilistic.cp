// Stampede prevention: XFetch probabilistic early expiration & deterministic TTL jitter

import { CacheClock, CacheMetrics, secsToNanos } from "../traits.cp";
import { TtlCache } from "./ttl.cp";

// ============================================================================
// SplitMix64 PRNG — Zero-Allocation Deterministic PRNG for Jitter & XFetch
// ============================================================================

/// Fast deterministic 64-bit PRNG for TTL jitter and probabilistic early expiration.
pub struct CacheRng {
    pub state: u64,

    pub static fn seeded(seed: u64): CacheRng {
        return CacheRng {
            state: if (seed != 0) seed else 0x9e37_79b9_7f4a_7c15,
        };
    }

    pub fn nextU64(*_): u64 {
        _.state = _.state +% 0x9e37_79b9_7f4a_7c15;
        let z = _.state;
        z = (z ^ (z >> 30)) *% 0xbf58_476d_1ce4_e5b9;
        z = (z ^ (z >> 27)) *% 0x94d0_49bb_1331_11eb;
        return z ^ (z >> 31);
    }

    /// Returns a uniform `f64` in `(0.0, 1.0)`.
    pub fn nextUnitF64(*_): f64 {
        const raw = _.nextU64() >> 11;
        const val = ((raw as f64) + 0.5) / 9007199254740992.0;
        if (val <= 0.0) return 0.0000001;
        if (val >= 1.0) return 0.9999999;
        return val;
    }

    /// Returns a uniform integer in `[0, bound)`.
    pub fn nextBounded(*_, bound: u64): u64 {
        if (bound <= 1) return 0;
        return _.nextU64() % bound;
    }
}

// ============================================================================
// TtlJitter — Prevents Synchronized Thundering-Herd Expiration Storms
// ============================================================================

/// Strategy for applying random jitter to base TTLs.
pub enum JitterMode: u8 {
    /// No jitter; returns exact base TTL.
    None = 0,
    /// Adds random delta in `[0, jitter_ns]`.
    Additive = 1,
    /// Applies symmetric delta in `[-jitter_ns, +jitter_ns]`.
    Symmetric = 2,
    /// Applies percentage jitter `base * [1 - pct, 1 + pct]`.
    Percentage = 3,
}

/// Computes jittered TTLs so entries inserted in a burst do not expire simultaneously.
pub struct TtlJitter {
    pub mode: JitterMode,
    pub max_jitter_ns: i64,
    pub jitter_ratio: f64,
    pub rng: CacheRng,

    pub static fn none(): TtlJitter {
        return TtlJitter {
            mode: JitterMode.None,
            max_jitter_ns: 0,
            jitter_ratio: 0.0,
            rng: CacheRng.seeded(1),
        };
    }

    pub static fn additive(max_jitter_ns: i64, seed: u64): TtlJitter {
        return TtlJitter {
            mode: JitterMode.Additive,
            max_jitter_ns: if (max_jitter_ns > 0) max_jitter_ns else 0,
            jitter_ratio: 0.0,
            rng: CacheRng.seeded(seed),
        };
    }

    pub static fn symmetric(max_jitter_ns: i64, seed: u64): TtlJitter {
        return TtlJitter {
            mode: JitterMode.Symmetric,
            max_jitter_ns: if (max_jitter_ns > 0) max_jitter_ns else 0,
            jitter_ratio: 0.0,
            rng: CacheRng.seeded(seed),
        };
    }

    pub static fn percentage(ratio: f64, seed: u64): TtlJitter {
        const clamped = if (ratio < 0.0) 0.0 else if (ratio > 0.5) 0.5 else ratio;
        return TtlJitter {
            mode: JitterMode.Percentage,
            max_jitter_ns: 0,
            jitter_ratio: clamped,
            rng: CacheRng.seeded(seed),
        };
    }

    /// Applies configured jitter to `base_ttl_ns`, always returning >= 1 ns.
    pub fn apply(*_, base_ttl_ns: i64): i64 {
        if (base_ttl_ns <= 1 || _.mode == JitterMode.None) {
            return if (base_ttl_ns > 0) base_ttl_ns else 1;
        }
        if (_.mode == JitterMode.Additive) {
            if (_.max_jitter_ns <= 0) return base_ttl_ns;
            const delta = _.rng.nextBounded((_.max_jitter_ns as u64) + 1) as i64;
            return base_ttl_ns + delta;
        }
        if (_.mode == JitterMode.Symmetric) {
            if (_.max_jitter_ns <= 0) return base_ttl_ns;
            const span = ((_.max_jitter_ns as u64) * 2) + 1;
            const raw = _.rng.nextBounded(span) as i64;
            const res = base_ttl_ns + (raw - _.max_jitter_ns);
            return if (res > 0) res else 1;
        }
        // Percentage jitter
        const u = _.rng.nextUnitF64();
        const factor = (1.0 - _.jitter_ratio) + (2.0 * _.jitter_ratio * u);
        const scaled = ((base_ttl_ns as f64) * factor) as i64;
        return if (scaled > 0) scaled else 1;
    }
}

// ============================================================================
// XFetchEntry & XFetchCache<V> — Optimal Probabilistic Cache Stampede Prevention
// ============================================================================

/// Entry storing value alongside its recomputation cost (`compute_delta_ns`) and expiry.
pub struct XFetchEntry<V> {
    pub value: V,
    pub compute_delta_ns: i64,
    pub expires_at_ns: i64,
}

/// Decision returned by `XFetchCache.shouldRecompute()`.
pub enum XFetchDecision: u8 {
    ServeCached = 0,
    EarlyRecompute = 1,
    ColdMiss = 2,
}

/// Implements the XFetch algorithm (Vattani, Chierichetti, Lowenstein — VLDB 2015):
/// triggers early recomputation when `now - delta * beta * ln(rand()) >= expires_at`,
/// smoothly spreading recomputation across readers before hard expiration.
pub struct XFetchCache<V> {
    pub store: TtlCache<XFetchEntry<V> >,
    pub beta: f64,
    pub jitter: TtlJitter,
    pub rng: CacheRng,
    pub early_recomputes: u64,
    pub cold_misses: u64,
    pub served_hits: u64,

    pub static fn new(lifespan_ns: i64, beta: f64): XFetchCache<V> {
        return XFetchCache<V> {
            store: TtlCache<XFetchEntry<V> >.withLifespanNs(lifespan_ns),
            beta: if (beta > 0.0) beta else 1.0,
            jitter: TtlJitter.none(),
            rng: CacheRng.seeded(0x243f_6a88_85a3_08d3),
            early_recomputes: 0,
            cold_misses: 0,
            served_hits: 0,
        };
    }

    pub static fn withVirtualClock(lifespan_ns: i64, beta: f64, start_ns: i64): XFetchCache<V> {
        let c = XFetchCache<V>.new(lifespan_ns, beta);
        c.store.clock = CacheClock.virtualClock(start_ns);
        return c;
    }

    pub fn deinit(*_) {
        _.store.deinit();
    }

    pub fn advanceClockNs(*_, delta_ns: i64) {
        _.store.clock.advanceNs(delta_ns);
    }

    pub fn setJitter(*_, jitter: TtlJitter) {
        _.jitter = jitter;
    }

    /// Evaluates the XFetch condition for `entry` at `now_ns` using a fast `-ln(u)` approximation.
    pub fn shouldEarlyRefresh(*_, entry: XFetchEntry<V>, now_ns: i64): bool {
        if (now_ns >= entry.expires_at_ns) return true;
        if (entry.compute_delta_ns <= 0) return false;
        const u = _.rng.nextUnitF64();
        const neg_ln_u = 0.0 - @log(u);
        const lead_ns = ((entry.compute_delta_ns as f64) * _.beta * neg_ln_u) as i64;
        return (now_ns + lead_ns) >= entry.expires_at_ns;
    }

    /// Stores `key` -> `value` along with its measured computation duration `compute_delta_ns`.
    pub fn setMeasured(*_, key: []const u8, value: V, compute_delta_ns: i64) {
        const now_ns = _.store.clock.nowNs();
        const ttl_ns = _.jitter.apply(_.store.lifespan_ns);
        const exp_ns = now_ns + ttl_ns;
        * = _.store.setWithLifespanNs(key, XFetchEntry<V> {
            value: value,
            compute_delta_ns: if (compute_delta_ns > 0) compute_delta_ns else 1,
            expires_at_ns: exp_ns,
        }, ttl_ns);
    }

    /// Inspects `key` and returns whether to serve cached, recompute early, or handle cold miss.
    pub fn check(*_, key: []const u8): XFetchDecision {
        const now_ns = _.store.clock.nowNs();
        if (entry := _.store.get(key)) {
            if (_.shouldEarlyRefresh(entry, now_ns)) {
                _.early_recomputes += 1;
                return XFetchDecision.EarlyRecompute;
            }
            _.served_hits += 1;
            return XFetchDecision.ServeCached;
        }
        _.cold_misses += 1;
        return XFetchDecision.ColdMiss;
    }

    pub fn peekValue(key: []const u8): V? {
        if (entry := _.store.peek(key)) {
            return entry.value;
        }
        return null;
    }

    pub fn len(): usize { return _.store.len(); }
    pub fn metrics(): CacheMetrics { return _.store.metrics(); }
}
