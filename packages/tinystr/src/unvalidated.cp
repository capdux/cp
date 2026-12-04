// Source: crates.io/tinystr (https://github.com/unicode-org/icu4x)
// packages/tinystr/src/unvalidated.cp
// Fixed-length byte arrays expected to be ASCII without enforcing the invariant at construction time.
// 1:1 parity with ICU4X tinystr v0.8.3 (`src/unvalidated.rs`, `src/ule.rs`, `src/databake.rs`, `src/serde.rs`),
// including the migrated `deserialize!` macro across sizes 1..=32.

import { bytesEq } from "cap:bin";
import {
    TINYSTR_OK,
    TINYSTR_ERR_TOO_LONG,
    UleError,
    TinyStrDisplay,
} from "./error.cp";
import {
    TinyAsciiStr,
    TinyAsciiStr4,
    TinyAsciiStr4Result,
    TinyAsciiStr8,
    TinyAsciiStr8Result,
    TinyAsciiStr16,
    TinyAsciiStr16Result,
    BakeSize,
    AsUle,
    tsSliceCmp,
    tsSliceLen,
    tsCopyOut,
    tsValidatePacked,
    deserializeTinyStrBytes,
    serializeTinyStrBytes,
} from "./ascii.cp";

/// Generic fixed-length bytes array expected to be an ASCII string without enforcing that invariant.
///
/// Mirrors Rust `tinystr::UnvalidatedTinyAsciiStr<const N: usize>`:
/// Use this type instead of `TinyAsciiStr` when you do not need to enforce ASCII during
/// deserialization (for example, map keys that are only compared by raw bytes).
pub fn UnvalidatedTinyAsciiStr(comptime N: usize): type {
    return struct {
        /// Raw fixed-length byte payload (may contain non-ASCII or embedded NUL bytes).
        pub bytes: [N]u8,

        /// Converts into a validated `TinyAsciiStr(N)`; returns `null` if invalid ASCII.
        pub fn tryIntoTinystr(): TinyAsciiStr(N)? {
            return TinyAsciiStr(N).tryFromRaw(_.bytes);
        }

        /// Creates an `UnvalidatedTinyAsciiStr(N)` from a byte slice.
        /// Returns `null` if `src.len > N`; does NOT validate ASCII.
        pub static fn tryFromUtf8(src: []const u8): @This()? {
            if (src.len > N) {
                return null;
            }
            let target: [N]u8 = [0; N];
            if (src.len > 0) {
                @memcpy(target[0..src.len], src[0..src.len]);
            }
            return @This() { bytes: target };
        }

        /// Creates an `UnvalidatedTinyAsciiStr(N)` directly from a raw `[N]u8` array.
        pub static fn fromUtf8Unchecked(raw: [N]u8): @This() {
            return @This() { bytes: raw };
        }

        /// Converts a validated `TinyAsciiStr(N)` into an `UnvalidatedTinyAsciiStr(N)`.
        pub static fn fromTinystr(s: TinyAsciiStr(N)): @This() {
            return @This() { bytes: s.allBytes() };
        }

        /// Returns the raw underlying byte array.
        pub fn allBytes(): [N]u8 {
            return _.bytes;
        }

        /// Byte-for-byte equality comparison.
        pub fn eq(other: @This()): bool {
            return bytesEq(_.bytes[0..N], other.bytes[0..N]);
        }

        /// Lexicographical byte comparison returning `-1`, `0`, or `1`.
        pub fn cmp(other: @This()): i32 {
            return tsSliceCmp(_.bytes[0..N], other.bytes[0..N]);
        }
    };
}

