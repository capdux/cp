// Source: crates.io/simd_cesu8@1.2.0 (https://github.com/seancroach/simd_cesu8, Apache-2.0 OR MIT) | Upstream LOC: 1666 -> CP LOC: 1407 (84.5%)
//
// Fast, SIMD- and SWAR-accelerated CESU-8 and Java Modified UTF-8 (MUTF-8)
// encoder, decoder, and validator.
//
// CESU-8 (Compatibility Encoding Scheme for UTF-16: 8-Bit) is identical to
// UTF-8 for all Basic Multilingual Plane (BMP) code points (U+0000..U+FFFF),
// while supplementary plane code points (U+10000..U+10FFFF, 4-byte UTF-8) are
// encoded as a pair of 3-byte UTF-8-encoded UTF-16 surrogates (6 bytes total).
//
// Java Modified UTF-8 (MUTF-8) is a variant of CESU-8 that additionally
// encodes the NUL character (U+0000) as the 2-byte overlong sequence
// `[0xC0, 0x80]`, ensuring that encoded strings contain no embedded zero bytes.
//
// Architecture (1:1 port of upstream `simd_cesu8`):
// 1. `DecodingError` — Zero-sized error representation (`"invalid input"`).
// 2. `CowBytes` / `DecodeResult` / `EncodeResult` — Borrowed vs Owned zero-copy
//    fast-path results (mirrors Rust `Cow<'_, str>` and `Cow<'_, [u8]>`).
// 3. `implementation` — Three-tier header scanner:
//    - Fallback byte-by-byte scanner
//    - Word-at-a-time SWAR (`u64`) scanner with bit-hacks
//    - SIMD `@Vector(16, u8)` 16-lane scanner
// 4. `internal` — Surrogate pair codecs, 32-bit bitmask validator, strict &
//    lossy CESU-8/MUTF-8 decoder, and CESU-8/MUTF-8 encoder.
// 5. Public CESU-8 API — `decode`, `decodeStrict`, `decodeLossy`,
//    `decodeLossyStrict`, `encode`, `encodeInto`, `needsEncoded`, `encodedLen`.
// 6. Public MUTF-8 API (`Mutf8` struct & `mutf8*` functions) — `mutf8Decode`,
//    `mutf8DecodeStrict`, `mutf8DecodeLossy`, `mutf8DecodeLossyStrict`,
//    `mutf8Encode`, `mutf8EncodeInto`, `mutf8NeedsEncoded`, `mutf8EncodedLen`.

// ============================================================================
// 1. Constants & Error Types (error.rs parity)
// ============================================================================

/// The UTF-8 encoding of U+FFFD REPLACEMENT CHARACTER (``).
/// Because CESU-8 and MUTF-8 only differ in how they encode 4-byte characters
/// and null, this 3-byte sequence is valid as-is in UTF-8, CESU-8, and MUTF-8.
pub const REPLACEMENT_UTF8: [3]u8 = [0xEF, 0xBF, 0xBD];

/// A zero-sized-semantics error type that represents an error that occurred
/// while decoding CESU-8 or MUTF-8 input.
///
/// Matches upstream `simd_cesu8::DecodingError`: no position information is
/// carried, only that a decoding error occurred.
pub struct DecodingError {
    pub code: u8 = 1;

    /// Formats the error as Display (`"invalid input"`).
    pub fn message(): string {
        return "invalid input";
    }

    /// Formats the error as Display (`"invalid input"`).
    pub fn toString(): string {
        return "invalid input";
    }

    /// Formats the error as Debug (`"DecodingError"`).
    pub fn debugName(): string {
        return "DecodingError";
    }
}

/// Discriminant indicating whether a decoded or encoded result borrows the
/// original input slice directly (zero-copy fast path) or was written into
/// the caller-provided output buffer (owned / transcoded path).
pub enum CowKind: u8 {
    /// Zero-copy borrow of the original input bytes (no transcoding needed).
    Borrowed = 0,
    /// Transcoded bytes written into the caller's output buffer.
    Owned = 1,
}

/// Result of a fallible CESU-8 or MUTF-8 decode operation.
///
/// Mirrors Rust `Result<Cow<'_, str>, DecodingError>`:
/// - When `ok == true` and `kind == CowKind.Borrowed`, `data` borrows the
///   input slice directly with zero bytes written to `out`.
/// - When `ok == true` and `kind == CowKind.Owned`, `data` is the slice of
///   `out[0..written]` containing the transcoded UTF-8 bytes.
/// - When `ok == false`, `err` holds `DecodingError`.
pub struct DecodeResult {
    pub ok: bool = false;
    pub kind: CowKind = CowKind.Borrowed;
    pub data: []const u8 = "";
    pub written: usize = 0;
    pub err: DecodingError? = null;

    /// Returns `true` if decoding succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if decoding failed with `DecodingError`.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Returns `true` if the result borrowed the input without transcoding.
    pub fn isBorrowed(): bool {
        return _.ok && _.kind == CowKind.Borrowed;
    }

    /// Returns `true` if the result was transcoded into the output buffer.
    pub fn isOwned(): bool {
        return _.ok && _.kind == CowKind.Owned;
    }

    /// Constructs a successful `Borrowed` result.
    pub static fn borrowed(slice: []const u8): DecodeResult {
        return DecodeResult {
            ok: true,
            kind: CowKind.Borrowed,
            data: slice,
            written: 0,
            err: null,
        };
    }

    /// Constructs a successful `Owned` result referencing `out[0..n]`.
    pub static fn owned(slice: []const u8, n: usize): DecodeResult {
        return DecodeResult {
            ok: true,
            kind: CowKind.Owned,
            data: slice,
            written: n,
            err: null,
        };
    }

    /// Constructs a failed `DecodingError` result.
    pub static fn fail(): DecodeResult {
        return DecodeResult {
            ok: false,
            kind: CowKind.Borrowed,
            data: "",
            written: 0,
            err: DecodingError {},
        };
    }
}

/// Result of a CESU-8 or MUTF-8 encode operation.
///
/// Mirrors Rust `Cow<'_, [u8]>`:
/// - When `kind == CowKind.Borrowed`, the input UTF-8 is already valid in the
///   target encoding and `data` borrows the input slice directly.
/// - When `kind == CowKind.Owned`, `data` holds the encoded bytes in `out[0..written]`.
/// - When `overflow == true`, the caller's `out` buffer was too small; `required`
///   reports the exact number of bytes needed.
pub struct EncodeResult {
    pub kind: CowKind = CowKind.Borrowed;
    pub data: []const u8 = "";
    pub written: usize = 0;
    pub required: usize = 0;
    pub overflow: bool = false;

