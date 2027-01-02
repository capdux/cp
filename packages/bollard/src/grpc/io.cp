// BuildKit gRPC stream I/O utilities: chunked reader streams, async-read adapters,
// and tar/local-directory export writers.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/io/mod.rs`, `reader_stream.rs`, and `into_async_read.rs`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import { GrpcError, GrpcErrorKind } from "./error.cp";

pub const DEFAULT_READER_CHUNK_SIZE: usize = 32 * 1024;
pub const MAX_GRPC_FRAME_CHUNK_SIZE: usize = 1024 * 1024;

/// A single chunk yielded by a BuildKit byte stream.
pub struct StreamChunk {
    pub bytes: []u8,
    pub eof: bool,

    pub static fn data(alloc: std.mem.Allocator, slice: []const u8): !StreamChunk {
        return StreamChunk {
            bytes: try unsafe { alloc.dupe(u8, slice) },
            eof: false,
        };
    }

    pub static fn end(): StreamChunk {
        return StreamChunk {
            bytes: [],
            eof: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bytes.len > 0) {
            unsafe { alloc.free(_.bytes); }
            _.bytes = [];
        }
    }
}

/// Adapts a byte buffer or file into fixed-size chunks for gRPC streaming (`ReaderStream`).
pub struct ReaderStream {
    pub source: []const u8,
    pub offset: usize,
    pub chunk_size: usize,

    pub static fn init(source: []const u8, chunk_size: usize): ReaderStream {
        const cs = if (chunk_size == 0) DEFAULT_READER_CHUNK_SIZE else chunk_size;
        return ReaderStream {
            source: source,
            offset: 0,
            chunk_size: cs,
        };
    }

    pub fn remaining(): usize {
        return _.source.len - _.offset;
    }

    pub fn nextChunk(*_): ([]const u8)? {
        if (_.offset >= _.source.len) return null;
        const avail = _.source.len - _.offset;
        const take = if (avail < _.chunk_size) avail else _.chunk_size;
        const slice = _.source[_.offset .. _.offset + take];
        _.offset += take;
        return slice;
    }

    pub fn reset(*_) {
        _.offset = 0;
    }
}

/// Adapts a queue of incoming gRPC byte chunks into a contiguous `read(dest)` byte stream (`IntoAsyncRead`).
pub struct IntoAsyncRead {
    pub chunks: ManagedVec<[]u8>,
    pub chunk_idx: usize,
    pub byte_offset: usize,
    pub total_bytes_read: usize,
    pub closed: bool,

    pub static fn init(): IntoAsyncRead {
        return IntoAsyncRead {
            chunks: ManagedVec<[]u8>.init(std.heap.page_allocator),
            chunk_idx: 0,
            byte_offset: 0,
            total_bytes_read: 0,
            closed: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.chunks.items.len) {
            unsafe { alloc.free(_.chunks.items[i]); }
            i += 1;
        }
        _.chunks.deinit();
    }

    pub fn pushChunk(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        if (data.len == 0) return;
        if (_.chunks.buf.len == 0) _.chunks.alloc = alloc;
        try _.chunks.push(try unsafe { alloc.dupe(u8, data) });
    }

    pub fn markClosed(*_) {
        _.closed = true;
    }

    pub fn bufferedBytes(): usize {
        let total: usize = 0;
        let i = _.chunk_idx;
        while (i < _.chunks.items.len) {
            const len = _.chunks.items[i].len;
            if (i == _.chunk_idx) {
                total += len - _.byte_offset;
            } else {
                total += len;
            }
            i += 1;
        }
        return total;
    }

    /// Read up to `dest.len` bytes from queued chunks into `dest`.
    pub fn read(*_, dest: []u8): usize {
        if (dest.len == 0) return 0;
        let written: usize = 0;
        while (written < dest.len && _.chunk_idx < _.chunks.items.len) {
            const cur = _.chunks.items[_.chunk_idx];
            const avail = cur.len - _.byte_offset;
            const need = dest.len - written;
            const take = if (avail < need) avail else need;
            @memcpy(dest[written .. written + take], cur[_.byte_offset .. _.byte_offset + take]);
            written += take;
            _.byte_offset += take;
            _.total_bytes_read += take;
            if (_.byte_offset >= cur.len) {
                _.chunk_idx += 1;
                _.byte_offset = 0;
            }
        }
        return written;
    }

