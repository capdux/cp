// NATS Wire Protocol Encoder & Incremental Parser (INFO, CONNECT, PUB, HPUB, SUB, UNSUB, MSG, HMSG, PING, PONG, +OK, -ERR)
// Ported from crates.io/async-nats@0.53.0 src/{connection,connector,options,message}.rs
const std = @import("std");
import { NatsErr, StatusCode } from "./errors.cp";
import { HeaderMap } from "./header.cp";

pub struct ServerInfo {
    pub server_id: []u8 = &.{},
    pub server_name: []u8 = &.{},
    pub version: []u8 = &.{},
    pub proto: i32 = 1,
    pub host: []u8 = &.{},
    pub port: u16 = 4222,
    pub headers: bool = true,
    pub max_payload: usize = 1048576,
    pub jetstream: bool = true,
    pub tls_required: bool = false,
    pub auth_required: bool = false,
}

pub struct ConnectInfo {
    pub verbose: bool = false;
    pub pedantic: bool = false;
    pub tls_required: bool = false;
    pub lang: string = "cp";
    pub version: string = "0.53.0";
    pub protocol: u8 = 1;
    pub echo: bool = true;
    pub headers: bool = true;
    pub no_responders: bool = true;
    pub name: string? = null;
    pub auth_token: string? = null;
    pub user: string? = null;
    pub pass: string? = null;

    pub fn encodeConnectOp(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.appendSlice(alloc, "CONNECT {\"verbose\":")?;
        out.appendSlice(alloc, if (_.verbose) "true" else "false")?;
        out.appendSlice(alloc, ",\"pedantic\":")?;
        out.appendSlice(alloc, if (_.pedantic) "true" else "false")?;
        out.appendSlice(alloc, ",\"tls_required\":")?;
        out.appendSlice(alloc, if (_.tls_required) "true" else "false")?;
        out.appendSlice(alloc, ",\"lang\":\"")?;
        out.appendSlice(alloc, _.lang)?;
        out.appendSlice(alloc, "\",\"version\":\"")?;
        out.appendSlice(alloc, _.version)?;
        out.appendSlice(alloc, "\",\"protocol\":1,\"echo\":")?;
        out.appendSlice(alloc, if (_.echo) "true" else "false")?;
        out.appendSlice(alloc, ",\"headers\":")?;
        out.appendSlice(alloc, if (_.headers) "true" else "false")?;
        out.appendSlice(alloc, ",\"no_responders\":")?;
        out.appendSlice(alloc, if (_.no_responders) "true" else "false")?;
        if (nm := _.name) {
            out.appendSlice(alloc, ",\"name\":\"")?;
            out.appendSlice(alloc, nm)?;
            out.append(alloc, '"')?;
        }
        if (tk := _.auth_token) {
            out.appendSlice(alloc, ",\"auth_token\":\"")?;
            out.appendSlice(alloc, tk)?;
            out.append(alloc, '"')?;
        }
        if (u := _.user) {
            out.appendSlice(alloc, ",\"user\":\"")?;
            out.appendSlice(alloc, u)?;
            out.append(alloc, '"')?;
        }
        if (p := _.pass) {
            out.appendSlice(alloc, ",\"pass\":\"")?;
            out.appendSlice(alloc, p)?;
            out.append(alloc, '"')?;
        }
        out.appendSlice(alloc, "}\r\n")?;
        return out.toOwnedSlice(alloc);
    }
}

// Encode client wire operations
pub fn encodePub(alloc: std.mem.Allocator, subject: string, reply: string?, payload: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "PUB ")?;
    out.appendSlice(alloc, subject)?;
    if (r := reply) {
        out.append(alloc, ' ')?;
        out.appendSlice(alloc, r)?;
    }
    let lbuf: [32]u8 = [0; 32];
    const ls = std.fmt.bufPrint(&lbuf, " {d}\r\n", .{payload.len}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, ls)?;
    out.appendSlice(alloc, payload)?;
    out.appendSlice(alloc, "\r\n")?;
    return out.toOwnedSlice(alloc);
}

