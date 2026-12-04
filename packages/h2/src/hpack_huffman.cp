// Source: crates.io/h2 (https://github.com/hyperium/h2)
// RFC 7541 Section 5.2 HPACK Huffman encoder and fast/slow trie decoder.
// Migrated 1:1 from `h2::hpack::huffman::{encode, decode, mod}`.

import {
    DECODE_TABLE,
    ENCODE_CODES,
    ENCODE_CODE_LENGTHS,
    HUFFMAN_BRANCH_FLAG,
    HUFFMAN_TABLE_INDEX_MASK,
    HUFFMAN_TABLE_WIDTH,
} from "./hpack_huffman_table.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Number of bits consumed per fast-path lookup (`12` bits -> 4,096 entries).
pub const HUFFMAN_FAST_BITS: usize = 12;
/// Maximum bit length of any RFC 7541 Huffman code (`30` bits).
pub const HUFFMAN_MAX_CODE_BITS: usize = 30;
/// Minimum bit length of any RFC 7541 Huffman code (`5` bits).
pub const HUFFMAN_MIN_CODE_BITS: usize = 5;

/// Error codes returned during HPACK Huffman decoding.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HuffmanDecodeError {
    /// No error.
    None,
    /// Invalid Huffman code or EOS symbol encountered in stream.
    InvalidHuffmanCode,
    /// Trailing padding was longer than 7 bits or did not consist exclusively of `1` bits.
    InvalidPadding,
    /// Output destination buffer was too small to hold the decoded octets.
    OutputBufferTooSmall,
}

/// Result of a Huffman decode operation into a caller-provided buffer.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HuffmanDecodeResult {
    /// Number of decoded bytes written into `dst`.
    pub written: usize = 0;
    /// True if decoding succeeded cleanly.
    pub ok: bool = false;
    /// Error reason when `ok` is false.
    pub err: HuffmanDecodeError = HuffmanDecodeError.None;
}

/// Result of a Huffman encode operation into a caller-provided buffer.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HuffmanEncodeResult {
    /// Number of encoded bytes written into `dst`.
    pub written: usize = 0;
    /// True if encoding fit within `dst`.
    pub ok: bool = false;
}

/// Computes the exact Huffman-encoded byte length of `src` (including EOS padding to octet boundary).
pub fn huffmanEncodedLen(src: []const u8): usize {
    let total_bits: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        total_bits += ENCODE_CODE_LENGTHS[src[i] as usize] as usize;
        i += 1;
    }
    return (total_bits + 7) / 8;
}

/// Returns the worst-case decoded byte length for `encoded_len` Huffman bytes (`encoded_len * 8 / 5 + 1`).
pub fn huffmanMaxDecodedLen(encoded_len: usize): usize {
    return (encoded_len * 8) / 5 + 1;
}

