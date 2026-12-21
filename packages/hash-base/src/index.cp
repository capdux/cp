// Source: npm/hash-base@3.1.2 (https://github.com/crypto-browserify/hash-base, MIT) | Upstream LOC: 129 -> CP LOC: 147 (114.0%)
const std = @import("std");
import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";

pub enum Encoding { Raw, Utf8, Hex, Base64, Latin1 }

pub error HashBaseError {
    DigestAlreadyCalled, UpdateNotImplemented, DigestNotImplemented,
    InvalidEncoding, InvalidHexLength, InvalidHexCharacter, InvalidBase64, OutOfMemory,
}

pub type BlockUpdateFn = *const fn (*anyopaque, []const u8) void;
pub type DigestFinalizeFn = *const fn (*anyopaque, std.mem.Allocator, []const u8, usize, [4]u32) HashBaseError![]u8;

fn hexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn toBuffer(alloc: std.mem.Allocator, data: []const u8, encoding: Encoding): HashBaseError![]u8 {
    if (encoding == Encoding.Raw || encoding == Encoding.Utf8 || encoding == Encoding.Latin1) {
        return unsafe { alloc.dupe(u8, data) } catch return HashBaseError.OutOfMemory;
    }
    if (encoding == Encoding.Hex) {
        if (data.len % 2 != 0) return HashBaseError.InvalidHexLength;
        let out = unsafe { alloc.alloc(u8, data.len / 2) } catch return HashBaseError.OutOfMemory;
        let i: usize = 0;
        while (i < out.len) {
            const hi = hexNibble(data[i * 2]) orelse { unsafe { alloc.free(out); } return HashBaseError.InvalidHexCharacter; };
            const lo = hexNibble(data[i * 2 + 1]) orelse { unsafe { alloc.free(out); } return HashBaseError.InvalidHexCharacter; };
            out[i] = (hi << 4) | lo;
            i += 1;
        }
        return out;
    }
    if (encoding == Encoding.Base64) {
        return decodeAlloc(alloc, data, Base64Variant.Standard) catch return HashBaseError.InvalidBase64;
    }
    return HashBaseError.InvalidEncoding;
}

pub fn encodeDigest(alloc: std.mem.Allocator, raw: []const u8, encoding: Encoding): HashBaseError![]u8 {
    if (encoding == Encoding.Raw || encoding == Encoding.Utf8 || encoding == Encoding.Latin1) {
        return unsafe { alloc.dupe(u8, raw) } catch return HashBaseError.OutOfMemory;
    }
    if (encoding == Encoding.Hex) {
        const hex = "0123456789abcdef";
        let out = unsafe { alloc.alloc(u8, raw.len * 2) } catch return HashBaseError.OutOfMemory;
        let i: usize = 0;
        while (i < raw.len) {
            out[i * 2] = hex[@as(usize, raw[i] >> 4)];
            out[i * 2 + 1] = hex[@as(usize, raw[i] & 0x0f)];
            i += 1;
        }
        return out;
    }
    if (encoding == Encoding.Base64) {
        return encodeAlloc(alloc, raw, Base64Variant.Standard) catch return HashBaseError.OutOfMemory;
    }
    return HashBaseError.InvalidEncoding;
}

pub struct HashBase {
    pub alloc: std.mem.Allocator,
    pub _block: []u8,
    pub _block_size: usize,
    pub _block_offset: usize,
    pub _length: [4]u32,
    pub _finalized: bool,
    pub _ctx: (*anyopaque)?,
    pub _update_fn: BlockUpdateFn?,
    pub _digest_fn: DigestFinalizeFn?,

    pub static fn init(alloc: std.mem.Allocator, block_size: usize): HashBaseError!HashBase {
        const buf = unsafe { alloc.alloc(u8, block_size) } catch return HashBaseError.OutOfMemory;
        @memset(buf, 0);
        return HashBase { alloc: alloc, _block: buf, _block_size: block_size, _block_offset: 0, _length: [0, 0, 0, 0], _finalized: false, _ctx: null, _update_fn: null, _digest_fn: null };
    }

    pub static fn initWithHooks(alloc: std.mem.Allocator, block_size: usize, ctx: *anyopaque, update_fn: BlockUpdateFn, digest_fn: DigestFinalizeFn): HashBaseError!HashBase {
        let base = try HashBase.init(alloc, block_size);
        base._ctx = ctx; base._update_fn = update_fn; base._digest_fn = digest_fn;
        return base;
    }

    pub fn deinit(*_) { @memset(_._block, 0); unsafe { _.alloc.free(_._block); } _._block_offset = 0; }
    pub fn _transform(*_, chunk: []const u8, encoding: Encoding): HashBaseError!void { try _.updateEncoded(chunk, encoding); }
    pub fn _flush(*_): HashBaseError![]u8 { return try _.digest(Encoding.Raw); }
    pub fn update(*_, data: []const u8): HashBaseError!void { try _.updateEncoded(data, Encoding.Raw); }

    pub fn updateEncoded(*_, data: []const u8, encoding: Encoding): HashBaseError!void {
        if (_._finalized) return HashBaseError.DigestAlreadyCalled;
        const owned = if (encoding == Encoding.Raw || encoding == Encoding.Utf8 || encoding == Encoding.Latin1) null else try toBuffer(_.alloc, data, encoding);
        defer if (b := owned) unsafe { _.alloc.free(b); }
        const buf = owned orelse data;

        let offset: usize = 0;
        while (_._block_offset + buf.len - offset >= _._block_size) {
            const need = _._block_size - _._block_offset;
            @memcpy(_._block[_._block_offset.._._block_size], buf[offset .. offset + need]);
            offset += need;
            try _._update();
            _._block_offset = 0;
        }
        const rem = buf.len - offset;
        if (rem > 0) {
            @memcpy(_._block[_._block_offset .. _._block_offset + rem], buf[offset..]);
            _._block_offset += rem;
        }
        let j: usize = 0;
        let carry: u64 = @as(u64, @intCast(buf.len)) * 8;
        while (carry > 0 && j < 4) {
            const sum: u64 = @as(u64, _._length[j]) + carry;
            _._length[j] = @as(u32, @intCast(sum & 0xffffffff));
            carry = sum >> 32;
            j += 1;
        }
    }

    pub fn _update(*_): HashBaseError!void {
        if (f := _._update_fn) { if (ctx := _._ctx) { f(ctx, _._block); return; } }
        return HashBaseError.UpdateNotImplemented;
    }

    pub fn digest(*_, encoding: Encoding): HashBaseError![]u8 {
        if (_._finalized) return HashBaseError.DigestAlreadyCalled;
        _._finalized = true;
        const raw = try _._digest();
        const res = if (encoding == Encoding.Raw) raw else blk: {
            defer { unsafe { _.alloc.free(raw); } }
            break :blk try encodeDigest(_.alloc, raw, encoding);
        };
        @memset(_._block, 0);
        _._block_offset = 0;
        _._length = [0, 0, 0, 0];
        return res;
    }

    pub fn _digest(*_): HashBaseError![]u8 {
        if (f := _._digest_fn) { if (ctx := _._ctx) return try f(ctx, _.alloc, _._block, _._block_offset, _._length); }
        return HashBaseError.DigestNotImplemented;
    }

    pub fn totalBitLength(*_): u64 { return @as(u64, _._length[0]) | (@as(u64, _._length[1]) << 32); }
}
