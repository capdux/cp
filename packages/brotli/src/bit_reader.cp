// Bit-level stream reader matching brotli.js `dec/bit_reader.js` (RFC 7932).

const std = @import("std");
import { BrotliInput, BrotliJsError } from "./streams.cp";

pub const BROTLI_READ_SIZE: usize = 4096;
pub const BROTLI_IBUF_SIZE: usize = 2 * BROTLI_READ_SIZE + 32;
pub const BROTLI_IBUF_MASK: usize = 2 * BROTLI_READ_SIZE - 1;

pub const BIT_MASK: [25]u32 = [
    0x000000, 0x000001, 0x000003, 0x000007, 0x00000F,
    0x00001F, 0x00003F, 0x00007F, 0x0000FF, 0x0001FF,
    0x0003FF, 0x0007FF, 0x000FFF, 0x001FFF, 0x003FFF,
    0x007FFF, 0x00FFFF, 0x01FFFF, 0x03FFFF, 0x07FFFF,
    0x0FFFFF, 0x1FFFFF, 0x3FFFFF, 0x7FFFFF, 0xFFFFFF,
];

pub struct BrotliBitReader {
    buf: [BROTLI_IBUF_SIZE]u8 = undefined,
    input: BrotliInput,
    buf_ptr: usize = 0,
    val: u64 = 0,
    bit_pos: u32 = 0,
    bit_end_pos: u32 = 0,
    eos: bool = false,

    pub static fn init(input: BrotliInput): BrotliBitReader ! BrotliJsError {
        let br = BrotliBitReader{
            .input = input,
            .buf_ptr = 0,
            .val = 0,
            .bit_pos = 0,
            .bit_end_pos = 0,
            .eos = false,
        };
        @memset(&br.buf, 0);
        try br.readMoreInput();
        br.fillBitWindow();
        return br;
    }

    pub fn readMoreInput(*_): void ! BrotliJsError {
        if (_.bit_end_pos > 256) return;
        if (_.eos) {
            if (_.bit_pos > _.bit_end_pos) {
                return BrotliJsError.UnexpectedEof;
            }
            return;
        }
        const dst = _.buf_ptr;
        const bytes_read = _.input.read(&_.buf, dst, BROTLI_READ_SIZE);
        if (bytes_read < BROTLI_READ_SIZE) {
            _.eos = true;
            // Zero-pad slack bytes after end of stream
            let p: usize = 0;
            while (p < 32 and dst + bytes_read + p < BROTLI_IBUF_SIZE) {
                _.buf[dst + bytes_read + p] = 0;
                p += 1;
            }
        }
        if (dst == 0) {
            // Mirror tail into slack area if needed
            let p: usize = 0;
            while (p < 32) {
                _.buf[2 * BROTLI_READ_SIZE + p] = _.buf[p];
                p += 1;
            }
        }
        _.buf_ptr = (_.buf_ptr + BROTLI_READ_SIZE) & BROTLI_IBUF_MASK;
        _.bit_end_pos += @as(u32, @intCast(bytes_read)) << 3;
    }

    pub fn fillBitWindow(*_) {
        while (_.bit_pos >= 8) {
            _.val >>= 8;
            const next_byte_idx = ((_.bit_pos >> 3) + 7) & BROTLI_IBUF_MASK;
            _.val |= @as(u64, _.buf[next_byte_idx]) << 56;
            _.bit_pos -= 8;
            _.bit_end_pos = if (_.bit_end_pos >= 8) _.bit_end_pos - 8 else 0;
        }
    }

    /// Simple direct byte-cursor bit reader variant for single-buffer decoding.
    pub fn peekBits(n_bits: u5): u32 {
        const shift: u6 = @intCast(_.bit_pos & 63);
        const mask: u64 = (@as(u64, 1) << n_bits) - 1;
        return @intCast((_.val >> shift) & mask);
    }

    pub fn dropBits(*_, n_bits: u32) {
        _.bit_pos += n_bits;
    }

    pub fn readBits(*_, n_bits: u5): u32 {
        if (n_bits == 0) return 0;
        const v = _.peekBits(n_bits);
        _.bit_pos += @as(u32, n_bits);
        return v;
    }

    pub fn checkEndOfStream(): bool {
        return _.eos and _.bit_pos >= _.bit_end_pos;
    }
}

/// Lightweight zero-copy slice bit reader for RFC 7932 streams.
pub struct SliceBitReader {
    data: []const u8,
    byte_pos: usize = 0,
    bit_buf: u64 = 0,
    bit_count: u32 = 0,

    pub static fn init(data: []const u8): SliceBitReader {
        let r = SliceBitReader{ .data = data };
        r.refill();
        return r;
    }

    pub fn refill(*_) {
        while (_.bit_count <= 56 and _.byte_pos < _.data.len) {
            _.bit_buf |= @as(u64, _.data[_.byte_pos]) << @as(u6, @intCast(_.bit_count));
            _.byte_pos += 1;
            _.bit_count += 8;
        }
    }

    pub fn availableBits(): usize {
        return @as(usize, _.bit_count) + (_.data.len - _.byte_pos) * 8;
    }

    pub fn peekBits(*_, n: u5): u32 {
        if (_.bit_count < @as(u32, n)) _.refill();
        if (n == 0) return 0;
        const mask: u64 = (@as(u64, 1) << n) - 1;
        return @intCast(_.bit_buf & mask);
    }

    pub fn dropBits(*_, n: u32): void ! BrotliJsError {
        if (n == 0) return;
        if (_.bit_count < n) _.refill();
        if (_.bit_count < n) return BrotliJsError.UnexpectedEof;
        _.bit_buf >>= @as(u6, @intCast(n));
        _.bit_count -= n;
    }

    pub fn readBits(*_, n: u5): u32 ! BrotliJsError {
        if (n == 0) return 0;
        if (_.bit_count < @as(u32, n)) _.refill();
        if (_.bit_count < @as(u32, n)) return BrotliJsError.UnexpectedEof;
        const mask: u64 = (@as(u64, 1) << n) - 1;
        const val: u32 = @intCast(_.bit_buf & mask);
        _.bit_buf >>= @as(u6, @intCast(n));
        _.bit_count -= @as(u32, n);
        return val;
    }

    pub fn alignToByte(*_): void ! BrotliJsError {
        const rem = _.bit_count & 7;
        if (rem != 0) {
            const pad = try _.readBits(@intCast(rem));
            if (pad != 0) return BrotliJsError.InvalidMetaBlock;
        }
    }

    pub fn copyBytes(*_, dst: []u8): void ! BrotliJsError {
        try _.alignToByte();
        let out_pos: usize = 0;
        while (out_pos < dst.len and _.bit_count >= 8) {
            dst[out_pos] = @intCast(_.bit_buf & 0xFF);
            _.bit_buf >>= 8;
            _.bit_count -= 8;
            out_pos += 1;
        }
        const need = dst.len - out_pos;
        if (need > 0) {
            if (_.byte_pos + need > _.data.len) return BrotliJsError.UnexpectedEof;
            @memcpy(dst[out_pos..], _.data[_.byte_pos .. _.byte_pos + need]);
            _.byte_pos += need;
        }
        _.refill();
    }
}
