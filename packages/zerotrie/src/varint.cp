// Source: crates.io/zerotrie (https://github.com/unicode-org/icu4x)
// Varint encoding and decoding for `ZeroTrie` (2-bit and 3-bit metadata headers).
// Mirrors Rust `zerotrie-0.2.4/src/varint.rs`.
//
// Varint spec for `ZeroTrie`:
// - Lead byte: top M (2 or 3) bits are metadata; next is varint extender; rest is value
// - Trail bytes: top bit is varint extender; rest are low 7 bits of value
// - Guaranteed uniqueness of varint by adding "latent value" for each extender byte:
//   M=3 latent values: 1 byte = 0, 2 bytes = 16, 3 bytes = 2064, 4 bytes = 264208, ...
//   M=2 latent values: 1 byte = 0, 2 bytes = 32, 3 bytes = 4128, 4 bytes = 528416, ...

import { FEATURE_ALLOC, splitFirstByte } from "./error.cp";

/// Maximum number of bytes required to encode any 64-bit `usize` varint.
/// Upper bound: `1 + 64 / 7 = 10` bytes.
/// Mirrors Rust `zerotrie::varint::MAX_VARINT_LENGTH`.
pub const MAX_VARINT_LENGTH: usize = 10;

/// Value mask for 2-bit metadata lead byte (`0b0001_1111` = 31).
pub const VARINT_META2_VALUE_MASK: u8 = 0x1F;
/// Extender bit for 2-bit metadata lead byte (`0b0010_0000` = 32).
pub const VARINT_META2_EXTENDER_BIT: u8 = 0x20;
/// Latent step value for 2-bit metadata varints (32).
pub const VARINT_META2_LATENT: usize = 32;

/// Value mask for 3-bit metadata lead byte (`0b0000_1111` = 15).
pub const VARINT_META3_VALUE_MASK: u8 = 0x0F;
/// Extender bit for 3-bit metadata lead byte (`0b0001_0000` = 16).
pub const VARINT_META3_EXTENDER_BIT: u8 = 0x10;
/// Latent step value for 3-bit metadata varints (16).
pub const VARINT_META3_LATENT: usize = 16;

/// Value mask for varint trail bytes (`0b0111_1111` = 127).
pub const VARINT_TRAIL_VALUE_MASK: u8 = 0x7F;
/// Extender bit for varint trail bytes (`0b1000_0000` = 128).
pub const VARINT_TRAIL_EXTENDER_BIT: u8 = 0x80;

/// Result of decoding a varint from a lead byte and trailing slice.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct VarintReadResult {
    /// Decoded unsigned integer value.
    pub value: usize,
    /// Remaining unconsumed byte slice after the varint.
    pub remainder: []const u8,
    /// Number of trailing bytes consumed (not counting the lead byte).
    pub trail_bytes_consumed: usize,
}

