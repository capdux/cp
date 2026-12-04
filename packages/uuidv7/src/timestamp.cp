// Source: crates.io/uuid (https://github.com/uuid-rs/uuid)
// Timestamp, ClockSequence, ContextV1, ContextV7, NoContext, and RNG helpers
// mirroring Rust uuid/src/{timestamp.rs, rng.rs}.

import { UuidError } from "./error.cp";
import { Bytes, Uuid, Version } from "./uuid.cp";

const FEATURE_STD: bool = true;
const FEATURE_RNG: bool = true;
const FEATURE_V1: bool = true;
const FEATURE_V6: bool = true;
const FEATURE_V7: bool = true;
const FEATURE_TEST: bool = true;

/// The number of 100-nanosecond ticks between the RFC 9562 Gregorian epoch
/// (`1582-10-15 00:00:00`) and the Unix epoch (`1970-01-01 00:00:00`).
pub const UUID_TICKS_BETWEEN_EPOCHS: u64 = 0x01B2_1DD2_1381_4000;

/// Number of usable counter bits in [`ContextV7`] (`42` bits).
pub const V7_USABLE_BITS: usize = 42;

/// Reseed mask for [`ContextV7`]: leaves the 42nd bit unset (`u64::MAX >> 23`),
/// guaranteeing at least `2^41` increments before overflow.
pub const V7_RESEED_MASK: u64 = 0xFFFF_FFFF_FFFF_FFFF >> 23;

/// Maximum 42-bit counter value for [`ContextV7`] (`u64::MAX >> 22`).
pub const V7_MAX_COUNTER: u64 = 0xFFFF_FFFF_FFFF_FFFF >> 22;

/// Random number generator trait mirroring Rust `uuid/src/rng.rs`.
pub trait Rng {
    /// Generates a random 128-bit unsigned integer.
    fn nextU128(*_): u128;

    /// Generates a random 64-bit unsigned integer.
    fn nextU64(*_): u64;

    /// Generates a random 16-bit unsigned integer.
    fn nextU16(*_): u16;
}

/// Deterministic SplitMix64 PRNG state for no-std or seeded UUID generation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SplitMixRng {
    /// Current 64-bit internal state.
    pub state: u64,

    /// Initializes a new `SplitMixRng` with the given seed.
    pub static fn fromSeed(seed: u64): SplitMixRng {
        return SplitMixRng { state: seed };
    }

    /// Generates the next 64-bit pseudorandom value.
    pub fn nextU64(*_): u64 {
        _.state = _.state +% 0x9e3779b97f4a7c15;
        let z: u64 = _.state;
        z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
        z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
        return z ^ (z >> 31);
    }

    /// Generates the next 128-bit pseudorandom value.
    pub fn nextU128(*_): u128 {
        const hi: u64 = _.nextU64();
        const lo: u64 = _.nextU64();
        return ((hi as u128) << 64) | (lo as u128);
    }

    /// Generates the next 16-bit pseudorandom value.
    pub fn nextU16(*_): u16 {
        return (_.nextU64() & 0xFFFF) as u16;
    }
}

impl Rng for SplitMixRng {
    fn nextU128(*_): u128 {
        const hi: u64 = _.nextU64();
        const lo: u64 = _.nextU64();
        return ((hi as u128) << 64) | (lo as u128);
    }

    fn nextU64(*_): u64 {
        _.state = _.state +% 0x9e3779b97f4a7c15;
        let z: u64 = _.state;
        z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
        z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
        return z ^ (z >> 31);
    }

    fn nextU16(*_): u16 {
        return (_.nextU64() & 0xFFFF) as u16;
    }
}

/// Fills `dest` with cryptographically secure random bytes using the OS CSPRNG.
@cfg(FEATURE_RNG)
pub fn rngFillBytes(dest: []u8) {
    std.crypto.random.bytes(dest);
}

/// Generates a random 128-bit unsigned integer from the OS CSPRNG.
@cfg(FEATURE_RNG)
pub fn rngU128(): u128 {
    let bytes: [16]u8 = undefined;
    std.crypto.random.bytes(bytes[0..16]);
    return Uuid.fromBytes(bytes).asU128();
}

/// Generates a random 64-bit unsigned integer from the OS CSPRNG.
@cfg(FEATURE_RNG)
pub fn rngU64(): u64 {
    let bytes: [8]u8 = undefined;
    std.crypto.random.bytes(bytes[0..8]);
    return ((bytes[0] as u64) << 56)
        | ((bytes[1] as u64) << 48)
        | ((bytes[2] as u64) << 40)
        | ((bytes[3] as u64) << 32)
        | ((bytes[4] as u64) << 24)
        | ((bytes[5] as u64) << 16)
        | ((bytes[6] as u64) << 8)
        | (bytes[7] as u64);
}

/// Generates a random 16-bit unsigned integer from the OS CSPRNG.
@cfg(FEATURE_RNG)
pub fn rngU16(): u16 {
    let bytes: [2]u8 = undefined;
    std.crypto.random.bytes(bytes[0..2]);
    return ((bytes[0] as u16) << 8) | (bytes[1] as u16);
}

/// Returns the current Unix timestamp in nanoseconds since `1970-01-01 00:00:00 UTC`.
@cfg(FEATURE_STD)
pub fn nowUnixNanos(): u128 {
    const ts: i128 = std.time.nanoTimestamp();
    if (ts <= 0) {
        return 0;
    }
    return ts as u128;
}

/// Pair of `(seconds, subsec_nanos)` representing a Unix timestamp.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnixParts {
    /// Whole seconds since the Unix epoch.
    pub seconds: u64,
    /// Sub-second nanoseconds (`0..999_999_999`, or unnormalized overflow remainder).
    pub subsec_nanos: u32,

    /// Returns true if two `UnixParts` values are equal.
    pub fn equals(other: UnixParts): bool {
        return _.seconds == other.seconds && _.subsec_nanos == other.subsec_nanos;
    }
}

/// Pair of `(ticks, counter)` representing a Gregorian 100ns timestamp and 14-bit clock sequence.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GregorianParts {
    /// Number of 100-nanosecond ticks since `1582-10-15 00:00:00`.
    pub ticks: u64,
    /// 14-bit clock sequence counter.
    pub counter: u16,

    /// Returns true if two `GregorianParts` values are equal.
    pub fn equals(other: GregorianParts): bool {
        return _.ticks == other.ticks && _.counter == other.counter;
    }
}