    /// Drain all currently buffered bytes into a single contiguous slice.
    pub fn readAllAlloc(*_, alloc: std.mem.Allocator): ![]u8 {
        const total = _.bufferedBytes();
        const out = try unsafe { alloc.alloc(u8, total) };
        const n = _.read(out);
        return out[0..n];
    }
}

/// Sink for receiving exported tarballs from BuildKit `FileSend` gRPC streams.
pub struct TarExportSink {
    pub dest_path: ([]const u8)?,
    pub buffer: OwnedBytes,
    pub bytes_written: u64,
    pub finalized: bool,

    pub static fn inMemory(): TarExportSink {
        return TarExportSink {
            dest_path: null,
            buffer: OwnedBytes.init(std.heap.page_allocator),
            bytes_written: 0,
            finalized: false,
        };
    }

    pub static fn toFile(dest_path: []const u8): TarExportSink {
        return TarExportSink {
            dest_path: dest_path,
            buffer: OwnedBytes.init(std.heap.page_allocator),
            bytes_written: 0,
            finalized: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.buffer.deinit();
    }

    pub fn writeChunk(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        if (_.finalized) return;
        if (_.buffer.buf.len == 0) _.buffer.alloc = alloc;
        try _.buffer.appendSlice(data);
        _.bytes_written += u64(data.len);
    }

    /// Flush buffered tarball bytes to `dest_path` if configured.
    pub fn finalize(*_): GrpcError {
        if (_.finalized) return GrpcError.ok();
        _.finalized = true;
        if (path := _.dest_path) {
            let file = std.fs.cwd().createFile(path, .{}) catch {
                return GrpcError.exportError("failed to create export tar file");
            };
            defer file.close();
            file.writeAll(_.buffer.items) catch {
                return GrpcError.exportError("failed to write export tar file");
            };
        }
        return GrpcError.ok();
    }
}

/// Envelope for gRPC HTTP/2 length-prefixed framing (`[compressed: u8, length: u32 BE, payload...]`).
pub struct GrpcFrameHeader {
    pub compressed: bool,
    pub length: u32,

    pub const SIZE: usize = 5;

    pub fn encode(out: *[5]u8) {
        out[0] = if (_.compressed) 1 else 0;
        out[1] = u8((_.length >> 24) & 0xFF);
        out[2] = u8((_.length >> 16) & 0xFF);
        out[3] = u8((_.length >> 8) & 0xFF);
        out[4] = u8(_.length & 0xFF);
    }

    pub static fn decode(buf: []const u8): GrpcFrameHeader? {
        if (buf.len < 5) return null;
        if (buf[0] > 1) return null;
        const len: u32 = (u32(buf[1]) << 24) |
            (u32(buf[2]) << 16) |
            (u32(buf[3]) << 8) |
            u32(buf[4]);
        return GrpcFrameHeader {
            compressed: buf[0] == 1,
            length: len,
        };
    }
}

/// Encode a protobuf payload into a 5-byte length-prefixed gRPC frame.
pub fn encodeGrpcFrameAlloc(alloc: std.mem.Allocator, compressed: bool, payload: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, 5 + payload.len) };
    const hdr = GrpcFrameHeader {
        compressed: compressed,
        length: u32(payload.len),
    };
    let hbuf: [5]u8 = undefined;
    hdr.encode(&hbuf);
    @memcpy(out[0..5], hbuf[0..5]);
    if (payload.len > 0) {
        @memcpy(out[5..], payload);
    }
    return out;
}

/// Validate a relative export path to prevent directory traversal (`..` or absolute paths).
pub fn isSafeRelativeExportPath(rel_path: []const u8): bool {
    if (rel_path.len == 0) return false;
    if (rel_path[0] == '/' || rel_path[0] == '\\') return false;
    let iter = std.mem.splitScalar(u8, rel_path, '/');
    while (seg := iter.next()) {
        if (std.mem.eql(u8, seg, "..")) return false;
    }
    return true;
}
