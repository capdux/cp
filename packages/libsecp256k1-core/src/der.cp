// ASN.1 DER signature codec for secp256k1 ECDSA signatures.
// 1:1 port of crates.io/libsecp256k1-core/src/der.rs

import { SecpError } from "./error.cp";
import { Scalar } from "./scalar.cp";

/// Stack-allocated DER-encoded ECDSA signature buffer (up to 72 bytes).
pub struct SignatureArray {
    pub buf: [72]u8,
    pub length: usize,

    pub static fn new(size: usize): SignatureArray {
        return SignatureArray {
            buf: [0; 72],
            length: size,
        };
    }

    pub fn len(): usize {
        return _.length;
    }

    pub fn isEmpty(): bool {
        return _.length == 0;
    }

    pub fn asSlice(): []const u8 {
        return _.buf[0.._.length];
    }
}

/// Strict & lax ASN.1 DER decoder for ECDSA signatures.
pub struct Decoder {
    pub data: []const u8,
    pub pos: usize,

    pub static fn new(arr: []const u8): Decoder {
        return Decoder {
            data: arr,
            pos: 0,
        };
    }

    pub fn remainingLen(): usize {
        return _.data.len - _.pos;
    }

    pub fn read(*_): SecpError!u8 {
        if (_.pos >= _.data.len) {
            return SecpError.InvalidSignature;
        }
        let v: u8 = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    pub fn peek(forward: usize): SecpError!u8 {
        if (_.pos + forward >= _.data.len) {
            return SecpError.InvalidSignature;
        }
        return _.data[_.pos + forward];
    }

    pub fn peekSlice(len: usize): SecpError![]const u8 {
        if ((len == 0 && _.pos >= _.data.len) || (_.pos + len > _.data.len)) {
            return SecpError.InvalidSignature;
        }
        return _.data[_.pos .. _.pos + len];
    }

    pub fn skip(*_, len: usize): SecpError!void {
        if ((len == 0 && _.pos >= _.data.len) || (_.pos + len > _.data.len)) {
            return SecpError.InvalidSignature;
        }
        _.pos += len;
    }

    pub fn readConstructedSequence(*_): SecpError!void {
        let v: u8 = try _.read();
        if (v != 0x30) {
            return SecpError.InvalidSignature;
        }
    }

    pub fn readLen(*_): SecpError!usize {
        let b1: u8 = try _.read();
        if (b1 == 0xff) {
            return SecpError.InvalidSignature;
        }
        if ((b1 & 0x80) == 0) {
            return @as(usize, b1);
        }
        if (b1 == 0x80) {
            return SecpError.InvalidSignature;
        }
        let lenleft: usize = @as(usize, b1 & 0x7f);
        if (lenleft > _.remainingLen()) {
            return SecpError.InvalidSignature;
        }
        if ((try _.peek(0)) == 0) {
            return SecpError.InvalidSignature;
        }
        if (lenleft > @sizeOf(usize)) {
            return SecpError.InvalidSignature;
        }
        let ret: usize = 0;
        while (lenleft > 0) {
            let b: u8 = try _.read();
            ret = (ret << 8) | @as(usize, b);
            if (ret + lenleft > _.remainingLen()) {
                return SecpError.InvalidSignature;
            }
            lenleft -= 1;
        }
        if (ret < 128) {
            return SecpError.InvalidSignature;
        }
        return ret;
    }

    pub fn readInteger(*_): SecpError!Scalar {
        if ((try _.read()) != 0x02) {
            return SecpError.InvalidSignature;
        }
        let rlen: usize = try _.readLen();
        if (rlen == 0 || rlen > _.remainingLen()) {
            return SecpError.InvalidSignature;
        }
        if ((try _.peek(0)) == 0x00 && rlen > 1 && ((try _.peek(1)) & 0x80) == 0x00) {
            return SecpError.InvalidSignature;
        }
        if ((try _.peek(0)) == 0xff && rlen > 1 && ((try _.peek(1)) & 0x80) == 0x00) {
            return SecpError.InvalidSignature;
        }
        let overflow: bool = false;
        if (((try _.peek(0)) & 0x80) == 0x80) {
            overflow = true;
        }
        while (rlen > 0 && (try _.peek(0)) == 0) {
            rlen -= 1;
            * = try _.read();
        }
        if (rlen > 32) {
            overflow = true;
        }
        let int_val = Scalar.default();
        if (!overflow) {
            let b32: [32]u8 = [0; 32];
            let sl = try _.peekSlice(rlen);
            let i: usize = 0;
            while (i < rlen) : (i += 1) {
                b32[32 - rlen + i] = sl[i];
            }
            try _.skip(rlen);
            if (int_val.setB32(b32)) {
                overflow = true;
            }
        }
        if (overflow) {
            int_val = Scalar.default();
        }
        return int_val;
    }

    pub fn readSeqLenLax(*_): SecpError!usize {
        let len: u8 = try _.read();
        if ((len & 0x80) != 0x00) {
            len -= 0x80;
            if (@as(usize, len) > _.remainingLen()) {
                return SecpError.InvalidSignature;
            }
            try _.skip(@as(usize, len));
        }
        return @as(usize, len);
    }

    pub fn readLenLax(*_): SecpError!usize {
        let ret: usize = 0;
        let len: u8 = try _.read();
        if ((len & 0x80) != 0x00) {
            len -= 0x80;
            if (@as(usize, len) > _.remainingLen()) {
                return SecpError.InvalidSignature;
            }
            while (len > 0 && (try _.peek(0)) == 0) {
                try _.skip(1);
                len -= 1;
            }
            if (@as(usize, len) >= @sizeOf(usize)) {
                return SecpError.InvalidSignature;
            }
            while (len > 0) {
                let b: u8 = try _.read();
                ret = (ret << 8) + @as(usize, b);
                len -= 1;
            }
        } else {
            ret = @as(usize, len);
        }
        if (ret > _.remainingLen()) {
            return SecpError.InvalidSignature;
        }
        return ret;
    }

    pub fn readIntegerLax(*_): SecpError!Scalar {
        if ((try _.read()) != 0x02) {
            return SecpError.InvalidSignature;
        }
        let len: usize = try _.readLenLax();
        while (len > 0 && (try _.peek(0)) == 0) {
            len -= 1;
            try _.skip(1);
        }
        let overflow: bool = false;
        if (len > 32) {
            overflow = true;
        }
        let int_val = Scalar.default();
        if (!overflow) {
            let b32: [32]u8 = [0; 32];
            let sl = try _.peekSlice(len);
            let i: usize = 0;
            while (i < len) : (i += 1) {
                b32[32 - len + i] = sl[i];
            }
            try _.skip(len);
            if (int_val.setB32(b32)) {
                overflow = true;
            }
        }
        if (overflow) {
            int_val = Scalar.default();
        }
        return int_val;
    }
}

/// Encode (r, s) scalars into canonical ASN.1 DER signature bytes.
pub fn encodeDerSignature(r: Scalar, s: Scalar): SignatureArray {
    let rb = r.b32();
    let sb = s.b32();
    let r_start: usize = 0;
    while (r_start < 31 && rb[r_start] == 0) { r_start += 1; }
    let r_pad: usize = if ((rb[r_start] & 0x80) != 0) { 1 } else { 0 };
    let r_len: usize = (32 - r_start) + r_pad;

    let s_start: usize = 0;
    while (s_start < 31 && sb[s_start] == 0) { s_start += 1; }
    let s_pad: usize = if ((sb[s_start] & 0x80) != 0) { 1 } else { 0 };
    let s_len: usize = (32 - s_start) + s_pad;

    let total: usize = 6 + r_len + s_len;
    let out = SignatureArray.new(total);
    let p: usize = 0;
    out.buf[p] = 0x30; p += 1;
    out.buf[p] = @as(u8, @truncate(4 + r_len + s_len)); p += 1;
    out.buf[p] = 0x02; p += 1;
    out.buf[p] = @as(u8, @truncate(r_len)); p += 1;
    if (r_pad == 1) { out.buf[p] = 0x00; p += 1; }
    let i: usize = r_start;
    while (i < 32) : (i += 1) { out.buf[p] = rb[i]; p += 1; }
    out.buf[p] = 0x02; p += 1;
    out.buf[p] = @as(u8, @truncate(s_len)); p += 1;
    if (s_pad == 1) { out.buf[p] = 0x00; p += 1; }
    let j: usize = s_start;
    while (j < 32) : (j += 1) { out.buf[p] = sb[j]; p += 1; }
    return out;
}
