// Reference-hardened against hickory-dns/hickory-dns (MIT/Apache-2.0)
// Source: cp/lib/dns_wire/types.cp (Pure CP RFC 1035/3596/6891/8659 DNS Wire Types)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

type Vec16u8 = @Vector(16, u8);

pub const DNS_HEADER_LEN: usize = 12;
pub const DNS_MAX_LABEL_LEN: usize = 63;
pub const DNS_MAX_NAME_LEN: usize = 255;
pub const DNS_MAX_POINTER_JUMPS: usize = 16;

pub err DnsWireError {
    UnexpectedEof,
    InvalidHeader,
    InvalidLabel,
    NameTooLong,
    CompressionLoop,
    TruncatedRecord,
    InvalidRdata,
    OutOfMemory,
}

pub const DnsOpcode = enum(u4) {
    Query = 0,
    IQuery = 1,
    Status = 2,
    Notify = 4,
    Update = 5,
    _,
};

pub const DnsRcode = enum(u4) {
    NoError = 0,
    FormErr = 1,
    ServFail = 2,
    NXDomain = 3,
    NotImp = 4,
    Refused = 5,
    _,
};

pub const DnsRecordType = enum(u16) {
    A = 1,
    NS = 2,
    CNAME = 5,
    SOA = 6,
    PTR = 12,
    MX = 15,
    TXT = 16,
    AAAA = 28,
    SRV = 33,
    OPT = 41,
    ANY = 255,
    CAA = 257,
    _,
};

pub const DnsClass = enum(u16) {
    IN = 1,
    CH = 3,
    HS = 4,
    ANY = 255,
    _,
};

pub const DnsHeader = struct {
    id: u16,
    qr: bool = false,
    opcode: u4 = 0,
    aa: bool = false,
    tc: bool = false,
    rd: bool = true,
    ra: bool = false,
    ad: bool = false,
    cd: bool = false,
    rcode: u4 = 0,
    qd_count: u16 = 0,
    an_count: u16 = 0,
    ns_count: u16 = 0,
    ar_count: u16 = 0,

    pub fn encode(): [12]u8 {
        let out: [12]u8 = undefined;
        std.mem.writeInt(u16, out[0..2], _.id, .big);
        let flags: u16 = 0;
        if (_.qr) { flags |= 0x8000; }
        flags |= (@as(u16, _.opcode) << 11);
        if (_.aa) { flags |= 0x0400; }
        if (_.tc) { flags |= 0x0200; }
        if (_.rd) { flags |= 0x0100; }
        if (_.ra) { flags |= 0x0080; }
        if (_.ad) { flags |= 0x0020; }
        if (_.cd) { flags |= 0x0010; }
        flags |= @as(u16, _.rcode);
        std.mem.writeInt(u16, out[2..4], flags, .big);
        std.mem.writeInt(u16, out[4..6], _.qd_count, .big);
        std.mem.writeInt(u16, out[6..8], _.an_count, .big);
        std.mem.writeInt(u16, out[8..10], _.ns_count, .big);
        std.mem.writeInt(u16, out[10..12], _.ar_count, .big);
        return out;
    }

    pub static fn decode(buf: []const u8): DnsHeader ! DnsWireError {
        if (buf.len < DNS_HEADER_LEN) {
            return DnsWireError.UnexpectedEof;
        }
        const flags = std.mem.readInt(u16, buf[2..4], .big);
        return DnsHeader{
            .id = std.mem.readInt(u16, buf[0..2], .big),
            .qr = (flags & 0x8000) != 0,
            .opcode = @truncate((flags >> 11) & 0x0F),
            .aa = (flags & 0x0400) != 0,
            .tc = (flags & 0x0200) != 0,
            .rd = (flags & 0x0100) != 0,
            .ra = (flags & 0x0080) != 0,
            .ad = (flags & 0x0020) != 0,
            .cd = (flags & 0x0010) != 0,
            .rcode = @truncate(flags & 0x000F),
            .qd_count = std.mem.readInt(u16, buf[4..6], .big),
            .an_count = std.mem.readInt(u16, buf[6..8], .big),
            .ns_count = std.mem.readInt(u16, buf[8..10], .big),
            .ar_count = std.mem.readInt(u16, buf[10..12], .big),
        };
    }
};