pub fn encodeHPub(
    alloc: std.mem.Allocator,
    subject: string,
    reply: string?,
    headers: *const HeaderMap,
    payload: []const u8,
): ![]u8 {
    const hdr_bytes = headers.encode(alloc)?;
    defer alloc.free(hdr_bytes);
    const total_len = hdr_bytes.len + payload.len;
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "HPUB ")?;
    out.appendSlice(alloc, subject)?;
    if (r := reply) {
        out.append(alloc, ' ')?;
        out.appendSlice(alloc, r)?;
    }
    let lbuf: [48]u8 = [0; 48];
    const ls = std.fmt.bufPrint(&lbuf, " {d} {d}\r\n", .{ hdr_bytes.len, total_len }) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, ls)?;
    out.appendSlice(alloc, hdr_bytes)?;
    out.appendSlice(alloc, payload)?;
    out.appendSlice(alloc, "\r\n")?;
    return out.toOwnedSlice(alloc);
}

pub fn encodeSub(alloc: std.mem.Allocator, subject: string, queue_group: string?, sid: u64): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "SUB ")?;
    out.appendSlice(alloc, subject)?;
    if (q := queue_group) {
        out.append(alloc, ' ')?;
        out.appendSlice(alloc, q)?;
    }
    let sbuf: [32]u8 = [0; 32];
    const ss = std.fmt.bufPrint(&sbuf, " {d}\r\n", .{sid}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, ss)?;
    return out.toOwnedSlice(alloc);
}

pub fn encodeUnsub(alloc: std.mem.Allocator, sid: u64, max_msgs: u64?): ![]u8 {
    let buf: [64]u8 = [0; 64];
    const s = if (m := max_msgs)
        std.fmt.bufPrint(&buf, "UNSUB {d} {d}\r\n", .{ sid, m }) catch return NatsErr.OutOfMemory
    else
        std.fmt.bufPrint(&buf, "UNSUB {d}\r\n", .{sid}) catch return NatsErr.OutOfMemory;
    return alloc.dupe(u8, s);
}

pub const PING_OP: string = "PING\r\n";
pub const PONG_OP: string = "PONG\r\n";

pub enum ServerOpKind {
    Info,
    Msg,
    HMsg,
    Ping,
    Pong,
    Ok,
    Err,
}

pub struct ParsedServerOp {
    pub kind: ServerOpKind;
    pub consumed: usize = 0;
    pub subject: []const u8 = &.{},
    pub sid: u64 = 0;
    pub reply: ([]const u8)? = null;
    pub headers_raw: []const u8 = &.{},
    pub payload: []const u8 = &.{},
    pub text: []const u8 = &.{},
}

