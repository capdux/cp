// ASN.1 BER Writer
// Mirror of npm/asn1@0.2.6 lib/ber/writer.js

const std = @import("std");
import { ManagedVec } from "cap:col";

import { BerType } from "./types.cp";
import { Asn1Error } from "./errors.cp";

pub struct BerWriterOptions {
    pub size: usize = 1024,
    pub growth_factor: usize = 8,
}

pub struct BerWriter {
    pub _alloc: std.mem.Allocator,
    pub _buf: []u8,
    pub _size: usize,
    pub _offset: usize,
    pub _growth_factor: usize,
    pub _seq: std.ArrayList(usize),

    pub static fn init(alloc: std.mem.Allocator): !BerWriter {
        return BerWriter.initWithOptions(alloc, BerWriterOptions {});
    }

    pub static fn initWithOptions(alloc: std.mem.Allocator, opts: BerWriterOptions): !BerWriter {
        const initial_size: usize = if (opts.size > 0) opts.size else 1024;
        const growth: usize = if (opts.growth_factor > 1) opts.growth_factor else 8;
        const buf = try unsafe { alloc.alloc(u8, initial_size) };
        @memset(buf, 0);
        return BerWriter {
            _alloc: alloc,
            _buf: buf,
            _size: initial_size,
            _offset: 0,
            _growth_factor: growth,
            _seq: std.ArrayList(usize).empty,
        };
    }

    pub fn deinit(*_) {
        _._alloc.free(_._buf);
        _._seq.deinit(_._alloc);
    }

    /// Returns the written BER bytes. Fails with `UnendedSequence` if any sequence is still open.
    pub fn buffer(): ![]const u8 {
        if (_._seq.items.len > 0) {
            return Asn1Error.UnendedSequence;
        }
        return _._buf[0.._._offset];
    }

    /// Writes a single raw byte.
    pub fn writeByte(*_, b: u8): !void {
        try _.ensure(1);
        _._buf[_._offset] = b;
        _._offset += 1;
    }

    /// Writes a BER Integer with default `BerType.Integer` tag.
    pub fn writeInt(*_, val: i32): !void {
        try _.writeIntTag(val, BerType.Integer);
    }

    /// Writes a signed 32-bit integer using minimal two's-complement BER encoding.
    pub fn writeIntTag(*_, val: i32, tag: u8): !void {
        let uval: u32 = @bitCast(val);
        let sz: usize = 4;

        while ((((uval & 0xff800000) == 0) || ((uval & 0xff800000) == 0xff800000)) && sz > 1) {
            sz -= 1;
            uval = uval << 8;
        }

        try _.ensure(2 + sz);
        _._buf[_._offset] = tag;
        _._offset += 1;
        _._buf[_._offset] = @intCast(sz);
        _._offset += 1;

        let rem = sz;
        while (rem > 0) {
            _._buf[_._offset] = @intCast((uval & 0xff000000) >> 24);
            _._offset += 1;
            uval = uval << 8;
            rem -= 1;
        }
    }

    /// Writes a BER Null (0x05 0x00).
    pub fn writeNull(*_): !void {
        try _.writeByte(BerType.Null);
        try _.writeByte(0x00);
    }

    /// Writes a BER Enumeration with default `BerType.Enumeration` tag.
    pub fn writeEnumeration(*_, val: i32): !void {
        try _.writeIntTag(val, BerType.Enumeration);
    }

    /// Writes a BER Enumeration with custom tag.
    pub fn writeEnumerationTag(*_, val: i32, tag: u8): !void {
        try _.writeIntTag(val, tag);
    }

    /// Writes a BER Boolean with default `BerType.Boolean` tag.
    pub fn writeBoolean(*_, b: bool): !void {
        try _.writeBooleanTag(b, BerType.Boolean);
    }

    /// Writes a BER Boolean with custom tag.
    pub fn writeBooleanTag(*_, b: bool, tag: u8): !void {
        try _.ensure(3);
        _._buf[_._offset] = tag;
        _._offset += 1;
        _._buf[_._offset] = 0x01;
        _._offset += 1;
        _._buf[_._offset] = if (b) 0xff else 0x00;
        _._offset += 1;
    }

    /// Writes a UTF-8 string with default `BerType.OctetString` tag.
    pub fn writeString(*_, s: []const u8): !void {
        try _.writeStringTag(s, BerType.OctetString);
    }

