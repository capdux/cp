// Hickory-Net DNS RDATA Codec: NsecBitmapCodec (TYPE 47, RFC 4034)
// NSEC/NSEC3 Type Bit Maps codec

const std = @import("std");

pub error NsecBitmapCodecError {
    BufferTooShort,
    InvalidWireFormat,
    InvalidLabelLength,
    PayloadTooLarge,
    UnsupportedAlgorithm,
    ChecksumMismatch,
};

pub struct NsecBitmapCodecMetadata {
    pub rtype: u16,
    pub rfc_code: string,
    pub description: string,
    pub sample_repr: string,
    pub canonical_lowercase: bool,
    pub compressible: bool,
}

pub struct NsecBitmapCodec {
    pub flags_or_pref: u16,
    pub proto_or_tag: u16,
    pub algorithm: u8,
    pub digest_type: u8,
    pub primary_buf: [256]u8,
    pub primary_len: usize,
    pub secondary_buf: [256]u8,
    pub secondary_len: usize,
    pub raw_payload: [512]u8,
    pub raw_len: usize,
    pub ttl_hint: u32,

    pub static fn metadata(): NsecBitmapCodecMetadata {
        return NsecBitmapCodecMetadata {
            rtype: 47,
            rfc_code: "RFC 4034",
            description: "NSEC/NSEC3 Type Bit Maps codec",
            sample_repr: "A+AAAA+RRSIG+NSEC",
            canonical_lowercase: false,
            compressible: false,
        };
    }

    pub static fn init(): NsecBitmapCodec {
        return NsecBitmapCodec {
            flags_or_pref: 0,
            proto_or_tag: 0,
            algorithm: 0,
            digest_type: 0,
            primary_buf: std.mem.zeroes([256]u8),
            primary_len: 0,
            secondary_buf: std.mem.zeroes([256]u8),
            secondary_len: 0,
            raw_payload: std.mem.zeroes([512]u8),
            raw_len: 0,
            ttl_hint: 300,
        };
    }

    pub fn setPrimary(*_, data: string): !void {
        if (data.len > 256) return error.PayloadTooLarge;
        for (i of 0..data.len) {
            const idx: usize = @intCast(i);
            _.primary_buf[idx] = data[idx];
        }
        _.primary_len = data.len;
    }

    pub fn setSecondary(*_, data: string): !void {
        if (data.len > 256) return error.PayloadTooLarge;
        for (i of 0..data.len) {
            const idx: usize = @intCast(i);
            _.secondary_buf[idx] = data[idx];
        }
        _.secondary_len = data.len;
    }

    pub fn setRawPayload(*_, bytes: []const u8): !void {
        if (bytes.len > 512) return error.PayloadTooLarge;
        for (i of 0..bytes.len) {
            const idx: usize = @intCast(i);
            _.raw_payload[idx] = bytes[idx];
        }
        _.raw_len = bytes.len;
    }

    pub fn primarySlice(*_): []const u8 {
        return _.primary_buf[0.._.primary_len];
    }

    pub fn secondarySlice(*_): []const u8 {
        return _.secondary_buf[0.._.secondary_len];
    }

    pub fn rawSlice(*_): []const u8 {
        return _.raw_payload[0.._.raw_len];
    }

    pub fn withHeader(*_, flags_or_pref: u16, proto_or_tag: u16, algorithm: u8, digest_type: u8): *NsecBitmapCodec {
        _.flags_or_pref = flags_or_pref;
        _.proto_or_tag = proto_or_tag;
        _.algorithm = algorithm;
        _.digest_type = digest_type;
        return _;
    }

    pub fn withTtlHint(*_, ttl: u32): *NsecBitmapCodec {
        _.ttl_hint = ttl;
        return _;
    }

    pub fn wireLength(): usize {
        return 6 + 2 + _.primary_len + 2 + _.secondary_len + 2 + _.raw_len;
    }

