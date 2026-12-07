// ASN.1 BER Reader
// Mirror of npm/asn1@0.2.6 lib/ber/reader.js

const std = @import("std");
import { BerType } from "./types.cp";
import { Asn1Error } from "./errors.cp";

pub struct BerReader {
    pub _buf: []const u8,
    pub _size: usize,
    pub _len: usize,
    pub _offset: usize,

    pub static fn init(data: []const u8): BerReader {
        return BerReader {
            _buf: data,
            _size: data.len,
            _len: 0,
            _offset: 0,
        };
    }

    /// Returns the length of the most recently read BER TLV element.
    pub fn length(): usize {
        return _._len;
    }

    /// Returns the current byte offset within the buffer.
    pub fn offset(): usize {
        return _._offset;
    }

    /// Returns the number of unread bytes remaining in the buffer.
    pub fn remain(): usize {
        if (_._offset >= _._size) return 0;
        return _._size - _._offset;
    }

    /// Returns the remaining unread slice of the buffer.
    pub fn buffer(): []const u8 {
        if (_._offset >= _._size) return _._buf[_._size.._._size];
        return _._buf[_._offset.._._size];
    }

    /// Reads a single byte and advances offset unless `is_peek` is true.
    /// Returns `null` if fewer than 1 byte remains.
    pub fn readByte(*_, is_peek: bool): u8? {
        if (_._size - _._offset < 1) return null;
        const b = _._buf[_._offset];
        if (!is_peek) {
            _._offset += 1;
        }
        return b;
    }

    /// Peeks the next byte without advancing offset.
    pub fn peek(*_): u8? {
        return _.readByte(true);
    }

    /// Reads a variable-length BER length field starting at the current offset.
    /// Updates `_len` and returns the new offset past the length bytes, or `null` if truncated.
    pub fn readLength(*_): !usize? {
        return _.readLengthAt(_._offset);
    }

    /// Reads a variable-length BER length field starting at `start_off`.
    /// Updates `_len` and returns the new offset past the length bytes, or `null` if truncated.
    pub fn readLengthAt(*_, start_off: usize): !usize? {
        let off = start_off;
        if (off >= _._size) return null;

        let len_b: u8 = _._buf[off];
        off += 1;

        if ((len_b & 0x80) == 0x80) {
            len_b &= 0x7f;

            if (len_b == 0) {
                return Asn1Error.IndefiniteLengthNotSupported;
            }
            if (len_b > 4) {
                return Asn1Error.EncodingTooLong;
            }
            if (_._size - off < (len_b as usize)) {
                return null;
            }

            _._len = 0;
            for (i of 0..(len_b as usize)) {
                _._len = (_._len << 8) + (_._buf[off] as usize);
                off += 1;
            }
        } else {
            _._len = len_b as usize;
        }

        return off;
    }

    /// Parses the next sequence header (any tag). Stores sequence length in `length()`.
    pub fn readSequence(*_): !u8? {
        return _.readSequenceTag(null);
    }

    /// Parses the next sequence header, asserting it matches `expected_tag` when non-null.
    pub fn readSequenceTag(*_, expected_tag: u8?): !u8? {
        const seq_opt = _.peek();
        if (seq_opt == null) return null;
        const seq = seq_opt.?;

        if (exp := expected_tag) {
            if (exp != seq) {
                return Asn1Error.UnexpectedTag;
            }
        }

        const next_off_opt = try _.readLengthAt(_._offset + 1);
        if (next_off_opt == null) return null;

        _._offset = next_off_opt.?;
        return seq;
    }

    /// Reads a BER Integer (tag 0x02) as a signed 32-bit integer.
    pub fn readInt(*_): !i32? {
        return _.readTag(BerType.Integer);
    }

    /// Reads a BER Boolean (tag 0x01).
    pub fn readBoolean(*_): !bool? {
        const val_opt = try _.readTag(BerType.Boolean);
        if (val_opt == null) return null;
        return val_opt.? != 0;
    }

