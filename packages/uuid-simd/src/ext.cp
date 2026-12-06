// High-level `Uuid`, `Simple`, `Hyphenated` adapters (mirrors `uuid-simd@0.8.0/src/ext.rs`).

import { AsciiCase } from "./spec.cp";
import { UuidError, UuidErrorKind, ParseResult } from "./error.cp";
import { parseSimpleSimd, parseHyphenatedSimd } from "./parse.cp";
import { formatSimpleSimd, formatHyphenatedSimd } from "./format.cp";

fn hasUrnPrefix(src: []const u8): bool {
    if (src.len < 9) {
        return false;
    }
    return src[0] == 'u'
        && src[1] == 'r'
        && src[2] == 'n'
        && src[3] == ':'
        && src[4] == 'u'
        && src[5] == 'u'
        && src[6] == 'i'
        && src[7] == 'd'
        && src[8] == ':';
}

/// Formatting adapter for the 32-character simple UUID representation (`uuid_simd::Simple`).
pub struct Simple {
    pub bytes: [16]u8,

    /// Formats this UUID as 32 lowercase ASCII hex bytes (`fmt::Display` / `fmt::LowerHex`).
    pub fn toLowerBytes(): [32]u8 {
        return formatSimpleSimd(_.bytes, AsciiCase.Lower);
    }

    /// Formats this UUID as 32 uppercase ASCII hex bytes (`fmt::UpperHex`).
    pub fn toUpperBytes(): [32]u8 {
        return formatSimpleSimd(_.bytes, AsciiCase.Upper);
    }

    /// Formats this UUID with the requested `AsciiCase`.
    pub fn toBytes(case: AsciiCase): [32]u8 {
        return formatSimpleSimd(_.bytes, case);
    }
}

/// Formatting adapter for the 36-character hyphenated UUID representation (`uuid_simd::Hyphenated`).
pub struct Hyphenated {
    pub bytes: [16]u8,

    /// Formats this UUID as 36 lowercase ASCII hyphenated bytes (`fmt::Display` / `fmt::LowerHex`).
    pub fn toLowerBytes(): [36]u8 {
        return formatHyphenatedSimd(_.bytes, AsciiCase.Lower);
    }

    /// Formats this UUID as 36 uppercase ASCII hyphenated bytes (`fmt::UpperHex`).
    pub fn toUpperBytes(): [36]u8 {
        return formatHyphenatedSimd(_.bytes, AsciiCase.Upper);
    }

    /// Formats this UUID with the requested `AsciiCase`.
    pub fn toBytes(case: AsciiCase): [36]u8 {
        return formatHyphenatedSimd(_.bytes, case);
    }
}

/// A 128-bit Universally Unique Identifier (`uuid::Uuid` compatible value type).
pub struct Uuid {
    pub bytes: [16]u8,

    /// Creates a nil UUID (`00000000-0000-0000-0000-000000000000`).
    pub static fn nil(): Uuid {
        return Uuid {
            bytes: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        };
    }

    /// Creates a max UUID (`ffffffff-ffff-ffff-ffff-ffffffffffff`).
    pub static fn max(): Uuid {
        return Uuid {
            bytes: [
                0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
                0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
            ],
        };
    }

    /// Constructs a `Uuid` directly from 16 raw bytes.
    pub static fn fromBytes(raw: [16]u8): Uuid {
        return Uuid { bytes: raw };
    }

    /// Parses a `Uuid` from arbitrary bytes (simple 32, hyphenated 36, braced `{...}` 38, or `urn:uuid:...` 45).
    /// Mirrors `UuidExt::parse`.
    pub static fn parse(src: []const u8): UuidParseResult {
        const n = src.len;
        if (n == 32) {
            const res = parseSimpleSimd(src, 0);
            if (!res.ok) {
                return UuidParseResult.failure(res.err);
            }
            return UuidParseResult.success(Uuid { bytes: res.bytes });
        }
        let offset: usize = 0;
        if (n == 36) {
            offset = 0;
        } else if (n == 38) {
            if (src[0] != '{' || src[37] != '}') {
                return UuidParseResult.failure(UuidError.withKind(UuidErrorKind.InvalidSeparator));
            }
            offset = 1;
        } else if (n == 45) {
            if (!hasUrnPrefix(src)) {
                return UuidParseResult.failure(UuidError.withKind(UuidErrorKind.InvalidSeparator));
            }
            offset = 9;
        } else {
            return UuidParseResult.failure(UuidError.withKind(UuidErrorKind.InvalidLength));
        }

        const res = parseHyphenatedSimd(src, offset);
        if (!res.ok) {
            return UuidParseResult.failure(res.err);
        }
        return UuidParseResult.success(Uuid { bytes: res.bytes });
    }

    /// Parses a simple 32-byte UUID (`UuidExt::parse_simple`).
    pub static fn parseSimple(src: []const u8): UuidParseResult {
        if (src.len != 32) {
            return UuidParseResult.failure(UuidError.withKind(UuidErrorKind.InvalidLength));
        }
        const res = parseSimpleSimd(src, 0);
        if (!res.ok) {
            return UuidParseResult.failure(res.err);
        }
        return UuidParseResult.success(Uuid { bytes: res.bytes });
    }

    /// Parses a hyphenated 36-byte UUID (`UuidExt::parse_hyphenated`).
    pub static fn parseHyphenated(src: []const u8): UuidParseResult {
        if (src.len != 36) {
            return UuidParseResult.failure(UuidError.withKind(UuidErrorKind.InvalidLength));
        }
        const res = parseHyphenatedSimd(src, 0);
        if (!res.ok) {
            return UuidParseResult.failure(res.err);
        }
        return UuidParseResult.success(Uuid { bytes: res.bytes });
    }

    /// Returns the raw 16-byte array of this UUID.
    pub fn asBytes(): [16]u8 {
        return _.bytes;
    }

    /// Returns `true` if all 16 bytes are zero.
    pub fn isNil(): bool {
        let i: usize = 0;
        while (i < 16) {
            if (_.bytes[i] != 0) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns `true` if all 16 bytes are `0xFF`.
    pub fn isMax(): bool {
        let i: usize = 0;
        while (i < 16) {
            if (_.bytes[i] != 0xff) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Byte-wise equality comparison between two `Uuid` values.
    pub fn equals(other: Uuid): bool {
        let i: usize = 0;
        while (i < 16) {
            if (_.bytes[i] != other.bytes[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns a `Simple` formatting adapter (`UuidExt::format_simple`).
    pub fn formatSimple(): Simple {
        return Simple { bytes: _.bytes };
    }

    /// Returns a `Hyphenated` formatting adapter (`UuidExt::format_hyphenated`).
    pub fn formatHyphenated(): Hyphenated {
        return Hyphenated { bytes: _.bytes };
    }
}

/// Result of parsing a `Uuid`.
pub struct UuidParseResult {
    pub ok: bool,
    pub value: Uuid,
    pub err: UuidError,

    pub static fn success(u: Uuid): UuidParseResult {
        return UuidParseResult {
            ok: true,
            value: u,
            err: UuidError.withKind(UuidErrorKind.None),
        };
    }

    pub static fn failure(e: UuidError): UuidParseResult {
        return UuidParseResult {
            ok: false,
            value: Uuid.nil(),
            err: e,
        };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}
