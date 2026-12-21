// packages/hex-conservative/src/iter.cp
// 1:1 port of hex-conservative 1.3.0 `src/iter.rs`

const std = @import("std");
import { Case, HexChar, Table } from "./table.cp";
import { InvalidCharError, OddLengthStringError } from "./error.cp";

/// Result of decoding a pair of hex characters (`hi`, `lo`) into a single byte.
pub struct HexPairDecodeResult {
    /// Decoded byte when `is_ok == true`.
    pub byte: u8,
    /// Invalid input byte when `is_ok == false`.
    pub invalid_byte: u8,
    /// True if the invalid byte was the high nibble, false if low nibble.
    pub is_high: bool,
    /// True if decoding succeeded.
    pub is_ok: bool,

    pub static fn ok(b: u8): HexPairDecodeResult {
        return HexPairDecodeResult {
            byte: b,
            invalid_byte: 0,
            is_high: false,
            is_ok: true,
        };
    }

    pub static fn fail(bad: u8, is_high: bool): HexPairDecodeResult {
        return HexPairDecodeResult {
            byte: 0,
            invalid_byte: bad,
            is_high: is_high,
            is_ok: false,
        };
    }
}

/// Decodes two hex character bytes `hi` and `lo` into a single byte.
///
/// Returns either `ok(byte)` or `fail(invalid_byte, is_high)`.
pub fn hexCharsToByte(hi: u8, lo: u8): HexPairDecodeResult {
    const hih = HexChar.decodeNibble(hi) ?? return HexPairDecodeResult.fail(hi, true);
    const loh = HexChar.decodeNibble(lo) ?? return HexPairDecodeResult.fail(lo, false);
    return HexPairDecodeResult.ok((hih << 4) | loh);
}

/// Result of stepping a hex decoding iterator (`Result<u8, InvalidCharError>`).
pub struct ByteDecodeItem {
    pub value: u8,
    pub invalid_err: InvalidCharError,
    pub is_ok: bool,

    pub static fn ok(b: u8): ByteDecodeItem {
        return ByteDecodeItem {
            value: b,
            invalid_err: InvalidCharError.init(0, 0),
            is_ok: true,
        };
    }

    pub static fn fail(e: InvalidCharError): ByteDecodeItem {
        return ByteDecodeItem {
            value: 0,
            invalid_err: e,
            is_ok: false,
        };
    }
}

/// Result of constructing `HexToBytesIter` / `HexSliceToBytesIter` from a string slice.
pub struct HexIterCreateResult {
    pub iter: HexToBytesIter,
    pub odd_err: OddLengthStringError,
    pub is_ok: bool,
}

/// Result of draining a hex iterator into a slice.
pub struct DrainSliceResult {
    pub invalid_err: InvalidCharError,
    pub is_ok: bool,

    pub static fn ok(): DrainSliceResult {
        return DrainSliceResult {
            invalid_err: InvalidCharError.init(0, 0),
            is_ok: true,
        };
    }

    pub static fn fail(e: InvalidCharError): DrainSliceResult {
        return DrainSliceResult {
            invalid_err: e,
            is_ok: false,
        };
    }
}

/// Result of draining a hex iterator into an owned byte slice (`Vec<u8>`).
pub struct DrainVecResult {
    pub data: []u8,
    pub invalid_err: InvalidCharError,
    pub is_ok: bool,
}

/// Result of `read()` on a hex iterator.
pub struct HexReadResult {
    pub bytes_read: usize,
    pub invalid_err: InvalidCharError,
    pub is_ok: bool,
}

/// An internal double-ended exact-size iterator returning `[u8; 2]` hex digit pairs from a byte slice.
pub struct HexDigitsIter {
    digits: []const u8,
    front: usize,
    back: usize,

    /// Constructs a `HexDigitsIter` assuming `digits.len` is even (truncates trailing odd byte if any).
    pub static fn initUnchecked(digits: []const u8): HexDigitsIter {
        const even_len = digits.len - (digits.len % 2);
        return HexDigitsIter {
            digits: digits[0..even_len],
            front: 0,
            back: even_len,
        };
    }

    /// Number of remaining `[u8; 2]` pairs.
    pub fn len(): usize {
        return (_.back - _.front) / 2;
    }

    /// Returns true if no pairs remain.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Yields the next `[u8; 2]` pair from the front.
    pub fn next(*_): ([2]u8)? {
        if (_.front + 2 > _.back) return null;
        const pair: [2]u8 = [ _.digits[_.front], _.digits[_.front + 1] ];
        _.front += 2;
        return pair;
    }

    /// Skips `n` pairs from the front and yields the next pair.
    pub fn nth(*_, n: usize): ([2]u8)? {
        const rem = _.len();
        if (n >= rem) {
            _.front = _.back;
            return null;
        }
        _.front += n * 2;
        return _.next();
    }

