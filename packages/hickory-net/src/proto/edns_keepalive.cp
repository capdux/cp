// RFC 7828 EDNS0 TCP Keepalive option codec (timeout in 100ms units).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { DnsNetErr } from "../error.cp";
import { readU16Be } from "../wire_dns.cp";
import { EdnsOptionCode } from "../rdata_edns_opts.cp";

fn appendU16BeBytes(buf: *OwnedBytes, v: u16): !void {
    buf.appendByte(@truncate(v >> 8))?;
    buf.appendByte(@truncate(v & 0xff))?;
}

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
        let out = OwnedBytes.init(alloc);
        appendU16BeBytes(&out, @intFromEnum(EdnsOptionCode.TcpKeepalive))?;
        if (u := _.timeout_100ms) {
            appendU16BeBytes(&out, 2)?;
            appendU16BeBytes(&out, u)?;
        } else {
            appendU16BeBytes(&out, 0)?;
        }
        return out.toOwnedSlice();
    }

    pub static fn decodePayload(payload: []const u8): EdnsTcpKeepalive! {
        if (payload.len == 0) return EdnsTcpKeepalive.clientRequest();
        if (payload.len == 2) return EdnsTcpKeepalive{ timeout_100ms: readU16Be(payload, 0) };
        return DnsNetErr.InvalidResponse;
    }
}
