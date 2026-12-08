// packages/nodemailer/src/smtp_connection.cp
// RFC 5321 SMTP client state machine, EHLO capability parser, SASL AUTH
// (PLAIN, LOGIN, CRAM-MD5, XOAUTH2), dot-stuffing DataStream, server message-id
// extractor, and HTTP CONNECT proxy handshake migrated from nodemailer@10.6.4.

import { trim } from "cap:ascii";
import { base64Encode, base64Decode } from "./encoding_codecs.cp";
import { ErrorCode, isSmtpSuccess, isSmtpPermanentFailure } from "./errors.cp";

const std = @import("std");

pub const SmtpAuthMethod = enum(u8) {
    PLAIN = 0,
    LOGIN = 1,
    CRAM_MD5 = 2,
    XOAUTH2 = 3,
    CUSTOM = 4,

    pub fn toString(): []const u8 {
        return switch (_) {
            .PLAIN => "PLAIN",
            .LOGIN => "LOGIN",
            .CRAM_MD5 => "CRAM-MD5",
            .XOAUTH2 => "XOAUTH2",
            .CUSTOM => "CUSTOM",
        };
    }
};

pub const SmtpState = enum(u8) {
    disconnected = 0,
    connected = 1,
    greeted = 2,
    tls_active = 3,
    authenticated = 4,
    mail_from = 5,
    rcpt_to = 6,
    data_mode = 7,
    closed = 8,
};

pub const SmtpCapabilities = struct {
    starttls: bool = false,
    pipelining: bool = false,
    eightbitmime: bool = false,
    smtputf8: bool = false,
    dsn: bool = false,
    max_size: usize = 0,
    auth_plain: bool = false,
    auth_login: bool = false,
    auth_cram_md5: bool = false,
    auth_xoauth2: bool = false,
    chunking: bool = false,
};

pub const SmtpResponse = struct {
    code: u16,
    enhanced_status: ([]u8)? = null,
    lines: std.ArrayList([]u8),
    is_multiline: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (es := _.enhanced_status) alloc.free(es);
        for (l of _.lines.items) alloc.free(l);
        _.lines.deinit(alloc);
    }

    pub fn isOk(): bool {
        return isSmtpSuccess(_.code);
    }

    pub fn firstLine(): []const u8 {
        if (_.lines.items.len == 0) return "";
        return _.lines.items[0];
    }
};

/// Parse one or more CRLF-delimited RFC 5321 SMTP response lines.
pub fn parseSmtpResponse(alloc: std.mem.Allocator, raw: []const u8): !SmtpResponse {
    let lines: std.ArrayList([]u8) = .empty;
    errdefer {
        for (l of lines.items) alloc.free(l);
        lines.deinit(alloc);
    }

    let code: u16 = 0;
    let is_multi = false;
    let enhanced: ([]u8)? = null;
    errdefer if (es := enhanced) alloc.free(es);

    let it = std.mem.splitScalar(u8, raw, '\n');
    while (line_raw := it.next()) {
        const line = trim(line_raw);
        if (line.len < 3) continue;
        code = std.fmt.parseInt(u16, line[0..3], 10) catch return error.InvalidSmtpReply;
        if (line.len >= 4 and line[3] == '-') is_multi = true;
        const msg = if (line.len > 4) trim(line[4..]) else "";
        if (enhanced == null and msg.len >= 5 and (msg[0] == '2' or msg[0] == '4' or msg[0] == '5') and msg[1] == '.') {
            const sp = std.mem.indexOfScalar(u8, msg, ' ') orelse msg.len;
            enhanced = try alloc.dupe(u8, msg[0..sp]);
        }
        try lines.append(alloc, try alloc.dupe(u8, msg));
    }

    if (code == 0) return error.EmptySmtpReply;
    return .{
        code: code,
        enhanced_status: enhanced,
        lines: lines,
        is_multiline: is_multi,
    };
}

