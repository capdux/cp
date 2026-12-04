// Source: crates.io/tinystr (https://github.com/unicode-org/icu4x)
// packages/tinystr/src/ascii.cp
// Core TinyAsciiStr<N> generic type, TinyAsciiStr4/8/16 stack-inline ASCII strings,
// migrated Rust macros (tinystr!, check_is!, to!), traits, and @cfg feature gates.
// 1:1 parity with ICU4X tinystr v0.8.3 (`src/ascii.rs`, `src/macros.rs`, `src/serde.rs`, `src/databake.rs`, `src/ule.rs`).

import { toLowerByte, toUpperByte, eqIgnoreCase } from "cap:ascii";
import { bytesEq } from "cap:bin";
import {
    TINYSTR_OK,
    TINYSTR_ERR_TOO_LONG,
    TINYSTR_ERR_NON_ASCII,
    TINYSTR_ERR_CONTAINS_NUL,
    ParseError,
    ParseErrorKind,
    UleError,
    TinyStrDisplay,
} from "./error.cp";
import {
    AsciiByte,
    asciiByteFromU8Unchecked,
    asciiByteToU8,
    asciiByteFromDecimalDigit,
    isAsciiByteUpper,
    isAsciiByteLower,
    isAsciiByteAlphabetic,
    isAsciiByteDigit,
    isAsciiByteAlphanumeric,
    u8ToAsciiUppercase,
    u8ToAsciiLowercase,
} from "./asciibyte.cp";
import { Aligned4, Aligned8, Aligned16 } from "./int_ops.cp";

type TsVec16 = @Vector(16, u8);

const TS_DIGIT: u8 = 1;
const TS_LOWER: u8 = 2;
const TS_UPPER: u8 = 4;

fn tsBuildCharLut(): [256]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256]u8 = [0; 256];
    let c: usize = 0;
    while (c < 256) {
        const b: u8 = c as u8;
        let f: u8 = 0;
        if (b >= ('0' as u8) && b <= ('9' as u8)) { f |= TS_DIGIT; }
        if (b >= ('a' as u8) && b <= ('z' as u8)) { f |= TS_LOWER; }
        if (b >= ('A' as u8) && b <= ('Z' as u8)) { f |= TS_UPPER; }
        lut[c] = f;
        c += 1;
    }
    return lut;
}

const TS_CHAR_LUT: [256]u8 = tsBuildCharLut();

/// Trait providing core ASCII string inspection and capacity metadata for `TinyAsciiStr` types.
pub trait TinyStrOps {
    /// Returns the maximum fixed capacity in bytes.
    pub fn capacity(): usize;
    /// Returns the active (non-NUL) length in bytes.
    pub fn byteLen(): usize;
    /// Returns `true` if the string is empty (`len == 0`).
    pub fn isZeroLen(): bool;
    /// Returns the niche byte value (`0xFF`) unused by valid 7-bit ASCII strings.
    pub fn nicheByte(): u8;
}

/// Trait mirroring `databake::BakeSize` for zero-borrowing baked `tinystr` values.
pub trait BakeSize {
    /// Returns the number of borrowed bytes required by this value (always `0` for `TinyAsciiStr`).
    pub fn borrowsSize(): usize;
}

/// Trait mirroring `zerovec::ule::AsULE` for 1-byte aligned transparent types.
pub trait AsUle {
    /// Returns `true` if the underlying byte layout is valid unaligned little-endian representation.
    pub fn isValidUle(): bool;
}

/// Selector enum for the migrated `check_is!` macro dispatcher.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AsciiCheckKind {
    /// All bytes are ASCII alphabetic (`A-Z`, `a-z`).
    Alphabetic,
    /// All bytes are ASCII alphanumeric (`A-Z`, `a-z`, `0-9`).
    Alphanumeric,
    /// All bytes are ASCII decimal digits (`0-9`).
    Numeric,
    /// No bytes are ASCII uppercase letters (`A-Z`).
    Lowercase,
    /// First byte is not lowercase, subsequent bytes are not uppercase.
    Titlecase,
    /// No bytes are ASCII lowercase letters (`a-z`).
    Uppercase,
    /// All bytes are ASCII lowercase letters (`a-z`).
    AlphabeticLowercase,
    /// First byte is ASCII uppercase (`A-Z`), subsequent bytes are ASCII lowercase (`a-z`).
    AlphabeticTitlecase,
    /// All bytes are ASCII uppercase letters (`A-Z`).
    AlphabeticUppercase,
}

/// Selector enum for the migrated `to!` macro dispatcher.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AsciiCaseMode {
    /// Map `'A'..='Z'` to `'a'..='z'`.
    Lowercase,
    /// Map first byte to uppercase and remaining bytes to lowercase.
    Titlecase,
    /// Map `'a'..='z'` to `'A'..='Z'`.
    Uppercase,
}

