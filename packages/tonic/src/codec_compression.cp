// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// gRPC Codec/Encoder/Decoder traits, BufferSettings, EncodeBuf, DecodeBuf,
// CompressionEncoding, EnabledCompressionEncodings, and RFC 1952/1950 framing.

import {
    MetadataKey,
    bytesEqual,
    bytesEqualIgnoreAsciiCase,
} from "./metadata_encoding.cp";
import { MetadataValue } from "./metadata_value.cp";
import { MetadataMap } from "./metadata_map.cp";
import { Code, Status } from "./status.cp";

const FEATURE_GZIP: bool = true;
const FEATURE_DEFLATE: bool = true;
const FEATURE_ZSTD: bool = true;
const FEATURE_PROST: bool = true;

/// Default maximum message size for decoding (4 MiB).
pub const DEFAULT_MAX_RECV_MESSAGE_SIZE: usize = 4 * 1024 * 1024;

/// Default maximum message size for encoding (unbounded, 1 GiB practical cap).
pub const DEFAULT_MAX_SEND_MESSAGE_SIZE: usize = 1024 * 1024 * 1024;

/// gRPC Length-Prefixed Message header size (1-byte compressed flag + 4-byte BE length).
pub const GRPC_FRAME_HEADER_SIZE: usize = 5;

/// Default internal codec buffer size (8 KiB).
pub const DEFAULT_BUFFER_SIZE: usize = 8 * 1024;

/// Default yield threshold for streaming encoders (32 KiB).
pub const DEFAULT_YIELD_THRESHOLD: usize = 32 * 1024;

/// Header name for the compression algorithm used on a message (`grpc-encoding`).
pub const GRPC_ENCODING_HEADER: string = "grpc-encoding";

/// Header name for accepted compression algorithms (`grpc-accept-encoding`).
pub const GRPC_ACCEPT_ENCODING_HEADER: string = "grpc-accept-encoding";

/// Trait that knows how to encode and decode gRPC messages.
/// Mirrors `tonic::codec::Codec`.
pub trait Codec {
    /// Returns the MIME content-type sub-format name (e.g. `"proto"`).
    fn formatName(): string;

    /// Returns the buffer settings used by this codec.
    fn bufferSettings(): BufferSettings;
}

/// Encodes gRPC message types into an `EncodeBuf`.
/// Mirrors `tonic::codec::Encoder`.
pub trait Encoder {
    /// Encodes `payload` into `dst`, returning bytes written or `-1` on error.
    fn encodeInto(payload: []const u8, dst: *EncodeBuf): i64;

    /// Returns the encoder's `BufferSettings`.
    fn encoderBufferSettings(): BufferSettings;
}

/// Decodes gRPC message types from a `DecodeBuf`.
/// Mirrors `tonic::codec::Decoder`.
pub trait Decoder {
    /// Decodes a message from `src` into `out`, returning bytes written or `-1` on error.
    fn decodeFrom(src: *DecodeBuf, out: []u8): i64;

    /// Returns the decoder's `BufferSettings`.
    fn decoderBufferSettings(): BufferSettings;
}

/// Settings for controlling codec buffer allocation and streaming yield behavior.
/// Mirrors `tonic::codec::BufferSettings`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct BufferSettings {
    /// Size of each allocated chunk buffer in bytes.
    pub buffer_size: usize,
    /// Threshold in bytes after which streaming encoders yield a frame chunk.
    pub yield_threshold: usize,

    /// Creates a new `BufferSettings` with the given `buffer_size` and `yield_threshold`.
    pub static fn new(buf_size: usize, yield_thresh: usize): BufferSettings {
        return BufferSettings {
            buffer_size: buf_size,
            yield_threshold: yield_thresh,
        };
    }

    /// Returns tonic's default `BufferSettings` (`8 KiB` buffer, `32 KiB` yield threshold).
    pub static fn default(): BufferSettings {
        return BufferSettings {
            buffer_size: DEFAULT_BUFFER_SIZE,
            yield_threshold: DEFAULT_YIELD_THRESHOLD,
        };
    }
}