    /// Reads a BER Enumeration (tag 0x0A) as a signed 32-bit integer.
    pub fn readEnumeration(*_): !i32? {
        return _.readTag(BerType.Enumeration);
    }

    /// Reads a BER OctetString (or custom `tag`) returning a zero-copy slice into the buffer.
    pub fn readString(*_, tag: u8): !([]const u8)? {
        const effective_tag: u8 = if (tag == 0) BerType.OctetString else tag;
        const b_opt = _.peek();
        if (b_opt == null) return null;
        const b = b_opt.?;

        if (b != effective_tag) {
            return Asn1Error.UnexpectedTag;
        }

        const next_off_opt = try _.readLengthAt(_._offset + 1);
        if (next_off_opt == null) return null;
        const next_off = next_off_opt.?;

        if (_._len > _._size - next_off) {
            return null;
        }

        _._offset = next_off;
        if (_._len == 0) {
            return "";
        }

        const slice = _._buf[_._offset..(_._offset + _._len)];
        _._offset += _._len;
        return slice;
    }

    /// Reads a BER OctetString with default tag (`BerType.OctetString`).
    pub fn readOctetString(*_): !([]const u8)? {
        return _.readString(BerType.OctetString);
    }

    /// Reads a BER Object Identifier (OID) into an allocated dotted decimal string (e.g. `"1.2.840.113549"`).
    pub fn readOID(*_, alloc: std.mem.Allocator, tag: u8): !([]u8)? {
        const effective_tag: u8 = if (tag == 0) BerType.OID else tag;
        const raw_opt = try _.readString(effective_tag);
        if (raw_opt == null) return null;
        const raw = raw_opt.?;
        if (raw.len == 0) return Asn1Error.InvalidOid;

        let values = std.ArrayList(u64).empty;
        defer values.deinit(alloc);

        let value: u64 = 0;
        for (i of 0..raw.len) {
            const byte: u64 = raw[i] as u64;
            value = (value << 7) + (byte & 0x7f);
            if ((byte & 0x80) == 0) {
                try values.append(alloc, value);
                value = 0;
            }
        }
        if (values.items.len == 0) return Asn1Error.InvalidOid;

        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);

        const first_arc = values.items[0] / 40;
        const second_arc = values.items[0] % 40;
        let num_buf: [32]u8 = undefined;

        const s0 = std.fmt.bufPrint(num_buf[0..], "{d}.{d}", .{ first_arc, second_arc }) catch return Asn1Error.InvalidOid;
        try out.appendSlice(alloc, s0);

        for (i of 1..values.items.len) {
            try out.append(alloc, '.');
            const si = std.fmt.bufPrint(num_buf[0..], "{d}", .{ values.items[i] }) catch return Asn1Error.InvalidOid;
            try out.appendSlice(alloc, si);
        }

        return try out.toOwnedSlice(alloc);
    }

    /// Internal tag-value reader for integer-like primitive BER types (Integer, Boolean, Enumeration).
    pub fn readTag(*_, tag: u8): !i32? {
        const b_opt = _.peek();
        if (b_opt == null) return null;
        const b = b_opt.?;

        if (b != tag) {
            return Asn1Error.UnexpectedTag;
        }

        const next_off_opt = try _.readLengthAt(_._offset + 1);
        if (next_off_opt == null) return null;
        const next_off = next_off_opt.?;

        if (_._len > 4) {
            return Asn1Error.IntegerTooLong;
        }
        if (_._len > _._size - next_off) {
            return null;
        }
        _._offset = next_off;

        if (_._len == 0) return 0;

        const fb = _._buf[_._offset];
        let uval: u32 = 0;
        for (i of 0.._._len) {
            uval = (uval << 8) | (_._buf[_._offset] as u32);
            _._offset += 1;
        }

        if ((fb & 0x80) == 0x80 && _._len < 4) {
            const shift_bits: u5 = @intCast(_._len * 8);
            const mask: u32 = (@as(u32, 0xFFFFFFFF) << shift_bits);
            uval |= mask;
        }

        return @bitCast(uval);
    }
}