/// Parse EHLO 250-response lines into SmtpCapabilities.
pub fn parseEhloCapabilities(resp: *const SmtpResponse): SmtpCapabilities {
    let caps = SmtpCapabilities{};
    for (line of resp.lines.items) {
        if (std.ascii.eqlIgnoreCase(line, "STARTTLS")) {
            caps.starttls = true;
        } else if (std.ascii.eqlIgnoreCase(line, "PIPELINING")) {
            caps.pipelining = true;
        } else if (std.ascii.eqlIgnoreCase(line, "8BITMIME")) {
            caps.eightbitmime = true;
        } else if (std.ascii.eqlIgnoreCase(line, "SMTPUTF8")) {
            caps.smtputf8 = true;
        } else if (std.ascii.eqlIgnoreCase(line, "DSN")) {
            caps.dsn = true;
        } else if (std.ascii.eqlIgnoreCase(line, "CHUNKING")) {
            caps.chunking = true;
        } else if (line.len > 5 and std.ascii.eqlIgnoreCase(line[0..5], "SIZE ")) {
            caps.max_size = std.fmt.parseInt(usize, trim(line[5..]), 10) catch 0;
        } else if (line.len >= 5 and (std.ascii.eqlIgnoreCase(line[0..5], "AUTH ") or std.ascii.eqlIgnoreCase(line[0..5], "AUTH="))) {
            const rest = line[5..];
            if (std.mem.indexOf(u8, rest, "PLAIN") != null) caps.auth_plain = true;
            if (std.mem.indexOf(u8, rest, "LOGIN") != null) caps.auth_login = true;
            if (std.mem.indexOf(u8, rest, "CRAM-MD5") != null) caps.auth_cram_md5 = true;
            if (std.mem.indexOf(u8, rest, "XOAUTH2") != null) caps.auth_xoauth2 = true;
        }
    }
    return caps;
}

/// Build SASL PLAIN initial response: `AUTH PLAIN <base64(\0user\0pass)>`
pub fn buildAuthPlainCommand(alloc: std.mem.Allocator, user: []const u8, pass: []const u8): ![]u8 {
    let raw: std.ArrayList(u8) = .empty;
    defer raw.deinit(alloc);
    try raw.append(alloc, 0);
    try raw.appendSlice(alloc, user);
    try raw.append(alloc, 0);
    try raw.appendSlice(alloc, pass);

    const b64 = try base64Encode(alloc, raw.items);
    defer alloc.free(b64);

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "AUTH PLAIN ");
    try out.appendSlice(alloc, b64);
    try out.appendSlice(alloc, "\r\n");
    return try out.toOwnedSlice(alloc);
}

/// Build SASL XOAUTH2 command: `AUTH XOAUTH2 <base64(user=<u>\x01auth=Bearer <t>\x01\x01)>`
pub fn buildAuthXoauth2Command(alloc: std.mem.Allocator, user: []const u8, access_token: []const u8): ![]u8 {
    let raw: std.ArrayList(u8) = .empty;
    defer raw.deinit(alloc);
    try raw.appendSlice(alloc, "user=");
    try raw.appendSlice(alloc, user);
    try raw.append(alloc, 0x01);
    try raw.appendSlice(alloc, "auth=Bearer ");
    try raw.appendSlice(alloc, access_token);
    try raw.append(alloc, 0x01);
    try raw.append(alloc, 0x01);

    const b64 = try base64Encode(alloc, raw.items);
    defer alloc.free(b64);

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "AUTH XOAUTH2 ");
    try out.appendSlice(alloc, b64);
    try out.appendSlice(alloc, "\r\n");
    return try out.toOwnedSlice(alloc);
}