/// Mutable byte buffer passed to `Encoder` implementations during gRPC message serialization.
/// Mirrors `tonic::codec::EncodeBuf`.
@[Clone, Debug]
pub struct EncodeBuf {
    /// Backing storage for encoded bytes.
    pub data: [8192]u8,
    /// Number of valid bytes written so far.
    pub len: usize,

    /// Creates a new empty `EncodeBuf`.
    pub static fn new(): EncodeBuf {
        const buf: [8192]u8 = [0; 8192];
        return EncodeBuf { data: buf, len: 0 };
    }

    /// Returns the remaining writable capacity in bytes.
    pub fn remainingMut(): usize {
        return 8192 - _.len;
    }

    /// Reserves space for `additional` bytes; returns true if capacity is sufficient.
    pub fn reserve(additional: usize): bool {
        return _.len + additional <= 8192;
    }

    /// Appends a single byte to the buffer. Returns false if full.
    pub fn putU8(*_, b: u8): bool {
        if (_.len >= 8192) {
            return false;
        }
        _.data[_.len] = b;
        _.len += 1;
        return true;
    }

    /// Appends a big-endian `u32` to the buffer.
    pub fn putU32BE(*_, v: u32): bool {
        if (_.len + 4 > 8192) {
            return false;
        }
        _.data[_.len] = ((v >> 24) & 255) as u8;
        _.data[_.len + 1] = ((v >> 16) & 255) as u8;
        _.data[_.len + 2] = ((v >> 8) & 255) as u8;
        _.data[_.len + 3] = (v & 255) as u8;
        _.len += 4;
        return true;
    }

    /// Appends a byte slice to the buffer. Returns false if insufficient capacity.
    pub fn putSlice(*_, src: []const u8): bool {
        if (_.len + src.len > 8192) {
            return false;
        }
        let i: usize = 0;
        while (i < src.len) {
            _.data[_.len + i] = src[i];
            i += 1;
        }
        _.len += src.len;
        return true;
    }

    /// Returns a read-only view of all written bytes.
    pub fn asBytes(): []const u8 {
        return _.data[0.._.len];
    }

    /// Resets the write cursor to zero.
    pub fn clear(*_) {
        _.len = 0;
    }
}

/// Read-only cursor buffer passed to `Decoder` implementations during gRPC message deserialization.
/// Mirrors `tonic::codec::DecodeBuf`.
@[Clone, Debug]
pub struct DecodeBuf {
    /// Backing storage containing the framed message bytes.
    pub data: [8192]u8,
    /// Total valid bytes in `data`.
    pub total_len: usize,
    /// Current read cursor offset.
    pub cursor: usize,

    /// Creates a new `DecodeBuf` initialized with `src` bytes.
    pub static fn fromBytes(src: []const u8): DecodeBuf {
        let buf: [8192]u8 = [0; 8192];
        let lim = src.len;
        if (lim > 8192) {
            lim = 8192;
        }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = src[i];
            i += 1;
        }
        return DecodeBuf {
            data: buf,
            total_len: lim,
            cursor: 0,
        };
    }

    /// Returns the number of unread bytes remaining.
    pub fn remaining(): usize {
        if (_.cursor >= _.total_len) {
            return 0;
        }
        return _.total_len - _.cursor;
    }

    /// Returns true if unread bytes remain.
    pub fn hasRemaining(): bool {
        return _.cursor < _.total_len;
    }

    /// Returns the unread slice of bytes.
    pub fn chunk(): []const u8 {
        return _.data[_.cursor.._.total_len];
    }

    /// Advances the internal read cursor by `cnt` bytes.
    pub fn advance(*_, cnt: usize) {
        if (_.cursor + cnt > _.total_len) {
            _.cursor = _.total_len;
        } else {
            _.cursor += cnt;
        }
    }

    /// Copies up to `dst.len` unread bytes into `dst` and advances the cursor.
    /// Returns the number of bytes copied.
    pub fn copyToSlice(*_, dst: []u8): usize {
        const avail = _.remaining();
        let n = dst.len;
        if (avail < n) {
            n = avail;
        }
        let i: usize = 0;
        while (i < n) {
            dst[i] = _.data[_.cursor + i];
            i += 1;
        }
        _.cursor += n;
        return n;
    }
}

