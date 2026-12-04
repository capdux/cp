// Source: crates.io/h2 (https://github.com/hyperium/h2)
// RFC 7541 HPACK header block decoder (`h2::hpack::Decoder`, `DecoderError`, `NeedMore`).

import {
    HPACK_DYNAMIC_TABLE_OFFSET,
    HPACK_STATIC_TABLE_LEN,
    Header,
    HeaderKind,
    HeaderMap,
    decodePrefixedInt,
    isValidHeaderName,
    isValidHeaderValue,
    staticTableGet,
} from "./hpack_header.cp";
import { huffmanDecode } from "./hpack_huffman.cp";
import { HashValue, Table, TablePos, TableSlot } from "./hpack_table.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Default maximum HPACK dynamic table size (`4,096` octets, RFC 7541).
pub const DEFAULT_HPACK_TABLE_SIZE: usize = 4096;
/// Maximum allowed number of consecutive dynamic table size updates at the start of a header block.
pub const MAX_DYNAMIC_TABLE_SIZE_UPDATES: usize = 32;
/// Scratch arena size per decoder for decoded string storage (`16,384` bytes).
pub const DECODER_STRING_ARENA_CAP: usize = 16384;

/// Indicates why HPACK decoding encountered an unexpected end of input (`h2::hpack::NeedMore`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum NeedMore {
    /// Unexpected EOF while decoding a representation.
    UnexpectedEndOfStream,
    /// Unexpected EOF while decoding a prefixed integer.
    IntegerUnderflow,
    /// Unexpected EOF while decoding a string literal.
    StringUnderflow,
}

/// Errors produced by the RFC 7541 HPACK [`Decoder`] (`h2::hpack::DecoderError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DecoderError {
    /// No error.
    None,
    /// Input buffer ended prematurely (`NeedMore`).
    NeedMoreUnexpectedEof,
    /// Prefixed integer underflowed the input buffer.
    NeedMoreIntegerUnderflow,
    /// String literal underflowed the input buffer.
    NeedMoreStringUnderflow,
    /// Header block representation prefix was invalid.
    InvalidRepresentation,
    /// Prefixed integer exceeded 64-bit / usize bounds.
    IntegerOverflow,
    /// Referenced static/dynamic table index is `0` or out of bounds.
    InvalidTableIndex,
    /// Dynamic table size update exceeded negotiated `SETTINGS_HEADER_TABLE_SIZE` or appeared mid-block.
    InvalidMaxDynamicSize,
    /// Huffman-encoded string contained an invalid code or EOS symbol.
    InvalidHuffmanCode,
    /// Decoded string was not valid UTF-8 where UTF-8 is required (pseudo-headers).
    InvalidUtf8,
    /// Decoded HTTP status code was not a valid 3-digit status.
    InvalidStatusCode,
    /// Pseudo-header was malformed or unknown.
    InvalidPseudoheader,
    /// Header name violated RFC 9113 lowercase token rules.
    InvalidHeaderName,
    /// Header value violated RFC 9113 field-value rules.
    InvalidHeaderValue,
    /// Too many consecutive dynamic table size updates.
    TooManyTableSizeUpdates,
    /// Decoded string exceeded internal scratch buffer capacity.
    StringBufferOverflow,
}

/// Representation classification for the leading byte of an HPACK field (RFC 7541 Section 6).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Representation {
    /// Section 6.1: Indexed Header Field (`1xxxxxxx`).
    Indexed,
    /// Section 6.2.1: Literal Header Field with Incremental Indexing (`01xxxxxx`).
    LiteralWithIndexing,
    /// Section 6.3: Dynamic Table Size Update (`001xxxxx`).
    SizeUpdate,
    /// Section 6.2.3: Literal Header Field Never Indexed (`0001xxxx`).
    LiteralNeverIndexed,
    /// Section 6.2.2: Literal Header Field without Indexing (`0000xxxx`).
    LiteralWithoutIndexing,
}

/// Classifies an HPACK representation from its leading wire byte.
pub fn loadRepresentation(byte: u8): Representation {
    if ((byte & 0x80) == 0x80) {
        return Representation.Indexed;
    }
    if ((byte & 0x40) == 0x40) {
        return Representation.LiteralWithIndexing;
    }
    if ((byte & 0x20) == 0x20) {
        return Representation.SizeUpdate;
    }
    if ((byte & 0x10) == 0x10) {
        return Representation.LiteralNeverIndexed;
    }
    return Representation.LiteralWithoutIndexing;
}

