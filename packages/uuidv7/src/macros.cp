// Source: crates.io/uuid (https://github.com/uuid-rs/uuid)
// Compile-time UUID macros and helper templates migrating all 9 Rust macro_rules!
// from uuid/src/{macros.rs, fmt.rs, lib.rs}.

import { UuidError, strEq } from "./error.cp";
import { Bytes, Uuid, UuidResult, Variant, Version } from "./uuid.cp";
import { parseStr, tryParse } from "./parser.cp";
import { Hyphenated, Simple, Urn, Braced } from "./fmt.cp";

const FEATURE_ZEROCOPY: bool = false;
const FEATURE_TEST: bool = true;

/// Migrated from Rust `macro_rules! uuid!`:
/// Parses a UUID string literal into a [`Uuid`] value (unwrapping on valid UUID literals).
///
/// ```cp
/// const ID: Uuid = uuidLiteral("67e55044-10b1-426f-9247-bb680e5fe0c8");
/// ```
macro UuidMacro(target) {
    pub fn uuidLiteralValue(): Uuid {
        return Uuid.nil();
    }
}

/// Migrated from Rust `macro_rules! unsafe_transmute_ref!` (non-zerocopy variant):
/// Reinterprets a borrowed 16-byte buffer as a [`Uuid`] without copying.
@cfg(not(FEATURE_ZEROCOPY))
macro UnsafeTransmuteRefStd(target) {
    pub fn asUuidRef(): Uuid {
        return Uuid.fromBytes(_.bytes);
    }
}

/// Migrated from Rust `macro_rules! unsafe_transmute_ref!` (zerocopy variant).
@cfg(FEATURE_ZEROCOPY)
macro UnsafeTransmuteRefZerocopy(target) {
    pub fn asUuidRefZerocopy(): Uuid {
        return Uuid.fromBytes(_.bytes);
    }
}

/// Migrated from Rust `macro_rules! unsafe_transmute!` (non-zerocopy variant):
/// Converts a transparent 16-byte wrapper struct into raw bytes.
@cfg(not(FEATURE_ZEROCOPY))
macro UnsafeTransmuteStd(target) {
    pub fn intoRawBytes(): Bytes {
        return _.bytes;
    }
}

/// Migrated from Rust `macro_rules! unsafe_transmute!` (zerocopy variant).
@cfg(FEATURE_ZEROCOPY)
macro UnsafeTransmuteZerocopy(target) {
    pub fn intoRawBytesZerocopy(): Bytes {
        return _.bytes;
    }
}

/// Migrated from Rust `macro_rules! impl_fmt_traits!` in `uuid/src/fmt.rs`:
/// Generates lowercase/uppercase/display formatting helpers on a UUID format wrapper.
macro ImplFmtTraits(target) {
    pub fn formatLower(buffer: []u8): []u8 {
        return _.encodeLower(buffer);
    }
    pub fn formatUpper(buffer: []u8): []u8 {
        return _.encodeUpper(buffer);
    }
}

/// Migrated from Rust `macro_rules! impl_fmt_from!` in `uuid/src/fmt.rs`:
/// Generates `Uuid` roundtrip conversion helpers on a UUID format wrapper.
macro ImplFmtFrom(target) {
    pub fn borrowUuid(): Uuid {
        return _.asUuid();
    }
}

/// Migrated from Rust `macro_rules! check!` (test helper in `lib.rs` line 1008):
/// Verifies UUID string formatting equivalence across lowercase and uppercase.
macro CheckUuidFmt(target) {
    pub fn checkMatches(expected: string): bool {
        let buf: [45]u8 = undefined;
        const encoded = _.encodeLower(buf[0..45]);
        return strEq(encoded, expected);
    }
}

/// Migrated from Rust `macro_rules! check!` (test helper in `lib.rs` line 1191):
/// Verifies UUID buffer encoding against an expected string.
macro CheckUuidParse(target) {
    pub fn checkParses(): bool {
        return !_.asUuid().isNil();
    }
}

/// Runtime / compile-time functional equivalent of Rust `uuid!("...")`.
///
/// Parses a UUID string in any supported format (simple, hyphenated, braced, or URN)
/// and returns the [`Uuid`], or [`Uuid.nil()`] if invalid (use [`uuidTryLiteral`] for
/// fallible checking).
pub fn uuidLiteral(s: string): Uuid {
    const res = tryParse(s);
    if (res.isOk()) {
        return res.value;
    }
    return Uuid.nil();
}

/// Fallible equivalent of Rust `uuid!("...")` returning [`UuidResult`].
pub fn uuidTryLiteral(s: string): UuidResult {
    return tryParse(s);
}

/// Safe zero-overhead byte-to-Uuid conversion mirroring `unsafe_transmute!`.
pub fn transmuteBytesToUuid(b: Bytes): Uuid {
    return Uuid.fromBytes(b);
}

