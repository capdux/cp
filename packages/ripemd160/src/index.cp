// Source: npm/ripemd160@2.0.3 (https://github.com/crypto-browserify/ripemd160, MIT) | Upstream LOC: 167 -> CP LOC: 194 (116.2%)
const std = @import("std");
import { hexVal, eqIgnoreCase } from "cap:ascii";
import { encodeStandardSlice } from "cap:base64";
import { Ripemd160 as CoreRipemd160, RIPEMD160_DIGEST_LEN, RIPEMD160_BLOCK_LEN } from "ripemd";

pub const DIGEST_LEN: usize = RIPEMD160_DIGEST_LEN;
pub const BLOCK_LEN: usize = RIPEMD160_BLOCK_LEN;
pub const HEX_LEN: usize = 40;
pub const BASE64_LEN: usize = 28;

pub const RipemdError = error {
    HashAlreadyFinalized,
    BufferTooSmall,
    InvalidHexInput,
    InvalidEncoding,
};

pub enum InputEncoding {
    utf8,
    hex,
    latin1,
}

pub enum DigestEncoding {
    raw,
    hex,
    base64,
}

pub fn parseInputEncoding(name: string): RipemdError!InputEncoding {
    if (eqIgnoreCase(name, "utf8") || eqIgnoreCase(name, "utf-8")) return InputEncoding.utf8;
    if (eqIgnoreCase(name, "hex")) return InputEncoding.hex;
    if (eqIgnoreCase(name, "latin1") || eqIgnoreCase(name, "binary")) return InputEncoding.latin1;
    return RipemdError.InvalidEncoding;
}

pub fn parseDigestEncoding(name: string): RipemdError!DigestEncoding {
    if (eqIgnoreCase(name, "raw") || eqIgnoreCase(name, "buffer")) return DigestEncoding.raw;
    if (eqIgnoreCase(name, "hex")) return DigestEncoding.hex;
    if (eqIgnoreCase(name, "base64")) return DigestEncoding.base64;
    return RipemdError.InvalidEncoding;
}

pub struct RIPEMD160 {
    inner: CoreRipemd160,
    finalized: bool,

    pub static fn new(): RIPEMD160 {
        return RIPEMD160 {
            inner: CoreRipemd160.new(),
            finalized: false,
        };
    }

    pub fn reset(*_) {
        _.inner.reset();
        _.finalized = false;
    }

    pub fn clone(): RIPEMD160 {
        return RIPEMD160 {
            inner: _.inner,
            finalized: _.finalized,
        };
    }

    pub fn bytesProcessed(): u64 {
        return _.inner.total_len;
    }

    pub fn isFinalized(): bool {
        return _.finalized;
    }

    pub fn update(*_, data: []const u8): RipemdError!void {
        if (_.finalized) return RipemdError.HashAlreadyFinalized;
        _.inner.updateStr(data);
    }

    pub fn updateStr(*_, s: string): RipemdError!void {
        return _.update(s);
    }

    pub fn updateEncoded(*_, data: string, encoding: InputEncoding): RipemdError!void {
        if (_.finalized) return RipemdError.HashAlreadyFinalized;
        if (encoding == InputEncoding.utf8 || encoding == InputEncoding.latin1) {
            _.inner.updateStr(data);
            return;
        }
        if ((data.len & 1) != 0) return RipemdError.InvalidHexInput;
        let chunk: [64]u8 = undefined;
        let ci: usize = 0;
        let i: usize = 0;
        while (i < data.len) {
            const hi = hexVal(data[i]) ?? return RipemdError.InvalidHexInput;
            const lo = hexVal(data[i + 1]) ?? return RipemdError.InvalidHexInput;
            chunk[ci] = (hi << 4) | lo;
            ci += 1;
            if (ci == 64) {
                _.inner.updateStr(chunk[0..64]);
                ci = 0;
            }
            i += 2;
        }
        if (ci > 0) {
            _.inner.updateStr(chunk[0..ci]);
        }
    }

    pub fn digest(*_, out: []u8): RipemdError![]u8 {
        if (_.finalized) return RipemdError.HashAlreadyFinalized;
        if (out.len < DIGEST_LEN) return RipemdError.BufferTooSmall;
        _.finalized = true;
        _.inner.finalize(out[0..DIGEST_LEN]);
        return out[0..DIGEST_LEN];
    }

    pub fn digestBytes(*_): RipemdError![DIGEST_LEN]u8 {
        let out: [DIGEST_LEN]u8 = undefined;
        * = try _.digest(out[0..DIGEST_LEN]);
        return out;
    }

    pub fn digestHex(*_, out: []u8): RipemdError![]u8 {
        if (_.finalized) return RipemdError.HashAlreadyFinalized;
        if (out.len < HEX_LEN) return RipemdError.BufferTooSmall;
        _.finalized = true;
        * = _.inner.finalizeHex(out[0..HEX_LEN]);
        return out[0..HEX_LEN];
    }

    pub fn digestBase64(*_, out: []u8): RipemdError![]u8 {
        if (_.finalized) return RipemdError.HashAlreadyFinalized;
        if (out.len < BASE64_LEN) return RipemdError.BufferTooSmall;
        let raw: [DIGEST_LEN]u8 = undefined;
        _.finalized = true;
        _.inner.finalize(raw[0..DIGEST_LEN]);
        const written = encodeStandardSlice(raw[0..DIGEST_LEN], out[0..BASE64_LEN]) catch return RipemdError.BufferTooSmall;
        return out[0..written];
    }

    pub fn digestAlloc(*_, alloc: std.mem.Allocator, encoding: DigestEncoding): ![]u8 {
        if (encoding == DigestEncoding.raw) {
            const buf = try unsafe { alloc.alloc(u8, DIGEST_LEN) };
            errdefer { unsafe { alloc.free(buf); } }
            * = try _.digest(buf);
            return buf;
        }
        if (encoding == DigestEncoding.hex) {
            const buf = try unsafe { alloc.alloc(u8, HEX_LEN) };
            errdefer { unsafe { alloc.free(buf); } }
            * = try _.digestHex(buf);
            return buf;
        }
        const buf = try unsafe { alloc.alloc(u8, BASE64_LEN) };
        errdefer { unsafe { alloc.free(buf); } }
        * = try _.digestBase64(buf);
        return buf;
    }
}

pub fn createHash(): RIPEMD160 {
    return RIPEMD160.new();
}

pub fn ripemd160(data: []const u8): [DIGEST_LEN]u8 {
    let h = RIPEMD160.new();
    h.inner.updateStr(data);
    let out: [DIGEST_LEN]u8 = undefined;
    h.inner.finalize(out[0..DIGEST_LEN]);
    return out;
}

pub fn ripemd160Hex(data: []const u8, out: []u8): RipemdError![]u8 {
    let h = RIPEMD160.new();
    try h.update(data);
    return h.digestHex(out);
}

pub fn ripemd160Base64(data: []const u8, out: []u8): RipemdError![]u8 {
    let h = RIPEMD160.new();
    try h.update(data);
    return h.digestBase64(out);
}

pub fn verifyHex(data: []const u8, expected_hex: string): bool {
    if (expected_hex.len != HEX_LEN) return false;
    let actual: [HEX_LEN]u8 = undefined;
    let h = RIPEMD160.new();
    h.inner.updateStr(data);
    * = h.inner.finalizeHex(actual[0..HEX_LEN]);
    return eqIgnoreCase(actual[0..HEX_LEN], expected_hex);
}
