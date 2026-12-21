// packages/nodemailer/src/mailer.cp
// High-level Nodemailer Mailer, MailMessage, createTransport, createTestAccount,
// getTestMessageUrl, and plugin pipeline migrated from nodemailer@10.6.4.

import { MailOptions, MailComposer } from "./mail_composer.cp";
import { MimeNode, MimeEnvelope, generateMessageId } from "./mime_node.cp";
import { DkimSigner, DkimKeyConfig } from "./dkim.cp";
import { SmtpTransport, SmtpTransportOptions } from "./smtp_transport.cp";
import { SmtpPool, SmtpPoolOptions } from "./smtp_pool.cp";
import { JsonTransport, StreamTransport, NewlineMode } from "./transports_extra.cp";
import { parseConnectionUrl } from "./shared.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const TransportBackend = union(enum) {
    smtp: SmtpTransport,
    pool: SmtpPool,
    json: JsonTransport,
    stream: StreamTransport,

    pub fn deinit(*_) {
        switch (_.*) {
            .smtp => |*s| s.deinit(),
            .pool => |*p| p.deinit(),
            .json => {},
            .stream => {},
        }
    }

    pub fn verify(): bool {
        return switch (_) {
            .smtp => |s| s.verify(),
            .pool => |p| !p.closed,
            .json => true,
            .stream => true,
        };
    }
};

pub const SentMessageInfo = struct {
    messageId: []u8,
    envelope_from: []u8,
    accepted_count: usize,
    rejected_count: usize,
    response: []u8,
    raw_output: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.messageId); }
        unsafe { alloc.free(_.envelope_from); }
        unsafe { alloc.free(_.response); }
        if (r := _.raw_output) unsafe { alloc.free(r); }
    }
};

pub const TestAccount = struct {
    user: []u8,
    pass: []u8,
    smtp_host: []const u8 = "smtp.ethereal.email",
    smtp_port: u16 = 587,
    smtp_secure: bool = false,
    web_url: []const u8 = "https://ethereal.email",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.user); }
        unsafe { alloc.free(_.pass); }
    }
};

pub struct Mailer {
    alloc: std.mem.Allocator,
    backend: TransportBackend,
    defaults_sender: ([]u8)? = null,
    dkim: DkimSigner? = null,
    compile_plugins: u64 = 0,
    stream_plugins: u64 = 0,
    sent_messages: u64 = 0,
    closed: bool = false,

    pub static fn initSmtp(alloc: std.mem.Allocator, opts: SmtpTransportOptions): !Mailer {
        return .{
            alloc: alloc,
            backend: .{ .smtp = try SmtpTransport.init(alloc, opts) },
            defaults_sender: null,
            dkim: null,
        };
    }

    pub static fn initFromUrl(alloc: std.mem.Allocator, url: []const u8): !Mailer {
        let parsed = try parseConnectionUrl(alloc, url);
        defer parsed.deinit(alloc);
        if (parsed.pool) {
            return .{
                alloc: alloc,
                backend: .{
                    .pool = SmtpPool.init(alloc, .{
                        connection: .{
                            host: parsed.host,
                            port: parsed.port,
                            secure: parsed.secure,
                            ignoreTLS: parsed.ignore_tls,
                            requireTLS: parsed.require_tls,
                        },
                    }),
                },
                defaults_sender: null,
                dkim: null,
            };
        }
        return try Mailer.initSmtp(alloc, .{
            host: parsed.host,
            port: parsed.port,
            secure: parsed.secure,
            user: parsed.user,
            pass: parsed.pass,
            ignoreTLS: parsed.ignore_tls,
            requireTLS: parsed.require_tls,
        });
    }

    pub static fn initJson(alloc: std.mem.Allocator): Mailer {
        return .{
            alloc: alloc,
            backend: .{ .json = JsonTransport.init(alloc, false) },
            defaults_sender: null,
            dkim: null,
        };
    }

    pub static fn initStream(alloc: std.mem.Allocator, newline: NewlineMode): Mailer {
        return .{
            alloc: alloc,
            backend: .{ .stream = StreamTransport.init(alloc, true, newline) },
            defaults_sender: null,
            dkim: null,
        };
    }

    pub fn deinit(*_) {
        _.backend.deinit();
        if (d := _.defaults_sender) unsafe { _.alloc.free(d); }
        if (_.dkim != null) {
            _.dkim.?.deinit();
        }
    }

    pub fn setDefaultSender(*_, sender: []const u8): !void {
        if (old := _.defaults_sender) unsafe { _.alloc.free(old); }
        _.defaults_sender = try unsafe { _.alloc.dupe(u8, sender) };
    }

    pub fn enableDkim(*_, key: DkimKeyConfig, timestamp_sec: i64): !void {
        if (_.dkim == null) {
            _.dkim = DkimSigner.init(_.alloc, timestamp_sec);
        }
        try _.dkim.?.addKey(key);
    }

    pub fn usePlugin(*_, step: []const u8) {
        if (std.mem.eql(u8, step, "compile")) {
            _.compile_plugins += 1;
        } else if (std.mem.eql(u8, step, "stream")) {
            _.stream_plugins += 1;
        }
    }

    pub fn verify(): bool {
        if (_.closed) return false;
        return _.backend.verify();
    }

