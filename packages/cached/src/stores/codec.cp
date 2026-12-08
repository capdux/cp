// Binary cache value codecs, key namespacing, cache warmer & batch helpers

import { bytesEq } from "../traits.cp";
import { CacheVec, cloneKeyBytes, freeKeyBytes } from "../traits.cp";

// ============================================================================
// BinaryCodec — Zero-Dependency Portable Little-Endian Value Encoder / Decoder
// ============================================================================

pub err CodecError {
    UnexpectedEof,
    InvalidTag,
    BufferTooSmall,
    OutOfMemory,
}

/// Tag byte identifying encoded primitive types in `BinaryCodec`.
pub enum CodecValueTag: u8 {
    Null = 0,
    Bool = 1,
    I64 = 2,
    U64 = 3,
    F64 = 4,
    Bytes = 5,
    String = 6,
}

/// Sequential binary encoder for building cached value payloads.
pub struct BinaryCodecWriter {
    pub buf: CacheVec<u8>,

    pub static fn new(): BinaryCodecWriter {
        return BinaryCodecWriter {
            buf: CacheVec<u8>.withCapacity(64),
        };
    }

    pub static fn withCapacity(cap: usize): BinaryCodecWriter {
        return BinaryCodecWriter {
            buf: CacheVec<u8>.withCapacity(cap),
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit();
    }

    pub fn clear(*_) {
        _.buf.clear();
    }

    pub fn asBytes(): []const u8 {
        return _.buf.asSlice();
    }

    pub fn writeNull(*_): bool {
        return _.buf.push(@intFromEnum(CodecValueTag.Null));
    }

    pub fn writeBool(*_, v: bool): bool {
        if (!_.buf.push(@intFromEnum(CodecValueTag.Bool))) return false;
        return _.buf.push(if (v) 1 else 0);
    }

    pub fn writeU64(*_, v: u64): bool {
        if (!_.buf.push(@intFromEnum(CodecValueTag.U64))) return false;
        let raw: [8]u8 = [
            (v & 0xff) as u8,
            ((v >> 8) & 0xff) as u8,
            ((v >> 16) & 0xff) as u8,
            ((v >> 24) & 0xff) as u8,
            ((v >> 32) & 0xff) as u8,
            ((v >> 40) & 0xff) as u8,
            ((v >> 48) & 0xff) as u8,
            ((v >> 56) & 0xff) as u8,
        ];
        return _.buf.pushSlice(raw[0..8]);
    }

    pub fn writeI64(*_, v: i64): bool {
        if (!_.buf.push(@intFromEnum(CodecValueTag.I64))) return false;
        const u: u64 = @bitCast(v);
        let raw: [8]u8 = [
            (u & 0xff) as u8,
            ((u >> 8) & 0xff) as u8,
            ((u >> 16) & 0xff) as u8,
            ((u >> 24) & 0xff) as u8,
            ((u >> 32) & 0xff) as u8,
            ((u >> 40) & 0xff) as u8,
            ((u >> 48) & 0xff) as u8,
            ((u >> 56) & 0xff) as u8,
        ];
        return _.buf.pushSlice(raw[0..8]);
    }

    pub fn writeF64(*_, v: f64): bool {
        if (!_.buf.push(@intFromEnum(CodecValueTag.F64))) return false;
        const u: u64 = @bitCast(v);
        let raw: [8]u8 = [
            (u & 0xff) as u8,
            ((u >> 8) & 0xff) as u8,
            ((u >> 16) & 0xff) as u8,
            ((u >> 24) & 0xff) as u8,
            ((u >> 32) & 0xff) as u8,
            ((u >> 40) & 0xff) as u8,
            ((u >> 48) & 0xff) as u8,
            ((u >> 56) & 0xff) as u8,
        ];
        return _.buf.pushSlice(raw[0..8]);
    }

    pub fn writeBytes(*_, data: []const u8): bool {
        if (!_.buf.push(@intFromEnum(CodecValueTag.Bytes))) return false;
        const n = data.len as u32;
        let len_raw: [4]u8 = [
            (n & 0xff) as u8,
            ((n >> 8) & 0xff) as u8,
            ((n >> 16) & 0xff) as u8,
            ((n >> 24) & 0xff) as u8,
        ];
        if (!_.buf.pushSlice(len_raw[0..4])) return false;
        return _.buf.pushSlice(data);
    }

    pub fn writeString(*_, text: []const u8): bool {
        if (!_.buf.push(@intFromEnum(CodecValueTag.String))) return false;
        const n = text.len as u32;
        let len_raw: [4]u8 = [
            (n & 0xff) as u8,
            ((n >> 8) & 0xff) as u8,
            ((n >> 16) & 0xff) as u8,
            ((n >> 24) & 0xff) as u8,
        ];
        if (!_.buf.pushSlice(len_raw[0..4])) return false;
        return _.buf.pushSlice(text);
    }
}

/// Zero-copy sequential binary reader decoding payloads produced by `BinaryCodecWriter`.
pub struct BinaryCodecReader {
    pub data: []const u8,
    pub pos: usize,

    pub static fn new(data: []const u8): BinaryCodecReader {
        return BinaryCodecReader {
            data: data,
            pos: 0,
        };
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) return 0;
        return _.data.len - _.pos;
    }

    pub fn peekTag(): CodecValueTag ! CodecError {
        if (_.pos >= _.data.len) return CodecError.UnexpectedEof;
        const b = _.data[_.pos];
        if (b == 0) return CodecValueTag.Null;
        if (b == 1) return CodecValueTag.Bool;
        if (b == 2) return CodecValueTag.I64;
        if (b == 3) return CodecValueTag.U64;
        if (b == 4) return CodecValueTag.F64;
        if (b == 5) return CodecValueTag.Bytes;
        if (b == 6) return CodecValueTag.String;
        return CodecError.InvalidTag;
    }