    /// Writes a UTF-8 string with custom tag.
    pub fn writeStringTag(*_, s: []const u8, tag: u8): !void {
        try _.writeByte(tag);
        try _.writeLength(s.len);
        if (s.len > 0) {
            try _.ensure(s.len);
            @memcpy(_._buf[_._offset..(_._offset + s.len)], s);
            _._offset += s.len;
        }
    }

    /// Writes a raw byte buffer with explicit `tag`.
    pub fn writeBuffer(*_, buf: []const u8, tag: u8): !void {
        try _.writeByte(tag);
        try _.writeLength(buf.len);
        if (buf.len > 0) {
            try _.ensure(buf.len);
            @memcpy(_._buf[_._offset..(_._offset + buf.len)], buf);
            _._offset += buf.len;
        }
    }

    /// Writes each string in `strings` as consecutive OctetStrings.
    pub fn writeStringArray(*_, strings: []const []const u8): !void {
        for (i of 0..strings.len) {
            try _.writeString(strings[i]);
        }
    }

    /// Encodes a single base-128 OID sub-identifier into `bytes`.
    static fn encodeOidOctet(alloc: std.mem.Allocator, bytes: *std.ArrayList(u8), octet: u32): !void {
        if (octet < 128) {
            try bytes.append(alloc, @intCast(octet));
        } else if (octet < 16384) {
            try bytes.append(alloc, @intCast((octet >> 7) | 0x80));
            try bytes.append(alloc, @intCast(octet & 0x7f));
        } else if (octet < 2097152) {
            try bytes.append(alloc, @intCast((octet >> 14) | 0x80));
            try bytes.append(alloc, @intCast(((octet >> 7) | 0x80) & 0xff));
            try bytes.append(alloc, @intCast(octet & 0x7f));
        } else if (octet < 268435456) {
            try bytes.append(alloc, @intCast((octet >> 21) | 0x80));
            try bytes.append(alloc, @intCast(((octet >> 14) | 0x80) & 0xff));
            try bytes.append(alloc, @intCast(((octet >> 7) | 0x80) & 0xff));
            try bytes.append(alloc, @intCast(octet & 0x7f));
        } else {
            try bytes.append(alloc, @intCast(((octet >> 28) | 0x80) & 0xff));
            try bytes.append(alloc, @intCast(((octet >> 21) | 0x80) & 0xff));
            try bytes.append(alloc, @intCast(((octet >> 14) | 0x80) & 0xff));
            try bytes.append(alloc, @intCast(((octet >> 7) | 0x80) & 0xff));
            try bytes.append(alloc, @intCast(octet & 0x7f));
        }
    }

    /// Writes a dotted-decimal OID string with default `BerType.OID` tag.
    pub fn writeOID(*_, s: []const u8): !void {
        try _.writeOIDTag(s, BerType.OID);
    }

    /// Writes a dotted-decimal OID string (e.g. `"1.2.840.113549.1.1"`) with custom tag.
    pub fn writeOIDTag(*_, s: []const u8, tag: u8): !void {
        let arcs = ManagedVec<u32>.init(_._alloc);

        let it = std.mem.splitScalar(u8, s, '.');
        while (part := it.next()) {
            if (part.len == 0) return Asn1Error.InvalidOid;
            const num = std.fmt.parseInt(u32, part, 10) catch return Asn1Error.InvalidOid;
            try arcs.push(num);
        }
        // Matches upstream regex `/^([0-9]+\.){3,}[0-9]+$/` requiring >= 4 components
        if (arcs.items.len < 4) return Asn1Error.InvalidOid;

        let bytes = std.ArrayList(u8).empty;
        defer bytes.deinit(_._alloc);

        const first_byte: u32 = arcs.items[0] * 40 + arcs.items[1];
        if (first_byte > 255) return Asn1Error.InvalidOid;
        try bytes.append(_._alloc, @intCast(first_byte));

        for (i of 2..arcs.items.len) {
            try BerWriter.encodeOidOctet(_._alloc, &bytes, arcs.items[i]);
        }

        try _.ensure(2 + bytes.items.len);
        try _.writeByte(tag);
        try _.writeLength(bytes.items.len);
        for (i of 0..bytes.items.len) {
            try _.writeByte(bytes.items[i]);
        }
    }

