// BufferTokenizer, BlobTokenizer, FileTokenizer, ReadStreamTokenizer, and unified Tokenizer
const std = @import("std");
import {
    UINT8,
    UINT16_LE,
    UINT16_BE,
    UINT24_LE,
    UINT24_BE,
    UINT32_LE,
    UINT32_BE,
    UINT64_LE,
    UINT64_BE,
    INT8,
    INT16_LE,
    INT16_BE,
    INT32_LE,
    INT32_BE,
    FLOAT32_LE,
    FLOAT32_BE,
    FLOAT64_LE,
    FLOAT64_BE,
    StringType,
    StringEncoding,
} from "token-types";
import {
    StrtokError,
    AbortSignal,
    FileInfo,
    TokenizerOptions,
    ReadBufferOptions,
    CloseCallback,
    getMaxBufferSize,
    validateBufferSize,
    normalizeReadOptions,
    throwIfAborted,
} from "./errors.cp";
import { StreamReader, DEFAULT_IGNORE_CHUNK_SIZE } from "./stream.cp";

/// Random-access tokenizer backed by an in-memory byte slice (BufferTokenizer.js).
export struct BufferTokenizer {
    uint8_array: []const u8,
    position: usize,
    file_info: FileInfo,
    max_buffer_size: usize,
    abort_signal: (*const AbortSignal)?,
    on_close: CloseCallback?,
    closed: bool,

    pub static fn init(data: []const u8, options: TokenizerOptions): !BufferTokenizer {
        try throwIfAborted(options.abort_signal);
        const fi = FileInfo {
            size: data.len,
            mime_type: options.file_info.mime_type,
            path: options.file_info.path,
            url: options.file_info.url,
        };
        return BufferTokenizer {
            uint8_array: data,
            position: 0,
            file_info: fi,
            max_buffer_size: getMaxBufferSize(options.max_buffer_size),
            abort_signal: options.abort_signal,
            on_close: options.on_close,
            closed: false,
        };
    }

    pub fn supportsRandomAccess(): bool { return true; }

    pub fn setPosition(*_, pos: usize) {
        _.position = pos;
    }

    pub fn readBuffer(*_, out: []u8, options: ReadBufferOptions): !usize {
        try throwIfAborted(_.abort_signal);
        const norm = try normalizeReadOptions(out.len, _.position, true, options);
        _.position = norm.position;
        const bytes_read = try _.peekBuffer(out, ReadBufferOptions {
            length: norm.length,
            position: norm.position,
            may_be_less: norm.may_be_less,
        });
        _.position += bytes_read;
        return bytes_read;
    }

    pub fn peekBuffer(out: []u8, options: ReadBufferOptions): !usize {
        try throwIfAborted(_.abort_signal);
        const norm = try normalizeReadOptions(out.len, _.position, true, options);
        if (norm.length == 0) return 0;
        const avail = if (norm.position < _.uint8_array.len) _.uint8_array.len - norm.position else 0;
        const bytes_read = if (norm.length < avail) norm.length else avail;
        if (!norm.may_be_less && bytes_read < norm.length) {
            return StrtokError.EndOfStream;
        }
        if (bytes_read > 0) {
            @memcpy(out[0..bytes_read], _.uint8_array[norm.position..norm.position + bytes_read]);
        }
        return bytes_read;
    }

    pub fn ignore(*_, length: usize): !usize {
        try throwIfAborted(_.abort_signal);
        const avail = if (_.position < _.uint8_array.len) _.uint8_array.len - _.position else 0;
        const skipped = if (length < avail) length else avail;
        _.position += skipped;
        return skipped;
    }

    pub fn close(*_) {
        if (_.closed) return;
        _.closed = true;
        if (cb := _.on_close) cb();
    }

    pub fn abort(*_) {
        _.closed = true;
    }
}

/// Random-access tokenizer backed by a Blob byte slice with MIME type metadata (BlobTokenizer.js).
export struct BlobTokenizer {
    inner: BufferTokenizer,

    pub static fn init(data: []const u8, mime_type: ([]const u8)?, options: TokenizerOptions): !BlobTokenizer {
        const opts = TokenizerOptions {
            file_info: FileInfo {
                size: options.file_info.size,
                mime_type: options.file_info.mime_type ?? mime_type,
                path: options.file_info.path,
                url: options.file_info.url,
            },
            max_buffer_size: options.max_buffer_size,
            abort_signal: options.abort_signal,
            on_close: options.on_close,
        };
        return BlobTokenizer {
            inner: try BufferTokenizer.init(data, opts),
        };
    }