/// Result of decoding a single HPACK string literal (RFC 7541 Section 5.2).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DecodedString {
    /// Start offset in the decoder's string arena (or slice).
    pub text: string = "";
    /// Total wire bytes consumed (length prefix + payload).
    pub consumed: usize = 0;
    /// True if decoding succeeded.
    pub ok: bool = false;
    /// Error code when `ok` is false.
    pub err: DecoderError = DecoderError.None;
}

/// Result of decoding a full HPACK header block into a [`HeaderMap`].
@[Copy, Clone, Debug]
pub struct DecodeBlockResult {
    /// Number of headers decoded into `headers`.
    pub decoded_count: usize = 0;
    /// Total wire bytes consumed.
    pub consumed: usize = 0;
    /// True if the entire header block decoded cleanly.
    pub ok: bool = false;
    /// Error reason when `ok` is false.
    pub err: DecoderError = DecoderError.None;
}

/// Stateful RFC 7541 HPACK header block decoder (`h2::hpack::Decoder`).
///
/// Maintains the peer's dynamic table, enforces negotiated maximum dynamic table size,
/// and decodes indexed, literal, Huffman-compressed, and size-update representations.
@[Copy, Clone, Debug]
pub struct Decoder {
    /// Dynamic table synchronized with the remote peer's encoder.
    pub table: Table;
    /// Negotiated upper limit for dynamic table size (`SETTINGS_HEADER_TABLE_SIZE`).
    pub max_size_allowed: usize = DEFAULT_HPACK_TABLE_SIZE;
    /// Queued pending size update from local `SETTINGS_HEADER_TABLE_SIZE` change.
    pub last_max_update: usize? = null;
    /// Scratch buffer for Huffman-decoded string octets.
    pub arena: [16384]u8 = [0; 16384];
    /// Current write cursor inside `arena`.
    pub arena_pos: usize = 0;
}

/// Creates a new HPACK [`Decoder`] with `size` initial max dynamic table size.
pub fn decoderNew(size: usize): Decoder {
    const t = Table.new(size);
    const buf: [16384]u8 = [0; 16384];
    return Decoder{
        table: t,
        max_size_allowed: size,
        last_max_update: null,
        arena: buf,
        arena_pos: 0,
    };
}

/// Creates a new HPACK [`Decoder`] with RFC 7541 default size (`4,096` bytes).
pub fn decoderDefault(): Decoder {
    return decoderNew(DEFAULT_HPACK_TABLE_SIZE);
}

/// Queues a local `SETTINGS_HEADER_TABLE_SIZE` update on `decoder`.
pub fn decoderQueueSizeUpdate(decoder: *Decoder, size: usize) {
    decoder.max_size_allowed = size;
    decoder.last_max_update = size;
    if (decoder.table.maxSize() > size) {
        decoder.table.setMaxSize(size);
    }
}

/// Sets the maximum allowed dynamic table size immediately.
pub fn decoderSetMaxAllowedTableSize(decoder: *Decoder, size: usize) {
    decoder.max_size_allowed = size;
    if (decoder.table.maxSize() > size) {
        decoder.table.setMaxSize(size);
    }
}

/// Looks up a 1-based HPACK index in the static (`1..=61`) or dynamic (`>= 62`) table.
pub fn decoderGetIndexed(decoder: *Decoder, idx: usize): Header? {
    if (idx == 0) {
        return null;
    }
    if (idx <= HPACK_STATIC_TABLE_LEN) {
        const entry = staticTableGet(idx);
        if (!entry.valid) {
            return null;
        }
        return Header.fromNameValue(entry.name, entry.value);
    }
    return decoder.table.getByHpackIndex(idx);
}