/// Concrete 4-byte unvalidated ASCII string container (`UnvalidatedTinyAsciiStr<4>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnvalidatedTinyAsciiStr4 {
    /// Raw 4-byte payload.
    pub bytes: [4]u8,

    /// Converts into a validated [`TinyAsciiStr4Result`].
    pub fn tryIntoTinystr(): TinyAsciiStr4Result {
        return TinyAsciiStr4.tryFromRaw(_.bytes);
    }

    /// Creates an `UnvalidatedTinyAsciiStr4` from a byte slice; returns `null` if `src.len > 4`.
    pub static fn tryFromUtf8(src: []const u8): UnvalidatedTinyAsciiStr4? {
        if (src.len > 4) {
            return null;
        }
        let target: [4]u8 = [0; 4];
        let i: usize = 0;
        while (i < src.len) {
            target[i] = src[i];
            i += 1;
        }
        return UnvalidatedTinyAsciiStr4 { bytes: target };
    }

    /// Creates an `UnvalidatedTinyAsciiStr4` directly from a raw 4-byte array.
    pub static fn fromUtf8Unchecked(raw: [4]u8): UnvalidatedTinyAsciiStr4 {
        return UnvalidatedTinyAsciiStr4 { bytes: raw };
    }

    /// Converts a validated [`TinyAsciiStr4`] into an `UnvalidatedTinyAsciiStr4`.
    pub static fn fromTinystr(s: TinyAsciiStr4): UnvalidatedTinyAsciiStr4 {
        return UnvalidatedTinyAsciiStr4 { bytes: s.bytes };
    }

    /// Returns the raw 4-byte array.
    pub fn allBytes(): [4]u8 {
        return _.bytes;
    }

    /// Byte-for-byte equality check.
    pub fn eq(other: UnvalidatedTinyAsciiStr4): bool {
        return bytesEq(_.bytes[0..4], other.bytes[0..4]);
    }

    /// Lexicographical byte comparison returning `-1`, `0`, or `1`.
    pub fn cmp(other: UnvalidatedTinyAsciiStr4): i32 {
        return tsSliceCmp(_.bytes[0..4], other.bytes[0..4]);
    }
}

impl BakeSize for UnvalidatedTinyAsciiStr4 {
    pub fn borrowsSize(): usize { return 0; }
}

impl AsUle for UnvalidatedTinyAsciiStr4 {
    pub fn isValidUle(): bool { return true; }
}

impl TinyStrDisplay for UnvalidatedTinyAsciiStr4 {
    pub fn displayInto(out: []u8): usize {
        if (tsValidatePacked(_.bytes[0..4]) == TINYSTR_OK) {
            return tsCopyOut(_.bytes[0..4], tsSliceLen(_.bytes[0..4]), out);
        }
        return tsCopyOut(_.bytes[0..4], 4, out);
    }
}

/// Concrete 8-byte unvalidated ASCII string container (`UnvalidatedTinyAsciiStr<8>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnvalidatedTinyAsciiStr8 {
    /// Raw 8-byte payload.
    pub bytes: [8]u8,

    /// Converts into a validated [`TinyAsciiStr8Result`].
    pub fn tryIntoTinystr(): TinyAsciiStr8Result {
        return TinyAsciiStr8.tryFromRaw(_.bytes);
    }

    /// Creates an `UnvalidatedTinyAsciiStr8` from a byte slice; returns `null` if `src.len > 8`.
    pub static fn tryFromUtf8(src: []const u8): UnvalidatedTinyAsciiStr8? {
        if (src.len > 8) {
            return null;
        }
        let target: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < src.len) {
            target[i] = src[i];
            i += 1;
        }
        return UnvalidatedTinyAsciiStr8 { bytes: target };
    }

    /// Creates an `UnvalidatedTinyAsciiStr8` directly from a raw 8-byte array.
    pub static fn fromUtf8Unchecked(raw: [8]u8): UnvalidatedTinyAsciiStr8 {
        return UnvalidatedTinyAsciiStr8 { bytes: raw };
    }

    /// Converts a validated [`TinyAsciiStr8`] into an `UnvalidatedTinyAsciiStr8`.
    pub static fn fromTinystr(s: TinyAsciiStr8): UnvalidatedTinyAsciiStr8 {
        return UnvalidatedTinyAsciiStr8 { bytes: s.bytes };
    }

    /// Returns the raw 8-byte array.
    pub fn allBytes(): [8]u8 {
        return _.bytes;
    }

    /// Byte-for-byte equality check.
    pub fn eq(other: UnvalidatedTinyAsciiStr8): bool {
        return bytesEq(_.bytes[0..8], other.bytes[0..8]);
    }

    /// Lexicographical byte comparison returning `-1`, `0`, or `1`.
    pub fn cmp(other: UnvalidatedTinyAsciiStr8): i32 {
        return tsSliceCmp(_.bytes[0..8], other.bytes[0..8]);
    }
}

impl BakeSize for UnvalidatedTinyAsciiStr8 {
    pub fn borrowsSize(): usize { return 0; }
}