    pub fn supportsRandomAccess(): bool { return true; }
    pub fn setPosition(*_, pos: usize) { _.inner.setPosition(pos); }
    pub fn readBuffer(*_, out: []u8, options: ReadBufferOptions): !usize { return try _.inner.readBuffer(out, options); }
    pub fn peekBuffer(out: []u8, options: ReadBufferOptions): !usize { return try _.inner.peekBuffer(out, options); }
    pub fn ignore(*_, length: usize): !usize { return try _.inner.ignore(length); }
    pub fn close(*_) { _.inner.close(); }
    pub fn abort(*_) { _.inner.abort(); }
}

/// Random-access tokenizer backed by an OS file handle (FileTokenizer.js).
export struct FileTokenizer {
    fd: std.posix.fd_t,
    position: usize,
    file_info: FileInfo,
    max_buffer_size: usize,
    abort_signal: (*const AbortSignal)?,
    on_close: CloseCallback?,
    closed: bool,

    pub static fn fromFilePath(path: []const u8, options: TokenizerOptions): !FileTokenizer {
        try throwIfAborted(options.abort_signal);
        let path_buf: [4096]u8 = undefined;
        if (path.len >= path_buf.len) return StrtokError.FileOpenFailed;
        @memcpy(path_buf[0..path.len], path);
        path_buf[path.len] = 0;
        const fd = unsafe { std.c.open(@ptrCast(&path_buf[0]), .{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0)) };
        if (fd < 0) return StrtokError.FileOpenFailed;
        errdefer * = std.c.close(fd);
        let st: std.c.Stat = undefined;
        if (std.c.fstat(fd, &st) != 0) return StrtokError.FileOpenFailed;
        if ((st.mode & std.c.S.IFMT) != std.c.S.IFREG) {
            return StrtokError.NotRegularFile;
        }
        const fi = FileInfo {
            size: @intCast(st.size),
            mime_type: options.file_info.mime_type,
            path: options.file_info.path ?? path,
            url: options.file_info.url,
        };
        return FileTokenizer {
            fd: fd,
            position: 0,
            file_info: fi,
            max_buffer_size: getMaxBufferSize(options.max_buffer_size),
            abort_signal: options.abort_signal,
            on_close: options.on_close,
            closed: false,
        };
    }

    pub fn supportsRandomAccess(): bool { return true; }

    pub fn setPosition(*_, pos: usize) {
        _.position = pos;
    }

    pub fn readBuffer(*_, out: []u8, options: ReadBufferOptions): !usize {
        try throwIfAborted(_.abort_signal);
        const norm = try normalizeReadOptions(out.len, _.position, true, options);
        _.position = norm.position;
        const bytes_read = try _.peekBuffer(out, ReadBufferOptions {
            length: norm.length,
            position: norm.position,
            may_be_less: norm.may_be_less,
        });
        _.position += bytes_read;
        return bytes_read;
    }

    pub fn peekBuffer(out: []u8, options: ReadBufferOptions): !usize {
        try throwIfAborted(_.abort_signal);
        const norm = try normalizeReadOptions(out.len, _.position, true, options);
        if (norm.length == 0) return 0;
        let total: usize = 0;
        while (total < norm.length) {
            const rc = std.c.pread(_.fd, out[total..norm.length].ptr, norm.length - total, @intCast(norm.position + total));
            if (rc < 0) return StrtokError.FileReadFailed;
            const n: usize = @intCast(rc);
            if (n == 0) break;
            total += n;
        }
        if (!norm.may_be_less && total < norm.length) {
            return StrtokError.EndOfStream;
        }
        return total;
    }

    pub fn ignore(*_, length: usize): !usize {
        try throwIfAborted(_.abort_signal);
        if (sz := _.file_info.size) {
            const avail = if (_.position < sz) sz - _.position else 0;
            const skipped = if (length < avail) length else avail;
            _.position += skipped;
            return skipped;
        }
        _.position += length;
        return length;
    }

    pub fn close(*_) {
        if (_.closed) return;
        _.closed = true;
        * = std.c.close(_.fd);
        if (cb := _.on_close) cb();
    }

    pub fn abort(*_) {
        _.close();
    }
}

