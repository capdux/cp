// Source: crates.io/h2 (https://github.com/hyperium/h2)
// RFC 7541 HPACK header block encoder (`h2::hpack::Encoder`, `SizeUpdate`, `EncodeState`).

import {
    Header,
    HeaderKind,
    HeaderMap,
    encodeIndexedHeader,
    encodePrefixedInt,
} from "./hpack_header.cp";
import { huffmanEncode, huffmanEncodedLen } from "./hpack_huffman.cp";
import { Table, TableIndexKind } from "./hpack_table.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Tracks pending dynamic table size update notifications (`h2::hpack::encoder::SizeUpdate`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SizeUpdateState {
    /// No pending dynamic table size update.
    None,
    /// A single dynamic table size update must be emitted before the next header block.
    One,
    /// Two dynamic table size updates (minimum then final size) must be emitted per RFC 7541 §4.2.
    Two,
}

/// Pending dynamic table resize tracker.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PendingSizeUpdate {
    /// Update state (`None`, `One`, or `Two`).
    pub state: SizeUpdateState = SizeUpdateState.None;
    /// First (minimum) dynamic table size to emit.
    pub first_size: usize = 0;
    /// Second (final) dynamic table size to emit when `state == Two`.
    pub second_size: usize = 0;

    /// Returns an empty `PendingSizeUpdate`.
    pub static fn none(): PendingSizeUpdate {
        return PendingSizeUpdate{
            state: SizeUpdateState.None,
            first_size: 0,
            second_size: 0,
        };
    }

    /// Records a new requested dynamic table max size, preserving the smallest intermediate size.
    pub fn update(*_, new_size: usize) {
        match (_.state) {
            SizeUpdateState.None => {
                _.state = SizeUpdateState.One;
                _.first_size = new_size;
                _.second_size = new_size;
            }
            SizeUpdateState.One => {
                if (new_size < _.first_size) {
                    _.first_size = new_size;
                    _.second_size = new_size;
                } else {
                    _.state = SizeUpdateState.Two;
                    _.second_size = new_size;
                }
            }
            SizeUpdateState.Two => {
                if (new_size < _.first_size) {
                    _.state = SizeUpdateState.One;
                    _.first_size = new_size;
                    _.second_size = new_size;
                } else {
                    _.second_size = new_size;
                }
            }
        }
    }

    /// Clears pending size updates after emission.
    pub fn clear(*_) {
        _.state = SizeUpdateState.None;
        _.first_size = 0;
        _.second_size = 0;
    }
}

/// Result of encoding an HPACK header block into a destination buffer.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EncodeBlockResult {
    /// Total wire bytes written into `dst`.
    pub written: usize = 0;
    /// True if all headers fit within `dst`.
    pub ok: bool = false;
}

/// Stateful RFC 7541 HPACK header block encoder (`h2::hpack::Encoder`).
@[Copy, Clone, Debug]
pub struct Encoder {
    /// Dynamic table synchronized with the peer's decoder.
    pub table: Table;
    /// Pending dynamic table size updates to emit at the start of the next header block.
    pub size_update: PendingSizeUpdate = PendingSizeUpdate{
        state: SizeUpdateState.None,
        first_size: 0,
        second_size: 0,
    };
    /// Whether to use Huffman compression when it reduces encoded string length.
    pub use_huffman: bool = true;
}

/// Creates a new HPACK [`Encoder`] with `max_size` dynamic table capacity.
pub fn encoderNew(max_size: usize): Encoder {
    return Encoder{
        table: Table.new(max_size),
        size_update: PendingSizeUpdate.none(),
        use_huffman: true,
    };
}

/// Creates a new HPACK [`Encoder`] with RFC 7541 default size (`4,096` bytes).
pub fn encoderDefault(): Encoder {
    return encoderNew(4096);
}

/// Updates the encoder's maximum dynamic table size and queues a wire size-update notification.
pub fn encoderUpdateMaxSize(enc: *Encoder, new_size: usize) {
    enc.table.setMaxSize(new_size);
    enc.size_update.update(new_size);
}

/// Encodes a single HPACK string literal (RFC 7541 Section 5.2), choosing Huffman if shorter.
pub fn encodeHpackString(val: []const u8, use_huffman: bool, dst: []u8, offset: usize): usize {
    if (offset >= dst.len) {
        return 0;
    }
    const huff_len = if (use_huffman) huffmanEncodedLen(val) else val.len;
    if (use_huffman && huff_len < val.len) {
        const prefix_written = encodePrefixedInt(huff_len as u64, 7 as u8, 0x80 as u8, dst[offset..dst.len]);
        if (prefix_written == 0 || offset + prefix_written + huff_len > dst.len) {
            return 0;
        }
        const hres = huffmanEncode(val, dst[(offset + prefix_written)..dst.len]);
        if (!hres.ok) {
            return 0;
        }
        return prefix_written + hres.written;
    }
    const prefix_written = encodePrefixedInt(val.len as u64, 7 as u8, 0x00 as u8, dst[offset..dst.len]);
    if (prefix_written == 0 || offset + prefix_written + val.len > dst.len) {
        return 0;
    }
    let i: usize = 0;
    while (i < val.len) {
        dst[offset + prefix_written + i] = val[i];
        i += 1;
    }
    return prefix_written + val.len;
}

