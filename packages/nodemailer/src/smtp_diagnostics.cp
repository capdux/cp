// packages/nodemailer/src/smtp_diagnostics.cp
// SMTP deliverability audit, retry policy with exponential backoff,
// per-domain MX concurrency/rate-limit throttle table, and delivery metrics.

import { MailOptions } from "./mail_composer.cp";
import { validateEmailAddress, extractEmailDomain } from "./addressparser.cp";
import { isSmtpTransientFailure } from "./errors.cp";

const std = @import("std");

pub const AuditSeverity = enum(u8) {
    info = 0,
    warning = 1,
    err = 2,
};

pub const AuditFinding = struct {
    severity: AuditSeverity,
    code: []const u8,
    message: []const u8,
};

pub struct DeliverabilityAudit {
    alloc: std.mem.Allocator,
    findings: std.ArrayList(AuditFinding),

    pub static fn init(alloc: std.mem.Allocator): DeliverabilityAudit {
        return .{ alloc: alloc, findings: .empty };
    }

    pub fn deinit(*_) {
        _.findings.deinit(_.alloc);
    }

    pub fn errorCount(): usize {
        let n: usize = 0;
        for (f of _.findings.items) {
            if (f.severity == .err) n += 1;
        }
        return n;
    }

    pub fn warningCount(): usize {
        let n: usize = 0;
        for (f of _.findings.items) {
            if (f.severity == .warning) n += 1;
        }
        return n;
    }

    pub fn isDeliverable(): bool {
        return _.errorCount() == 0;
    }
}

pub fn auditMailOptions(alloc: std.mem.Allocator, opts: MailOptions): !DeliverabilityAudit {
    let audit = DeliverabilityAudit.init(alloc);
    errdefer audit.deinit();

    if (opts.sender == null or opts.sender.?.len == 0) {
        try audit.findings.append(alloc, .{
            severity: .err,
            code: "MISSING_FROM",
            message: "Message is missing a From header",
        });
    } else if (std.mem.indexOfScalar(u8, opts.sender.?, '@') == null) {
        try audit.findings.append(alloc, .{
            severity: .err,
            code: "INVALID_FROM",
            message: "From address does not contain '@'",
        });
    }

    if (opts.to == null and opts.cc == null and opts.bcc == null) {
        try audit.findings.append(alloc, .{
            severity: .err,
            code: "NO_RECIPIENTS",
            message: "Message has no To, Cc, or Bcc recipients",
        });
    }

    if (opts.subject == null or opts.subject.?.len == 0) {
        try audit.findings.append(alloc, .{
            severity: .warning,
            code: "EMPTY_SUBJECT",
            message: "Empty Subject header may increase spam score",
        });
    }

    if (opts.html != null and opts.text == null) {
        try audit.findings.append(alloc, .{
            severity: .warning,
            code: "HTML_WITHOUT_TEXT",
            message: "HTML email should include a plain-text alternative for deliverability",
        });
    }

    if (opts.text == null and opts.html == null and opts.amp == null and opts.attachments.len == 0) {
        try audit.findings.append(alloc, .{
            severity: .warning,
            code: "EMPTY_BODY",
            message: "Message has no text, HTML, or attachment content",
        });
    }

    return audit;
}

pub const SmtpRetryPolicy = struct {
    max_attempts: u8 = 5,
    base_delay_ms: u64 = 1000,
    max_delay_ms: u64 = 60000,

    pub fn shouldRetry(attempt: u8, smtp_code: u16): bool {
        if (attempt >= _.max_attempts) return false;
        return isSmtpTransientFailure(smtp_code);
    }

    pub fn nextDelayMs(attempt: u8): u64 {
        const shift: u6 = @intCast(@min(attempt, 10));
        const raw = _.base_delay_ms << shift;
        return @min(raw, _.max_delay_ms);
    }
};

pub const DomainBucket = struct {
    domain: []u8,
    max_per_window: usize,
    window_ms: i64,
    window_start_ms: i64,
    sent_in_window: usize,
    active_conns: usize,
    max_conns: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.domain); }
    }
};

pub struct DomainThrottleTable {
    alloc: std.mem.Allocator,
    buckets: std.ArrayList(DomainBucket),
    default_max_per_window: usize = 20,
    default_window_ms: i64 = 60000,
    default_max_conns: usize = 5,

    pub static fn init(alloc: std.mem.Allocator, default_max_per_window: usize, default_window_ms: i64): DomainThrottleTable {
        return .{
            alloc: alloc,
            buckets: .empty,
            default_max_per_window: default_max_per_window,
            default_window_ms: default_window_ms,
            default_max_conns: 5,
        };
    }

    pub fn deinit(*_) {
        for (*b of _.buckets.items) b.deinit(_.alloc);
        _.buckets.deinit(_.alloc);
    }

    pub fn configureDomain(*_, domain: []const u8, max_per_window: usize, window_ms: i64, max_conns: usize): !void {
        for (*b of _.buckets.items) {
            if (std.ascii.eqlIgnoreCase(b.domain, domain)) {
                b.max_per_window = max_per_window;
                b.window_ms = window_ms;
                b.max_conns = max_conns;
                return;
            }
        }
        try _.buckets.append(_.alloc, .{
            domain: try unsafe { _.alloc.dupe(u8, domain) },
            max_per_window: max_per_window,
            window_ms: window_ms,
            window_start_ms: 0,
            sent_in_window: 0,
            active_conns: 0,
            max_conns: max_conns,
        });
    }

    pub fn tryConsume(*_, recipient_email: []const u8, now_ms: i64): !bool {
        const dom = extractEmailDomain(recipient_email) orelse return false;
        let idx: usize? = null;
        let i: usize = 0;
        while (i < _.buckets.items.len) {
            if (std.ascii.eqlIgnoreCase(_.buckets.items[i].domain, dom)) {
                idx = i;
                break;
            }
            i += 1;
        }
        if (idx == null) {
            try _.configureDomain(dom, _.default_max_per_window, _.default_window_ms, _.default_max_conns);
            idx = _.buckets.items.len - 1;
        }

        let b = &_.buckets.items[idx.?];
        if (b.window_start_ms == 0 or now_ms - b.window_start_ms >= b.window_ms) {
            b.window_start_ms = now_ms;
            b.sent_in_window = 0;
        }
        if (b.sent_in_window >= b.max_per_window) return false;
        b.sent_in_window += 1;
        return true;
    }

    pub fn domainCount(): usize {
        return _.buckets.items.len;
    }
}

pub const DeliveryMetrics = struct {
    messages_sent: u64 = 0,
    messages_failed: u64 = 0,
    messages_retried: u64 = 0,
    total_bytes_sent: u64 = 0,
    total_recipients: u64 = 0,

    pub fn recordSuccess(*_, bytes: usize, recipients: usize) {
        _.messages_sent += 1;
        _.total_bytes_sent += u64(bytes);
        _.total_recipients += u64(recipients);
    }

    pub fn recordFailure(*_, is_retry: bool) {
        _.messages_failed += 1;
        if (is_retry) _.messages_retried += 1;
    }

    pub fn successRate(): f64 {
        const total = _.messages_sent + _.messages_failed;
        if (total == 0) return 1.0;
        return @as(f64, @floatFromInt(_.messages_sent)) / @as(f64, @floatFromInt(total));
    }
};
