// Source: crates.io/h2 (https://github.com/hyperium/h2)
// 12-bit fast-path HPACK Huffman decoder (`FAST_DECODE_TABLE`), RFC 7541 Appendix C
// conformance test vectors, and streaming HPACK `EncodeState` encoder.
// Mirrors `h2::hpack::huffman::decode::build_fast_table`, `h2::hpack::encoder`, and `h2::hpack::test::fixture`.

import {
    DECODE_TABLE,
    ENCODE_CODES,
    ENCODE_CODE_LENGTHS,
    HUFFMAN_BRANCH_FLAG,
} from "./hpack_huffman_table.cp";
import {
    HUFFMAN_FAST_BITS,
    HUFFMAN_MAX_CODE_BITS,
    HUFFMAN_MIN_CODE_BITS,
    HuffmanBitReader,
    HuffmanDecodeError,
    HuffmanDecodeResult,
    decodeCodeSlow,
    huffmanEncode,
} from "./hpack_huffman.cp";
import {
    Header,
    HeaderMap,
    hpackEqBytes,
} from "./hpack_header.cp";
import {
    Decoder,
    decoderDecodeBlock,
    decoderNew,
} from "./hpack_decoder.cp";
import {
    Encoder,
    encoderEncodeHeader,
    encoderFlushSizeUpdates,
    encoderNew,
} from "./hpack_encoder.cp";
import {
    decodeHexWire,
} from "./hpack_fixtures.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Size of the 12-bit fast Huffman lookup table (`1 << 12 = 4096` entries).
pub const FAST_DECODE_TABLE_LEN: usize = 4096;

/// 12-bit fast-path Huffman decoder mirroring `h2::hpack::huffman::decode::FAST_DECODE_TABLE`.
///
/// Each `u32` entry encodes:
/// - `bits 0..8`: first decoded byte
/// - `bits 8..16`: second decoded byte (if `count == 2`)
/// - `bits 16..24`: symbol count (`0` = slow path, `1` = single symbol, `2` = two symbols)
/// - `bits 24..32`: total bits consumed (`5..=12`)
@[Copy, Clone, Debug]
pub struct FastHuffmanDecoder {
    /// 4,096-entry 12-bit direct-mapped decode table.
    pub table: [4096]u32;
    /// True once `buildTable()` has populated `table`.
    pub initialized: bool = false;

    /// Builds and initializes a [`FastHuffmanDecoder`] from RFC 7541 `ENCODE_CODES` / `ENCODE_CODE_LENGTHS`.
    pub static fn build(): FastHuffmanDecoder {
        let tbl: [4096]u32 = [0; 4096];

        // Pass 1: fill every 12-bit prefix starting with one complete code (len <= 12).
        let a: usize = 0;
        while (a < 256) {
            const len1 = ENCODE_CODE_LENGTHS[a] as usize;
            const code1 = ENCODE_CODES[a] as usize;
            if (len1 <= HUFFMAN_FAST_BITS) {
                const rem = HUFFMAN_FAST_BITS - len1;
                const base = code1 << (rem as u6);
                const single: u32 = ((1 as u32) << 16) | ((len1 as u32) << 24) | (a as u32);
                const span: usize = (1 as usize) << (rem as u6);
                let i: usize = 0;
                while (i < span) {
                    tbl[base + i] = single;
                    i += 1;
                }
            }
            a += 1;
        }

        // Pass 2: overwrite entries where a second complete code also fits within 12 bits.
        let a2: usize = 0;
        while (a2 < 256) {
            const len1 = ENCODE_CODE_LENGTHS[a2] as usize;
            const code1 = ENCODE_CODES[a2] as usize;
            if (len1 + HUFFMAN_MIN_CODE_BITS <= HUFFMAN_FAST_BITS) {
                const rem = HUFFMAN_FAST_BITS - len1;
                let b: usize = 0;
                while (b < 256) {
                    const len2 = ENCODE_CODE_LENGTHS[b] as usize;
                    const code2 = ENCODE_CODES[b] as usize;
                    if (len2 <= rem) {
                        const rem2 = rem - len2;
                        const base = (code1 << (rem as u6)) | (code2 << (rem2 as u6));
                        const pair: u32 = ((2 as u32) << 16)
                            | (((len1 + len2) as u32) << 24)
                            | ((b as u32) << 8)
                            | (a2 as u32);
                        const span2: usize = (1 as usize) << (rem2 as u6);
                        let k2: usize = 0;
                        while (k2 < span2) {
                            tbl[base + k2] = pair;
                            k2 += 1;
                        }
                    }
                    b += 1;
                }
            }
            a2 += 1;
        }

        return FastHuffmanDecoder{
            table: tbl,
            initialized: true,
        };
    }

