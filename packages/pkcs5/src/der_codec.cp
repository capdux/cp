// Zero-allocation ASN.1 DER TLV encoder/decoder for PKCS#5 AlgorithmIdentifier & parameters.

const std = @import("std");
import { Pkcs5Error } from "./error.cp";

pub const TAG_INTEGER: u8 = 0x02;
pub const TAG_OCTET_STRING: u8 = 0x04;
pub const TAG_NULL: u8 = 0x05;
pub const TAG_OID: u8 = 0x06;
pub const TAG_SEQUENCE: u8 = 0x30;

/// Represents an ASN.1 Object Identifier in dotted-decimal form (e.g. `"1.2.840.113549.1.5.13"`).
pub struct ObjectIdentifier {
    pub dotted: []const u8,

    pub static fn new(dotted: []const u8): ObjectIdentifier {
        return ObjectIdentifier { dotted: dotted };
    }

    pub fn eql(other: ObjectIdentifier): bool {
        return std.mem.eql(u8, _.dotted, other.dotted);
    }

    pub fn eqlStr(s: []const u8): bool {
        return std.mem.eql(u8, _.dotted, s);
    }
}

/// Decoded DER Tag-Length-Value slice referencing the input buffer.
pub struct DerTlv {
    pub tag: u8,
    pub value: []const u8,
    pub total_len: usize,
}

/// Computes the number of bytes needed to encode a DER length field.
pub fn derLengthSize(len: usize): usize {
    if (len < 128) return 1;
    if (len <= 0xFF) return 2;
    if (len <= 0xFFFF) return 3;
    if (len <= 0xFFFFFF) return 4;
    return 5;
}

/// Writes a DER tag + length header into `out[pos..]`, returning the new offset.
pub fn writeTagAndLength(out: []u8, pos: usize, tag: u8, len: usize): Pkcs5Error!usize {
    const lsz = derLengthSize(len);
    if (pos + 1 + lsz > out.len) {
        return Pkcs5Error.BufferTooSmall;
    }
    let p = pos;
    out[p] = tag;
    p += 1;
    if (len < 128) {
        out[p] = @intCast(len);
        p += 1;
    } else if (len <= 0xFF) {
        out[p] = 0x81;
        out[p + 1] = @intCast(len);
        p += 2;
    } else if (len <= 0xFFFF) {
        out[p] = 0x82;
        out[p + 1] = @intCast((len >> 8) & 0xFF);
        out[p + 2] = @intCast(len & 0xFF);
        p += 3;
    } else if (len <= 0xFFFFFF) {
        out[p] = 0x83;
        out[p + 1] = @intCast((len >> 16) & 0xFF);
        out[p + 2] = @intCast((len >> 8) & 0xFF);
        out[p + 3] = @intCast(len & 0xFF);
        p += 4;
    } else {
        out[p] = 0x84;
        out[p + 1] = @intCast((len >> 24) & 0xFF);
        out[p + 2] = @intCast((len >> 16) & 0xFF);
        out[p + 3] = @intCast((len >> 8) & 0xFF);
        out[p + 4] = @intCast(len & 0xFF);
        p += 5;
    }
    return p;
}

/// Encodes a DER TLV wrapping `payload` under `tag`.
pub fn encodeTlv(out: []u8, pos: usize, tag: u8, payload: []const u8): Pkcs5Error!usize {
    const p = try writeTagAndLength(out, pos, tag, payload.len);
    if (p + payload.len > out.len) {
        return Pkcs5Error.BufferTooSmall;
    }
    @memcpy(out[p..p + payload.len], payload);
    return p + payload.len;
}

/// Encodes an ASN.1 NULL (`05 00`).
pub fn encodeNull(out: []u8, pos: usize): Pkcs5Error!usize {
    if (pos + 2 > out.len) return Pkcs5Error.BufferTooSmall;
    out[pos] = TAG_NULL;
    out[pos + 1] = 0x00;
    return pos + 2;
}