/// Decodes a single HPACK string literal (raw or Huffman) starting at `src[offset..]`.
pub fn decoderDecodeString(decoder: *Decoder, src: []const u8, offset: usize): DecodedString {
    if (offset >= src.len) {
        return DecodedString{
            text: "",
            consumed: 0,
            ok: false,
            err: DecoderError.NeedMoreStringUnderflow,
        };
    }
    const huffman_flag = (src[offset] & 0x80) == 0x80;
    const len_res = decodePrefixedInt(src[offset..src.len], 7 as u8);
    if (!len_res.valid) {
        return DecodedString{
            text: "",
            consumed: 0,
            ok: false,
            err: DecoderError.NeedMoreIntegerUnderflow,
        };
    }
    const str_len = len_res.value as usize;
    const payload_start = offset + len_res.consumed;
    if (payload_start + str_len > src.len) {
        return DecodedString{
            text: "",
            consumed: 0,
            ok: false,
            err: DecoderError.NeedMoreStringUnderflow,
        };
    }
    const raw_slice = src[payload_start..(payload_start + str_len)];
    const total_consumed = len_res.consumed + str_len;

    if (!huffman_flag) {
        return DecodedString{
            text: raw_slice,
            consumed: total_consumed,
            ok: true,
            err: DecoderError.None,
        };
    }

    // Huffman-encoded string: decode into the decoder's scratch arena.
    const arena_start = decoder.arena_pos;
    const remaining_cap = DECODER_STRING_ARENA_CAP - arena_start;
    if (remaining_cap == 0) {
        return DecodedString{
            text: "",
            consumed: total_consumed,
            ok: false,
            err: DecoderError.StringBufferOverflow,
        };
    }
    const hres = huffmanDecode(raw_slice, decoder.arena[arena_start..DECODER_STRING_ARENA_CAP]);
    if (!hres.ok) {
        return DecodedString{
            text: "",
            consumed: total_consumed,
            ok: false,
            err: DecoderError.InvalidHuffmanCode,
        };
    }
    const arena_end = arena_start + hres.written;
    decoder.arena_pos = arena_end;
    return DecodedString{
        text: decoder.arena[arena_start..arena_end],
        consumed: total_consumed,
        ok: true,
        err: DecoderError.None,
    };
}

