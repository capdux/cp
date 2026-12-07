// LSB-first DEFLATE bit reader and bit writer.
// Ported 1:1 from `crates.io/libflate@2.3.2` (`src/bit.rs`).

const std = @import("std");
import { FlateError, ByteReader, ByteWriter } from "./error.cp";

/// LSB-first bit writer wrapping a `ByteWriter`.
pub struct BitWriter {
    inner: ByteWriter;
    buf: u32;
    end: u8;

    /// Creates a new `BitWriter` wrapping `inner`.
    pub static fn new(inner: ByteWriter): BitWriter {
        return BitWriter {
            inner: inner,
            buf: 0,
            end: 0,
        };
    }

    /// Releases the underlying `ByteWriter`.
    pub fn deinit(*_) {
        _.inner.deinit();
    }

    /// Writes a single bit (`true` = 1, `false` = 0).
    pub fn writeBit(*_, bit: bool): FlateError {
        const val: u16 = if (bit) 1 else 0;
        return _.writeBits(1, val);
    }

    /// Writes the lower `bitwidth` bits (`0..15`) of `bits` in LSB-first order.
    pub fn writeBits(*_, bitwidth: u8, bits: u16): FlateError {
        std.debug.assert(bitwidth < 16);
        std.debug.assert(@as(u16, _.end) + @as(u16, bitwidth) <= 32);
        const shift: u5 = @as(u5, @intCast(_.end));
        _.buf |= @as(u32, bits) << shift;
        _.end += bitwidth;
        return _.flushIfNeeded();
    }

    /// Flushes any remaining partial byte (zero-padded to byte boundary) to the inner writer.
    pub fn flush(*_): FlateError {
        while (_.end > 0) {
            const b: u8 = @as(u8, @truncate(_.buf));
            const err = _.inner.writeByte(b);
            if (err.isErr()) return err;
            _.buf >>= 8;
            if (_.end >= 8) {
                _.end -= 8;
            } else {
                _.end = 0;
            }
        }
        return _.inner.flush();
    }

    fn flushIfNeeded(*_): FlateError {
        if (_.end >= 16) {
            const lo: u8 = @as(u8, @truncate(_.buf));
            const hi: u8 = @as(u8, @truncate(_.buf >> 8));
            const pair: [2]u8 = [lo, hi];
            const err = _.inner.writeAll(pair[0..2]);
            if (err.isErr()) return err;
            _.end -= 16;
            _.buf >>= 16;
        }
        return FlateError.ok();
    }

    /// Writes raw aligned bytes directly to the underlying writer.
    pub fn writeRawBytes(*_, data: []const u8): FlateError {
        return _.inner.writeAll(data);
    }

    /// Returns a read-only view of the underlying output bytes.
    pub fn asSlice(): []const u8 {
        return _.inner.asSlice();
    }

    /// Returns a pointer to the inner `ByteWriter`.
    pub fn asInnerMut(*_): *ByteWriter {
        return &_.inner;
    }

    /// Consumes and returns the inner `ByteWriter`.
    pub fn intoInner(): ByteWriter {
        return _.inner;
    }
}

/// Snapshot of `BitReader` bit-buffer state for transactional rollback.
pub struct BitReaderState {
    last_read: u32;
    offset: u8;
}

/// Result of reading `u16` bits from `BitReader`.
pub struct ReadBitsResult {
    value: u16;
    err: FlateError;

    pub static fn ok(v: u16): ReadBitsResult {
        return ReadBitsResult { value: v, err: FlateError.ok() };
    }

    pub static fn fail(err: FlateError): ReadBitsResult {
        return ReadBitsResult { value: 0, err: err };
    }

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn isErr(): bool {
        return _.err.isErr();
    }
}

/// LSB-first bit reader wrapping a `ByteReader`.
pub struct BitReader {
    inner: ByteReader;
    last_read: u32;
    offset: u8;
    last_err: FlateError;

    /// Creates a new `BitReader` wrapping `inner`.
    pub static fn new(inner: ByteReader): BitReader {
        return BitReader {
            inner: inner,
            last_read: 0,
            offset: 32,
            last_err: FlateError.ok(),
        };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    /// Records a deferred error (checked via `checkLastError()`).
    pub fn setLastError(*_, err: FlateError) {
        _.last_err = err;
    }

    /// Returns and clears any deferred error.
    pub fn checkLastError(*_): FlateError {
        const e = _.last_err;
        _.last_err = FlateError.ok();
        return e;
    }

    /// Reads a single bit as `bool` (in `value != 0`).
    pub fn readBit(*_): ReadBitsResult {
        return _.readBits(1);
    }

    /// Reads `bitwidth` bits (`0..16`) and checks for errors.
    pub fn readBits(*_, bitwidth: u8): ReadBitsResult {
        const v = _.readBitsUnchecked(bitwidth);
        const err = _.checkLastError();
        if (err.isErr()) return ReadBitsResult.fail(err);
        return ReadBitsResult.ok(v);
    }

    /// Reads `bitwidth` bits without immediately checking `last_err`.
    pub fn readBitsUnchecked(*_, bitwidth: u8): u16 {
        const bits = _.peekBitsUnchecked(bitwidth);
        _.skipBits(bitwidth);
        return bits;
    }

    /// Peeks `bitwidth` bits (`0..16`) without advancing the bit cursor.
    pub fn peekBitsUnchecked(*_, bitwidth: u8): u16 {
        std.debug.assert(bitwidth <= 16);
        while (32 < @as(u16, _.offset) + @as(u16, bitwidth)) {
            if (_.last_err.isErr()) {
                return 0;
            }
            const err = _.fillNextU8();
            if (err.isErr()) {
                _.last_err = err;
                return 0;
            }
        }
        if (bitwidth == 0) return 0;
        const shift: u5 = @as(u5, @intCast(_.offset & 31));
        const shifted: u32 = _.last_read >> shift;
        const mask: u32 = (@as(u32, 1) << @as(u5, @intCast(bitwidth))) - 1;
        return @as(u16, @truncate(shifted & mask));
    }

    /// Advances the bit cursor by `bitwidth` bits.
    pub fn skipBits(*_, bitwidth: u8) {
        if (_.last_err.isErr()) return;
        _.offset += bitwidth;
    }

    fn fillNextU8(*_): FlateError {
        let b: u8 = 0;
        const err = _.inner.readByte(&b);
        if (err.isErr()) return err;
        _.offset -= 8;
        _.last_read >>= 8;
        _.last_read |= @as(u32, b) << 24;
        return FlateError.ok();
    }

    /// Discards any remaining bits in the current byte (aligns to next byte boundary).
    pub fn reset(*_) {
        _.offset = 32;
        _.last_read = 0;
        _.last_err = FlateError.ok();
    }

    /// Captures the current bit-buffer state for rollback.
    pub fn state(): BitReaderState {
        return BitReaderState {
            last_read: _.last_read,
            offset: _.offset,
        };
    }

    /// Restores a previously captured `BitReaderState`.
    pub fn restoreState(*_, st: BitReaderState) {
        _.last_read = st.last_read;
        _.offset = st.offset;
        _.last_err = FlateError.ok();
    }

    /// Returns a mutable pointer to the inner `ByteReader`.
    pub fn asInnerMut(*_): *ByteReader {
        return &_.inner;
    }
}