/// Fixed-capacity buffer holding an encoded varint (up to `MAX_VARINT_LENGTH` bytes).
///
/// Mirrors Rust `ConstArrayBuilder<MAX_VARINT_LENGTH, u8>` returned by
/// `write_varint_meta2` and `write_varint_meta3`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct VarintBuffer {
    /// Backing fixed array. Active bytes occupy `[start..limit]`.
    pub data: [MAX_VARINT_LENGTH]u8,
    /// Inclusive start index of encoded varint bytes.
    pub start: usize,
    /// Exclusive end index of encoded varint bytes.
    pub limit: usize,

    /// Creates an empty `VarintBuffer`.
    pub static fn empty(): VarintBuffer {
        return VarintBuffer {
            data: [0; MAX_VARINT_LENGTH],
            start: MAX_VARINT_LENGTH,
            limit: MAX_VARINT_LENGTH,
        };
    }

    /// Creates a `VarintBuffer` from a backing array and `[start..limit]` bounds.
    pub static fn fromManualSlice(buf: [MAX_VARINT_LENGTH]u8, start: usize, limit: usize): VarintBuffer {
        let safe_limit: usize = if (limit <= MAX_VARINT_LENGTH) { limit } else { MAX_VARINT_LENGTH };
        let safe_start: usize = if (start <= safe_limit) { start } else { safe_limit };
        return VarintBuffer {
            data: buf,
            start: safe_start,
            limit: safe_limit,
        };
    }

    /// Returns the number of encoded bytes in this varint.
    pub fn len(): usize {
        return _.limit - _.start;
    }

    /// Returns `true` if no bytes are stored.
    pub fn isEmpty(): bool {
        return _.limit == _.start;
    }

    /// Returns the active encoded bytes as a slice.
    pub fn asSlice(): []const u8 {
        return _.data[_.start.._.limit];
    }

    /// Returns the byte at relative index `idx`, or `0` if out of bounds.
    pub fn get(idx: usize): u8 {
        if (_.start + idx < _.limit) {
            return _.data[_.start + idx];
        }
        return 0;
    }

    /// Returns the lead byte of the varint, or `null` if empty.
    pub fn first(): u8? {
        if (_.start < _.limit) {
            return _.data[_.start];
        }
        return null;
    }

    /// Bitwise-ORs `bits` into the byte at relative index `idx` (e.g., to attach node header tags).
    pub fn bitorAssign(*_, idx: usize, bits: u8) {
        if (_.start + idx < _.limit) {
            _.data[_.start + idx] = _.data[_.start + idx] | bits;
        }
    }

    /// Copies the encoded varint bytes into `dst`, returning the number of bytes written.
    pub fn copyInto(dst: []u8): usize {
        let count: usize = _.len();
        let to_copy: usize = if (count <= dst.len) { count } else { dst.len };
        let i: usize = 0;
        while (i < to_copy) {
            dst[i] = _.data[_.start + i];
            i = i + 1;
        }
        return to_copy;
    }
}

/// Trait abstracting over 2-bit and 3-bit metadata varint codecs.
pub trait VarintCodec {
    /// Reads a varint from `start` and `remainder`.
    fn decode(start: u8, remainder: []const u8): VarintReadResult;

    /// Encodes `value` into a `VarintBuffer`.
    fn encode(value: usize): VarintBuffer;

    /// Returns the number of bytes required to encode `value`.
    fn encodedLen(value: usize): usize;

    /// Returns the number of metadata bits in the lead byte (2 or 3).
    fn metadataBits(): u8;
}

/// 2-bit metadata varint codec (used for Branch nodes: `11xxxxxx`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Meta2VarintCodec {}

/// 3-bit metadata varint codec (used for Value `100xxxxx` and Span `101xxxxx` nodes).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Meta3VarintCodec {}

/// Reads a varint with 2 bits of metadata in the lead byte.
///
/// Returns the varint value and a subslice of `remainder` with the varint bytes removed.
/// If the varint spills off the end of the slice, stops cleanly and returns the value
/// accumulated up to that point (GIGO semantics).
///
/// Mirrors Rust `zerotrie::varint::read_varint_meta2`.
pub fn readVarintMeta2(start: u8, remainder: []const u8): VarintReadResult {
    let value: usize = (start & VARINT_META2_VALUE_MASK) as usize;
    let rem: []const u8 = remainder;
    let consumed: usize = 0;
    if ((start & VARINT_META2_EXTENDER_BIT) != 0) {
        while (true) {
            let split = splitFirstByte(rem);
            if (!split.ok) {
                break;
            }
            let next: u8 = split.first;
            rem = split.rest;
            consumed = consumed + 1;
            value = (value << 7) + ((next & VARINT_TRAIL_VALUE_MASK) as usize) + VARINT_META2_LATENT;
            if ((next & VARINT_TRAIL_EXTENDER_BIT) == 0) {
                break;
            }
        }
    }
    return VarintReadResult {
        value: value,
        remainder: rem,
        trail_bytes_consumed: consumed,
    };
}

/// Reads a varint with 3 bits of metadata in the lead byte.
///
/// Returns the varint value and a subslice of `remainder` with the varint bytes removed.
/// If the varint spills off the end of the slice, stops cleanly and returns the value
/// accumulated up to that point (GIGO semantics).
///
/// Mirrors Rust `zerotrie::varint::read_varint_meta3`.
pub fn readVarintMeta3(start: u8, remainder: []const u8): VarintReadResult {
    let value: usize = (start & VARINT_META3_VALUE_MASK) as usize;
    let rem: []const u8 = remainder;
    let consumed: usize = 0;
    if ((start & VARINT_META3_EXTENDER_BIT) != 0) {
        while (true) {
            let split = splitFirstByte(rem);
            if (!split.ok) {
                break;
            }
            let next: u8 = split.first;
            rem = split.rest;
            consumed = consumed + 1;
            value = (value << 7) + ((next & VARINT_TRAIL_VALUE_MASK) as usize) + VARINT_META3_LATENT;
            if ((next & VARINT_TRAIL_EXTENDER_BIT) == 0) {
                break;
            }
        }
    }
    return VarintReadResult {
        value: value,
        remainder: rem,
        trail_bytes_consumed: consumed,
    };
}