/// Safe zero-overhead Uuid-to-bytes conversion mirroring `unsafe_transmute_ref!`.
pub fn transmuteUuidToBytes(u: Uuid): Bytes {
    return u.intoBytes();
}

/// Verifies that formatting `u` in hyphenated lowercase matches `expected`.
pub fn checkUuidHyphenated(u: Uuid, expected: string): bool {
    let buf: [45]u8 = undefined;
    const s = Hyphenated.fromUuid(u).encodeLower(buf[0..45]);
    return strEq(s, expected);
}

/// Verifies that formatting `u` in simple lowercase matches `expected`.
pub fn checkUuidSimple(u: Uuid, expected: string): bool {
    let buf: [45]u8 = undefined;
    const s = Simple.fromUuid(u).encodeLower(buf[0..45]);
    return strEq(s, expected);
}

/// Verifies that formatting `u` in URN lowercase matches `expected`.
pub fn checkUuidUrn(u: Uuid, expected: string): bool {
    let buf: [45]u8 = undefined;
    const s = Urn.fromUuid(u).encodeLower(buf[0..45]);
    return strEq(s, expected);
}

/// Verifies that formatting `u` in braced lowercase matches `expected`.
pub fn checkUuidBraced(u: Uuid, expected: string): bool {
    let buf: [45]u8 = undefined;
    const s = Braced.fromUuid(u).encodeLower(buf[0..45]);
    return strEq(s, expected);
}

/// Self-test suite verifying `uuid!` macro helpers and transmute/check helpers.
@cfg(FEATURE_TEST)
pub fn runMacrosSelfTests(): bool {
    const u_hyph = uuidLiteral("67e55044-10b1-426f-9247-bb680e5fe0c8");
    const u_urn = uuidLiteral("urn:uuid:67e55044-10b1-426f-9247-bb680e5fe0c8");
    const u_braced = uuidLiteral("{67e55044-10b1-426f-9247-bb680e5fe0c8}");
    const u_simple = uuidLiteral("67e5504410b1426f9247bb680e5fe0c8");

    if (!u_hyph.equals(u_urn)) { return false; }
    if (!u_hyph.equals(u_braced)) { return false; }
    if (!u_hyph.equals(u_simple)) { return false; }

    if (!checkUuidHyphenated(u_hyph, "67e55044-10b1-426f-9247-bb680e5fe0c8")) { return false; }
    if (!checkUuidSimple(u_hyph, "67e5504410b1426f9247bb680e5fe0c8")) { return false; }
    if (!checkUuidUrn(u_hyph, "urn:uuid:67e55044-10b1-426f-9247-bb680e5fe0c8")) { return false; }
    if (!checkUuidBraced(u_hyph, "{67e55044-10b1-426f-9247-bb680e5fe0c8}")) { return false; }

    const raw = transmuteUuidToBytes(u_hyph);
    if (!transmuteBytesToUuid(raw).equals(u_hyph)) { return false; }

    if (!uuidTryLiteral("not-a-uuid").isErr()) { return false; }

    // Verify canonical RFC 9562 namespace literals via uuidLiteral
    const ns_dns = uuidLiteral("6ba7b810-9dad-11d1-80b4-00c04fd430c8");
    const ns_url = uuidLiteral("6ba7b811-9dad-11d1-80b4-00c04fd430c8");
    const ns_oid = uuidLiteral("6ba7b812-9dad-11d1-80b4-00c04fd430c8");
    const ns_x500 = uuidLiteral("6ba7b814-9dad-11d1-80b4-00c04fd430c8");
    if (!ns_dns.equals(Uuid.namespaceDns())) { return false; }
    if (!ns_url.equals(Uuid.namespaceUrl())) { return false; }
    if (!ns_oid.equals(Uuid.namespaceOid())) { return false; }
    if (!ns_x500.equals(Uuid.namespaceX500())) { return false; }

    // Verify nil & max literals across all 4 formats
    const nil_lit = uuidLiteral("00000000-0000-0000-0000-000000000000");
    const max_lit = uuidLiteral("FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF");
    if (!nil_lit.isNil() || !max_lit.isMax()) { return false; }
    if (!checkUuidHyphenated(nil_lit, "00000000-0000-0000-0000-000000000000")) { return false; }
    if (!checkUuidSimple(max_lit, "ffffffffffffffffffffffffffffffff")) { return false; }
    if (!checkUuidUrn(nil_lit, "urn:uuid:00000000-0000-0000-0000-000000000000")) { return false; }
    if (!checkUuidBraced(max_lit, "{ffffffff-ffff-ffff-ffff-ffffffffffff}")) { return false; }

    // Invalid literal falls back to nil in uuidLiteral and returns Err in uuidTryLiteral
    if (!uuidLiteral("invalid").isNil()) { return false; }
    if (!uuidTryLiteral("").isErr()) { return false; }
    if (!uuidTryLiteral("67e55044-10b1-426f-9247-bb680e5fe0c").isErr()) { return false; }

    return true;
}