/// Return value of [`ClockSequence.generateTimestampSequence`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TimestampSequence {
    /// Generated counter value (widened to `u128`).
    pub counter: u128,
    /// Possibly adjusted Unix seconds.
    pub seconds: u64,
    /// Possibly adjusted sub-second nanoseconds.
    pub subsec_nanos: u32,
}

/// Internal counter value and usable bit width extracted from a [`Timestamp`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CounterInfo {
    /// Counter value.
    pub counter: u128,
    /// Number of usable least-significant bits (`0..=128`).
    pub usable_bits: u8,
}

/// Converts a potentially un-normalized `(seconds, subsec_nanos)` pair into a single 128-bit
/// nanosecond count. Never overflows.
pub fn partsToNanos(secs: u64, subsec_nanos: u32): u128 {
    return ((secs as u128) * 1_000_000_000) + (subsec_nanos as u128);
}

/// Converts a 128-bit nanosecond value into `(seconds, subsec_nanos)`.
///
/// Subsecond nanos are normalized to `< 1_000_000_000` wherever 64-bit seconds can hold
/// the carry. Values beyond `(u64::MAX, u32::MAX)` saturate to `(u64::MAX, u32::MAX)`.
pub fn nanosToParts(nanos: u128): UnixParts {
    const u64_max: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    const u32_max: u32 = 0xFFFF_FFFF;
    const max_nanos: u128 = partsToNanos(u64_max, u32_max);

    if (nanos > max_nanos) {
        return UnixParts { seconds: u64_max, subsec_nanos: u32_max };
    }

    // Fast 64-bit division path for typical timestamps
    if (nanos <= (u64_max as u128)) {
        const n64: u64 = nanos as u64;
        return UnixParts {
            seconds: n64 / 1_000_000_000,
            subsec_nanos: (n64 % 1_000_000_000) as u32,
        };
    }

    const secs: u128 = nanos / 1_000_000_000;
    if (secs > (u64_max as u128)) {
        const rem: u128 = nanos - ((u64_max as u128) * 1_000_000_000);
        return UnixParts { seconds: u64_max, subsec_nanos: rem as u32 };
    }
    return UnixParts {
        seconds: secs as u64,
        subsec_nanos: (nanos % 1_000_000_000) as u32,
    };
}

/// A counter that can be used by versions 1, 6, and 7 UUIDs to support
/// the uniqueness and monotonicity of timestamps.
///
/// Mirrors Rust `pub trait ClockSequence`.
///
/// # References
///
/// * [UUID Version 1 in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-5.1)
/// * [UUID Version 6 in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-5.6)
/// * [UUID Generator States in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-6.3)
pub trait ClockSequence {
    /// Get the next value in the sequence to feed into a timestamp.
    fn generateSequence(*_, seconds: u64, subsec_nanos: u32): u128;

    /// Get the next value in the sequence, potentially also adjusting the timestamp.
    fn generateTimestampSequence(*_, seconds: u64, subsec_nanos: u32): TimestampSequence;

    /// The number of usable bits from the least significant bit in the result (`0..=128`).
    fn usableBits(): usize;
}

/// An empty [`ClockSequence`] context that always returns `0` with `0` usable bits.
///
/// Mirrors Rust `uuid::NoContext`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NoContext {
    /// Dummy byte to keep struct non-zero-sized in all ABIs.
    pub _tag: u8,

    /// Constructs a [`NoContext`].
    pub static fn new(): NoContext {
        return NoContext { _tag: 0 };
    }

    /// Always returns `0`.
    pub fn generateSequence(*_, seconds: u64, subsec_nanos: u32): u128 {
        const _s = seconds;
        const _n = subsec_nanos;
        return 0;
    }

    /// Returns counter `0` and the unmodified `(seconds, subsec_nanos)`.
    pub fn generateTimestampSequence(*_, seconds: u64, subsec_nanos: u32): TimestampSequence {
        return TimestampSequence {
            counter: 0,
            seconds: seconds,
            subsec_nanos: subsec_nanos,
        };
    }

    /// Always returns `0` usable bits.
    pub fn usableBits(): usize {
        return 0;
    }
}

impl ClockSequence for NoContext {
    fn generateSequence(*_, seconds: u64, subsec_nanos: u32): u128 {
        const _s = seconds;
        const _n = subsec_nanos;
        return 0;
    }

    fn generateTimestampSequence(*_, seconds: u64, subsec_nanos: u32): TimestampSequence {
        return TimestampSequence {
            counter: 0,
            seconds: seconds,
            subsec_nanos: subsec_nanos,
        };
    }

    fn usableBits(): usize {
        return 0;
    }
}

/// A wrapping counter that produces 14-bit clock sequence values for version 1 and version 6 UUIDs.
///
/// Mirrors Rust `uuid::ContextV1` (and deprecated alias `uuid::Context`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ContextV1 {
    /// Current 16-bit counter state (masked to 14 bits on output).
    pub count: u16,

    /// Construct a new context initialized with the given 16-bit seed value.
    pub static fn new(count: u16): ContextV1 {
        return ContextV1 { count: count };
    }

    /// Construct a new context initialized with a random 16-bit value.
    @cfg(FEATURE_RNG)
    pub static fn newRandom(): ContextV1 {
        return ContextV1 { count: rngU16() };
    }

    /// Generates the next 14-bit wrapping clock sequence value.
    pub fn generateSequence(*_, seconds: u64, subsec_nanos: u32): u128 {
        const _s = seconds;
        const _n = subsec_nanos;
        const prev: u16 = _.count;
        _.count = prev +% 1;
        return (prev & 0x3FFF) as u128;
    }

    /// Generates the next 14-bit sequence without modifying the timestamp.
    pub fn generateTimestampSequence(*_, seconds: u64, subsec_nanos: u32): TimestampSequence {
        const seq: u128 = _.generateSequence(seconds, subsec_nanos);
        return TimestampSequence {
            counter: seq,
            seconds: seconds,
            subsec_nanos: subsec_nanos,
        };
    }

    /// Returns `14` usable bits per RFC 9562.
    pub fn usableBits(): usize {
        return 14;
    }
}

impl ClockSequence for ContextV1 {
    fn generateSequence(*_, seconds: u64, subsec_nanos: u32): u128 {
        const _s = seconds;
        const _n = subsec_nanos;
        const prev: u16 = _.count;
        _.count = prev +% 1;
        return (prev & 0x3FFF) as u128;
    }

    fn generateTimestampSequence(*_, seconds: u64, subsec_nanos: u32): TimestampSequence {
        const seq: u128 = _.generateSequence(seconds, subsec_nanos);
        return TimestampSequence {
            counter: seq,
            seconds: seconds,
            subsec_nanos: subsec_nanos,
        };
    }