pub const DnsQuestion = struct {
    name: []const u8,
    qtype: u16,
    qclass: u16 = 1,

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe {
            alloc.free(_.name);
        }
    }
};

pub const MxData = struct {
    preference: u16,
    exchange: []const u8,
};

pub const SrvData = struct {
    priority: u16,
    weight: u16,
    port: u16,
    target: []const u8,
};

pub const SoaData = struct {
    mname: []const u8,
    rname: []const u8,
    serial: u32,
    refresh: u32,
    retry: u32,
    expire: u32,
    minimum: u32,
};

pub const CaaData = struct {
    flags: u8,
    tag: []const u8,
    value: []const u8,
};

pub const Edns0Opt = struct {
    udp_payload_size: u16,
    ext_rcode: u8,
    version: u8,
    dnssec_ok: bool,
    options_raw: []const u8,
};

pub const DnsRdata = union(enum) {
    a: [4]u8,
    aaaa: [16]u8,
    cname: []const u8,
    ns: []const u8,
    ptr: []const u8,
    mx: MxData,
    txt: [][]const u8,
    srv: SrvData,
    soa: SoaData,
    caa: CaaData,
    opt: []const u8,
    raw: []const u8,

    pub fn deinit(alloc: std.mem.Allocator) {
        switch (_) {
            .a, .aaaa => {},
            .cname, .ns, .ptr => |s| unsafe { alloc.free(s); },
            .mx => |m| unsafe { alloc.free(m.exchange); },
            .txt => |items| {
                for (item of items) {
                    unsafe {
                        alloc.free(item);
                    }
                }
                unsafe {
                    alloc.free(items);
                }
            },
            .srv => |s| unsafe { alloc.free(s.target); },
            .soa => |s| {
                unsafe {
                    alloc.free(s.mname);
                    alloc.free(s.rname);
                }
            },
            .caa => |c| {
                unsafe {
                    alloc.free(c.tag);
                    alloc.free(c.value);
                }
            },
            .opt, .raw => |b| unsafe { alloc.free(b); },
        }
    }
};

pub const DnsResourceRecord = struct {
    name: []const u8,
    rtype: u16,
    rclass: u16 = 1,
    ttl: u32 = 0,
    rdata: DnsRdata,

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe {
            alloc.free(_.name);
        }
        _.rdata.deinit(alloc);
    }
};

pub const DnsPacket = struct {
    header: DnsHeader,
    questions: []DnsQuestion,
    answers: []DnsResourceRecord,
    authorities: []DnsResourceRecord,
    additionals: []DnsResourceRecord,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (q of _.questions) {
            q.deinit(alloc);
        }
        unsafe {
            alloc.free(_.questions);
        }
        for (r of _.answers) {
            r.deinit(alloc);
        }
        unsafe {
            alloc.free(_.answers);
        }
        for (r of _.authorities) {
            r.deinit(alloc);
        }
        unsafe {
            alloc.free(_.authorities);
        }
        for (r of _.additionals) {
            r.deinit(alloc);
        }
        unsafe {
            alloc.free(_.additionals);
        }
    }
};

type StrSlice = []const u8;

pub const DecodedName = struct {
    name: []const u8,
    next_offset: usize,
};

pub fn decodeDnsName(alloc: std.mem.Allocator, packet: []const u8, start_offset: usize): DecodedName ! DnsWireError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let pos: usize = start_offset;
    let end_offset: usize = 0;
    let jumped: bool = false;
    let jumps: usize = 0;
    let total_wire_len: usize = 0;

    while (true) {
        if (pos >= packet.len) {
            return DnsWireError.UnexpectedEof;
        }
        const len_byte = packet[pos];
        const tag = len_byte & 0xC0;
        if (tag == 0xC0) {
            if (pos + 1 >= packet.len) {
                return DnsWireError.UnexpectedEof;
            }
            if (!jumped) {
                end_offset = pos + 2;
                jumped = true;
            }
            jumps += 1;
            if (jumps > DNS_MAX_POINTER_JUMPS) {
                return DnsWireError.CompressionLoop;
            }
            const ptr = (@as(usize, len_byte & 0x3F) << 8) | @as(usize, packet[pos + 1]);
            if (ptr < DNS_HEADER_LEN or ptr >= pos) {
                return DnsWireError.CompressionLoop;
            }
            pos = ptr;
            continue;
        }
        if (tag != 0) {
            return DnsWireError.InvalidLabel;
        }
        if (len_byte == 0) {
            if (!jumped) {
                end_offset = pos + 1;
            }
            break;
        }
        const label_len = @as(usize, len_byte);
        if (label_len > DNS_MAX_LABEL_LEN) {
            return DnsWireError.InvalidLabel;
        }
        if (pos + 1 + label_len > packet.len) {
            return DnsWireError.UnexpectedEof;
        }
        total_wire_len += 1 + label_len;
        if (total_wire_len + 1 > DNS_MAX_NAME_LEN) {
            return DnsWireError.NameTooLong;
        }
        if (out.items.len > 0) {
            out.appendByte('.') catch return DnsWireError.OutOfMemory;
        }
        out.appendSlice(packet[pos + 1 .. pos + 1 + label_len]) catch return DnsWireError.OutOfMemory;
        pos += 1 + label_len;
    }

    return DecodedName{
        .name = out.toOwnedSlice() catch return DnsWireError.OutOfMemory,
        .next_offset = end_offset,
    };
}

