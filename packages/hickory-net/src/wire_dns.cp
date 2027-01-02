// RFC 1035 / RFC 6891 DNS wire-format message, name compression, records, and EDNS0 OPT codec.

const std = @import("std");
import { strEq, eqIgnoreCase } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { DnsNetErr, ResponseCode } from "./error.cp";
import { Ipv4Addr, Ipv6Addr } from "./runtime.cp";

pub const DNS_HEADER_LEN: usize = 12;
pub const MAX_DNS_LABEL_LEN: usize = 63;
pub const MAX_DNS_NAME_LEN: usize = 255;

/// DNS Message Type (QR bit).
pub enum MessageType: u1 {
    Query = 0,
    Response = 1,
}

/// DNS OpCode (RFC 1035 / RFC 2136).
pub enum OpCode: u4 {
    Query = 0,
    IQuery = 1,
    Status = 2,
    Notify = 4,
    Update = 5,

    pub static fn fromU4(v: u4): OpCode {
        return switch (v) {
            0 => .Query,
            1 => .IQuery,
            2 => .Status,
            4 => .Notify,
            5 => .Update,
            else => .Query,
        };
    }
}

/// DNS Resource Record Type (RFC 1035, 3596, 4034, 5155, 6891, 9460).
pub enum RecordType: u16 {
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
    DS = 43,
    RRSIG = 46,
    NSEC = 47,
    DNSKEY = 48,
    NSEC3 = 50,
    NSEC3PARAM = 51,
    TLSA = 52,
    SVCB = 64,
    HTTPS = 65,
    CAA = 257,
    ANY = 255,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .A => "A",
            .NS => "NS",
            .CNAME => "CNAME",
            .SOA => "SOA",
            .PTR => "PTR",
            .MX => "MX",
            .TXT => "TXT",
            .AAAA => "AAAA",
            .SRV => "SRV",
            .OPT => "OPT",
            .DS => "DS",
            .RRSIG => "RRSIG",
            .NSEC => "NSEC",
            .DNSKEY => "DNSKEY",
            .NSEC3 => "NSEC3",
            .NSEC3PARAM => "NSEC3PARAM",
            .TLSA => "TLSA",
            .SVCB => "SVCB",
            .HTTPS => "HTTPS",
            .CAA => "CAA",
            .ANY => "ANY",
        };
    }

    pub static fn fromU16(v: u16): RecordType {
        return switch (v) {
            1 => .A,
            2 => .NS,
            5 => .CNAME,
            6 => .SOA,
            12 => .PTR,
            15 => .MX,
            16 => .TXT,
            28 => .AAAA,
            33 => .SRV,
            41 => .OPT,
            43 => .DS,
            46 => .RRSIG,
            47 => .NSEC,
            48 => .DNSKEY,
            50 => .NSEC3,
            51 => .NSEC3PARAM,
            52 => .TLSA,
            64 => .SVCB,
            65 => .HTTPS,
            257 => .CAA,
            255 => .ANY,
            else => .ANY,
        };
    }

    pub fn isDnssec(): bool {
        return _ == .DS || _ == .RRSIG || _ == .NSEC || _ == .DNSKEY || _ == .NSEC3 || _ == .NSEC3PARAM;
    }
}

/// DNS Class (RFC 1035 / RFC 2136).
pub enum DnsClass: u16 {
    IN = 1,
    CH = 3,
    HS = 4,
    NONE = 254,
    ANY = 255,

    pub static fn fromU16(v: u16): DnsClass {
        return switch (v) {
            1 => .IN,
            3 => .CH,
            4 => .HS,
            254 => .NONE,
            255 => .ANY,
            else => .IN,
        };
    }
}

