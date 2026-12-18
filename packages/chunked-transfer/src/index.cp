// Source: crates.io/chunked_transfer@1.5.0 (https://github.com/frewsxcv/rust-chunked-transfer, MIT OR Apache-2.0) | Upstream LOC: 360 -> CP LOC: 340 (94.4%)

import { CpVec } from "cap:collections";

pub err ChunkedError {
    InvalidInput,
    UnexpectedEof,
    ChunkSizeOverflow,
    BufferTooSmall,
}

pub struct DecoderError {
    pub message: string = "Error while decoding chunks";

    pub fn description(): string { return _.message; }
    pub fn display(): string { return _.message; }
}

pub const MAX_CHUNK_SIZE: usize = 4294967295;
pub const DEFAULT_CHUNK_SIZE: usize = 8192;
pub const MAX_HEADER_SIZE: usize = 10;

pub trait ChunkRead {
    fn read(*_, buf: []u8): usize ! ChunkedError;
}

pub trait ChunkWrite {
    fn write(*_, data: []const u8): usize ! ChunkedError;
    fn flush(*_): void ! ChunkedError;
}

pub struct SliceReader implements ChunkRead {
    pub data: []const u8;
    pub pos: usize = 0;

    pub static fn init(data: []const u8): SliceReader {
        return SliceReader { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    pub fn nextByte(*_): u8? {
        if (_.pos >= _.data.len) return null;
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    pub fn read(*_, buf: []u8): usize ! ChunkedError {
        const avail = _.remaining();
        if (avail == 0) return 0;
        const n = if (buf.len < avail) buf.len else avail;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            buf[i] = _.data[_.pos + i];
        }
        _.pos += n;
        return n;
    }
}

fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

fn hexDigitValue(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return null;
}

fn parseHexChunkSize(bytes: []const u8): usize ! ChunkedError {
    let start: usize = 0;
    let end: usize = bytes.len;
    while (start < end && isAsciiWhitespace(bytes[start])) { start += 1; }
    while (end > start && isAsciiWhitespace(bytes[end - 1])) { end -= 1; }
    if (start == end) return ChunkedError.InvalidInput;

    let value: usize = 0;
    let i: usize = start;
    while (i < end) : (i += 1) {
        const digit = hexDigitValue(bytes[i]) ?? return ChunkedError.InvalidInput;
        if (value > (MAX_CHUNK_SIZE / 16)) return ChunkedError.ChunkSizeOverflow;
        value = value * 16 + (digit as usize);
    }
    return value;
}

fn formatHexHeader(value: usize, out: []u8): usize {
    const hex_chars: []const u8 = "0123456789abcdef";
    let tmp: [16]u8 = [0; 16];
    let n: usize = 0;
    let v: usize = value;
    if (v == 0) {
        tmp[0] = '0';
        n = 1;
    } else {
        while (v > 0) {
            tmp[n] = hex_chars[v & 0xF];
            v = v >> 4;
            n += 1;
        }
    }
    let idx: usize = 0;
    while (idx < n) : (idx += 1) {
        out[idx] = tmp[n - 1 - idx];
    }
    out[n] = '\r';
    out[n + 1] = '\n';
    return n + 2;
}

/// Reads HTTP chunks (RFC 7230 § 4.1) and returns decoded payload bytes.
pub struct Decoder implements ChunkRead {
    pub source: SliceReader;
    pub remaining_chunks_size: usize? = null;
    pub eof: bool = false;

    pub static fn init(encoded: []const u8): Decoder {
        return Decoder { source: SliceReader.init(encoded), remaining_chunks_size: null, eof: false };
    }

    pub static fn fromReader(source: SliceReader): Decoder {
        return Decoder { source: source, remaining_chunks_size: null, eof: false };
    }

    pub fn remainingChunksSize(): usize? { return _.remaining_chunks_size; }
    pub fn intoInner(): SliceReader { return _.source; }
    pub fn getRef(): SliceReader { return _.source; }

    fn readChunkSize(*_): usize ! ChunkedError {
        let size_buf: [64]u8 = [0; 64];
        let size_len: usize = 0;
        let has_ext: bool = false;

        while (true) {
            const byte = _.source.nextByte() ?? return ChunkedError.InvalidInput;
            if (byte == '\r') break;
            if (byte == ';') {
                has_ext = true;
                break;
            }
            if (size_len >= 64) return ChunkedError.InvalidInput;
            size_buf[size_len] = byte;
            size_len += 1;
        }

        if (has_ext) {
            while (true) {
                const byte = _.source.nextByte() ?? return ChunkedError.InvalidInput;
                if (byte == '\r') break;
            }
        }

        _.readLineFeed()?;
        return parseHexChunkSize(size_buf[0..size_len]);
    }

    fn readCarriageReturn(*_): void ! ChunkedError {
        const b = _.source.nextByte() ?? return ChunkedError.InvalidInput;
        if (b != '\r') return ChunkedError.InvalidInput;
    }

    fn readLineFeed(*_): void ! ChunkedError {
        const b = _.source.nextByte() ?? return ChunkedError.InvalidInput;
        if (b != '\n') return ChunkedError.InvalidInput;
    }

    pub fn read(*_, buf: []u8): usize ! ChunkedError {
        if (_.eof) return 0;

        let rem: usize = 0;
        if (cur := _.remaining_chunks_size) {
            rem = cur;
        } else {
            const chunk_size = _.readChunkSize()?;
            if (chunk_size == 0) {
                _.readCarriageReturn()?;
                _.readLineFeed()?;
                _.eof = true;
                return 0;
            }
            rem = chunk_size;
        }

        if (buf.len < rem) {
            const n = _.source.read(buf)?;
            if (n == 0) return ChunkedError.UnexpectedEof;
            _.remaining_chunks_size = rem - n;
            return n;
        }

        const n = _.source.read(buf[0..rem])?;
        if (n == 0) return ChunkedError.UnexpectedEof;

        if (n == rem) {
            _.readCarriageReturn()?;
            _.readLineFeed()?;
            _.remaining_chunks_size = null;
        } else {
            _.remaining_chunks_size = rem - n;
        }
        return n;
    }

    pub fn readToEnd(*_, out: *CpVec<u8>): usize ! ChunkedError {
        let total: usize = 0;
        let scratch: [1024]u8 = [0; 1024];
        while (true) {
            const n = _.read(scratch[0..1024])?;
            if (n == 0) break;
            let i: usize = 0;
            while (i < n) : (i += 1) {
                out.push(scratch[i]);
            }
            total += n;
        }
        return total;
    }
}

/// Splits incoming payload data into RFC 7230 § 4.1 HTTP chunks.
pub struct Encoder implements ChunkWrite {
    pub output: CpVec<u8>;
    pub chunks_size: usize = DEFAULT_CHUNK_SIZE;
    pub buffer: CpVec<u8>;
    pub flush_after_write: bool = false;
    pub finished: bool = false;

    pub static fn init(): Encoder {
        return Encoder.withChunksSize(DEFAULT_CHUNK_SIZE);
    }

    pub static fn withChunksSize(chunks: usize): Encoder {
        const clamped = if (chunks == 0) 1 else if (chunks > MAX_CHUNK_SIZE) MAX_CHUNK_SIZE else chunks;
        return Encoder {
            output: CpVec<u8>.new(),
            chunks_size: clamped,
            buffer: CpVec<u8>.new(),
            flush_after_write: false,
            finished: false,
        };
    }

    pub static fn withFlushAfterWrite(): Encoder {
        return Encoder {
            output: CpVec<u8>.new(),
            chunks_size: DEFAULT_CHUNK_SIZE,
            buffer: CpVec<u8>.new(),
            flush_after_write: true,
            finished: false,
        };
    }

    pub fn isBufferEmpty(): bool { return _.buffer.len == 0; }
    pub fn bufferLen(): usize { return _.buffer.len; }
    pub fn asBytes(): []const u8 { return _.output.asSlice(); }

    fn send(*_): void ! ChunkedError {
        if (_.isBufferEmpty()) return;

        let header: [18]u8 = [0; 18];
        const header_len = formatHexHeader(_.buffer.len, header[0..18]);
        let i: usize = 0;
        while (i < header_len) : (i += 1) {
            _.output.push(header[i]);
        }

        const payload = _.buffer.asSlice();
        for (b of payload) {
            _.output.push(b);
        }
        _.output.push('\r');
        _.output.push('\n');
        _.buffer.clear();
    }

    pub fn write(*_, data: []const u8): usize ! ChunkedError {
        let offset: usize = 0;
        while (offset < data.len) {
            const remaining_space = _.chunks_size - _.buffer.len;
            const avail = data.len - offset;
            const to_copy = if (remaining_space < avail) remaining_space else avail;

            let i: usize = 0;
            while (i < to_copy) : (i += 1) {
                _.buffer.push(data[offset + i]);
            }
            offset += to_copy;

            if (_.flush_after_write || offset < data.len) {
                _.send()?;
            }
        }
        return data.len;
    }

    pub fn writeAll(*_, data: []const u8): void ! ChunkedError {
        * = _.write(data)?;
    }

    pub fn flush(*_): void ! ChunkedError {
        _.send()?;
    }

    pub fn finish(*_): void ! ChunkedError {
        if (_.finished) return;
        _.flush()?;
        _.output.push('0');
        _.output.push('\r');
        _.output.push('\n');
        _.output.push('\r');
        _.output.push('\n');
        _.finished = true;
    }

    pub fn deinit(*_) {
        _.output.deinit();
        _.buffer.deinit();
    }
}

pub fn encodeChunked(data: []const u8, chunk_size: usize): CpVec<u8> ! ChunkedError {
    let enc = Encoder.withChunksSize(chunk_size);
    defer enc.buffer.deinit();
    enc.writeAll(data)?;
    enc.finish()?;
    return move enc.output;
}

pub fn decodeChunked(encoded: []const u8): CpVec<u8> ! ChunkedError {
    let decoder = Decoder.init(encoded);
    let out: CpVec<u8> = CpVec<u8>.new();
    * = decoder.readToEnd(&out)?;
    return move out;
}