/// Encodes `src` using the RFC 7541 Appendix B static Huffman code into `dst`.
///
/// Follows upstream `h2::hpack::huffman::encode`: accumulates up to 64 bits, flushes 32-bit
/// big-endian words whenever `bits_len >= 32`, and pads the final partial octet with all-ones (EOS prefix).
pub fn huffmanEncode(src: []const u8, dst: []u8): HuffmanEncodeResult {
    let bits: u64 = 0;
    let bits_len: usize = 0;
    let out_pos: usize = 0;

    let i: usize = 0;
    while (i < src.len) {
        const b = src[i] as usize;
        const nbits = ENCODE_CODE_LENGTHS[b] as usize;
        const code = ENCODE_CODES[b] as u64;

        bits = (bits << (nbits as u6)) | code;
        bits_len += nbits;

        if (bits_len >= 32) {
            if (out_pos + 4 > dst.len) {
                return HuffmanEncodeResult{ written: out_pos, ok: false };
            }
            const remaining = bits_len - 32;
            const word = (bits >> (remaining as u6)) as u32;
            dst[out_pos + 0] = ((word >> 24) & 0xFF) as u8;
            dst[out_pos + 1] = ((word >> 16) & 0xFF) as u8;
            dst[out_pos + 2] = ((word >> 8) & 0xFF) as u8;
            dst[out_pos + 3] = (word & 0xFF) as u8;
            out_pos += 4;

            bits_len = remaining;
            if (remaining == 0) {
                bits = 0;
            } else {
                const mask: u64 = ((1 as u64) << (remaining as u6)) - 1;
                bits = bits & mask;
            }
        }
        i += 1;
    }

    if (bits_len != 0) {
        let padding = 8 - (bits_len % 8);
        if (padding == 8) {
            padding = 0;
        }
        if (padding > 0) {
            const pad_mask: u64 = ((1 as u64) << (padding as u6)) - 1;
            bits = (bits << (padding as u6)) | pad_mask;
            bits_len += padding;
        }
        while (bits_len != 0) {
            if (out_pos >= dst.len) {
                return HuffmanEncodeResult{ written: out_pos, ok: false };
            }
            bits_len -= 8;
            dst[out_pos] = ((bits >> (bits_len as u6)) & 0xFF) as u8;
            out_pos += 1;
        }
    }

    return HuffmanEncodeResult{ written: out_pos, ok: true };
}

/// Bit-accumulator state used by the RFC 7541 Huffman trie decoder.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct HuffmanBitReader {
    /// Left-aligned 64-bit accumulator holding upcoming input bits.
    pub acc: u64 = 0;
    /// Number of valid bits currently residing in the top of `acc` (`0..=64`).
    pub bits: usize = 0;
    /// Next unread byte index in the input buffer.
    pub pos: usize = 0;

    /// Creates a fresh empty bit reader.
    pub static fn new(): HuffmanBitReader {
        return HuffmanBitReader{ acc: 0, bits: 0, pos: 0 };
    }

    /// Refills `acc` from `src` up to 56–63 bits.
    pub fn refill(*_, src: []const u8) {
        if (_.pos + 8 <= src.len && _.bits <= 56) {
            const w0 = (src[_.pos + 0] as u64) << 56;
            const w1 = (src[_.pos + 1] as u64) << 48;
            const w2 = (src[_.pos + 2] as u64) << 40;
            const w3 = (src[_.pos + 3] as u64) << 32;
            const w4 = (src[_.pos + 4] as u64) << 24;
            const w5 = (src[_.pos + 5] as u64) << 16;
            const w6 = (src[_.pos + 6] as u64) << 8;
            const w7 = src[_.pos + 7] as u64;
            const word = w0 | w1 | w2 | w3 | w4 | w5 | w6 | w7;
            _.acc = _.acc | (word >> (_.bits as u6));
            _.pos += (63 - _.bits) >> 3;
            _.bits = _.bits | 56;
        } else {
            while (_.bits <= 56 && _.pos < src.len) {
                _.acc = _.acc | ((src[_.pos] as u64) << ((56 - _.bits) as u6));
                _.pos += 1;
                _.bits += 8;
            }
        }
    }

    /// Consumes `n` bits from the top of `acc` (`1 <= n <= 63`).
    pub fn consume(*_, n: usize) {
        if (n >= 64) {
            _.acc = 0;
            _.bits = 0;
            return;
        }
        _.acc = _.acc << (n as u6);
        _.bits -= n;
    }

    /// Returns the top 8 bits of `acc`.
    pub fn peekByte(): u8 {
        return ((_.acc >> 56) & 0xFF) as u8;
    }

    /// Returns true if all remaining bits in `acc` are `1` (valid EOS padding).
    pub fn isRemainingAllOnes(): bool {
        if (_.bits == 0) {
            return true;
        }
        if (_.bits > 7) {
            return false;
        }
        const shift = (64 - _.bits) as u6;
        const expected = ((1 as u64) << (_.bits as u6)) - 1;
        return (_.acc >> shift) == expected;
    }
}

