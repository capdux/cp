// Source: crates.io/uuid (https://github.com/uuid-rs/uuid)
// Unified public exports for @cap/uuid-v7 (1:1 Rust `uuid` crate parity + legacy thin wrappers).

export * from "./error.cp";
export * from "./uuid.cp";
export * from "./parser.cp";
export * from "./fmt.cp";
export * from "./timestamp.cp";
export * from "./builder.cp";
export * from "./v1_v6.cp";
export * from "./v3_v5.cp";
export * from "./v4_v7_v8.cp";
export * from "./external.cp";
export * from "./macros.cp";

import { runErrorSelfTests } from "./error.cp";
import { Uuid, Variant, runUuidCoreSelfTests } from "./uuid.cp";
import { parseStr, runParserSelfTests } from "./parser.cp";
import { Hyphenated, runFmtSelfTests } from "./fmt.cp";
import { decodeUnixTimestampMillis, runTimestampSelfTests } from "./timestamp.cp";
import { Builder, runBuilderSelfTests } from "./builder.cp";
import { runV1V6SelfTests } from "./v1_v6.cp";
import { runV3V5SelfTests } from "./v3_v5.cp";
import { runV4V7V8SelfTests } from "./v4_v7_v8.cp";
import { runExternalSelfTests } from "./external.cp";
import { runMacrosSelfTests } from "./macros.cp";

const FEATURE_TEST: bool = true;

// ============================================================================
// Legacy @cap/uuid-v7 thin compatibility wrappers (delegating to official API)
// ============================================================================

/// Legacy `@cap/uuid-v7` alias for [`Uuid`].
pub type UuidV7 = Uuid;

/// Constructs an RFC 9562 UUIDv7 from a 48-bit Unix millisecond timestamp and 10 random bytes.
pub fn fromParts(timestamp_ms: u64, rand_bytes: [10]u8): UuidV7 {
    return Builder.fromUnixTimestampMillis(timestamp_ms, rand_bytes).intoUuid();
}

/// Extracts the 48-bit Unix millisecond timestamp from a UUIDv7.
pub fn timestampMs(u: UuidV7): u64 {
    return decodeUnixTimestampMillis(u);
}

/// Extracts the 4-bit UUID version nibble (`(bytes[6] >> 4) & 0x0F`).
pub fn version(u: UuidV7): u8 {
    return u.getVersionNum() as u8;
}

/// Returns true if the UUID has the RFC 4122 / RFC 9562 variant (`10xx`).
pub fn isRfcVariant(u: UuidV7): bool {
    return u.getVariant() == Variant.RFC4122;
}

/// Formats `u` as a strict 36-byte lowercase hyphenated UUID. Returns `36`, or `0` if `out.len < 36`.
pub fn formatHyphenated(u: UuidV7, out: []u8): usize {
    if (out.len < 36) {
        return 0;
    }
    return Hyphenated.fromUuid(u).encodeLower(out).len;
}

/// Parses a hyphenated or compact 32-hex UUIDv7 string into `out`, enforcing v7 and RFC variant.
pub fn parse(s: string, out: *UuidV7): bool {
    if (s.len != 36 && s.len != 32) {
        return false;
    }
    const res = parseStr(s);
    if (!res.isOk()) {
        return false;
    }
    const u = res.value;
    if (u.getVersionNum() != 7 || u.getVariant() != Variant.RFC4122) {
        return false;
    }
    out.bytes = u.bytes;
    return true;
}

/// Returns true if `s` is a valid RFC 9562 UUIDv7 string (hyphenated or compact 32-hex).
pub fn isValidUuidV7(s: string): bool {
    let dummy: UuidV7 = Uuid.nil();
    return parse(s, &dummy);
}

/// Lexicographical (chronological) comparison of two UUIDv7 values (`-1`, `0`, `1`).
pub fn compare(a: UuidV7, b: UuidV7): i32 {
    return a.compare(b);
}

/// Self-test suite verifying backward-compatible legacy `@cap/uuid-v7` thin wrappers.
@cfg(FEATURE_TEST)
pub fn runLegacyCompatSelfTests(): bool {
    const rand10: [10]u8 = [0x0c, 0xc3, 0x18, 0xc4, 0xdc, 0x0c, 0x0c, 0x07, 0x39, 0x8f];
    const u_early = fromParts(1645557742000, rand10);
    const u_late = fromParts(1645557743000, rand10);

    if (timestampMs(u_early) != 1645557742000) { return false; }
    if (version(u_early) != 7) { return false; }
    if (!isRfcVariant(u_early)) { return false; }
    if (compare(u_early, u_late) >= 0) { return false; }
    if (compare(u_late, u_early) <= 0) { return false; }
    if (compare(u_early, u_early) != 0) { return false; }

    let out_buf: [40]u8 = undefined;
    let small_buf: [16]u8 = undefined;
    if (formatHyphenated(u_early, small_buf[0..16]) != 0) { return false; }
    const n = formatHyphenated(u_early, out_buf[0..40]);
    if (n != 36) { return false; }

    let parsed_out: UuidV7 = Uuid.nil();
    if (!parse(out_buf[0..36], &parsed_out)) { return false; }
    if (compare(parsed_out, u_early) != 0) { return false; }
    if (!isValidUuidV7(out_buf[0..36])) { return false; }

    // Non-v7 UUIDs must be rejected by legacy UUIDv7 validator
    if (isValidUuidV7("67e55044-10b1-426f-9247-bb680e5fe0c8")) { return false; }
    if (isValidUuidV7("00000000-0000-0000-0000-000000000000")) { return false; }
    if (isValidUuidV7("invalid")) { return false; }

    return true;
}

/// Runs the complete self-test suite across all 11 `uuid` submodules and legacy wrappers.
@cfg(FEATURE_TEST)
pub fn runAllUuidSelfTests(): bool {
    if (!runErrorSelfTests()) { return false; }
    if (!runUuidCoreSelfTests()) { return false; }
    if (!runParserSelfTests()) { return false; }
    if (!runFmtSelfTests()) { return false; }
    if (!runTimestampSelfTests()) { return false; }
    if (!runBuilderSelfTests()) { return false; }
    if (!runV1V6SelfTests()) { return false; }
    if (!runV3V5SelfTests()) { return false; }
    if (!runV4V7V8SelfTests()) { return false; }
    if (!runExternalSelfTests()) { return false; }
    if (!runMacrosSelfTests()) { return false; }
    if (!runLegacyCompatSelfTests()) { return false; }
    return true;
}