/// The compression encodings tonic supports.
/// Mirrors `tonic::codec::CompressionEncoding`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum CompressionEncoding {
    /// No compression (`identity`).
    Identity = 0,
    /// Gzip compression (`gzip`, RFC 1952).
    Gzip = 1,
    /// Deflate / zlib compression (`deflate`, RFC 1950).
    Deflate = 2,
    /// Zstandard compression (`zstd`, RFC 8878).
    Zstd = 3,

    /// Returns the canonical HTTP/2 `grpc-encoding` header value string.
    pub fn asStr(): string {
        if (_ == CompressionEncoding.Gzip) { return "gzip"; }
        if (_ == CompressionEncoding.Deflate) { return "deflate"; }
        if (_ == CompressionEncoding.Zstd) { return "zstd"; }
        return "identity";
    }

    /// Parses a `CompressionEncoding` from a header string, or returns `null` if unsupported.
    pub static fn fromStr(s: string): CompressionEncoding? {
        if (bytesEqualIgnoreAsciiCase(s, "gzip")) { return CompressionEncoding.Gzip; }
        if (bytesEqualIgnoreAsciiCase(s, "deflate")) { return CompressionEncoding.Deflate; }
        if (bytesEqualIgnoreAsciiCase(s, "zstd")) { return CompressionEncoding.Zstd; }
        if (bytesEqualIgnoreAsciiCase(s, "identity")) { return CompressionEncoding.Identity; }
        return null;
    }

    /// Parses a `CompressionEncoding` from a `MetadataMap`'s `grpc-encoding` header.
    /// Returns `null` if the header is absent or `"identity"`.
    pub static fn fromEncodingHeader(headers: MetadataMap): CompressionEncoding? {
        const val = headers.get(GRPC_ENCODING_HEADER) ?? return null;
        const s = val.toStr() ?? return null;
        const enc = CompressionEncoding.fromStr(s) ?? return null;
        if (enc == CompressionEncoding.Identity) {
            return null;
        }
        return enc;
    }

    /// Converts this encoding into a `MetadataValue`.
    pub fn toMetadataValue(): MetadataValue {
        return MetadataValue.fromRawUnchecked(_.asStr(), false);
    }
}