/// Reads a 2-bit metadata varint starting at `data[offset]`.
pub fn readVarintMeta2At(data: []const u8, offset: usize): VarintReadResult {
    if (offset >= data.len) {
        return VarintReadResult {
            value: 0,
            remainder: data[data.len..data.len],
            trail_bytes_consumed: 0,
        };
    }
    return readVarintMeta2(data[offset], data[(offset + 1)..data.len]);
}

/// Reads a 3-bit metadata varint starting at `data[offset]`.
pub fn readVarintMeta3At(data: []const u8, offset: usize): VarintReadResult {
    if (offset >= data.len) {
        return VarintReadResult {
            value: 0,
            remainder: data[data.len..data.len],
            trail_bytes_consumed: 0,
        };
    }
    return readVarintMeta3(data[offset], data[(offset + 1)..data.len]);
}

/// Returns a new `VarintBuffer` containing a varint with 2 bits of metadata.
///
/// Mirrors Rust `zerotrie::varint::write_varint_meta2`.
pub fn writeVarintMeta2(value: usize): VarintBuffer {
    let result: [MAX_VARINT_LENGTH]u8 = [0; MAX_VARINT_LENGTH];
    let i: usize = MAX_VARINT_LENGTH - 1;
    let val: usize = value;
    let last: bool = true;
    while (true) {
        if (val < VARINT_META2_LATENT) {
            result[i] = val as u8;
            if (!last) {
                result[i] = result[i] | VARINT_META2_EXTENDER_BIT;
            }
            break;
        }
        val = val - VARINT_META2_LATENT;
        result[i] = (val as u8) & VARINT_TRAIL_VALUE_MASK;
        if (!last) {
            result[i] = result[i] | VARINT_TRAIL_EXTENDER_BIT;
        } else {
            last = false;
        }
        val = val >> 7;
        i = i - 1;
    }
    return VarintBuffer.fromManualSlice(result, i, MAX_VARINT_LENGTH);
}

/// Returns a new `VarintBuffer` containing a varint with 3 bits of metadata.
///
/// Mirrors Rust `zerotrie::varint::write_varint_meta3`.
pub fn writeVarintMeta3(value: usize): VarintBuffer {
    let result: [MAX_VARINT_LENGTH]u8 = [0; MAX_VARINT_LENGTH];
    let i: usize = MAX_VARINT_LENGTH - 1;
    let val: usize = value;
    let last: bool = true;
    while (true) {
        if (val < VARINT_META3_LATENT) {
            result[i] = val as u8;
            if (!last) {
                result[i] = result[i] | VARINT_META3_EXTENDER_BIT;
            }
            break;
        }
        val = val - VARINT_META3_LATENT;
        result[i] = (val as u8) & VARINT_TRAIL_VALUE_MASK;
        if (!last) {
            result[i] = result[i] | VARINT_TRAIL_EXTENDER_BIT;
        } else {
            last = false;
        }
        val = val >> 7;
        i = i - 1;
    }
    return VarintBuffer.fromManualSlice(result, i, MAX_VARINT_LENGTH);
}

