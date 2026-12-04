// Source: crates.io/uuid (https://github.com/uuid-rs/uuid)
// Version 4 (random), Version 7 (Unix timestamp + counter), and Version 8 (custom)
// UUID generators mirroring Rust uuid/src/{v4.rs, v7.rs, v8.rs}.

import { strEq } from "./error.cp";
import { Bytes, Uuid, NonNilUuid, Variant, Version } from "./uuid.cp";
import { Timestamp, ContextV7, rngU128, getTimestamp } from "./timestamp.cp";
import { Builder } from "./builder.cp";
import { parseStr } from "./parser.cp";
import { Hyphenated } from "./fmt.cp";

const FEATURE_V4: bool = true;
const FEATURE_V7: bool = true;
const FEATURE_V8: bool = true;
const FEATURE_STD: bool = true;
const FEATURE_RNG: bool = true;
const FEATURE_TEST: bool = true;

/// Creates a random Version 4 UUID using the OS CSPRNG.
///
/// Masks out the version and variant bits and sets them atomically in a single 128-bit
/// operation, mirroring Rust `Uuid::new_v4`.
///
/// # References
///
/// * [UUID Version 4 in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-5.4)
@cfg(FEATURE_V4)
pub fn newV4(): Uuid {
    const mask_hi: u128 = (0xFFFFFFFFFFFF4FFF as u128) << 64;
    const mask_lo: u128 = 0xBFFFFFFFFFFFFFFF as u128;
    const set_hi: u128 = (0x0000000000004000 as u128) << 64;
    const set_lo: u128 = 0x8000000000000000 as u128;
    const r: u128 = rngU128();
    return Uuid.fromU128((r & (mask_hi | mask_lo)) | (set_hi | set_lo));
}

/// Creates a guaranteed non-nil random Version 4 UUID.
@cfg(FEATURE_V4)
pub fn nonNilNewV4(): NonNilUuid {
    return NonNilUuid.newUnchecked(newV4());
}

/// Creates a Version 7 UUID using the supplied [`Timestamp`] and CSPRNG random bits.
///
/// Retains the 74 most significant bits of the timestamp's counter (shifting around the
/// 2-bit RFC variant field when `counter_bits > 12`) and fills the remaining bits with
/// random data, matching Rust `Uuid::new_v7` bit-for-bit.
///
/// # References
///
/// * [UUID Version 7 in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-5.7)
@cfg(FEATURE_V7)
pub fn newV7(ts: Timestamp): Uuid {
    const u_parts = ts.toUnix();
    const u64_max: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    const ms_from_secs: u64 = if (u_parts.seconds > u64_max / 1000) u64_max else u_parts.seconds * 1000;
    const ms_sub: u64 = (u_parts.subsec_nanos as u64) / 1_000_000;
    const millis: u64 = if (ms_from_secs > u64_max - ms_sub) u64_max else ms_from_secs + ms_sub;

    const c_info = ts.counter();
    let counter: u128 = c_info.counter;
    const rand_a_bits: u32 = 12;
    const payload_bits: u32 = rand_a_bits + 62;
    const u128_max: u128 = ((0xFFFF_FFFF_FFFF_FFFF as u128) << 64) | (0xFFFF_FFFF_FFFF_FFFF as u128);

    // Retain the most significant bits of a counter wider than the 74-bit payload
    let counter_bits: u32 = if ((c_info.usable_bits as u32) > 128) 128 else (c_info.usable_bits as u32);
    if (counter_bits > payload_bits) {
        const drop_shift: u7 = (counter_bits - payload_bits) as u7;
        counter = counter >> drop_shift;
        counter_bits = payload_bits;
    }

    // Shift the counter around the 2-bit variant field
    if (counter_bits > rand_a_bits) {
        const mask_shift: u7 = (counter_bits - rand_a_bits) as u7;
        const mask: u128 = u128_max << mask_shift;
        counter = (counter & (~mask)) | ((counter & mask) << 2);
        counter_bits = counter_bits + 2;
    }

    let counter_and_random: u128 = 0;
    if (counter_bits == 0) {
        counter_and_random = rngU128();
    } else {
        const shift: u32 = 124 - counter_bits;
        const r_shift: u7 = (128 - shift) as u7;
        const l_shift: u7 = shift as u7;
        counter_and_random = (rngU128() & (u128_max >> r_shift)) | (counter << l_shift);
    }

    const be_bytes = Uuid.fromU128(counter_and_random).asBytes();
    const tail10: [10]u8 = [
        be_bytes[0], be_bytes[1], be_bytes[2], be_bytes[3], be_bytes[4],
        be_bytes[5], be_bytes[6], be_bytes[7], be_bytes[8], be_bytes[9],
    ];
    return Builder.fromUnixTimestampMillis(millis, tail10).intoUuid();
}

