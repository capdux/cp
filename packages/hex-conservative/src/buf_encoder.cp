// packages/hex-conservative/src/buf_encoder.cp
// 1:1 port of hex-conservative 1.3.0 `src/buf_encoder.rs`

import { Case, Table } from "./table.cp";

/// Maximum stack buffer capacity for `BufEncoder` (matches Rust's `BufEncoder::<1024>`).
pub const MAX_BUF_ENCODER_CAP: usize = 1024;

/// Hex-encodes bytes into a fixed-capacity stack buffer.
///
/// This is an important building block for fast hex-encoding. The configured capacity `cap`
/// must be an even number `<= MAX_BUF_ENCODER_CAP` since each byte is encoded as two hex characters.
pub struct BufEncoder {
    buf: [MAX_BUF_ENCODER_CAP]u8,
    len_bytes: usize,
    cap_bytes: usize,
    table: Table,

    /// Creates an empty `BufEncoder` with the full 1024-byte capacity in the given case.
    pub static fn init(c: Case): BufEncoder {
        return BufEncoder {
            buf: [0; MAX_BUF_ENCODER_CAP],
            len_bytes: 0,
            cap_bytes: MAX_BUF_ENCODER_CAP,
            table: Table.forCase(c),
        };
    }

    /// Creates an empty `BufEncoder` with a custom even capacity `cap <= MAX_BUF_ENCODER_CAP`.
    /// Returns `null` if `cap` is odd or exceeds `MAX_BUF_ENCODER_CAP`.
    pub static fn initWithCap(cap: usize, c: Case): BufEncoder? {
        if ((cap % 2) != 0 || cap > MAX_BUF_ENCODER_CAP) {
            return null;
        }
        return BufEncoder {
            buf: [0; MAX_BUF_ENCODER_CAP],
            len_bytes: 0,
            cap_bytes: cap,
            table: Table.forCase(c),
        };
    }

    /// Creates a default `BufEncoder` (`Case.Lower`, capacity 1024).
    pub static fn defaultEncoder(): BufEncoder {
        return BufEncoder.init(Case.Lower);
    }

    /// Encodes `byte` as hex and appends it to the buffer.
    /// Returns `false` if the buffer does not have space for 2 more hex characters.
    pub fn putByte(*_, byte: u8): bool {
        if (_.len_bytes + 2 > _.cap_bytes) {
            return false;
        }
        const pair = _.table.byteToBytes(byte);
        _.buf[_.len_bytes] = pair[0];
        _.buf[_.len_bytes + 1] = pair[1];
        _.len_bytes += 2;
        return true;
    }

    /// Encodes all `bytes` as hex and appends them to the buffer.
    /// Returns `false` if `bytes.len > _.spaceRemaining()`.
    pub fn putBytes(*_, bytes: []const u8): bool {
        if (bytes.len > _.spaceRemaining()) {
            return false;
        }
        let i: usize = 0;
        while (i < bytes.len) {
            const pair = _.table.byteToBytes(bytes[i]);
            _.buf[_.len_bytes] = pair[0];
            _.buf[_.len_bytes + 1] = pair[1];
            _.len_bytes += 2;
            i += 1;
        }
        return true;
    }

    /// Encodes `bytes` in reverse order into the buffer (used by backward hex display).
    pub fn putBytesRev(*_, bytes: []const u8): bool {
        if (bytes.len > _.spaceRemaining()) {
            return false;
        }
        let i: usize = bytes.len;
        while (i > 0) {
            i -= 1;
            const pair = _.table.byteToBytes(bytes[i]);
            _.buf[_.len_bytes] = pair[0];
            _.buf[_.len_bytes + 1] = pair[1];
            _.len_bytes += 2;
        }
        return true;
    }

    /// Encodes as many `bytes` as fit into the buffer as hex and returns the unwritten remainder.
    ///
    /// Returns an empty slice if all bytes were written.
    pub fn putBytesMin(*_, bytes: []const u8): []const u8 {
        const rem = _.spaceRemaining();
        const to_write = if (rem < bytes.len) rem else bytes.len;
        * = _.putBytes(bytes[0..to_write]);
        return bytes[to_write..];
    }

    /// Returns true if no more bytes can be written into the buffer.
    pub fn isFull(): bool {
        return _.len_bytes >= _.cap_bytes;
    }

    /// Returns the written hex characters as a byte slice.
    pub fn asStr(): []const u8 {
        return _.buf[0.._.len_bytes];
    }

    /// Returns the current length in hex characters.
    pub fn len(): usize {
        return _.len_bytes;
    }

    /// Returns the configured capacity in hex characters.
    pub fn capacity(): usize {
        return _.cap_bytes;
    }

    /// Resets the buffer to become empty.
    pub fn clear(*_) {
        _.len_bytes = 0;
    }

    /// How many raw input bytes can still be written to this buffer.
    ///
    /// Note that this returns the number of bytes before encoding, not number of hex digits.
    pub fn spaceRemaining(): usize {
        return (_.cap_bytes - _.len_bytes) / 2;
    }

    /// Writes up to `max_count` copies of the UTF-8 filler bytes into the buffer.
    /// Returns the number of copies written.
    pub fn putFiller(*_, filler_utf8: []const u8, max_count: usize): usize {
        if (filler_utf8.len == 0) return 0;
        const remaining_cap = _.cap_bytes - _.len_bytes;
        const max_cap = remaining_cap / filler_utf8.len;
        const to_write = if (max_cap < max_count) max_cap else max_count;
        let i: usize = 0;
        while (i < to_write) {
            let j: usize = 0;
            while (j < filler_utf8.len) {
                _.buf[_.len_bytes] = filler_utf8[j];
                _.len_bytes += 1;
                j += 1;
            }
            i += 1;
        }
        return to_write;
    }

    /// Writes up to `max_count` copies of a single ASCII filler byte.
    pub fn putFillerByte(*_, filler: u8, max_count: usize): usize {
        const remaining_cap = _.cap_bytes - _.len_bytes;
        const to_write = if (remaining_cap < max_count) remaining_cap else max_count;
        let i: usize = 0;
        while (i < to_write) {
            _.buf[_.len_bytes] = filler;
            _.len_bytes += 1;
            i += 1;
        }
        return to_write;
    }

    /// Equality comparison with another `BufEncoder`.
    pub fn eq(other: BufEncoder): bool {
        if (!_.table.eq(other.table)) return false;
        if (_.len_bytes != other.len_bytes) return false;
        let i: usize = 0;
        while (i < _.len_bytes) {
            if (_.buf[i] != other.buf[i]) return false;
            i += 1;
        }
        return true;
    }
}