    /// Writes a BER definite-length field (up to 3-byte length = 16 MiB).
    pub fn writeLength(*_, val_len: usize): !void {
        try _.ensure(4);
        if (val_len <= 0x7f) {
            _._buf[_._offset] = @intCast(val_len);
            _._offset += 1;
        } else if (val_len <= 0xff) {
            _._buf[_._offset] = 0x81;
            _._buf[_._offset + 1] = @intCast(val_len);
            _._offset += 2;
        } else if (val_len <= 0xffff) {
            _._buf[_._offset] = 0x82;
            _._buf[_._offset + 1] = @intCast((val_len >> 8) & 0xff);
            _._buf[_._offset + 2] = @intCast(val_len & 0xff);
            _._offset += 3;
        } else if (val_len <= 0xffffff) {
            _._buf[_._offset] = 0x83;
            _._buf[_._offset + 1] = @intCast((val_len >> 16) & 0xff);
            _._buf[_._offset + 2] = @intCast((val_len >> 8) & 0xff);
            _._buf[_._offset + 3] = @intCast(val_len & 0xff);
            _._offset += 4;
        } else {
            return Asn1Error.LengthTooLong;
        }
    }

    /// Starts a BER constructed sequence (`Sequence | Constructor = 0x30`).
    pub fn startSequence(*_): !void {
        try _.startSequenceTag(BerType.Sequence | BerType.Constructor);
    }

    /// Starts a BER constructed sequence with a custom tag.
    pub fn startSequenceTag(*_, tag: u8): !void {
        try _.writeByte(tag);
        try _._seq.append(_._alloc, _._offset);
        try _.ensure(3);
        _._offset += 3;
    }

    /// Closes the most recently opened BER sequence and patches its encoded length header.
    pub fn endSequence(*_): !void {
        if (_._seq.items.len == 0) return Asn1Error.InvalidAsn1Error;
        const seq = _._seq.pop().?;
        const start = seq + 3;
        const body_len = _._offset - start;

        if (body_len <= 0x7f) {
            _.shiftLeft(start, body_len, 2);
            _._buf[seq] = @intCast(body_len);
        } else if (body_len <= 0xff) {
            _.shiftLeft(start, body_len, 1);
            _._buf[seq] = 0x81;
            _._buf[seq + 1] = @intCast(body_len);
        } else if (body_len <= 0xffff) {
            _._buf[seq] = 0x82;
            _._buf[seq + 1] = @intCast((body_len >> 8) & 0xff);
            _._buf[seq + 2] = @intCast(body_len & 0xff);
        } else if (body_len <= 0xffffff) {
            try _.ensure(1);
            _.shiftRight(start, body_len, 1);
            _._buf[seq] = 0x83;
            _._buf[seq + 1] = @intCast((body_len >> 16) & 0xff);
            _._buf[seq + 2] = @intCast((body_len >> 8) & 0xff);
            _._buf[seq + 3] = @intCast(body_len & 0xff);
        } else {
            return Asn1Error.SequenceTooLong;
        }
    }

    fn shiftLeft(*_, start: usize, body_len: usize, delta: usize) {
        if (body_len > 0) {
            std.mem.copyForwards(u8, _._buf[(start - delta)..(start - delta + body_len)], _._buf[start..(start + body_len)]);
        }
        _._offset -= delta;
    }

    fn shiftRight(*_, start: usize, body_len: usize, delta: usize) {
        if (body_len > 0) {
            std.mem.copyBackwards(u8, _._buf[(start + delta)..(start + delta + body_len)], _._buf[start..(start + body_len)]);
        }
        _._offset += delta;
    }

    /// Ensures at least `needed` bytes of writable capacity remain in `_buf`.
    pub fn ensure(*_, needed: usize): !void {
        if (_._size - _._offset < needed) {
            let sz = _._size * _._growth_factor;
            if (sz - _._offset < needed) {
                sz += needed;
            }
            const next_buf = try _._alloc.alloc(u8, sz);
            @memset(next_buf, 0);
            @memcpy(next_buf[0.._._offset], _._buf[0.._._offset]);
            _._alloc.free(_._buf);
            _._buf = next_buf;
            _._size = sz;
        }
    }
}
