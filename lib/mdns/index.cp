// RFC 6762 (mDNS) & RFC 6763 (DNS-SD) LAN Service Discovery (cap:mdns)
// Replaces @homebridge/ciao — 100% pure CP, zero anyopaque, zero C/FFI deps.

const std = @import("std");
import { OwnedBytes } from "cap:col";

pub const MDNS_MULTICAST_ADDR: []const u8 = "224.0.0.251";
pub const MDNS_MULTICAST_IPV6: []const u8 = "ff02::fb";
pub const MDNS_PORT: u16 = 5353;

pub const MDNS_CLASS_IN: u16 = 1;
pub const MDNS_CLASS_IN_CACHE_FLUSH: u16 = 0x8001;
pub const MDNS_CLASS_IN_QU: u16 = 0x8001;
pub const MDNS_FLAG_RESPONSE: u16 = 0x8400; // QR=1, AA=1 (RFC 6762 §18.2 & §18.4)
pub const MDNS_DEFAULT_TTL: u32 = 120;

const MDNS_MAX_WIRE_NAME: usize = 255;
const MDNS_MAX_LABEL_LEN: usize = 63;
const MDNS_MAX_POINTER_JUMPS: usize = 16;
const MDNS_REGISTRY_CAPACITY: usize = 128;
const MDNS_MAX_TXT_PAIRS: usize = 16;

pub err MdnsError {
    BufferTooSmall,
    MalformedPacket,
    InvalidDomainName,
    CompressionLoop,
    OutOfMemory,
}

pub enum MdnsRecordType: u16 {
    A = 1,
    PTR = 12,
    TXT = 16,
    AAAA = 28,
    SRV = 33,
    ANY = 255,
}

pub fn recordTypeFromU16(raw: u16): MdnsRecordType? {
    return switch (raw) {
        1 => MdnsRecordType.A,
        12 => MdnsRecordType.PTR,
        16 => MdnsRecordType.TXT,
        28 => MdnsRecordType.AAAA,
        33 => MdnsRecordType.SRV,
        255 => MdnsRecordType.ANY,
        else => null,
    };
}

pub struct MdnsTxtKv {
    key: []const u8 = "",
    value: []const u8 = "",
}

pub struct MdnsOwnedTxtKv {
    key: []u8 = "",
    value: []u8 = "",
}

pub struct MdnsServiceSpec {
    instance_name: []const u8 = "",
    service_type: []const u8 = "",
    domain: []const u8 = "local",
    hostname: []const u8 = "",
    port: u16 = 0,
    ipv4: [4]u8 = [0, 0, 0, 0],
    txt_kv: []const MdnsTxtKv = &.{},
}

pub struct MdnsHeader {
    id: u16 = 0,
    flags: u16 = 0,
    qdcount: u16 = 0,
    ancount: u16 = 0,
    nscount: u16 = 0,
    arcount: u16 = 0,

    pub fn isResponse(): bool {
        return (_.flags & 0x8000) != 0;
    }

    pub fn isAuthoritative(): bool {
        return (_.flags & 0x0400) != 0;
    }
}

pub struct DecodedDnsName {
    name: []u8,
    next_offset: usize,
}

pub struct MdnsQuestion {
    name: []u8 = "",
    qtype: u16 = 0,
    qclass: u16 = MDNS_CLASS_IN,
    unicast_response: bool = false,
}

pub struct MdnsSrvData {
    priority: u16 = 0,
    weight: u16 = 0,
    port: u16 = 0,
    target: []u8 = "",
}

pub struct MdnsRecord {
    name: []u8 = "",
    rtype: u16 = 0,
    rclass: u16 = MDNS_CLASS_IN,
    cache_flush: bool = false,
    ttl: u32 = 0,
    rdata: []u8 = "",
    ipv4: [4]u8 = [0, 0, 0, 0],
    ipv6: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    ptr_target: []u8 = "",
    srv: MdnsSrvData = MdnsSrvData {},
    txt_entries: []MdnsOwnedTxtKv = &.{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.name.len > 0) {
                alloc.free(_.name);
                _.name = "";
            }
            if (_.rdata.len > 0) {
                alloc.free(_.rdata);
                _.rdata = "";
            }
            if (_.ptr_target.len > 0) {
                alloc.free(_.ptr_target);
                _.ptr_target = "";
            }
            if (_.srv.target.len > 0) {
                alloc.free(_.srv.target);
                _.srv.target = "";
            }
            if (_.txt_entries.len > 0) {
                let i: usize = 0;
                while (i < _.txt_entries.len) {
                    if (_.txt_entries[i].key.len > 0) {
                        alloc.free(_.txt_entries[i].key);
                    }
                    if (_.txt_entries[i].value.len > 0) {
                        alloc.free(_.txt_entries[i].value);
                    }
                    i += 1;
                }
                alloc.free(_.txt_entries);
                _.txt_entries = &.{};
            }
        }
    }
}