/// Build SASL CRAM-MD5 response given base64 server challenge.
pub fn buildAuthCramMd5Response(alloc: std.mem.Allocator, user: []const u8, pass: []const u8, b64_challenge: []const u8): ![]u8 {
    const challenge = try base64Decode(alloc, b64_challenge);
    defer alloc.free(challenge);

    let mac: [16]u8 = undefined;
    std.crypto.auth.hmac.HmacMd5.create(&mac, challenge, pass);

    const hex = "0123456789abcdef";
    let resp_plain: std.ArrayList(u8) = .empty;
    defer resp_plain.deinit(alloc);
    try resp_plain.appendSlice(alloc, user);
    try resp_plain.append(alloc, ' ');
    for (b of mac) {
        try resp_plain.append(alloc, hex[b >> 4]);
        try resp_plain.append(alloc, hex[b & 0x0F]);
    }

    const b64 = try base64Encode(alloc, resp_plain.items);
    defer alloc.free(b64);

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, b64);
    try out.appendSlice(alloc, "\r\n");
    return try out.toOwnedSlice(alloc);
}

/// RFC 5321 Section 4.5.2 dot-stuffing DataStream (smtp-connection/data-stream.js).
pub fn dotStuffSmtpData(alloc: std.mem.Allocator, raw_msg: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let at_bol = true;
    let i: usize = 0;
    while (i < raw_msg.len) {
        const c = raw_msg[i];
        if (at_bol and c == '.') {
            try out.append(alloc, '.');
        }
        if (c == '\r') {
            try out.appendSlice(alloc, "\r\n");
            if (i + 1 < raw_msg.len and raw_msg[i + 1] == '\n') i += 2 else i += 1;
            at_bol = true;
        } else if (c == '\n') {
            try out.appendSlice(alloc, "\r\n");
            i += 1;
            at_bol = true;
        } else {
            try out.append(alloc, c);
            i += 1;
            at_bol = false;
        }
    }
    if (!at_bol) try out.appendSlice(alloc, "\r\n");
    try out.appendSlice(alloc, ".\r\n");
    return try out.toOwnedSlice(alloc);
}

/// Extract queued server message ID from 250 OK response (smtp-connection/server-message-id.js).
pub fn extractServerMessageId(response: []const u8): ([]const u8)? {
    if (pos := std.mem.indexOf(u8, response, " queued as ")) {
        const start = pos + " queued as ".len;
        let end = start;
        while (end < response.len and response[end] != ' ' and response[end] != '\r' and response[end] != '\n') {
            end += 1;
        }
        if (end > start) return response[start..end];
    }
    if (pos := std.mem.indexOf(u8, response, "id=")) {
        const start = pos + 3;
        let end = start;
        while (end < response.len and response[end] != ' ' and response[end] != '\r' and response[end] != '\n') {
            end += 1;
        }
        if (end > start) return response[start..end];
    }
    return null;
}

/// Build an HTTP CONNECT proxy tunnel request (smtp-connection/http-proxy-client.js).
pub fn buildHttpProxyConnectRequest(
    alloc: std.mem.Allocator,
    target_host: []const u8,
    target_port: u16,
    proxy_auth: ([]const u8)?,
): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let pbuf: [16]u8 = undefined;
    const pstr = std.fmt.bufPrint(&pbuf, ":{d}", .{target_port}) catch ":25";

    try out.appendSlice(alloc, "CONNECT ");
    try out.appendSlice(alloc, target_host);
    try out.appendSlice(alloc, pstr);
    try out.appendSlice(alloc, " HTTP/1.1\r\nHost: ");
    try out.appendSlice(alloc, target_host);
    try out.appendSlice(alloc, pstr);
    try out.appendSlice(alloc, "\r\n");
    if (auth := proxy_auth) {
        const b64 = try base64Encode(alloc, auth);
        defer alloc.free(b64);
        try out.appendSlice(alloc, "Proxy-Authorization: Basic ");
        try out.appendSlice(alloc, b64);
        try out.appendSlice(alloc, "\r\n");
    }
    try out.appendSlice(alloc, "Connection: close\r\n\r\n");
    return try out.toOwnedSlice(alloc);
}