    fn usableBits(): usize {
        return 14;
    }
}

/// Deprecated alias for [`ContextV1`], mirroring Rust `pub type Context = ContextV1`.
pub type Context = ContextV1;

/// Internal timestamp tracker for [`ContextV7`] that detects millisecond advances.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ReseedingTimestamp {
    /// Last millisecond bucket at which the counter was seeded.
    pub last_seed: u64,
    /// Full Unix timestamp in nanoseconds (saturated).
    pub unix_nanos: u128,

    /// Saturating constructor from 128-bit Unix nanoseconds.
    pub static fn saturatingFromUnixNanos(unix_nanos: u128): ReseedingTimestamp {
        const max_unix_nanos: u128 = ((0xFFFF_FFFF_FFFF_FFFF as u128) * 1_000_000) + 999_999;
        const clamped: u128 = if (unix_nanos > max_unix_nanos) max_unix_nanos else unix_nanos;
        const seed: u64 = (clamped / 1_000_000) as u64;
        return ReseedingTimestamp {
            last_seed: seed,
            unix_nanos: clamped,
        };
    }

    /// Converts the tracked timestamp back into `(seconds, subsec_nanos)`.
    pub fn toParts(): UnixParts {
        return UnixParts {
            seconds: (_.unix_nanos / 1_000_000_000) as u64,
            subsec_nanos: (_.unix_nanos % 1_000_000_000) as u32,
        };
    }

    /// Advances the timestamp by 1 millisecond.
    pub fn increment(): ReseedingTimestamp {
        const adj = Adjust.byMillis(1);
        return ReseedingTimestamp.saturatingFromUnixNanos(adj.apply(_.unix_nanos));
    }
}

/// Outcome of advancing a [`ReseedingTimestamp`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
struct AdvanceResult {
    timestamp: ReseedingTimestamp,
    should_reseed: bool,
}

/// Advances `current` to `unix_nanos`, returning the monotonic timestamp and whether to reseed.
fn advanceReseedingTimestamp(current: ReseedingTimestamp, unix_nanos: u128): AdvanceResult {
    const incoming = ReseedingTimestamp.saturatingFromUnixNanos(unix_nanos);
    const max_ns: u128 = if (current.unix_nanos > unix_nanos) current.unix_nanos else unix_nanos;
    return AdvanceResult {
        timestamp: ReseedingTimestamp.saturatingFromUnixNanos(max_ns),
        should_reseed: incoming.last_seed > current.last_seed,
    };
}

/// Utility that adjusts an input timestamp by a fixed number of nanoseconds.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Adjust {
    /// Nanosecond offset applied to incoming timestamps.
    pub by_ns: u128,

    /// Constructs an `Adjust` shifting timestamps forward by `millis` milliseconds.
    pub static fn byMillis(millis: u32): Adjust {
        return Adjust {
            by_ns: (millis as u128) * 1_000_000,
        };
    }

    /// Applies saturating addition of `by_ns` to `nanos`.
    pub fn apply(nanos: u128): u128 {
        const u128_max: u128 = ((0xFFFF_FFFF_FFFF_FFFF as u128) << 64) | (0xFFFF_FFFF_FFFF_FFFF as u128);
        if (nanos > u128_max - _.by_ns) {
            return u128_max;
        }
        return nanos + _.by_ns;
    }
}

/// Utility that overwrites the leftmost `bits` (up to 12) of the v7 counter with
/// sub-millisecond timestamp precision.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Precision {
    /// Number of sub-millisecond precision bits (`0..=12`).
    pub bits: usize,
    /// Scale factor mapping `0..999_999` ns into `0..(2^bits - 1)`.
    pub factor: u64,
    /// Bitmask preserving the lower random/counter bits.
    pub mask: u64,
    /// Left-shift positioning the additional precision bits in the 42-bit counter.
    pub shift: u64,

    /// Constructs a `Precision` with zero additional bits (disabled).
    pub static fn zero(): Precision {
        return Precision { bits: 0, factor: 0, mask: 0, shift: 0 };
    }

    /// Constructs a `Precision` for `bits` (clamped to `<= 12`).
    pub static fn new(bits: usize): Precision {
        const b: usize = if (bits > 12) 12 else bits;
        if (b == 0) {
            return Precision.zero();
        }
        const mask_shift: u6 = (64 - V7_USABLE_BITS + b) as u6;
        const mask: u64 = (0xFFFF_FFFF_FFFF_FFFF as u64) >> mask_shift;
        const shift: u64 = (V7_USABLE_BITS - b) as u64;
        const pow2: u64 = (1 as u64) << (b as u6);
        const factor: u64 = (999_999 / pow2) + 1;
        return Precision {
            bits: b,
            factor: factor,
            mask: mask,
            shift: shift,
        };
    }

    /// Applies sub-millisecond precision from `timestamp` into `counter`.
    pub fn apply(counter: u64, timestamp: ReseedingTimestamp): u64 {
        if (_.bits == 0) {
            return counter;
        }
        const sub_ms: u64 = (timestamp.unix_nanos % 1_000_000) as u64;
        const additional: u64 = sub_ms / _.factor;
        const sh: u6 = _.shift as u6;
        return (counter & _.mask) | (additional << sh);
    }
}