/// Decodes a single Huffman symbol of any length (`5..=30` bits) by walking `DECODE_TABLE`.
pub fn decodeCodeSlow(reader: *HuffmanBitReader, dst: []u8, out_pos: usize): HuffmanDecodeResult {
    let table: usize = 0;
    while (true) {
        const idx = table * HUFFMAN_TABLE_WIDTH + (reader.peekByte() as usize);
        const entry = DECODE_TABLE[idx];
        if ((entry & HUFFMAN_BRANCH_FLAG) == 0) {
            const used = (entry >> 8) as usize;
            if (used > reader.bits) {
                return HuffmanDecodeResult{
                    written: out_pos,
                    ok: false,
                    err: HuffmanDecodeError.InvalidHuffmanCode,
                };
            }
            if (out_pos >= dst.len) {
                return HuffmanDecodeResult{
                    written: out_pos,
                    ok: false,
                    err: HuffmanDecodeError.OutputBufferTooSmall,
                };
            }
            dst[out_pos] = (entry & 0xFF) as u8;
            reader.consume(used);
            return HuffmanDecodeResult{
                written: out_pos + 1,
                ok: true,
                err: HuffmanDecodeError.None,
            };
        }
        if (reader.bits < 8) {
            return HuffmanDecodeResult{
                written: out_pos,
                ok: false,
                err: HuffmanDecodeError.InvalidHuffmanCode,
            };
        }
        table = ((entry & HUFFMAN_TABLE_INDEX_MASK) >> 8) as usize;
        if (table == 0) {
            return HuffmanDecodeResult{
                written: out_pos,
                ok: false,
                err: HuffmanDecodeError.InvalidHuffmanCode,
            };
        }
        reader.consume(8);
    }
}

/// Decodes an RFC 7541 Section 5.2 Huffman-encoded byte slice `src` into `dst`.
///
/// Validates:
/// - No EOS symbol (`256`) appears anywhere in the encoded stream.
/// - Trailing padding is strictly `<= 7` bits and consists solely of `1` bits.
/// - No overlong padding (>= 8 bits of 1s) is accepted.
pub fn huffmanDecode(src: []const u8, dst: []u8): HuffmanDecodeResult {
    let reader = HuffmanBitReader.new();
    let out_pos: usize = 0;

    while (reader.pos < src.len || reader.bits >= HUFFMAN_MIN_CODE_BITS) {
        if (reader.bits < HUFFMAN_MAX_CODE_BITS && reader.pos < src.len) {
            reader.refill(src);
        }

        // If at end of input and remaining bits are <= 7, check EOS padding.
        if (reader.pos >= src.len && reader.bits <= 7) {
            if (reader.bits == 0) {
                break;
            }
            if (reader.isRemainingAllOnes()) {
                return HuffmanDecodeResult{
                    written: out_pos,
                    ok: true,
                    err: HuffmanDecodeError.None,
                };
            }
            // Could still be a valid 5/6/7-bit code (e.g. '0' = 00000); try decoding one symbol.
            const top_entry = DECODE_TABLE[reader.peekByte() as usize];
            if ((top_entry & HUFFMAN_BRANCH_FLAG) == 0) {
                const used = (top_entry >> 8) as usize;
                if (used <= reader.bits) {
                    if (out_pos >= dst.len) {
                        return HuffmanDecodeResult{
                            written: out_pos,
                            ok: false,
                            err: HuffmanDecodeError.OutputBufferTooSmall,
                        };
                    }
                    dst[out_pos] = (top_entry & 0xFF) as u8;
                    out_pos += 1;
                    reader.consume(used);
                    continue;
                }
            }
            return HuffmanDecodeResult{
                written: out_pos,
                ok: false,
                err: HuffmanDecodeError.InvalidPadding,
            };
        }

        // Fast 1-byte leaf lookup for codes <= 8 bits (covers all lowercase ASCII, digits, and common punctuation).
        const fast_entry = DECODE_TABLE[reader.peekByte() as usize];
        if ((fast_entry & HUFFMAN_BRANCH_FLAG) == 0) {
            const used = (fast_entry >> 8) as usize;
            if (used <= reader.bits) {
                if (out_pos >= dst.len) {
                    return HuffmanDecodeResult{
                        written: out_pos,
                        ok: false,
                        err: HuffmanDecodeError.OutputBufferTooSmall,
                    };
                }
                dst[out_pos] = (fast_entry & 0xFF) as u8;
                out_pos += 1;
                reader.consume(used);
                continue;
            }
            // Fewer bits left than code width: must be EOS padding.
            if (reader.isRemainingAllOnes()) {
                return HuffmanDecodeResult{
                    written: out_pos,
                    ok: true,
                    err: HuffmanDecodeError.None,
                };
            }
            return HuffmanDecodeResult{
                written: out_pos,
                ok: false,
                err: HuffmanDecodeError.InvalidPadding,
            };
        }

        // Multi-byte code (> 8 bits): ensure buffer refilled before slow trie walk.
        if (reader.bits < HUFFMAN_MAX_CODE_BITS && reader.pos < src.len) {
            reader.refill(src);
        }
        const step = decodeCodeSlow(&reader, dst, out_pos);
        if (!step.ok) {
            return step;
        }
        out_pos = step.written;
    }

    if (!reader.isRemainingAllOnes()) {
        return HuffmanDecodeResult{
            written: out_pos,
            ok: false,
            err: HuffmanDecodeError.InvalidPadding,
        };
    }

    return HuffmanDecodeResult{
        written: out_pos,
        ok: true,
        err: HuffmanDecodeError.None,
    };
}

