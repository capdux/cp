// `dig`-style human-readable DNS message pretty-printer for diagnostics and debugging.

const std = @import("std");
import { DnsMessage } from "./wire_dns.cp";

pub fn formatDnsMessageSummary(alloc: std.mem.Allocator, msg: *const DnsMessage): ([]u8)! {
    let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    const hdr = std.fmt.allocPrint(
        alloc,
        ";; ->>HEADER<<- opcode: {d}, status: {s}, id: {d}\n;; flags:{s}{s}{s}{s}{s}; QUERY: {d}, ANSWER: {d}, AUTHORITY: {d}, ADDITIONAL: {d}\n",
        .{
            @intFromEnum(msg.header.op_code),
            msg.header.response_code.asStr(),
            msg.header.id,
            if (msg.header.message_type == .Response) " qr" else "",
            if (msg.header.authoritative) " aa" else "",
            if (msg.header.truncated) " tc" else "",
            if (msg.header.recursion_desired) " rd" else "",
            if (msg.header.authentic_data) " ad" else "",
            msg.queries.items.len,
            msg.answers.items.len,
            msg.name_servers.items.len,
            msg.additionals.items.len,
        },
    )?;
    defer { unsafe { alloc.free(hdr); } }
    out.appendSlice(alloc, hdr)?;

    if (msg.queries.items.len > 0) {
        out.appendSlice(alloc, "\n;; QUESTION SECTION:\n")?;
        for (q of msg.queries.items) {
            const line = std.fmt.allocPrint(alloc, ";{s}\tIN\t{s}\n", .{ q.name, q.query_type.asStr() })?;
            defer { unsafe { alloc.free(line); } }
            out.appendSlice(alloc, line)?;
        }
    }

    if (msg.answers.items.len > 0) {
        out.appendSlice(alloc, "\n;; ANSWER SECTION:\n")?;
        for (r of msg.answers.items) {
            const line = std.fmt.allocPrint(alloc, "{s}\t{d}\tIN\t{s}\t({d} bytes)\n", .{
                r.name, r.ttl, r.rr_type.asStr(), r.rdata.len,
            })?;
            defer { unsafe { alloc.free(line); } }
            out.appendSlice(alloc, line)?;
        }
    }
    return out.toOwnedSlice(alloc);
}