/// 12-byte DNS Header (RFC 1035 Section 4.1.1).
pub struct DnsHeader {
    id: u16 = 0,
    message_type: MessageType = .Query,
    op_code: OpCode = .Query,
    authoritative: bool = false,
    truncated: bool = false,
    recursion_desired: bool = true,
    recursion_available: bool = false,
    authentic_data: bool = false,
    checking_disabled: bool = false,
    response_code: ResponseCode = .NoError,
    query_count: u16 = 0,
    answer_count: u16 = 0,
    name_server_count: u16 = 0,
    additional_count: u16 = 0,

    pub fn encode(buf: *OwnedBytes, alloc: std.mem.Allocator): !void {
        let flags: u16 = 0;
        if (_.message_type == .Response) flags |= 0x8000;
        flags |= @as(u16, @intFromEnum(_.op_code)) << 11;
        if (_.authoritative) flags |= 0x0400;
        if (_.truncated) flags |= 0x0200;
        if (_.recursion_desired) flags |= 0x0100;
        if (_.recursion_available) flags |= 0x0080;
        if (_.authentic_data) flags |= 0x0020;
        if (_.checking_disabled) flags |= 0x0010;
        flags |= (@intFromEnum(_.response_code) & 0x000f);

        writeU16Be(buf, alloc, _.id)?;
        writeU16Be(buf, alloc, flags)?;
        writeU16Be(buf, alloc, _.query_count)?;
        writeU16Be(buf, alloc, _.answer_count)?;
        writeU16Be(buf, alloc, _.name_server_count)?;
        writeU16Be(buf, alloc, _.additional_count)?;
    }

    pub static fn decode(data: []const u8): DnsHeader! {
        if (data.len < DNS_HEADER_LEN) return DnsNetErr.MessageTooShort;
        const id = readU16Be(data, 0);
        const flags = readU16Be(data, 2);
        return DnsHeader{
            id: id,
            message_type: if ((flags & 0x8000) != 0) .Response else .Query,
            op_code: OpCode.fromU4(@truncate((flags >> 11) & 0x0f)),
            authoritative: (flags & 0x0400) != 0,
            truncated: (flags & 0x0200) != 0,
            recursion_desired: (flags & 0x0100) != 0,
            recursion_available: (flags & 0x0080) != 0,
            authentic_data: (flags & 0x0020) != 0,
            checking_disabled: (flags & 0x0010) != 0,
            response_code: ResponseCode.fromU16(flags & 0x000f),
            query_count: readU16Be(data, 4),
            answer_count: readU16Be(data, 6),
            name_server_count: readU16Be(data, 8),
            additional_count: readU16Be(data, 10),
        };
    }
}

/// DNS Question section entry (QNAME, QTYPE, QCLASS).
pub struct DnsQuery {
    name: []u8 = [],
    query_type: RecordType = .A,
    query_class: DnsClass = .IN,
    mdns_unicast_response: bool = false,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, qtype: RecordType): DnsQuery! {
        return DnsQuery{
            name: normalizeDnsName(alloc, name)?,
            query_type: qtype,
            query_class: .IN,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): DnsQuery! {
        return DnsQuery{
            name: unsafe { alloc.dupe(u8, _.name) }?,
            query_type: _.query_type,
            query_class: _.query_class,
            mdns_unicast_response: _.mdns_unicast_response,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = []; }
    }

    pub fn encode(buf: *OwnedBytes, alloc: std.mem.Allocator): !void {
        encodeDnsName(buf, alloc, _.name)?;
        writeU16Be(buf, alloc, @intFromEnum(_.query_type))?;
        let cls: u16 = @intFromEnum(_.query_class);
        if (_.mdns_unicast_response) cls |= 0x8000;
        writeU16Be(buf, alloc, cls)?;
    }
}