    /// Decodes a Huffman-encoded slice `src` into `dst` using the 12-bit fast path (2 symbols/lookup).
    pub fn decode(src: []const u8, dst: []u8): HuffmanDecodeResult {
        let reader = HuffmanBitReader.new();
        let out_pos: usize = 0;

        while (reader.pos < src.len || reader.bits >= HUFFMAN_MIN_CODE_BITS) {
            if (reader.bits < HUFFMAN_MAX_CODE_BITS && reader.pos < src.len) {
                reader.refill(src);
            }

            // Fast path: 12+ bits in accumulator -> decode 1 or 2 symbols in a single table lookup.
            while (reader.bits >= HUFFMAN_FAST_BITS) {
                const idx = ((reader.acc >> 52) & 0xFFF) as usize;
                const entry = _.table[idx];
                const sym_count = ((entry >> 16) & 0xFF) as usize;
                if (sym_count == 0) {
                    // Code longer than 12 bits: ensure 30+ bits before slow trie walk.
                    if (reader.bits < HUFFMAN_MAX_CODE_BITS && reader.pos < src.len) {
                        reader.refill(src);
                    }
                    const step = decodeCodeSlow(&reader, dst, out_pos);
                    if (!step.ok) {
                        return step;
                    }
                    out_pos = step.written;
                    continue;
                }
                const used = ((entry >> 24) & 0xFF) as usize;
                if (out_pos + sym_count > dst.len) {
                    return HuffmanDecodeResult{
                        written: out_pos,
                        ok: false,
                        err: HuffmanDecodeError.OutputBufferTooSmall,
                    };
                }
                dst[out_pos] = (entry & 0xFF) as u8;
                if (sym_count == 2) {
                    dst[out_pos + 1] = ((entry >> 8) & 0xFF) as u8;
                }
                out_pos += sym_count;
                reader.consume(used);
            }

            // Tail (< 12 bits remaining and no more input bytes).
            if (reader.pos >= src.len) {
                while (reader.bits >= HUFFMAN_MIN_CODE_BITS) {
                    if (reader.bits <= 7 && reader.isRemainingAllOnes()) {
                        return HuffmanDecodeResult{
                            written: out_pos,
                            ok: true,
                            err: HuffmanDecodeError.None,
                        };
                    }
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
                    const step = decodeCodeSlow(&reader, dst, out_pos);
                    if (!step.ok) {
                        return step;
                    }
                    out_pos = step.written;
                }
                break;
            }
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
}

/// Incremental streaming HPACK header encoder state (`h2::hpack::encoder::EncodeState`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum StreamEncodePhase {
    /// Emitting pending dynamic table size updates.
    SizeUpdates,
    /// Emitting headers one by one.
    Headers,
    /// Finished encoding all headers in the block.
    Done,
}

/// Streaming HPACK block encoder capable of chunking across fixed-size frame buffers.
@[Copy, Clone, Debug]
pub struct StreamingHpackEncoder {
    /// Current encoding phase.
    pub phase: StreamEncodePhase = StreamEncodePhase.SizeUpdates;
    /// Index of the next header in `headers` to encode.
    pub next_header_idx: usize = 0;
    /// Total wire bytes produced across all chunks.
    pub total_bytes_written: usize = 0;

    /// Starts a new streaming encode session.
    pub static fn begin(): StreamingHpackEncoder {
        return StreamingHpackEncoder{
            phase: StreamEncodePhase.SizeUpdates,
            next_header_idx: 0,
            total_bytes_written: 0,
        };
    }

    /// Returns true once all headers have been encoded.
    pub fn isDone(): bool {
        match (_.phase) {
            StreamEncodePhase.Done => return true;
            else => return false;
        }
    }