    /// Returns `true` if the input was already valid and borrowed zero-copy.
    pub fn isBorrowed(): bool {
        return !_.overflow && _.kind == CowKind.Borrowed;
    }

    /// Returns `true` if the output was transcoded into the caller's buffer.
    pub fn isOwned(): bool {
        return !_.overflow && _.kind == CowKind.Owned;
    }

    /// Returns `true` if encoding succeeded without buffer overflow.
    pub fn isOk(): bool {
        return !_.overflow;
    }

    /// Constructs a zero-copy `Borrowed` result.
    pub static fn borrowed(slice: []const u8): EncodeResult {
        return EncodeResult {
            kind: CowKind.Borrowed,
            data: slice,
            written: 0,
            required: slice.len,
            overflow: false,
        };
    }

    /// Constructs a transcoded `Owned` result.
    pub static fn owned(slice: []const u8, n: usize): EncodeResult {
        return EncodeResult {
            kind: CowKind.Owned,
            data: slice,
            written: n,
            required: n,
            overflow: false,
        };
    }

    /// Constructs an overflow result indicating `need` bytes are required.
    pub static fn bufferTooSmall(need: usize): EncodeResult {
        return EncodeResult {
            kind: CowKind.Owned,
            data: "",
            written: 0,
            required: need,
            overflow: true,
        };
    }
}

// ============================================================================
// 2. Encoding Flavor & Options (internal.rs)
// ============================================================================

/// Selects between standard CESU-8 and Java Modified UTF-8 (MUTF-8).
pub enum Flavor: u8 {
    /// Standard CESU-8 (4-byte UTF-8 encoded as 6-byte surrogate pair; NUL is 0x00).
    Cesu8 = 0,
    /// Java Modified UTF-8 (4-byte UTF-8 as 6-byte surrogate pair; NUL is 0xC0 0x80).
    Mutf8 = 1,
}

/// Internal decoding options controlling flavor and error handling mode.
pub struct DecodeOptions {
    pub flavor: Flavor = Flavor.Cesu8;
    pub lossy: bool = false;
}

// ============================================================================
// 3. RFC 3629 UTF-8 Validation (simdutf8::basic::from_utf8 parity)
// ============================================================================

/// Returns `true` if `bytes` is strictly valid RFC 3629 UTF-8.
///
/// Uses an 8-byte ASCII SWAR fast path to skip pure-ASCII spans before falling
/// back to full RFC 3629 multibyte sequence validation (rejecting overlong
/// encodings, UTF-16 surrogates U+D800..U+DFFF, and code points > U+10FFFF).
pub fn isValidUtf8(bytes: []const u8): bool {
    let i: usize = 0;
    const len = bytes.len;

    while (i < len) {
        // Fast-path: check 8 ASCII bytes at a time
        while (i + 8 <= len) {
            const b0 = bytes[i];
            const b1 = bytes[i + 1];
            const b2 = bytes[i + 2];
            const b3 = bytes[i + 3];
            const b4 = bytes[i + 4];
            const b5 = bytes[i + 5];
            const b6 = bytes[i + 6];
            const b7 = bytes[i + 7];
            if (((b0 | b1 | b2 | b3 | b4 | b5 | b6 | b7) & 0x80) == 0) {
                i += 8;
            } else {
                break;
            }
        }
        if (i >= len) {
            break;
        }

        const b0 = bytes[i];
        if (b0 < 0x80) {
            i += 1;
            continue;
        }

        // 2-byte sequence: 0xC2..=0xDF, 0x80..=0xBF
        if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 >= len) {
                return false;
            }
            if ((bytes[i + 1] & 0xC0) != 0x80) {
                return false;
            }
            i += 2;
            continue;
        }

        // 3-byte sequence: 0xE0..=0xEF (excludes overlongs & surrogates U+D800..U+DFFF)
        if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 2 >= len) {
                return false;
            }
            const b1 = bytes[i + 1];
            const b2 = bytes[i + 2];
            if (b0 == 0xE0) {
                if (b1 < 0xA0 || b1 > 0xBF) {
                    return false;
                }
            } else if (b0 == 0xED) {
                if (b1 < 0x80 || b1 > 0x9F) {
                    return false;
                }
            } else {
                if ((b1 & 0xC0) != 0x80) {
                    return false;
                }
            }
            if ((b2 & 0xC0) != 0x80) {
                return false;
            }
            i += 3;
            continue;
        }

        // 4-byte sequence: 0xF0..=0xF4 (U+10000..U+10FFFF)
        if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 3 >= len) {
                return false;
            }
            const b1 = bytes[i + 1];
            const b2 = bytes[i + 2];
            const b3 = bytes[i + 3];
            if (b0 == 0xF0) {
                if (b1 < 0x90 || b1 > 0xBF) {
                    return false;
                }
            } else if (b0 == 0xF4) {
                if (b1 < 0x80 || b1 > 0x8F) {
                    return false;
                }
            } else {
                if ((b1 & 0xC0) != 0x80) {
                    return false;
                }
            }
            if ((b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) {
                return false;
            }
            i += 4;
            continue;
        }

        return false;
    }

    return true;
}

// ============================================================================
// 4. Implementation Layer: Fallback, SWAR Word, and SIMD Scanners
//    (implementation/fallback.rs, word.rs, simd.rs parity)
// ============================================================================