/// DNS Resource Record (NAME, TYPE, CLASS, TTL, RDATA).
pub struct DnsRecord {
    name: []u8 = [],
    rr_type: RecordType = .A,
    dns_class: DnsClass = .IN,
    ttl: u32 = 300,
    rdata: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, rr_type: RecordType, ttl: u32, rdata: []const u8): DnsRecord! {
        const n = normalizeDnsName(alloc, name)?;
        errdefer { unsafe { alloc.free(n); } }
        return DnsRecord{
            name: n,
            rr_type: rr_type,
            dns_class: .IN,
            ttl: ttl,
            rdata: unsafe { alloc.dupe(u8, rdata) }?,
        };
    }

    pub static fn fromIpv4(alloc: std.mem.Allocator, name: []const u8, ttl: u32, ip: Ipv4Addr): DnsRecord! {
        return DnsRecord.init(alloc, name, .A, ttl, &ip.octets);
    }

    pub static fn fromIpv6(alloc: std.mem.Allocator, name: []const u8, ttl: u32, ip: Ipv6Addr): DnsRecord! {
        return DnsRecord.init(alloc, name, .AAAA, ttl, &ip.bytes);
    }

    pub fn clone(alloc: std.mem.Allocator): DnsRecord! {
        const n = unsafe { alloc.dupe(u8, _.name) }?;
        errdefer { unsafe { alloc.free(n); } }
        return DnsRecord{
            name: n,
            rr_type: _.rr_type,
            dns_class: _.dns_class,
            ttl: _.ttl,
            rdata: unsafe { alloc.dupe(u8, _.rdata) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = []; }
        if (_.rdata.len > 0) { unsafe { alloc.free(_.rdata); } _.rdata = []; }
    }

    pub fn asIpv4(): Ipv4Addr? {
        if (_.rr_type != .A || _.rdata.len != 4) return null;
        return Ipv4Addr.init(_.rdata[0], _.rdata[1], _.rdata[2], _.rdata[3]);
    }

    pub fn encode(buf: *OwnedBytes, alloc: std.mem.Allocator): !void {
        encodeDnsName(buf, alloc, _.name)?;
        writeU16Be(buf, alloc, @intFromEnum(_.rr_type))?;
        writeU16Be(buf, alloc, @intFromEnum(_.dns_class))?;
        writeU32Be(buf, alloc, _.ttl)?;
        writeU16Be(buf, alloc, @intCast(_.rdata.len))?;
        buf.appendSlice(_.rdata)?;
    }
}

/// EDNS0 OPT pseudo-record parameters (RFC 6891).
pub struct EdnsConfig {
    max_payload: u16 = 1232,
    version: u8 = 0,
    dnssec_ok: bool = false,
    extended_rcode: u8 = 0,

    pub static fn init(max_payload: u16, dnssec_ok: bool): EdnsConfig {
        return EdnsConfig{ max_payload: max_payload, dnssec_ok: dnssec_ok };
    }

    pub fn encodeOptRecord(buf: *OwnedBytes, alloc: std.mem.Allocator): !void {
        buf.appendByte(0)?; // root label
        writeU16Be(buf, alloc, @intFromEnum(RecordType.OPT))?;
        writeU16Be(buf, alloc, _.max_payload)?;
        const ttl: u32 = (@as(u32, _.extended_rcode) << 24) |
            (@as(u32, _.version) << 16) |
            (if (_.dnssec_ok) @as(u32, 0x8000) else 0);
        writeU32Be(buf, alloc, ttl)?;
        writeU16Be(buf, alloc, 0)?; // RDLENGTH = 0
    }
}

/// Complete DNS Message supporting full RFC 1035 wire encoding & decoding (including name compression pointers).
pub struct DnsMessage {
    header: DnsHeader = DnsHeader{},
    queries: ManagedVec<DnsQuery> = ManagedVec<DnsQuery>.init(std.heap.page_allocator),
    answers: ManagedVec<DnsRecord> = ManagedVec<DnsRecord>.init(std.heap.page_allocator),
    name_servers: ManagedVec<DnsRecord> = ManagedVec<DnsRecord>.init(std.heap.page_allocator),
    additionals: ManagedVec<DnsRecord> = ManagedVec<DnsRecord>.init(std.heap.page_allocator),
    edns: EdnsConfig? = null,