/// Reseeding, monotonic 42-bit counter for Version 7 UUIDs.
///
/// Mirrors Rust `uuid::ContextV7`:
/// - **Reseeding:** Reseeds on each millisecond advance with a 41-bit random value (42nd bit unset).
/// - **Adjusting:** Increments the timestamp by 1ms and reseeds if the 42-bit counter overflows.
/// - **Additional Precision:** Optionally encodes up to 12 bits of sub-millisecond precision.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ContextV7 {
    /// Tracked monotonic timestamp.
    pub timestamp: ReseedingTimestamp,
    /// Current 42-bit counter value.
    pub counter_value: u64,
    /// Optional timestamp obfuscation adjustment.
    pub adjust: Adjust,
    /// Optional sub-millisecond precision encoder.
    pub precision: Precision,

    /// Construct a new `ContextV7` that reseeds on the first non-zero timestamp.
    pub static fn new(): ContextV7 {
        return ContextV7 {
            timestamp: ReseedingTimestamp { last_seed: 0, unix_nanos: 0 },
            counter_value: 0,
            adjust: Adjust { by_ns: 0 },
            precision: Precision.zero(),
        };
    }

    /// Specify an amount in milliseconds to shift timestamps forward to obfuscate generation time.
    pub fn withAdjustByMillis(millis: u32): ContextV7 {
        let out = _;
        out.adjust = Adjust.byMillis(millis);
        return out;
    }

    /// Use the leftmost 12 bits of the counter for additional sub-millisecond timestamp precision.
    pub fn withAdditionalPrecision(): ContextV7 {
        return _.withAdditionalPrecisionBits(12);
    }

    /// Use the leftmost `bits` (capped at 12) of the counter for additional timestamp precision.
    pub fn withAdditionalPrecisionBits(bits: usize): ContextV7 {
        let out = _;
        const clamped: usize = if (bits > 12) 12 else bits;
        out.precision = Precision.new(clamped);
        return out;
    }

    /// Generates the next 42-bit counter value for `(seconds, subsec_nanos)`.
    pub fn generateSequence(*_, seconds: u64, subsec_nanos: u32): u128 {
        return _.generateTimestampSequence(seconds, subsec_nanos).counter;
    }

    /// Generates the next 42-bit counter value and possibly adjusted `(seconds, subsec_nanos)`.
    pub fn generateTimestampSequence(*_, seconds: u64, subsec_nanos: u32): TimestampSequence {
        const unix_nanos: u128 = _.adjust.apply(partsToNanos(seconds, subsec_nanos));
        const adv = advanceReseedingTimestamp(_.timestamp, unix_nanos);
        let ts = adv.timestamp;
        let cnt: u64 = 0;

        if (adv.should_reseed) {
            cnt = _.precision.apply(rngU64() & V7_RESEED_MASK, ts);
        } else {
            const next_val: u64 = _.counter_value + 1;
            const prec_val: u64 = _.precision.apply(next_val, ts);
            cnt = if (next_val > prec_val) next_val else prec_val;

            if (cnt > V7_MAX_COUNTER) {
                ts = ts.increment();
                cnt = _.precision.apply(rngU64() & V7_RESEED_MASK, ts);
            }
        }

        _.timestamp = ts;
        _.counter_value = cnt;

        const parts = ts.toParts();
        return TimestampSequence {
            counter: cnt as u128,
            seconds: parts.seconds,
            subsec_nanos: parts.subsec_nanos,
        };
    }

    /// Returns `42` usable bits.
    pub fn usableBits(): usize {
        return V7_USABLE_BITS;
    }
}

impl ClockSequence for ContextV7 {
    fn generateSequence(*_, seconds: u64, subsec_nanos: u32): u128 {
        return _.generateTimestampSequence(seconds, subsec_nanos).counter;
    }

    fn generateTimestampSequence(*_, seconds: u64, subsec_nanos: u32): TimestampSequence {
        const unix_nanos: u128 = _.adjust.apply(partsToNanos(seconds, subsec_nanos));
        const adv = advanceReseedingTimestamp(_.timestamp, unix_nanos);
        let ts = adv.timestamp;
        let cnt: u64 = 0;

        if (adv.should_reseed) {
            cnt = _.precision.apply(rngU64() & V7_RESEED_MASK, ts);
        } else {
            const next_val: u64 = _.counter_value + 1;
            const prec_val: u64 = _.precision.apply(next_val, ts);
            cnt = if (next_val > prec_val) next_val else prec_val;

            if (cnt > V7_MAX_COUNTER) {
                ts = ts.increment();
                cnt = _.precision.apply(rngU64() & V7_RESEED_MASK, ts);
            }
        }

        _.timestamp = ts;
        _.counter_value = cnt;

        const parts = ts.toParts();
        return TimestampSequence {
            counter: cnt as u128,
            seconds: parts.seconds,
            subsec_nanos: parts.subsec_nanos,
        };
    }

    fn usableBits(): usize {
        return V7_USABLE_BITS;
    }
}

/// Shared wrapper around [`ContextV7`], mirroring Rust `SharedContextV7`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SharedContextV7 {
    /// Underlying `ContextV7` state.
    pub inner: ContextV7,

    /// Creates a new `SharedContextV7`.
    pub static fn new(): SharedContextV7 {
        return SharedContextV7 { inner: ContextV7.new() };
    }

    /// Delegates sequence generation to the wrapped `ContextV7`.
    pub fn generateTimestampSequence(*_, seconds: u64, subsec_nanos: u32): TimestampSequence {
        return _.inner.generateTimestampSequence(seconds, subsec_nanos);
    }

    /// Returns `42` usable bits.
    pub fn usableBits(): usize {
        return V7_USABLE_BITS;
    }
}