    pub fn readBool(*_): bool ! CodecError {
        if (_.pos + 2 > _.data.len) return CodecError.UnexpectedEof;
        if (_.data[_.pos] != @intFromEnum(CodecValueTag.Bool)) return CodecError.InvalidTag;
        const v = _.data[_.pos + 1] != 0;
        _.pos += 2;
        return v;
    }

    pub fn readU64(*_): u64 ! CodecError {
        if (_.pos + 9 > _.data.len) return CodecError.UnexpectedEof;
        if (_.data[_.pos] != @intFromEnum(CodecValueTag.U64)) return CodecError.InvalidTag;
        const p = _.pos + 1;
        const u: u64 = (_.data[p] as u64) |
            ((_.data[p + 1] as u64) << 8) |
            ((_.data[p + 2] as u64) << 16) |
            ((_.data[p + 3] as u64) << 24) |
            ((_.data[p + 4] as u64) << 32) |
            ((_.data[p + 5] as u64) << 40) |
            ((_.data[p + 6] as u64) << 48) |
            ((_.data[p + 7] as u64) << 56);
        _.pos += 9;
        return u;
    }

    pub fn readI64(*_): i64 ! CodecError {
        if (_.pos + 9 > _.data.len) return CodecError.UnexpectedEof;
        if (_.data[_.pos] != @intFromEnum(CodecValueTag.I64)) return CodecError.InvalidTag;
        const p = _.pos + 1;
        const u: u64 = (_.data[p] as u64) |
            ((_.data[p + 1] as u64) << 8) |
            ((_.data[p + 2] as u64) << 16) |
            ((_.data[p + 3] as u64) << 24) |
            ((_.data[p + 4] as u64) << 32) |
            ((_.data[p + 5] as u64) << 40) |
            ((_.data[p + 6] as u64) << 48) |
            ((_.data[p + 7] as u64) << 56);
        _.pos += 9;
        return @bitCast(u);
    }

    pub fn readF64(*_): f64 ! CodecError {
        if (_.pos + 9 > _.data.len) return CodecError.UnexpectedEof;
        if (_.data[_.pos] != @intFromEnum(CodecValueTag.F64)) return CodecError.InvalidTag;
        const p = _.pos + 1;
        const u: u64 = (_.data[p] as u64) |
            ((_.data[p + 1] as u64) << 8) |
            ((_.data[p + 2] as u64) << 16) |
            ((_.data[p + 3] as u64) << 24) |
            ((_.data[p + 4] as u64) << 32) |
            ((_.data[p + 5] as u64) << 40) |
            ((_.data[p + 6] as u64) << 48) |
            ((_.data[p + 7] as u64) << 56);
        _.pos += 9;
        return @bitCast(u);
    }

    pub fn readBytes(*_): []const u8 ! CodecError {
        if (_.pos + 5 > _.data.len) return CodecError.UnexpectedEof;
        const tag = _.data[_.pos];
        if (tag != @intFromEnum(CodecValueTag.Bytes) && tag != @intFromEnum(CodecValueTag.String)) {
            return CodecError.InvalidTag;
        }
        const p = _.pos + 1;
        const n: usize = ((_.data[p] as u32) |
            ((_.data[p + 1] as u32) << 8) |
            ((_.data[p + 2] as u32) << 16) |
            ((_.data[p + 3] as u32) << 24)) as usize;
        const start = _.pos + 5;
        if (start + n > _.data.len) return CodecError.UnexpectedEof;
        _.pos = start + n;
        return _.data[start .. start + n];
    }
}

// ============================================================================
// KeyNamespace — Scoped Key Prefixing & Unprefixing Helper
// ============================================================================

/// Builds isolated namespaced keys (`<namespace><sep><key>`) for sharing a single cache store
/// across multiple logical tenants or subsystems.
pub struct KeyNamespace {
    pub prefix: []u8,
    pub separator: u8,

    pub static fn new(prefix: []const u8, separator: u8): KeyNamespace {
        const copy = cloneKeyBytes(prefix) catch {
            let e: [0]u8 = [];
            return KeyNamespace { prefix: e[0..0], separator: separator };
        };
        return KeyNamespace {
            prefix: copy,
            separator: separator,
        };
    }

    pub static fn colon(prefix: []const u8): KeyNamespace {
        return KeyNamespace.new(prefix, ':');
    }

    pub fn deinit(*_) {
        freeKeyBytes(_.prefix);
        let e: [0]u8 = [];
        _.prefix = e[0..0];
    }

    pub fn formatKey(key: []const u8): CacheVec<u8> {
        let out = CacheVec<u8>.withCapacity(_.prefix.len + key.len + 1);
        if (_.prefix.len > 0) {
            * = out.pushSlice(_.prefix);
            * = out.push(_.separator);
        }
        * = out.pushSlice(key);
        return out;
    }

    /// Strips the namespace prefix if present, returning the inner key slice or `null`.
    pub fn stripPrefix(full_key: []const u8): ([]const u8)? {
        if (_.prefix.len == 0) return full_key;
        if (full_key.len <= _.prefix.len) return null;
        if (!bytesEq(full_key[0.._.prefix.len], _.prefix)) return null;
        if (full_key[_.prefix.len] != _.separator) return null;
        return full_key[(_.prefix.len + 1)..full_key.len];
    }

    /// Creates a nested child namespace (`parent:child`).
    pub fn child(sub: []const u8): KeyNamespace {
        let combined = _.formatKey(sub);
        defer combined.deinit();
        return KeyNamespace.new(combined.asSlice(), _.separator);
    }
}
