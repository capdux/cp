// Source: crates.io/uuid (https://github.com/uuid-rs/uuid)
// UUID string and ASCII byte parsing utilities mirroring Rust uuid/src/parser.rs.

import { UuidError, ErrorKind, ErrorKindTag, InvalidUuid, RequestedUuid, eqIgnoreAsciiCase } from "./error.cp";
import { Bytes, Uuid, UuidResult, Variant, Version } from "./uuid.cp";

const FEATURE_STD: bool = true;
const FEATURE_TEST: bool = true;

/// Internal lightweight parse outcome carrying either 16 decoded bytes or [`InvalidUuid`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BytesParseResult {
    /// True if parsing succeeded.
    pub is_ok: bool,
    /// Decoded 16 UUID bytes when `is_ok == true`.
    pub bytes: Bytes,
    /// Lightweight invalid-input descriptor when `is_ok == false`.
    pub invalid: InvalidUuid,

    /// Constructs a successful `BytesParseResult`.
    pub static fn okBytes(bytes: Bytes): BytesParseResult {
        return BytesParseResult {
            is_ok: true,
            bytes: bytes,
            invalid: InvalidUuid.init("", RequestedUuid.Any),
        };
    }

    /// Constructs a failed `BytesParseResult`.
    pub static fn fail(input: []const u8, requested: RequestedUuid): BytesParseResult {
        const zero: [16]u8 = [0; 16];
        return BytesParseResult {
            is_ok: false,
            bytes: zero,
            invalid: InvalidUuid.init(input, requested),
        };
    }

    /// Returns true if parsing succeeded.
    pub fn isOk(): bool {
        return _.is_ok;
    }

    /// Returns true if parsing failed.
    pub fn isErr(): bool {
        return !_.is_ok;
    }
}

/// Decodes 32 hexadecimal ASCII characters into 16 bytes, returning `null` if
/// any character is not a valid hexadecimal digit.
///
/// Direct 1:1 port of Rust `uuid::parser::decode_hex32`.
pub fn decodeHex32(hex: [32]u8): Bytes? {
    let nibbles: [32]u8 = [
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    ];
    let bad: u8 = 0;

    let i: usize = 0;
    while (i < 32) {
        const c: u8 = hex[i];

        // '0'..='9' map to 0..=9; 'a'..='f' and 'A'..='F' (via `| 0x20`) map to
        // 0..=5, offset by 10 to land in 10..=15.
        const digit: u8 = c -% 48;
        const alpha: u8 = (c | 0x20) -% 97;

        const is_digit: bool = digit < 10;
        const is_alpha: bool = alpha < 6;

        if (is_digit) {
            nibbles[i] = digit;
        } else {
            nibbles[i] = alpha +% 10;
        }

        if (!is_digit && !is_alpha) {
            bad = bad | 1;
        }

        i += 1;
    }

    if (bad != 0) {
        return null;
    }

    let buf: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let j: usize = 0;
    while (j < 16) {
        buf[j] = (nibbles[j * 2] << 4) | nibbles[j * 2 + 1];
        j += 1;
    }

    return buf;
}

/// Parses a 32-character non-hyphenated simple UUID byte slice.
///
/// When `speculative` is true, errors report [`RequestedUuid.Any`] instead of [`RequestedUuid.Simple`].
pub fn parseSimple(s: []const u8, speculative: bool): BytesParseResult {
    const req: RequestedUuid = if (speculative) RequestedUuid.Any else RequestedUuid.Simple;
    if (s.len != 32) {
        return BytesParseResult.fail(s, req);
    }

    let hex: [32]u8 = undefined;
    let i: usize = 0;
    while (i < 32) {
        hex[i] = s[i];
        i += 1;
    }

    if (buf := decodeHex32(hex)) {
        return BytesParseResult.okBytes(buf);
    }
    return BytesParseResult.fail(s, req);
}

/// Parses a 36-character hyphenated UUID byte slice (`8-4-4-4-12`).
pub fn parseHyphenated(s: []const u8): BytesParseResult {
    if (s.len != 36) {
        return BytesParseResult.fail(s, RequestedUuid.Hyphenated);
    }

    // First, ensure the hyphens appear in the right places: 8, 13, 18, 23
    if (s[8] != 45 || s[13] != 45 || s[18] != 45 || s[23] != 45) {
        return BytesParseResult.fail(s, RequestedUuid.Hyphenated);
    }

    // Gather the 32 hex characters, skipping the four hyphens
    let hex: [32]u8 = undefined;
    let i: usize = 0;
    while (i < 8) {
        hex[i] = s[i];
        i += 1;
    }
    while (i < 12) {
        hex[i] = s[i + 1];
        i += 1;
    }
    while (i < 16) {
        hex[i] = s[i + 2];
        i += 1;
    }
    while (i < 20) {
        hex[i] = s[i + 3];
        i += 1;
    }
    while (i < 32) {
        hex[i] = s[i + 4];
        i += 1;
    }

    if (buf := decodeHex32(hex)) {
        return BytesParseResult.okBytes(buf);
    }
    return BytesParseResult.fail(s, RequestedUuid.Hyphenated);
}