/// Creates a Version 7 UUID using the current system time.
@cfg(FEATURE_V7)
pub fn nowV7(): Uuid {
    let ctx = ContextV7.new();
    return newV7(Timestamp.nowV7(&ctx));
}

/// Creates a Version 7 UUID using the current system time and a caller-provided [`ContextV7`]
/// to guarantee strict monotonicity across consecutive calls within the same millisecond.
@cfg(FEATURE_V7)
pub fn nowV7WithContext(ctx: *ContextV7): Uuid {
    return newV7(Timestamp.nowV7(ctx));
}

/// Creates a guaranteed non-nil Version 7 UUID from a [`Timestamp`].
@cfg(FEATURE_V7)
pub fn nonNilNewV7(ts: Timestamp): NonNilUuid {
    return NonNilUuid.newUnchecked(newV7(ts));
}

/// Creates a guaranteed non-nil Version 7 UUID from the current system time.
@cfg(FEATURE_V7)
pub fn nonNilNowV7(): NonNilUuid {
    return NonNilUuid.newUnchecked(nowV7());
}

/// Creates a custom Version 8 UUID comprised almost entirely of user-supplied bytes.
///
/// Sets the 4-bit version (`8`) at bit 48 and the 2-bit RFC 9562 variant (`10`) at bit 64.
///
/// # References
///
/// * [UUID Version 8 in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-5.8)
@cfg(FEATURE_V8)
pub fn newV8(buf: Bytes): Uuid {
    return Builder.fromCustomBytes(buf).intoUuid();
}

/// Creates a guaranteed non-nil Version 8 UUID from custom bytes.
@cfg(FEATURE_V8)
pub fn nonNilNewV8(buf: Bytes): NonNilUuid {
    return NonNilUuid.newUnchecked(newV8(buf));
}

/// Extracts the 12-bit `rand_a` field from a Version 7 UUID (`bytes[6..8] & 0x0FFF`).
pub fn v7RandA(uuid: Uuid): u16 {
    const b = uuid.asBytes();
    return (((b[6] & 0x0F) as u16) << 8) | (b[7] as u16);
}

/// Extracts the top 30 bits of `rand_b` (with the 2-bit variant masked out) from a Version 7 UUID.
pub fn v7RandBTop30(uuid: Uuid): [4]u8 {
    const b = uuid.asBytes();
    return [b[8] & 0x3F, b[9], b[10], b[11]];
}

/// Extended Version 7 counter bit-preservation and sorting tests mirroring Rust `v7.rs` `mod tests`.
@cfg(FEATURE_TEST)
pub fn runV7CounterPreservationTests(): bool {
    // 1. Every single bit 0..42 of a 42-bit counter must reach the UUID
    let bit: u32 = 0;
    while (bit < 42) {
        const sh: u7 = bit as u7;
        const counter: u128 = (1 as u128) << sh;
        const with_bit = newV7(Timestamp.fromUnixTime(0, 0, counter, 42));
        const without_bit = newV7(Timestamp.fromUnixTime(0, 0, 0, 42));

        const ra_w = v7RandA(with_bit);
        const ra_wo = v7RandA(without_bit);
        const rb_w = v7RandBTop30(with_bit);
        const rb_wo = v7RandBTop30(without_bit);

        const same_a: bool = ra_w == ra_wo;
        const same_b: bool = rb_w[0] == rb_wo[0]
            && rb_w[1] == rb_wo[1]
            && rb_w[2] == rb_wo[2]
            && rb_w[3] == rb_wo[3];
        if (same_a && same_b) {
            return false;
        }
        bit += 1;
    }

    // 2. All-ones 42-bit counter sets rand_a == 0x0FFF and preserves RFC4122 variant
    const all_ones_cnt: u128 = ((1 as u128) << 42) - 1;
    const all_ones = newV7(Timestamp.fromUnixTime(0, 0, all_ones_cnt, 42));
    if (v7RandA(all_ones) != 0x0FFF) { return false; }
    if (all_ones.getVariant() != Variant.RFC4122) { return false; }

    // 3. Counter width range check: 74 and 255 are deterministic; 0, 3, 43 have random tails
    const u128_max: u128 = ((0xFFFF_FFFF_FFFF_FFFF as u128) << 64) | (0xFFFF_FFFF_FFFF_FFFF as u128);
    const widths: [5]u8 = [0, 3, 43, 74, 255];
    let wi: usize = 0;
    while (wi < 5) {
        const w = widths[wi];
        const ts_zero = Timestamp.fromUnixTime(1_700_000_000, 0, 0, w);
        const ts_max = Timestamp.fromUnixTime(1_700_000_000, 0, u128_max, w);

        const a0 = newV7(ts_zero);
        const b0 = newV7(ts_zero);
        const am = newV7(ts_max);
        const bm = newV7(ts_max);

        if (a0.getVersionNum() != 7 || am.getVersionNum() != 7) { return false; }
        if (w >= 74) {
            if (!a0.equals(b0) || !am.equals(bm)) { return false; }
        }
        wi += 1;
    }

    // 4. Additional precision preserves chronological sorting across sub-ms steps
    let start: u32 = 0;
    while (start < 800_000) {
        let ctx_p = ContextV7.new().withAdditionalPrecision();
        const earlier = newV7(Timestamp.fromUnixV7(&ctx_p, 1_700_000_000, start));
        const later = newV7(Timestamp.fromUnixV7(&ctx_p, 1_700_000_000, start + 100_000));
        if (earlier.compare(later) >= 0) { return false; }
        start += 200_000;
    }

    return true;
}

