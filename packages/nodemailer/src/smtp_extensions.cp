// packages/nodemailer/src/smtp_extensions.cp
// Extended RFC 5321 / ESMTP protocol features migrated from nodemailer@10.6.4:
// AUTH LOGIN, AUTH NTLM, DSN (RFC 3461), BDAT CHUNKING (RFC 3030),
// PIPELINING (RFC 2920), LMTP (RFC 2033), XCLIENT, PROXY v1, and SMTP transcript.

import { trim } from "cap:ascii";
import { base64Encode, base64Decode } from "./encoding_codecs.cp";
import { SmtpResponse, parseSmtpResponse } from "./smtp_connection.cp";

const std = @import("std");

// --- AUTH LOGIN 2-step state machine ---

pub const AuthLoginStep = enum(u8) {
    init = 0,
    await_user_prompt = 1,
    await_pass_prompt = 2,
    await_final = 3,
    done = 4,
    failed = 5,
};

pub struct AuthLoginMachine {
    alloc: std.mem.Allocator,
    user: []u8,
    pass: []u8,
    step: AuthLoginStep = .init,

    pub static fn init(alloc: std.mem.Allocator, user: []const u8, pass: []const u8): !AuthLoginMachine {
        const u = try alloc.dupe(u8, user);
        errdefer alloc.free(u);
        const p = try alloc.dupe(u8, pass);
        return .{ alloc: alloc, user: u, pass: p, step: .init };
    }

    pub fn deinit(*_) {
        _.alloc.free(_.user);
        _.alloc.free(_.pass);
    }

    pub fn start(*_): ![]u8 {
        _.step = .await_user_prompt;
        return try _.alloc.dupe(u8, "AUTH LOGIN\r\n");
    }

    pub fn onServerReply(*_, raw_reply: []const u8): !([]u8)? {
        let resp = try parseSmtpResponse(_.alloc, raw_reply);
        defer resp.deinit(_.alloc);

        switch (_.step) {
            .await_user_prompt => {
                if (resp.code != 334) {
                    _.step = .failed;
                    return error.AuthLoginFailed;
                }
                _.step = .await_pass_prompt;
                return try encodeLineBase64(_.alloc, _.user);
            },
            .await_pass_prompt => {
                if (resp.code != 334) {
                    _.step = .failed;
                    return error.AuthLoginFailed;
                }
                _.step = .await_final;
                return try encodeLineBase64(_.alloc, _.pass);
            },
            .await_final => {
                if (resp.code != 235) {
                    _.step = .failed;
                    return error.AuthLoginFailed;
                }
                _.step = .done;
                return null;
            },
            else => return error.InvalidAuthState,
        }
    }
}

fn encodeLineBase64(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    const b64 = try base64Encode(alloc, raw);
    defer alloc.free(b64);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, b64);
    try out.appendSlice(alloc, "\r\n");
    return try out.toOwnedSlice(alloc);
}

// --- RFC 3461 DSN (Delivery Status Notifications) ---

pub const DsnNotifyFlags = struct {
    never: bool = false,
    success: bool = false,
    failure: bool = false,
    delay: bool = false,

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        if (_.never) return try alloc.dupe(u8, "NEVER");
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        if (_.success) {
            try out.appendSlice(alloc, "SUCCESS");
        }
        if (_.failure) {
            if (out.items.len > 0) try out.append(alloc, ',');
            try out.appendSlice(alloc, "FAILURE");
        }
        if (_.delay) {
            if (out.items.len > 0) try out.append(alloc, ',');
            try out.appendSlice(alloc, "DELAY");
        }
        return try out.toOwnedSlice(alloc);
    }
};

/// Encode xtext per RFC 3461 Section 4 (used in ENVID and ORCPT).
pub fn encodeXtext(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    for (b of input) {
        if (b >= 33 and b <= 126 and b != '+' and b != '=') {
            try out.append(alloc, b);
        } else {
            try out.append(alloc, '+');
            try out.append(alloc, hex[b >> 4]);
            try out.append(alloc, hex[b & 0x0F]);
        }
    }
    return try out.toOwnedSlice(alloc);
}