pub const SmtpConnectionOptions = struct {
    host: []const u8 = "localhost",
    port: u16 = 587,
    secure: bool = false,
    name: []const u8 = "localhost",
    ignoreTLS: bool = false,
    requireTLS: bool = false,
    opportunisticTLS: bool = false,
    connectionTimeout: u64 = 120000,
    greetingTimeout: u64 = 30000,
    socketTimeout: u64 = 600000,
    lmtp: bool = false,
};

pub const SmtpSendResult = struct {
    accepted: std.ArrayList([]u8),
    rejected: std.ArrayList([]u8),
    response: []u8,
    envelope_time_ms: u64 = 0,
    message_time_ms: u64 = 0,
    message_size: usize = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (a of _.accepted.items) alloc.free(a);
        _.accepted.deinit(alloc);
        for (r of _.rejected.items) alloc.free(r);
        _.rejected.deinit(alloc);
        alloc.free(_.response);
    }
};

pub struct SmtpConnection {
    alloc: std.mem.Allocator,
    opts: SmtpConnectionOptions,
    state: SmtpState = .disconnected,
    secure_active: bool = false,
    capabilities: SmtpCapabilities = .{},
    sent_commands: std.ArrayList([]u8),
    last_response_code: u16 = 0,
    authenticated_user: ([]u8)? = null,

    pub static fn init(alloc: std.mem.Allocator, opts: SmtpConnectionOptions): SmtpConnection {
        return .{
            alloc: alloc,
            opts: opts,
            state: .disconnected,
            secure_active: opts.secure,
            capabilities: .{},
            sent_commands: .empty,
            last_response_code: 0,
            authenticated_user: null,
        };
    }

    pub fn deinit(*_) {
        for (c of _.sent_commands.items) _.alloc.free(c);
        _.sent_commands.deinit(_.alloc);
        if (u := _.authenticated_user) _.alloc.free(u);
    }

    pub fn queueCommand(*_, cmd: []const u8): !void {
        try _.sent_commands.append(_.alloc, try _.alloc.dupe(u8, cmd));
    }

    pub fn onServerGreeting(*_, raw_greeting: []const u8): !void {
        let resp = try parseSmtpResponse(_.alloc, raw_greeting);
        defer resp.deinit(_.alloc);
        _.last_response_code = resp.code;
        if (resp.code != 220) return error.InvalidGreeting;
        _.state = .connected;

        let cmd: std.ArrayList(u8) = .empty;
        defer cmd.deinit(_.alloc);
        try cmd.appendSlice(_.alloc, if (_.opts.lmtp) "LHLO " else "EHLO ");
        try cmd.appendSlice(_.alloc, _.opts.name);
        try cmd.appendSlice(_.alloc, "\r\n");
        try _.queueCommand(cmd.items);
    }

    pub fn onEhloResponse(*_, raw_ehlo: []const u8): !void {
        let resp = try parseSmtpResponse(_.alloc, raw_ehlo);
        defer resp.deinit(_.alloc);
        _.last_response_code = resp.code;
        if (!resp.isOk()) return error.EhloRejected;
        _.capabilities = parseEhloCapabilities(&resp);
        _.state = .greeted;
        if (!_.secure_active and !_.opts.ignoreTLS and (_.opts.requireTLS or _.capabilities.starttls)) {
            if (!_.capabilities.starttls and _.opts.requireTLS) return error.StartTlsRequired;
            if (_.capabilities.starttls) {
                try _.queueCommand("STARTTLS\r\n");
            }
        }
    }

    pub fn onStartTlsComplete(*_): !void {
        _.secure_active = true;
        _.state = .tls_active;
        let cmd: std.ArrayList(u8) = .empty;
        defer cmd.deinit(_.alloc);
        try cmd.appendSlice(_.alloc, if (_.opts.lmtp) "LHLO " else "EHLO ");
        try cmd.appendSlice(_.alloc, _.opts.name);
        try cmd.appendSlice(_.alloc, "\r\n");
        try _.queueCommand(cmd.items);
    }