/// A timestamp that can be encoded into a UUID (versions 1, 6, and 7).
///
/// Mirrors Rust `uuid::Timestamp`.
///
/// # References
///
/// * [Timestamp Considerations in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-6.1)
/// * [UUID Generator States in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-6.3)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Timestamp {
    /// Unix timestamp in nanoseconds since `1970-01-01 00:00:00 UTC`.
    pub unix_nanos: u128,
    /// Up to 128-bit monotonic counter.
    pub counter_val: u128,
    /// Number of usable bits in `counter_val` (`0..=128`).
    pub usable_counter_bits: u8,

    /// Constructs a `Timestamp` from the number of 100ns ticks since `1582-10-15 00:00:00`
    /// and a 14-bit counter (versions 1 and 6).
    pub static fn fromGregorianTime(ticks: u64, counter_seed: u16): Timestamp {
        const parts = Timestamp.gregorianToUnix(ticks);
        return Timestamp {
            unix_nanos: partsToNanos(parts.seconds, parts.subsec_nanos),
            counter_val: counter_seed as u128,
            usable_counter_bits: 14,
        };
    }

    /// Deprecated alias for [`Timestamp.fromGregorianTime`].
    pub static fn fromGregorian(ticks: u64, counter_seed: u16): Timestamp {
        return Timestamp.fromGregorianTime(ticks, counter_seed);
    }

    /// Deprecated alias for [`Timestamp.fromGregorianTime`].
    pub static fn fromRfc4122(ticks: u64, counter_seed: u16): Timestamp {
        return Timestamp.fromGregorianTime(ticks, counter_seed);
    }

    /// Constructs a `Timestamp` from a Unix timestamp and explicit counter/width (version 7).
    pub static fn fromUnixTime(
        seconds: u64,
        subsec_nanos: u32,
        counter_seed: u128,
        usable_counter_bits: u8,
    ): Timestamp {
        return Timestamp {
            unix_nanos: partsToNanos(seconds, subsec_nanos),
            counter_val: counter_seed,
            usable_counter_bits: usable_counter_bits,
        };
    }

    /// Constructs a `Timestamp` from a Unix timestamp with [`NoContext`].
    pub static fn fromUnixNoContext(seconds: u64, subsec_nanos: u32): Timestamp {
        return Timestamp.fromUnixTime(seconds, subsec_nanos, 0, 0);
    }

    /// Constructs a `Timestamp` from a Unix timestamp using a [`ContextV1`].
    pub static fn fromUnixV1(ctx: *ContextV1, seconds: u64, subsec_nanos: u32): Timestamp {
        const seq = ctx.generateTimestampSequence(seconds, subsec_nanos);
        return Timestamp {
            unix_nanos: partsToNanos(seq.seconds, seq.subsec_nanos),
            counter_val: seq.counter,
            usable_counter_bits: ctx.usableBits() as u8,
        };
    }

    /// Constructs a `Timestamp` from a Unix timestamp using a [`ContextV7`].
    pub static fn fromUnixV7(ctx: *ContextV7, seconds: u64, subsec_nanos: u32): Timestamp {
        const seq = ctx.generateTimestampSequence(seconds, subsec_nanos);
        return Timestamp {
            unix_nanos: partsToNanos(seq.seconds, seq.subsec_nanos),
            counter_val: seq.counter,
            usable_counter_bits: ctx.usableBits() as u8,
        };
    }

    /// Gets a `Timestamp` representing the current system time with [`NoContext`].
    @cfg(FEATURE_STD)
    pub static fn nowNoContext(): Timestamp {
        const parts = nanosToParts(nowUnixNanos());
        return Timestamp.fromUnixNoContext(parts.seconds, parts.subsec_nanos);
    }

    /// Gets a `Timestamp` representing the current system time using a [`ContextV1`].
    @cfg(FEATURE_STD)
    pub static fn nowV1(ctx: *ContextV1): Timestamp {
        const parts = nanosToParts(nowUnixNanos());
        return Timestamp.fromUnixV1(ctx, parts.seconds, parts.subsec_nanos);
    }

    /// Gets a `Timestamp` representing the current system time using a [`ContextV7`].
    @cfg(FEATURE_STD)
    pub static fn nowV7(ctx: *ContextV7): Timestamp {
        const parts = nanosToParts(nowUnixNanos());
        return Timestamp.fromUnixV7(ctx, parts.seconds, parts.subsec_nanos);
    }

    /// Converts signed nanoseconds since the Unix epoch into a `Timestamp`,
    /// failing with `InvalidSystemTime` if earlier than the Unix epoch.
    @cfg(FEATURE_STD)
    pub static fn tryFromSystemTimeNanos(nanos_since_epoch: i128): TimestampResult {
        if (nanos_since_epoch < 0) {
            return TimestampResult.fail(
                UuidError.invalidSystemTime("unable to convert the system time into a Unix timestamp"),
            );
        }
        const parts = nanosToParts(nanos_since_epoch as u128);
        return TimestampResult.okVal(Timestamp.fromUnixTime(parts.seconds, parts.subsec_nanos, 0, 0));
    }

    /// Converts `(seconds, nanos)` into Gregorian 100ns ticks since `1582-10-15 00:00:00`.
    pub static fn unixToGregorianTicks(seconds: u64, nanos: u32): u64 {
        return UUID_TICKS_BETWEEN_EPOCHS
            +% (seconds *% 10_000_000)
            +% ((nanos as u64) / 100);
    }

    /// Converts Gregorian 100ns ticks into `(seconds, subsec_nanos)`.
    pub static fn gregorianToUnix(ticks: u64): UnixParts {
        const diff: u64 = ticks -% UUID_TICKS_BETWEEN_EPOCHS;
        return UnixParts {
            seconds: diff / 10_000_000,
            subsec_nanos: ((diff % 10_000_000) as u32) * 100,
        };
    }

    /// Returns `(ticks, counter)` in Gregorian 100ns ticks and 14-bit counter (versions 1 and 6).
    pub fn toGregorian(): GregorianParts {
        const parts = nanosToParts(_.unix_nanos);
        return GregorianParts {
            ticks: Timestamp.unixToGregorianTicks(parts.seconds, parts.subsec_nanos),
            counter: ((_.counter_val & 0xFFFF) as u16) & 0x3FFF,
        };
    }

    /// Deprecated alias for [`Timestamp.toGregorian`].
    pub fn toRfc4122(): GregorianParts {
        return _.toGregorian();
    }

    /// Returns `(seconds, subsec_nanos)` as a Unix timestamp (version 7).
    pub fn toUnix(): UnixParts {
        return nanosToParts(_.unix_nanos);
    }

    /// Returns the internal counter value and usable counter bit width.
    pub fn counter(): CounterInfo {
        return CounterInfo {
            counter: _.counter_val,
            usable_bits: _.usable_counter_bits,
        };
    }

    /// Returns true if two `Timestamp` values are equal.
    pub fn equals(other: Timestamp): bool {
        return _.unix_nanos == other.unix_nanos
            && _.counter_val == other.counter_val
            && _.usable_counter_bits == other.usable_counter_bits;
    }
}

/// Result wrapper for fallible `Timestamp` conversions.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TimestampResult {
    /// True if conversion succeeded.
    pub is_ok: bool,
    /// Converted `Timestamp` when `is_ok == true`.
    pub value: Timestamp,
    /// Error when `is_ok == false`.
    pub err: UuidError,

    /// Constructs a successful `TimestampResult`.
    pub static fn okVal(ts: Timestamp): TimestampResult {
        return TimestampResult { is_ok: true, value: ts, err: UuidError.nilErr() };
    }

    /// Constructs a failed `TimestampResult`.
    pub static fn fail(e: UuidError): TimestampResult {
        return TimestampResult {
            is_ok: false,
            value: Timestamp.fromUnixTime(0, 0, 0, 0),
            err: e,
        };
    }

    /// Returns true if `Ok`.
    pub fn isOk(): bool { return _.is_ok; }

    /// Returns true if `Err`.
    pub fn isErr(): bool { return !_.is_ok; }
}

/// Encodes a Version 1 Gregorian timestamp, 14-bit counter, and 6-byte node ID into a [`Uuid`].
pub fn encodeGregorianTimestamp(ticks: u64, counter: u16, node_id: [6]u8): Uuid {
    const time_low: u32 = (ticks & 0xFFFF_FFFF) as u32;
    const time_mid: u16 = ((ticks >> 32) & 0xFFFF) as u16;
    const time_high_and_version: u16 = (((ticks >> 48) & 0x0FFF) as u16) | (1 << 12);

    const d4: [8]u8 = [
        (((counter & 0x3F00) >> 8) as u8) | 0x80,
        (counter & 0xFF) as u8,
        node_id[0],
        node_id[1],
        node_id[2],
        node_id[3],
        node_id[4],
        node_id[5],
    ];

    return Uuid.fromFields(time_low, time_mid, time_high_and_version, d4);
}