/// Decodes a complete RFC 7541 HPACK header block from `src` into `out_headers`.
///
/// Enforces:
/// - Dynamic table size updates only at the beginning of the header block (RFC 7541 Section 4.2).
/// - Size updates never exceed `decoder.max_size_allowed`.
/// - Header name lowercase & value validity checks.
/// - Incremental indexing inserts non-sensitive fields into `decoder.table`.
pub fn decoderDecodeBlock(decoder: *Decoder, src: []const u8, out_headers: *HeaderMap): DecodeBlockResult {
    decoder.arena_pos = 0;
    let pos: usize = 0;
    let can_resize = true;
    let size_updates: usize = 0;
    let count: usize = 0;

    while (pos < src.len) {
        const rep = loadRepresentation(src[pos]);
        match (rep) {
            Representation.SizeUpdate => {
                if (!can_resize) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.InvalidMaxDynamicSize,
                    };
                }
                size_updates += 1;
                if (size_updates > MAX_DYNAMIC_TABLE_SIZE_UPDATES) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.TooManyTableSizeUpdates,
                    };
                }
                const sz_res = decodePrefixedInt(src[pos..src.len], 5 as u8);
                if (!sz_res.valid) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.NeedMoreIntegerUnderflow,
                    };
                }
                const new_size = sz_res.value as usize;
                if (new_size > decoder.max_size_allowed) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.InvalidMaxDynamicSize,
                    };
                }
                decoder.table.setMaxSize(new_size);
                pos += sz_res.consumed;
            }
            Representation.Indexed => {
                can_resize = false;
                const idx_res = decodePrefixedInt(src[pos..src.len], 7 as u8);
                if (!idx_res.valid) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.NeedMoreIntegerUnderflow,
                    };
                }
                const idx = idx_res.value as usize;
                if (entry := decoderGetIndexed(decoder, idx)) {
                    * = out_headers.appendHeader(entry);
                    count += 1;
                    pos += idx_res.consumed;
                } else {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.InvalidTableIndex,
                    };
                }
            }
            Representation.LiteralWithIndexing => {
                can_resize = false;
                const name_idx_res = decodePrefixedInt(src[pos..src.len], 6 as u8);
                if (!name_idx_res.valid) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.NeedMoreIntegerUnderflow,
                    };
                }
                pos += name_idx_res.consumed;
                let name_str: string = "";
                const name_idx = name_idx_res.value as usize;
                if (name_idx > 0) {
                    if (entry := decoderGetIndexed(decoder, name_idx)) {
                        name_str = entry.field_name;
                    } else {
                        return DecodeBlockResult{
                            decoded_count: count,
                            consumed: pos,
                            ok: false,
                            err: DecoderError.InvalidTableIndex,
                        };
                    }
                } else {
                    const n_dec = decoderDecodeString(decoder, src, pos);
                    if (!n_dec.ok) {
                        return DecodeBlockResult{
                            decoded_count: count,
                            consumed: pos,
                            ok: false,
                            err: n_dec.err,
                        };
                    }
                    name_str = n_dec.text;
                    pos += n_dec.consumed;
                }
                if (!isValidHeaderName(name_str)) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.InvalidHeaderName,
                    };
                }
                const v_dec = decoderDecodeString(decoder, src, pos);
                if (!v_dec.ok) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: v_dec.err,
                    };
                }
                pos += v_dec.consumed;
                if (!isValidHeaderValue(v_dec.text)) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.InvalidHeaderValue,
                    };
                }
                const hdr = Header.fromNameValue(name_str, v_dec.text);
                * = decoder.table.insert(hdr);
                * = out_headers.appendHeader(hdr);
                count += 1;
            }
            Representation.LiteralWithoutIndexing => {
                can_resize = false;
                const name_idx_res = decodePrefixedInt(src[pos..src.len], 4 as u8);
                if (!name_idx_res.valid) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.NeedMoreIntegerUnderflow,
                    };
                }
                pos += name_idx_res.consumed;
                let name_str: string = "";
                const name_idx = name_idx_res.value as usize;
                if (name_idx > 0) {
                    if (entry := decoderGetIndexed(decoder, name_idx)) {
                        name_str = entry.field_name;
                    } else {
                        return DecodeBlockResult{
                            decoded_count: count,
                            consumed: pos,
                            ok: false,
                            err: DecoderError.InvalidTableIndex,
                        };
                    }
                } else {
                    const n_dec = decoderDecodeString(decoder, src, pos);
                    if (!n_dec.ok) {
                        return DecodeBlockResult{
                            decoded_count: count,
                            consumed: pos,
                            ok: false,
                            err: n_dec.err,
                        };
                    }
                    name_str = n_dec.text;
                    pos += n_dec.consumed;
                }
                if (!isValidHeaderName(name_str)) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.InvalidHeaderName,
                    };
                }
                const v_dec = decoderDecodeString(decoder, src, pos);
                if (!v_dec.ok) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: v_dec.err,
                    };
                }
                pos += v_dec.consumed;
                if (!isValidHeaderValue(v_dec.text)) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.InvalidHeaderValue,
                    };
                }
                const hdr = Header.fromNameValue(name_str, v_dec.text);
                * = out_headers.appendHeader(hdr);
                count += 1;
            }
            Representation.LiteralNeverIndexed => {
                can_resize = false;
                const name_idx_res = decodePrefixedInt(src[pos..src.len], 4 as u8);
                if (!name_idx_res.valid) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.NeedMoreIntegerUnderflow,
                    };
                }
                pos += name_idx_res.consumed;
                let name_str: string = "";
                const name_idx = name_idx_res.value as usize;
                if (name_idx > 0) {
                    if (entry := decoderGetIndexed(decoder, name_idx)) {
                        name_str = entry.field_name;
                    } else {
                        return DecodeBlockResult{
                            decoded_count: count,
                            consumed: pos,
                            ok: false,
                            err: DecoderError.InvalidTableIndex,
                        };
                    }
                } else {
                    const n_dec = decoderDecodeString(decoder, src, pos);
                    if (!n_dec.ok) {
                        return DecodeBlockResult{
                            decoded_count: count,
                            consumed: pos,
                            ok: false,
                            err: n_dec.err,
                        };
                    }
                    name_str = n_dec.text;
                    pos += n_dec.consumed;
                }
                if (!isValidHeaderName(name_str)) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.InvalidHeaderName,
                    };
                }
                const v_dec = decoderDecodeString(decoder, src, pos);
                if (!v_dec.ok) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: v_dec.err,
                    };
                }
                pos += v_dec.consumed;
                if (!isValidHeaderValue(v_dec.text)) {
                    return DecodeBlockResult{
                        decoded_count: count,
                        consumed: pos,
                        ok: false,
                        err: DecoderError.InvalidHeaderValue,
                    };
                }
                let hdr = Header.fromNameValue(name_str, v_dec.text);
                hdr.sensitive = true;
                * = out_headers.appendHeader(hdr);
                count += 1;
            }
        }
    }

    return DecodeBlockResult{
        decoded_count: count,
        consumed: pos,
        ok: true,
        err: DecoderError.None,
    };
}
