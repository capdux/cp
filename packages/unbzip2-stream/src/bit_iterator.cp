// Streaming MSB-first bit reader for unbzip2-stream (ported from lib/bit_iterator.js)
const std = @import("std");

const BITMASK: [9]u32 = [0, 0x01, 0x03, 0x07, 0x0F, 0x1F, 0x3F, 0x7F, 0xFF];

pub const BitError = error{
    UnexpectedEof,
    OutOfMemory,
};

pub struct BitIterator {
    allocator: std.mem.Allocator,
    chunks: std.ArrayList([]u8),
    chunk_idx: usize,
    byte_pos: usize,
    bit_pos: u4,
    bytes_read: usize,
    total_bytes: usize,

    pub static fn init(allocator: std.mem.Allocator): BitIterator {
        return BitIterator{
            allocator: allocator,
            chunks: .empty,
            chunk_idx: 0,
            byte_pos: 0,
            bit_pos: 0,
            bytes_read: 0,
            total_bytes: 0,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.chunks.items.len) {
            unsafe { _.allocator.free(_.chunks.items[i]); }
        }
        _.chunks.deinit(_.allocator);
    }

    pub fn pushChunk(*_, data: []const u8): BitError!void {
        if (data.len == 0) return;
        const copy = unsafe { _.allocator.dupe(u8, data) } catch return err.OutOfMemory;
        _.chunks.append(_.allocator, copy) catch {
            unsafe { _.allocator.free(copy); }
            return err.OutOfMemory;
        };
        _.total_bytes += data.len;
    }

    pub fn availableBytes(): usize {
        if (_.total_bytes <= _.bytes_read) return 0;
        return _.total_bytes - _.bytes_read;
    }

    pub fn alignByte(*_) {
        if (_.bit_pos != 0) {
            _.bit_pos = 0;
            _.byte_pos += 1;
        }
    }

    pub fn readBits(*_, n_bits: u6): BitError!u32 {
        let n: u6 = n_bits;
        let result: u32 = 0;
        while (n > 0) {
            while (_.chunk_idx < _.chunks.items.len && _.byte_pos >= _.chunks.items[_.chunk_idx].len) {
                _.byte_pos = 0;
                _.chunk_idx += 1;
            }
            if (_.chunk_idx >= _.chunks.items.len) {
                return err.UnexpectedEof;
            }
            const cur = _.chunks.items[_.chunk_idx][_.byte_pos];
            const left: u6 = (8 - (_.bit_pos as u6));
            if (_.bit_pos == 0) {
                _.bytes_read += 1;
            }
            if (n >= left) {
                const sh: u5 = left as u5;
                result = (result << sh) | (BITMASK[left as usize] & (cur as u32));
                _.bit_pos = 0;
                _.byte_pos += 1;
                n -= left;
            } else {
                const sh_n: u5 = n as u5;
                const rem: u5 = (8 - n - (_.bit_pos as u6)) as u5;
                const extracted = ((cur as u32) >> rem) & BITMASK[n as usize];
                result = (result << sh_n) | extracted;
                _.bit_pos += n as u4;
                n = 0;
            }
        }
        return result;
    }
}