    pub fn sendMail(*_, opts_in: MailOptions): !SentMessageInfo {
        if (_.closed) return error.MailerClosed;
        const opts = MailOptions{
            sender: opts_in.sender orelse _.defaults_sender,
            to: opts_in.to,
            cc: opts_in.cc,
            bcc: opts_in.bcc,
            replyTo: opts_in.replyTo,
            inReplyTo: opts_in.inReplyTo,
            references: opts_in.references,
            subject: opts_in.subject,
            text: opts_in.text,
            html: opts_in.html,
            watchHtml: opts_in.watchHtml,
            amp: opts_in.amp,
            icalEvent: opts_in.icalEvent,
            messageId: opts_in.messageId,
            date: opts_in.date,
            priority: opts_in.priority,
            attachments: opts_in.attachments,
            headers: opts_in.headers,
            list: opts_in.list,
            textEncoding: opts_in.textEncoding,
        };

        let composer = MailComposer.init(_.alloc, opts);
        let tree = try composer.compile();
        defer tree.deinit();

        let env = try tree.getEnvelope(_.alloc);
        defer env.deinit(_.alloc);

        let raw_mime = try tree.build(_.alloc);
        defer { unsafe { _.alloc.free(raw_mime); } }

        let final_mime: []u8 = undefined;
        if (signer := _.dkim) {
            final_mime = try signer.signMessage(raw_mime);
        } else {
            final_mime = try unsafe { _.alloc.dupe(u8, raw_mime) };
        }
        defer { unsafe { _.alloc.free(final_mime); } }

        const mid = if (m := opts.messageId)
            try unsafe { _.alloc.dupe(u8, m) }
        else
            try generateMessageId(_.alloc, "localhost", _.sent_messages + 1);
        errdefer { unsafe { _.alloc.free(mid); } }

        let rcpts = try unsafe { _.alloc.alloc([]const u8, env.to.items.len) };
        defer { unsafe { _.alloc.free(rcpts); } }
        for (i of 0..env.to.items.len) rcpts[i] = env.to.items[i];

        _.sent_messages += 1;

        switch (_.backend) {
            .smtp => |*s| {
                let res = try s.sendRaw(env.from, rcpts, final_mime);
                defer res.deinit(_.alloc);
                return .{
                    messageId: mid,
                    envelope_from: try unsafe { _.alloc.dupe(u8, env.from) },
                    accepted_count: res.accepted.items.len,
                    rejected_count: res.rejected.items.len,
                    response: try unsafe { _.alloc.dupe(u8, res.response) },
                    raw_output: try unsafe { _.alloc.dupe(u8, final_mime) },
                };
            },
            .pool => |*p| {
                * = try p.enqueue(env.from, rcpts, final_mime, i64(_.sent_messages * 1000));
                * = try p.processNext(i64(_.sent_messages * 1000));
                return .{
                    messageId: mid,
                    envelope_from: try unsafe { _.alloc.dupe(u8, env.from) },
                    accepted_count: rcpts.len,
                    rejected_count: 0,
                    response: try unsafe { _.alloc.dupe(u8, "250 2.0.0 OK queued via pool") },
                    raw_output: try unsafe { _.alloc.dupe(u8, final_mime) },
                };
            },
            .json => |j| {
                let res = try j.send(env.from, rcpts, opts.subject orelse "", opts.text orelse "", mid);
                defer res.deinit(_.alloc);
                return .{
                    messageId: mid,
                    envelope_from: try unsafe { _.alloc.dupe(u8, env.from) },
                    accepted_count: rcpts.len,
                    rejected_count: 0,
                    response: try unsafe { _.alloc.dupe(u8, "250 JSON OK") },
                    raw_output: try unsafe { _.alloc.dupe(u8, res.json) },
                };
            },
            .stream => |st| {
                let res = try st.send(env.from, mid, final_mime);
                defer res.deinit(_.alloc);
                return .{
                    messageId: mid,
                    envelope_from: try unsafe { _.alloc.dupe(u8, env.from) },
                    accepted_count: rcpts.len,
                    rejected_count: 0,
                    response: try unsafe { _.alloc.dupe(u8, "250 Stream OK") },
                    raw_output: try unsafe { _.alloc.dupe(u8, res.message) },
                };
            },
        }
    }

    pub fn close(*_): !void {
        _.closed = true;
        switch (_.backend) {
            .smtp => |*s| s.close(),
            .pool => |*p| try p.close(),
            .json => {},
            .stream => {},
        }
    }
}

pub fn createTransport(alloc: std.mem.Allocator, opts: SmtpTransportOptions): !Mailer {
    return try Mailer.initSmtp(alloc, opts);
}

pub fn createTestAccount(alloc: std.mem.Allocator, seed: u64): !TestAccount {
    let ubuf: [48]u8 = undefined;
    const u = std.fmt.bufPrint(&ubuf, "test_{d}@ethereal.email", .{seed}) catch "test@ethereal.email";
    let pbuf: [32]u8 = undefined;
    const p = std.fmt.bufPrint(&pbuf, "eth_pass_{x}", .{seed ^ 0x5A5A5A5A}) catch "eth_pass";
    return .{
        user: try unsafe { alloc.dupe(u8, u) },
        pass: try unsafe { alloc.dupe(u8, p) },
    };
}

pub fn getTestMessageUrl(alloc: std.mem.Allocator, response: []const u8): !([]u8)? {
    if (pos := std.mem.indexOf(u8, response, "MSGID=")) {
        const id = response[pos + 6 ..];
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("https://ethereal.email/message/");
        try out.appendSlice(id);
        return try out.toOwnedSlice();
    }
    return null;
}