/// Decodes a Version 1 Gregorian `(ticks, counter)` from a [`Uuid`].
pub fn decodeGregorianTimestamp(uuid: Uuid): GregorianParts {
    const b = uuid.asBytes();
    const ticks: u64 = (((b[6] & 0x0F) as u64) << 56)
        | ((b[7] as u64) << 48)
        | ((b[4] as u64) << 40)
        | ((b[5] as u64) << 32)
        | ((b[0] as u64) << 24)
        | ((b[1] as u64) << 16)
        | ((b[2] as u64) << 8)
        | (b[3] as u64);
    const counter: u16 = (((b[8] & 0x3F) as u16) << 8) | (b[9] as u16);
    return GregorianParts { ticks: ticks, counter: counter };
}

/// Encodes a Version 6 sortable Gregorian timestamp, 14-bit counter, and 6-byte node ID into a [`Uuid`].
pub fn encodeSortedGregorianTimestamp(ticks: u64, counter: u16, node_id: [6]u8): Uuid {
    const time_high: u32 = ((ticks >> 28) & 0xFFFF_FFFF) as u32;
    const time_mid: u16 = ((ticks >> 12) & 0xFFFF) as u16;
    const time_low_and_version: u16 = ((ticks & 0x0FFF) as u16) | (0x6 << 12);

    const d4: [8]u8 = [
        (((counter & 0x3F00) >> 8) as u8) | 0x80,
        (counter & 0xFF) as u8,
        node_id[0],
        node_id[1],
        node_id[2],
        node_id[3],
        node_id[4],
        node_id[5],
    ];

    return Uuid.fromFields(time_high, time_mid, time_low_and_version, d4);
}

/// Decodes a Version 6 sortable Gregorian `(ticks, counter)` from a [`Uuid`].
pub fn decodeSortedGregorianTimestamp(uuid: Uuid): GregorianParts {
    const b = uuid.asBytes();
    const ticks: u64 = ((b[0] as u64) << 52)
        | ((b[1] as u64) << 44)
        | ((b[2] as u64) << 36)
        | ((b[3] as u64) << 28)
        | ((b[4] as u64) << 20)
        | ((b[5] as u64) << 12)
        | (((b[6] & 0x0F) as u64) << 8)
        | (b[7] as u64);
    const counter: u16 = (((b[8] & 0x3F) as u16) << 8) | (b[9] as u16);
    return GregorianParts { ticks: ticks, counter: counter };
}

/// Encodes a Version 7 48-bit Unix millisecond timestamp and 10 counter/random bytes into a [`Uuid`].
pub fn encodeUnixTimestampMillis(millis: u64, counter_random_bytes: [10]u8): Uuid {
    const millis_high: u32 = ((millis >> 16) & 0xFFFF_FFFF) as u32;
    const millis_low: u16 = (millis & 0xFFFF) as u16;
    const counter_random_version: u16 = ((counter_random_bytes[1] as u16)
        | (((counter_random_bytes[0] as u16) << 8) & 0x0FFF))
        | (0x7 << 12);

    const d4: [8]u8 = [
        (counter_random_bytes[2] & 0x3F) | 0x80,
        counter_random_bytes[3],
        counter_random_bytes[4],
        counter_random_bytes[5],
        counter_random_bytes[6],
        counter_random_bytes[7],
        counter_random_bytes[8],
        counter_random_bytes[9],
    ];

    return Uuid.fromFields(millis_high, millis_low, counter_random_version, d4);
}

/// Decodes the 48-bit Unix millisecond timestamp from a Version 7 [`Uuid`].
pub fn decodeUnixTimestampMillis(uuid: Uuid): u64 {
    const b = uuid.asBytes();
    return ((b[0] as u64) << 40)
        | ((b[1] as u64) << 32)
        | ((b[2] as u64) << 24)
        | ((b[3] as u64) << 16)
        | ((b[4] as u64) << 8)
        | (b[5] as u64);
}

/// Extracts the version-agnostic [`Timestamp`] from a v1, v6, or v7 [`Uuid`].
/// Returns `null` for all other versions. Mirrors Rust `Uuid::get_timestamp`.
pub fn getTimestamp(uuid: Uuid): Timestamp? {
    if (v := uuid.getVersion()) {
        if (v == Version.Mac) {
            const g = decodeGregorianTimestamp(uuid);
            return Timestamp.fromGregorianTime(g.ticks, g.counter);
        }
        if (v == Version.SortMac) {
            const g = decodeSortedGregorianTimestamp(uuid);
            return Timestamp.fromGregorianTime(g.ticks, g.counter);
        }
        if (v == Version.SortRand) {
            const millis: u64 = decodeUnixTimestampMillis(uuid);
            const seconds: u64 = millis / 1000;
            const nanos: u32 = ((millis % 1000) * 1_000_000) as u32;
            return Timestamp.fromUnixTime(seconds, nanos, 0, 0);
        }
    }
    return null;
}

/// Wrapper mirroring Rust `ThreadLocalContext` for isolated per-context clock sequences.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ThreadLocalContextV1 {
    /// Underlying `ContextV1` instance.
    pub inner: ContextV1,

    /// Wraps a `ContextV1` instance.
    pub static fn new(inner: ContextV1): ThreadLocalContextV1 {
        return ThreadLocalContextV1 { inner: inner };
    }

    /// Delegates sequence generation to the inner context.
    pub fn generateSequence(*_, seconds: u64, subsec_nanos: u32): u128 {
        return _.inner.generateSequence(seconds, subsec_nanos);
    }

    /// Delegates timestamp+sequence generation to the inner context.
    pub fn generateTimestampSequence(*_, seconds: u64, subsec_nanos: u32): TimestampSequence {
        return _.inner.generateTimestampSequence(seconds, subsec_nanos);
    }

    /// Returns usable counter bits (`14`).
    pub fn usableBits(): usize {
        return _.inner.usableBits();
    }
}