/// Emits any pending RFC 7541 Section 6.3 dynamic table size updates into `dst`.
pub fn encoderFlushSizeUpdates(enc: *Encoder, dst: []u8, offset: usize): usize {
    let pos = offset;
    match (enc.size_update.state) {
        SizeUpdateState.None => return 0;
        SizeUpdateState.One => {
            const w = encodePrefixedInt(enc.size_update.first_size as u64, 5 as u8, 0x20 as u8, dst[pos..dst.len]);
            if (w == 0) {
                return 0;
            }
            pos += w;
            enc.size_update.clear();
            return pos - offset;
        }
        SizeUpdateState.Two => {
            const w1 = encodePrefixedInt(enc.size_update.first_size as u64, 5 as u8, 0x20 as u8, dst[pos..dst.len]);
            if (w1 == 0) {
                return 0;
            }
            pos += w1;
            const w2 = encodePrefixedInt(enc.size_update.second_size as u64, 5 as u8, 0x20 as u8, dst[pos..dst.len]);
            if (w2 == 0) {
                return 0;
            }
            pos += w2;
            enc.size_update.clear();
            return pos - offset;
        }
    }
}

/// Encodes a single [`Header`] using `enc`'s dynamic table into `dst` at `offset`.
pub fn encoderEncodeHeader(enc: *Encoder, h: Header, dst: []u8, offset: usize): usize {
    let pos = offset;
    const allow_insert = !h.sensitive && enc.table.maxSize() > 0;
    const idx_res = enc.table.index(h, allow_insert);

    match (idx_res.kind) {
        TableIndexKind.Indexed => {
            const w = encodeIndexedHeader(idx_res.hpack_index, dst[pos..dst.len]);
            if (w == 0) {
                return 0;
            }
            return w;
        }
        TableIndexKind.Inserted => {
            // Section 6.2.1: Literal Header Field with Incremental Indexing — New Name (`0x40`).
            if (pos >= dst.len) {
                return 0;
            }
            dst[pos] = 0x40;
            pos += 1;
            const wn = encodeHpackString(h.field_name, enc.use_huffman, dst, pos);
            if (wn == 0) {
                return 0;
            }
            pos += wn;
            const wv = encodeHpackString(h.field_value, enc.use_huffman, dst, pos);
            if (wv == 0) {
                return 0;
            }
            pos += wv;
            return pos - offset;
        }
        TableIndexKind.InsertedValue => {
            // Section 6.2.1: Literal Header Field with Incremental Indexing — Indexed Name (`01xxxxxx`).
            const w = encodePrefixedInt(idx_res.hpack_index as u64, 6 as u8, 0x40 as u8, dst[pos..dst.len]);
            if (w == 0) {
                return 0;
            }
            pos += w;
            const wv = encodeHpackString(h.field_value, enc.use_huffman, dst, pos);
            if (wv == 0) {
                return 0;
            }
            pos += wv;
            return pos - offset;
        }
        TableIndexKind.Name => {
            // Section 6.2.2 / 6.2.3: Without Indexing (`0x00`) or Never Indexed (`0x10`) — Indexed Name.
            const mask: u8 = if (h.sensitive) (0x10 as u8) else (0x00 as u8);
            const w = encodePrefixedInt(idx_res.hpack_index as u64, 4 as u8, mask, dst[pos..dst.len]);
            if (w == 0) {
                return 0;
            }
            pos += w;
            const wv = encodeHpackString(h.field_value, enc.use_huffman, dst, pos);
            if (wv == 0) {
                return 0;
            }
            pos += wv;
            return pos - offset;
        }
        TableIndexKind.NotIndexed => {
            // Section 6.2.2 / 6.2.3: Without Indexing (`0x00`) or Never Indexed (`0x10`) — New Name.
            if (pos >= dst.len) {
                return 0;
            }
            dst[pos] = if (h.sensitive) (0x10 as u8) else (0x00 as u8);
            pos += 1;
            const wn = encodeHpackString(h.field_name, enc.use_huffman, dst, pos);
            if (wn == 0) {
                return 0;
            }
            pos += wn;
            const wv = encodeHpackString(h.field_value, enc.use_huffman, dst, pos);
            if (wv == 0) {
                return 0;
            }
            pos += wv;
            return pos - offset;
        }
    }
}

/// Encodes an entire [`HeaderMap`] into `dst`, emitting any pending size updates first.
pub fn encoderEncodeBlock(enc: *Encoder, headers: HeaderMap, dst: []u8): EncodeBlockResult {
    let pos: usize = 0;
    const sz_w = encoderFlushSizeUpdates(enc, dst, pos);
    pos += sz_w;

    let i: usize = 0;
    while (i < headers.count) {
        const w = encoderEncodeHeader(enc, headers.entries[i], dst, pos);
        if (w == 0) {
            return EncodeBlockResult{ written: pos, ok: false };
        }
        pos += w;
        i += 1;
    }

    return EncodeBlockResult{ written: pos, ok: true };
}