/// Fallback byte-by-byte check for a UTF-8 4-byte character leading byte
/// (`(b & 0b1111_1000) == 0b1111_0000`, i.e., `0xF0..=0xF7`).
pub fn fallbackContainsUtf84ByteCharHeader(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) {
        if ((bytes[i] & 0xF8) == 0xF0) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Fallback byte-by-byte check for a NUL byte (`0x00`) or a UTF-8 4-byte
/// character leading byte (`0xF0..=0xF7`).
pub fn fallbackContainsNullOrUtf84ByteCharHeader(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) {
        const b = bytes[i];
        if (b == 0x00 || (b & 0xF8) == 0xF0) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Broadcasts a single byte `b` across all 8 lanes of a `u64` word.
fn u64RepeatU8(b: u8): u64 {
    const x: u64 = b as u64;
    return x * 0x0101_0101_0101_0101;
}

/// SWAR bit-hack: returns `true` if any of the 8 bytes in `word` is `0x00`.
/// Formula: `((word - 0x0101...) & ~word & 0x8080...) != 0`.
pub fn wordContainsNullByte(word: u64): bool {
    const LOW_MASK: u64 = 0x0101_0101_0101_0101;
    const HIGH_MASK: u64 = 0x8080_8080_8080_8080;
    return ((word -% LOW_MASK) & (~word) & HIGH_MASK) != 0;
}

/// SWAR bit-hack: returns `true` if any of the 8 bytes in `word` matches
/// `(byte & 0b1111_1000) == 0b1111_0000`.
pub fn wordContainsUtf84ByteCharHeader(word: u64): bool {
    const MASK: u64 = 0xF8F8_F8F8_F8F8_F8F8;
    const HEADER: u64 = 0xF0F0_F0F0_F0F0_F0F0;
    return wordContainsNullByte((word & MASK) ^ HEADER);
}

/// SWAR bit-hack: returns `true` if any byte in `word` is `0x00` or matches
/// a UTF-8 4-byte leading byte header.
pub fn wordContainsNullOrUtf84ByteCharHeader(word: u64): bool {
    return wordContainsNullByte(word) || wordContainsUtf84ByteCharHeader(word);
}

/// Loads 8 bytes at `bytes[offset..offset + 8]` into a little-endian `u64`.
fn loadU64Le(bytes: []const u8, offset: usize): u64 {
    const b0: u64 = bytes[offset] as u64;
    const b1: u64 = bytes[offset + 1] as u64;
    const b2: u64 = bytes[offset + 2] as u64;
    const b3: u64 = bytes[offset + 3] as u64;
    const b4: u64 = bytes[offset + 4] as u64;
    const b5: u64 = bytes[offset + 5] as u64;
    const b6: u64 = bytes[offset + 6] as u64;
    const b7: u64 = bytes[offset + 7] as u64;
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24)
        | (b4 << 32) | (b5 << 40) | (b6 << 48) | (b7 << 56);
}

/// Word-at-a-time SWAR scanner for UTF-8 4-byte character headers.
/// Mirrors `implementation::word::contains_utf8_4_byte_char_header`.
pub fn wordScanContainsUtf84ByteCharHeader(bytes: []const u8): bool {
    const len = bytes.len;
    if (len < 8) {
        return fallbackContainsUtf84ByteCharHeader(bytes);
    }

    let i: usize = 0;
    while (i + 8 <= len) {
        if (wordContainsUtf84ByteCharHeader(loadU64Le(bytes, i))) {
            return true;
        }
        i += 8;
    }

    // Overlapping tail word (mirrors upstream last_word read)
    if (i < len) {
        if (wordContainsUtf84ByteCharHeader(loadU64Le(bytes, len - 8))) {
            return true;
        }
    }
    return false;
}

/// Word-at-a-time SWAR scanner for NUL bytes or UTF-8 4-byte headers.
/// Mirrors `implementation::word::contains_null_or_utf8_4_byte_char_header`.
pub fn wordScanContainsNullOrUtf84ByteCharHeader(bytes: []const u8): bool {
    const len = bytes.len;
    if (len < 8) {
        return fallbackContainsNullOrUtf84ByteCharHeader(bytes);
    }

    let i: usize = 0;
    while (i + 8 <= len) {
        if (wordContainsNullOrUtf84ByteCharHeader(loadU64Le(bytes, i))) {
            return true;
        }
        i += 8;
    }

    // Overlapping tail word
    if (i < len) {
        if (wordContainsNullOrUtf84ByteCharHeader(loadU64Le(bytes, len - 8))) {
            return true;
        }
    }
    return false;
}

type Vec16U8 = @Vector(16, u8);

/// SIMD 16-lane scanner for UTF-8 4-byte character headers (`0xF0..=0xF7`).
/// Mirrors `implementation::simd::contains_utf8_4_byte_char_header`.
pub fn simdContainsUtf84ByteCharHeader(bytes: []const u8): bool {
    const len = bytes.len;
    if (len < 16) {
        return wordScanContainsUtf84ByteCharHeader(bytes);
    }

    const mask: Vec16U8 = @splat(0xF8);
    const header: Vec16U8 = @splat(0xF0);
    let i: usize = 0;

    while (i + 16 <= len) {
        let chunk: [16]u8 = [0; 16];
        let k: usize = 0;
        while (k < 16) {
            chunk[k] = bytes[i + k];
            k += 1;
        }
        const v: Vec16U8 = chunk;
        const eq = (v & mask) == header;
        if (@reduce(.Or, eq)) {
            return true;
        }
        i += 16;
    }

    return wordScanContainsUtf84ByteCharHeader(bytes[i..len]);
}

/// SIMD 16-lane scanner for NUL bytes (`0x00`) or UTF-8 4-byte headers.
/// Mirrors `implementation::simd::contains_null_or_utf8_4_byte_char_header`.
pub fn simdContainsNullOrUtf84ByteCharHeader(bytes: []const u8): bool {
    const len = bytes.len;
    if (len < 16) {
        return wordScanContainsNullOrUtf84ByteCharHeader(bytes);
    }

    const zero: Vec16U8 = @splat(0x00);
    const mask: Vec16U8 = @splat(0xF8);
    const header: Vec16U8 = @splat(0xF0);
    let i: usize = 0;

    while (i + 16 <= len) {
        let chunk: [16]u8 = [0; 16];
        let k: usize = 0;
        while (k < 16) {
            chunk[k] = bytes[i + k];
            k += 1;
        }
        const v: Vec16U8 = chunk;
        const is_zero = v == zero;
        const is_hdr = (v & mask) == header;
        if (@reduce(.Or, is_zero) || @reduce(.Or, is_hdr)) {
            return true;
        }
        i += 16;
    }

    return wordScanContainsNullOrUtf84ByteCharHeader(bytes[i..len]);
}

/// Active implementation entry point for CESU-8 4-byte header detection.
pub fn containsUtf84ByteCharHeader(bytes: []const u8): bool {
    return simdContainsUtf84ByteCharHeader(bytes);
}

/// Active implementation entry point for MUTF-8 NUL or 4-byte header detection.
pub fn containsNullOrUtf84ByteCharHeader(bytes: []const u8): bool {
    return simdContainsNullOrUtf84ByteCharHeader(bytes);
}

// ============================================================================
// 5. Internal Surrogate Pair & Transcoding Engine (internal.rs parity)
// ============================================================================

/// Decodes a single 3-byte CESU-8 surrogate (`0xED, second, third`) into its
/// UTF-16 code unit (`0xD800..=0xDFFF`).
fn decodeSurrogate(second: u8, third: u8): u32 {
    return 0xD000 | (((second & 0x3F) as u32) << 6) | ((third & 0x3F) as u32);
}

/// Encodes a supplementary Unicode scalar value (`0x10000..=0x10FFFF`) into
/// its standard 4-byte UTF-8 representation.
fn encodeCodePoint4(code_point: u32): [4]u8 {
    return [
        (0xF0 | ((code_point & 0x1C_0000) >> 18)) as u8,
        (0x80 | ((code_point & 0x03_F000) >> 12)) as u8,
        (0x80 | ((code_point & 0x00_0FC0) >> 6)) as u8,
        (0x80 | (code_point & 0x00_003F)) as u8,
    ];
}

/// Decodes a 6-byte CESU-8 surrogate pair (`0xED, second, third, 0xED, fifth, sixth`)
/// into its standard 4-byte UTF-8 sequence.
fn decodeSurrogatePair(second: u8, third: u8, fifth: u8, sixth: u8): [4]u8 {
    const high = decodeSurrogate(second, third);
    const low = decodeSurrogate(fifth, sixth);
    const code_point = 0x10000 + (((high - 0xD800) << 10) | (low - 0xDC00));
    return encodeCodePoint4(code_point);
}

/// Splits a supplementary Unicode scalar value (`0x10000..=0x10FFFF`) into its
/// UTF-16 `[high, low]` surrogate pair.
pub fn toSurrogatePair(code_point: u32): [2]u16 {
    const cp = code_point - 0x10000;
    const high: u16 = (((cp >> 10) as u16) | 0xD800);
    const low: u16 = (((cp & 0x03FF) as u16) | 0xDC00);
    return [high, low];
}

/// Encodes a single UTF-16 surrogate code unit (`0xD800..=0xDFFF`) into its
/// 3-byte CESU-8/MUTF-8 representation.
pub fn encodeSurrogate(surrogate: u16): [3]u8 {
    return [
        (0xE0 | ((surrogate & 0xF000) >> 12)) as u8,
        (0x80 | ((surrogate & 0x0FC0) >> 6)) as u8,
        (0x80 | (surrogate & 0x003F)) as u8,
    ];
}

/// Computes the exact decoded UTF-8 byte length for `bytes` under `options`,
/// or returns `null` if strict decoding encounters invalid input.
pub fn internalDecodedLen(bytes: []const u8, options: DecodeOptions): usize? {
    let total: usize = 0;
    let processed: usize = 0;
    const len = bytes.len;

    while (processed < len) {
        const first = bytes[processed];
        let index: usize = processed + 1;

        if (first == 0x00 && options.flavor == Flavor.Mutf8) {
            if (options.lossy) {
                total += 3;
                processed += 1;
                continue;
            }
            return null;
        }

        if (first <= 0x7F) {
            total += 1;
            processed = index;
            continue;
        }

        if (first == 0xC0 && options.flavor == Flavor.Mutf8) {
            if (index >= len || bytes[index] != 0x80) {
                if (options.lossy) {
                    total += 3;
                    processed += 1;
                    continue;
                }
                return null;
            }
            total += 1;
            processed = index + 1;
            continue;
        }

        if (first >= 0xC2 && first <= 0xDF) {
            if (index >= len || (bytes[index] & 0xC0) != 0x80) {
                if (options.lossy) {
                    total += 3;
                    processed += 1;
                    continue;
                }
                return null;
            }
            total += 2;
            processed = index + 1;
            continue;
        }

        if (first >= 0xE0 && first <= 0xEF) {
            if (index >= len) {
                if (options.lossy) {
                    total += 3;
                    processed += 1;
                    continue;
                }
                return null;
            }
            const second = bytes[index];
            index += 1;

            const is_bmp_3byte =
                (first == 0xE0 && second >= 0xA0 && second <= 0xBF)
                || (((first >= 0xE1 && first <= 0xEC) || (first >= 0xEE && first <= 0xEF))
                    && second >= 0x80 && second <= 0xBF)
                || (first == 0xED && second >= 0x80 && second <= 0x9F);

            if (is_bmp_3byte) {
                if (index >= len || (bytes[index] & 0xC0) != 0x80) {
                    if (options.lossy) {
                        total += 3;
                        processed += 1;
                        continue;
                    }
                    return null;
                }
                total += 3;
                processed = index + 1;
                continue;
            }

            if (first == 0xED && second >= 0xA0 && second <= 0xAF) {
                if (index + 4 > len) {
                    if (options.lossy) {
                        total += 3;
                        processed += 1;
                        continue;
                    }
                    return null;
                }
                const third = bytes[index];
                const fourth = bytes[index + 1];
                const fifth = bytes[index + 2];
                const sixth = bytes[index + 3];

                const packed_word: u32 = ((third as u32) << 24)
                    | ((fourth as u32) << 16)
                    | ((fifth as u32) << 8)
                    | (sixth as u32);
                const validation_mask: u32 = 0xC0FF_F0C0;
                const desired: u32 = 0x80ED_B080;

                if ((packed_word & validation_mask) != desired) {
                    if (options.lossy) {
                        total += 3;
                        processed += 1;
                        continue;
                    }
                    return null;
                }

                total += 4;
                processed = index + 4;
                continue;
            }
        }

        if (options.lossy) {
            total += 3;
            processed += 1;
            continue;
        }
        return null;
    }

    return total;
}

/// Core CESU-8 / MUTF-8 decoder writing valid UTF-8 into `out`.
///
/// Mirrors `internal::decode` in upstream `simd_cesu8`:
/// - Uses the exact 32-bit bitmask surrogate-pair validation (`0xC0FF_F0C0` / `0x80ED_B080`).
/// - In lossy mode, emits U+FFFD (`[0xEF, 0xBF, 0xBD]`) and advances `processed` by 1.
/// - Returns `DecodeResult.fail()` on invalid input (strict mode) or if `out` is too small.
pub fn internalDecodeInto(bytes: []const u8, options: DecodeOptions, out: []u8): DecodeResult {
    let w: usize = 0;
    let processed: usize = 0;
    const len = bytes.len;

    while (processed < len) {
        const first = bytes[processed];
        let index: usize = processed + 1;

        // MUTF-8 rejects literal 0x00 bytes
        if (first == 0x00 && options.flavor == Flavor.Mutf8) {
            if (options.lossy) {
                if (w + 3 > out.len) {
                    return DecodeResult.fail();
                }
                out[w] = 0xEF;
                out[w + 1] = 0xBF;
                out[w + 2] = 0xBD;
                w += 3;
                processed += 1;
                continue;
            }
            return DecodeResult.fail();
        }

        // 1-byte ASCII: 0x00..=0x7F
        if (first <= 0x7F) {
            if (w + 1 > out.len) {
                return DecodeResult.fail();
            }
            out[w] = first;
            w += 1;
            processed = index;
            continue;
        }

        // MUTF-8 overlong NUL: [0xC0, 0x80] -> 0x00
        if (first == 0xC0 && options.flavor == Flavor.Mutf8) {
            if (index >= len || bytes[index] != 0x80) {
                if (options.lossy) {
                    if (w + 3 > out.len) {
                        return DecodeResult.fail();
                    }
                    out[w] = 0xEF;
                    out[w + 1] = 0xBF;
                    out[w + 2] = 0xBD;
                    w += 3;
                    processed += 1;
                    continue;
                }
                return DecodeResult.fail();
            }
            if (w + 1 > out.len) {
                return DecodeResult.fail();
            }
            out[w] = 0x00;
            w += 1;
            processed = index + 1;
            continue;
        }

        // 2-byte sequence: 0xC2..=0xDF, 0x80..=0xBF
        if (first >= 0xC2 && first <= 0xDF) {
            if (index >= len || (bytes[index] & 0xC0) != 0x80) {
                if (options.lossy) {
                    if (w + 3 > out.len) {
                        return DecodeResult.fail();
                    }
                    out[w] = 0xEF;
                    out[w + 1] = 0xBF;
                    out[w + 2] = 0xBD;
                    w += 3;
                    processed += 1;
                    continue;
                }
                return DecodeResult.fail();
            }
            if (w + 2 > out.len) {
                return DecodeResult.fail();
            }
            out[w] = first;
            out[w + 1] = bytes[index];
            w += 2;
            processed = index + 1;
            continue;
        }

        // 3-byte BMP or 6-byte surrogate pair: 0xE0..=0xEF
        if (first >= 0xE0 && first <= 0xEF) {
            if (index >= len) {
                if (options.lossy) {
                    if (w + 3 > out.len) {
                        return DecodeResult.fail();
                    }
                    out[w] = 0xEF;
                    out[w + 1] = 0xBF;
                    out[w + 2] = 0xBD;
                    w += 3;
                    processed += 1;
                    continue;
                }
                return DecodeResult.fail();
            }
            const second = bytes[index];
            index += 1;

            const is_bmp_3byte =
                (first == 0xE0 && second >= 0xA0 && second <= 0xBF)
                || (((first >= 0xE1 && first <= 0xEC) || (first >= 0xEE && first <= 0xEF))
                    && second >= 0x80 && second <= 0xBF)
                || (first == 0xED && second >= 0x80 && second <= 0x9F);

            if (is_bmp_3byte) {
                if (index >= len || (bytes[index] & 0xC0) != 0x80) {
                    if (options.lossy) {
                        if (w + 3 > out.len) {
                            return DecodeResult.fail();
                        }
                        out[w] = 0xEF;
                        out[w + 1] = 0xBF;
                        out[w + 2] = 0xBD;
                        w += 3;
                        processed += 1;
                        continue;
                    }
                    return DecodeResult.fail();
                }
                if (w + 3 > out.len) {
                    return DecodeResult.fail();
                }
                out[w] = first;
                out[w + 1] = second;
                out[w + 2] = bytes[index];
                w += 3;
                processed = index + 1;
                continue;
            }

            // High surrogate header: 0xED, 0xA0..=0xAF
            if (first == 0xED && second >= 0xA0 && second <= 0xAF) {
                if (index + 4 > len) {
                    if (options.lossy) {
                        if (w + 3 > out.len) {
                            return DecodeResult.fail();
                        }
                        out[w] = 0xEF;
                        out[w + 1] = 0xBF;
                        out[w + 2] = 0xBD;
                        w += 3;
                        processed += 1;
                        continue;
                    }
                    return DecodeResult.fail();
                }
                const third = bytes[index];
                const fourth = bytes[index + 1];
                const fifth = bytes[index + 2];
                const sixth = bytes[index + 3];

                // Exact 32-bit bitmask check from upstream internal.rs:
                // third in 0x80..=0xBF, fourth == 0xED, fifth in 0xB0..=0xBF, sixth in 0x80..=0xBF
                const packed_word: u32 = ((third as u32) << 24)
                    | ((fourth as u32) << 16)
                    | ((fifth as u32) << 8)
                    | (sixth as u32);
                const validation_mask: u32 = 0xC0FF_F0C0;
                const desired: u32 = 0x80ED_B080;

                if ((packed_word & validation_mask) != desired) {
                    if (options.lossy) {
                        if (w + 3 > out.len) {
                            return DecodeResult.fail();
                        }
                        out[w] = 0xEF;
                        out[w + 1] = 0xBF;
                        out[w + 2] = 0xBD;
                        w += 3;
                        processed += 1;
                        continue;
                    }
                    return DecodeResult.fail();
                }

                if (w + 4 > out.len) {
                    return DecodeResult.fail();
                }
                const utf8_4 = decodeSurrogatePair(second, third, fifth, sixth);
                out[w] = utf8_4[0];
                out[w + 1] = utf8_4[1];
                out[w + 2] = utf8_4[2];
                out[w + 3] = utf8_4[3];
                w += 4;
                processed = index + 4;
                continue;
            }
        }

        // Any other byte (including 0x80..=0xBF, 0xC1, 0xF0..=0xFF, unpaired surrogates)
        if (options.lossy) {
            if (w + 3 > out.len) {
                return DecodeResult.fail();
            }
            out[w] = 0xEF;
            out[w + 1] = 0xBF;
            out[w + 2] = 0xBD;
            w += 3;
            processed += 1;
            continue;
        }
        return DecodeResult.fail();
    }

    return DecodeResult.owned(out[0..w], w);
}

/// Computes the exact encoded byte length of UTF-8 `value` in the given `flavor`.
pub fn internalEncodedLen(value: []const u8, flavor: Flavor): usize {
    let total: usize = 0;
    let i: usize = 0;
    const len = value.len;

    while (i < len) {
        const first = value[i];
        if (first <= 0x7F) {
            if (flavor == Flavor.Mutf8 && first == 0x00) {
                total += 2;
            } else {
                total += 1;
            }
            i += 1;
        } else if (first <= 0xDF) {
            total += 2;
            i += 2;
        } else if (first <= 0xEF) {
            total += 3;
            i += 3;
        } else {
            total += 6;
            i += 4;
        }
    }
    return total;
}

/// Encodes a valid UTF-8 byte slice `value` into `out` using `flavor` (CESU-8 or MUTF-8).
/// Mirrors `internal::encode_into` in upstream `simd_cesu8`.
pub fn internalEncodeInto(value: []const u8, flavor: Flavor, out: []u8): EncodeResult {
    const needed = internalEncodedLen(value, flavor);
    if (needed > out.len) {
        return EncodeResult.bufferTooSmall(needed);
    }

    let w: usize = 0;
    let i: usize = 0;
    const len = value.len;

    while (i < len) {
        const first = value[i];
        if (first <= 0x7F) {
            if (flavor == Flavor.Mutf8 && first == 0x00) {
                out[w] = 0xC0;
                out[w + 1] = 0x80;
                w += 2;
            } else {
                out[w] = first;
                w += 1;
            }
            i += 1;
        } else if (first <= 0xDF) {
            out[w] = value[i];
            out[w + 1] = value[i + 1];
            w += 2;
            i += 2;
        } else if (first <= 0xEF) {
            out[w] = value[i];
            out[w + 1] = value[i + 1];
            out[w + 2] = value[i + 2];
            w += 3;
            i += 3;
        } else {
            const second = value[i + 1];
            const third = value[i + 2];
            const fourth = value[i + 3];

            const code_point: u32 = (((first & 0x07) as u32) << 18)
                | (((second & 0x3F) as u32) << 12)
                | (((third & 0x3F) as u32) << 6)
                | ((fourth & 0x3F) as u32);

            const pair = toSurrogatePair(code_point);
            const hi = encodeSurrogate(pair[0]);
            const lo = encodeSurrogate(pair[1]);

            out[w] = hi[0];
            out[w + 1] = hi[1];
            out[w + 2] = hi[2];
            out[w + 3] = lo[0];
            out[w + 4] = lo[1];
            out[w + 5] = lo[2];
            w += 6;
            i += 4;
        }
    }

    return EncodeResult.owned(out[0..w], w);
}

// ============================================================================
// 6. Public CESU-8 API (lib.rs parity)
// ============================================================================

/// Converts a slice of CESU-8 bytes to UTF-8, replacing invalid bytes with
/// U+FFFD (``).
///
/// Unlike `decodeLossy`, this function strictly enforces CESU-8: valid 4-byte
/// UTF-8 sequences that are not valid CESU-8 are treated as invalid input and
/// replaced byte-by-byte with U+FFFD.
///
/// Fast path: if `bytes` contains no 4-byte UTF-8 headers and is valid UTF-8,
/// returns `DecodeResult.borrowed(bytes)` without touching `out`.
pub fn decodeLossyStrict(bytes: []const u8, out: []u8): DecodeResult {
    if (containsUtf84ByteCharHeader(bytes) || !isValidUtf8(bytes)) {
        return internalDecodeInto(
            bytes,
            DecodeOptions { flavor: Flavor.Cesu8, lossy: true },
            out,
        );
    }
    return DecodeResult.borrowed(bytes);
}

/// Converts a slice of CESU-8 bytes to UTF-8, replacing invalid bytes with
/// U+FFFD (``).
///
/// Fast path: if `bytes` is already valid UTF-8 (even if it contains 4-byte
/// UTF-8 sequences), returns `DecodeResult.borrowed(bytes)` immediately.
/// Use `decodeLossyStrict` if you must reject raw 4-byte UTF-8.
pub fn decodeLossy(bytes: []const u8, out: []u8): DecodeResult {
    if (isValidUtf8(bytes)) {
        return DecodeResult.borrowed(bytes);
    }
    return internalDecodeInto(
        bytes,
        DecodeOptions { flavor: Flavor.Cesu8, lossy: true },
        out,
    );
}

/// Strictly converts a slice of CESU-8 bytes to UTF-8.
///
/// - If `bytes` is valid CESU-8 and valid UTF-8, returns `DecodeResult.borrowed(bytes)`.
/// - If `bytes` is valid CESU-8 containing surrogate pairs, writes UTF-8 into
///   `out` and returns `DecodeResult.owned(...)`.
/// - If `bytes` is not valid CESU-8 (including raw 4-byte UTF-8), returns
///   `DecodeResult.fail()` with `DecodingError`.
pub fn decodeStrict(bytes: []const u8, out: []u8): DecodeResult {
    if (containsUtf84ByteCharHeader(bytes) || !isValidUtf8(bytes)) {
        return internalDecodeInto(
            bytes,
            DecodeOptions { flavor: Flavor.Cesu8, lossy: false },
            out,
        );
    }
    return DecodeResult.borrowed(bytes);
}

/// Converts a slice of CESU-8 bytes to UTF-8 (permissive on valid UTF-8).
///
/// - If `bytes` is valid UTF-8 (including 4-byte UTF-8), returns
///   `DecodeResult.borrowed(bytes)`.
/// - If `bytes` is valid CESU-8 with surrogate pairs, decodes into `out`.
/// - Otherwise returns `DecodeResult.fail()` with `DecodingError`.
pub fn decode(bytes: []const u8, out: []u8): DecodeResult {
    if (isValidUtf8(bytes)) {
        return DecodeResult.borrowed(bytes);
    }
    return internalDecodeInto(
        bytes,
        DecodeOptions { flavor: Flavor.Cesu8, lossy: false },
        out,
    );
}

/// Encodes a UTF-8 byte slice / string to CESU-8.
///
/// - If `value` needs no CESU-8 encoding (no 4-byte UTF-8 code points), returns
///   `EncodeResult.borrowed(value)` without writing to `out`.
/// - Otherwise encodes into `out` and returns `EncodeResult.owned(...)`.
pub fn encode(value: []const u8, out: []u8): EncodeResult {
    if (needsEncoded(value)) {
        return internalEncodeInto(value, Flavor.Cesu8, out);
    }
    return EncodeResult.borrowed(value);
}

/// Encodes a UTF-8 byte slice / string to CESU-8, always copying or transcoding
/// into `out`. Returns bytes written, or `0` if `out` is too small (when `value.len > 0`).
pub fn encodeInto(value: []const u8, out: []u8): EncodeResult {
    if (needsEncoded(value)) {
        return internalEncodeInto(value, Flavor.Cesu8, out);
    }
    if (value.len > out.len) {
        return EncodeResult.bufferTooSmall(value.len);
    }
    let i: usize = 0;
    while (i < value.len) {
        out[i] = value[i];
        i += 1;
    }
    return EncodeResult.owned(out[0..value.len], value.len);
}

/// Returns `true` if `value` contains any 4-byte UTF-8 code points that must
/// be re-encoded as 6-byte surrogate pairs in CESU-8.
pub fn needsEncoded(value: []const u8): bool {
    return containsUtf84ByteCharHeader(value);
}

/// Returns the exact CESU-8 encoded byte length of UTF-8 `value`.
pub fn encodedLen(value: []const u8): usize {
    if (!needsEncoded(value)) {
        return value.len;
    }
    return internalEncodedLen(value, Flavor.Cesu8);
}

/// Returns `true` if `bytes` is strictly valid CESU-8.
pub fn isValidCesu8(bytes: []const u8): bool {
    if (!containsUtf84ByteCharHeader(bytes) && isValidUtf8(bytes)) {
        return true;
    }
    const len_opt = internalDecodedLen(
        bytes,
        DecodeOptions { flavor: Flavor.Cesu8, lossy: false },
    );
    return len_opt != null;
}

// ============================================================================
// 7. Public Java Modified UTF-8 (MUTF-8) API (mutf8.rs parity)
// ============================================================================

/// Strictly converts a slice of MUTF-8 bytes to UTF-8, replacing invalid
/// bytes (including raw `0x00` and raw 4-byte UTF-8) with U+FFFD (``).
pub fn mutf8DecodeLossyStrict(bytes: []const u8, out: []u8): DecodeResult {
    if (containsNullOrUtf84ByteCharHeader(bytes) || !isValidUtf8(bytes)) {
        return internalDecodeInto(
            bytes,
            DecodeOptions { flavor: Flavor.Mutf8, lossy: true },
            out,
        );
    }
    return DecodeResult.borrowed(bytes);
}

/// Converts a slice of MUTF-8 bytes to UTF-8, replacing invalid bytes with
/// U+FFFD (``). Fast-paths valid UTF-8 as `Borrowed`.
pub fn mutf8DecodeLossy(bytes: []const u8, out: []u8): DecodeResult {
    if (isValidUtf8(bytes)) {
        return DecodeResult.borrowed(bytes);
    }
    return internalDecodeInto(
        bytes,
        DecodeOptions { flavor: Flavor.Mutf8, lossy: true },
        out,
    );
}

/// Strictly converts a slice of MUTF-8 bytes to UTF-8.
/// Rejects raw `0x00` bytes and raw 4-byte UTF-8 sequences with `DecodingError`.
pub fn mutf8DecodeStrict(bytes: []const u8, out: []u8): DecodeResult {
    if (containsNullOrUtf84ByteCharHeader(bytes) || !isValidUtf8(bytes)) {
        return internalDecodeInto(
            bytes,
            DecodeOptions { flavor: Flavor.Mutf8, lossy: false },
            out,
        );
    }
    return DecodeResult.borrowed(bytes);
}

/// Converts a slice of MUTF-8 bytes to UTF-8 (permissive on valid UTF-8).
pub fn mutf8Decode(bytes: []const u8, out: []u8): DecodeResult {
    if (isValidUtf8(bytes)) {
        return DecodeResult.borrowed(bytes);
    }
    return internalDecodeInto(
        bytes,
        DecodeOptions { flavor: Flavor.Mutf8, lossy: false },
        out,
    );
}

/// Encodes a UTF-8 byte slice / string to Java Modified UTF-8 (MUTF-8).
///
/// - `0x00` is encoded as `[0xC0, 0x80]`.
/// - 4-byte UTF-8 characters are encoded as 6-byte surrogate pairs.
/// - If neither is present, returns `EncodeResult.borrowed(value)` zero-copy.
pub fn mutf8Encode(value: []const u8, out: []u8): EncodeResult {
    if (mutf8NeedsEncoded(value)) {
        return internalEncodeInto(value, Flavor.Mutf8, out);
    }
    return EncodeResult.borrowed(value);
}

/// Encodes a UTF-8 byte slice / string to MUTF-8, always writing into `out`.
pub fn mutf8EncodeInto(value: []const u8, out: []u8): EncodeResult {
    if (mutf8NeedsEncoded(value)) {
        return internalEncodeInto(value, Flavor.Mutf8, out);
    }
    if (value.len > out.len) {
        return EncodeResult.bufferTooSmall(value.len);
    }
    let i: usize = 0;
    while (i < value.len) {
        out[i] = value[i];
        i += 1;
    }
    return EncodeResult.owned(out[0..value.len], value.len);
}

/// Returns `true` if `value` contains any NUL byte (`0x00`) or 4-byte UTF-8
/// code point that must be re-encoded for MUTF-8.
pub fn mutf8NeedsEncoded(value: []const u8): bool {
    return containsNullOrUtf84ByteCharHeader(value);
}

/// Returns the exact MUTF-8 encoded byte length of UTF-8 `value`.
pub fn mutf8EncodedLen(value: []const u8): usize {
    if (!mutf8NeedsEncoded(value)) {
        return value.len;
    }
    return internalEncodedLen(value, Flavor.Mutf8);
}

/// Returns `true` if `bytes` is strictly valid Java Modified UTF-8.
pub fn isValidMutf8(bytes: []const u8): bool {
    if (!containsNullOrUtf84ByteCharHeader(bytes) && isValidUtf8(bytes)) {
        return true;
    }
    const len_opt = internalDecodedLen(
        bytes,
        DecodeOptions { flavor: Flavor.Mutf8, lossy: false },
    );
    return len_opt != null;
}

/// Namespaced struct wrapper for the `mutf8` module (mirrors `simd_cesu8::mutf8::*`).
pub struct Mutf8 {
    pub _marker: u8 = 0;

    /// Strictly decodes MUTF-8 lossily (`mutf8::decode_lossy_strict`).
    pub static fn decodeLossyStrict(bytes: []const u8, out: []u8): DecodeResult {
        return mutf8DecodeLossyStrict(bytes, out);
    }

    /// Decodes MUTF-8 lossily (`mutf8::decode_lossy`).
    pub static fn decodeLossy(bytes: []const u8, out: []u8): DecodeResult {
        return mutf8DecodeLossy(bytes, out);
    }

    /// Strictly decodes MUTF-8 (`mutf8::decode_strict`).
    pub static fn decodeStrict(bytes: []const u8, out: []u8): DecodeResult {
        return mutf8DecodeStrict(bytes, out);
    }

    /// Decodes MUTF-8 (`mutf8::decode`).
    pub static fn decode(bytes: []const u8, out: []u8): DecodeResult {
        return mutf8Decode(bytes, out);
    }

    /// Encodes UTF-8 to MUTF-8 (`mutf8::encode`).
    pub static fn encode(value: []const u8, out: []u8): EncodeResult {
        return mutf8Encode(value, out);
    }

    /// Encodes UTF-8 to MUTF-8 into `out` (`mutf8::encode_into`).
    pub static fn encodeInto(value: []const u8, out: []u8): EncodeResult {
        return mutf8EncodeInto(value, out);
    }

    /// Returns whether `value` needs MUTF-8 encoding (`mutf8::needs_encoded`).
    pub static fn needsEncoded(value: []const u8): bool {
        return mutf8NeedsEncoded(value);
    }

    /// Returns the exact MUTF-8 encoded length of `value`.
    pub static fn encodedLen(value: []const u8): usize {
        return mutf8EncodedLen(value);
    }

    /// Returns `true` if `bytes` is strictly valid MUTF-8.
    pub static fn isValid(bytes: []const u8): bool {
        return isValidMutf8(bytes);
    }

    /// Computes the exact decoded UTF-8 byte length for strict MUTF-8 `bytes`,
    /// or `null` if invalid.
    pub static fn decodedLen(bytes: []const u8): usize? {
        return internalDecodedLen(bytes, DecodeOptions { flavor: Flavor.Mutf8, lossy: false });
    }

    /// Computes the exact decoded UTF-8 byte length for lossy MUTF-8 `bytes`.
    pub static fn decodedLenLossy(bytes: []const u8): usize {
        return internalDecodedLen(bytes, DecodeOptions { flavor: Flavor.Mutf8, lossy: true }) ?? 0;
    }
}

/// Computes the exact decoded UTF-8 byte length for strict CESU-8 `bytes`,
/// or `null` if invalid.
pub fn decodedLen(bytes: []const u8): usize? {
    if (!containsUtf84ByteCharHeader(bytes) && isValidUtf8(bytes)) {
        return bytes.len;
    }
    return internalDecodedLen(bytes, DecodeOptions { flavor: Flavor.Cesu8, lossy: false });
}

/// Computes the exact decoded UTF-8 byte length for lossy CESU-8 `bytes`.
pub fn decodedLenLossy(bytes: []const u8): usize {
    if (!containsUtf84ByteCharHeader(bytes) && isValidUtf8(bytes)) {
        return bytes.len;
    }
    return internalDecodedLen(bytes, DecodeOptions { flavor: Flavor.Cesu8, lossy: true }) ?? 0;
}

/// Namespaced struct wrapper for the root CESU-8 module (`simd_cesu8::*`).
pub struct Cesu8 {
    pub _marker: u8 = 0;

    /// Strictly decodes CESU-8 lossily (`simd_cesu8::decode_lossy_strict`).
    pub static fn decodeLossyStrict(bytes: []const u8, out: []u8): DecodeResult {
        if (containsUtf84ByteCharHeader(bytes) || !isValidUtf8(bytes)) {
            return internalDecodeInto(bytes, DecodeOptions { flavor: Flavor.Cesu8, lossy: true }, out);
        }
        return DecodeResult.borrowed(bytes);
    }

    /// Decodes CESU-8 lossily (`simd_cesu8::decode_lossy`).
    pub static fn decodeLossy(bytes: []const u8, out: []u8): DecodeResult {
        if (isValidUtf8(bytes)) {
            return DecodeResult.borrowed(bytes);
        }
        return internalDecodeInto(bytes, DecodeOptions { flavor: Flavor.Cesu8, lossy: true }, out);
    }

    /// Strictly decodes CESU-8 (`simd_cesu8::decode_strict`).
    pub static fn decodeStrict(bytes: []const u8, out: []u8): DecodeResult {
        if (containsUtf84ByteCharHeader(bytes) || !isValidUtf8(bytes)) {
            return internalDecodeInto(bytes, DecodeOptions { flavor: Flavor.Cesu8, lossy: false }, out);
        }
        return DecodeResult.borrowed(bytes);
    }

    /// Decodes CESU-8 (`simd_cesu8::decode`).
    pub static fn decode(bytes: []const u8, out: []u8): DecodeResult {
        if (isValidUtf8(bytes)) {
            return DecodeResult.borrowed(bytes);
        }
        return internalDecodeInto(bytes, DecodeOptions { flavor: Flavor.Cesu8, lossy: false }, out);
    }

    /// Encodes UTF-8 to CESU-8 (`simd_cesu8::encode`).
    pub static fn encode(value: []const u8, out: []u8): EncodeResult {
        if (containsUtf84ByteCharHeader(value)) {
            return internalEncodeInto(value, Flavor.Cesu8, out);
        }
        return EncodeResult.borrowed(value);
    }

    /// Encodes UTF-8 to CESU-8 into `out` (`simd_cesu8::encode_into`).
    pub static fn encodeInto(value: []const u8, out: []u8): EncodeResult {
        if (containsUtf84ByteCharHeader(value)) {
            return internalEncodeInto(value, Flavor.Cesu8, out);
        }
        if (value.len > out.len) {
            return EncodeResult.bufferTooSmall(value.len);
        }
        let i: usize = 0;
        while (i < value.len) {
            out[i] = value[i];
            i += 1;
        }
        return EncodeResult.owned(out[0..value.len], value.len);
    }

    /// Returns whether `value` needs CESU-8 encoding (`simd_cesu8::needs_encoded`).
    pub static fn needsEncoded(value: []const u8): bool {
        return containsUtf84ByteCharHeader(value);
    }

    /// Returns the exact CESU-8 encoded length of `value`.
    pub static fn encodedLen(value: []const u8): usize {
        return internalEncodedLen(value, Flavor.Cesu8);
    }

    /// Returns `true` if `bytes` is strictly valid CESU-8.
    pub static fn isValid(bytes: []const u8): bool {
        return isValidCesu8(bytes);
    }

    /// Computes the exact decoded UTF-8 byte length for strict CESU-8 `bytes`.
    pub static fn decodedLen(bytes: []const u8): usize? {
        if (!containsUtf84ByteCharHeader(bytes) && isValidUtf8(bytes)) {
            return bytes.len;
        }
        return internalDecodedLen(bytes, DecodeOptions { flavor: Flavor.Cesu8, lossy: false });
    }

    /// Computes the exact decoded UTF-8 byte length for lossy CESU-8 `bytes`.
    pub static fn decodedLenLossy(bytes: []const u8): usize {
        if (!containsUtf84ByteCharHeader(bytes) && isValidUtf8(bytes)) {
            return bytes.len;
        }
        return internalDecodedLen(bytes, DecodeOptions { flavor: Flavor.Cesu8, lossy: true }) ?? 0;
    }
}
