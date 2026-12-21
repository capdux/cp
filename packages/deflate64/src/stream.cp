import { OwnedBytes } from "cap:col";
// deflate64/src/stream.cp — Streaming Deflate64Decoder reader over a byte slice.
// Ported 1:1 from crates.io/deflate64@0.1.12 `src/stream.rs`.

import { InflaterManaged } from "./inflater_managed.cp";

/// Error set returned by `Deflate64Decoder`.
pub const Deflate64Error = error {
    InvalidDeflate64,
    OutOfMemory,
};

/// Result of a full decompression helper (`decodeAll`).
pub struct DecodedBuffer {
    /// Decompressed output bytes.
    pub data: std.ArrayList(u8),
    /// Allocator owning `data`.
    pub allocator: std.mem.Allocator,

    /// Releases the owned output buffer.
    pub fn deinit(*_) {
        _.data.deinit(_.allocator);
    }

    /// Returns the decompressed bytes as a read-only slice.
    pub fn asSlice(): []const u8 {
        return _.data.items;
    }
}

/// Streaming reader that decompresses Deflate64 data from a byte slice (`Deflate64Decoder<R>`).
///
/// Allocates `InflaterManaged` on the heap (avoiding a 128 KiB stack frame) and
/// provides `read`, `readToEnd`, `getRef`, and `intoInner` methods matching upstream `stream.rs`.
pub struct Deflate64Decoder {
    /// Remaining compressed input slice.
    pub inner: []const u8,
    /// Heap-allocated `InflaterManaged` state machine.
    pub inflater: *InflaterManaged,
    /// Allocator owning `inflater`.
    pub allocator: std.mem.Allocator,

    /// Creates a new `Deflate64Decoder` reading from `compressed_input`.
    pub static fn new(allocator: std.mem.Allocator, compressed_input: []const u8): !Deflate64Decoder {
        const inf = try InflaterManaged.newHeap(allocator);
        return Deflate64Decoder {
            inner: compressed_input,
            inflater: inf,
            allocator: allocator,
        };
    }

    /// Creates a new `Deflate64Decoder` with an explicit uncompressed byte limit.
    pub static fn withUncompressedSize(
        allocator: std.mem.Allocator,
        compressed_input: []const u8,
        limit_size: usize,
    ): !Deflate64Decoder {
        const inf = try InflaterManaged.withUncompressedSizeHeap(allocator, limit_size);
        return Deflate64Decoder {
            inner: compressed_input,
            inflater: inf,
            allocator: allocator,
        };
    }

    /// Frees the heap-allocated `InflaterManaged`.
    pub fn deinit(*_) {
        unsafe { _.allocator.destroy(_.inflater); }
    }

    /// Returns the remaining unconsumed input slice (`Deflate64Decoder::into_inner`).
    pub fn intoInner(): []const u8 {
        return _.inner;
    }

    /// Returns a reference to the remaining unconsumed input slice (`Deflate64Decoder::get_ref`).
    pub fn getRef(): []const u8 {
        return _.inner;
    }

    /// Reads decompressed bytes into `buf`, returning the number of bytes written (`0` at EOF).
    ///
    /// Mirrors `impl<R: BufRead> Read for Deflate64Decoder<R>`.
    pub fn read(*_, buf: []u8): Deflate64Error!usize {
        if (buf.len == 0) {
            return 0;
        }
        while (true) {
            const eof = _.inner.len == 0;
            const res = _.inflater.inflate(_.inner, buf);
            _.inner = _.inner[res.bytes_consumed..];

            if (res.data_error) {
                return Deflate64Error.InvalidDeflate64;
            }

            if (res.bytes_written == 0 && !eof && !_.inflater.finished()) {
                continue;
            }

            return res.bytes_written;
        }
    }

    /// Decompresses all remaining data into an owned `DecodedBuffer`.
    pub fn readToEnd(*_, out_alloc: std.mem.Allocator): Deflate64Error!DecodedBuffer {
        let out = OwnedBytes.init(out_alloc);
        let chunk: [4096]u8 = std.mem.zeroes([4096]u8);
        while (true) {
            const n = try _.read(&chunk);
            if (n == 0) {
                break;
            }
            out.appendSlice(chunk[0..n]) catch return Deflate64Error.OutOfMemory;
        }
        return DecodedBuffer {
            data: out,
            allocator: out_alloc,
        };
    }
}

/// Convenience one-shot helper that decompresses an entire Deflate64 buffer.
pub fn decodeAll(allocator: std.mem.Allocator, compressed_input: []const u8): Deflate64Error!DecodedBuffer {
    let decoder = Deflate64Decoder.new(allocator, compressed_input) catch return Deflate64Error.OutOfMemory;
    defer decoder.deinit();
    return try decoder.readToEnd(allocator);
}