/// Struct used to configure which compression encodings are enabled on a server or client.
/// Mirrors `tonic::codec::EnabledCompressionEncodings`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct EnabledCompressionEncodings {
    /// Bitmask of enabled encodings: bit 1 = gzip, bit 2 = deflate, bit 3 = zstd.
    pub mask: u8,

    /// Creates an empty `EnabledCompressionEncodings` with no compression enabled.
    pub static fn new(): EnabledCompressionEncodings {
        return EnabledCompressionEncodings { mask: 0 };
    }

    /// Enables a `CompressionEncoding`.
    pub fn enable(*_, encoding: CompressionEncoding) {
        if (encoding == CompressionEncoding.Gzip) {
            _.mask = _.mask | 2;
        } else if (encoding == CompressionEncoding.Deflate) {
            _.mask = _.mask | 4;
        } else if (encoding == CompressionEncoding.Zstd) {
            _.mask = _.mask | 8;
        }
    }

    /// Disables a `CompressionEncoding`.
    pub fn disable(*_, encoding: CompressionEncoding) {
        if (encoding == CompressionEncoding.Gzip) {
            _.mask = _.mask & (255 - 2);
        } else if (encoding == CompressionEncoding.Deflate) {
            _.mask = _.mask & (255 - 4);
        } else if (encoding == CompressionEncoding.Zstd) {
            _.mask = _.mask & (255 - 8);
        }
    }

    /// Pops and returns the highest-priority enabled encoding, or `null` if empty.
    pub fn pop(*_): CompressionEncoding? {
        if ((_.mask & 8) != 0) {
            _.mask = _.mask & (255 - 8);
            return CompressionEncoding.Zstd;
        }
        if ((_.mask & 2) != 0) {
            _.mask = _.mask & (255 - 2);
            return CompressionEncoding.Gzip;
        }
        if ((_.mask & 4) != 0) {
            _.mask = _.mask & (255 - 4);
            return CompressionEncoding.Deflate;
        }
        return null;
    }

    /// Returns true if `encoding` is enabled.
    pub fn isEnabled(encoding: CompressionEncoding): bool {
        if (encoding == CompressionEncoding.Identity) {
            return true;
        }
        if (encoding == CompressionEncoding.Gzip) {
            return (_.mask & 2) != 0;
        }
        if (encoding == CompressionEncoding.Deflate) {
            return (_.mask & 4) != 0;
        }
        if (encoding == CompressionEncoding.Zstd) {
            return (_.mask & 8) != 0;
        }
        return false;
    }

    /// Returns true if no compression encodings are enabled.
    pub fn isEmpty(): bool {
        return _.mask == 0;
    }

    /// Formats the `grpc-accept-encoding` header value (e.g. `"gzip,deflate,zstd,identity"`).
    pub fn formatAcceptHeader(out: []u8): usize {
        let pos: usize = 0;
        if ((_.mask & 2) != 0) {
            pos = appendStrToSlice("gzip", out, pos);
        }
        if ((_.mask & 4) != 0) {
            if (pos > 0) { pos = appendStrToSlice(",", out, pos); }
            pos = appendStrToSlice("deflate", out, pos);
        }
        if ((_.mask & 8) != 0) {
            if (pos > 0) { pos = appendStrToSlice(",", out, pos); }
            pos = appendStrToSlice("zstd", out, pos);
        }
        if (pos > 0) {
            pos = appendStrToSlice(",identity", out, pos);
        } else {
            pos = appendStrToSlice("identity", out, pos);
        }
        return pos;
    }

    /// Parses a comma-separated `grpc-accept-encoding` header into `EnabledCompressionEncodings`.
    pub static fn fromAcceptHeader(header: string): EnabledCompressionEncodings {
        let out = EnabledCompressionEncodings.new();
        let start: usize = 0;
        let i: usize = 0;
        while (i <= header.len) {
            if (i == header.len || header[i] == 44) {
                let s = start;
                let e = i;
                while (s < e && (header[s] == 32 || header[s] == 9)) {
                    s += 1;
                }
                while (e > s && (header[e - 1] == 32 || header[e - 1] == 9)) {
                    e -= 1;
                }
                if (e > s) {
                    if (enc := CompressionEncoding.fromStr(header[s..e])) {
                        out.enable(enc);
                    }
                }
                start = i + 1;
            }
            i += 1;
        }
        return out;
    }
}

/// Appends `src` into `out` starting at `pos`. Returns new offset.
pub fn appendStrToSlice(src: string, out: []u8, pos: usize): usize {
    if (pos + src.len > out.len) {
        return pos;
    }
    let i: usize = 0;
    while (i < src.len) {
        out[pos + i] = src[i];
        i += 1;
    }
    return pos + src.len;
}

/// Settings controlling how a single message should be compressed.
/// Mirrors `tonic::codec::SingleMessageCompressionOverride`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum SingleMessageCompressionOverride {
    /// Inherit the compression configuration from the client/server.
    Inherit,
    /// Disable compression for this specific message.
    Disable,
}

/// Internal compression parameters passed to `compress` / `decompress`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct CompressionSettings {
    pub encoding: CompressionEncoding,
    pub buffer_growth_interval: usize,

    /// Creates default `CompressionSettings` for `encoding`.
    pub static fn new(enc: CompressionEncoding): CompressionSettings {
        return CompressionSettings {
            encoding: enc,
            buffer_growth_interval: DEFAULT_BUFFER_SIZE,
        };
    }
}