/// Encodes an unsigned 64-bit integer as canonical DER INTEGER (minimal big-endian with leading 0x00 if MSB set).
pub fn encodeUint(out: []u8, pos: usize, val: u64): Pkcs5Error!usize {
    let raw: [9]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
    if (val == 0) {
        return try encodeTlv(out, pos, TAG_INTEGER, raw[0..1]);
    }
    let tmp: [8]u8 = undefined;
    let i: usize = 8;
    let v = val;
    while (v > 0) {
        i -= 1;
        tmp[i] = @intCast(v & 0xFF);
        v >>= 8;
    }
    const sig_len = 8 - i;
    let start: usize = 0;
    if ((tmp[i] & 0x80) != 0) {
        raw[0] = 0x00;
        @memcpy(raw[1..1 + sig_len], tmp[i..8]);
        return try encodeTlv(out, pos, TAG_INTEGER, raw[0..1 + sig_len]);
    }
    @memcpy(raw[start..start + sig_len], tmp[i..8]);
    return try encodeTlv(out, pos, TAG_INTEGER, raw[0..sig_len]);
}

/// Encodes an OCTET STRING TLV.
pub fn encodeOctetString(out: []u8, pos: usize, bytes: []const u8): Pkcs5Error!usize {
    return try encodeTlv(out, pos, TAG_OCTET_STRING, bytes);
}

/// Encodes a dotted-decimal OID string into DER OID value bytes (without tag/length).
pub fn encodeOidValue(dotted: []const u8, out: []u8): Pkcs5Error!usize {
    let arcs: [32]u64 = undefined;
    let count: usize = 0;
    let idx: usize = 0;
    while (idx < dotted.len) {
        if (count >= 32) return Pkcs5Error.DerEncodeError;
        let acc: u64 = 0;
        let digits: usize = 0;
        while (idx < dotted.len and dotted[idx] != '.') {
            const c = dotted[idx];
            if (c < '0' or c > '9') return Pkcs5Error.DerEncodeError;
            acc = acc * 10 + @as(u64, c - '0');
            digits += 1;
            idx += 1;
        }
        if (digits == 0) return Pkcs5Error.DerEncodeError;
        arcs[count] = acc;
        count += 1;
        if (idx < dotted.len and dotted[idx] == '.') {
            idx += 1;
        }
    }
    if (count < 2 or arcs[0] > 2 or (arcs[0] < 2 and arcs[1] >= 40)) {
        return Pkcs5Error.DerEncodeError;
    }
    let p: usize = 0;
    if (p >= out.len) return Pkcs5Error.BufferTooSmall;
    out[p] = @intCast(arcs[0] * 40 + arcs[1]);
    p += 1;
    for (k of 2..count) {
        let v = arcs[k];
        let stack: [10]u8 = undefined;
        let sp: usize = 0;
        stack[sp] = @intCast(v & 0x7F);
        sp += 1;
        v >>= 7;
        while (v > 0) {
            stack[sp] = @as(u8, @intCast(v & 0x7F)) | 0x80;
            sp += 1;
            v >>= 7;
        }
        if (p + sp > out.len) return Pkcs5Error.BufferTooSmall;
        while (sp > 0) {
            sp -= 1;
            out[p] = stack[sp];
            p += 1;
        }
    }
    return p;
}

/// Encodes a dotted-decimal OID as a full DER TLV (`06 <len> <bytes>`).
pub fn encodeOid(out: []u8, pos: usize, dotted: []const u8): Pkcs5Error!usize {
    let val_buf: [64]u8 = undefined;
    const n = try encodeOidValue(dotted, &val_buf);
    return try encodeTlv(out, pos, TAG_OID, val_buf[0..n]);
}

/// Decodes DER OID value bytes into a dotted-decimal string inside `buf`.
pub fn decodeOidValue(val: []const u8, buf: []u8): Pkcs5Error![]const u8 {
    if (val.len == 0) return Pkcs5Error.DerDecodeError;
    let first = val[0];
    let arc0: u64 = 0;
    let arc1: u64 = 0;
    if (first < 40) {
        arc0 = 0;
        arc1 = first;
    } else if (first < 80) {
        arc0 = 1;
        arc1 = first - 40;
    } else {
        arc0 = 2;
        arc1 = first - 80;
    }
    const prefix = std.fmt.bufPrint(buf, "{d}.{d}", .{ arc0, arc1 }) catch return Pkcs5Error.BufferTooSmall;
    let pos = prefix.len;
    let i: usize = 1;
    while (i < val.len) {
        let acc: u64 = 0;
        let steps: usize = 0;
        while (true) {
            if (i >= val.len or steps >= 10) return Pkcs5Error.DerDecodeError;
            const b = val[i];
            i += 1;
            steps += 1;
            if (steps == 1 and b == 0x80) return Pkcs5Error.DerDecodeError;
            acc = (acc << 7) | @as(u64, b & 0x7F);
            if ((b & 0x80) == 0) break;
        }
        const part = std.fmt.bufPrint(buf[pos..], ".{d}", .{ acc }) catch return Pkcs5Error.BufferTooSmall;
        pos += part.len;
    }
    return buf[0..pos];
}