    /// Encodes as many headers from `headers` as fit into `dst`, returning bytes written.
    pub fn encodeChunk(*_, enc: *Encoder, headers: HeaderMap, dst: []u8): usize {
        let pos: usize = 0;
        match (_.phase) {
            StreamEncodePhase.SizeUpdates => {
                const sw = encoderFlushSizeUpdates(enc, dst, pos);
                pos += sw;
                _.total_bytes_written += sw;
                _.phase = StreamEncodePhase.Headers;
            }
            StreamEncodePhase.Done => return 0;
            StreamEncodePhase.Headers => {}
        }

        while (_.next_header_idx < headers.count) {
            const w = encoderEncodeHeader(enc, headers.entries[_.next_header_idx], dst, pos);
            if (w == 0) {
                break;
            }
            pos += w;
            _.total_bytes_written += w;
            _.next_header_idx += 1;
        }

        if (_.next_header_idx >= headers.count) {
            _.phase = StreamEncodePhase.Done;
        }
        return pos;
    }
}

/// RFC 7541 Appendix C.3.1: First Request Without Huffman Coding.
pub const RFC7541_C3_1_HEX: string = "828684410f7777772e6578616d706c652e636f6d";
/// RFC 7541 Appendix C.3.2: Second Request Without Huffman Coding.
pub const RFC7541_C3_2_HEX: string = "828684be58086e6f2d6361636865";
/// RFC 7541 Appendix C.3.3: Third Request Without Huffman Coding.
pub const RFC7541_C3_3_HEX: string = "828785bf400a637573746f6d2d6b65790c637573746f6d2d76616c7565";

/// RFC 7541 Appendix C.4.1: First Request With Huffman Coding.
pub const RFC7541_C4_1_HEX: string = "828684418cf1e3c2e5f23a6ba0ab90f4ff";
/// RFC 7541 Appendix C.4.2: Second Request With Huffman Coding.
pub const RFC7541_C4_2_HEX: string = "828684be5886a8eb10649cbf";
/// RFC 7541 Appendix C.4.3: Third Request With Huffman Coding.
pub const RFC7541_C4_3_HEX: string = "828785bf408825a849e95ba97d7f8925a849e95bb8e8b4bf";

/// RFC 7541 Appendix C.5.1: First Response Without Huffman (table size 256).
pub const RFC7541_C5_1_HEX: string = "4803333032580770726976617465611d4d6f6e2c203231204f637420323031332032303a31333a323120474d546e1768747470733a2f2f7777772e6578616d706c652e636f6d";
/// RFC 7541 Appendix C.6.1: First Response With Huffman (table size 256).
pub const RFC7541_C6_1_HEX: string = "488264025885aec3771a4b6196d07abe941054d444a8200595040b8166e082a62d1bff6e919d29ad171863c78f0b97c8e9ae82ae43d3";

/// Runs the RFC 7541 Appendix C.3 & C.4 request conformance suite against [`Decoder`].
///
/// Returns the number of passed sub-cases (`0..=6`).
pub fn verifyRfc7541RequestVectors(): usize {
    let passed: usize = 0;
    let wire: [256]u8 = [0; 256];

    // C.3 (Without Huffman)
    let dec1 = decoderNew(4096);
    const len_c3_1 = decodeHexWire(RFC7541_C3_1_HEX, wire[0..256]);
    let h1 = HeaderMap.new();
    const r1 = decoderDecodeBlock(&dec1, wire[0..len_c3_1], &h1);
    if (r1.ok && h1.len() == 4) { passed += 1; }

    const len_c3_2 = decodeHexWire(RFC7541_C3_2_HEX, wire[0..256]);
    let h2 = HeaderMap.new();
    const r2 = decoderDecodeBlock(&dec1, wire[0..len_c3_2], &h2);
    if (r2.ok && h2.len() == 5) { passed += 1; }

    const len_c3_3 = decodeHexWire(RFC7541_C3_3_HEX, wire[0..256]);
    let h3 = HeaderMap.new();
    const r3 = decoderDecodeBlock(&dec1, wire[0..len_c3_3], &h3);
    if (r3.ok && h3.len() == 5) { passed += 1; }

    // C.4 (With Huffman)
    let dec2 = decoderNew(4096);
    const len_c4_1 = decodeHexWire(RFC7541_C4_1_HEX, wire[0..256]);
    let h4 = HeaderMap.new();
    const r4 = decoderDecodeBlock(&dec2, wire[0..len_c4_1], &h4);
    if (r4.ok && h4.len() == 4) { passed += 1; }

    const len_c4_2 = decodeHexWire(RFC7541_C4_2_HEX, wire[0..256]);
    let h5 = HeaderMap.new();
    const r5 = decoderDecodeBlock(&dec2, wire[0..len_c4_2], &h5);
    if (r5.ok && h5.len() == 5) { passed += 1; }

    const len_c4_3 = decodeHexWire(RFC7541_C4_3_HEX, wire[0..256]);
    let h6 = HeaderMap.new();
    const r6 = decoderDecodeBlock(&dec2, wire[0..len_c4_3], &h6);
    if (r6.ok && h6.len() == 5) { passed += 1; }

    return passed;
}

/// Runs the RFC 7541 Appendix C.5.1 & C.6.1 response conformance vectors (dynamic table size 256).
pub fn verifyRfc7541ResponseVectors(): usize {
    let passed: usize = 0;
    let wire: [256]u8 = [0; 256];

    let dec1 = decoderNew(256);
    const len_c5_1 = decodeHexWire(RFC7541_C5_1_HEX, wire[0..256]);
    let h1 = HeaderMap.new();
    const r1 = decoderDecodeBlock(&dec1, wire[0..len_c5_1], &h1);
    if (r1.ok && h1.len() == 4) { passed += 1; }

    let dec2 = decoderNew(256);
    const len_c6_1 = decodeHexWire(RFC7541_C6_1_HEX, wire[0..256]);
    let h2 = HeaderMap.new();
    const r2 = decoderDecodeBlock(&dec2, wire[0..len_c6_1], &h2);
    if (r2.ok && h2.len() == 4) { passed += 1; }

    return passed;
}