/// Sequential streaming tokenizer backed by a StreamReader (ReadStreamTokenizer.js).
export struct ReadStreamTokenizer {
    allocator: std.mem.Allocator,
    stream_reader: StreamReader,
    position: usize,
    file_info: FileInfo,
    max_buffer_size: usize,
    abort_signal: (*const AbortSignal)?,
    on_close: CloseCallback?,
    closed: bool,

    pub static fn init(allocator: std.mem.Allocator, reader: StreamReader, options: TokenizerOptions): !ReadStreamTokenizer {
        try throwIfAborted(options.abort_signal);
        return ReadStreamTokenizer {
            allocator: allocator,
            stream_reader: reader,
            position: 0,
            file_info: options.file_info,
            max_buffer_size: getMaxBufferSize(options.max_buffer_size),
            abort_signal: options.abort_signal,
            on_close: options.on_close,
            closed: false,
        };
    }

    pub fn deinit(*_) {
        _.stream_reader.deinit();
    }

    pub fn supportsRandomAccess(): bool { return false; }

    pub fn readBuffer(*_, out: []u8, options: ReadBufferOptions): !usize {
        try throwIfAborted(_.abort_signal);
        const norm = try normalizeReadOptions(out.len, _.position, false, options);
        const skip_bytes = norm.position - _.position;
        if (skip_bytes > 0) {
            * = try _.ignore(skip_bytes);
        }
        if (norm.length == 0) return 0;

        let bytes_read: usize = 0;
        while (bytes_read < norm.length) {
            const rem = norm.length - bytes_read;
            const chunk_len = if (_.max_buffer_size < rem) _.max_buffer_size else rem;
            const count = try _.stream_reader.read(out[bytes_read..bytes_read + chunk_len], true);
            bytes_read += count;
            _.position += count;
            if (count < chunk_len) break;
        }
        if (!norm.may_be_less && bytes_read < norm.length) {
            return StrtokError.EndOfStream;
        }
        return bytes_read;
    }

    pub fn peekBuffer(*_, out: []u8, options: ReadBufferOptions): !usize {
        try throwIfAborted(_.abort_signal);
        const norm = try normalizeReadOptions(out.len, _.position, false, options);
        if (norm.length == 0) return 0;
        if (sz := _.file_info.size) {
            if (norm.position >= sz) {
                if (norm.may_be_less) return 0;
                return StrtokError.EndOfStream;
            }
        }
        const skip_bytes = norm.position - _.position;
        const lookahead = norm.length + skip_bytes;
        try validateBufferSize(lookahead, _.max_buffer_size);

        if (skip_bytes > 0) {
            let skip_buf = try unsafe { _.allocator.alloc(u8, lookahead) };
            defer { unsafe { _.allocator.free(skip_buf); } }
            const read_n = try _.stream_reader.peek(skip_buf, true);
            const peeked = if (read_n > skip_bytes) read_n - skip_bytes else 0;
            if (peeked > 0) {
                @memcpy(out[0..peeked], skip_buf[skip_bytes..skip_bytes + peeked]);
            }
            if (!norm.may_be_less && peeked < norm.length) {
                return StrtokError.EndOfStream;
            }
            return peeked;
        }

        const peeked = try _.stream_reader.peek(out[0..norm.length], true);
        if (!norm.may_be_less && peeked < norm.length) {
            return StrtokError.EndOfStream;
        }
        return peeked;
    }

    pub fn ignore(*_, length: usize): !usize {
        try throwIfAborted(_.abort_signal);
        if (length == 0) return 0;
        if (sz := _.file_info.size) {
            if (_.position > sz || length > sz - _.position) {
                return StrtokError.EndOfStream;
            }
        }
        const cap1 = if (DEFAULT_IGNORE_CHUNK_SIZE < _.max_buffer_size) DEFAULT_IGNORE_CHUNK_SIZE else _.max_buffer_size;
        const buf_size = if (cap1 < length) cap1 else length;
        let buf = try unsafe { _.allocator.alloc(u8, buf_size) };
        defer { unsafe { _.allocator.free(buf); } }

        let total: usize = 0;
        while (total < length) {
            const rem = length - total;
            const want = if (buf_size < rem) buf_size else rem;
            const n = try _.readBuffer(buf, ReadBufferOptions { length: want });
            if (n == 0) break;
            total += n;
        }
        return total;
    }