/// Wrapper mirroring Rust `ThreadLocalContext<ContextV7>` for isolated per-thread v7 counters.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ThreadLocalContextV7 {
    /// Underlying `ContextV7` instance.
    pub inner: ContextV7,

    /// Wraps a `ContextV7` instance.
    pub static fn new(inner: ContextV7): ThreadLocalContextV7 {
        return ThreadLocalContextV7 { inner: inner };
    }

    /// Delegates sequence generation to the inner `ContextV7`.
    pub fn generateSequence(*_, seconds: u64, subsec_nanos: u32): u128 {
        return _.inner.generateSequence(seconds, subsec_nanos);
    }

    /// Delegates timestamp+sequence generation to the inner `ContextV7`.
    pub fn generateTimestampSequence(*_, seconds: u64, subsec_nanos: u32): TimestampSequence {
        return _.inner.generateTimestampSequence(seconds, subsec_nanos);
    }

    /// Returns usable counter bits (`42`).
    pub fn usableBits(): usize {
        return _.inner.usableBits();
    }
}

/// Randomness backend selector mirroring Rust `uuid/src/rng.rs` feature matrix
/// (`getrandom`, `rand`, `fast-rng`, `js`/WebCrypto, or deterministic SplitMix64).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RngBackend: u8 {
    /// OS cryptographic random number generator (`std.crypto.random` / `getrandom`).
    OsCrypto = 0,
    /// Fast userspace PRNG seeded from OS entropy (`fast-rng` / `rand`).
    FastPrng = 1,
    /// Deterministic seeded SplitMix64 for reproducible testing or no-std targets.
    Deterministic = 2,
}

/// Configurable random generator adapter supporting OS CSPRNG and seeded PRNG modes.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RngAdapter {
    /// Selected randomness backend.
    pub backend: RngBackend,
    /// Fallback / fast-rng PRNG state.
    pub prng: SplitMixRng,

    /// Creates an OS CSPRNG-backed `RngAdapter`.
    pub static fn osCrypto(): RngAdapter {
        return RngAdapter {
            backend: RngBackend.OsCrypto,
            prng: SplitMixRng.fromSeed(0),
        };
    }

    /// Creates a fast PRNG-backed `RngAdapter` seeded from the OS CSPRNG.
    @cfg(FEATURE_RNG)
    pub static fn fastRng(): RngAdapter {
        return RngAdapter {
            backend: RngBackend.FastPrng,
            prng: SplitMixRng.fromSeed(rngU64()),
        };
    }

    /// Creates a deterministic `RngAdapter` from an explicit 64-bit seed.
    pub static fn seeded(seed: u64): RngAdapter {
        return RngAdapter {
            backend: RngBackend.Deterministic,
            prng: SplitMixRng.fromSeed(seed),
        };
    }

    /// Generates a 128-bit random integer from the configured backend.
    pub fn nextU128(*_): u128 {
        if (_.backend == RngBackend.OsCrypto) {
            return rngU128();
        }
        return _.prng.nextU128();
    }

    /// Generates a 64-bit random integer from the configured backend.
    pub fn nextU64(*_): u64 {
        if (_.backend == RngBackend.OsCrypto) {
            return rngU64();
        }
        return _.prng.nextU64();
    }

    /// Generates a 16-bit random integer from the configured backend.
    pub fn nextU16(*_): u16 {
        if (_.backend == RngBackend.OsCrypto) {
            return rngU16();
        }
        return _.prng.nextU16();
    }
}

impl Rng for RngAdapter {
    fn nextU128(*_): u128 {
        if (_.backend == RngBackend.OsCrypto) {
            return rngU128();
        }
        return _.prng.nextU128();
    }

    fn nextU64(*_): u64 {
        if (_.backend == RngBackend.OsCrypto) {
            return rngU64();
        }
        return _.prng.nextU64();
    }

    fn nextU16(*_): u16 {
        if (_.backend == RngBackend.OsCrypto) {
            return rngU16();
        }
        return _.prng.nextU16();
    }
}

/// Extended ContextV7 & Timestamp boundary tests mirroring `timestamp.rs` `v7_support::tests`.
@cfg(FEATURE_TEST)
pub fn runContextV7ExtendedTests(): bool {
    // 1. Sub-millisecond precision ordering across step grid
    let start: u32 = 0;
    while (start < 800_000) {
        let ctx_p = ContextV7.new().withAdditionalPrecision();
        const s1 = ctx_p.generateTimestampSequence(1_700_000_000, start);
        const s2 = ctx_p.generateTimestampSequence(1_700_000_000, start + 100_000);
        if (s2.counter <= s1.counter) { return false; }
        start += 200_000;
    }

    // 2. ReseedingTimestamp saturation at MAX_UNIX_NANOS
    const u128_max: u128 = ((0xFFFF_FFFF_FFFF_FFFF as u128) << 64) | (0xFFFF_FFFF_FFFF_FFFF as u128);
    const sat_ts = ReseedingTimestamp.saturatingFromUnixNanos(u128_max);
    if (sat_ts.last_seed != 0xFFFF_FFFF_FFFF_FFFF) { return false; }

    // 3. Adjust saturation at u128::MAX
    const adj_big = Adjust.byMillis(0xFFFF_FFFF);
    if (adj_big.apply(u128_max) != u128_max) { return false; }

    // 4. Precision clamping above 12 bits
    const prec_clamped = Precision.new(20);
    if (prec_clamped.bits != 12) { return false; }
    const prec_zero = Precision.new(0);
    if (prec_zero.apply(0x12345, sat_ts) != 0x12345) { return false; }

    // 5. RngAdapter modes (OsCrypto, FastPrng, Deterministic)
    let det1 = RngAdapter.seeded(999);
    let det2 = RngAdapter.seeded(999);
    if (det1.nextU64() != det2.nextU64()) { return false; }
    if (det1.nextU128() != det2.nextU128()) { return false; }
    if (det1.nextU16() != det2.nextU16()) { return false; }

    let fast = RngAdapter.fastRng();
    const f1 = fast.nextU64();
    const f2 = fast.nextU64();
    if (f1 == f2) { return false; }

    return true;
}