/// Parses a 38-character braced UUID byte slice (`{xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx}`).
pub fn parseBraced(input: []const u8): BytesParseResult {
    if (input.len == 38 && input[0] == 123 && input[37] == 125) {
        const res = parseHyphenated(input[1..37]);
        if (res.isOk()) {
            return res;
        }
        return BytesParseResult.fail(input, RequestedUuid.Braced);
    }
    return BytesParseResult.fail(input, RequestedUuid.Braced);
}

/// Parses a 45-character URN UUID byte slice (`urn:uuid:xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`, case-insensitive prefix).
pub fn parseUrn(input: []const u8): BytesParseResult {
    if (input.len == 45 && eqIgnoreAsciiCase(input[0..9], "urn:uuid:")) {
        const res = parseHyphenated(input[9..45]);
        if (res.isOk()) {
            return res;
        }
        return BytesParseResult.fail(input, RequestedUuid.Urn);
    }
    return BytesParseResult.fail(input, RequestedUuid.Urn);
}

/// Attempts to parse any supported UUID format (simple, hyphenated, braced, or URN) from raw bytes.
pub fn tryParseRaw(input: []const u8): BytesParseResult {
    if (input.len == 32) {
        return parseSimple(input, true);
    }
    if (input.len == 36) {
        const res = parseHyphenated(input);
        if (res.isOk()) {
            return res;
        }
        return BytesParseResult.fail(input, RequestedUuid.Any);
    }
    if (input.len == 38 && input[0] == 123 && input[37] == 125) {
        const res = parseHyphenated(input[1..37]);
        if (res.isOk()) {
            return res;
        }
        return BytesParseResult.fail(input, RequestedUuid.Any);
    }
    if (input.len == 45) {
        if (eqIgnoreAsciiCase(input[0..9], "urn:uuid:")) {
            const res = parseHyphenated(input[9..45]);
            if (res.isOk()) {
                return res;
            }
            return BytesParseResult.fail(input, RequestedUuid.Any);
        }
        return BytesParseResult.fail(input, RequestedUuid.Any);
    }
    return BytesParseResult.fail(input, RequestedUuid.Any);
}

/// Parses a [`Uuid`] from a string of hexadecimal digits with optional hyphens.
///
/// Any of the formats generated by this library (simple, hyphenated, URN,
/// Microsoft braced GUID) are supported by this parsing function.
/// Generates detailed user-facing error diagnostics on failure.
///
/// Mirrors Rust `Uuid::parse_str`.
pub fn parseStr(input: string): UuidResult {
    const res = tryParseRaw(input);
    if (res.isOk()) {
        return UuidResult.okVal(Uuid.fromBytes(res.bytes));
    }
    return UuidResult.fail(res.invalid.intoErr());
}

/// Parses a [`Uuid`] from a string of hexadecimal digits with optional hyphens.
///
/// Fast-path parser mirroring Rust `Uuid::try_parse`; returns a generic
/// `ParseOther("failed to parse a UUID")` error on failure without running
/// detailed diagnostic classification.
pub fn tryParse(input: string): UuidResult {
    return tryParseAscii(input);
}

/// Parses a [`Uuid`] from an ASCII byte slice.
///
/// Mirrors Rust `Uuid::try_parse_ascii`.
pub fn tryParseAscii(input: []const u8): UuidResult {
    const res = tryParseRaw(input);
    if (res.isOk()) {
        return UuidResult.okVal(Uuid.fromBytes(res.bytes));
    }
    return UuidResult.fail(UuidError.parseOther("failed to parse a UUID"));
}

/// Parses a [`Uuid`] from a string slice, mirroring Rust `impl FromStr for Uuid`.
pub fn fromStr(uuid_str: string): UuidResult {
    return parseStr(uuid_str);
}