    pub fn close(*_) {
        if (_.closed) return;
        _.closed = true;
        _.stream_reader.close();
        if (cb := _.on_close) cb();
    }

    pub fn abort(*_) {
        _.closed = true;
        _.stream_reader.abort();
    }
}

/// Unified polymorphic Tokenizer wrapping Buffer, Blob, File, and ReadStream tokenizers
/// with typed token-types readers (readUint8/16/24/32/64, readInt8/16/32, readFloat32/64, readString).
export union(enum) Tokenizer {
    buffer: BufferTokenizer,
    blob: BlobTokenizer,
    file: FileTokenizer,
    stream: ReadStreamTokenizer,

    pub fn deinit(*_) {
        switch (_.*) {
            .buffer => |*b| b.close(),
            .blob => |*b| b.close(),
            .file => |*f| f.close(),
            .stream => |*s| { s.close(); s.deinit(); },
        }
    }

    pub fn position(): usize {
        return switch (_) {
            .buffer => |b| b.position,
            .blob => |b| b.inner.position,
            .file => |f| f.position,
            .stream => |s| s.position,
        };
    }

    pub fn fileInfo(): FileInfo {
        return switch (_) {
            .buffer => |b| b.file_info,
            .blob => |b| b.inner.file_info,
            .file => |f| f.file_info,
            .stream => |s| s.file_info,
        };
    }

    pub fn maxBufferSize(): usize {
        return switch (_) {
            .buffer => |b| b.max_buffer_size,
            .blob => |b| b.inner.max_buffer_size,
            .file => |f| f.max_buffer_size,
            .stream => |s| s.max_buffer_size,
        };
    }

    pub fn supportsRandomAccess(): bool {
        return switch (_) {
            .buffer, .blob, .file => true,
            .stream => false,
        };
    }

    pub fn setPosition(*_, pos: usize): !void {
        switch (_.*) {
            .buffer => |*b| b.setPosition(pos),
            .blob => |*b| b.setPosition(pos),
            .file => |*f| f.setPosition(pos),
            .stream => return StrtokError.RandomAccessNotSupported,
        }
    }

    pub fn readBuffer(*_, out: []u8, options: ReadBufferOptions): !usize {
        return switch (_.*) {
            .buffer => |*b| try b.readBuffer(out, options),
            .blob => |*b| try b.readBuffer(out, options),
            .file => |*f| try f.readBuffer(out, options),
            .stream => |*s| try s.readBuffer(out, options),
        };
    }

    pub fn peekBuffer(*_, out: []u8, options: ReadBufferOptions): !usize {
        return switch (_.*) {
            .buffer => |b| try b.peekBuffer(out, options),
            .blob => |b| try b.peekBuffer(out, options),
            .file => |f| try f.peekBuffer(out, options),
            .stream => |*s| try s.peekBuffer(out, options),
        };
    }

    pub fn ignore(*_, length: usize): !usize {
        return switch (_.*) {
            .buffer => |*b| try b.ignore(length),
            .blob => |*b| try b.ignore(length),
            .file => |*f| try f.ignore(length),
            .stream => |*s| try s.ignore(length),
        };
    }

    pub fn close(*_) {
        switch (_.*) {
            .buffer => |*b| b.close(),
            .blob => |*b| b.close(),
            .file => |*f| f.close(),
            .stream => |*s| s.close(),
        }
    }

    pub fn abort(*_) {
        switch (_.*) {
            .buffer => |*b| b.abort(),
            .blob => |*b| b.abort(),
            .file => |*f| f.abort(),
            .stream => |*s| s.abort(),
        }
    }

    // Typed numeric readers powered by packages/token-types
    fn readExact(*_, buf: []u8, pos: usize?): !void {
        try validateBufferSize(buf.len, _.maxBufferSize());
        const n = try _.readBuffer(buf, ReadBufferOptions { length: buf.len, position: pos });
        if (n < buf.len) return StrtokError.EndOfStream;
    }

    fn peekExact(*_, buf: []u8, pos: usize?): !void {
        try validateBufferSize(buf.len, _.maxBufferSize());
        const n = try _.peekBuffer(buf, ReadBufferOptions { length: buf.len, position: pos });
        if (n < buf.len) return StrtokError.EndOfStream;
    }