/// Cursor-based zero-allocation DER reader.
pub struct DerReader {
    pub data: []const u8,
    pub pos: usize,

    pub static fn new(data: []const u8): DerReader {
        return DerReader { data: data, pos: 0 };
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.data.len;
    }

    pub fn remaining(): []const u8 {
        return _.data[_.pos..];
    }

    /// Reads the next TLV from the stream and advances `pos`.
    pub fn readTlv(*_): Pkcs5Error!DerTlv {
        if (_.pos + 2 > _.data.len) return Pkcs5Error.DerDecodeError;
        const start = _.pos;
        const tag = _.data[_.pos];
        _.pos += 1;
        const b0 = _.data[_.pos];
        _.pos += 1;
        let len: usize = 0;
        if ((b0 & 0x80) == 0) {
            len = b0;
        } else {
            const num_bytes: usize = b0 & 0x7F;
            if (num_bytes == 0 or num_bytes > 4 or _.pos + num_bytes > _.data.len) {
                return Pkcs5Error.DerDecodeError;
            }
            for (k of 0..num_bytes) {
                len = (len << 8) | @as(usize, _.data[_.pos + k]);
            }
            _.pos += num_bytes;
            if (len < 128) return Pkcs5Error.DerDecodeError;
        }
        if (_.pos + len > _.data.len) return Pkcs5Error.DerDecodeError;
        const val = _.data[_.pos.._.pos + len];
        _.pos += len;
        return DerTlv { tag: tag, value: val, total_len: _.pos - start };
    }

    /// Reads a SEQUENCE TLV and returns a nested `DerReader` over its body.
    pub fn readSequence(*_): Pkcs5Error!DerReader {
        const tlv = try _.readTlv();
        if (tlv.tag != TAG_SEQUENCE) return Pkcs5Error.DerDecodeError;
        return DerReader.new(tlv.value);
    }

    /// Reads an OID TLV and decodes it into `buf`.
    pub fn readOid(*_, buf: []u8): Pkcs5Error![]const u8 {
        const tlv = try _.readTlv();
        if (tlv.tag != TAG_OID) return Pkcs5Error.DerDecodeError;
        return try decodeOidValue(tlv.value, buf);
    }

    /// Reads an OCTET STRING TLV and returns a slice into the input buffer.
    pub fn readOctetString(*_): Pkcs5Error![]const u8 {
        const tlv = try _.readTlv();
        if (tlv.tag != TAG_OCTET_STRING) return Pkcs5Error.DerDecodeError;
        return tlv.value;
    }

    /// Reads a non-negative INTEGER TLV as `u64`.
    pub fn readUint(*_): Pkcs5Error!u64 {
        const tlv = try _.readTlv();
        if (tlv.tag != TAG_INTEGER or tlv.value.len == 0) return Pkcs5Error.DerDecodeError;
        if ((tlv.value[0] & 0x80) != 0) return Pkcs5Error.DerDecodeError;
        let slice = tlv.value;
        if (slice.len > 1 and slice[0] == 0x00) {
            slice = slice[1..];
        }
        if (slice.len > 8) return Pkcs5Error.DerDecodeError;
        let acc: u64 = 0;
        for (b of slice) {
            acc = (acc << 8) | @as(u64, b);
        }
        return acc;
    }

    /// Reads an optional ASN.1 NULL TLV.
    pub fn readNull(*_): Pkcs5Error!void {
        const tlv = try _.readTlv();
        if (tlv.tag != TAG_NULL or tlv.value.len != 0) return Pkcs5Error.DerDecodeError;
    }

    /// Ensures no trailing bytes remain in this reader.
    pub fn finish(): Pkcs5Error!void {
        if (_.pos != _.data.len) return Pkcs5Error.DerDecodeError;
    }
}