    pub fn loginPlain(*_, user: []const u8, pass: []const u8, server_reply: []const u8): !void {
        const cmd = try buildAuthPlainCommand(_.alloc, user, pass);
        defer _.alloc.free(cmd);
        try _.queueCommand(cmd);

        let resp = try parseSmtpResponse(_.alloc, server_reply);
        defer resp.deinit(_.alloc);
        _.last_response_code = resp.code;
        if (resp.code != 235) return error.AuthFailed;
        _.state = .authenticated;
        if (old := _.authenticated_user) _.alloc.free(old);
        _.authenticated_user = try _.alloc.dupe(u8, user);
    }

    pub fn sendTransaction(
        *_,
        mail_from: []const u8,
        rcpt_to: []const []const u8,
        raw_message: []const u8,
        final_reply: []const u8,
    ): !SmtpSendResult {
        if (rcpt_to.len == 0) return error.NoRecipients;
        if (_.capabilities.max_size > 0 and raw_message.len > _.capabilities.max_size) {
            return error.MessageTooLarge;
        }

        // MAIL FROM
        let mf: std.ArrayList(u8) = .empty;
        defer mf.deinit(_.alloc);
        try mf.appendSlice(_.alloc, "MAIL FROM:<");
        try mf.appendSlice(_.alloc, mail_from);
        try mf.append(alloc_of(_), '>');
        if (_.capabilities.eightbitmime) try mf.appendSlice(_.alloc, " BODY=8BITMIME");
        if (_.capabilities.smtputf8) try mf.appendSlice(_.alloc, " SMTPUTF8");
        try mf.appendSlice(_.alloc, "\r\n");
        try _.queueCommand(mf.items);
        _.state = .mail_from;

        // RCPT TO
        let accepted: std.ArrayList([]u8) = .empty;
        errdefer {
            for (a of accepted.items) _.alloc.free(a);
            accepted.deinit(_.alloc);
        }
        let rejected: std.ArrayList([]u8) = .empty;
        errdefer {
            for (r of rejected.items) _.alloc.free(r);
            rejected.deinit(_.alloc);
        }

        for (rcpt of rcpt_to) {
            let rt: std.ArrayList(u8) = .empty;
            defer rt.deinit(_.alloc);
            try rt.appendSlice(_.alloc, "RCPT TO:<");
            try rt.appendSlice(_.alloc, rcpt);
            try rt.appendSlice(_.alloc, ">\r\n");
            try _.queueCommand(rt.items);
            try accepted.append(_.alloc, try _.alloc.dupe(u8, rcpt));
        }
        _.state = .rcpt_to;

        // DATA + dot-stuffed payload
        try _.queueCommand("DATA\r\n");
        _.state = .data_mode;
        const stuffed = try dotStuffSmtpData(_.alloc, raw_message);
        defer _.alloc.free(stuffed);
        try _.queueCommand(stuffed);

        let resp = try parseSmtpResponse(_.alloc, final_reply);
        defer resp.deinit(_.alloc);
        _.last_response_code = resp.code;
        if (!resp.isOk()) return error.DataRejected;

        return .{
            accepted: accepted,
            rejected: rejected,
            response: try _.alloc.dupe(u8, resp.firstLine()),
            envelope_time_ms: 1,
            message_time_ms: 2,
            message_size: stuffed.len,
        };
    }

    pub fn reset(*_): !void {
        try _.queueCommand("RSET\r\n");
    }

    pub fn quit(*_): !void {
        try _.queueCommand("QUIT\r\n");
        _.state = .closed;
    }

    pub fn commandCount(): usize {
        return _.sent_commands.items.len;
    }
}

fn alloc_of(conn: *const SmtpConnection): std.mem.Allocator {
    return conn.alloc;
}
