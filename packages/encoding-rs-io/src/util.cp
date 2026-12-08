// packages/encoding-rs-io/src/util.cp
// TinyTranscoder, PossibleBom, BomPeeker, readFull, and SliceReader utilities.
const std = @import("std");
import { CoderResult, Decoder, Encoding } from "./decoder.cp";

/// Minimum amount of space that a decoder-to-utf8-with-replacement uses for any state/input.
pub const TINY_BUFFER_SIZE: usize = 7;

pub struct TinyTranscodeCounts {
    pub bytes_read: usize,
    pub bytes_written: usize,
}

/// Performs transcoding incrementally even when a caller-provided buffer is < 4 bytes.
pub struct TinyTranscoder {
    partial: [TINY_BUFFER_SIZE]u8 = [0, 0, 0, 0, 0, 0, 0],
    len: usize = 0,
    pos: usize = 0,

    pub static fn new(): TinyTranscoder {
        return TinyTranscoder{};
    }

    pub fn transcode(*_, decoder: *Decoder, src: []const u8, last: bool): TinyTranscodeCounts {
        std.debug.assert(_.asSlice().len == 0);
        if (last) {
            std.debug.assert(src.len == 0);
        }
        const step = decoder.decodeToUtf8(src, &_.partial, last);
        if (last) {
            std.debug.assert(step.result == .input_empty);
        }
        _.pos = 0;
        _.len = step.bytes_written;
        return TinyTranscodeCounts{
            .bytes_read = step.bytes_read,
            .bytes_written = step.bytes_written,
        };
    }

    pub fn asSlice(): []const u8 {
        return _.partial[_.pos.._.len];
    }

    pub fn read(*_, buf: []u8): usize {
        if (_.pos >= _.len) return 0;
        const avail = _.len - _.pos;
        const count = @min(avail, buf.len);
        @memcpy(buf[0..count], _.partial[_.pos .. _.pos + count]);
        _.pos += count;
        return count;
    }
}

/// A sequence of up to 3 bytes at the start of a stream that may represent a BOM.
pub struct PossibleBom {
    pub bytes: [3]u8 = [0, 0, 0],
    pub len: usize = 0,

    pub static fn new(): PossibleBom {
        return PossibleBom{};
    }

    pub fn asSlice(include_bom: bool): []const u8 {
        const slice = _.bytes[0.._.len];
        if (include_bom or slice.len <= 1) {
            return slice;
        }
        if ((slice[0] == 0xFF and slice[1] == 0xFE) or (slice[0] == 0xFE and slice[1] == 0xFF)) {
            return slice[2..];
        }
        if (slice.len == 3 and slice[0] == 0xEF and slice[1] == 0xBB and slice[2] == 0xBF) {
            return slice[3..];
        }
        return slice;
    }

    /// If this is a valid UTF-8 or UTF-16 BOM (requires at least 3 bytes in the stream),
    /// return its corresponding `Encoding`. Otherwise return `null`.
    pub fn encoding(): Encoding? {
        const bom = _.asSlice(true);
        if (bom.len < 3) {
            return null;
        }
        if (m := Encoding.forBom(bom)) {
            return m.encoding;
        }
        return null;
    }

    pub fn eql(other: PossibleBom): bool {
        if (_.len != other.len) return false;
        return std.mem.eql(u8, _.bytes[0.._.len], other.bytes[0..other.len]);
    }
}

/// Simple in-memory byte slice reader implementing `read(buf: []u8): !usize`.
pub struct SliceReader {
    data: []const u8,
    pos: usize = 0,

    pub static fn init(data: []const u8): SliceReader {
        return SliceReader{ .data = data };
    }

    pub fn read(*_, buf: []u8): !usize {
        if (_.pos >= _.data.len) return 0;
        const n = @min(buf.len, _.data.len - _.pos);
        @memcpy(buf[0..n], _.data[_.pos .. _.pos + n]);
        _.pos += n;
        return n;
    }
}

/// Reads until `buf` is filled or EOF is reached, returning total bytes read.
pub fn readFull(comptime R: type, rdr: *R, buf: []u8): !usize {
    let nread: usize = 0;
    while (nread < buf.len) {
        const n = rdr.read(buf[nread..])?;
        if (n == 0) break;
        nread += n;
    }
    return nread;
}

/// Wraps any reader `R` to peek at the leading 3 bytes for BOM detection without advancing.
pub fn BomPeeker(comptime R: type): type {
    return struct {
        const Self = @This();
        rdr: R,
        strip: bool,
        bom: PossibleBom? = null,
        bom_pos: usize = 0,

        pub static fn withBom(rdr: R): Self {
            return Self{ .rdr = rdr, .strip = false };
        }

        pub static fn withoutBom(rdr: R): Self {
            return Self{ .rdr = rdr, .strip = true };
        }

        pub fn peekBom(*_): !PossibleBom {
            if (b := _.bom) {
                return b;
            }
            _.bom = PossibleBom.new();
            let buf: [3]u8 = [0, 0, 0];
            const bom_len = readFull(R, &_.rdr, &buf)?;
            const found = PossibleBom{ .bytes = buf, .len = bom_len };
            _.bom = found;
            return found;
        }

        pub fn read(*_, buf: []u8): !usize {
            if (_.bom_pos < 3) {
                const pb = _.peekBom()?;
                const slice = pb.asSlice(!_.strip);
                if (_.bom_pos < slice.len) {
                    const rest = slice[_.bom_pos..];
                    const n = @min(buf.len, rest.len);
                    @memcpy(buf[0..n], rest[0..n]);
                    _.bom_pos += n;
                    return n;
                }
                _.bom_pos = 3;
            }
            return _.rdr.read(buf);
        }
    };
}
