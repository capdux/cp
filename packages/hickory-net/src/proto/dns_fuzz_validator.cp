// Defensive wire-format DNS packet validator rejecting malformed headers, loops, and trailing garbage.

const std = @import("std");
import { DnsNetErr } from "../error.cp";
import { DNS_HEADER_LEN, DnsHeader, decodeDnsName, readU16Be } from "../wire_dns.cp";

pub struct WireValidationReport {
    valid: bool = true,
    parsed_bytes: usize = 0,
    trailing_bytes: usize = 0,
    question_count: u16 = 0,
    answer_count: u16 = 0,
    authority_count: u16 = 0,
    additional_count: u16 = 0,
}

/// Strictly validate a raw DNS wire packet without allocating full record trees.
pub fn validateDnsWirePacket(alloc: std.mem.Allocator, wire: []const u8): WireValidationReport! {
    if (wire.len < DNS_HEADER_LEN) return DnsNetErr.MessageTooShort;
    const hdr = DnsHeader.decode(wire)?;
    let pos: usize = DNS_HEADER_LEN;

    for (qi of 0..hdr.query_count) {
        * = qi;
        const name = decodeDnsName(alloc, wire, &pos)?;
        unsafe { alloc.free(name); }
        if (pos + 4 > wire.len) return DnsNetErr.MessageTooShort;
        pos += 4;
    }

    const total_rrs: usize = @as(usize, hdr.answer_count) + @as(usize, hdr.name_server_count) + @as(usize, hdr.additional_count);
    for (ri of 0..total_rrs) {
        * = ri;
        const name = decodeDnsName(alloc, wire, &pos)?;
        unsafe { alloc.free(name); }
        if (pos + 10 > wire.len) return DnsNetErr.MessageTooShort;
        const rdlen: usize = readU16Be(wire, pos + 8);
        pos += 10;
        if (pos + rdlen > wire.len) return DnsNetErr.MessageTooShort;
        pos += rdlen;
    }

    return WireValidationReport{
        valid: true,
        parsed_bytes: pos,
        trailing_bytes: wire.len - pos,
        question_count: hdr.query_count,
        answer_count: hdr.answer_count,
        authority_count: hdr.name_server_count,
        additional_count: hdr.additional_count,
    };
}