/// Validates whether `src` is a well-formed RFC 7541 Huffman-encoded string without retaining output.
pub fn huffmanValidate(src: []const u8): bool {
    let scratch: [4096]u8 = [0; 4096];
    let reader = HuffmanBitReader.new();
    let out_pos: usize = 0;

    while (reader.pos < src.len || reader.bits >= HUFFMAN_MIN_CODE_BITS) {
        if (reader.bits < HUFFMAN_MAX_CODE_BITS && reader.pos < src.len) {
            reader.refill(src);
        }
        if (reader.pos >= src.len && reader.bits <= 7) {
            if (reader.isRemainingAllOnes()) {
                return true;
            }
            const top_entry = DECODE_TABLE[reader.peekByte() as usize];
            if ((top_entry & HUFFMAN_BRANCH_FLAG) == 0) {
                const used = (top_entry >> 8) as usize;
                if (used <= reader.bits) {
                    reader.consume(used);
                    continue;
                }
            }
            return false;
        }
        const step = decodeCodeSlow(&reader, scratch[0..4096], 0);
        if (!step.ok) {
            return false;
        }
        out_pos += 1;
    }
    return reader.isRemainingAllOnes();
}

/// Trait representing a Huffman codec backend.
pub trait HuffmanCodec {
    /// Returns the encoded byte length of `src`.
    fn encodedSize(src: []const u8): usize;
    /// Encodes `src` into `dst`.
    fn encodeBytes(src: []const u8, dst: []u8): HuffmanEncodeResult;
    /// Decodes `src` into `dst`.
    fn decodeBytes(src: []const u8, dst: []u8): HuffmanDecodeResult;
}

/// Stateless RFC 7541 Huffman codec implementing [`HuffmanCodec`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StaticHuffmanCodec {
    /// Marker field.
    pub rfc7541: bool = true;
}

impl HuffmanCodec for StaticHuffmanCodec {
    fn encodedSize(src: []const u8): usize {
        return huffmanEncodedLen(src);
    }

    fn encodeBytes(src: []const u8, dst: []u8): HuffmanEncodeResult {
        return huffmanEncode(src, dst);
    }

    fn decodeBytes(src: []const u8, dst: []u8): HuffmanDecodeResult {
        return huffmanDecode(src, dst);
    }
}