/// Self-test suite mirroring Rust `uuid/src/timestamp.rs` `mod tests`.
@cfg(FEATURE_TEST)
pub fn runTimestampSelfTests(): bool {
    if (!runContextV7ExtendedTests()) { return false; }
    // 1. partsToNanos / nanosToParts roundtrips including boundary values
    const u64_max: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    const u32_max: u32 = 0xFFFF_FFFF;
    const u128_max: u128 = ((0xFFFF_FFFF_FFFF_FFFF as u128) << 64) | (0xFFFF_FFFF_FFFF_FFFF as u128);

    const p0 = nanosToParts(partsToNanos(0, 0));
    if (p0.seconds != 0 || p0.subsec_nanos != 0) { return false; }

    const p1 = nanosToParts(partsToNanos(1_496_854_535, 812_946_000));
    if (p1.seconds != 1_496_854_535 || p1.subsec_nanos != 812_946_000) { return false; }

    const p_max = nanosToParts(partsToNanos(u64_max, u32_max));
    if (p_max.seconds != u64_max || p_max.subsec_nanos != u32_max) { return false; }

    // Saturation above (u64::MAX, u32::MAX)
    const p_sat = nanosToParts(u128_max);
    if (p_sat.seconds != u64_max || p_sat.subsec_nanos != u32_max) { return false; }

    // Unnormalized subsec_nanos carry into seconds
    const p_norm = nanosToParts(partsToNanos(10, 2_500_000_000));
    if (p_norm.seconds != 12 || p_norm.subsec_nanos != 500_000_000) { return false; }

    const p_edge = nanosToParts(partsToNanos(u64_max, 999_999_999));
    if (p_edge.seconds != u64_max || p_edge.subsec_nanos != 999_999_999) { return false; }

    const p_carry_sat = nanosToParts(partsToNanos(u64_max, 1_500_000_000));
    if (p_carry_sat.seconds != u64_max || p_carry_sat.subsec_nanos != 1_500_000_000) { return false; }

    // 2. ContextV1 wrapping at 14 bits & ThreadLocalContextV1
    let ctx1 = ContextV1.new(0x3FFF);
    const s0 = ctx1.generateSequence(0, 0);
    const s1 = ctx1.generateSequence(0, 0);
    if (s0 != 0x3FFF || s1 != 0) { return false; }
    if (ctx1.usableBits() != 14) { return false; }

    let tl1 = ThreadLocalContextV1.new(ContextV1.new(100));
    if (tl1.generateSequence(1, 2) != 100 || tl1.generateSequence(1, 2) != 101) { return false; }

    // 3. NoContext invariants
    let nc = NoContext.new();
    if (nc.usableBits() != 0 || nc.generateSequence(123, 456) != 0) { return false; }
    const nc_seq = nc.generateTimestampSequence(123, 456);
    if (nc_seq.counter != 0 || nc_seq.seconds != 123 || nc_seq.subsec_nanos != 456) { return false; }

    // 4. Gregorian <-> Unix roundtrip + deprecated aliases
    const ts_g = Timestamp.fromGregorianTime(UUID_TICKS_BETWEEN_EPOCHS + 14_968_545_358_129_460, 42);
    const ts_g2 = Timestamp.fromRfc4122(UUID_TICKS_BETWEEN_EPOCHS + 14_968_545_358_129_460, 42);
    if (!ts_g.equals(ts_g2)) { return false; }
    const g_back = ts_g.toGregorian();
    if (g_back.ticks != UUID_TICKS_BETWEEN_EPOCHS + 14_968_545_358_129_460 || g_back.counter != 42) {
        return false;
    }
    if (!ts_g.toRfc4122().equals(g_back)) { return false; }
    const u_back = ts_g.toUnix();
    if (u_back.seconds != 1_496_854_535 || u_back.subsec_nanos != 812_946_000) {
        return false;
    }

    // 5. ContextV7 monotonic increment within same millisecond and reseed on advance
    let ctx7 = ContextV7.new();
    const seq_a = ctx7.generateTimestampSequence(1_700_000_000, 100_000);
    const seq_b = ctx7.generateTimestampSequence(1_700_000_000, 100_000);
    if (seq_b.counter != seq_a.counter + 1) { return false; }
    if (seq_b.seconds != seq_a.seconds || seq_b.subsec_nanos != seq_a.subsec_nanos) { return false; }

    // Millisecond advance triggers reseed (counter < 2^41)
    const seq_next_ms = ctx7.generateTimestampSequence(1_700_000_000, 2_000_000);
    if (seq_next_ms.counter > (V7_RESEED_MASK as u128)) { return false; }

    // Clock rollback must remain strictly monotonic
    const seq_back = ctx7.generateTimestampSequence(1_699_999_999, 0);
    if (seq_back.seconds < seq_next_ms.seconds) { return false; }
    if (seq_back.counter <= seq_next_ms.counter) { return false; }

    // Counter overflow must increment timestamp by 1ms and reseed
    let ctx7_ovf = ContextV7.new();
    ctx7_ovf.timestamp = ReseedingTimestamp.saturatingFromUnixNanos(partsToNanos(1_700_000_000, 0));
    ctx7_ovf.counter_value = V7_MAX_COUNTER;
    const seq_ovf = ctx7_ovf.generateTimestampSequence(1_700_000_000, 0);
    if (seq_ovf.subsec_nanos != 1_000_000) { return false; }
    if (seq_ovf.counter > (V7_RESEED_MASK as u128)) { return false; }

    // Precision across bit widths 0..=12
    let bits: usize = 0;
    while (bits <= 12) {
        let ctx7p = ContextV7.new().withAdditionalPrecisionBits(bits);
        const sp1 = ctx7p.generateTimestampSequence(1_700_000_000, 100_000);
        const sp2 = ctx7p.generateTimestampSequence(1_700_000_000, 900_000);
        if (sp2.counter <= sp1.counter) { return false; }
        bits += 1;
    }

    // SharedContextV7 and ThreadLocalContextV7
    let sc7 = SharedContextV7.new();
    const sc_a = sc7.generateTimestampSequence(1_700_000_000, 0);
    const sc_b = sc7.generateTimestampSequence(1_700_000_000, 0);
    if (sc_b.counter != sc_a.counter + 1) { return false; }

    let tl7 = ThreadLocalContextV7.new(ContextV7.new());
    const tl_a = tl7.generateTimestampSequence(1_700_000_000, 0);
    const tl_b = tl7.generateTimestampSequence(1_700_000_000, 0);
    if (tl_b.counter != tl_a.counter + 1) { return false; }

    // Adjust by millis
    let ctx7a = ContextV7.new().withAdjustByMillis(1000);
    const sa = ctx7a.generateTimestampSequence(1_700_000_000, 0);
    if (sa.seconds != 1_700_000_001) { return false; }

    // tryFromSystemTimeNanos negative & positive checks
    if (!Timestamp.tryFromSystemTimeNanos(-1).isErr()) { return false; }
    const st_ok = Timestamp.tryFromSystemTimeNanos(1_000_000_500);
    if (!st_ok.isOk()) { return false; }
    if (st_ok.value.toUnix().seconds != 1 || st_ok.value.toUnix().subsec_nanos != 500) { return false; }

    // SplitMixRng smoke test
    let rng = SplitMixRng.fromSeed(42);
    const r1 = rng.nextU64();
    const r2 = rng.nextU64();
    if (r1 == r2) { return false; }
    const r128 = rng.nextU128();
    if (r128 == 0) { return false; }

    return true;
}