pub struct MdnsPacket {
    header: MdnsHeader = MdnsHeader {},
    questions: []MdnsQuestion = &.{},
    answers: []MdnsRecord = &.{},
    authorities: []MdnsRecord = &.{},
    additionals: []MdnsRecord = &.{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.questions.len > 0) {
            unsafe {
                let i: usize = 0;
                while (i < _.questions.len) {
                    if (_.questions[i].name.len > 0) {
                        alloc.free(_.questions[i].name);
                    }
                    i += 1;
                }
                alloc.free(_.questions);
            }
            _.questions = &.{};
        }
        freeRecordSlice(alloc, _.answers);
        _.answers = &.{};
        freeRecordSlice(alloc, _.authorities);
        _.authorities = &.{};
        freeRecordSlice(alloc, _.additionals);
        _.additionals = &.{};
    }
}

fn freeRecordSlice(alloc: std.mem.Allocator, recs: []MdnsRecord) {
    if (recs.len == 0) {
        return;
    }
    let i: usize = 0;
    while (i < recs.len) {
        let r = *recs[i];
        r.deinit(alloc);
        i += 1;
    }
    unsafe {
        alloc.free(recs);
    }
}

// ============================================================================
// Big-Endian Wire Helpers
// ============================================================================

fn readU16BE(buf: []const u8, off: usize): u16 {
    return ((buf[off] as u16) << 8) | (buf[off + 1] as u16);
}

fn readU32BE(buf: []const u8, off: usize): u32 {
    return ((buf[off] as u32) << 24) |
        ((buf[off + 1] as u32) << 16) |
        ((buf[off + 2] as u32) << 8) |
        (buf[off + 3] as u32);
}

fn writeU16BE(buf: []u8, off: usize, v: u16) {
    buf[off] = ((v >> 8) & 0xFF) as u8;
    buf[off + 1] = (v & 0xFF) as u8;
}

fn writeU32BE(buf: []u8, off: usize, v: u32) {
    buf[off] = ((v >> 24) & 0xFF) as u8;
    buf[off + 1] = ((v >> 16) & 0xFF) as u8;
    buf[off + 2] = ((v >> 8) & 0xFF) as u8;
    buf[off + 3] = (v & 0xFF) as u8;
}

fn appendU16BE(list: *OwnedBytes, v: u16): void! {
    let tmp: [2]u8 = [((v >> 8) & 0xFF) as u8, (v & 0xFF) as u8];
    list.appendSlice(tmp[0..2]) catch return MdnsError.OutOfMemory;
}