/// Migrated equivalent of Rust `macro_rules! check_is!`:
/// Dispatches ASCII predicate checks via SWAR `Aligned4` (N <= 4), `Aligned8` (N <= 8),
/// or a byte-by-byte loop for larger capacities (`N > 8`).
pub fn checkIsAsciiBytes(buf: []const u8, kind: AsciiCheckKind): bool {
    if (buf.len <= 4) {
        const a4 = Aligned4.fromBytes(buf);
        return match (kind) {
            AsciiCheckKind.Alphabetic => a4.isAsciiAlphabetic(),
            AsciiCheckKind.Alphanumeric => a4.isAsciiAlphanumeric(),
            AsciiCheckKind.Numeric => a4.isAsciiNumeric(),
            AsciiCheckKind.Lowercase => a4.isAsciiLowercase(),
            AsciiCheckKind.Titlecase => a4.isAsciiTitlecase(),
            AsciiCheckKind.Uppercase => a4.isAsciiUppercase(),
            AsciiCheckKind.AlphabeticLowercase => a4.isAsciiAlphabeticLowercase(),
            AsciiCheckKind.AlphabeticTitlecase => a4.isAsciiAlphabeticTitlecase(),
            AsciiCheckKind.AlphabeticUppercase => a4.isAsciiAlphabeticUppercase(),
        };
    }
    if (buf.len <= 8) {
        const a8 = Aligned8.fromBytes(buf);
        return match (kind) {
            AsciiCheckKind.Alphabetic => a8.isAsciiAlphabetic(),
            AsciiCheckKind.Alphanumeric => a8.isAsciiAlphanumeric(),
            AsciiCheckKind.Numeric => a8.isAsciiNumeric(),
            AsciiCheckKind.Lowercase => a8.isAsciiLowercase(),
            AsciiCheckKind.Titlecase => a8.isAsciiTitlecase(),
            AsciiCheckKind.Uppercase => a8.isAsciiUppercase(),
            AsciiCheckKind.AlphabeticLowercase => a8.isAsciiAlphabeticLowercase(),
            AsciiCheckKind.AlphabeticTitlecase => a8.isAsciiAlphabeticTitlecase(),
            AsciiCheckKind.AlphabeticUppercase => a8.isAsciiAlphabeticUppercase(),
        };
    }
    const n = tsSliceLen(buf);
    if (n == 0) {
        return true;
    }
    if (kind == AsciiCheckKind.Alphabetic) {
        return tsAllAlpha(buf, n);
    }
    if (kind == AsciiCheckKind.Alphanumeric) {
        return tsAllAlnum(buf, n);
    }
    if (kind == AsciiCheckKind.Numeric) {
        return tsAllDigit(buf, n);
    }
    if (kind == AsciiCheckKind.Lowercase) {
        let i: usize = 0;
        while (i < n) {
            if (isAsciiByteUpper(buf[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }
    if (kind == AsciiCheckKind.Titlecase) {
        if (isAsciiByteLower(buf[0])) {
            return false;
        }
        let i: usize = 1;
        while (i < n) {
            if (isAsciiByteUpper(buf[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }
    if (kind == AsciiCheckKind.Uppercase) {
        let i: usize = 0;
        while (i < n) {
            if (isAsciiByteLower(buf[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }
    if (kind == AsciiCheckKind.AlphabeticLowercase) {
        return tsAllLower(buf, n);
    }
    if (kind == AsciiCheckKind.AlphabeticTitlecase) {
        if (!isAsciiByteUpper(buf[0])) {
            return false;
        }
        let i: usize = 1;
        while (i < n) {
            if (!isAsciiByteLower(buf[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }
    return tsAllUpper(buf, n);
}

/// Migrated equivalent of Rust `macro_rules! to!`:
/// Performs in-place ASCII case conversion on `buf` using SWAR `Aligned4` (len <= 4),
/// `Aligned8` (len <= 8), 16-lane SIMD `Aligned16` (len == 16), or a scalar fallback loop.
pub fn transformAsciiCaseInPlace(buf: []u8, mode: AsciiCaseMode) {
    if (buf.len == 0) {
        return;
    }
    if (buf.len <= 4) {
        const a4 = Aligned4.fromBytes(buf);
        const res = match (mode) {
            AsciiCaseMode.Lowercase => a4.toAsciiLowercaseBytes(),
            AsciiCaseMode.Titlecase => a4.toAsciiTitlecaseBytes(),
            AsciiCaseMode.Uppercase => a4.toAsciiUppercaseBytes(),
        };
        let i: usize = 0;
        while (i < buf.len) {
            buf[i] = res[i];
            i += 1;
        }
        return;
    }
    if (buf.len <= 8) {
        const a8 = Aligned8.fromBytes(buf);
        const res = match (mode) {
            AsciiCaseMode.Lowercase => a8.toAsciiLowercaseBytes(),
            AsciiCaseMode.Titlecase => a8.toAsciiTitlecaseBytes(),
            AsciiCaseMode.Uppercase => a8.toAsciiUppercaseBytes(),
        };
        let i: usize = 0;
        while (i < buf.len) {
            buf[i] = res[i];
            i += 1;
        }
        return;
    }
    if (buf.len == 16) {
        let arr: [16]u8 = [0; 16];
        @memcpy(arr[0..16], buf[0..16]);
        const a16 = Aligned16.fromBytes(arr);
        if (mode == AsciiCaseMode.Lowercase) {
            const out = a16.toAsciiLowercaseBytes();
            @memcpy(buf[0..16], out[0..16]);
            return;
        }
        if (mode == AsciiCaseMode.Uppercase) {
            const out = a16.toAsciiUppercaseBytes();
            @memcpy(buf[0..16], out[0..16]);
            return;
        }
        let out = a16.toAsciiLowercaseBytes();
        out[0] = toUpperByte(arr[0]);
        @memcpy(buf[0..16], out[0..16]);
        return;
    }
    let i: usize = 0;
    while (i < buf.len && buf[i] != (0 as u8)) {
        if (mode == AsciiCaseMode.Uppercase) {
            buf[i] = u8ToAsciiUppercase(buf[i]);
        } else {
            buf[i] = u8ToAsciiLowercase(buf[i]);
        }
        i += 1;
    }
    if (mode == AsciiCaseMode.Titlecase) {
        buf[0] = u8ToAsciiUppercase(buf[0]);
    }
}

/// Validates a raw UTF-8 byte slice against `max_len`, rejecting NUL (`0x00`) and non-ASCII (`>= 0x80`).
pub fn tsValidateBytes(src: []const u8, max_len: usize): i64 {
    if (src.len > max_len) {
        return TINYSTR_ERR_TOO_LONG;
    }
    if (src.len == 16) {
        const v: TsVec16 = src[0..16][0..16].*;
        const v_zero: TsVec16 = @splat(0 as u8);
        const v_hi: TsVec16 = @splat(0x80 as u8);
        if (!@reduce(.Or, v == v_zero) && !@reduce(.Or, v >= v_hi)) {
            return TINYSTR_OK;
        }
    }
    let i: usize = 0;
    while (i < src.len) {
        const ch = src[i];
        if (ch == (0 as u8)) {
            return TINYSTR_ERR_CONTAINS_NUL;
        }
        if (ch >= (0x80 as u8)) {
            return TINYSTR_ERR_NON_ASCII;
        }
        i += 1;
    }
    return TINYSTR_OK;
}

/// Validates a UTF-16 code-unit slice against `max_len`, rejecting NUL (`0x0000`) and non-ASCII (`>= 0x0080`).
pub fn tsValidateUtf16(src: []const u16, max_len: usize, allow_trailing_null: bool): i64 {
    if (src.len > max_len) {
        return TINYSTR_ERR_TOO_LONG;
    }
    let found_null = false;
    let i: usize = 0;
    while (i < src.len) {
        const ch = src[i];
        if (ch == (0 as u16)) {
            found_null = true;
        } else if (ch >= (0x80 as u16)) {
            return TINYSTR_ERR_NON_ASCII;
        } else if (found_null) {
            return TINYSTR_ERR_CONTAINS_NUL;
        }
        i += 1;
    }
    if (!allow_trailing_null && found_null) {
        return TINYSTR_ERR_CONTAINS_NUL;
    }
    return TINYSTR_OK;
}

/// Validates a packed zero-padded byte array (trailing NULs allowed, embedded NULs and non-ASCII rejected).
pub fn tsValidatePacked(buf: []const u8): i64 {
    let seen_nul = false;
    let i: usize = 0;
    while (i < buf.len) {
        const ch = buf[i];
        if (ch == (0 as u8)) {
            seen_nul = true;
        } else {
            if (seen_nul) {
                return TINYSTR_ERR_CONTAINS_NUL;
            }
            if (ch >= (0x80 as u8)) {
                return TINYSTR_ERR_NON_ASCII;
            }
        }
        i += 1;
    }
    return TINYSTR_OK;
}

/// Returns the active (non-NUL) prefix length of a zero-padded ASCII buffer.
pub fn tsSliceLen(buf: []const u8): usize {
    if (buf.len == 16) {
        const v: TsVec16 = buf[0..16][0..16].*;
        const v_zero: TsVec16 = @splat(0 as u8);
        if (!@reduce(.Or, v == v_zero)) {
            return 16;
        }
    }
    let i: usize = 0;
    while (i < buf.len && buf[i] != (0 as u8)) {
        i += 1;
    }
    return i;
}

/// Copies up to `min(n, out.len)` bytes from `src` into `out` and returns the count copied.
pub fn tsCopyOut(src: []const u8, n: usize, out: []u8): usize {
    let take = n;
    if (out.len < take) {
        take = out.len;
    }
    if (take > 0) {
        @memcpy(out[0..take], src[0..take]);
    }
    return take;
}

/// Lexicographical comparison of two byte slices, returning `-1`, `0`, or `1`.
pub fn tsSliceCmp(a: []const u8, b: []const u8): i32 {
    let n = a.len;
    if (b.len < n) {
        n = b.len;
    }
    let i: usize = 0;
    while (i < n) {
        if (a[i] < b[i]) {
            return -1 as i32;
        }
        if (a[i] > b[i]) {
            return 1 as i32;
        }
        i += 1;
    }
    if (a.len < b.len) {
        return -1 as i32;
    }
    if (a.len > b.len) {
        return 1 as i32;
    }
    return 0 as i32;
}

/// Returns `true` if all `n` leading bytes in `buf` are ASCII alphabetic (`A-Z`, `a-z`).
fn tsAllAlpha(buf: []const u8, n: usize): bool {
    let i: usize = 0;
    while (i < n) {
        if ((TS_CHAR_LUT[buf[i] as usize] & (TS_LOWER | TS_UPPER)) == 0) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns `true` if all `n` leading bytes in `buf` are ASCII alphanumeric (`A-Z`, `a-z`, `0-9`).
fn tsAllAlnum(buf: []const u8, n: usize): bool {
    let i: usize = 0;
    while (i < n) {
        if (TS_CHAR_LUT[buf[i] as usize] == 0) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns `true` if all `n` leading bytes in `buf` are ASCII decimal digits (`0-9`).
fn tsAllDigit(buf: []const u8, n: usize): bool {
    let i: usize = 0;
    while (i < n) {
        if ((TS_CHAR_LUT[buf[i] as usize] & TS_DIGIT) == 0) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns `true` if all `n` leading bytes in `buf` are ASCII lowercase letters (`a-z`).
fn tsAllLower(buf: []const u8, n: usize): bool {
    let i: usize = 0;
    while (i < n) {
        if ((TS_CHAR_LUT[buf[i] as usize] & TS_LOWER) == 0) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Returns `true` if all `n` leading bytes in `buf` are ASCII uppercase letters (`A-Z`).
fn tsAllUpper(buf: []const u8, n: usize): bool {
    let i: usize = 0;
    while (i < n) {
        if ((TS_CHAR_LUT[buf[i] as usize] & TS_UPPER) == 0) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Formats `number` as unsigned base-10 ASCII digits into `out`, returning `true` if it fit
/// without truncation, or `false` if the highest-magnitude digits were truncated.
fn tsFormatUnsignedDecimal(number: u32, out: []u8): bool {
    const cap = out.len;
    let i: usize = 0;
    while (i < cap) {
        out[i] = 0 as u8;
        i += 1;
    }
    if (cap == 0) {
        return number == (0 as u32);
    }
    let x = number;
    let digits: usize = 0;
    while (digits < cap && (x != (0 as u32) || digits == 0)) {
        const d = asciiByteFromDecimalDigit((x % (10 as u32)) as u8);
        out[cap - digits - 1] = asciiByteToU8(d);
        x = x / (10 as u32);
        digits += 1;
    }
    if (digits < cap) {
        let j: usize = 0;
        while (j < digits) {
            out[j] = out[cap - digits + j];
            j += 1;
        }
        while (j < cap) {
            out[j] = 0 as u8;
            j += 1;
        }
    }
    return x == (0 as u32);
}

/// Generic fixed-capacity stack-inline ASCII string type constructor `TinyAsciiStr(N)`.
///
/// 1:1 parity with Rust `tinystr::TinyAsciiStr<const N: usize>`:
/// - Guaranteed valid 7-bit non-NUL ASCII prefix (`0x01..=0x7F`) with trailing `0x00` padding.
/// - Dispatches `len`, `isAscii*`, and `toAscii*` through SWAR `Aligned4` / `Aligned8` / `Aligned16`.
/// - Supports `tryFromUtf8`, `tryFromUtf16`, `fromUtf8Lossy`, `fromUtf16Lossy`, `tryFromRaw`,
///   `newUnsignedDecimal`, `resize`, `concat`, `fromUtf8Unchecked`, and `validateUleBytes`.
pub fn TinyAsciiStr(comptime N: usize): type {
    return struct {
        /// Zero-padded raw ASCII byte storage (`0x01..=0x7F` followed by `0x00`).
        pub bytes: [N]u8,

        /// The empty string constant.
        pub const EMPTY: @This() = @This() { bytes: [0; N] };

        /// Returns the empty string.
        pub static fn empty(): @This() {
            return @This() { bytes: [0; N] };
        }

        /// Attempts to construct from a UTF-8 byte slice; returns `null` on error.
        pub static fn tryFromUtf8(code_units: []const u8): @This()? {
            const err = tsValidateBytes(code_units, N);
            if (err != TINYSTR_OK) {
                return null;
            }
            let b: [N]u8 = [0; N];
            if (code_units.len > 0) {
                @memcpy(b[0..code_units.len], code_units[0..code_units.len]);
            }
            return @This() { bytes: b };
        }

        /// Attempts to construct from a CP `string`; returns `null` on error.
        pub static fn tryFromStr(s: string): @This()? {
            return @This().tryFromUtf8(s);
        }

        /// Attempts to construct from a UTF-16 code-unit slice; returns `null` on error.
        pub static fn tryFromUtf16(code_units: []const u16): @This()? {
            const err = tsValidateUtf16(code_units, N, false);
            if (err != TINYSTR_OK) {
                return null;
            }
            let b: [N]u8 = [0; N];
            let i: usize = 0;
            while (i < code_units.len) {
                b[i] = code_units[i] as u8;
                i += 1;
            }
            return @This() { bytes: b };
        }

        /// Creates a `TinyAsciiStr(N)` from a UTF-8 slice, replacing invalid/NUL/non-ASCII bytes
        /// with `replacement` (clamped to `'?'` if `replacement` is not in `1..=127`) and truncating to `N`.
        pub static fn fromUtf8Lossy(code_units: []const u8, replacement: u8): @This() {
            const repl = if (replacement > (0 as u8) && replacement < (0x80 as u8)) { replacement } else { '?' as u8 };
            let out: [N]u8 = [0; N];
            const lim = if (code_units.len > N) { N } else { code_units.len };
            let i: usize = 0;
            while (i < lim) {
                const c = code_units[i];
                out[i] = if (c > (0 as u8) && c < (0x80 as u8)) { c } else { repl };
                i += 1;
            }
            return @This() { bytes: out };
        }

        /// Creates a `TinyAsciiStr(N)` from a UTF-16 slice, replacing invalid/NUL/non-ASCII code units
        /// with `replacement` and truncating to `N`.
        pub static fn fromUtf16Lossy(code_units: []const u16, replacement: u8): @This() {
            const repl = if (replacement > (0 as u8) && replacement < (0x80 as u8)) { replacement } else { '?' as u8 };
            let out: [N]u8 = [0; N];
            const lim = if (code_units.len > N) { N } else { code_units.len };
            let i: usize = 0;
            while (i < lim) {
                const c = code_units[i];
                out[i] = if (c > (0 as u16) && c < (0x80 as u16)) { c as u8 } else { repl };
                i += 1;
            }
            return @This() { bytes: out };
        }

        /// Attempts to parse a fixed-length raw byte array that may contain trailing NUL bytes.
        pub static fn tryFromRaw(raw: [N]u8): @This()? {
            if (tsValidatePacked(raw[0..N]) != TINYSTR_OK) {
                return null;
            }
            return @This() { bytes: raw };
        }

        /// Constructs without validation; caller guarantees valid ASCII prefix with trailing NULs.
        pub static fn fromUtf8Unchecked(code_units: [N]u8): @This() {
            return @This() { bytes: code_units };
        }

        /// Formats an unsigned 32-bit decimal integer into a `TinyAsciiStr(N)`.
        /// If `number` exceeds `N` digits, high-magnitude digits are truncated.
        pub static fn newUnsignedDecimalLossy(number: u32): @This() {
            let b: [N]u8 = [0; N];
            * = tsFormatUnsignedDecimal(number, b[0..N]);
            return @This() { bytes: b };
        }

        /// Returns the active (non-NUL) byte length in `0..=N`.
        pub fn len(): usize {
            if (N <= 4) {
                return Aligned4.fromBytes(_.bytes[0..N]).len();
            }
            if (N <= 8) {
                return Aligned8.fromBytes(_.bytes[0..N]).len();
            }
            return tsSliceLen(_.bytes[0..N]);
        }

        /// Returns `true` if the string is empty.
        pub fn isEmpty(): bool {
            if (N == 0) {
                return true;
            }
            return _.bytes[0] == (0 as u8);
        }

        /// Copies the active UTF-8 bytes into `out` and returns the byte count written.
        pub fn asBytes(out: []u8): usize {
            return tsCopyOut(_.bytes[0..N], _.len(), out);
        }

        /// Returns the full underlying `[N]u8` byte array (including trailing NULs).
        pub fn allBytes(): [N]u8 {
            return _.bytes;
        }

        /// Resizes this `TinyAsciiStr(N)` to a `TinyAsciiStr(M)`, truncating if `M < len()`.
        pub fn resize(comptime M: usize): TinyAsciiStr(M) {
            let out: [M]u8 = [0; M];
            let i: usize = 0;
            while (i < M && i < N) {
                out[i] = _.bytes[i];
                i += 1;
            }
            return TinyAsciiStr(M).fromUtf8Unchecked(out);
        }

        /// Concatenates this `TinyAsciiStr(N)` with `other: TinyAsciiStr(M)` into `TinyAsciiStr(Q)`,
        /// truncating if `Q < self.len() + other.len()`.
        pub fn concat(comptime M: usize, comptime Q: usize, other: TinyAsciiStr(M)): TinyAsciiStr(Q) {
            let res = _.resize(Q);
            let i = _.len();
            let j: usize = 0;
            while (i < Q && j < M) {
                res.bytes[i] = other.bytes[j];
                i += 1;
                j += 1;
            }
            return res;
        }

        /// Checks if all characters are ASCII alphabetic (`A-Z`, `a-z`).
        pub fn isAsciiAlphabetic(): bool {
            return checkIsAsciiBytes(_.bytes[0..N], AsciiCheckKind.Alphabetic);
        }

        /// Checks if all characters are ASCII alphanumeric (`A-Z`, `a-z`, `0-9`).
        pub fn isAsciiAlphanumeric(): bool {
            return checkIsAsciiBytes(_.bytes[0..N], AsciiCheckKind.Alphanumeric);
        }

        /// Checks if all characters are ASCII decimal digits (`0-9`).
        pub fn isAsciiNumeric(): bool {
            return checkIsAsciiBytes(_.bytes[0..N], AsciiCheckKind.Numeric);
        }

        /// Checks if the string contains no uppercase ASCII letters (non-letters ignored).
        pub fn isAsciiLowercase(): bool {
            return checkIsAsciiBytes(_.bytes[0..N], AsciiCheckKind.Lowercase);
        }

        /// Checks if the string is in ASCII title case (non-letters ignored).
        pub fn isAsciiTitlecase(): bool {
            return checkIsAsciiBytes(_.bytes[0..N], AsciiCheckKind.Titlecase);
        }

        /// Checks if the string contains no lowercase ASCII letters (non-letters ignored).
        pub fn isAsciiUppercase(): bool {
            return checkIsAsciiBytes(_.bytes[0..N], AsciiCheckKind.Uppercase);
        }

        /// Checks if all characters are ASCII lowercase letters (`a-z`).
        pub fn isAsciiAlphabeticLowercase(): bool {
            return checkIsAsciiBytes(_.bytes[0..N], AsciiCheckKind.AlphabeticLowercase);
        }

        /// Checks if all characters are ASCII alphabetic in title case.
        pub fn isAsciiAlphabeticTitlecase(): bool {
            return checkIsAsciiBytes(_.bytes[0..N], AsciiCheckKind.AlphabeticTitlecase);
        }

        /// Checks if all characters are ASCII uppercase letters (`A-Z`).
        pub fn isAsciiAlphabeticUppercase(): bool {
            return checkIsAsciiBytes(_.bytes[0..N], AsciiCheckKind.AlphabeticUppercase);
        }

        /// Returns a lowercase copy of this string.
        pub fn toAsciiLowercase(): @This() {
            let b: [N]u8 = _.bytes;
            transformAsciiCaseInPlace(b[0..N], AsciiCaseMode.Lowercase);
            return @This() { bytes: b };
        }

        /// Returns a titlecase copy of this string.
        pub fn toAsciiTitlecase(): @This() {
            let b: [N]u8 = _.bytes;
            transformAsciiCaseInPlace(b[0..N], AsciiCaseMode.Titlecase);
            return @This() { bytes: b };
        }

        /// Returns an uppercase copy of this string.
        pub fn toAsciiUppercase(): @This() {
            let b: [N]u8 = _.bytes;
            transformAsciiCaseInPlace(b[0..N], AsciiCaseMode.Uppercase);
            return @This() { bytes: b };
        }

        /// Constant-length byte equality check.
        pub fn eq(other: @This()): bool {
            return bytesEq(_.bytes[0..N], other.bytes[0..N]);
        }

        /// Lexicographical comparison returning `-1`, `0`, or `1`.
        pub fn cmp(other: @This()): i32 {
            return tsSliceCmp(_.bytes[0.._.len()], other.bytes[0..other.len()]);
        }

        /// ASCII case-insensitive equality check.
        pub fn eqIgnoreAsciiCase(other: @This()): bool {
            return eqIgnoreCase(_.bytes[0.._.len()], other.bytes[0..other.len()]);
        }
    };
}

/// 4-byte stack-inline ASCII string (`0x01..0x7F`, zero-padded), packable as `u32`.
///
/// Preserves 100% of legacy `@cap/tinystr` API while adding full ICU4X `tinystr` v0.8.3 parity
/// (SWAR `Aligned4` predicates/case conversion, UTF-16, lossy constructors, decimal formatting,
/// resize/concat, and derive macros).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TinyAsciiStr4 {
    /// Zero-padded 4-byte ASCII storage.
    pub bytes: [4]u8,

    /// Returns an empty `TinyAsciiStr4`.
    pub static fn empty(): TinyAsciiStr4 {
        return TinyAsciiStr4 { bytes: [0; 4] };
    }

    /// Parses a UTF-8 byte slice into `TinyAsciiStr4Result`.
    pub static fn fromBytes(src: []const u8): TinyAsciiStr4Result {
        const err = tsValidateBytes(src, 4);
        if (err != TINYSTR_OK) {
            return TinyAsciiStr4Result { ok: false, value: TinyAsciiStr4.empty(), err: err };
        }
        let b: [4]u8 = [0; 4];
        let i: usize = 0;
        while (i < src.len) {
            b[i] = src[i];
            i += 1;
        }
        return TinyAsciiStr4Result { ok: true, value: TinyAsciiStr4 { bytes: b }, err: TINYSTR_OK };
    }

    /// Parses a CP `string` into `TinyAsciiStr4Result`.
    pub static fn fromStr(s: string): TinyAsciiStr4Result {
        return TinyAsciiStr4.fromBytes(s);
    }

    /// Alias matching Rust `TinyAsciiStr::try_from_utf8`.
    pub static fn tryFromUtf8(src: []const u8): TinyAsciiStr4Result {
        return TinyAsciiStr4.fromBytes(src);
    }

    /// Parses a UTF-16 code-unit slice into `TinyAsciiStr4Result` (mirrors `try_from_utf16`).
    pub static fn tryFromUtf16(src: []const u16): TinyAsciiStr4Result {
        const err = tsValidateUtf16(src, 4, false);
        if (err != TINYSTR_OK) {
            return TinyAsciiStr4Result { ok: false, value: TinyAsciiStr4.empty(), err: err };
        }
        let b: [4]u8 = [0; 4];
        let i: usize = 0;
        while (i < src.len) {
            b[i] = src[i] as u8;
            i += 1;
        }
        return TinyAsciiStr4Result { ok: true, value: TinyAsciiStr4 { bytes: b }, err: TINYSTR_OK };
    }

    /// Parses a fixed 4-byte raw array that may include trailing NUL bytes (mirrors `try_from_raw`).
    pub static fn tryFromRaw(raw: [4]u8): TinyAsciiStr4Result {
        const err = tsValidatePacked(raw[0..4]);
        if (err != TINYSTR_OK) {
            return TinyAsciiStr4Result { ok: false, value: TinyAsciiStr4.empty(), err: err };
        }
        return TinyAsciiStr4Result { ok: true, value: TinyAsciiStr4 { bytes: raw }, err: TINYSTR_OK };
    }

    /// Lossy UTF-8 constructor replacing invalid/NUL/non-ASCII bytes with `replacement` and truncating to 4.
    pub static fn fromUtf8Lossy(src: []const u8, replacement: u8): TinyAsciiStr4 {
        const repl = if (replacement > (0 as u8) && replacement < (0x80 as u8)) { replacement } else { '?' as u8 };
        let b: [4]u8 = [0; 4];
        const lim = if (src.len > 4) { 4 as usize } else { src.len };
        let i: usize = 0;
        while (i < lim) {
            const c = src[i];
            b[i] = if (c > (0 as u8) && c < (0x80 as u8)) { c } else { repl };
            i += 1;
        }
        return TinyAsciiStr4 { bytes: b };
    }

    /// Lossy UTF-16 constructor replacing invalid/NUL/non-ASCII code units with `replacement` and truncating to 4.
    pub static fn fromUtf16Lossy(src: []const u16, replacement: u8): TinyAsciiStr4 {
        const repl = if (replacement > (0 as u8) && replacement < (0x80 as u8)) { replacement } else { '?' as u8 };
        let b: [4]u8 = [0; 4];
        const lim = if (src.len > 4) { 4 as usize } else { src.len };
        let i: usize = 0;
        while (i < lim) {
            const c = src[i];
            b[i] = if (c > (0 as u16) && c < (0x80 as u16)) { c as u8 } else { repl };
            i += 1;
        }
        return TinyAsciiStr4 { bytes: b };
    }

    /// Formats `number` as unsigned base-10 digits (mirrors `new_unsigned_decimal`).
    /// Sets `ok = false` and `err = TINYSTR_ERR_TOO_LONG` if high digits were truncated, still returning the truncated digits in `value`.
    pub static fn newUnsignedDecimal(number: u32): TinyAsciiStr4Result {
        let b: [4]u8 = [0; 4];
        const fit = tsFormatUnsignedDecimal(number, b[0..4]);
        return TinyAsciiStr4Result {
            ok: fit,
            value: TinyAsciiStr4 { bytes: b },
            err: if (fit) { TINYSTR_OK } else { TINYSTR_ERR_TOO_LONG },
        };
    }

    /// Unchecked constructor from a pre-validated 4-byte ASCII array.
    pub static fn fromUtf8Unchecked(raw: [4]u8): TinyAsciiStr4 {
        return TinyAsciiStr4 { bytes: raw };
    }

    /// Unpacks a little-endian `u32` into a `TinyAsciiStr4Result`.
    pub static fn fromPackedU32(v: u32): TinyAsciiStr4Result {
        let b: [4]u8 = [
            (v & (0xFF as u32)) as u8,
            ((v >> (8 as u5)) & (0xFF as u32)) as u8,
            ((v >> (16 as u5)) & (0xFF as u32)) as u8,
            ((v >> (24 as u5)) & (0xFF as u32)) as u8,
        ];
        const err = tsValidatePacked(b[0..4]);
        if (err != TINYSTR_OK) {
            return TinyAsciiStr4Result { ok: false, value: TinyAsciiStr4.empty(), err: err };
        }
        return TinyAsciiStr4Result { ok: true, value: TinyAsciiStr4 { bytes: b }, err: TINYSTR_OK };
    }

    /// Packs the 4 bytes into a little-endian `u32`.
    pub fn toPackedU32(): u32 {
        return (_.bytes[0] as u32)
            | ((_.bytes[1] as u32) << (8 as u5))
            | ((_.bytes[2] as u32) << (16 as u5))
            | ((_.bytes[3] as u32) << (24 as u5));
    }

    /// Returns the active byte length (`0..=4`).
    pub fn len(): usize {
        return Aligned4.fromBytes(_.bytes[0..4]).len();
    }

    /// Returns `true` if the string is empty.
    pub fn isEmpty(): bool {
        return _.bytes[0] == (0 as u8);
    }

    /// Copies the active bytes into `out` and returns the number of bytes copied.
    pub fn asBytes(out: []u8): usize {
        return tsCopyOut(_.bytes[0..4], _.len(), out);
    }

    /// Returns all 4 underlying bytes including trailing NULs.
    pub fn allBytes(): [4]u8 {
        return _.bytes;
    }

    /// Returns the byte at `idx`, or `0` if `idx >= 4`.
    pub fn byteAt(idx: usize): u8 {
        if (idx >= 4) {
            return 0 as u8;
        }
        return _.bytes[idx];
    }

    /// Zero-extends this 4-byte string into an 8-byte `TinyAsciiStr8`.
    pub fn resizeTo8(): TinyAsciiStr8 {
        let b: [8]u8 = [0; 8];
        b[0] = _.bytes[0];
        b[1] = _.bytes[1];
        b[2] = _.bytes[2];
        b[3] = _.bytes[3];
        return TinyAsciiStr8 { bytes: b };
    }

    /// Zero-extends this 4-byte string into a 16-byte `TinyAsciiStr16`.
    pub fn resizeTo16(): TinyAsciiStr16 {
        let b: [16]u8 = [0; 16];
        b[0] = _.bytes[0];
        b[1] = _.bytes[1];
        b[2] = _.bytes[2];
        b[3] = _.bytes[3];
        return TinyAsciiStr16 { bytes: b };
    }

    /// Concatenates this `TinyAsciiStr4` with another `TinyAsciiStr4` into a `TinyAsciiStr8`.
    pub fn concatTo8(other: TinyAsciiStr4): TinyAsciiStr8 {
        let b: [8]u8 = [0; 8];
        const l1 = _.len();
        let i: usize = 0;
        while (i < l1) {
            b[i] = _.bytes[i];
            i += 1;
        }
        const l2 = other.len();
        let j: usize = 0;
        while (j < l2 && (l1 + j) < 8) {
            b[l1 + j] = other.bytes[j];
            j += 1;
        }
        return TinyAsciiStr8 { bytes: b };
    }

    /// Returns `true` if `self` and `other` have identical bytes.
    pub fn eq(other: TinyAsciiStr4): bool {
        return bytesEq(_.bytes[0..4], other.bytes[0..4]);
    }

    /// Lexicographical comparison returning `-1`, `0`, or `1`.
    pub fn cmp(other: TinyAsciiStr4): i32 {
        return tsSliceCmp(_.bytes[0.._.len()], other.bytes[0..other.len()]);
    }

    /// ASCII case-insensitive equality check.
    pub fn eqIgnoreAsciiCase(other: TinyAsciiStr4): bool {
        return eqIgnoreCase(_.bytes[0.._.len()], other.bytes[0..other.len()]);
    }

    /// Returns a lowercase copy using SWAR `Aligned4`.
    pub fn toAsciiLowercase(): TinyAsciiStr4 {
        return TinyAsciiStr4 { bytes: Aligned4.fromBytes(_.bytes[0..4]).toAsciiLowercaseBytes() };
    }

    /// Returns an uppercase copy using SWAR `Aligned4`.
    pub fn toAsciiUppercase(): TinyAsciiStr4 {
        return TinyAsciiStr4 { bytes: Aligned4.fromBytes(_.bytes[0..4]).toAsciiUppercaseBytes() };
    }

    /// Returns a titlecase copy using SWAR `Aligned4`.
    pub fn toAsciiTitlecase(): TinyAsciiStr4 {
        return TinyAsciiStr4 { bytes: Aligned4.fromBytes(_.bytes[0..4]).toAsciiTitlecaseBytes() };
    }

    /// Checks whether all bytes are ASCII alphabetic (`A-Z`, `a-z`).
    pub fn isAsciiAlphabetic(): bool {
        return Aligned4.fromBytes(_.bytes[0..4]).isAsciiAlphabetic();
    }

    /// Checks whether all bytes are ASCII alphanumeric (`A-Z`, `a-z`, `0-9`).
    pub fn isAsciiAlphanumeric(): bool {
        return Aligned4.fromBytes(_.bytes[0..4]).isAsciiAlphanumeric();
    }

    /// Checks whether all bytes are ASCII decimal digits (`0-9`).
    pub fn isAsciiNumeric(): bool {
        return Aligned4.fromBytes(_.bytes[0..4]).isAsciiNumeric();
    }

    /// Checks whether all bytes are ASCII lowercase letters (`a-z`).
    pub fn isAsciiLowercase(): bool {
        return tsAllLower(_.bytes[0..4], _.len());
    }

    /// Checks whether all bytes are ASCII uppercase letters (`A-Z`).
    pub fn isAsciiUppercase(): bool {
        return tsAllUpper(_.bytes[0..4], _.len());
    }

    /// Checks whether the string contains no uppercase ASCII letters (non-letters ignored, Rust parity).
    pub fn isAsciiLowercaseRelaxed(): bool {
        return Aligned4.fromBytes(_.bytes[0..4]).isAsciiLowercase();
    }

    /// Checks whether the string is in ASCII titlecase (non-letters ignored, Rust parity).
    pub fn isAsciiTitlecase(): bool {
        return Aligned4.fromBytes(_.bytes[0..4]).isAsciiTitlecase();
    }

    /// Checks whether the string contains no lowercase ASCII letters (non-letters ignored, Rust parity).
    pub fn isAsciiUppercaseRelaxed(): bool {
        return Aligned4.fromBytes(_.bytes[0..4]).isAsciiUppercase();
    }

    /// Checks whether all bytes are lowercase ASCII letters (`a-z`).
    pub fn isAsciiAlphabeticLowercase(): bool {
        return Aligned4.fromBytes(_.bytes[0..4]).isAsciiAlphabeticLowercase();
    }

    /// Checks whether all bytes are ASCII alphabetic in title case.
    pub fn isAsciiAlphabeticTitlecase(): bool {
        return Aligned4.fromBytes(_.bytes[0..4]).isAsciiAlphabeticTitlecase();
    }

    /// Checks whether all bytes are uppercase ASCII letters (`A-Z`).
    pub fn isAsciiAlphabeticUppercase(): bool {
        return Aligned4.fromBytes(_.bytes[0..4]).isAsciiAlphabeticUppercase();
    }
}

impl TinyStrOps for TinyAsciiStr4 {
    pub fn capacity(): usize { return 4; }
    pub fn byteLen(): usize { return _.len(); }
    pub fn isZeroLen(): bool { return _.isEmpty(); }
    pub fn nicheByte(): u8 { return 0xFF as u8; }
}

impl BakeSize for TinyAsciiStr4 {
    pub fn borrowsSize(): usize { return 0; }
}

impl AsUle for TinyAsciiStr4 {
    pub fn isValidUle(): bool { return tsValidatePacked(_.bytes[0..4]) == TINYSTR_OK; }
}

impl TinyStrDisplay for TinyAsciiStr4 {
    pub fn displayInto(out: []u8): usize { return _.asBytes(out); }
}

/// Result wrapper for fallible [`TinyAsciiStr4`] constructors.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TinyAsciiStr4Result {
    /// `true` if parsing succeeded without error.
    pub ok: bool,
    /// Parsed `TinyAsciiStr4` value (or empty on error).
    pub value: TinyAsciiStr4,
    /// Status code (`TINYSTR_OK` or `TINYSTR_ERR_*`).
    pub err: i64,
}

/// 8-byte stack-inline ASCII string (`0x01..0x7F`, zero-padded), packable as `u64`.
///
/// Preserves 100% of legacy `@cap/tinystr` API while adding full ICU4X `tinystr` v0.8.3 parity
/// (SWAR `Aligned8` predicates/case conversion, UTF-16, lossy constructors, decimal formatting,
/// resize/concat, and derive macros).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TinyAsciiStr8 {
    /// Zero-padded 8-byte ASCII storage.
    pub bytes: [8]u8,

    /// Returns an empty `TinyAsciiStr8`.
    pub static fn empty(): TinyAsciiStr8 {
        return TinyAsciiStr8 { bytes: [0; 8] };
    }

    /// Parses a UTF-8 byte slice into `TinyAsciiStr8Result`.
    pub static fn fromBytes(src: []const u8): TinyAsciiStr8Result {
        const err = tsValidateBytes(src, 8);
        if (err != TINYSTR_OK) {
            return TinyAsciiStr8Result { ok: false, value: TinyAsciiStr8.empty(), err: err };
        }
        let b: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < src.len) {
            b[i] = src[i];
            i += 1;
        }
        return TinyAsciiStr8Result { ok: true, value: TinyAsciiStr8 { bytes: b }, err: TINYSTR_OK };
    }

    /// Parses a CP `string` into `TinyAsciiStr8Result`.
    pub static fn fromStr(s: string): TinyAsciiStr8Result {
        return TinyAsciiStr8.fromBytes(s);
    }

    /// Alias matching Rust `TinyAsciiStr::try_from_utf8`.
    pub static fn tryFromUtf8(src: []const u8): TinyAsciiStr8Result {
        return TinyAsciiStr8.fromBytes(src);
    }

    /// Parses a UTF-16 code-unit slice into `TinyAsciiStr8Result` (mirrors `try_from_utf16`).
    pub static fn tryFromUtf16(src: []const u16): TinyAsciiStr8Result {
        const err = tsValidateUtf16(src, 8, false);
        if (err != TINYSTR_OK) {
            return TinyAsciiStr8Result { ok: false, value: TinyAsciiStr8.empty(), err: err };
        }
        let b: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < src.len) {
            b[i] = src[i] as u8;
            i += 1;
        }
        return TinyAsciiStr8Result { ok: true, value: TinyAsciiStr8 { bytes: b }, err: TINYSTR_OK };
    }

    /// Parses a fixed 8-byte raw array that may include trailing NUL bytes (mirrors `try_from_raw`).
    pub static fn tryFromRaw(raw: [8]u8): TinyAsciiStr8Result {
        const err = tsValidatePacked(raw[0..8]);
        if (err != TINYSTR_OK) {
            return TinyAsciiStr8Result { ok: false, value: TinyAsciiStr8.empty(), err: err };
        }
        return TinyAsciiStr8Result { ok: true, value: TinyAsciiStr8 { bytes: raw }, err: TINYSTR_OK };
    }

    /// Lossy UTF-8 constructor replacing invalid/NUL/non-ASCII bytes with `replacement` and truncating to 8.
    pub static fn fromUtf8Lossy(src: []const u8, replacement: u8): TinyAsciiStr8 {
        const repl = if (replacement > (0 as u8) && replacement < (0x80 as u8)) { replacement } else { '?' as u8 };
        let b: [8]u8 = [0; 8];
        const lim = if (src.len > 8) { 8 as usize } else { src.len };
        let i: usize = 0;
        while (i < lim) {
            const c = src[i];
            b[i] = if (c > (0 as u8) && c < (0x80 as u8)) { c } else { repl };
            i += 1;
        }
        return TinyAsciiStr8 { bytes: b };
    }

    /// Lossy UTF-16 constructor replacing invalid/NUL/non-ASCII code units with `replacement` and truncating to 8.
    pub static fn fromUtf16Lossy(src: []const u16, replacement: u8): TinyAsciiStr8 {
        const repl = if (replacement > (0 as u8) && replacement < (0x80 as u8)) { replacement } else { '?' as u8 };
        let b: [8]u8 = [0; 8];
        const lim = if (src.len > 8) { 8 as usize } else { src.len };
        let i: usize = 0;
        while (i < lim) {
            const c = src[i];
            b[i] = if (c > (0 as u16) && c < (0x80 as u16)) { c as u8 } else { repl };
            i += 1;
        }
        return TinyAsciiStr8 { bytes: b };
    }

    /// Formats `number` as unsigned base-10 digits (mirrors `new_unsigned_decimal`).
    pub static fn newUnsignedDecimal(number: u32): TinyAsciiStr8Result {
        let b: [8]u8 = [0; 8];
        const fit = tsFormatUnsignedDecimal(number, b[0..8]);
        return TinyAsciiStr8Result {
            ok: fit,
            value: TinyAsciiStr8 { bytes: b },
            err: if (fit) { TINYSTR_OK } else { TINYSTR_ERR_TOO_LONG },
        };
    }

    /// Unchecked constructor from a pre-validated 8-byte ASCII array.
    pub static fn fromUtf8Unchecked(raw: [8]u8): TinyAsciiStr8 {
        return TinyAsciiStr8 { bytes: raw };
    }

    /// Unpacks a little-endian `u64` into a `TinyAsciiStr8Result`.
    pub static fn fromPackedU64(v: u64): TinyAsciiStr8Result {
        let b: [8]u8 = [
            (v & (0xFF as u64)) as u8,
            ((v >> (8 as u6)) & (0xFF as u64)) as u8,
            ((v >> (16 as u6)) & (0xFF as u64)) as u8,
            ((v >> (24 as u6)) & (0xFF as u64)) as u8,
            ((v >> (32 as u6)) & (0xFF as u64)) as u8,
            ((v >> (40 as u6)) & (0xFF as u64)) as u8,
            ((v >> (48 as u6)) & (0xFF as u64)) as u8,
            ((v >> (56 as u6)) & (0xFF as u64)) as u8,
        ];
        const err = tsValidatePacked(b[0..8]);
        if (err != TINYSTR_OK) {
            return TinyAsciiStr8Result { ok: false, value: TinyAsciiStr8.empty(), err: err };
        }
        return TinyAsciiStr8Result { ok: true, value: TinyAsciiStr8 { bytes: b }, err: TINYSTR_OK };
    }

    /// Packs the 8 bytes into a little-endian `u64`.
    pub fn toPackedU64(): u64 {
        return (_.bytes[0] as u64)
            | ((_.bytes[1] as u64) << (8 as u6))
            | ((_.bytes[2] as u64) << (16 as u6))
            | ((_.bytes[3] as u64) << (24 as u6))
            | ((_.bytes[4] as u64) << (32 as u6))
            | ((_.bytes[5] as u64) << (40 as u6))
            | ((_.bytes[6] as u64) << (48 as u6))
            | ((_.bytes[7] as u64) << (56 as u6));
    }

    /// Returns the active byte length (`0..=8`).
    pub fn len(): usize {
        return Aligned8.fromBytes(_.bytes[0..8]).len();
    }

    /// Returns `true` if the string is empty.
    pub fn isEmpty(): bool {
        return _.bytes[0] == (0 as u8);
    }

    /// Copies the active bytes into `out` and returns the number of bytes copied.
    pub fn asBytes(out: []u8): usize {
        return tsCopyOut(_.bytes[0..8], _.len(), out);
    }

    /// Returns all 8 underlying bytes including trailing NULs.
    pub fn allBytes(): [8]u8 {
        return _.bytes;
    }

    /// Returns the byte at `idx`, or `0` if `idx >= 8`.
    pub fn byteAt(idx: usize): u8 {
        if (idx >= 8) {
            return 0 as u8;
        }
        return _.bytes[idx];
    }

    /// Truncates this 8-byte string into a 4-byte `TinyAsciiStr4`.
    pub fn resizeTo4(): TinyAsciiStr4 {
        return TinyAsciiStr4 { bytes: [_.bytes[0], _.bytes[1], _.bytes[2], _.bytes[3]] };
    }

    /// Zero-extends this 8-byte string into a 16-byte `TinyAsciiStr16`.
    pub fn resizeTo16(): TinyAsciiStr16 {
        let b: [16]u8 = [0; 16];
        @memcpy(b[0..8], _.bytes[0..8]);
        return TinyAsciiStr16 { bytes: b };
    }

    /// Concatenates this `TinyAsciiStr8` with another `TinyAsciiStr8` into a `TinyAsciiStr16`.
    pub fn concatTo16(other: TinyAsciiStr8): TinyAsciiStr16 {
        let b: [16]u8 = [0; 16];
        const l1 = _.len();
        if (l1 > 0) {
            @memcpy(b[0..l1], _.bytes[0..l1]);
        }
        const l2 = other.len();
        let j: usize = 0;
        while (j < l2 && (l1 + j) < 16) {
            b[l1 + j] = other.bytes[j];
            j += 1;
        }
        return TinyAsciiStr16 { bytes: b };
    }

    /// Returns `true` if `self` and `other` have identical bytes.
    pub fn eq(other: TinyAsciiStr8): bool {
        return bytesEq(_.bytes[0..8], other.bytes[0..8]);
    }

    /// Lexicographical comparison returning `-1`, `0`, or `1`.
    pub fn cmp(other: TinyAsciiStr8): i32 {
        return tsSliceCmp(_.bytes[0.._.len()], other.bytes[0..other.len()]);
    }

    /// ASCII case-insensitive equality check.
    pub fn eqIgnoreAsciiCase(other: TinyAsciiStr8): bool {
        return eqIgnoreCase(_.bytes[0.._.len()], other.bytes[0..other.len()]);
    }

    /// Returns a lowercase copy using SWAR `Aligned8`.
    pub fn toAsciiLowercase(): TinyAsciiStr8 {
        return TinyAsciiStr8 { bytes: Aligned8.fromBytes(_.bytes[0..8]).toAsciiLowercaseBytes() };
    }

    /// Returns an uppercase copy using SWAR `Aligned8`.
    pub fn toAsciiUppercase(): TinyAsciiStr8 {
        return TinyAsciiStr8 { bytes: Aligned8.fromBytes(_.bytes[0..8]).toAsciiUppercaseBytes() };
    }

    /// Returns a titlecase copy using SWAR `Aligned8`.
    pub fn toAsciiTitlecase(): TinyAsciiStr8 {
        return TinyAsciiStr8 { bytes: Aligned8.fromBytes(_.bytes[0..8]).toAsciiTitlecaseBytes() };
    }

    /// Checks whether all bytes are ASCII alphabetic (`A-Z`, `a-z`).
    pub fn isAsciiAlphabetic(): bool {
        return Aligned8.fromBytes(_.bytes[0..8]).isAsciiAlphabetic();
    }

    /// Checks whether all bytes are ASCII alphanumeric (`A-Z`, `a-z`, `0-9`).
    pub fn isAsciiAlphanumeric(): bool {
        return Aligned8.fromBytes(_.bytes[0..8]).isAsciiAlphanumeric();
    }

    /// Checks whether all bytes are ASCII decimal digits (`0-9`).
    pub fn isAsciiNumeric(): bool {
        return Aligned8.fromBytes(_.bytes[0..8]).isAsciiNumeric();
    }

    /// Checks whether all bytes are ASCII lowercase letters (`a-z`).
    pub fn isAsciiLowercase(): bool {
        return tsAllLower(_.bytes[0..8], _.len());
    }

    /// Checks whether all bytes are ASCII uppercase letters (`A-Z`).
    pub fn isAsciiUppercase(): bool {
        return tsAllUpper(_.bytes[0..8], _.len());
    }

    /// Checks whether the string contains no uppercase ASCII letters (non-letters ignored, Rust parity).
    pub fn isAsciiLowercaseRelaxed(): bool {
        return Aligned8.fromBytes(_.bytes[0..8]).isAsciiLowercase();
    }

    /// Checks whether the string is in ASCII titlecase (non-letters ignored, Rust parity).
    pub fn isAsciiTitlecase(): bool {
        return Aligned8.fromBytes(_.bytes[0..8]).isAsciiTitlecase();
    }

    /// Checks whether the string contains no lowercase ASCII letters (non-letters ignored, Rust parity).
    pub fn isAsciiUppercaseRelaxed(): bool {
        return Aligned8.fromBytes(_.bytes[0..8]).isAsciiUppercase();
    }

    /// Checks whether all bytes are lowercase ASCII letters (`a-z`).
    pub fn isAsciiAlphabeticLowercase(): bool {
        return Aligned8.fromBytes(_.bytes[0..8]).isAsciiAlphabeticLowercase();
    }

    /// Checks whether all bytes are ASCII alphabetic in title case.
    pub fn isAsciiAlphabeticTitlecase(): bool {
        return Aligned8.fromBytes(_.bytes[0..8]).isAsciiAlphabeticTitlecase();
    }

    /// Checks whether all bytes are uppercase ASCII letters (`A-Z`).
    pub fn isAsciiAlphabeticUppercase(): bool {
        return Aligned8.fromBytes(_.bytes[0..8]).isAsciiAlphabeticUppercase();
    }
}

impl TinyStrOps for TinyAsciiStr8 {
    pub fn capacity(): usize { return 8; }
    pub fn byteLen(): usize { return _.len(); }
    pub fn isZeroLen(): bool { return _.isEmpty(); }
    pub fn nicheByte(): u8 { return 0xFF as u8; }
}

impl BakeSize for TinyAsciiStr8 {
    pub fn borrowsSize(): usize { return 0; }
}

impl AsUle for TinyAsciiStr8 {
    pub fn isValidUle(): bool { return tsValidatePacked(_.bytes[0..8]) == TINYSTR_OK; }
}

impl TinyStrDisplay for TinyAsciiStr8 {
    pub fn displayInto(out: []u8): usize { return _.asBytes(out); }
}

/// Result wrapper for fallible [`TinyAsciiStr8`] constructors.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TinyAsciiStr8Result {
    /// `true` if parsing succeeded without error.
    pub ok: bool,
    /// Parsed `TinyAsciiStr8` value (or empty on error).
    pub value: TinyAsciiStr8,
    /// Status code (`TINYSTR_OK` or `TINYSTR_ERR_*`).
    pub err: i64,
}

/// 16-byte stack-inline ASCII string (`0x01..0x7F`, zero-padded), accelerated with 16-lane SIMD.
///
/// Preserves 100% of legacy `@cap/tinystr` API while adding full ICU4X `tinystr` v0.8.3 parity.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TinyAsciiStr16 {
    /// Zero-padded 16-byte ASCII storage.
    pub bytes: [16]u8,

    /// Returns an empty `TinyAsciiStr16`.
    pub static fn empty(): TinyAsciiStr16 {
        return TinyAsciiStr16 { bytes: [0; 16] };
    }

    /// Parses a UTF-8 byte slice into `TinyAsciiStr16Result`.
    pub static fn fromBytes(src: []const u8): TinyAsciiStr16Result {
        const err = tsValidateBytes(src, 16);
        if (err != TINYSTR_OK) {
            return TinyAsciiStr16Result { ok: false, value: TinyAsciiStr16.empty(), err: err };
        }
        let b: [16]u8 = [0; 16];
        if (src.len > 0) {
            @memcpy(b[0..src.len], src[0..src.len]);
        }
        return TinyAsciiStr16Result { ok: true, value: TinyAsciiStr16 { bytes: b }, err: TINYSTR_OK };
    }

    /// Parses a CP `string` into `TinyAsciiStr16Result`.
    pub static fn fromStr(s: string): TinyAsciiStr16Result {
        return TinyAsciiStr16.fromBytes(s);
    }

    /// Alias matching Rust `TinyAsciiStr::try_from_utf8`.
    pub static fn tryFromUtf8(src: []const u8): TinyAsciiStr16Result {
        return TinyAsciiStr16.fromBytes(src);
    }

    /// Parses a UTF-16 code-unit slice into `TinyAsciiStr16Result` (mirrors `try_from_utf16`).
    pub static fn tryFromUtf16(src: []const u16): TinyAsciiStr16Result {
        const err = tsValidateUtf16(src, 16, false);
        if (err != TINYSTR_OK) {
            return TinyAsciiStr16Result { ok: false, value: TinyAsciiStr16.empty(), err: err };
        }
        let b: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < src.len) {
            b[i] = src[i] as u8;
            i += 1;
        }
        return TinyAsciiStr16Result { ok: true, value: TinyAsciiStr16 { bytes: b }, err: TINYSTR_OK };
    }

    /// Parses a fixed 16-byte raw array that may include trailing NUL bytes (mirrors `try_from_raw`).
    pub static fn tryFromRaw(raw: [16]u8): TinyAsciiStr16Result {
        const err = tsValidatePacked(raw[0..16]);
        if (err != TINYSTR_OK) {
            return TinyAsciiStr16Result { ok: false, value: TinyAsciiStr16.empty(), err: err };
        }
        return TinyAsciiStr16Result { ok: true, value: TinyAsciiStr16 { bytes: raw }, err: TINYSTR_OK };
    }

    /// Lossy UTF-8 constructor replacing invalid/NUL/non-ASCII bytes with `replacement` and truncating to 16.
    pub static fn fromUtf8Lossy(src: []const u8, replacement: u8): TinyAsciiStr16 {
        const repl = if (replacement > (0 as u8) && replacement < (0x80 as u8)) { replacement } else { '?' as u8 };
        let b: [16]u8 = [0; 16];
        const lim = if (src.len > 16) { 16 as usize } else { src.len };
        let i: usize = 0;
        while (i < lim) {
            const c = src[i];
            b[i] = if (c > (0 as u8) && c < (0x80 as u8)) { c } else { repl };
            i += 1;
        }
        return TinyAsciiStr16 { bytes: b };
    }

    /// Lossy UTF-16 constructor replacing invalid/NUL/non-ASCII code units with `replacement` and truncating to 16.
    pub static fn fromUtf16Lossy(src: []const u16, replacement: u8): TinyAsciiStr16 {
        const repl = if (replacement > (0 as u8) && replacement < (0x80 as u8)) { replacement } else { '?' as u8 };
        let b: [16]u8 = [0; 16];
        const lim = if (src.len > 16) { 16 as usize } else { src.len };
        let i: usize = 0;
        while (i < lim) {
            const c = src[i];
            b[i] = if (c > (0 as u16) && c < (0x80 as u16)) { c as u8 } else { repl };
            i += 1;
        }
        return TinyAsciiStr16 { bytes: b };
    }

    /// Formats `number` as unsigned base-10 digits (mirrors `new_unsigned_decimal`).
    pub static fn newUnsignedDecimal(number: u32): TinyAsciiStr16Result {
        let b: [16]u8 = [0; 16];
        const fit = tsFormatUnsignedDecimal(number, b[0..16]);
        return TinyAsciiStr16Result {
            ok: fit,
            value: TinyAsciiStr16 { bytes: b },
            err: if (fit) { TINYSTR_OK } else { TINYSTR_ERR_TOO_LONG },
        };
    }

    /// Unchecked constructor from a pre-validated 16-byte ASCII array.
    pub static fn fromUtf8Unchecked(raw: [16]u8): TinyAsciiStr16 {
        return TinyAsciiStr16 { bytes: raw };
    }

    /// Returns the active byte length (`0..=16`).
    pub fn len(): usize {
        return tsSliceLen(_.bytes[0..16]);
    }

    /// Returns `true` if the string is empty.
    pub fn isEmpty(): bool {
        return _.bytes[0] == (0 as u8);
    }

    /// Copies the active bytes into `out` and returns the number of bytes copied.
    pub fn asBytes(out: []u8): usize {
        return tsCopyOut(_.bytes[0..16], _.len(), out);
    }

    /// Returns all 16 underlying bytes including trailing NULs.
    pub fn allBytes(): [16]u8 {
        return _.bytes;
    }

    /// Returns the byte at `idx`, or `0` if `idx >= 16`.
    pub fn byteAt(idx: usize): u8 {
        if (idx >= 16) {
            return 0 as u8;
        }
        return _.bytes[idx];
    }

    /// Truncates this 16-byte string into a 4-byte `TinyAsciiStr4`.
    pub fn resizeTo4(): TinyAsciiStr4 {
        return TinyAsciiStr4 { bytes: [_.bytes[0], _.bytes[1], _.bytes[2], _.bytes[3]] };
    }

    /// Truncates this 16-byte string into an 8-byte `TinyAsciiStr8`.
    pub fn resizeTo8(): TinyAsciiStr8 {
        let b: [8]u8 = [0; 8];
        @memcpy(b[0..8], _.bytes[0..8]);
        return TinyAsciiStr8 { bytes: b };
    }

    /// Returns `true` if `self` and `other` have identical bytes.
    pub fn eq(other: TinyAsciiStr16): bool {
        return bytesEq(_.bytes[0..16], other.bytes[0..16]);
    }

    /// Lexicographical comparison returning `-1`, `0`, or `1`.
    pub fn cmp(other: TinyAsciiStr16): i32 {
        return tsSliceCmp(_.bytes[0.._.len()], other.bytes[0..other.len()]);
    }

    /// ASCII case-insensitive equality check.
    pub fn eqIgnoreAsciiCase(other: TinyAsciiStr16): bool {
        return eqIgnoreCase(_.bytes[0.._.len()], other.bytes[0..other.len()]);
    }

    /// Returns a lowercase copy using 16-lane SIMD.
    pub fn toAsciiLowercase(): TinyAsciiStr16 {
        return TinyAsciiStr16 { bytes: Aligned16.fromBytes(_.bytes).toAsciiLowercaseBytes() };
    }

    /// Returns an uppercase copy using 16-lane SIMD.
    pub fn toAsciiUppercase(): TinyAsciiStr16 {
        return TinyAsciiStr16 { bytes: Aligned16.fromBytes(_.bytes).toAsciiUppercaseBytes() };
    }

    /// Returns a titlecase copy using 16-lane SIMD.
    pub fn toAsciiTitlecase(): TinyAsciiStr16 {
        let b = Aligned16.fromBytes(_.bytes).toAsciiLowercaseBytes();
        b[0] = toUpperByte(_.bytes[0]);
        return TinyAsciiStr16 { bytes: b };
    }

    /// Checks whether all bytes are ASCII alphabetic (`A-Z`, `a-z`).
    pub fn isAsciiAlphabetic(): bool {
        return tsAllAlpha(_.bytes[0..16], _.len());
    }

    /// Checks whether all bytes are ASCII alphanumeric (`A-Z`, `a-z`, `0-9`).
    pub fn isAsciiAlphanumeric(): bool {
        return tsAllAlnum(_.bytes[0..16], _.len());
    }

    /// Checks whether all bytes are ASCII decimal digits (`0-9`).
    pub fn isAsciiNumeric(): bool {
        return tsAllDigit(_.bytes[0..16], _.len());
    }

    /// Checks whether all bytes are ASCII lowercase letters (`a-z`).
    pub fn isAsciiLowercase(): bool {
        return tsAllLower(_.bytes[0..16], _.len());
    }

    /// Checks whether all bytes are ASCII uppercase letters (`A-Z`).
    pub fn isAsciiUppercase(): bool {
        return tsAllUpper(_.bytes[0..16], _.len());
    }

    /// Checks whether the string contains no uppercase ASCII letters (non-letters ignored, Rust parity).
    pub fn isAsciiLowercaseRelaxed(): bool {
        return checkIsAsciiBytes(_.bytes[0..16], AsciiCheckKind.Lowercase);
    }

    /// Checks whether the string is in ASCII titlecase (non-letters ignored, Rust parity).
    pub fn isAsciiTitlecase(): bool {
        return checkIsAsciiBytes(_.bytes[0..16], AsciiCheckKind.Titlecase);
    }

    /// Checks whether the string contains no lowercase ASCII letters (non-letters ignored, Rust parity).
    pub fn isAsciiUppercaseRelaxed(): bool {
        return checkIsAsciiBytes(_.bytes[0..16], AsciiCheckKind.Uppercase);
    }

    /// Checks whether all bytes are lowercase ASCII letters (`a-z`).
    pub fn isAsciiAlphabeticLowercase(): bool {
        return checkIsAsciiBytes(_.bytes[0..16], AsciiCheckKind.AlphabeticLowercase);
    }

    /// Checks whether all bytes are ASCII alphabetic in title case.
    pub fn isAsciiAlphabeticTitlecase(): bool {
        return checkIsAsciiBytes(_.bytes[0..16], AsciiCheckKind.AlphabeticTitlecase);
    }

    /// Checks whether all bytes are uppercase ASCII letters (`A-Z`).
    pub fn isAsciiAlphabeticUppercase(): bool {
        return checkIsAsciiBytes(_.bytes[0..16], AsciiCheckKind.AlphabeticUppercase);
    }
}

impl TinyStrOps for TinyAsciiStr16 {
    pub fn capacity(): usize { return 16; }
    pub fn byteLen(): usize { return _.len(); }
    pub fn isZeroLen(): bool { return _.isEmpty(); }
    pub fn nicheByte(): u8 { return 0xFF as u8; }
}

impl BakeSize for TinyAsciiStr16 {
    pub fn borrowsSize(): usize { return 0; }
}

impl AsUle for TinyAsciiStr16 {
    pub fn isValidUle(): bool { return tsValidatePacked(_.bytes[0..16]) == TINYSTR_OK; }
}

impl TinyStrDisplay for TinyAsciiStr16 {
    pub fn displayInto(out: []u8): usize { return _.asBytes(out); }
}

/// Result wrapper for fallible [`TinyAsciiStr16`] constructors.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TinyAsciiStr16Result {
    /// `true` if parsing succeeded without error.
    pub ok: bool,
    /// Parsed `TinyAsciiStr16` value (or empty on error).
    pub value: TinyAsciiStr16,
    /// Status code (`TINYSTR_OK` or `TINYSTR_ERR_*`).
    pub err: i64,
}

/// Compatibility type alias mirroring Rust `pub type TinyStr4 = TinyAsciiStr<4>;`.
pub type TinyStr4 = TinyAsciiStr4;
/// Compatibility type alias mirroring Rust `pub type TinyStr8 = TinyAsciiStr<8>;`.
pub type TinyStr8 = TinyAsciiStr8;
/// Compatibility type alias mirroring Rust `pub type TinyStr16 = TinyAsciiStr<16>;`.
pub type TinyStr16 = TinyAsciiStr16;

/// Migrated equivalent of Rust `macro_rules! tinystr!($n, $s)` for compile-time validated
/// `TinyAsciiStr4` construction. Triggers `@compileError` if `s` exceeds 4 bytes, contains NUL,
/// or contains non-ASCII bytes.
pub fn tinystr4(comptime s: string): TinyAsciiStr4 {
    if (s.len > 4) {
        @compileError("tinystr4: string literal exceeds 4 bytes");
    }
    let b: [4]u8 = [0; 4];
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch == (0 as u8)) {
            @compileError("tinystr4: string literal contains NUL byte");
        }
        if (ch >= (0x80 as u8)) {
            @compileError("tinystr4: string literal contains non-ASCII byte");
        }
        b[i] = ch;
        i += 1;
    }
    return TinyAsciiStr4 { bytes: b };
}

/// Migrated equivalent of Rust `macro_rules! tinystr!($n, $s)` for compile-time validated
/// `TinyAsciiStr8` construction.
pub fn tinystr8(comptime s: string): TinyAsciiStr8 {
    if (s.len > 8) {
        @compileError("tinystr8: string literal exceeds 8 bytes");
    }
    let b: [8]u8 = [0; 8];
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch == (0 as u8)) {
            @compileError("tinystr8: string literal contains NUL byte");
        }
        if (ch >= (0x80 as u8)) {
            @compileError("tinystr8: string literal contains non-ASCII byte");
        }
        b[i] = ch;
        i += 1;
    }
    return TinyAsciiStr8 { bytes: b };
}

/// Migrated equivalent of Rust `macro_rules! tinystr!($n, $s)` for compile-time validated
/// `TinyAsciiStr16` construction.
pub fn tinystr16(comptime s: string): TinyAsciiStr16 {
    if (s.len > 16) {
        @compileError("tinystr16: string literal exceeds 16 bytes");
    }
    let b: [16]u8 = [0; 16];
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch == (0 as u8)) {
            @compileError("tinystr16: string literal contains NUL byte");
        }
        if (ch >= (0x80 as u8)) {
            @compileError("tinystr16: string literal contains non-ASCII byte");
        }
        b[i] = ch;
        i += 1;
    }
    return TinyAsciiStr16 { bytes: b };
}

/// Migrated generic equivalent of Rust `macro_rules! tinystr!($n:literal, $s:literal)`.
/// Validates `s` at compile time and returns `TinyAsciiStr(N)`.
pub fn tinystr(comptime N: usize, comptime s: string): TinyAsciiStr(N) {
    if (s.len > N) {
        @compileError("tinystr: string literal exceeds fixed capacity N");
    }
    let b: [N]u8 = [0; N];
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (ch == (0 as u8)) {
            @compileError("tinystr: string literal contains NUL byte");
        }
        if (ch >= (0x80 as u8)) {
            @compileError("tinystr: string literal contains non-ASCII byte");
        }
        b[i] = ch;
        i += 1;
    }
    return TinyAsciiStr(N).fromUtf8Unchecked(b);
}

/// Validates a packed byte slice as a sequence of `N`-byte `TinyAsciiStr` ULE elements
/// (mirrors `src/ule.rs` `ULE::validate_bytes`).
@cfg(feature = "zerovec")
pub fn validateTinyStrUleBytes(bytes: []const u8, stride: usize): UleError? {
    if (stride == 0 || (bytes.len % stride) != 0) {
        return UleError.InvalidLength;
    }
    let offset: usize = 0;
    while (offset < bytes.len) {
        if (tsValidatePacked(bytes[offset .. offset + stride]) != TINYSTR_OK) {
            return UleError.ParseFailed;
        }
        offset += stride;
    }
    return null;
}

/// Formats a `TinyAsciiStr` as a `databake`-compatible constructor expression
/// (mirrors `src/databake.rs` `Bake::bake`).
@cfg(feature = "databake")
pub fn bakeTinyStrExpr(src: []const u8, n: usize, out: []u8): usize {
    let pos: usize = 0;
    const prefix = "tinystr::tinystr!(";
    let i: usize = 0;
    while (i < prefix.len && pos < out.len) {
        out[pos] = prefix[i];
        pos += 1;
        i += 1;
    }
    // Emit capacity N in decimal
    let tmp: [24]u8 = [0; 24];
    let dn: usize = 0;
    let v = n;
    if (v == 0) {
        tmp[0] = '0' as u8;
        dn = 1;
    } else {
        while (v > 0 && dn < 24) {
            tmp[dn] = (('0' as usize) + (v % 10)) as u8;
            v = v / 10;
            dn += 1;
        }
    }
    let d: usize = dn;
    while (d > 0 && pos < out.len) {
        d -= 1;
        out[pos] = tmp[d];
        pos += 1;
    }
    const mid = ", \"";
    let m: usize = 0;
    while (m < mid.len && pos < out.len) {
        out[pos] = mid[m];
        pos += 1;
        m += 1;
    }
    const active = tsSliceLen(src);
    let k: usize = 0;
    while (k < active && pos < out.len) {
        out[pos] = src[k];
        pos += 1;
        k += 1;
    }
    const suffix = "\")";
    let s: usize = 0;
    while (s < suffix.len && pos < out.len) {
        out[pos] = suffix[s];
        pos += 1;
        s += 1;
    }
    return pos;
}

/// Serializes a `TinyAsciiStr` byte buffer in human-readable (UTF-8 string) or binary (fixed tuple)
/// mode into `out` (mirrors `src/serde.rs` `Serialize::serialize`).
@cfg(feature = "serde")
pub fn serializeTinyStrBytes(src: []const u8, human_readable: bool, out: []u8): usize {
    if (human_readable) {
        return tsCopyOut(src, tsSliceLen(src), out);
    }
    return tsCopyOut(src, src.len, out);
}

/// Deserializes a `TinyAsciiStr` byte buffer in human-readable or binary tuple mode into `dst`
/// (mirrors `src/serde.rs` `Deserialize::deserialize`). Returns `TINYSTR_OK` or `TINYSTR_ERR_*`.
@cfg(feature = "serde")
pub fn deserializeTinyStrBytes(input: []const u8, human_readable: bool, dst: []u8): i64 {
    let i: usize = 0;
    while (i < dst.len) {
        dst[i] = 0 as u8;
        i += 1;
    }
    if (human_readable) {
        const err = tsValidateBytes(input, dst.len);
        if (err != TINYSTR_OK) {
            return err;
        }
        if (input.len > 0) {
            @memcpy(dst[0..input.len], input[0..input.len]);
        }
        return TINYSTR_OK;
    }
    if (input.len != dst.len) {
        return TINYSTR_ERR_TOO_LONG;
    }
    const err = tsValidatePacked(input);
    if (err != TINYSTR_OK) {
        return err;
    }
    if (input.len > 0) {
        @memcpy(dst[0..input.len], input[0..input.len]);
    }
    return TINYSTR_OK;
}