// Parse one complete NATS server wire frame from `buf` (returns null if incomplete)
pub fn parseServerOp(buf: []const u8): !ParsedServerOp? {
    const crlf = std.mem.indexOf(u8, buf, "\r\n") orelse return null;
    const line = buf[0..crlf];
    const after_line = crlf + 2;

    if (std.mem.eql(u8, line, "PING")) {
        return ParsedServerOp{ kind: .Ping, consumed: after_line };
    }
    if (std.mem.eql(u8, line, "PONG")) {
        return ParsedServerOp{ kind: .Pong, consumed: after_line };
    }
    if (std.mem.eql(u8, line, "+OK")) {
        return ParsedServerOp{ kind: .Ok, consumed: after_line };
    }
    if (std.mem.startsWith(u8, line, "-ERR")) {
        const msg = std.mem.trim(u8, line[4..], " '");
        return ParsedServerOp{ kind: .Err, consumed: after_line, text: msg };
    }
    if (std.mem.startsWith(u8, line, "INFO ")) {
        return ParsedServerOp{ kind: .Info, consumed: after_line, text: line[5..] };
    }
    if (std.mem.startsWith(u8, line, "MSG ")) {
        let parts: [4][]const u8 = [ "", "", "", "" ];
        let count: usize = 0;
        let it = std.mem.tokenizeScalar(u8, line[4..], ' ');
        while (tok := it.next()) {
            if (count >= 4) { return NatsErr.InvalidProtocol; }
            parts[count] = tok;
            count += 1;
        }
        if (count != 3 && count != 4) { return NatsErr.InvalidProtocol; }
        const sid = std.fmt.parseInt(u64, parts[1], 10) catch return NatsErr.InvalidProtocol;
        const reply: ([]const u8)? = if (count == 4) parts[2] else null;
        const size_str = if (count == 4) parts[3] else parts[2];
        const pay_len = std.fmt.parseInt(usize, size_str, 10) catch return NatsErr.InvalidProtocol;
        if (after_line + pay_len + 2 > buf.len) { return null; }
        return ParsedServerOp{
            kind: .Msg,
            consumed: after_line + pay_len + 2,
            subject: parts[0],
            sid: sid,
            reply: reply,
            payload: buf[after_line..(after_line + pay_len)],
        };
    }
    if (std.mem.startsWith(u8, line, "HMSG ")) {
        let parts: [5][]const u8 = [ "", "", "", "", "" ];
        let count: usize = 0;
        let it = std.mem.tokenizeScalar(u8, line[5..], ' ');
        while (tok := it.next()) {
            if (count >= 5) { return NatsErr.InvalidProtocol; }
            parts[count] = tok;
            count += 1;
        }
        if (count != 4 && count != 5) { return NatsErr.InvalidProtocol; }
        const sid = std.fmt.parseInt(u64, parts[1], 10) catch return NatsErr.InvalidProtocol;
        const reply: ([]const u8)? = if (count == 5) parts[2] else null;
        const hdr_len_s = if (count == 5) parts[3] else parts[2];
        const tot_len_s = if (count == 5) parts[4] else parts[3];
        const hdr_len = std.fmt.parseInt(usize, hdr_len_s, 10) catch return NatsErr.InvalidProtocol;
        const tot_len = std.fmt.parseInt(usize, tot_len_s, 10) catch return NatsErr.InvalidProtocol;
        if (hdr_len > tot_len) { return NatsErr.InvalidProtocol; }
        if (after_line + tot_len + 2 > buf.len) { return null; }
        return ParsedServerOp{
            kind: .HMsg,
            consumed: after_line + tot_len + 2,
            subject: parts[0],
            sid: sid,
            reply: reply,
            headers_raw: buf[after_line..(after_line + hdr_len)],
            payload: buf[(after_line + hdr_len)..(after_line + tot_len)],
        };
    }
    return NatsErr.InvalidProtocol;
}

// ServerAddr URL parser (nats://, tls://, ws://, wss://, default port 4222)
pub struct ServerAddr {
    pub scheme: []u8;
    pub host: []u8;
    pub port: u16;
    pub username: ([]u8)? = null;
    pub password: ([]u8)? = null;

    pub static fn parse(alloc: std.mem.Allocator, input: string): !ServerAddr {
        let scheme: string = "nats";
        let rest = input;
        if (idx := std.mem.indexOf(u8, rest, "://")) {
            scheme = rest[0..idx];
            rest = rest[(idx + 3)..];
        }
        let user: ([]u8)? = null;
        let pass: ([]u8)? = null;
        if (at := std.mem.indexOfScalar(u8, rest, '@')) {
            const auth = rest[0..at];
            rest = rest[(at + 1)..];
            if (col := std.mem.indexOfScalar(u8, auth, ':')) {
                user = alloc.dupe(u8, auth[0..col])?;
                pass = alloc.dupe(u8, auth[(col + 1)..])?;
            } else {
                user = alloc.dupe(u8, auth)?;
            }
        }
        let host: string = rest;
        let port: u16 = 4222;
        if (col := std.mem.lastIndexOfScalar(u8, rest, ':')) {
            host = rest[0..col];
            port = std.fmt.parseInt(u16, rest[(col + 1)..], 10) catch return NatsErr.InvalidServerAddr;
        }
        if (host.len == 0) { return NatsErr.InvalidServerAddr; }
        return ServerAddr{
            scheme: alloc.dupe(u8, scheme)?,
            host: alloc.dupe(u8, host)?,
            port: port,
            username: user,
            password: pass,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.scheme);
        alloc.free(_.host);
        if (u := _.username) { alloc.free(u); }
        if (p := _.password) { alloc.free(p); }
    }

    pub fn isTls(): bool {
        return std.mem.eql(u8, _.scheme, "tls") || std.mem.eql(u8, _.scheme, "wss");
    }
}