impl AsUle for UnvalidatedTinyAsciiStr8 {
    pub fn isValidUle(): bool { return true; }
}

impl TinyStrDisplay for UnvalidatedTinyAsciiStr8 {
    pub fn displayInto(out: []u8): usize {
        if (tsValidatePacked(_.bytes[0..8]) == TINYSTR_OK) {
            return tsCopyOut(_.bytes[0..8], tsSliceLen(_.bytes[0..8]), out);
        }
        return tsCopyOut(_.bytes[0..8], 8, out);
    }
}

/// Concrete 16-byte unvalidated ASCII string container (`UnvalidatedTinyAsciiStr<16>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UnvalidatedTinyAsciiStr16 {
    /// Raw 16-byte payload.
    pub bytes: [16]u8,

    /// Converts into a validated [`TinyAsciiStr16Result`].
    pub fn tryIntoTinystr(): TinyAsciiStr16Result {
        return TinyAsciiStr16.tryFromRaw(_.bytes);
    }

    /// Creates an `UnvalidatedTinyAsciiStr16` from a byte slice; returns `null` if `src.len > 16`.
    pub static fn tryFromUtf8(src: []const u8): UnvalidatedTinyAsciiStr16? {
        if (src.len > 16) {
            return null;
        }
        let target: [16]u8 = [0; 16];
        if (src.len > 0) {
            @memcpy(target[0..src.len], src[0..src.len]);
        }
        return UnvalidatedTinyAsciiStr16 { bytes: target };
    }

    /// Creates an `UnvalidatedTinyAsciiStr16` directly from a raw 16-byte array.
    pub static fn fromUtf8Unchecked(raw: [16]u8): UnvalidatedTinyAsciiStr16 {
        return UnvalidatedTinyAsciiStr16 { bytes: raw };
    }

    /// Converts a validated [`TinyAsciiStr16`] into an `UnvalidatedTinyAsciiStr16`.
    pub static fn fromTinystr(s: TinyAsciiStr16): UnvalidatedTinyAsciiStr16 {
        return UnvalidatedTinyAsciiStr16 { bytes: s.bytes };
    }

    /// Returns the raw 16-byte array.
    pub fn allBytes(): [16]u8 {
        return _.bytes;
    }

    /// Byte-for-byte equality check.
    pub fn eq(other: UnvalidatedTinyAsciiStr16): bool {
        return bytesEq(_.bytes[0..16], other.bytes[0..16]);
    }

    /// Lexicographical byte comparison returning `-1`, `0`, or `1`.
    pub fn cmp(other: UnvalidatedTinyAsciiStr16): i32 {
        return tsSliceCmp(_.bytes[0..16], other.bytes[0..16]);
    }
}

impl BakeSize for UnvalidatedTinyAsciiStr16 {
    pub fn borrowsSize(): usize { return 0; }
}

impl AsUle for UnvalidatedTinyAsciiStr16 {
    pub fn isValidUle(): bool { return true; }
}

impl TinyStrDisplay for UnvalidatedTinyAsciiStr16 {
    pub fn displayInto(out: []u8): usize {
        if (tsValidatePacked(_.bytes[0..16]) == TINYSTR_OK) {
            return tsCopyOut(_.bytes[0..16], tsSliceLen(_.bytes[0..16]), out);
        }
        return tsCopyOut(_.bytes[0..16], 16, out);
    }
}

/// Converts a validated [`TinyAsciiStr4`] into an [`UnvalidatedTinyAsciiStr4`].
pub fn toUnvalidated4(s: TinyAsciiStr4): UnvalidatedTinyAsciiStr4 {
    return UnvalidatedTinyAsciiStr4.fromTinystr(s);
}

/// Converts a validated [`TinyAsciiStr8`] into an [`UnvalidatedTinyAsciiStr8`].
pub fn toUnvalidated8(s: TinyAsciiStr8): UnvalidatedTinyAsciiStr8 {
    return UnvalidatedTinyAsciiStr8.fromTinystr(s);
}

/// Converts a validated [`TinyAsciiStr16`] into an [`UnvalidatedTinyAsciiStr16`].
pub fn toUnvalidated16(s: TinyAsciiStr16): UnvalidatedTinyAsciiStr16 {
    return UnvalidatedTinyAsciiStr16.fromTinystr(s);
}