    /// Yields the next `[u8; 2]` pair from the back.
    pub fn nextBack(*_): ([2]u8)? {
        if (_.front + 2 > _.back) return null;
        _.back -= 2;
        return [ _.digits[_.back], _.digits[_.back + 1] ];
    }

    /// Skips `n` pairs from the back and yields the next pair from the back.
    pub fn nthBack(*_, n: usize): ([2]u8)? {
        const rem = _.len();
        if (n >= rem) {
            _.back = _.front;
            return null;
        }
        _.back -= n * 2;
        return _.nextBack();
    }
}

/// Iterator yielding bytes decoded from a stream of hex digit pairs.
///
/// Supports forward (`next`, `nth`), backward (`nextBack`, `nthBack`), exact size (`len`),
/// `read()`, `drainToSlice()`, and `drainToVec()`.
pub struct HexToBytesIter {
    iter: HexDigitsIter,
    /// Number of (high, low) char pairs consumed from the front.
    front_pos: usize,

    /// Constructs a new `HexToBytesIter` from a hex string slice.
    /// Returns `is_ok = false` with `OddLengthStringError` if `s.len` is odd.
    pub static fn init(s: []const u8): HexIterCreateResult {
        if ((s.len % 2) != 0) {
            return HexIterCreateResult {
                iter: HexToBytesIter.initUnchecked(""),
                odd_err: OddLengthStringError.init(s.len),
                is_ok: false,
            };
        }
        return HexIterCreateResult {
            iter: HexToBytesIter.initUnchecked(s),
            odd_err: OddLengthStringError.init(0),
            is_ok: true,
        };
    }

    /// Constructs a `HexToBytesIter` without checking even length.
    pub static fn initUnchecked(s: []const u8): HexToBytesIter {
        return HexToBytesIter {
            iter: HexDigitsIter.initUnchecked(s),
            front_pos: 0,
        };
    }

    /// Constructs a `HexToBytesIter` from a `HexDigitsIter`.
    pub static fn fromPairs(pairs: HexDigitsIter): HexToBytesIter {
        return HexToBytesIter {
            iter: pairs,
            front_pos: 0,
        };
    }

    /// Number of remaining bytes to decode.
    pub fn len(): usize {
        return _.iter.len();
    }

    /// Returns true if no more bytes remain.
    pub fn isEmpty(): bool {
        return _.iter.isEmpty();
    }

    /// Decodes the next byte from the front.
    pub fn next(*_): ByteDecodeItem? {
        return _.nth(0);
    }

    /// Skips `n` bytes from the front and decodes the next byte.
    pub fn nth(*_, n: usize): ByteDecodeItem? {
        const pair = _.iter.nth(n) ?? return null;
        const pos = (_.front_pos + n) * 2;
        _.front_pos = _.front_pos + n + 1;
        const res = hexCharsToByte(pair[0], pair[1]);
        if (res.is_ok) {
            return ByteDecodeItem.ok(res.byte);
        }
        const err_pos = if (res.is_high) pos else pos + 1;
        return ByteDecodeItem.fail(InvalidCharError.init(res.invalid_byte, err_pos));
    }

    /// Decodes the next byte from the back.
    pub fn nextBack(*_): ByteDecodeItem? {
        return _.nthBack(0);
    }

    /// Skips `n` bytes from the back and decodes the next byte from the back.
    pub fn nthBack(*_, n: usize): ByteDecodeItem? {
        const pair = _.iter.nthBack(n) ?? return null;
        const pos = (_.front_pos + _.iter.len()) * 2;
        const res = hexCharsToByte(pair[0], pair[1]);
        if (res.is_ok) {
            return ByteDecodeItem.ok(res.byte);
        }
        const err_pos = if (res.is_high) pos else pos + 1;
        return ByteDecodeItem.fail(InvalidCharError.init(res.invalid_byte, err_pos));
    }

    /// Reads decoded bytes into `buf`, returning count read or the first `InvalidCharError`.
    pub fn read(*_, buf: []u8): HexReadResult {
        let bytes_read: usize = 0;
        while (bytes_read < buf.len) {
            if (item := _.next()) {
                if (item.is_ok) {
                    buf[bytes_read] = item.value;
                    bytes_read += 1;
                } else {
                    return HexReadResult {
                        bytes_read: bytes_read,
                        invalid_err: item.invalid_err,
                        is_ok: false,
                    };
                }
            } else {
                break;
            }
        }
        return HexReadResult {
            bytes_read: bytes_read,
            invalid_err: InvalidCharError.init(0, 0),
            is_ok: true,
        };
    }

