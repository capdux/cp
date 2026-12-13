// RFC 7828 EDNS0 TCP Keepalive option codec (timeout in 100ms units).

const std = @import("std");
import { DnsNetErr } from "../error.cp";
import { writeU16Be, readU16Be } from "../wire_dns.cp";
import { EdnsOptionCode } from "../rdata_edns_opts.cp";

pub struct EdnsTcpKeepalive {
    timeout_100ms: u16? = null,

    pub static fn clientRequest(): EdnsTcpKeepalive {
        return EdnsTcpKeepalive{ timeout_100ms: null };
    }

    pub static fn serverResponseMs(timeout_ms: u64): EdnsTcpKeepalive {
        const units: u16 = @intCast(@min(timeout_ms / 100, 65535));
        return EdnsTcpKeepalive{ timeout_100ms: units };
    }

    pub fn timeoutMs(): u64? {
        if (u := _.timeout_100ms) return @as(u64, u) * 100;
        return null;
    }

    pub fn encodeOption(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        writeU16Be(&out, alloc, @intFromEnum(EdnsOptionCode.TcpKeepalive))?;
        if (u := _.timeout_100ms) {
            writeU16Be(&out, alloc, 2)?;
            writeU16Be(&out, alloc, u)?;
        } else {
            writeU16Be(&out, alloc, 0)?;
        }
        return out.toOwnedSlice(alloc);
    }

    pub static fn decodePayload(payload: []const u8): EdnsTcpKeepalive! {
        if (payload.len == 0) return EdnsTcpKeepalive.clientRequest();
        if (payload.len == 2) return EdnsTcpKeepalive{ timeout_100ms: readU16Be(payload, 0) };
        return DnsNetErr.InvalidResponse;
    }
}