/// Self-test suite mirroring Rust `uuid/src/parser.rs` `mod tests`.
@cfg(FEATURE_TEST)
pub fn runParserSelfTests(): bool {
    // 1. Valid formats must all parse to the same Uuid
    const r_hyph = parseStr("67e55044-10b1-426f-9247-bb680e5fe0c8");
    const r_simp = parseStr("67e5504410b1426f9247bb680e5fe0c8");
    const r_urn = parseStr("urn:uuid:67e55044-10b1-426f-9247-bb680e5fe0c8");
    const r_guid = parseStr("{67e55044-10b1-426f-9247-bb680e5fe0c8}");
    const r_urn_upper = parseStr("URN:UUID:67e55044-10b1-426f-9247-bb680e5fe0c8");
    const r_urn_mixed = parseStr("Urn:Uuid:67e55044-10b1-426f-9247-bb680e5fe0c8");

    if (!r_hyph.isOk() || !r_simp.isOk() || !r_urn.isOk() || !r_guid.isOk()) {
        return false;
    }
    if (!r_urn_upper.isOk() || !r_urn_mixed.isOk()) {
        return false;
    }
    if (!r_hyph.value.equals(r_simp.value)) { return false; }
    if (!r_hyph.value.equals(r_urn.value)) { return false; }
    if (!r_hyph.value.equals(r_guid.value)) { return false; }
    if (!r_hyph.value.equals(r_urn_upper.value)) { return false; }
    if (!r_hyph.value.equals(r_urn_mixed.value)) { return false; }

    // Verify version and variant on parsed v4 UUID
    if (ver := r_hyph.value.getVersion()) {
        if (ver != Version.Random) { return false; }
    } else {
        return false;
    }
    if (r_hyph.value.getVariant() != Variant.RFC4122) { return false; }

    // Nil parsing
    const r_nil_simp = parseStr("00000000000000000000000000000000");
    const r_nil_hyph = parseStr("00000000-0000-0000-0000-000000000000");
    if (!r_nil_simp.isOk() || !r_nil_simp.value.isNil()) { return false; }
    if (!r_nil_hyph.isOk() || !r_nil_hyph.value.isNil()) { return false; }

    // 2. Detailed error diagnostics matching Rust parser tests
    const e_empty = parseStr("");
    if (!e_empty.isErr() || !e_empty.err.equals(UuidError.parseLength(0))) { return false; }

    const e_braces = parseStr("{}");
    if (!e_braces.isErr() || !e_braces.err.equals(UuidError.parseGroupCount(1))) { return false; }

    const e_bang = parseStr("!");
    if (!e_bang.isErr() || !e_bang.err.equals(UuidError.parseChar(33, 0))) { return false; }

    const e_grp4_long = parseStr("F9168C5E-CEB2-4faa-B6BF-329BF39FA1E45");
    if (!e_grp4_long.isErr() || !e_grp4_long.err.equals(UuidError.parseGroupLength(4, 13, 25))) {
        return false;
    }

    const e_grp3_short = parseStr("F9168C5E-CEB2-4faa-BBF-329BF39FA1E4");
    if (!e_grp3_short.isErr() || !e_grp3_short.err.equals(UuidError.parseGroupLength(3, 3, 20))) {
        return false;
    }

    const e_bad_char = parseStr("F9168C5E-CEB2-4faa-BGBF-329BF39FA1E4");
    if (!e_bad_char.isErr() || !e_bad_char.err.equals(UuidError.parseChar(71, 20))) {
        return false;
    }

    const e_grp_cnt2 = parseStr("F9168C5E-CEB2F4faaFB6BFF329BF39FA1E4");
    if (!e_grp_cnt2.isErr() || !e_grp_cnt2.err.equals(UuidError.parseGroupCount(2))) {
        return false;
    }

    const e_grp_cnt3 = parseStr("F9168C5E-CEB2-4faaFB6BFF329BF39FA1E4");
    if (!e_grp_cnt3.isErr() || !e_grp_cnt3.err.equals(UuidError.parseGroupCount(3))) {
        return false;
    }

    const e_grp_cnt4 = parseStr("F9168C5E-CEB2-4faa-B6BFF329BF39FA1E4");
    if (!e_grp_cnt4.isErr() || !e_grp_cnt4.err.equals(UuidError.parseGroupCount(4))) {
        return false;
    }

    const e_short_simp = parseStr("67e5504410b1426f9247bb680e5fe0c");
    if (!e_short_simp.isErr() || !e_short_simp.err.equals(UuidError.parseLength(31))) {
        return false;
    }

    const e_long_simp = parseStr("67e5504410b1426f9247bb680e5fe0c88");
    if (!e_long_simp.isErr() || !e_long_simp.err.equals(UuidError.parseLength(33))) {
        return false;
    }

    const e_bad_simp = parseStr("67e5504410b1426%9247bb680e5fe0c8");
    if (!e_bad_simp.isErr() || !e_bad_simp.err.equals(UuidError.parseChar(37, 15))) {
        return false;
    }

    const e_urn_bad = parseStr("urn:uuid:urae0c8");
    if (!e_urn_bad.isErr() || !e_urn_bad.err.equals(UuidError.parseChar(117, 9))) {
        return false;
    }

    // Additional Rust parser.rs negative diagnostic vectors
    const e_short_groups = parseStr("F9168C5E-CEB2-4faa");
    if (!e_short_groups.isErr() || !e_short_groups.err.equals(UuidError.parseGroupCount(3))) {
        return false;
    }

    const e_mid_x = parseStr("F9168C5E-CEB2-4faaXB6BFF329BF39FA1E4");
    if (!e_mid_x.isErr() || !e_mid_x.err.equals(UuidError.parseChar(88, 18))) {
        return false;
    }

    const e_unclosed_brace = parseStr("{F9168C5E-CEB2-4faa9B6BFF329BF39FA1E41");
    if (!e_unclosed_brace.isErr() || !e_unclosed_brace.err.equals(UuidError.parseChar(123, 0))) {
        return false;
    }

    const e_braced_3grp = parseStr("{F9168C5E-CEB2-4faa9B6BFF329BF39FA1E41}");
    if (!e_braced_3grp.isErr() || !e_braced_3grp.err.equals(UuidError.parseGroupCount(3))) {
        return false;
    }

    const e_grp1_short = parseStr("F9168C5E-CEB-24fa-eB6BFF32-BF39FA1E4");
    if (!e_grp1_short.isErr() || !e_grp1_short.err.equals(UuidError.parseGroupLength(1, 3, 10))) {
        return false;
    }

    const e_grp4_short = parseStr("01020304-1112-2122-3132-41424344");
    if (!e_grp4_short.isErr() || !e_grp4_short.err.equals(UuidError.parseGroupLength(4, 8, 25))) {
        return false;
    }

    const e_simp_g = parseStr("67e5504410b1426f9247bb680e5fe0cg8");
    if (!e_simp_g.isErr() || !e_simp_g.err.equals(UuidError.parseChar(103, 31))) {
        return false;
    }

    const e_36_no_hyph = parseStr("231231212212423424324323477343246663");
    if (!e_36_no_hyph.isErr() || !e_36_no_hyph.err.equals(UuidError.parseGroupCount(1))) {
        return false;
    }

    const e_braced_no_hyph = parseStr("{00000000000000000000000000000000}");
    if (!e_braced_no_hyph.isErr() || !e_braced_no_hyph.err.equals(UuidError.parseGroupCount(1))) {
        return false;
    }

    const e_simp_x = parseStr("67e550X410b1426f9247bb680e5fe0cd");
    if (!e_simp_x.isErr() || !e_simp_x.err.equals(UuidError.parseChar(88, 6))) {
        return false;
    }

    const e_one_hyph = parseStr("67e550-4105b1426f9247bb680e5fe0c");
    if (!e_one_hyph.isErr() || !e_one_hyph.err.equals(UuidError.parseGroupCount(2))) {
        return false;
    }

    const e_grp3_long = parseStr("F9168C5E-CEB2-4faa-B6BF1-02BF39FA1E4");
    if (!e_grp3_long.isErr() || !e_grp3_long.err.equals(UuidError.parseGroupLength(3, 5, 20))) {
        return false;
    }

    // Strict format-specific parser diagnostics
    const e_strict_simp = parseSimple("550e8400-e29b-41d4-a716-446655440000", false);
    if (!e_strict_simp.isErr() || !e_strict_simp.invalid.intoErr().equals(UuidError.parseChar(45, 8))) {
        return false;
    }

    const e_strict_urn = parseUrn("550e8400-e29b-41d4-a716-446655440000");
    if (!e_strict_urn.isErr() || !e_strict_urn.invalid.intoErr().equals(UuidError.parseChar(53, 0))) {
        return false;
    }

    const e_strict_urn_colon = parseUrn(":550e8400-e29b-41d4-a716-446655440000");
    if (!e_strict_urn_colon.isErr() || !e_strict_urn_colon.invalid.intoErr().equals(UuidError.parseChar(58, 0))) {
        return false;
    }

    const e_strict_braced = parseBraced("550e8400-e29b-41d4-a716-446655440000");
    if (!e_strict_braced.isErr() || !e_strict_braced.invalid.intoErr().equals(UuidError.parseChar(53, 0))) {
        return false;
    }

    const e_double_braced = parseBraced("{{550e8400-e29b-41d4-a716-446655440000}}");
    if (!e_double_braced.isErr() || !e_double_braced.invalid.intoErr().equals(UuidError.parseChar(123, 1))) {
        return false;
    }

    // 3. tryParseAscii with embedded NUL byte must fail cleanly
    const nul_input: [36]u8 = [
        54, 55, 101, 53, 53, 48, 52, 52, 45, 49, 48, 98, 49, 45, 52, 50, 54, 102, 45,
        57, 50, 52, 55, 45, 98, 98, 54, 56, 48, 101, 53, 0, 101, 48, 99, 56,
    ];
    if (!tryParseAscii(nul_input[0..36]).isErr()) {
        return false;
    }

    return true;
}