    /// Writes all remaining bytes yielded by this iterator into `buf`.
    /// Caller must ensure `buf.len == _.len()`.
    pub fn drainToSlice(*_, buf: []u8): DrainSliceResult {
        let idx: usize = 0;
        while (item := _.next()) {
            if (!item.is_ok) {
                return DrainSliceResult.fail(item.invalid_err);
            }
            if (idx < buf.len) {
                buf[idx] = item.value;
            }
            idx += 1;
        }
        return DrainSliceResult.ok();
    }

    /// Writes all remaining bytes yielded by this iterator into a newly allocated byte slice.
    pub fn drainToVec(*_, alloc: std.mem.Allocator): !DrainVecResult {
        const total = _.len();
        let out = try unsafe { alloc.alloc(u8, total) };
        let idx: usize = 0;
        while (item := _.next()) {
            if (!item.is_ok) {
                unsafe { alloc.free(out); }
                return DrainVecResult {
                    data: "",
                    invalid_err: item.invalid_err,
                    is_ok: false,
                };
            }
            out[idx] = item.value;
            idx += 1;
        }
        return DrainVecResult {
            data: out,
            invalid_err: InvalidCharError.init(0, 0),
            is_ok: true,
        };
    }
}

/// Result of constructing `HexSliceToBytesIter`.
pub struct HexSliceIterCreateResult {
    pub iter: HexSliceToBytesIter,
    pub odd_err: OddLengthStringError,
    pub is_ok: bool,
}

/// Iterator over bytes decoded from a hex string slice.
///
/// Mirrors Rust `hex_conservative::HexSliceToBytesIter<'a>`.
pub struct HexSliceToBytesIter {
    inner: HexToBytesIter,

    /// Constructs a new `HexSliceToBytesIter` from a string slice.
    pub static fn init(s: []const u8): HexSliceIterCreateResult {
        const res = HexToBytesIter.init(s);
        return HexSliceIterCreateResult {
            iter: HexSliceToBytesIter { inner: res.iter },
            odd_err: res.odd_err,
            is_ok: res.is_ok,
        };
    }

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    pub fn next(*_): ByteDecodeItem? {
        return _.inner.next();
    }

    pub fn nth(*_, n: usize): ByteDecodeItem? {
        return _.inner.nth(n);
    }

    pub fn nextBack(*_): ByteDecodeItem? {
        return _.inner.nextBack();
    }

    pub fn nthBack(*_, n: usize): ByteDecodeItem? {
        return _.inner.nthBack(n);
    }

    pub fn read(*_, buf: []u8): HexReadResult {
        return _.inner.read(buf);
    }

    pub fn drainToSlice(*_, buf: []u8): DrainSliceResult {
        return _.inner.drainToSlice(buf);
    }

    pub fn drainToVec(*_, alloc: std.mem.Allocator): !DrainVecResult {
        return _.inner.drainToVec(alloc);
    }
}

/// Iterator over bytes which encodes each byte and yields `[2]HexChar` pairs of hex characters.
///
/// Each call to `next()` consumes one byte and returns `[high_nibble, low_nibble]`.
pub struct BytesToHexIter {
    bytes: []const u8,
    front: usize,
    back: usize,
    table: Table,

    /// Constructs a `BytesToHexIter` yielding hex character pairs in the given `Case`.
    pub static fn init(bytes: []const u8, c: Case): BytesToHexIter {
        return BytesToHexIter {
            bytes: bytes,
            front: 0,
            back: bytes.len,
            table: Table.forCase(c),
        };
    }

    /// Number of remaining bytes to encode.
    pub fn len(): usize {
        return _.back - _.front;
    }

    /// Returns true if no bytes remain.
    pub fn isEmpty(): bool {
        return _.front >= _.back;
    }

    /// Encodes and yields the next byte as `[2]HexChar` from the front.
    pub fn next(*_): ([2]HexChar)? {
        if (_.front >= _.back) return null;
        const b = _.bytes[_.front];
        _.front += 1;
        return _.table.byteToHexChars(b);
    }

    /// Skips `n` bytes from the front and yields the next `[2]HexChar`.
    pub fn nth(*_, n: usize): ([2]HexChar)? {
        if (n >= _.len()) {
            _.front = _.back;
            return null;
        }
        _.front += n;
        return _.next();
    }

    /// Encodes and yields the next byte as `[2]HexChar` from the back.
    pub fn nextBack(*_): ([2]HexChar)? {
        if (_.front >= _.back) return null;
        _.back -= 1;
        return _.table.byteToHexChars(_.bytes[_.back]);
    }

    /// Skips `n` bytes from the back and yields the next `[2]HexChar` from the back.
    pub fn nthBack(*_, n: usize): ([2]HexChar)? {
        if (n >= _.len()) {
            _.back = _.front;
            return null;
        }
        _.back -= n;
        return _.nextBack();
    }
}
