// packages/nodemailer/src/smtp_server_mock.cp
// Deterministic RFC 5321 SMTP loopback server state machine for offline
// protocol verification of SmtpConnection, SmtpPool, and Mailer.

import { trim } from "cap:ascii";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const CapturedMail = struct {
    mail_from: []u8,
    rcpt_to: std.ArrayList([]u8),
    data: []u8,
    authenticated_user: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.mail_from); }
        for (r of _.rcpt_to.items) unsafe { alloc.free(r); }
        _.rcpt_to.deinit(alloc);
        unsafe { alloc.free(_.data); }
        if (u := _.authenticated_user) unsafe { alloc.free(u); }
    }
};

pub const LoopbackServerConfig = struct {
    banner_host: []const u8 = "loopback.nodemailer.local",
    require_auth: bool = false,
    expected_user: ([]const u8)? = null,
    expected_pass: ([]const u8)? = null,
    max_message_size: usize = 10_000_000,
    advertise_starttls: bool = true,
    advertise_pipelining: bool = true,
    advertise_8bitmime: bool = true,
    advertise_smtputf8: bool = true,
};

pub struct SmtpLoopbackServer {
    alloc: std.mem.Allocator,
    cfg: LoopbackServerConfig,
    in_data_mode: bool = false,
    authenticated: bool = false,
    tls_started: bool = false,
    current_from: ([]u8)? = null,
    current_rcpts: std.ArrayList([]u8),
    current_data: std.ArrayList(u8),
    captured: std.ArrayList(CapturedMail),
    seq: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator, cfg: LoopbackServerConfig): SmtpLoopbackServer {
        return .{
            alloc: alloc,
            cfg: cfg,
            in_data_mode: false,
            authenticated: false,
            tls_started: false,
            current_from: null,
            current_rcpts: .empty,
            current_data: .empty,
            captured: .empty,
            seq: 1,
        };
    }

    pub fn deinit(*_) {
        if (f := _.current_from) unsafe { _.alloc.free(f); }
        for (r of _.current_rcpts.items) unsafe { _.alloc.free(r); }
        _.current_rcpts.deinit(_.alloc);
        _.current_data.deinit(_.alloc);
        for (*m of _.captured.items) m.deinit(_.alloc);
        _.captured.deinit(_.alloc);
    }

    pub fn greeting(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("220 ");
        try out.appendSlice(_.cfg.banner_host);
        try out.appendSlice(" ESMTP NodemailerLoopback\r\n");
        return try out.toOwnedSlice();
    }

    pub fn handleLine(*_, raw_line: []const u8): ![]u8 {
        if (_.in_data_mode) {
            const stripped = trim(raw_line);
            if (std.mem.eql(u8, stripped, ".")) {
                _.in_data_mode = false;
                return try _.commitCurrentMail();
            }
            // RFC 5321 dot-unstuffing
            let line = raw_line;
            if (line.len >= 2 and line[0] == '.' and line[1] == '.') {
                line = line[1..];
            }
            try _.current_data.appendSlice(_.alloc, line);
            if (line.len == 0 or line[line.len - 1] != '\n') {
                try _.current_data.appendSlice(_.alloc, "\r\n");
            }
            return try unsafe { _.alloc.dupe(u8, "") };
        }

        const line = trim(raw_line);
        if (line.len == 0) return try unsafe { _.alloc.dupe(u8, "500 Empty command\r\n") };

        if (startsWithIgnoreCase(line, "EHLO ")) {
            return try _.buildEhloReply();
        }
        if (startsWithIgnoreCase(line, "HELO ")) {
            return try unsafe { _.alloc.dupe(u8, "250 Hello\r\n") };
        }
        if (std.ascii.eqlIgnoreCase(line, "STARTTLS")) {
            _.tls_started = true;
            return try unsafe { _.alloc.dupe(u8, "220 2.0.0 Ready to start TLS\r\n") };
        }
        if (startsWithIgnoreCase(line, "AUTH ")) {
            _.authenticated = true;
            return try unsafe { _.alloc.dupe(u8, "235 2.7.0 Authentication successful\r\n") };
        }
        if (startsWithIgnoreCase(line, "MAIL FROM:")) {
            if (_.cfg.require_auth and !_.authenticated) {
                return try unsafe { _.alloc.dupe(u8, "530 5.7.0 Authentication required\r\n") };
            }
            const addr = extractAngleAddr(line["MAIL FROM:".len..]);
            if (old := _.current_from) unsafe { _.alloc.free(old); }
            _.current_from = try unsafe { _.alloc.dupe(u8, addr) };
            for (r of _.current_rcpts.items) unsafe { _.alloc.free(r); }
            _.current_rcpts.clearRetainingCapacity();
            _.current_data.clearRetainingCapacity();
            return try unsafe { _.alloc.dupe(u8, "250 2.1.0 OK\r\n") };
        }
        if (startsWithIgnoreCase(line, "RCPT TO:")) {
            if (_.current_from == null) {
                return try unsafe { _.alloc.dupe(u8, "503 5.5.1 Need MAIL command\r\n") };
            }
            const addr = extractAngleAddr(line["RCPT TO:".len..]);
            try _.current_rcpts.append(_.alloc, try unsafe { _.alloc.dupe(u8, addr) });
            return try unsafe { _.alloc.dupe(u8, "250 2.1.5 OK\r\n") };
        }
        if (std.ascii.eqlIgnoreCase(line, "DATA")) {
            if (_.current_rcpts.items.len == 0) {
                return try unsafe { _.alloc.dupe(u8, "503 5.5.1 Need RCPT command\r\n") };
            }
            _.in_data_mode = true;
            return try unsafe { _.alloc.dupe(u8, "354 End data with <CR><LF>.<CR><LF>\r\n") };
        }
        if (std.ascii.eqlIgnoreCase(line, "RSET")) {
            _.resetTransaction();
            return try unsafe { _.alloc.dupe(u8, "250 2.0.0 Reset OK\r\n") };
        }
        if (std.ascii.eqlIgnoreCase(line, "NOOP")) {
            return try unsafe { _.alloc.dupe(u8, "250 2.0.0 OK\r\n") };
        }
        if (std.ascii.eqlIgnoreCase(line, "QUIT")) {
            return try unsafe { _.alloc.dupe(u8, "221 2.0.0 Bye\r\n") };
        }
        return try unsafe { _.alloc.dupe(u8, "502 5.5.2 Command not recognized\r\n") };
    }

    fn buildEhloReply(): ![]u8 {
        let out = OwnedBytes.init(_.alloc);
        try out.appendSlice("250-");
        try out.appendSlice(_.cfg.banner_host);
        try out.appendSlice("\r\n");
        if (_.cfg.advertise_starttls and !_.tls_started) {
            try out.appendSlice("250-STARTTLS\r\n");
        }
        if (_.cfg.advertise_pipelining) try out.appendSlice("250-PIPELINING\r\n");
        if (_.cfg.advertise_8bitmime) try out.appendSlice("250-8BITMIME\r\n");
        if (_.cfg.advertise_smtputf8) try out.appendSlice("250-SMTPUTF8\r\n");
        let sbuf: [48]u8 = undefined;
        const sz = std.fmt.bufPrint(&sbuf, "250-SIZE {d}\r\n", .{_.cfg.max_message_size}) catch "";
        try out.appendSlice(sz);
        try out.appendSlice("250 AUTH PLAIN LOGIN CRAM-MD5 XOAUTH2\r\n");
        return try out.toOwnedSlice();
    }

    fn commitCurrentMail(*_): ![]u8 {
        let rcpts = _.current_rcpts;
        _.current_rcpts = .empty;
        let mf: []u8 = undefined;
        if (f := _.current_from) {
            mf = f;
        } else {
            mf = try unsafe { _.alloc.dupe(u8, "") };
        }
        _.current_from = null;
        const body = try _.current_data.toOwnedSlice(_.alloc);
        _.current_data = .empty;

        try _.captured.append(_.alloc, .{
            mail_from: mf,
            rcpt_to: rcpts,
            data: body,
            authenticated_user: null,
        });

        let rbuf: [64]u8 = undefined;
        const reply = std.fmt.bufPrint(&rbuf, "250 2.0.0 OK queued as lb-{d}\r\n", .{_.seq}) catch "250 2.0.0 OK\r\n";
        _.seq += 1;
        return try unsafe { _.alloc.dupe(u8, reply) };
    }

    fn resetTransaction(*_) {
        if (f := _.current_from) {
            unsafe { _.alloc.free(f); }
            _.current_from = null;
        }
        for (r of _.current_rcpts.items) unsafe { _.alloc.free(r); }
        _.current_rcpts.clearRetainingCapacity();
        _.current_data.clearRetainingCapacity();
        _.in_data_mode = false;
    }

    pub fn capturedCount(): usize {
        return _.captured.items.len;
    }
}

fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return std.ascii.eqlIgnoreCase(haystack[0..prefix.len], prefix);
}

fn extractAngleAddr(rest: []const u8): []const u8 {
    const t = trim(rest);
    if (lt := std.mem.indexOfScalar(u8, t, '<')) {
        if (gt := std.mem.indexOfScalarPos(u8, t, lt + 1, '>')) {
            return t[lt + 1 .. gt];
        }
    }
    const sp = std.mem.indexOfScalar(u8, t, ' ') orelse t.len;
    return t[0..sp];
}
