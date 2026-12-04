// Source: crates.io/uuid (https://github.com/uuid-rs/uuid)
// Version 1 and Version 6 UUID generators mirroring Rust uuid/src/{v1.rs, v6.rs}.

import { strEq } from "./error.cp";
import { Uuid, NonNilUuid, Variant, Version } from "./uuid.cp";
import { Timestamp, ContextV1, UUID_TICKS_BETWEEN_EPOCHS, getTimestamp } from "./timestamp.cp";
import { Builder } from "./builder.cp";
import { parseStr } from "./parser.cp";
import { Hyphenated } from "./fmt.cp";

const FEATURE_V1: bool = true;
const FEATURE_V6: bool = true;
const FEATURE_STD: bool = true;
const FEATURE_RNG: bool = true;
const FEATURE_TEST: bool = true;

/// Create a new version 1 UUID using the given timestamp and 6-byte node ID.
///
/// # References
///
/// * [UUID Version 1 in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-5.1)
@cfg(FEATURE_V1)
pub fn newV1(ts: Timestamp, node_id: [6]u8): Uuid {
    const g = ts.toGregorian();
    return Builder.fromGregorianTimestamp(g.ticks, g.counter, node_id).intoUuid();
}

/// Create a new version 1 UUID using the current system time, a random clock sequence, and node ID.
@cfg(FEATURE_V1)
pub fn nowV1(node_id: [6]u8): Uuid {
    let ctx = ContextV1.newRandom();
    const ts = Timestamp.nowV1(&ctx);
    return newV1(ts, node_id);
}

/// Create a new version 1 UUID using the current system time and a caller-provided [`ContextV1`].
@cfg(FEATURE_V1)
pub fn nowV1WithContext(ctx: *ContextV1, node_id: [6]u8): Uuid {
    const ts = Timestamp.nowV1(ctx);
    return newV1(ts, node_id);
}

/// Creates a guaranteed non-nil version 1 UUID from a timestamp and node ID.
@cfg(FEATURE_V1)
pub fn nonNilNewV1(ts: Timestamp, node_id: [6]u8): NonNilUuid {
    return NonNilUuid.newUnchecked(newV1(ts, node_id));
}

/// Creates a guaranteed non-nil version 1 UUID from the current system time and node ID.
@cfg(FEATURE_V1)
pub fn nonNilNowV1(node_id: [6]u8): NonNilUuid {
    return NonNilUuid.newUnchecked(nowV1(node_id));
}

/// Create a new version 6 sortable UUID using the given timestamp and 6-byte node ID.
///
/// Similar to version 1 UUIDs, except lexicographically sortable by timestamp.
///
/// # References
///
/// * [UUID Version 6 in RFC 9562](https://www.ietf.org/rfc/rfc9562.html#section-5.6)
@cfg(FEATURE_V6)
pub fn newV6(ts: Timestamp, node_id: [6]u8): Uuid {
    const g = ts.toGregorian();
    return Builder.fromSortedGregorianTimestamp(g.ticks, g.counter, node_id).intoUuid();
}

/// Create a new version 6 sortable UUID using the current system time, a random clock sequence, and node ID.
@cfg(FEATURE_V6)
pub fn nowV6(node_id: [6]u8): Uuid {
    let ctx = ContextV1.newRandom();
    const ts = Timestamp.nowV1(&ctx);
    return newV6(ts, node_id);
}

/// Create a new version 6 sortable UUID using the current system time and a caller-provided [`ContextV1`].
@cfg(FEATURE_V6)
pub fn nowV6WithContext(ctx: *ContextV1, node_id: [6]u8): Uuid {
    const ts = Timestamp.nowV1(ctx);
    return newV6(ts, node_id);
}

/// Creates a guaranteed non-nil version 6 UUID from a timestamp and node ID.
@cfg(FEATURE_V6)
pub fn nonNilNewV6(ts: Timestamp, node_id: [6]u8): NonNilUuid {
    return NonNilUuid.newUnchecked(newV6(ts, node_id));
}

/// Creates a guaranteed non-nil version 6 UUID from the current system time and node ID.
@cfg(FEATURE_V6)
pub fn nonNilNowV6(node_id: [6]u8): NonNilUuid {
    return NonNilUuid.newUnchecked(nowV6(node_id));
}