pub fn buildRcptToWithDsn(
    alloc: std.mem.Allocator,
    recipient: []const u8,
    notify: DsnNotifyFlags?,
    orcpt: ([]const u8)?,
): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "RCPT TO:<");
    try out.appendSlice(alloc, recipient);
    try out.append(alloc, '>');

    if (nf := notify) {
        const nstr = try nf.format(alloc);
        defer alloc.free(nstr);
        if (nstr.len > 0) {
            try out.appendSlice(alloc, " NOTIFY=");
            try out.appendSlice(alloc, nstr);
        }
    }
    if (orig := orcpt) {
        const x = try encodeXtext(alloc, orig);
        defer alloc.free(x);
        try out.appendSlice(alloc, " ORCPT=rfc822;");
        try out.appendSlice(alloc, x);
    }
    try out.appendSlice(alloc, "\r\n");
    return try out.toOwnedSlice(alloc);
}

// --- RFC 3030 CHUNKING (BDAT) ---

pub fn buildBdatCommand(alloc: std.mem.Allocator, chunk: []const u8, is_last: bool): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let hdr_buf: [48]u8 = undefined;
    const hdr = if (is_last)
        std.fmt.bufPrint(&hdr_buf, "BDAT {d} LAST\r\n", .{chunk.len}) catch "BDAT 0 LAST\r\n"
    else
        std.fmt.bufPrint(&hdr_buf, "BDAT {d}\r\n", .{chunk.len}) catch "BDAT 0\r\n";
    try out.appendSlice(alloc, hdr);
    try out.appendSlice(alloc, chunk);
    return try out.toOwnedSlice(alloc);
}

// --- RFC 2920 PIPELINING batch builder ---

pub fn buildPipelinedTransaction(
    alloc: std.mem.Allocator,
    mail_from: []const u8,
    recipients: []const []const u8,
    size_bytes: usize?,
): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "MAIL FROM:<");
    try out.appendSlice(alloc, mail_from);
    try out.append(alloc, '>');
    if (sz := size_bytes) {
        let sbuf: [32]u8 = undefined;
        const sstr = std.fmt.bufPrint(&sbuf, " SIZE={d}", .{sz}) catch "";
        try out.appendSlice(alloc, sstr);
    }
    try out.appendSlice(alloc, "\r\n");
    for (r of recipients) {
        try out.appendSlice(alloc, "RCPT TO:<");
        try out.appendSlice(alloc, r);
        try out.appendSlice(alloc, ">\r\n");
    }
    try out.appendSlice(alloc, "DATA\r\n");
    return try out.toOwnedSlice(alloc);
}

// --- HAProxy PROXY Protocol v1 header ---

pub fn buildProxyV1Header(
    alloc: std.mem.Allocator,
    is_ipv6: bool,
    src_ip: []const u8,
    dst_ip: []const u8,
    src_port: u16,
    dst_port: u16,
): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, if (is_ipv6) "PROXY TCP6 " else "PROXY TCP4 ");
    try out.appendSlice(alloc, src_ip);
    try out.append(alloc, ' ');
    try out.appendSlice(alloc, dst_ip);
    let pbuf: [32]u8 = undefined;
    const ports = std.fmt.bufPrint(&pbuf, " {d} {d}\r\n", .{ src_port, dst_port }) catch " 0 0\r\n";
    try out.appendSlice(alloc, ports);
    return try out.toOwnedSlice(alloc);
}

// --- Postfix XCLIENT command ---

pub const XClientParams = struct {
    name: ([]const u8)? = null,
    addr: ([]const u8)? = null,
    port: u16? = null,
    proto: ([]const u8)? = null,
    helo: ([]const u8)? = null,
    login: ([]const u8)? = null,
};

pub fn buildXClientCommand(alloc: std.mem.Allocator, params: XClientParams): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "XCLIENT");
    if (v := params.name) {
        try out.appendSlice(alloc, " NAME=");
        try out.appendSlice(alloc, v);
    }
    if (v := params.addr) {
        try out.appendSlice(alloc, " ADDR=");
        try out.appendSlice(alloc, v);
    }
    if (p := params.port) {
        let pbuf: [24]u8 = undefined;
        const ps = std.fmt.bufPrint(&pbuf, " PORT={d}", .{p}) catch "";
        try out.appendSlice(alloc, ps);
    }
    if (v := params.proto) {
        try out.appendSlice(alloc, " PROTO=");
        try out.appendSlice(alloc, v);
    }
    if (v := params.helo) {
        try out.appendSlice(alloc, " HELO=");
        try out.appendSlice(alloc, v);
    }
    if (v := params.login) {
        try out.appendSlice(alloc, " LOGIN=");
        try out.appendSlice(alloc, v);
    }
    try out.appendSlice(alloc, "\r\n");
    return try out.toOwnedSlice(alloc);
}