    pub fn readUint8(*_, pos: usize?): !u8 { let b: [1]u8 = undefined; try _.readExact(&b, pos); return UINT8.get(&b, 0); }
    pub fn peekUint8(*_, pos: usize?): !u8 { let b: [1]u8 = undefined; try _.peekExact(&b, pos); return UINT8.get(&b, 0); }
    pub fn readInt8(*_, pos: usize?): !i8 { let b: [1]u8 = undefined; try _.readExact(&b, pos); return INT8.get(&b, 0); }
    pub fn readUint16LE(*_, pos: usize?): !u16 { let b: [2]u8 = undefined; try _.readExact(&b, pos); return UINT16_LE.get(&b, 0); }
    pub fn readUint16BE(*_, pos: usize?): !u16 { let b: [2]u8 = undefined; try _.readExact(&b, pos); return UINT16_BE.get(&b, 0); }
    pub fn peekUint16BE(*_, pos: usize?): !u16 { let b: [2]u8 = undefined; try _.peekExact(&b, pos); return UINT16_BE.get(&b, 0); }
    pub fn readInt16LE(*_, pos: usize?): !i16 { let b: [2]u8 = undefined; try _.readExact(&b, pos); return INT16_LE.get(&b, 0); }
    pub fn readInt16BE(*_, pos: usize?): !i16 { let b: [2]u8 = undefined; try _.readExact(&b, pos); return INT16_BE.get(&b, 0); }
    pub fn readUint24LE(*_, pos: usize?): !u32 { let b: [3]u8 = undefined; try _.readExact(&b, pos); return UINT24_LE.get(&b, 0); }
    pub fn readUint24BE(*_, pos: usize?): !u32 { let b: [3]u8 = undefined; try _.readExact(&b, pos); return UINT24_BE.get(&b, 0); }
    pub fn readUint32LE(*_, pos: usize?): !u32 { let b: [4]u8 = undefined; try _.readExact(&b, pos); return UINT32_LE.get(&b, 0); }
    pub fn readUint32BE(*_, pos: usize?): !u32 { let b: [4]u8 = undefined; try _.readExact(&b, pos); return UINT32_BE.get(&b, 0); }
    pub fn peekUint32BE(*_, pos: usize?): !u32 { let b: [4]u8 = undefined; try _.peekExact(&b, pos); return UINT32_BE.get(&b, 0); }
    pub fn readInt32LE(*_, pos: usize?): !i32 { let b: [4]u8 = undefined; try _.readExact(&b, pos); return INT32_LE.get(&b, 0); }
    pub fn readInt32BE(*_, pos: usize?): !i32 { let b: [4]u8 = undefined; try _.readExact(&b, pos); return INT32_BE.get(&b, 0); }
    pub fn readUint64LE(*_, pos: usize?): !u64 { let b: [8]u8 = undefined; try _.readExact(&b, pos); return UINT64_LE.get(&b, 0); }
    pub fn readUint64BE(*_, pos: usize?): !u64 { let b: [8]u8 = undefined; try _.readExact(&b, pos); return UINT64_BE.get(&b, 0); }
    pub fn readFloat32LE(*_, pos: usize?): !f32 { let b: [4]u8 = undefined; try _.readExact(&b, pos); return FLOAT32_LE.get(&b, 0); }
    pub fn readFloat32BE(*_, pos: usize?): !f32 { let b: [4]u8 = undefined; try _.readExact(&b, pos); return FLOAT32_BE.get(&b, 0); }
    pub fn readFloat64LE(*_, pos: usize?): !f64 { let b: [8]u8 = undefined; try _.readExact(&b, pos); return FLOAT64_LE.get(&b, 0); }
    pub fn readFloat64BE(*_, pos: usize?): !f64 { let b: [8]u8 = undefined; try _.readExact(&b, pos); return FLOAT64_BE.get(&b, 0); }

    pub fn readString(*_, allocator: std.mem.Allocator, len: usize, encoding: StringEncoding, pos: usize?): ![]u8 {
        try validateBufferSize(len, _.maxBufferSize());
        let raw = try unsafe { allocator.alloc(u8, len) };
        defer { unsafe { allocator.free(raw); } }
        try _.readExact(raw, pos);
        const st = StringType.init(len, encoding);
        return try st.get(allocator, raw, 0);
    }
}

export fn isRandomAccessTokenizer(tok: *const Tokenizer): bool {
    return tok.supportsRandomAccess();
}
