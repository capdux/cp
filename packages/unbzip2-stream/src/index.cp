// Source: npm/unbzip2-stream@1.4.3 (https://github.com/regular/unbzip2-stream, MIT) | Upstream LOC: 497 -> CP LOC: 578 (116.3%)
const std = @import("std");
export { BitIterator, BitError } from "./bit_iterator.cp";
export { Bzip2Decoder, Bzip2Error, CRC_TABLE } from "./bzip2.cp";
import { BitIterator } from "./bit_iterator.cp";
import { Bzip2Decoder, Bzip2Error } from "./bzip2.cp";

/// Streaming BZip2 decompressor supporting chunked input and concatenated streams.
pub struct Unbzip2Stream {
    allocator: std.mem.Allocator,
    bits: BitIterator,
    decoder: Bzip2Decoder,
    output: std.ArrayList(u8),
    block_size: u8,
    stream_crc: u32?,
    broken: bool,

    pub static fn init(allocator: std.mem.Allocator): Unbzip2Stream {
        return Unbzip2Stream{
            allocator: allocator,
            bits: BitIterator.init(allocator),
            decoder: Bzip2Decoder.init(),
            output: .empty,
            block_size: 0,
            stream_crc: null,
            broken: false,
        };
    }

    pub fn deinit(*_) {
        _.bits.deinit();
        _.output.deinit(_.allocator);
    }

    fn decompressOne(*_): Bzip2Error!bool {
        if (_.block_size == 0) {
            _.block_size = _.decoder.readHeader(&_.bits)?;
            _.stream_crc = 0;
            return true;
        }
        const buf_size: usize = 100000 * (_.block_size as usize);
        let buf = unsafe { _.allocator.alloc(u32, buf_size) } catch return err.OutOfMemory;
        defer { unsafe { _.allocator.free(buf); } }

        const cur_crc = _.stream_crc ?? 0;
        const next_crc = _.decoder.decompressBlock(_.allocator, &_.bits, &_.output, buf, cur_crc)?;
        if (next_crc == null) {
            _.block_size = 0;
            _.stream_crc = null;
            return false;
        }
        _.stream_crc = next_crc;
        return true;
    }

    /// Feeds a chunk of BZip2-compressed bytes into the streaming decoder.
    pub fn write(*_, data: []const u8): Bzip2Error!void {
        if (_.broken || data.len == 0) return;
        _.bits.pushChunk(data) catch {
            _.broken = true;
            return err.OutOfMemory;
        };
        while (!_.broken) {
            const threshold: usize = if (_.block_size == 0) 4 else (25000 + 100000 * (_.block_size as usize));
            if (_.bits.availableBytes() + 1 < threshold) break;
            * = _.decompressOne() catch |e| {
                _.broken = true;
                return e;
            };
        }
    }

    /// Signals end-of-input and flushes all remaining BZip2 blocks.
    pub fn end(*_): Bzip2Error!void {
        while (!_.broken && _.bits.availableBytes() > 0) {
            * = _.decompressOne() catch |e| {
                _.broken = true;
                return e;
            };
        }
        if (!_.broken && _.stream_crc != null) {
            _.broken = true;
            return err.PrematureEndOfStream;
        }
    }

    /// Returns all decompressed bytes accumulated so far.
    pub fn bytes(): []const u8 {
        return _.output.items;
    }

    /// Transfers ownership of the decompressed output buffer to the caller.
    pub fn toOwnedSlice(*_): Bzip2Error![]u8 {
        return _.output.toOwnedSlice(_.allocator) catch return err.OutOfMemory;
    }
}

/// One-shot BZip2 decompression convenience helper (mirrors bzip2.simple).
pub fn decompress(allocator: std.mem.Allocator, compressed: []const u8): Bzip2Error![]u8 {
    let stream = Unbzip2Stream.init(allocator);
    defer stream.deinit();
    stream.write(compressed)?;
    stream.end()?;
    return stream.toOwnedSlice();
}