    pub static fn query(alloc: std.mem.Allocator, id: u16, name: []const u8, qtype: RecordType): DnsMessage! {
        let msg = DnsMessage{
            header: DnsHeader{ id: id, message_type: .Query, op_code: .Query, recursion_desired: true },
            queries: ManagedVec<DnsQuery>.init(alloc),
            answers: ManagedVec<DnsRecord>.init(alloc),
            name_servers: ManagedVec<DnsRecord>.init(alloc),
            additionals: ManagedVec<DnsRecord>.init(alloc),
        };
        errdefer msg.deinit(alloc);
        msg.queries.push(DnsQuery.init(alloc, name, qtype)?)?;
        return msg;
    }

    pub static fn responseFromQuery(alloc: std.mem.Allocator, req: *const DnsMessage, rcode: ResponseCode): DnsMessage! {
        let msg = DnsMessage{
            header: DnsHeader{
                id: req.header.id,
                message_type: .Response,
                op_code: req.header.op_code,
                recursion_desired: req.header.recursion_desired,
                recursion_available: true,
                response_code: rcode,
            },
            queries: ManagedVec<DnsQuery>.init(alloc),
            answers: ManagedVec<DnsRecord>.init(alloc),
            name_servers: ManagedVec<DnsRecord>.init(alloc),
            additionals: ManagedVec<DnsRecord>.init(alloc),
        };
        errdefer msg.deinit(alloc);
        for (q of req.queries.items) msg.queries.push(q.clone(alloc)?)?;
        return msg;
    }