fn appendU32BE(list: *OwnedBytes, v: u32): void! {
    let tmp: [4]u8 = [
        ((v >> 24) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        (v & 0xFF) as u8,
    ];
    list.appendSlice(tmp[0..4]) catch return MdnsError.OutOfMemory;
}

fn asciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    return c;
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (asciiLower(a[i]) != asciiLower(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

// ============================================================================
// RFC 1035 DNS Name Codec (Encode + Pointer-Compressed Decode with Loop Guard)
// ============================================================================

/// Encode a dotted domain name into RFC 1035 length-prefixed labels terminated by `0x00`.
/// Strips a single optional trailing dot. Rejects empty labels and labels > 63 bytes.
pub fn encodeDnsName(name: []const u8, out: []u8): usize! {
    if (name.len == 0) {
        return MdnsError.InvalidDomainName;
    }
    // Root domain "."
    if (name.len == 1 && name[0] == '.') {
        if (out.len < 1) {
            return MdnsError.BufferTooSmall;
        }
        out[0] = 0;
        return 1;
    }

    let trimmed = name;
    if (trimmed[trimmed.len - 1] == '.') {
        trimmed = trimmed[0..(trimmed.len - 1)];
    }
    if (trimmed.len == 0 || trimmed[0] == '.') {
        return MdnsError.InvalidDomainName;
    }

    let write_pos: usize = 0;
    let label_start: usize = 0;
    let i: usize = 0;
    while (i <= trimmed.len) {
        let is_sep = (i == trimmed.len) || (trimmed[i] == '.');
        if (is_sep) {
            let label_len = i - label_start;
            if (label_len == 0 || label_len > MDNS_MAX_LABEL_LEN) {
                return MdnsError.InvalidDomainName;
            }
            if (write_pos + 1 + label_len + 1 > MDNS_MAX_WIRE_NAME) {
                return MdnsError.InvalidDomainName;
            }
            if (write_pos + 1 + label_len + 1 > out.len) {
                return MdnsError.BufferTooSmall;
            }
            out[write_pos] = label_len as u8;
            write_pos += 1;
            let k: usize = 0;
            while (k < label_len) {
                out[write_pos + k] = trimmed[label_start + k];
                k += 1;
            }
            write_pos += label_len;
            label_start = i + 1;
        }
        i += 1;
    }

    if (write_pos >= out.len) {
        return MdnsError.BufferTooSmall;
    }
    out[write_pos] = 0;
    return write_pos + 1;
}

/// Decode an RFC 1035 domain name from `packet` starting at `start_offset`.
/// Supports RFC 1035 §4.1.4 pointer compression (`0xC0`) with strict loop & bounds guards.
/// Caller owns `DecodedDnsName.name` and must free it with `alloc`.
pub fn decodeDnsName(alloc: std.mem.Allocator, packet: []const u8, start_offset: usize): DecodedDnsName! {
    if (start_offset >= packet.len) {
        return MdnsError.MalformedPacket;
    }

    let out_buf: [256]u8 = [0; 256];
    let out_len: usize = 0;

    let visited: [MDNS_MAX_POINTER_JUMPS]usize = [0; MDNS_MAX_POINTER_JUMPS];
    let jumps: usize = 0;
    let jumped = false;
    let next_offset: usize = start_offset;
    let cur: usize = start_offset;
    let steps: usize = 0;

    while (true) {
        if (cur >= packet.len) {
            return MdnsError.MalformedPacket;
        }
        steps += 1;
        if (steps > 256) {
            return MdnsError.CompressionLoop;
        }

        let len_byte = packet[cur];
        if (len_byte == 0) {
            if (!jumped) {
                next_offset = cur + 1;
            }
            break;
        }

        let tag = len_byte & 0xC0;
        if (tag == 0xC0) {
            if (cur + 1 >= packet.len) {
                return MdnsError.MalformedPacket;
            }
            let ptr: usize = (((len_byte & 0x3F) as usize) << 8) | (packet[cur + 1] as usize);
            if (ptr >= packet.len) {
                return MdnsError.MalformedPacket;
            }
            // Self-pointer or cycle check
            if (ptr == cur) {
                return MdnsError.CompressionLoop;
            }
            let v: usize = 0;
            while (v < jumps) {
                if (visited[v] == ptr) {
                    return MdnsError.CompressionLoop;
                }
                v += 1;
            }
            if (jumps >= MDNS_MAX_POINTER_JUMPS) {
                return MdnsError.CompressionLoop;
            }
            visited[jumps] = cur;
            jumps += 1;
            if (!jumped) {
                next_offset = cur + 2;
                jumped = true;
            }
            cur = ptr;
            continue;
        }

        if (tag != 0) {
            // Reserved label bits (0x40 / 0x80)
            return MdnsError.MalformedPacket;
        }

        let label_len: usize = len_byte as usize;
        if (label_len > MDNS_MAX_LABEL_LEN || cur + 1 + label_len > packet.len) {
            return MdnsError.MalformedPacket;
        }

        if (out_len > 0) {
            if (out_len + 1 > MDNS_MAX_WIRE_NAME) {
                return MdnsError.InvalidDomainName;
            }
            out_buf[out_len] = '.';
            out_len += 1;
        }
        if (out_len + label_len > MDNS_MAX_WIRE_NAME) {
            return MdnsError.InvalidDomainName;
        }

        let k: usize = 0;
        while (k < label_len) {
            out_buf[out_len + k] = packet[cur + 1 + k];
            k += 1;
        }
        out_len += label_len;
        cur += 1 + label_len;
    }

    let duped = unsafe { alloc.dupe(u8, out_buf[0..out_len]) } catch return MdnsError.OutOfMemory;
    return DecodedDnsName {
        name: duped,
        next_offset: next_offset,
    };
}

// ============================================================================
// RFC 6762 / 6763 Packet Builders
// ============================================================================

/// Build an RFC 6762 mDNS standard query packet for `qname` and `qtype`.
/// Caller owns the returned slice and must free it with `alloc`.
pub fn buildMdnsQueryPacket(alloc: std.mem.Allocator, qname: []const u8, qtype: MdnsRecordType): ([]u8)! {
    let encoded_name: [256]u8 = [0; 256];
    let name_len = encodeDnsName(qname, encoded_name[0..256])?;

    let total_len = 12 + name_len + 4;
    let out = unsafe { alloc.alloc(u8, total_len) } catch return MdnsError.OutOfMemory;

    // 12-byte RFC 6762 query header: ID=0, Flags=0, QDCOUNT=1, AN/NS/AR=0
    writeU16BE(out, 0, 0);
    writeU16BE(out, 2, 0);
    writeU16BE(out, 4, 1);
    writeU16BE(out, 6, 0);
    writeU16BE(out, 8, 0);
    writeU16BE(out, 10, 0);

    let i: usize = 0;
    while (i < name_len) {
        out[12 + i] = encoded_name[i];
        i += 1;
    }
    let q_off = 12 + name_len;
    writeU16BE(out, q_off, qtype as u16);
    writeU16BE(out, q_off + 2, MDNS_CLASS_IN);
    return out;
}

fn trimTrailingDot(s: []const u8): []const u8 {
    if (s.len > 0 && s[s.len - 1] == '.') {
        return s[0..(s.len - 1)];
    }
    return s;
}

/// Build an RFC 6762/6763 mDNS announcement response packet containing PTR + SRV + TXT + A
/// records in a single packet using RFC 1035 pointer compression.
/// Caller owns the returned slice and must free it with `alloc`.
pub fn buildMdnsAnnouncementPacket(alloc: std.mem.Allocator, spec: MdnsServiceSpec, ttl_sec: u32): ([]u8)! {
    let inst = trimTrailingDot(spec.instance_name);
    let svc = trimTrailingDot(spec.service_type);
    let dom = trimTrailingDot(if (spec.domain.len > 0) spec.domain else "local");
    let host = trimTrailingDot(spec.hostname);

    if (inst.len == 0 || inst.len > MDNS_MAX_LABEL_LEN || svc.len == 0 || dom.len == 0 || host.len == 0) {
        return MdnsError.InvalidDomainName;
    }

    // Compose <service_type>.<domain>
    let svc_fqdn_buf: [256]u8 = [0; 256];
    if (svc.len + 1 + dom.len > 255) {
        return MdnsError.InvalidDomainName;
    }
    let pos: usize = 0;
    let k: usize = 0;
    while (k < svc.len) {
        svc_fqdn_buf[pos + k] = svc[k];
        k += 1;
    }
    pos += svc.len;
    svc_fqdn_buf[pos] = '.';
    pos += 1;
    k = 0;
    while (k < dom.len) {
        svc_fqdn_buf[pos + k] = dom[k];
        k += 1;
    }
    pos += dom.len;
    let svc_fqdn = svc_fqdn_buf[0..pos];

    // Pre-encode wire names
    let svc_wire: [256]u8 = [0; 256];
    let svc_wire_len = encodeDnsName(svc_fqdn, svc_wire[0..256])?;

    let host_wire: [256]u8 = [0; 256];
    let host_wire_len = encodeDnsName(host, host_wire[0..256])?;

    let buf = OwnedBytes.init(alloc);
    errdefer buf.deinit();

    // 12-byte RFC 6762 authoritative response header: ID=0, Flags=0x8400, QD=0, AN=4, NS=0, AR=0
    appendU16BE(*buf, 0)?;
    appendU16BE(*buf, MDNS_FLAG_RESPONSE)?;
    appendU16BE(*buf, 0)?;
    appendU16BE(*buf, 4)?;
    appendU16BE(*buf, 0)?;
    appendU16BE(*buf, 0)?;

    // Record 1: PTR (<service_type>.<domain> -> <instance_name>.<service_type>.<domain>)
    let svc_name_off: usize = buf.length(); // 12
    buf.appendSlice(svc_wire[0..svc_wire_len]) catch return MdnsError.OutOfMemory;
    appendU16BE(*buf, MdnsRecordType.PTR as u16)?;
    appendU16BE(*buf, MDNS_CLASS_IN)?; // Shared PTR record: no cache-flush bit
    appendU32BE(*buf, ttl_sec)?;
    // PTR RDATA uses compression pointer to svc_name_off: [inst_len][inst][0xC0 | ptr_hi][ptr_lo]
    let ptr_rdlength: u16 = (1 + inst.len + 2) as u16;
    appendU16BE(*buf, ptr_rdlength)?;
    let inst_name_off: usize = buf.length();
    buf.appendByte(inst.len as u8) catch return MdnsError.OutOfMemory;
    buf.appendSlice(inst) catch return MdnsError.OutOfMemory;
    appendU16BE(*buf, (0xC000 | (svc_name_off as u16)))?;

    // Record 2: SRV (<instance_name>.<service_type>.<domain> -> priority=0, weight=0, port, host)
    appendU16BE(*buf, (0xC000 | (inst_name_off as u16)))?;
    appendU16BE(*buf, MdnsRecordType.SRV as u16)?;
    appendU16BE(*buf, MDNS_CLASS_IN_CACHE_FLUSH)?;
    appendU32BE(*buf, ttl_sec)?;
    let srv_rdlength: u16 = (6 + host_wire_len) as u16;
    appendU16BE(*buf, srv_rdlength)?;
    appendU16BE(*buf, 0)?; // priority
    appendU16BE(*buf, 0)?; // weight
    appendU16BE(*buf, spec.port)?;
    let host_name_off: usize = buf.length();
    buf.appendSlice(host_wire[0..host_wire_len]) catch return MdnsError.OutOfMemory;

    // Record 3: TXT (<instance_name>.<service_type>.<domain> -> key=value pairs)
    appendU16BE(*buf, (0xC000 | (inst_name_off as u16)))?;
    appendU16BE(*buf, MdnsRecordType.TXT as u16)?;
    appendU16BE(*buf, MDNS_CLASS_IN_CACHE_FLUSH)?;
    appendU32BE(*buf, ttl_sec)?;
    // Compute TXT payload length first
    let txt_payload = OwnedBytes.init(alloc);
    defer txt_payload.deinit();
    if (spec.txt_kv.len == 0) {
        // RFC 6763 §6.1: empty TXT record MUST contain a single zero byte
        txt_payload.appendByte(0) catch return MdnsError.OutOfMemory;
    } else {
        let ti: usize = 0;
        while (ti < spec.txt_kv.len) {
            let kv = spec.txt_kv[ti];
            let entry_len: usize = if (kv.value.len > 0) (kv.key.len + 1 + kv.value.len) else kv.key.len;
            if (entry_len == 0 || entry_len > 255) {
                return MdnsError.MalformedPacket;
            }
            txt_payload.appendByte(entry_len as u8) catch return MdnsError.OutOfMemory;
            txt_payload.appendSlice(kv.key) catch return MdnsError.OutOfMemory;
            if (kv.value.len > 0) {
                txt_payload.appendByte('=') catch return MdnsError.OutOfMemory;
                txt_payload.appendSlice(kv.value) catch return MdnsError.OutOfMemory;
            }
            ti += 1;
        }
    }
    if (txt_payload.length() > 65535) {
        return MdnsError.MalformedPacket;
    }
    appendU16BE(*buf, txt_payload.length() as u16)?;
    buf.appendSlice(txt_payload.asSlice()) catch return MdnsError.OutOfMemory;

    // Record 4: A (<hostname> -> ipv4)
    appendU16BE(*buf, (0xC000 | (host_name_off as u16)))?;
    appendU16BE(*buf, MdnsRecordType.A as u16)?;
    appendU16BE(*buf, MDNS_CLASS_IN_CACHE_FLUSH)?;
    appendU32BE(*buf, ttl_sec)?;
    appendU16BE(*buf, 4)?;
    buf.appendSlice(spec.ipv4[0..4]) catch return MdnsError.OutOfMemory;

    let result = buf.toOwnedSlice() catch return MdnsError.OutOfMemory;
    return result;
}

// ============================================================================
// RFC 6762 / 6763 Packet Parser
// ============================================================================

fn parseTxtEntries(alloc: std.mem.Allocator, rdata: []const u8): ([]MdnsOwnedTxtKv)! {
    // First pass: count valid non-empty TXT strings
    let count: usize = 0;
    let off: usize = 0;
    while (off < rdata.len) {
        let slen: usize = rdata[off] as usize;
        off += 1;
        if (off + slen > rdata.len) {
            return MdnsError.MalformedPacket;
        }
        if (slen > 0) {
            count += 1;
        }
        off += slen;
    }
    if (count == 0) {
        return &.{};
    }

    let entries = unsafe { alloc.alloc(MdnsOwnedTxtKv, count) } catch return MdnsError.OutOfMemory;
    let filled: usize = 0;
    errdefer {
        unsafe {
            let j: usize = 0;
            while (j < filled) {
                if (entries[j].key.len > 0) {
                    alloc.free(entries[j].key);
                }
                if (entries[j].value.len > 0) {
                    alloc.free(entries[j].value);
                }
                j += 1;
            }
            alloc.free(entries);
        }
    }

    off = 0;
    while (off < rdata.len) {
        let slen: usize = rdata[off] as usize;
        off += 1;
        let item = rdata[off..(off + slen)];
        off += slen;
        if (slen == 0) {
            continue;
        }
        // Split on first '=' per RFC 6763 §6.4
        let eq_idx: usize = slen;
        let p: usize = 0;
        while (p < slen) {
            if (item[p] == '=') {
                eq_idx = p;
                break;
            }
            p += 1;
        }
        let k_slice = item[0..eq_idx];
        let v_slice: []const u8 = if (eq_idx < slen) item[(eq_idx + 1)..slen] else "";
        let k_owned = unsafe { alloc.dupe(u8, k_slice) } catch return MdnsError.OutOfMemory;
        errdefer {
            unsafe {
                alloc.free(k_owned);
            }
        }
        let v_owned: []u8 = if (v_slice.len > 0)
            (unsafe { alloc.dupe(u8, v_slice) } catch return MdnsError.OutOfMemory)
        else
            "";
        entries[filled] = MdnsOwnedTxtKv {
            key: k_owned,
            value: v_owned,
        };
        filled += 1;
    }

    return entries;
}

fn parseRecordSection(
    alloc: std.mem.Allocator,
    raw: []const u8,
    cursor: *usize,
    count: u16,
): ([]MdnsRecord)! {
    if (count == 0) {
        return &.{};
    }
    let n: usize = count as usize;
    let recs = unsafe { alloc.alloc(MdnsRecord, n) } catch return MdnsError.OutOfMemory;
    let filled: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < filled) {
            let r = *recs[j];
            r.deinit(alloc);
            j += 1;
        }
        unsafe {
            alloc.free(recs);
        }
    }

    let i: usize = 0;
    while (i < n) {
        let dn = decodeDnsName(alloc, raw, cursor.*)?;
        let rec = MdnsRecord {
            name: dn.name,
        };
        errdefer rec.deinit(alloc);
        cursor.* = dn.next_offset;

        if (cursor.* + 10 > raw.len) {
            return MdnsError.MalformedPacket;
        }
        rec.rtype = readU16BE(raw, cursor.*);
        let raw_class = readU16BE(raw, cursor.* + 2);
        rec.cache_flush = (raw_class & 0x8000) != 0;
        rec.rclass = raw_class & 0x7FFF;
        rec.ttl = readU32BE(raw, cursor.* + 4);
        let rdlength: usize = readU16BE(raw, cursor.* + 8) as usize;
        cursor.* += 10;

        if (cursor.* + rdlength > raw.len) {
            return MdnsError.MalformedPacket;
        }
        let rdata_start = cursor.*;
        let rdata_slice = raw[rdata_start..(rdata_start + rdlength)];
        if (rdlength > 0) {
            rec.rdata = unsafe { alloc.dupe(u8, rdata_slice) } catch return MdnsError.OutOfMemory;
        }
        cursor.* += rdlength;

        // Decode type-specific RDATA
        if (rec.rtype == (MdnsRecordType.A as u16)) {
            if (rdlength != 4) {
                return MdnsError.MalformedPacket;
            }
            rec.ipv4[0] = rdata_slice[0];
            rec.ipv4[1] = rdata_slice[1];
            rec.ipv4[2] = rdata_slice[2];
            rec.ipv4[3] = rdata_slice[3];
        } else if (rec.rtype == (MdnsRecordType.AAAA as u16)) {
            if (rdlength != 16) {
                return MdnsError.MalformedPacket;
            }
            let b: usize = 0;
            while (b < 16) {
                rec.ipv6[b] = rdata_slice[b];
                b += 1;
            }
        } else if (rec.rtype == (MdnsRecordType.PTR as u16)) {
            let target_dn = decodeDnsName(alloc, raw, rdata_start)?;
            rec.ptr_target = target_dn.name;
        } else if (rec.rtype == (MdnsRecordType.SRV as u16)) {
            if (rdlength < 7) {
                return MdnsError.MalformedPacket;
            }
            let prio = readU16BE(raw, rdata_start);
            let weight = readU16BE(raw, rdata_start + 2);
            let port = readU16BE(raw, rdata_start + 4);
            let target_dn = decodeDnsName(alloc, raw, rdata_start + 6)?;
            rec.srv = MdnsSrvData {
                priority: prio,
                weight: weight,
                port: port,
                target: target_dn.name,
            };
        } else if (rec.rtype == (MdnsRecordType.TXT as u16)) {
            rec.txt_entries = parseTxtEntries(alloc, rdata_slice)?;
        }

        recs[filled] = rec;
        filled += 1;
        i += 1;
    }

    return recs;
}

/// Parse a raw RFC 6762 mDNS UDP packet into structured header, questions, and records.
/// Caller must call `pkt.deinit(alloc)` when done.
pub fn parseMdnsPacket(alloc: std.mem.Allocator, raw: []const u8): MdnsPacket! {
    if (raw.len < 12) {
        return MdnsError.MalformedPacket;
    }

    let pkt = MdnsPacket {
        header: MdnsHeader {
            id: readU16BE(raw, 0),
            flags: readU16BE(raw, 2),
            qdcount: readU16BE(raw, 4),
            ancount: readU16BE(raw, 6),
            nscount: readU16BE(raw, 8),
            arcount: readU16BE(raw, 10),
        },
    };
    errdefer pkt.deinit(alloc);

    let cursor: usize = 12;

    if (pkt.header.qdcount > 0) {
        let qn: usize = pkt.header.qdcount as usize;
        let qs = unsafe { alloc.alloc(MdnsQuestion, qn) } catch return MdnsError.OutOfMemory;
        let q_filled: usize = 0;
        errdefer {
            unsafe {
                let j: usize = 0;
                while (j < q_filled) {
                    if (qs[j].name.len > 0) {
                        alloc.free(qs[j].name);
                    }
                    j += 1;
                }
                alloc.free(qs);
            }
        }
        let qi: usize = 0;
        while (qi < qn) {
            let dn = decodeDnsName(alloc, raw, cursor)?;
            errdefer {
                unsafe {
                    alloc.free(dn.name);
                }
            }
            cursor = dn.next_offset;
            if (cursor + 4 > raw.len) {
                return MdnsError.MalformedPacket;
            }
            let qtype = readU16BE(raw, cursor);
            let raw_qclass = readU16BE(raw, cursor + 2);
            cursor += 4;
            qs[q_filled] = MdnsQuestion {
                name: dn.name,
                qtype: qtype,
                qclass: raw_qclass & 0x7FFF,
                unicast_response: (raw_qclass & 0x8000) != 0,
            };
            q_filled += 1;
            qi += 1;
        }
        pkt.questions = qs;
    }

    pkt.answers = parseRecordSection(alloc, raw, *cursor, pkt.header.ancount)?;
    pkt.authorities = parseRecordSection(alloc, raw, *cursor, pkt.header.nscount)?;
    pkt.additionals = parseRecordSection(alloc, raw, *cursor, pkt.header.arcount)?;

    return pkt;
}

// ============================================================================
// In-Memory LAN Service Registry (Zero Heap Alloc, Deterministic TTL Expiry)
// ============================================================================

pub struct MdnsRegistryEntry {
    active: bool = false,
    instance_buf: [64]u8 = [0; 64],
    instance_len: usize = 0,
    service_buf: [128]u8 = [0; 128],
    service_len: usize = 0,
    domain_buf: [64]u8 = [0; 64],
    domain_len: usize = 0,
    host_buf: [128]u8 = [0; 128],
    host_len: usize = 0,
    port: u16 = 0,
    ipv4: [4]u8 = [0, 0, 0, 0],
    ttl_sec: u32 = 0,
    expires_at_ms: i64 = 0,

    pub fn instanceName(): []const u8 {
        return _.instance_buf[0.._.instance_len];
    }

    pub fn serviceType(): []const u8 {
        return _.service_buf[0.._.service_len];
    }

    pub fn domainName(): []const u8 {
        return _.domain_buf[0.._.domain_len];
    }

    pub fn hostName(): []const u8 {
        return _.host_buf[0.._.host_len];
    }
}

fn copyIntoFixed(dst: []u8, src: []const u8): usize {
    let n = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) {
        dst[i] = src[i];
        i += 1;
    }
    return n;
}