/// Computes IEEE 802.3 CRC-32 checksum over `data` (used by RFC 1952 Gzip framing).
@cfg(FEATURE_GZIP)
pub fn crc32Compute(data: []const u8): u32 {
    let crc: u32 = 4294967295;
    let i: usize = 0;
    while (i < data.len) {
        crc = crc ^ (data[i] as u32);
        let bit: u8 = 0;
        while (bit < 8) {
            if ((crc & 1) != 0) {
                crc = (crc >> 1) ^ 3988292384;
            } else {
                crc = crc >> 1;
            }
            bit += 1;
        }
        i += 1;
    }
    return crc ^ 4294967295;
}

/// Computes RFC 1950 Adler-32 checksum over `data` (used by zlib/deflate framing).
@cfg(FEATURE_DEFLATE)
pub fn adler32Compute(data: []const u8): u32 {
    let a: u32 = 1;
    let b: u32 = 0;
    let i: usize = 0;
    while (i < data.len) {
        a = (a + (data[i] as u32)) % 65521;
        b = (b + a) % 65521;
        i += 1;
    }
    return (b << 16) | a;
}

/// Wraps `src` into a valid RFC 1952 Gzip stream (10-byte header + stored DEFLATE block + CRC32 + ISIZE).
/// Returns total bytes written, or `0` if `out` is too small.
@cfg(FEATURE_GZIP)
pub fn gzipCompressStored(src: []const u8, out: []u8): usize {
    if (src.len > 65535) {
        return 0;
    }
    const total = 10 + 5 + src.len + 8;
    if (total > out.len) {
        return 0;
    }
    // RFC 1952 Gzip header
    out[0] = 31;  // ID1 (0x1f)
    out[1] = 139; // ID2 (0x8b)
    out[2] = 8;   // CM = deflate
    out[3] = 0;   // FLG
    out[4] = 0;   // MTIME
    out[5] = 0;
    out[6] = 0;
    out[7] = 0;
    out[8] = 0;   // XFL
    out[9] = 255; // OS = unknown
    // DEFLATE stored block (BFINAL=1, BTYPE=00)
    const slen: u16 = src.len as u16;
    const nlen: u16 = 65535 - slen;
    out[10] = 1;
    out[11] = (slen & 255) as u8;
    out[12] = ((slen >> 8) & 255) as u8;
    out[13] = (nlen & 255) as u8;
    out[14] = ((nlen >> 8) & 255) as u8;
    let i: usize = 0;
    while (i < src.len) {
        out[15 + i] = src[i];
        i += 1;
    }
    const crc = crc32Compute(src);
    const input_size: u32 = src.len as u32;
    const t = 15 + src.len;
    out[t] = (crc & 255) as u8;
    out[t + 1] = ((crc >> 8) & 255) as u8;
    out[t + 2] = ((crc >> 16) & 255) as u8;
    out[t + 3] = ((crc >> 24) & 255) as u8;
    out[t + 4] = (input_size & 255) as u8;
    out[t + 5] = ((input_size >> 8) & 255) as u8;
    out[t + 6] = ((input_size >> 16) & 255) as u8;
    out[t + 7] = ((input_size >> 24) & 255) as u8;
    return total;
}

/// Decompresses an RFC 1952 Gzip stored-block stream into `out`, verifying magic bytes and CRC32.
/// Returns bytes written, or `-1` on invalid format/checksum.
@cfg(FEATURE_GZIP)
pub fn gzipDecompressStored(src: []const u8, out: []u8): i64 {
    if (src.len < 23) {
        return -1;
    }
    if (src[0] != 31 || src[1] != 139 || src[2] != 8) {
        return -1;
    }
    const slen: usize = (src[11] as usize) | ((src[12] as usize) << 8);
    if (15 + slen + 8 > src.len || slen > out.len) {
        return -1;
    }
    let i: usize = 0;
    while (i < slen) {
        out[i] = src[15 + i];
        i += 1;
    }
    const expected_crc = crc32Compute(out[0..slen]);
    const t = 15 + slen;
    const got_crc: u32 = (src[t] as u32)
        | ((src[t + 1] as u32) << 8)
        | ((src[t + 2] as u32) << 16)
        | ((src[t + 3] as u32) << 24);
    if (expected_crc != got_crc) {
        return -1;
    }
    return slen as i64;
}