/// Validates a packed byte slice as a sequence of `N`-byte `UnvalidatedTinyAsciiStr` ULE elements
/// (mirrors `src/ule.rs` `ULE::validate_bytes` for `UnvalidatedTinyAsciiStr<N>`).
@cfg(feature = "zerovec")
pub fn validateUnvalidatedUleBytes(bytes: []const u8, stride: usize): UleError? {
    if (stride == 0 || (bytes.len % stride) != 0) {
        return UleError.InvalidLength;
    }
    return null;
}

/// Serializes an `UnvalidatedTinyAsciiStr` buffer (requires valid ASCII in human-readable mode,
/// mirrors `src/unvalidated.rs` `Serialize::serialize`).
@cfg(feature = "serde")
pub fn serializeUnvalidatedBytes(src: []const u8, human_readable: bool, out: []u8): usize? {
    if (tsValidatePacked(src) != TINYSTR_OK) {
        return null;
    }
    return serializeTinyStrBytes(src, human_readable, out);
}

/// Migrated equivalent of Rust `macro_rules! deserialize!($size:literal)` (sizes 1..=32)
/// in `src/unvalidated.rs`:
/// - In human-readable mode, validates as `TinyAsciiStr(N)` and converts to `UnvalidatedTinyAsciiStr(N)`.
/// - In binary mode, reads raw `[N]u8` directly without ASCII validation.
@cfg(feature = "serde")
pub fn deserializeUnvalidated(comptime N: usize, input: []const u8, human_readable: bool): UnvalidatedTinyAsciiStr(N)? {
    if (human_readable) {
        let dst: [N]u8 = [0; N];
        if (deserializeTinyStrBytes(input, true, dst[0..N]) != TINYSTR_OK) {
            return null;
        }
        return UnvalidatedTinyAsciiStr(N).fromUtf8Unchecked(dst);
    }
    if (input.len != N) {
        return null;
    }
    let raw: [N]u8 = [0; N];
    if (N > 0) {
        @memcpy(raw[0..N], input[0..N]);
    }
    return UnvalidatedTinyAsciiStr(N).fromUtf8Unchecked(raw);
}

/// Concrete `serde` deserializer for `UnvalidatedTinyAsciiStr4`.
@cfg(feature = "serde")
pub fn deserializeUnvalidated4(input: []const u8, human_readable: bool): UnvalidatedTinyAsciiStr4? {
    if (human_readable) {
        const res = TinyAsciiStr4.fromBytes(input);
        if (!res.ok) {
            return null;
        }
        return UnvalidatedTinyAsciiStr4.fromTinystr(res.value);
    }
    if (input.len != 4) {
        return null;
    }
    return UnvalidatedTinyAsciiStr4.fromUtf8Unchecked([input[0], input[1], input[2], input[3]]);
}

/// Concrete `serde` deserializer for `UnvalidatedTinyAsciiStr8`.
@cfg(feature = "serde")
pub fn deserializeUnvalidated8(input: []const u8, human_readable: bool): UnvalidatedTinyAsciiStr8? {
    if (human_readable) {
        const res = TinyAsciiStr8.fromBytes(input);
        if (!res.ok) {
            return null;
        }
        return UnvalidatedTinyAsciiStr8.fromTinystr(res.value);
    }
    if (input.len != 8) {
        return null;
    }
    let raw: [8]u8 = [0; 8];
    @memcpy(raw[0..8], input[0..8]);
    return UnvalidatedTinyAsciiStr8.fromUtf8Unchecked(raw);
}

/// Concrete `serde` deserializer for `UnvalidatedTinyAsciiStr16`.
@cfg(feature = "serde")
pub fn deserializeUnvalidated16(input: []const u8, human_readable: bool): UnvalidatedTinyAsciiStr16? {
    if (human_readable) {
        const res = TinyAsciiStr16.fromBytes(input);
        if (!res.ok) {
            return null;
        }
        return UnvalidatedTinyAsciiStr16.fromTinystr(res.value);
    }
    if (input.len != 16) {
        return null;
    }
    let raw: [16]u8 = [0; 16];
    @memcpy(raw[0..16], input[0..16]);
    return UnvalidatedTinyAsciiStr16.fromUtf8Unchecked(raw);
}
