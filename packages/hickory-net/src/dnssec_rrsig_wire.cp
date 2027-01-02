// RFC 4034 Section 3 RRSIG wire codec and canonical TBS (To-Be-Signed) RRset serializer.

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes } from "cap:col";
import { DnsNetErr } from "./error.cp";
import {
    RecordType, DnsRecord, MAX_DNS_LABEL_LEN, decodeDnsName,
    readU16Be, readU32Be,
} from "./wire_dns.cp";
import { DnssecAlgorithm, RrsigRecord } from "./dnssec_types.cp";

fn appendDnsNameBytes(buf: *OwnedBytes, name: []const u8): !void {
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

fn appendU16BeBytes(buf: *OwnedBytes, v: u16): !void {
    buf.appendByte(@truncate(v >> 8))?;
    buf.appendByte(@truncate(v & 0xff))?;
}

fn appendU32BeBytes(buf: *OwnedBytes, v: u32): !void {
    buf.appendByte(@truncate(v >> 24))?;
    buf.appendByte(@truncate((v >> 16) & 0xff))?;
    buf.appendByte(@truncate((v >> 8) & 0xff))?;
    buf.appendByte(@truncate(v & 0xff))?;
}

/// Encode the RRSIG RDATA prefix (everything except the signature bytes), used both
/// for wire encoding and as the prefix of RFC 4035 Section 5.3.2 TBS data.
pub fn encodeRrsigPrefix(buf: *OwnedBytes, alloc: std.mem.Allocator, rrsig: *const RrsigRecord): !void {
    appendU16BeBytes(buf, @intFromEnum(rrsig.type_covered))?;
    buf.appendByte(@intFromEnum(rrsig.algorithm))?;
    buf.appendByte(rrsig.labels)?;
    appendU32BeBytes(buf, rrsig.original_ttl)?;
    appendU32BeBytes(buf, rrsig.sig_expiration)?;
    appendU32BeBytes(buf, rrsig.sig_inception)?;
    appendU16BeBytes(buf, rrsig.key_tag)?;

    let lower_signer = unsafe { alloc.alloc(u8, rrsig.signer_name.len) }?;
    defer { unsafe { alloc.free(lower_signer); } }
    for (i of 0..rrsig.signer_name.len) lower_signer[i] = std.ascii.toLower(rrsig.signer_name[i]);
    appendDnsNameBytes(buf, lower_signer)?;
}

/// Encode a complete `RrsigRecord` to wire RDATA.
pub fn encodeRrsigRdata(alloc: std.mem.Allocator, rrsig: *const RrsigRecord): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    encodeRrsigPrefix(&out, alloc, rrsig)?;
    out.appendSlice(rrsig.signature)?;
    return out.toOwnedSlice();
}

/// Decode an RRSIG RDATA wire buffer into `RrsigRecord`.
pub fn decodeRrsigRdata(alloc: std.mem.Allocator, rdata: []const u8): RrsigRecord! {
    if (rdata.len < 19) return DnsNetErr.MessageTooShort;
    const type_cov = RecordType.fromU16(readU16Be(rdata, 0));
    const alg = DnssecAlgorithm.fromU8(rdata[2]);
    const labels = rdata[3];
    const orig_ttl = readU32Be(rdata, 4);
    const exp = readU32Be(rdata, 8);
    const inc = readU32Be(rdata, 12);
    const ktag = readU16Be(rdata, 16);
    let pos: usize = 18;
    const signer = decodeDnsName(alloc, rdata, &pos)?;
    defer { unsafe { alloc.free(signer); } }
    return RrsigRecord.init(alloc, type_cov, alg, labels, orig_ttl, inc, exp, ktag, signer, rdata[pos..]);
}

/// Construct RFC 4035 Section 5.3.2 canonical To-Be-Signed (TBS) byte stream for an RRset.
pub fn buildRrsigTbsData(alloc: std.mem.Allocator, rrsig: *const RrsigRecord, rrset: []const DnsRecord): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    encodeRrsigPrefix(&out, alloc, rrsig)?;
    for (rec of rrset) {
        let lower_name = unsafe { alloc.alloc(u8, rec.name.len) }?;
        defer { unsafe { alloc.free(lower_name); } }
        for (i of 0..rec.name.len) lower_name[i] = std.ascii.toLower(rec.name[i]);
        appendDnsNameBytes(&out, lower_name)?;
        appendU16BeBytes(&out, @intFromEnum(rec.rr_type))?;
        appendU16BeBytes(&out, @intFromEnum(rec.dns_class))?;
        appendU32BeBytes(&out, rrsig.original_ttl)?;
        appendU16BeBytes(&out, @intCast(rec.rdata.len))?;
        out.appendSlice(rec.rdata)?;
    }
    return out.toOwnedSlice();
}