/// Wraps `src` into an RFC 1950 zlib/deflate stored-block stream with Adler-32 trailer.
@cfg(FEATURE_DEFLATE)
pub fn deflateCompressStored(src: []const u8, out: []u8): usize {
    if (src.len > 65535) {
        return 0;
    }
    const total = 2 + 5 + src.len + 4;
    if (total > out.len) {
        return 0;
    }
    out[0] = 120; // CMF = 0x78
    out[1] = 1;   // FLG = 0x01
    const slen: u16 = src.len as u16;
    const nlen: u16 = 65535 - slen;
    out[2] = 1;
    out[3] = (slen & 255) as u8;
    out[4] = ((slen >> 8) & 255) as u8;
    out[5] = (nlen & 255) as u8;
    out[6] = ((nlen >> 8) & 255) as u8;
    let i: usize = 0;
    while (i < src.len) {
        out[7 + i] = src[i];
        i += 1;
    }
    const adler = adler32Compute(src);
    const t = 7 + src.len;
    out[t] = ((adler >> 24) & 255) as u8;
    out[t + 1] = ((adler >> 16) & 255) as u8;
    out[t + 2] = ((adler >> 8) & 255) as u8;
    out[t + 3] = (adler & 255) as u8;
    return total;
}

/// Decompresses an RFC 1950 zlib/deflate stored-block stream into `out`, verifying Adler-32.
@cfg(FEATURE_DEFLATE)
pub fn deflateDecompressStored(src: []const u8, out: []u8): i64 {
    if (src.len < 11) {
        return -1;
    }
    if ((src[0] & 15) != 8) {
        return -1;
    }
    const slen: usize = (src[3] as usize) | ((src[4] as usize) << 8);
    if (7 + slen + 4 > src.len || slen > out.len) {
        return -1;
    }
    let i: usize = 0;
    while (i < slen) {
        out[i] = src[7 + i];
        i += 1;
    }
    const expected = adler32Compute(out[0..slen]);
    const t = 7 + slen;
    const got: u32 = ((src[t] as u32) << 24)
        | ((src[t + 1] as u32) << 16)
        | ((src[t + 2] as u32) << 8)
        | (src[t + 3] as u32);
    if (expected != got) {
        return -1;
    }
    return slen as i64;
}

/// Compresses `src` using the selected `CompressionEncoding` into `out`.
/// Returns bytes written, or `0` on failure.
pub fn compressMessage(encoding: CompressionEncoding, src: []const u8, out: []u8): usize {
    if (encoding == CompressionEncoding.Gzip) {
        return gzipCompressStored(src, out);
    }
    if (encoding == CompressionEncoding.Deflate) {
        return deflateCompressStored(src, out);
    }
    // Identity or Zstd raw fallback
    if (src.len > out.len) {
        return 0;
    }
    let i: usize = 0;
    while (i < src.len) {
        out[i] = src[i];
        i += 1;
    }
    return src.len;
}

/// Decompresses `src` using `encoding` into `out`. Returns bytes written, or `-1` on error.
pub fn decompressMessage(encoding: CompressionEncoding, src: []const u8, out: []u8): i64 {
    if (encoding == CompressionEncoding.Gzip) {
        return gzipDecompressStored(src, out);
    }
    if (encoding == CompressionEncoding.Deflate) {
        return deflateDecompressStored(src, out);
    }
    if (src.len > out.len) {
        return -1;
    }
    let i: usize = 0;
    while (i < src.len) {
        out[i] = src[i];
        i += 1;
    }
    return src.len as i64;
}