/// Secondary reference implementation that separates the latent value while computing
/// a 2-bit metadata varint.
///
/// Mirrors Rust `zerotrie::varint::write_varint_reference`.
pub fn writeVarintReference(value: usize): VarintBuffer {
    let result: [MAX_VARINT_LENGTH]u8 = [0; MAX_VARINT_LENGTH];
    if (value < VARINT_META2_LATENT) {
        result[0] = value as u8;
        return VarintBuffer.fromManualSlice(result, 0, 1);
    }
    result[0] = VARINT_META2_EXTENDER_BIT;
    let latent: usize = VARINT_META2_LATENT;
    let steps: usize = 2;
    while (steps < MAX_VARINT_LENGTH) {
        let shifted: usize = latent << 7;
        if (shifted < latent) {
            break;
        }
        let next_latent: usize = shifted + VARINT_META2_LATENT;
        if (value < next_latent || next_latent == latent) {
            break;
        }
        latent = next_latent;
        steps = steps + 1;
    }
    let val: usize = value - latent;
    let i: usize = steps;
    while (i > 0) {
        i = i - 1;
        result[i] = result[i] | ((val as u8) & VARINT_TRAIL_VALUE_MASK);
        val = val >> 7;
        if (i > 0 && i < steps - 1) {
            result[i] = result[i] | VARINT_TRAIL_EXTENDER_BIT;
        }
    }
    return VarintBuffer.fromManualSlice(result, 0, steps);
}

/// Returns the encoded byte length of `value` as a 2-bit metadata varint.
pub fn encodedLenMeta2(value: usize): usize {
    return writeVarintMeta2(value).len();
}

/// Returns the encoded byte length of `value` as a 3-bit metadata varint.
pub fn encodedLenMeta3(value: usize): usize {
    return writeVarintMeta3(value).len();
}

/// Computes the latent base value for a 2-bit metadata varint of `num_bytes` bytes (1..=10).
pub fn latentValueMeta2(num_bytes: usize): usize {
    if (num_bytes <= 1) {
        return 0;
    }
    let latent: usize = VARINT_META2_LATENT;
    let step: usize = 2;
    while (step < num_bytes && step < MAX_VARINT_LENGTH) {
        latent = (latent << 7) + VARINT_META2_LATENT;
        step = step + 1;
    }
    return latent;
}

/// Computes the latent base value for a 3-bit metadata varint of `num_bytes` bytes (1..=10).
pub fn latentValueMeta3(num_bytes: usize): usize {
    if (num_bytes <= 1) {
        return 0;
    }
    let latent: usize = VARINT_META3_LATENT;
    let step: usize = 2;
    while (step < num_bytes && step < MAX_VARINT_LENGTH) {
        latent = (latent << 7) + VARINT_META3_LATENT;
        step = step + 1;
    }
    return latent;
}

/// Minimal front-popping byte source trait used by `tryReadVarintMeta3FromPopper`.
/// Mirrors Rust `try_read_varint_meta3_from_tstore`.
@cfg(FEATURE_ALLOC)
pub trait VarintFrontPopper {
    /// Pops and returns the front byte, or `null` if empty.
    fn popFrontByte(*_): u8?;
}

/// Reads and removes a 3-bit metadata varint from a front-popping byte source.
///
/// Mirrors Rust `zerotrie::varint::try_read_varint_meta3_from_tstore`.
@cfg(FEATURE_ALLOC)
pub fn tryReadVarintMeta3FromSlice(start: u8, bytes: []const u8, cursor: *usize): usize? {
    let value: usize = (start & VARINT_META3_VALUE_MASK) as usize;
    if ((start & VARINT_META3_EXTENDER_BIT) != 0) {
        while (true) {
            if (cursor.* >= bytes.len) {
                return null;
            }
            let next: u8 = bytes[cursor.*];
            cursor.* = cursor.* + 1;
            value = (value << 7) + ((next & VARINT_TRAIL_VALUE_MASK) as usize) + VARINT_META3_LATENT;
            if ((next & VARINT_TRAIL_EXTENDER_BIT) == 0) {
                break;
            }
        }
    }
    return value;
}

impl VarintCodec for Meta2VarintCodec {
    fn decode(start: u8, remainder: []const u8): VarintReadResult {
        return readVarintMeta2(start, remainder);
    }

    fn encode(value: usize): VarintBuffer {
        return writeVarintMeta2(value);
    }

    fn encodedLen(value: usize): usize {
        return encodedLenMeta2(value);
    }

    fn metadataBits(): u8 {
        return 2;
    }
}

impl VarintCodec for Meta3VarintCodec {
    fn decode(start: u8, remainder: []const u8): VarintReadResult {
        return readVarintMeta3(start, remainder);
    }

    fn encode(value: usize): VarintBuffer {
        return writeVarintMeta3(value);
    }

    fn encodedLen(value: usize): usize {
        return encodedLenMeta3(value);
    }

    fn metadataBits(): u8 {
        return 3;
    }
}