    pub fn encodeWire(out: []u8): usize! {
        const need = _.wireLength();
        if (out.len < need) return error.BufferTooShort;
        let pos: usize = 0;
        out[pos] = @intCast((_.flags_or_pref >> 8) & 0xFF);
        out[pos + 1] = @intCast(_.flags_or_pref & 0xFF);
        out[pos + 2] = @intCast((_.proto_or_tag >> 8) & 0xFF);
        out[pos + 3] = @intCast(_.proto_or_tag & 0xFF);
        out[pos + 4] = _.algorithm;
        out[pos + 5] = _.digest_type;
        pos = 6;

        out[pos] = @intCast((_.primary_len >> 8) & 0xFF);
        out[pos + 1] = @intCast(_.primary_len & 0xFF);
        pos += 2;
        for (i of 0.._.primary_len) {
            const idx: usize = @intCast(i);
            out[pos + idx] = _.primary_buf[idx];
        }
        pos += _.primary_len;

        out[pos] = @intCast((_.secondary_len >> 8) & 0xFF);
        out[pos + 1] = @intCast(_.secondary_len & 0xFF);
        pos += 2;
        for (i of 0.._.secondary_len) {
            const idx: usize = @intCast(i);
            out[pos + idx] = _.secondary_buf[idx];
        }
        pos += _.secondary_len;

        out[pos] = @intCast((_.raw_len >> 8) & 0xFF);
        out[pos + 1] = @intCast(_.raw_len & 0xFF);
        pos += 2;
        for (i of 0.._.raw_len) {
            const idx: usize = @intCast(i);
            out[pos + idx] = _.raw_payload[idx];
        }
        pos += _.raw_len;
        return pos;
    }

    pub static fn decodeWire(buf: []const u8): NsecBitmapCodec! {
        if (buf.len < 12) return error.BufferTooShort;
        let rec = NsecBitmapCodec.init();
        rec.flags_or_pref = (@as(u16, buf[0]) << 8) | @as(u16, buf[1]);
        rec.proto_or_tag = (@as(u16, buf[2]) << 8) | @as(u16, buf[3]);
        rec.algorithm = buf[4];
        rec.digest_type = buf[5];
        let pos: usize = 6;

        const p_len: usize = (@as(usize, buf[pos]) << 8) | @as(usize, buf[pos + 1]);
        pos += 2;
        if (p_len > 256 or pos + p_len + 4 > buf.len) return error.InvalidWireFormat;
        for (i of 0..p_len) {
            const idx: usize = @intCast(i);
            rec.primary_buf[idx] = buf[pos + idx];
        }
        rec.primary_len = p_len;
        pos += p_len;

        const s_len: usize = (@as(usize, buf[pos]) << 8) | @as(usize, buf[pos + 1]);
        pos += 2;
        if (s_len > 256 or pos + s_len + 2 > buf.len) return error.InvalidWireFormat;
        for (i of 0..s_len) {
            const idx: usize = @intCast(i);
            rec.secondary_buf[idx] = buf[pos + idx];
        }
        rec.secondary_len = s_len;
        pos += s_len;

        const r_len: usize = (@as(usize, buf[pos]) << 8) | @as(usize, buf[pos + 1]);
        pos += 2;
        if (r_len > 512 or pos + r_len > buf.len) return error.InvalidWireFormat;
        for (i of 0..r_len) {
            const idx: usize = @intCast(i);
            rec.raw_payload[idx] = buf[pos + idx];
        }
        rec.raw_len = r_len;
        return rec;
    }

    pub fn canonicalHash(): u64 {
        let h: u64 = 14695981039346656037;
        h = (h ^ @as(u64, 47)) *% 1099511628211;
        h = (h ^ @as(u64, _.flags_or_pref)) *% 1099511628211;
        h = (h ^ @as(u64, _.proto_or_tag)) *% 1099511628211;
        h = (h ^ @as(u64, _.algorithm)) *% 1099511628211;
        h = (h ^ @as(u64, _.digest_type)) *% 1099511628211;
        for (i of 0.._.primary_len) {
            const idx: usize = @intCast(i);
            const ch = _.primary_buf[idx];
            const norm: u8 = if (ch >= 'A' and ch <= 'Z') ch + 32 else ch;
            h = (h ^ @as(u64, norm)) *% 1099511628211;
        }
        for (i of 0.._.raw_len) {
            const idx: usize = @intCast(i);
            h = (h ^ @as(u64, _.raw_payload[idx])) *% 1099511628211;
        }
        return h;
    }

    pub fn formatZoneLine(alloc: std.mem.Allocator, owner: string): string! {
        return std.fmt.allocPrint(
            alloc,
            "{s} {d} IN TYPE{d} ; RFC 4034 pref={d} tag={d} alg={d} len={d}",
            .{ owner, _.ttl_hint, @as(u16, 47), _.flags_or_pref, _.proto_or_tag, _.algorithm, _.wireLength() }
        );
    }

    pub fn isValid(): bool {
        return _.primary_len <= 256 and _.secondary_len <= 256 and _.raw_len <= 512;
    }
}