    pub fn clone(alloc: std.mem.Allocator): DnsMessage! {
        let out = DnsMessage{
            header: _.header,
            queries: ManagedVec<DnsQuery>.init(alloc),
            answers: ManagedVec<DnsRecord>.init(alloc),
            name_servers: ManagedVec<DnsRecord>.init(alloc),
            additionals: ManagedVec<DnsRecord>.init(alloc),
            edns: _.edns,
        };
        errdefer out.deinit(alloc);
        for (q of _.queries.items) out.queries.push(q.clone(alloc)?)?;
        for (r of _.answers.items) out.answers.push(r.clone(alloc)?)?;
        for (r of _.name_servers.items) out.name_servers.push(r.clone(alloc)?)?;
        for (r of _.additionals.items) out.additionals.push(r.clone(alloc)?)?;
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*q of _.queries.items) q.deinit(alloc);
        _.queries.deinit();
        for (*r of _.answers.items) r.deinit(alloc);
        _.answers.deinit();
        for (*r of _.name_servers.items) r.deinit(alloc);
        _.name_servers.deinit();
        for (*r of _.additionals.items) r.deinit(alloc);
        _.additionals.deinit();
    }

    pub fn addAnswer(*_, alloc: std.mem.Allocator, rec: DnsRecord): !void {
        if (_.answers.capacity() == 0) {
            _.answers.alloc = alloc;
        }
        _.answers.push(rec)?;
    }

    pub fn addAuthority(*_, alloc: std.mem.Allocator, rec: DnsRecord): !void {
        if (_.name_servers.capacity() == 0) {
            _.name_servers.alloc = alloc;
        }
        _.name_servers.push(rec)?;
    }

    pub fn setEdns(*_, cfg: EdnsConfig) { _.edns = cfg; }

    pub fn toBytes(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);

        let hdr = _.header;
        hdr.query_count = @intCast(_.queries.items.len);
        hdr.answer_count = @intCast(_.answers.items.len);
        hdr.name_server_count = @intCast(_.name_servers.items.len);
        hdr.additional_count = @intCast(_.additionals.items.len + (if (_.edns != null) @as(usize, 1) else 0));

        hdr.encode(&buf, alloc)?;
        for (q of _.queries.items) q.encode(&buf, alloc)?;
        for (r of _.answers.items) r.encode(&buf, alloc)?;
        for (r of _.name_servers.items) r.encode(&buf, alloc)?;
        for (r of _.additionals.items) r.encode(&buf, alloc)?;
        if (ed := _.edns) ed.encodeOptRecord(&buf, alloc)?;
        return buf.toOwnedSlice();
    }

    pub static fn fromBytes(alloc: std.mem.Allocator, wire: []const u8): DnsMessage! {
        const hdr = DnsHeader.decode(wire)?;
        let msg = DnsMessage{
            header: hdr,
            queries: ManagedVec<DnsQuery>.init(alloc),
            answers: ManagedVec<DnsRecord>.init(alloc),
            name_servers: ManagedVec<DnsRecord>.init(alloc),
            additionals: ManagedVec<DnsRecord>.init(alloc),
        };
        errdefer msg.deinit(alloc);

        let pos: usize = DNS_HEADER_LEN;
        for (qi of 0..hdr.query_count) {
            * = qi;
            const qname = decodeDnsName(alloc, wire, &pos)?;
            errdefer { unsafe { alloc.free(qname); } }
            if (pos + 4 > wire.len) return DnsNetErr.MessageTooShort;
            const qt = RecordType.fromU16(readU16Be(wire, pos));
            const raw_cls = readU16Be(wire, pos + 2);
            pos += 4;
            msg.queries.push(DnsQuery{
                name: qname,
                query_type: qt,
                query_class: DnsClass.fromU16(raw_cls & 0x7fff),
                mdns_unicast_response: (raw_cls & 0x8000) != 0,
            })?;
        }

        for (ai of 0..hdr.answer_count) {
            * = ai;
            msg.answers.push(decodeRecord(alloc, wire, &pos)?)?;
        }
        for (ni of 0..hdr.name_server_count) {
            * = ni;
            msg.name_servers.push(decodeRecord(alloc, wire, &pos)?)?;
        }
        for (adi of 0..hdr.additional_count) {
            * = adi;
            let rec = decodeRecord(alloc, wire, &pos)?;
            if (rec.rr_type == .OPT) {
                const payload_sz = @intFromEnum(rec.dns_class);
                const do_bit = (rec.ttl & 0x8000) != 0;
                msg.edns = EdnsConfig{
                    max_payload: if (payload_sz < 512) 1232 else payload_sz,
                    version: @truncate((rec.ttl >> 16) & 0xff),
                    dnssec_ok: do_bit,
                    extended_rcode: @truncate((rec.ttl >> 24) & 0xff),
                };
                rec.deinit(alloc);
            } else {
                msg.additionals.push(rec)?;
            }
        }
        return msg;
    }
}

fn decodeRecord(alloc: std.mem.Allocator, wire: []const u8, pos: *usize): DnsRecord! {
    const name = decodeDnsName(alloc, wire, pos)?;
    errdefer { unsafe { alloc.free(name); } }
    if (pos.* + 10 > wire.len) return DnsNetErr.MessageTooShort;
    const rr_type = RecordType.fromU16(readU16Be(wire, pos.*));
    const dns_cls = DnsClass.fromU16(readU16Be(wire, pos.* + 2));
    const ttl = readU32Be(wire, pos.* + 4);
    const rdlen: usize = readU16Be(wire, pos.* + 8);
    pos.* += 10;
    if (pos.* + rdlen > wire.len) return DnsNetErr.MessageTooShort;
    const rdata = unsafe { alloc.dupe(u8, wire[pos.* .. pos.* + rdlen]) }?;
    pos.* += rdlen;
    return DnsRecord{
        name: name,
        rr_type: rr_type,
        dns_class: dns_cls,
        ttl: ttl,
        rdata: rdata,
    };
}

/// Normalize a DNS domain name to trailing-dot FQDN form (e.g. `"example.com"` -> `"example.com."`).
pub fn normalizeDnsName(alloc: std.mem.Allocator, raw: []const u8): ([]u8)! {
    if (raw.len == 0 || strEq(raw, ".")) return unsafe { alloc.dupe(u8, ".") };
    if (raw[raw.len - 1] == '.') return unsafe { alloc.dupe(u8, raw) };
    return std.fmt.allocPrint(alloc, "{s}.", .{raw});
}

