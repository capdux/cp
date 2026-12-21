// packages/nodemailer/src/smtp_pipelining_queue.cp
// RFC 2920 SMTP Command Pipelining queue, response matcher, and session metrics.

import { SmtpResponse, parseSmtpResponse } from "./smtp_connection.cp";
import { isSmtpSuccess } from "./errors.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const SmtpCommandKind = enum(u8) {
    ehlo = 0,
    starttls = 1,
    auth = 2,
    mail_from = 3,
    rcpt_to = 4,
    data = 5,
    bdat = 6,
    rset = 7,
    noop = 8,
    quit = 9,

    /// Per RFC 2920 Section 3.1, certain commands must be the last in a pipeline group.
    pub fn mustFlushPipeline(): bool {
        return switch (_) {
            .ehlo, .starttls, .auth, .data, .noop, .quit => true,
            .mail_from, .rcpt_to, .bdat, .rset => false,
        };
    }

    pub fn expectedCode(): u16 {
        return switch (_) {
            .ehlo, .mail_from, .rcpt_to, .bdat, .rset, .noop => 250,
            .starttls => 220,
            .auth => 235,
            .data => 354,
            .quit => 221,
        };
    }
};

pub const QueuedCommand = struct {
    kind: SmtpCommandKind,
    wire: []u8,
    recipient_tag: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.wire); }
        if (r := _.recipient_tag) unsafe { alloc.free(r); }
    }
};

pub const PipelinedOutcome = struct {
    kind: SmtpCommandKind,
    code: u16,
    ok: bool,
    recipient_tag: ([]u8)? = null,
    message: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (r := _.recipient_tag) unsafe { alloc.free(r); }
        unsafe { alloc.free(_.message); }
    }
};

pub struct SmtpPipelineQueue {
    alloc: std.mem.Allocator,
    enabled: bool = true,
    pending: std.ArrayList(QueuedCommand),
    in_flight: std.ArrayList(QueuedCommand),
    outcomes: std.ArrayList(PipelinedOutcome),
    batches_flushed: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator, enabled: bool): SmtpPipelineQueue {
        return .{
            alloc: alloc,
            enabled: enabled,
            pending: .empty,
            in_flight: .empty,
            outcomes: .empty,
            batches_flushed: 0,
        };
    }

    pub fn deinit(*_) {
        for (*c of _.pending.items) c.deinit(_.alloc);
        _.pending.deinit(_.alloc);
        for (*c of _.in_flight.items) c.deinit(_.alloc);
        _.in_flight.deinit(_.alloc);
        for (*o of _.outcomes.items) o.deinit(_.alloc);
        _.outcomes.deinit(_.alloc);
    }

    pub fn enqueue(*_, kind: SmtpCommandKind, wire: []const u8, rcpt_tag: ([]const u8)?): !void {
        const w = try unsafe { _.alloc.dupe(u8, wire) };
        errdefer { unsafe { _.alloc.free(w); } }
        const tag: ([]u8)? = if (r := rcpt_tag) try unsafe { _.alloc.dupe(u8, r) } else null;
        try _.pending.append(_.alloc, .{
            kind: kind,
            wire: w,
            recipient_tag: tag,
        });
    }

    /// Flush the next legal RFC 2920 pipeline batch into a single wire buffer.
    pub fn flushNextBatch(*_, alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);

        while (_.pending.items.len > 0) {
            const cmd = _.pending.orderedRemove(0);
            try out.appendSlice(cmd.wire);
            const must_stop = !_.enabled or cmd.kind.mustFlushPipeline();
            try _.in_flight.append(_.alloc, cmd);
            if (must_stop) break;
        }
        if (out.items.len > 0) _.batches_flushed += 1;
        return try out.toOwnedSlice();
    }

    /// Consume one SMTP server response line/block corresponding to the oldest in-flight command.
    pub fn onServerResponse(*_, raw_reply: []const u8): !bool {
        if (_.in_flight.items.len == 0) return error.UnexpectedResponse;
        let cmd = _.in_flight.orderedRemove(0);
        defer cmd.deinit(_.alloc);

        let resp = try parseSmtpResponse(_.alloc, raw_reply);
        defer resp.deinit(_.alloc);

        const ok = (resp.code == cmd.kind.expectedCode()) or (cmd.kind != .data and isSmtpSuccess(resp.code));
        const tag_dup: ([]u8)? = if (r := cmd.recipient_tag) try unsafe { _.alloc.dupe(u8, r) } else null;
        errdefer if (t := tag_dup) unsafe { _.alloc.free(t); }
        const msg_dup = try unsafe { _.alloc.dupe(u8, resp.firstLine()) };

        try _.outcomes.append(_.alloc, .{
            kind: cmd.kind,
            code: resp.code,
            ok: ok,
            recipient_tag: tag_dup,
            message: msg_dup,
        });
        return ok;
    }

    pub fn pendingCount(): usize {
        return _.pending.items.len;
    }

    pub fn inFlightCount(): usize {
        return _.in_flight.items.len;
    }

    pub fn outcomeCount(): usize {
        return _.outcomes.items.len;
    }
}

pub const SmtpSessionStats = struct {
    greetings_received: u64 = 0,
    ehlo_sent: u64 = 0,
    starttls_upgrades: u64 = 0,
    auth_attempts: u64 = 0,
    auth_successes: u64 = 0,
    transactions_started: u64 = 0,
    transactions_completed: u64 = 0,
    bytes_transmitted: u64 = 0,

    pub fn recordTransaction(*_, bytes: usize, ok: bool) {
        _.transactions_started += 1;
        _.bytes_transmitted += u64(bytes);
        if (ok) _.transactions_completed += 1;
    }
};