const CompEntry = struct {
    suffix: []const u8,
    offset: u16,
};

/// Scalar reference: ASCII case-insensitive DNS name equality.
pub fn dnsNameEqlIgnoreCaseScalar(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' and ca <= 'Z') ca += 32;
        if (cb >= 'A' and cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

/// 16-lane SIMD accelerated: ASCII case-insensitive DNS name equality.
pub fn dnsNameEqlIgnoreCaseSimd(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    const lo_A: Vec16u8 = @splat('A');
    const hi_Z: Vec16u8 = @splat('Z');
    const case_bit: Vec16u8 = @splat(0x20);

    let i: usize = 0;
    while (i + 16 <= a.len) {
        const va: Vec16u8 = a[i .. i + 16][0..16].*;
        const vb: Vec16u8 = b[i .. i + 16][0..16].*;
        const mask_a = (va >= lo_A) & (va <= hi_Z);
        const mask_b = (vb >= lo_A) & (vb <= hi_Z);
        const la = @select(u8, mask_a, va | case_bit, va);
        const lb = @select(u8, mask_b, vb | case_bit, vb);
        if (@reduce(.Or, la ^ lb) != 0) return false;
        i += 16;
    }
    while (i < a.len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' and ca <= 'Z') ca += 32;
        if (cb >= 'A' and cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

/// Scalar reference: copy DNS bytes.
pub fn copyDnsBytesScalar(dst: []u8, src: []const u8) {
    let n = if (dst.len < src.len) dst.len else src.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        dst[i] = src[i];
    }
}

/// 16-lane SIMD accelerated: copy DNS payload bytes.
pub fn copyDnsBytesSimd(dst: []u8, src: []const u8) {
    let n = if (dst.len < src.len) dst.len else src.len;
    let i: usize = 0;
    while (i + 16 <= n) {
        let v: Vec16u8 = src[i .. i + 16][0..16].*;
        dst[i .. i + 16][0..16].* = v;
        i += 16;
    }
    while (i < n) : (i += 1) {
        dst[i] = src[i];
    }
}

fn findSuffixOffset(entries: []const CompEntry, suffix: []const u8): u16? {
    for (e of entries) {
        if (dnsNameEqlIgnoreCaseSimd(e.suffix, suffix)) {
            return e.offset;
        }
    }
    return null;
}

pub fn encodeDnsName(
    buf: *OwnedBytes,
    alloc: std.mem.Allocator,
    raw_name: []const u8,
    comp_entries: *ManagedVec<CompEntry>?,
): void ! DnsWireError {
    * = alloc;
    const trimmed = std.mem.trim(u8, raw_name, ".");
    if (trimmed.len == 0) {
        buf.appendByte(0) catch return DnsWireError.OutOfMemory;
        return;
    }
    if (trimmed.len + 2 > DNS_MAX_NAME_LEN) {
        return DnsWireError.NameTooLong;
    }

    let idx: usize = 0;
    while (idx < trimmed.len) {
        const rest = trimmed[idx..];
        if (entries := comp_entries) {
            if (ptr := findSuffixOffset(entries.items, rest)) {
                const hi: u8 = @as(u8, 0xC0) | @as(u8, @truncate((ptr >> 8) & 0x3F));
                const lo: u8 = @truncate(ptr & 0xFF);
                buf.appendByte(hi) catch return DnsWireError.OutOfMemory;
                buf.appendByte(lo) catch return DnsWireError.OutOfMemory;
                return;
            }
            if (buf.items.len < 0x3FFF) {
                entries.push(CompEntry{
                    .suffix = rest,
                    .offset = @intCast(buf.items.len),
                }) catch return DnsWireError.OutOfMemory;
            }
        }
        const dot_pos = std.mem.indexOfScalarPos(u8, trimmed, idx, '.') orelse trimmed.len;
        const label = trimmed[idx..dot_pos];
        if (label.len == 0 or label.len > DNS_MAX_LABEL_LEN) {
            return DnsWireError.InvalidLabel;
        }
        buf.appendByte(@intCast(label.len)) catch return DnsWireError.OutOfMemory;
        buf.appendSlice(label) catch return DnsWireError.OutOfMemory;
        idx = if (dot_pos < trimmed.len) dot_pos + 1 else trimmed.len;
    }
    buf.appendByte(0) catch return DnsWireError.OutOfMemory;
}

fn appendU16(buf: *OwnedBytes, val: u16): void ! DnsWireError {
    let tmp: [2]u8 = undefined;
    std.mem.writeInt(u16, &tmp, val, .big);
    buf.appendSlice(&tmp) catch return DnsWireError.OutOfMemory;
}

fn appendU32(buf: *OwnedBytes, val: u32): void ! DnsWireError {
    let tmp: [4]u8 = undefined;
    std.mem.writeInt(u32, &tmp, val, .big);
    buf.appendSlice(&tmp) catch return DnsWireError.OutOfMemory;
}

fn encodeRecord(
    buf: *OwnedBytes,
    alloc: std.mem.Allocator,
    rr: DnsResourceRecord,
    comp_entries: *ManagedVec<CompEntry>?,
): void ! DnsWireError {
    try encodeDnsName(buf, alloc, rr.name, comp_entries);
    try appendU16(buf, rr.rtype);
    try appendU16(buf, rr.rclass);
    try appendU32(buf, rr.ttl);

    const rdlen_pos = buf.items.len;
    try appendU16(buf, 0);
    const data_start = buf.items.len;

    switch (rr.rdata) {
        .a => |ip| buf.appendSlice(&ip) catch return DnsWireError.OutOfMemory,
        .aaaa => |ip6| buf.appendSlice(&ip6) catch return DnsWireError.OutOfMemory,
        .cname, .ns, .ptr => |target| try encodeDnsName(buf, alloc, target, comp_entries),
        .mx => |m| {
            try appendU16(buf, m.preference);
            try encodeDnsName(buf, alloc, m.exchange, comp_entries);
        },
        .txt => |items| {
            for (chunk of items) {
                if (chunk.len > 255) {
                    return DnsWireError.InvalidRdata;
                }
                buf.appendByte(@intCast(chunk.len)) catch return DnsWireError.OutOfMemory;
                buf.appendSlice(chunk) catch return DnsWireError.OutOfMemory;
            }
        },
        .srv => |s| {
            try appendU16(buf, s.priority);
            try appendU16(buf, s.weight);
            try appendU16(buf, s.port);
            try encodeDnsName(buf, alloc, s.target, comp_entries);
        },
        .soa => |s| {
            try encodeDnsName(buf, alloc, s.mname, comp_entries);
            try encodeDnsName(buf, alloc, s.rname, comp_entries);
            try appendU32(buf, s.serial);
            try appendU32(buf, s.refresh);
            try appendU32(buf, s.retry);
            try appendU32(buf, s.expire);
            try appendU32(buf, s.minimum);
        },
        .caa => |c| {
            if (c.tag.len == 0 or c.tag.len > 15) {
                return DnsWireError.InvalidRdata;
            }
            buf.appendByte(c.flags) catch return DnsWireError.OutOfMemory;
            buf.appendByte(@intCast(c.tag.len)) catch return DnsWireError.OutOfMemory;
            buf.appendSlice(c.tag) catch return DnsWireError.OutOfMemory;
            buf.appendSlice(c.value) catch return DnsWireError.OutOfMemory;
        },
        .opt, .raw => |b| buf.appendSlice(b) catch return DnsWireError.OutOfMemory,
    }

    const rdata_len = buf.items.len - data_start;
    if (rdata_len > 65535) {
        return DnsWireError.InvalidRdata;
    }
    std.mem.writeInt(u16, buf.items[rdlen_pos .. rdlen_pos + 2][0..2], @intCast(rdata_len), .big);
}

pub fn encodeDnsPacket(alloc: std.mem.Allocator, pkt: DnsPacket, compress_names: bool): ([]u8) ! DnsWireError {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let comp_list = ManagedVec<CompEntry>.init(alloc);
    defer comp_list.deinit();
    const comp_ptr: *ManagedVec<CompEntry>? = if (compress_names) &comp_list else null;

    let hdr = pkt.header;
    hdr.qd_count = @intCast(pkt.questions.len);
    hdr.an_count = @intCast(pkt.answers.len);
    hdr.ns_count = @intCast(pkt.authorities.len);
    hdr.ar_count = @intCast(pkt.additionals.len);
    const hdr_bytes = hdr.encode();
    out.appendSlice(&hdr_bytes) catch return DnsWireError.OutOfMemory;

    for (q of pkt.questions) {
        try encodeDnsName(&out, alloc, q.name, comp_ptr);
        try appendU16(&out, q.qtype);
        try appendU16(&out, q.qclass);
    }
    for (rr of pkt.answers) {
        try encodeRecord(&out, alloc, rr, comp_ptr);
    }
    for (rr of pkt.authorities) {
        try encodeRecord(&out, alloc, rr, comp_ptr);
    }
    for (rr of pkt.additionals) {
        try encodeRecord(&out, alloc, rr, comp_ptr);
    }

    return out.toOwnedSlice() catch return DnsWireError.OutOfMemory;
}

fn decodeRdata(alloc: std.mem.Allocator, packet: []const u8, rtype: u16, rdata_start: usize, rdlen: usize): DnsRdata ! DnsWireError {
    if (rdata_start + rdlen > packet.len) {
        return DnsWireError.TruncatedRecord;
    }
    const slice = packet[rdata_start .. rdata_start + rdlen];
    const rt: DnsRecordType = @enumFromInt(rtype);
    switch (rt) {
        .A => {
            if (rdlen != 4) { return DnsWireError.InvalidRdata; }
            let ip: [4]u8 = undefined;
            @memcpy(&ip, slice);
            return DnsRdata{ .a = ip };
        },
        .AAAA => {
            if (rdlen != 16) { return DnsWireError.InvalidRdata; }
            let ip6: [16]u8 = undefined;
            @memcpy(&ip6, slice);
            return DnsRdata{ .aaaa = ip6 };
        },
        .CNAME => {
            const dn = try decodeDnsName(alloc, packet, rdata_start);
            if (dn.next_offset != rdata_start + rdlen) {
                unsafe {
                    alloc.free(dn.name);
                }
                return DnsWireError.InvalidRdata;
            }
            return DnsRdata{ .cname = dn.name };
        },
        .NS => {
            const dn = try decodeDnsName(alloc, packet, rdata_start);
            if (dn.next_offset != rdata_start + rdlen) {
                unsafe {
                    alloc.free(dn.name);
                }
                return DnsWireError.InvalidRdata;
            }
            return DnsRdata{ .ns = dn.name };
        },
        .PTR => {
            const dn = try decodeDnsName(alloc, packet, rdata_start);
            if (dn.next_offset != rdata_start + rdlen) {
                unsafe {
                    alloc.free(dn.name);
                }
                return DnsWireError.InvalidRdata;
            }
            return DnsRdata{ .ptr = dn.name };
        },
        .MX => {
            if (rdlen < 3) { return DnsWireError.InvalidRdata; }
            const pref = std.mem.readInt(u16, slice[0..2], .big);
            const dn = try decodeDnsName(alloc, packet, rdata_start + 2);
            if (dn.next_offset != rdata_start + rdlen) {
                unsafe {
                    alloc.free(dn.name);
                }
                return DnsWireError.InvalidRdata;
            }
            return DnsRdata{ .mx = MxData{ .preference = pref, .exchange = dn.name } };
        },
        .TXT => {
            let parts = ManagedVec<StrSlice>.init(alloc);
            errdefer {
                for (p of parts.items) {
                    unsafe {
                        alloc.free(p);
                    }
                }
                parts.deinit();
            }
            let off: usize = 0;
            while (off < slice.len) {
                const slen = @as(usize, slice[off]);
                off += 1;
                if (off + slen > slice.len) { return DnsWireError.InvalidRdata; }
                const copy = try unsafe { alloc.dupe(u8, slice[off .. off + slen]) };
                parts.push(copy) catch return DnsWireError.OutOfMemory;
                off += slen;
            }
            const owned_parts = unsafe { alloc.alloc(StrSlice, parts.items.len) } catch return DnsWireError.OutOfMemory;
            @memcpy(owned_parts, parts.items);
            parts.deinit();
            return DnsRdata{ .txt = owned_parts };
        },
        .SRV => {
            if (rdlen < 7) { return DnsWireError.InvalidRdata; }
            const prio = std.mem.readInt(u16, slice[0..2], .big);
            const wt = std.mem.readInt(u16, slice[2..4], .big);
            const port = std.mem.readInt(u16, slice[4..6], .big);
            const dn = try decodeDnsName(alloc, packet, rdata_start + 6);
            if (dn.next_offset != rdata_start + rdlen) {
                unsafe {
                    alloc.free(dn.name);
                }
                return DnsWireError.InvalidRdata;
            }
            return DnsRdata{ .srv = SrvData{ .priority = prio, .weight = wt, .port = port, .target = dn.name } };
        },
        .SOA => {
            const m = try decodeDnsName(alloc, packet, rdata_start);
            errdefer {
                unsafe {
                    alloc.free(m.name);
                }
            }
            const r = try decodeDnsName(alloc, packet, m.next_offset);
            errdefer {
                unsafe {
                    alloc.free(r.name);
                }
            }
            if (r.next_offset + 20 != rdata_start + rdlen) {
                return DnsWireError.InvalidRdata;
            }
            const tail = packet[r.next_offset .. r.next_offset + 20];
            return DnsRdata{ .soa = SoaData{
                .mname = m.name,
                .rname = r.name,
                .serial = std.mem.readInt(u32, tail[0..4], .big),
                .refresh = std.mem.readInt(u32, tail[4..8], .big),
                .retry = std.mem.readInt(u32, tail[8..12], .big),
                .expire = std.mem.readInt(u32, tail[12..16], .big),
                .minimum = std.mem.readInt(u32, tail[16..20], .big),
            } };
        },
        .CAA => {
            if (rdlen < 2) { return DnsWireError.InvalidRdata; }
            const flags = slice[0];
            const tag_len = @as(usize, slice[1]);
            if (tag_len == 0 or tag_len > 15 or 2 + tag_len > rdlen) {
                return DnsWireError.InvalidRdata;
            }
            const tag_copy = try unsafe { alloc.dupe(u8, slice[2 .. 2 + tag_len]) };
            errdefer {
                unsafe {
                    alloc.free(tag_copy);
                }
            }
            const val_copy = try unsafe { alloc.dupe(u8, slice[2 + tag_len .. rdlen]) };
            return DnsRdata{ .caa = CaaData{
                .flags = flags,
                .tag = tag_copy,
                .value = val_copy,
            } };
        },
        .OPT => return DnsRdata{ .opt = try unsafe { alloc.dupe(u8, slice) } },
        * => return DnsRdata{ .raw = try unsafe { alloc.dupe(u8, slice) } },
    }
}

fn decodeRecordList(
    alloc: std.mem.Allocator,
    packet: []const u8,
    pos_ptr: *usize,
    count: u16,
): ([]DnsResourceRecord) ! DnsWireError {
    let list = ManagedVec<DnsResourceRecord>.init(alloc);
    errdefer {
        for (rr of list.items) { rr.deinit(alloc); }
        list.deinit();
    }
    let i: u16 = 0;
    while (i < count) : (i += 1) {
        const dn = try decodeDnsName(alloc, packet, pos_ptr.*);
        errdefer {
            unsafe {
                alloc.free(dn.name);
            }
        }
        if (dn.next_offset + 10 > packet.len) {
            return DnsWireError.TruncatedRecord;
        }
        const meta = packet[dn.next_offset .. dn.next_offset + 10];
        const rtype = std.mem.readInt(u16, meta[0..2], .big);
        const rclass = std.mem.readInt(u16, meta[2..4], .big);
        const ttl = std.mem.readInt(u32, meta[4..8], .big);
        const rdlen = @as(usize, std.mem.readInt(u16, meta[8..10], .big));
        const rdata_start = dn.next_offset + 10;
        const rdata = try decodeRdata(alloc, packet, rtype, rdata_start, rdlen);
        pos_ptr.* = rdata_start + rdlen;
        list.push(DnsResourceRecord{
            .name = dn.name,
            .rtype = rtype,
            .rclass = rclass,
            .ttl = ttl,
            .rdata = rdata,
        }) catch return DnsWireError.OutOfMemory;
    }
    const owned = unsafe { alloc.alloc(DnsResourceRecord, list.items.len) } catch return DnsWireError.OutOfMemory;
    @memcpy(owned, list.items);
    list.deinit();
    return owned;
}

pub fn decodeDnsPacket(alloc: std.mem.Allocator, packet: []const u8): DnsPacket ! DnsWireError {
    const hdr = try DnsHeader.decode(packet);
    let pos: usize = DNS_HEADER_LEN;

    let qlist = ManagedVec<DnsQuestion>.init(alloc);
    errdefer {
        for (q of qlist.items) { q.deinit(alloc); }
        qlist.deinit();
    }
    let i: u16 = 0;
    while (i < hdr.qd_count) : (i += 1) {
        const dn = try decodeDnsName(alloc, packet, pos);
        errdefer {
            unsafe {
                alloc.free(dn.name);
            }
        }
        if (dn.next_offset + 4 > packet.len) {
            return DnsWireError.TruncatedRecord;
        }
        const qtype = std.mem.readInt(u16, packet[dn.next_offset .. dn.next_offset + 2][0..2], .big);
        const qclass = std.mem.readInt(u16, packet[dn.next_offset + 2 .. dn.next_offset + 4][0..2], .big);
        pos = dn.next_offset + 4;
        qlist.push(DnsQuestion{
            .name = dn.name,
            .qtype = qtype,
            .qclass = qclass,
        }) catch return DnsWireError.OutOfMemory;
    }
    const questions = unsafe { alloc.alloc(DnsQuestion, qlist.items.len) } catch return DnsWireError.OutOfMemory;
    @memcpy(questions, qlist.items);
    qlist.deinit();
    errdefer {
        for (q of questions) { q.deinit(alloc); }
        unsafe {
            alloc.free(questions);
        }
    }

    const answers = try decodeRecordList(alloc, packet, &pos, hdr.an_count);
    errdefer {
        for (r of answers) { r.deinit(alloc); }
        unsafe {
            alloc.free(answers);
        }
    }

    const authorities = try decodeRecordList(alloc, packet, &pos, hdr.ns_count);
    errdefer {
        for (r of authorities) { r.deinit(alloc); }
        unsafe {
            alloc.free(authorities);
        }
    }

    const additionals = try decodeRecordList(alloc, packet, &pos, hdr.ar_count);
    return DnsPacket{
        .header = hdr,
        .questions = questions,
        .answers = answers,
        .authorities = authorities,
        .additionals = additionals,
    };
}

/// Extracts EDNS0 OPT pseudo-RR fields (UDP payload size, extended RCODE, version, DO bit, options).
pub fn parseEdns0Opt(rr: DnsResourceRecord): Edns0Opt? {
    if (rr.rtype != 41) return null;
    const opts = switch (rr.rdata) {
        .opt => |b| b,
        else => return null,
    };
    return Edns0Opt{
        .udp_payload_size = rr.rclass,
        .ext_rcode = @truncate((rr.ttl >> 24) & 0xFF),
        .version = @truncate((rr.ttl >> 16) & 0xFF),
        .dnssec_ok = (rr.ttl & 0x8000) != 0,
        .options_raw = opts,
    };
}

/// Zero-heap validates a compressed DNS name at `start_offset` and returns its next wire offset.
pub fn validateDnsName(packet: []const u8, start_offset: usize): usize ! DnsWireError {
    let pos: usize = start_offset;
    let end_offset: usize = 0;
    let jumped: bool = false;
    let jumps: usize = 0;
    let total_wire_len: usize = 0;

    while (true) {
        if (pos >= packet.len) return DnsWireError.UnexpectedEof;
        const len_byte = packet[pos];
        const tag = len_byte & 0xC0;
        if (tag == 0xC0) {
            if (pos + 1 >= packet.len) return DnsWireError.UnexpectedEof;
            if (!jumped) {
                end_offset = pos + 2;
                jumped = true;
            }
            jumps += 1;
            if (jumps > DNS_MAX_POINTER_JUMPS) return DnsWireError.CompressionLoop;
            const ptr = (@as(usize, len_byte & 0x3F) << 8) | @as(usize, packet[pos + 1]);
            if (ptr < DNS_HEADER_LEN or ptr >= pos) return DnsWireError.CompressionLoop;
            pos = ptr;
            continue;
        }
        if (tag != 0) return DnsWireError.InvalidLabel;
        if (len_byte == 0) {
            if (!jumped) end_offset = pos + 1;
            break;
        }
        const label_len = @as(usize, len_byte);
        if (label_len > DNS_MAX_LABEL_LEN) return DnsWireError.InvalidLabel;
        if (pos + 1 + label_len > packet.len) return DnsWireError.UnexpectedEof;
        total_wire_len += 1 + label_len;
        if (total_wire_len + 1 > DNS_MAX_NAME_LEN) return DnsWireError.NameTooLong;
        pos += 1 + label_len;
    }
    return end_offset;
}

fn validateRecordListZeroHeap(packet: []const u8, pos_ptr: *usize, count: u16): void ! DnsWireError {
    let i: u16 = 0;
    while (i < count) : (i += 1) {
        const next_off = try validateDnsName(packet, pos_ptr.*);
        if (next_off + 10 > packet.len) return DnsWireError.TruncatedRecord;
        const meta = packet[next_off .. next_off + 10];
        const rtype = std.mem.readInt(u16, meta[0..2], .big);
        const rdlen = @as(usize, std.mem.readInt(u16, meta[8..10], .big));
        const rdata_start = next_off + 10;
        if (rdlen > packet.len - rdata_start) return DnsWireError.TruncatedRecord;

        const slice = packet[rdata_start .. rdata_start + rdlen];
        const rt: DnsRecordType = @enumFromInt(rtype);
        switch (rt) {
            .A => { if (rdlen != 4) return DnsWireError.InvalidRdata; },
            .AAAA => { if (rdlen != 16) return DnsWireError.InvalidRdata; },
            .CNAME, .NS, .PTR => {
                const dn_end = try validateDnsName(packet, rdata_start);
                if (dn_end != rdata_start + rdlen) return DnsWireError.InvalidRdata;
            },
            .MX => {
                if (rdlen < 3) return DnsWireError.InvalidRdata;
                const dn_end = try validateDnsName(packet, rdata_start + 2);
                if (dn_end != rdata_start + rdlen) return DnsWireError.InvalidRdata;
            },
            .TXT => {
                let off: usize = 0;
                while (off < slice.len) {
                    const slen = @as(usize, slice[off]);
                    off += 1;
                    if (slen > slice.len - off) return DnsWireError.InvalidRdata;
                    off += slen;
                }
            },
            .SRV => {
                if (rdlen < 7) return DnsWireError.InvalidRdata;
                const dn_end = try validateDnsName(packet, rdata_start + 6);
                if (dn_end != rdata_start + rdlen) return DnsWireError.InvalidRdata;
            },
            .SOA => {
                const m_end = try validateDnsName(packet, rdata_start);
                const r_end = try validateDnsName(packet, m_end);
                if (r_end + 20 != rdata_start + rdlen) return DnsWireError.InvalidRdata;
            },
            .CAA => {
                if (rdlen < 2) return DnsWireError.InvalidRdata;
                const tag_len = @as(usize, slice[1]);
                if (tag_len == 0 or tag_len > 15 or 2 + tag_len > rdlen) return DnsWireError.InvalidRdata;
            },
            * => {},
        }
        pos_ptr.* = rdata_start + rdlen;
    }
}

/// Zero-heap validates a complete DNS wire packet (header, questions, answers, authorities, additionals).
pub fn validateDnsPacket(packet: []const u8): void ! DnsWireError {
    const hdr = try DnsHeader.decode(packet);
    let pos: usize = DNS_HEADER_LEN;
    let i: u16 = 0;
    while (i < hdr.qd_count) : (i += 1) {
        const next_off = try validateDnsName(packet, pos);
        if (next_off + 4 > packet.len) return DnsWireError.TruncatedRecord;
        pos = next_off + 4;
    }
    try validateRecordListZeroHeap(packet, &pos, hdr.an_count);
    try validateRecordListZeroHeap(packet, &pos, hdr.ns_count);
    try validateRecordListZeroHeap(packet, &pos, hdr.ar_count);
}