/// Fixed-capacity in-memory mDNS LAN service registry (128 slots, zero heap allocation).
pub struct MdnsServiceRegistry {
    entries: [MDNS_REGISTRY_CAPACITY]MdnsRegistryEntry = [MdnsRegistryEntry {}; MDNS_REGISTRY_CAPACITY],
    active_count: usize = 0,

    pub static fn init(): MdnsServiceRegistry {
        return MdnsServiceRegistry {};
    }

    pub fn count(): usize {
        return _.active_count;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < MDNS_REGISTRY_CAPACITY) {
            _.entries[i].active = false;
            i += 1;
        }
        _.active_count = 0;
    }

    /// Register or refresh a service in the LAN registry.
    /// Per RFC 6762 §10.1, `ttl_sec == 0` acts as a goodbye packet and removes the service.
    /// Returns true if stored/updated (or removed on ttl==0), false if registry is full or invalid.
    pub fn registerService(*_, spec: MdnsServiceSpec, ttl_sec: u32, now_ms: i64): bool {
        let inst = trimTrailingDot(spec.instance_name);
        let svc = trimTrailingDot(spec.service_type);
        let dom = trimTrailingDot(if (spec.domain.len > 0) spec.domain else "local");
        let host = trimTrailingDot(spec.hostname);
        if (inst.len == 0 || svc.len == 0) {
            return false;
        }

        if (ttl_sec == 0) {
            return _.unregisterService(inst, svc);
        }

        // Check if already present -> update in place
        let free_idx: usize = MDNS_REGISTRY_CAPACITY;
        let i: usize = 0;
        while (i < MDNS_REGISTRY_CAPACITY) {
            if (_.entries[i].active) {
                if (asciiEqlIgnoreCase(_.entries[i].instanceName(), inst) &&
                    asciiEqlIgnoreCase(_.entries[i].serviceType(), svc))
                {
                    let e = *_.entries[i];
                    e.domain_len = copyIntoFixed(e.domain_buf[0..64], dom);
                    e.host_len = copyIntoFixed(e.host_buf[0..128], host);
                    e.port = spec.port;
                    e.ipv4 = spec.ipv4;
                    e.ttl_sec = ttl_sec;
                    e.expires_at_ms = now_ms + ((ttl_sec as i64) * 1000);
                    return true;
                }
            } else if (free_idx == MDNS_REGISTRY_CAPACITY) {
                free_idx = i;
            }
            i += 1;
        }

        if (free_idx == MDNS_REGISTRY_CAPACITY) {
            return false;
        }

        let slot = *_.entries[free_idx];
        slot.active = true;
        slot.instance_len = copyIntoFixed(slot.instance_buf[0..64], inst);
        slot.service_len = copyIntoFixed(slot.service_buf[0..128], svc);
        slot.domain_len = copyIntoFixed(slot.domain_buf[0..64], dom);
        slot.host_len = copyIntoFixed(slot.host_buf[0..128], host);
        slot.port = spec.port;
        slot.ipv4 = spec.ipv4;
        slot.ttl_sec = ttl_sec;
        slot.expires_at_ms = now_ms + ((ttl_sec as i64) * 1000);
        _.active_count += 1;
        return true;
    }

    /// Remove a service matching `instance_name` and `service_type` (case-insensitive).
    pub fn unregisterService(*_, instance_name: []const u8, service_type: []const u8): bool {
        let inst = trimTrailingDot(instance_name);
        let svc = trimTrailingDot(service_type);
        let i: usize = 0;
        while (i < MDNS_REGISTRY_CAPACITY) {
            if (_.entries[i].active &&
                asciiEqlIgnoreCase(_.entries[i].instanceName(), inst) &&
                asciiEqlIgnoreCase(_.entries[i].serviceType(), svc))
            {
                _.entries[i].active = false;
                if (_.active_count > 0) {
                    _.active_count -= 1;
                }
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Find all active services matching `service_type` (case-insensitive) and copy into `out`.
    /// Returns the number of matching entries written.
    pub fn findByType(service_type: []const u8, out: []MdnsRegistryEntry): usize {
        let svc = trimTrailingDot(service_type);
        let found: usize = 0;
        let i: usize = 0;
        while (i < MDNS_REGISTRY_CAPACITY && found < out.len) {
            if (_.entries[i].active && asciiEqlIgnoreCase(_.entries[i].serviceType(), svc)) {
                out[found] = _.entries[i];
                found += 1;
            }
            i += 1;
        }
        return found;
    }

    /// Evict all entries whose `expires_at_ms <= now_ms`. Returns the number of pruned entries.
    pub fn pruneExpired(*_, now_ms: i64): usize {
        let pruned: usize = 0;
        let i: usize = 0;
        while (i < MDNS_REGISTRY_CAPACITY) {
            if (_.entries[i].active && _.entries[i].expires_at_ms <= now_ms) {
                _.entries[i].active = false;
                if (_.active_count > 0) {
                    _.active_count -= 1;
                }
                pruned += 1;
            }
            i += 1;
        }
        return pruned;
    }
}
