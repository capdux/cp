// RFC 4034 Section 3 RRSIG wire codec and canonical TBS (To-Be-Signed) RRset serializer.

const std = @import("std");
import { DnsNetErr } from "./error.cp";
import {
    RecordType, DnsRecord, encodeDnsName, decodeDnsName,
    writeU16Be, writeU32Be, readU16Be, readU32Be,
} from "./wire_dns.cp";
import { DnssecAlgorithm, RrsigRecord } from "./dnssec_types.cp";

/// Encode the RRSIG RDATA prefix (everything except the signature bytes), used both
/// for wire encoding and as the prefix of RFC 4035 Section 5.3.2 TBS data.
pub fn encodeRrsigPrefix(buf: *std.ArrayList(u8), alloc: std.mem.Allocator, rrsig: *const RrsigRecord): !void {
    writeU16Be(buf, alloc, @intFromEnum(rrsig.type_covered))?;
    buf.append(alloc, @intFromEnum(rrsig.algorithm))?;
    buf.append(alloc, rrsig.labels)?;
    writeU32Be(buf, alloc, rrsig.original_ttl)?;
    writeU32Be(buf, alloc, rrsig.sig_expiration)?;
    writeU32Be(buf, alloc, rrsig.sig_inception)?;
    writeU16Be(buf, alloc, rrsig.key_tag)?;

    let lower_signer = unsafe { alloc.alloc(u8, rrsig.signer_name.len) }?;
    defer { unsafe { alloc.free(lower_signer); } }
    for (i of 0..rrsig.signer_name.len) lower_signer[i] = std.ascii.toLower(rrsig.signer_name[i]);
    encodeDnsName(buf, alloc, lower_signer)?;
}

/// Encode a complete `RrsigRecord` to wire RDATA.
pub fn encodeRrsigRdata(alloc: std.mem.Allocator, rrsig: *const RrsigRecord): ([]u8)! {
    let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    encodeRrsigPrefix(&out, alloc, rrsig)?;
    out.appendSlice(alloc, rrsig.signature)?;
    return out.toOwnedSlice(alloc);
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
    let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    encodeRrsigPrefix(&out, alloc, rrsig)?;
    for (rec of rrset) {
        let lower_name = unsafe { alloc.alloc(u8, rec.name.len) }?;
        defer { unsafe { alloc.free(lower_name); } }
        for (i of 0..rec.name.len) lower_name[i] = std.ascii.toLower(rec.name[i]);
        encodeDnsName(&out, alloc, lower_name)?;
        writeU16Be(&out, alloc, @intFromEnum(rec.rr_type))?;
        writeU16Be(&out, alloc, @intFromEnum(rec.dns_class))?;
        writeU32Be(&out, alloc, rrsig.original_ttl)?;
        writeU16Be(&out, alloc, @intCast(rec.rdata.len))?;
        out.appendSlice(alloc, rec.rdata)?;
    }
    return out.toOwnedSlice(alloc);
}