/// Self-test suite mirroring Rust `uuid/src/{v4.rs, v7.rs, v8.rs}` `mod tests`.
@cfg(FEATURE_TEST)
pub fn runV4V7V8SelfTests(): bool {
    if (!runV7CounterPreservationTests()) { return false; }
    let buf: [45]u8 = undefined;

    // 1. Version 4 tests
    const uuid_v4 = newV4();
    if (uuid_v4.getVersionNum() != 4 || uuid_v4.getVariant() != Variant.RFC4122) { return false; }
    if (nonNilNewV4().get().isNil()) { return false; }

    // 2. Version 7 timestamp prefix & roundtrip test
    const ts_ms: u64 = 1645557742000;
    const ts7 = Timestamp.fromUnixNoContext(ts_ms / 1000, ((ts_ms % 1000) * 1_000_000) as u32);
    const uuid_v7 = newV7(ts7);
    if (uuid_v7.getVersionNum() != 7 || uuid_v7.getVariant() != Variant.RFC4122) { return false; }
    const s7 = Hyphenated.fromUuid(uuid_v7).encodeLower(buf[0..45]);
    if (!strEq(s7[0..15], "017f22e2-79b0-7")) { return false; }

    const parsed7 = parseStr(s7);
    if (!parsed7.isOk() || !parsed7.value.equals(uuid_v7)) { return false; }

    if (dec7 := getTimestamp(uuid_v7)) {
        if (!dec7.toUnix().equals(ts7.toUnix())) { return false; }
    } else {
        return false;
    }

    // Version 7 chronological sorting test
    const u7_early = newV7(Timestamp.fromUnixNoContext(1_496_854_535, 812_000_000));
    const u7_late = newV7(Timestamp.fromUnixNoContext(1_496_858_535, 812_000_000));
    if (u7_early.compare(u7_late) >= 0) { return false; }

    // Version 7 42-bit counter preservation test
    const before = newV7(Timestamp.fromUnixTime(1, 0, 0x3f_ffff_ffff, 42));
    const after = newV7(Timestamp.fromUnixTime(1, 0, 0x40_0000_0000, 42));
    if (before.compare(after) >= 0) { return false; }

    // Version 7 74-bit full counter determinism test
    const det_ts = Timestamp.fromUnixTime(1_700_000_000, 0, 0, 74);
    const det_a = newV7(det_ts);
    const det_b = newV7(det_ts);
    if (!det_a.equals(det_b)) { return false; }

    // Version 7 max timestamp clamping test
    const u64_max: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    const u7_max = newV7(Timestamp.fromUnixTime(u64_max, 0, 0, 0));
    if (dec_max := getTimestamp(u7_max)) {
        const up = dec_max.toUnix();
        if (up.seconds != 281474976710 || up.subsec_nanos != 655000000) { return false; }
    } else {
        return false;
    }

    // Version 7 now_v7 test
    const now7 = nowV7();
    if (now7.getVersionNum() != 7 || now7.getVariant() != Variant.RFC4122 || now7.isNil()) {
        return false;
    }

    // 3. Version 8 deterministic vector test
    const v8_in: [16]u8 = [
        0x0f, 0x0e, 0x0d, 0x0c, 0x0b, 0x0a, 0x09, 0x08,
        0x07, 0x06, 0x05, 0x04, 0x03, 0x02, 0x01, 0x00,
    ];
    const u8_val = newV8(v8_in);
    if (!nonNilNewV8(v8_in).equalsUuid(u8_val)) { return false; }
    if (u8_val.getVersionNum() != 8 || u8_val.getVariant() != Variant.RFC4122) { return false; }
    const s8 = Hyphenated.fromUuid(u8_val).encodeLower(buf[0..45]);
    if (!strEq(s8, "0f0e0d0c-0b0a-8908-8706-050403020100")) { return false; }

    return true;
}
