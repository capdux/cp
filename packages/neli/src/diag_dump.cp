// Wire diagnostic utilities: hex formatting, MAC/IP formatting, Nlmsghdr summary, and attribute validation.
const std = @import("std");
import { NLMSG_HDRLEN, NLA_HDRLEN, Nlmsg, nlaAlign, nlmsgAlign } from "./consts_nl.cp";
import { Nlmsghdr } from "./nl.cp";
import { ByteReader, NeliErr } from "./types.cp";

/// Format a 6-byte MAC address as `"aa:bb:cc:dd:ee:ff"`.
pub fn formatMacAlloc(allocator: std.mem.Allocator, mac: [6]u8): ([]u8)! {
    return std.fmt.allocPrint(
        allocator,
        "{x:0>2}:{x:0>2}:{x:0>2}:{x:0>2}:{x:0>2}:{x:0>2}",
        .{ mac[0], mac[1], mac[2], mac[3], mac[4], mac[5] },
    );
}

/// Parse a `"aa:bb:cc:dd:ee:ff"` MAC address string into 6 bytes.
pub fn parseMac(text: []const u8): [6]u8! {
    if (text.len != 17) return NeliErr.InvalidPayload;
    let out: [6]u8 = [0, 0, 0, 0, 0, 0];
    let i: usize = 0;
    while (i < 6) {
        if (i > 0 && text[i * 3 - 1] != ':') return NeliErr.InvalidPayload;
        const part = text[i * 3..i * 3 + 2];
        out[i] = std.fmt.parseInt(u8, part, 16) catch return NeliErr.InvalidPayload;
        i += 1;
    }
    return out;
}

/// Format a 4-byte IPv4 address as dotted decimal.
pub fn formatIpv4BytesAlloc(allocator: std.mem.Allocator, ip: [4]u8): ([]u8)! {
    return std.fmt.allocPrint(allocator, "{d}.{d}.{d}.{d}", .{ ip[0], ip[1], ip[2], ip[3] });
}

/// Format raw wire bytes as space-separated lowercase hex octets.
pub fn hexDumpAlloc(allocator: std.mem.Allocator, bytes: []const u8): ([]u8)! {
    if (bytes.len == 0) {
        return unsafe { allocator.dupe(u8, "") };
    }
    let out = try unsafe { allocator.alloc(u8, bytes.len * 3 - 1) };
    const alphabet = "0123456789abcdef";
    let i: usize = 0;
    while (i < bytes.len) {
        const base = i * 3;
        out[base] = alphabet[(bytes[i] >> 4) & 0xF];
        out[base + 1] = alphabet[bytes[i] & 0xF];
        if (i + 1 < bytes.len) {
            out[base + 2] = ' ';
        }
        i += 1;
    }
    return out;
}

/// Wire framing integrity report produced by `validateNetlinkDatagram`.
pub struct WireValidationReport {
    message_count: usize = 0;
    total_bytes_consumed: usize = 0;
    has_trailing_bytes: bool = false;
    is_valid: bool = true;
}

/// Validate that a raw Netlink datagram contains properly framed, 4-byte aligned `nlmsghdr` records.
pub fn validateNetlinkDatagram(datagram: []const u8): WireValidationReport {
    let report: WireValidationReport = .{};
    let pos: usize = 0;

    while (pos < datagram.len) {
        if (datagram.len - pos < NLMSG_HDRLEN) {
            report.has_trailing_bytes = true;
            report.is_valid = false;
            break;
        }
        const nl_len = std.mem.readInt(u32, datagram[pos..][0..4], .little);
        if (nl_len < NLMSG_HDRLEN) {
            report.is_valid = false;
            break;
        }
        const aligned = nlmsgAlign(@as(usize, nl_len));
        if (pos + @as(usize, nl_len) > datagram.len) {
            report.is_valid = false;
            break;
        }
        report.message_count += 1;
        pos = @min(pos + aligned, datagram.len);
        report.total_bytes_consumed = pos;
    }
    return report;
}

/// Validate a raw NLA/RTA attribute stream for structural framing integrity.
pub fn validateAttrStream(bytes: []const u8): usize! {
    let count: usize = 0;
    let pos: usize = 0;
    while (pos < bytes.len) {
        if (bytes.len - pos < NLA_HDRLEN) {
            return NeliErr.UnexpectedEof;
        }
        const nla_len = std.mem.readInt(u16, bytes[pos..pos + 2], .little);
        if (nla_len < NLA_HDRLEN || pos + @as(usize, nla_len) > bytes.len) {
            return NeliErr.InvalidAttribute;
        }
        count += 1;
        pos = @min(pos + nlaAlign(@as(usize, nla_len)), bytes.len);
    }
    return count;
}

/// Format a human-readable single-line summary of an `Nlmsghdr`.
pub fn formatNlmsghdrSummaryAlloc(allocator: std.mem.Allocator, msg: *const Nlmsghdr): ([]u8)! {
    const type_label: []const u8 = switch (msg.nl_type) {
        Nlmsg.NOOP => "NOOP",
        Nlmsg.ERROR => "ERROR",
        Nlmsg.DONE => "DONE",
        Nlmsg.OVERRUN => "OVERRUN",
        else => "PAYLOAD",
    };
    return std.fmt.allocPrint(
        allocator,
        "Nlmsghdr(len={d}, type={d}[{s}], flags=0x{x:0>4}, seq={d}, pid={d})",
        .{ msg.nl_len, msg.nl_type, type_label, msg.nl_flags.rawBits(), msg.nl_seq, msg.nl_pid },
    );
}