/// Encode a DNS domain name into RFC 1035 wire label sequence terminated by `0x00`.
pub fn encodeDnsName(buf: *OwnedBytes, alloc: std.mem.Allocator, name: []const u8): !void {
    * = alloc;
    if (name.len == 0 || strEq(name, ".")) {
        buf.appendByte(0)?;
        return;
    }
    let pos: usize = 0;
    while (pos < name.len) {
        let end = pos;
        while (end < name.len && name[end] != '.') : (end += 1) {}
        const label = name[pos..end];
        if (label.len > MAX_DNS_LABEL_LEN) return DnsNetErr.InvalidLabel;
        if (label.len > 0) {
            buf.appendByte(@intCast(label.len))?;
            buf.appendSlice(label)?;
        }
        pos = if (end < name.len) end + 1 else name.len;
    }
    buf.appendByte(0)?;
}

/// Decode a DNS domain name from RFC 1035 wire format with compression pointer loop protection.
pub fn decodeDnsName(alloc: std.mem.Allocator, wire: []const u8, pos: *usize): ([]u8)! {
    let out = OwnedBytes.init(alloc);

    let cur = pos.*;
    let jumped = false;
    let jumps: usize = 0;

    while (true) {
        if (cur >= wire.len) return DnsNetErr.MessageTooShort;
        const len_byte = wire[cur];
        if (len_byte == 0) {
            if (!jumped) pos.* = cur + 1;
            break;
        }
        if ((len_byte & 0xc0) == 0xc0) {
            if (cur + 1 >= wire.len) return DnsNetErr.MessageTooShort;
            const offset: usize = (@as(usize, len_byte & 0x3f) << 8) | @as(usize, wire[cur + 1]);
            if (offset >= wire.len) return DnsNetErr.CompressionLoop;
            if (!jumped) pos.* = cur + 2;
            jumped = true;
            cur = offset;
            jumps += 1;
            if (jumps > 64) return DnsNetErr.CompressionLoop;
            continue;
        }
        if ((len_byte & 0xc0) != 0) return DnsNetErr.InvalidLabel;
        cur += 1;
        const label_len: usize = len_byte;
        if (cur + label_len > wire.len) return DnsNetErr.MessageTooShort;
        out.appendSlice(wire[cur .. cur + label_len])?;
        out.appendByte('.')?;
        cur += label_len;
        if (out.items.len > MAX_DNS_NAME_LEN) return DnsNetErr.InvalidName;
    }

    if (out.items.len == 0) {
        out.appendByte('.')?;
    }
    return out.toOwnedSlice();
}

pub fn writeU16Be(buf: *OwnedBytes, alloc: std.mem.Allocator, v: u16): !void {
    * = alloc;
    buf.appendByte(@truncate(v >> 8))?;
    buf.appendByte(@truncate(v & 0xff))?;
}

pub fn writeU32Be(buf: *OwnedBytes, alloc: std.mem.Allocator, v: u32): !void {
    * = alloc;
    buf.appendByte(@truncate(v >> 24))?;
    buf.appendByte(@truncate((v >> 16) & 0xff))?;
    buf.appendByte(@truncate((v >> 8) & 0xff))?;
    buf.appendByte(@truncate(v & 0xff))?;
}

pub fn readU16Be(data: []const u8, offset: usize): u16 {
    return (@as(u16, data[offset]) << 8) | @as(u16, data[offset + 1]);
}

pub fn readU32Be(data: []const u8, offset: usize): u32 {
    return (@as(u32, data[offset]) << 24) |
        (@as(u32, data[offset + 1]) << 16) |
        (@as(u32, data[offset + 2]) << 8) |
        @as(u32, data[offset + 3]);
}