// --- NTLM Type 1 Negotiate message builder ---

pub fn buildNtlmType1Base64(alloc: std.mem.Allocator, domain: []const u8, workstation: []const u8): ![]u8 {
    const flags: u32 = 0x00000001 | 0x00000002 | 0x00000200 | 0x00008000;
    const dom_off: u32 = 32;
    const ws_off: u32 = dom_off + u32(domain.len);
    const total = 32 + domain.len + workstation.len;

    let buf = try alloc.alloc(u8, total);
    defer alloc.free(buf);
    @memset(buf, 0);
    @memcpy(buf[0..8], "NTLMSSP\x00");
    std.mem.writeInt(u32, buf[8..12], 1, .little);
    std.mem.writeInt(u32, buf[12..16], flags, .little);
    std.mem.writeInt(u16, buf[16..18], @intCast(domain.len), .little);
    std.mem.writeInt(u16, buf[18..20], @intCast(domain.len), .little);
    std.mem.writeInt(u32, buf[20..24], dom_off, .little);
    std.mem.writeInt(u16, buf[24..26], @intCast(workstation.len), .little);
    std.mem.writeInt(u16, buf[26..28], @intCast(workstation.len), .little);
    std.mem.writeInt(u32, buf[28..32], ws_off, .little);
    if (domain.len > 0) @memcpy(buf[32 .. 32 + domain.len], domain);
    if (workstation.len > 0) @memcpy(buf[32 + domain.len .. total], workstation);

    return try base64Encode(alloc, buf);
}

// --- LMTP per-recipient status tracker (RFC 2033) ---

pub const LmtpRecipientStatus = struct {
    recipient: []u8,
    code: u16,
    message: []u8,
    accepted: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.recipient);
        alloc.free(_.message);
    }
};

pub struct LmtpStatusTracker {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(LmtpRecipientStatus),

    pub static fn init(alloc: std.mem.Allocator): LmtpStatusTracker {
        return .{ alloc: alloc, entries: .empty };
    }

    pub fn deinit(*_) {
        for (*e of _.entries.items) e.deinit(_.alloc);
        _.entries.deinit(_.alloc);
    }

    pub fn recordReply(*_, recipient: []const u8, raw_reply: []const u8): !void {
        let resp = try parseSmtpResponse(_.alloc, raw_reply);
        defer resp.deinit(_.alloc);
        try _.entries.append(_.alloc, .{
            recipient: try _.alloc.dupe(u8, recipient),
            code: resp.code,
            message: try _.alloc.dupe(u8, resp.firstLine()),
            accepted: resp.isOk(),
        });
    }

    pub fn acceptedCount(): usize {
        let n: usize = 0;
        for (e of _.entries.items) {
            if (e.accepted) n += 1;
        }
        return n;
    }

    pub fn rejectedCount(): usize {
        let n: usize = 0;
        for (e of _.entries.items) {
            if (!e.accepted) n += 1;
        }
        return n;
    }
}

// --- SMTP wire transcript recorder ---

pub const TranscriptDirection = enum(u8) {
    client = 0,
    server = 1,
};

pub const TranscriptEntry = struct {
    dir: TranscriptDirection,
    timestamp_ms: i64,
    line: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.line);
    }
};

pub struct SmtpTranscript {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(TranscriptEntry),

    pub static fn init(alloc: std.mem.Allocator): SmtpTranscript {
        return .{ alloc: alloc, entries: .empty };
    }

    pub fn deinit(*_) {
        for (*e of _.entries.items) e.deinit(_.alloc);
        _.entries.deinit(_.alloc);
    }

    pub fn record(*_, dir: TranscriptDirection, line: []const u8, ts_ms: i64): !void {
        try _.entries.append(_.alloc, .{
            dir: dir,
            timestamp_ms: ts_ms,
            line: try _.alloc.dupe(u8, trim(line)),
        });
    }

    pub fn formatText(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        for (e of _.entries.items) {
            try out.appendSlice(alloc, if (e.dir == .client) "C: " else "S: ");
            try out.appendSlice(alloc, e.line);
            try out.append(alloc, '\n');
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}