/// Self-test suite mirroring Rust `uuid/src/v1.rs` and `uuid/src/v6.rs` `mod tests`.
@cfg(FEATURE_TEST)
pub fn runV1V6SelfTests(): bool {
    const time_sec: u64 = 1_496_854_535;
    const time_frac: u32 = 812_946_000;
    const node: [6]u8 = [1, 2, 3, 4, 5, 6];
    let buf: [45]u8 = undefined;

    // 1. Version 1 deterministic vector test
    let ctx1 = ContextV1.new(0);
    const ts1 = Timestamp.fromUnixV1(&ctx1, time_sec, time_frac);
    const uuid_v1 = newV1(ts1, node);
    if (!nonNilNewV1(ts1, node).equalsUuid(uuid_v1)) { return false; }
    if (ver := uuid_v1.getVersion()) {
        if (ver != Version.Mac) { return false; }
    } else {
        return false;
    }
    if (uuid_v1.getVariant() != Variant.RFC4122) { return false; }

    const s_v1 = Hyphenated.fromUuid(uuid_v1).encodeLower(buf[0..45]);
    if (!strEq(s_v1, "20616934-4ba2-11e7-8000-010203040506")) { return false; }

    if (dec_ts := getTimestamp(uuid_v1)) {
        const g = dec_ts.toGregorian();
        if (g.ticks - UUID_TICKS_BETWEEN_EPOCHS != 14_968_545_358_129_460) { return false; }
    } else {
        return false;
    }

    const parsed_v1 = parseStr("20616934-4ba2-11e7-8000-010203040506");
    if (!parsed_v1.isOk() || !parsed_v1.value.equals(uuid_v1)) { return false; }

    // Version 1 now_v1 test
    const now1 = nowV1(node);
    if (now1.getVersionNum() != 1 || now1.getVariant() != Variant.RFC4122 || now1.isNil()) {
        return false;
    }

    // 2. Version 6 deterministic vector test
    let ctx6 = ContextV1.new(0);
    const ts6 = Timestamp.fromUnixV1(&ctx6, time_sec, time_frac);
    const uuid_v6 = newV6(ts6, node);
    if (!nonNilNewV6(ts6, node).equalsUuid(uuid_v6)) { return false; }
    if (ver := uuid_v6.getVersion()) {
        if (ver != Version.SortMac) { return false; }
    } else {
        return false;
    }
    if (uuid_v6.getVariant() != Variant.RFC4122) { return false; }

    const s_v6 = Hyphenated.fromUuid(uuid_v6).encodeLower(buf[0..45]);
    if (!strEq(s_v6, "1e74ba22-0616-6934-8000-010203040506")) { return false; }

    if (dec_ts6 := getTimestamp(uuid_v6)) {
        const g6 = dec_ts6.toGregorian();
        if (g6.ticks - UUID_TICKS_BETWEEN_EPOCHS != 14_968_545_358_129_460) { return false; }
    } else {
        return false;
    }

    // Version 6 now_v6 test
    const now6 = nowV6(node);
    if (now6.getVersionNum() != 6 || now6.getVariant() != Variant.RFC4122 || now6.isNil()) {
        return false;
    }

    // Version 6 chronological sorting check
    const ts6_later = Timestamp.fromUnixV1(&ctx6, time_sec + 10, time_frac);
    const uuid_v6_later = newV6(ts6_later, node);
    if (uuid_v6.compare(uuid_v6_later) >= 0) { return false; }

    // Version 1 & 6 node ID preservation across distinct MAC/node IDs
    const node_b: [6]u8 = [0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff];
    let ctx_wrap = ContextV1.new(0x3FFE);
    const ts_w1 = Timestamp.fromUnixV1(&ctx_wrap, time_sec, time_frac);
    const ts_w2 = Timestamp.fromUnixV1(&ctx_wrap, time_sec, time_frac);
    const ts_w3 = Timestamp.fromUnixV1(&ctx_wrap, time_sec, time_frac);
    const u1_w1 = newV1(ts_w1, node_b);
    const u1_w2 = newV1(ts_w2, node_b);
    const u1_w3 = newV1(ts_w3, node_b);
    if (u1_w1.equals(u1_w2) || u1_w2.equals(u1_w3) || u1_w1.equals(u1_w3)) { return false; }
    if (nid := u1_w1.getNodeId()) {
        if (nid[0] != 0xaa || nid[5] != 0xff) { return false; }
    } else {
        return false;
    }

    const u6_w1 = newV6(ts_w1, node_b);
    const u6_w2 = newV6(ts_w2, node_b);
    const u6_w3 = newV6(ts_w3, node_b);
    if (u6_w1.equals(u6_w2) || u6_w2.equals(u6_w3)) { return false; }
    if (u6_w1.compare(u6_w2) >= 0) { return false; }
    if (nid6 := u6_w1.getNodeId()) {
        if (nid6[0] != 0xaa || nid6[5] != 0xff) { return false; }
    } else {
        return false;
    }

    // nowV1WithContext & nowV6WithContext tests
    const now1_ctx = nowV1WithContext(&ctx_wrap, node_b);
    const now6_ctx = nowV6WithContext(&ctx_wrap, node_b);
    if (now1_ctx.getVersionNum() != 1 || now1_ctx.getVariant() != Variant.RFC4122) { return false; }
    if (now6_ctx.getVersionNum() != 6 || now6_ctx.getVariant() != Variant.RFC4122) { return false; }
    if (nonNilNowV1(node_b).get().isNil() || nonNilNowV6(node_b).get().isNil()) { return false; }

    // Manual Gregorian timestamp vectors from Rust v1.rs & v6.rs doc examples
    const ts_manual1 = Timestamp.fromGregorianTime(14976234442241191232, 42);
    const u1_manual = newV1(ts_manual1, node);
    const s1_manual = Hyphenated.fromUuid(u1_manual).encodeLower(buf[0..45]);
    if (!strEq(s1_manual, "b2c1ad40-45e0-1fd6-802a-010203040506")) { return false; }

    const ts_manual6 = Timestamp.fromGregorianTime(14976241191231231313, 42);
    const u6_manual = newV6(ts_manual6, node);
    const s6_manual = Hyphenated.fromUuid(u6_manual).encodeLower(buf[0..45]);
    if (!strEq(s6_manual, "fd64c041-1e91-6551-802a-010203040506")) { return false; }

    return true;
}
