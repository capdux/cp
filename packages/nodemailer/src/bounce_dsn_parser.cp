// packages/nodemailer/src/bounce_dsn_parser.cp
// RFC 3464 Delivery Status Notification (message/delivery-status) parser
// and RFC 3463 enhanced status code bounce classifier.

import { trim } from "cap:ascii";

const std = @import("std");

pub const BounceCategory = enum(u8) {
    none = 0,
    hard_bounce = 1,
    soft_bounce = 2,
    mailbox_full = 3,
    policy_block = 4,
    invalid_recipient = 5,
    network_error = 6,
    message_too_large = 7,
    auth_error = 8,

    pub fn isPermanent(): bool {
        return switch (_) {
            .hard_bounce, .invalid_recipient, .policy_block, .message_too_large, .auth_error => true,
            else => false,
        };
    }

    pub fn toString(): []const u8 {
        return switch (_) {
            .none => "none",
            .hard_bounce => "hard_bounce",
            .soft_bounce => "soft_bounce",
            .mailbox_full => "mailbox_full",
            .policy_block => "policy_block",
            .invalid_recipient => "invalid_recipient",
            .network_error => "network_error",
            .message_too_large => "message_too_large",
            .auth_error => "auth_error",
        };
    }
};

pub const EnhancedStatusCode = struct {
    class_code: u8 = 0,
    subject_code: u16 = 0,
    detail_code: u16 = 0,

    pub fn isSuccess(): bool {
        return _.class_code == 2;
    }

    pub fn isTransient(): bool {
        return _.class_code == 4;
    }

    pub fn isPermanent(): bool {
        return _.class_code == 5;
    }
};

pub fn parseEnhancedStatusCode(code_str: []const u8): EnhancedStatusCode? {
    let it = std.mem.splitScalar(u8, trim(code_str), '.');
    const c1 = it.next() orelse return null;
    const c2 = it.next() orelse return null;
    const c3 = it.next() orelse return null;
    const cls = std.fmt.parseInt(u8, c1, 10) catch return null;
    const sub = std.fmt.parseInt(u16, c2, 10) catch return null;
    const det = std.fmt.parseInt(u16, c3, 10) catch return null;
    return .{ class_code: cls, subject_code: sub, detail_code: det };
}

pub fn classifyEnhancedStatus(code: EnhancedStatusCode): BounceCategory {
    if (code.class_code == 2) return .none;
    if (code.subject_code == 1) {
        if (code.detail_code == 1 or code.detail_code == 2 or code.detail_code == 3 or code.detail_code == 6) {
            return .invalid_recipient;
        }
        return if (code.class_code == 5) .hard_bounce else .soft_bounce;
    }
    if (code.subject_code == 2) {
        if (code.detail_code == 2) return .mailbox_full;
        if (code.detail_code == 3) return .message_too_large;
        return if (code.class_code == 5) .hard_bounce else .soft_bounce;
    }
    if (code.subject_code == 3) return .message_too_large;
    if (code.subject_code == 4) return .network_error;
    if (code.subject_code == 7) {
        if (code.detail_code == 8 or code.detail_code == 9) return .auth_error;
        return .policy_block;
    }
    return if (code.class_code == 5) .hard_bounce else .soft_bounce;
}

pub const DsnRecipientReport = struct {
    final_recipient: []u8,
    original_recipient: ([]u8)? = null,
    action: []u8,
    status: []u8,
    diagnostic_code: ([]u8)? = null,
    remote_mta: ([]u8)? = null,
    category: BounceCategory = .none,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.final_recipient); }
        if (v := _.original_recipient) unsafe { alloc.free(v); }
        unsafe { alloc.free(_.action); }
        unsafe { alloc.free(_.status); }
        if (v := _.diagnostic_code) unsafe { alloc.free(v); }
        if (v := _.remote_mta) unsafe { alloc.free(v); }
    }
};

pub const DsnReport = struct {
    reporting_mta: ([]u8)? = null,
    arrival_date: ([]u8)? = null,
    original_envelope_id: ([]u8)? = null,
    recipients: std.ArrayList(DsnRecipientReport),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.reporting_mta) unsafe { alloc.free(v); }
        if (v := _.arrival_date) unsafe { alloc.free(v); }
        if (v := _.original_envelope_id) unsafe { alloc.free(v); }
        for (*r of _.recipients.items) r.deinit(alloc);
        _.recipients.deinit(alloc);
    }
};

/// Parse an RFC 3464 `message/delivery-status` body into a structured DsnReport.
pub fn parseDsnReport(alloc: std.mem.Allocator, body: []const u8): !DsnReport {
    let report = DsnReport{
        reporting_mta: null,
        arrival_date: null,
        original_envelope_id: null,
        recipients: .empty,
    };
    errdefer report.deinit(alloc);

    // Split into blank-line-separated blocks
    let cur_rcpt: DsnRecipientReport? = null;
    errdefer if (cur_rcpt != null) cur_rcpt.?.deinit(alloc);

    let it = std.mem.splitScalar(u8, body, '\n');
    while (line_raw := it.next()) {
        const line = trim(line_raw);
        if (line.len == 0) {
            if (cur_rcpt != null) {
                try report.recipients.append(alloc, cur_rcpt.?);
                cur_rcpt = null;
            }
            continue;
        }
        const col = std.mem.indexOfScalar(u8, line, ':') orelse continue;
        const key = trim(line[0..col]);
        const val = trim(line[col + 1 ..]);

        if (std.ascii.eqlIgnoreCase(key, "Reporting-MTA")) {
            if (old := report.reporting_mta) unsafe { alloc.free(old); }
            report.reporting_mta = try unsafe { alloc.dupe(u8, stripTypePrefix(val)) };
        } else if (std.ascii.eqlIgnoreCase(key, "Arrival-Date")) {
            if (old := report.arrival_date) unsafe { alloc.free(old); }
            report.arrival_date = try unsafe { alloc.dupe(u8, val) };
        } else if (std.ascii.eqlIgnoreCase(key, "Original-Envelope-Id")) {
            if (old := report.original_envelope_id) unsafe { alloc.free(old); }
            report.original_envelope_id = try unsafe { alloc.dupe(u8, val) };
        } else if (std.ascii.eqlIgnoreCase(key, "Final-Recipient")) {
            if (cur_rcpt == null) {
                cur_rcpt = .{
                    final_recipient: try unsafe { alloc.dupe(u8, stripTypePrefix(val)) },
                    action: try unsafe { alloc.dupe(u8, "") },
                    status: try unsafe { alloc.dupe(u8, "") },
                    category: .none,
                };
            } else {
                unsafe { alloc.free(cur_rcpt.?.final_recipient); }
                cur_rcpt.?.final_recipient = try unsafe { alloc.dupe(u8, stripTypePrefix(val)) };
            }
        } else if (std.ascii.eqlIgnoreCase(key, "Original-Recipient")) {
            if (cur_rcpt == null) {
                cur_rcpt = .{
                    final_recipient: try unsafe { alloc.dupe(u8, "") },
                    action: try unsafe { alloc.dupe(u8, "") },
                    status: try unsafe { alloc.dupe(u8, "") },
                    category: .none,
                };
            }
            if (old := cur_rcpt.?.original_recipient) unsafe { alloc.free(old); }
            cur_rcpt.?.original_recipient = try unsafe { alloc.dupe(u8, stripTypePrefix(val)) };
        } else if (std.ascii.eqlIgnoreCase(key, "Action")) {
            if (cur_rcpt != null) {
                unsafe { alloc.free(cur_rcpt.?.action); }
                cur_rcpt.?.action = try unsafe { alloc.dupe(u8, val) };
            }
        } else if (std.ascii.eqlIgnoreCase(key, "Status")) {
            if (cur_rcpt != null) {
                unsafe { alloc.free(cur_rcpt.?.status); }
                cur_rcpt.?.status = try unsafe { alloc.dupe(u8, val) };
                if (esc := parseEnhancedStatusCode(val)) {
                    cur_rcpt.?.category = classifyEnhancedStatus(esc);
                }
            }
        } else if (std.ascii.eqlIgnoreCase(key, "Diagnostic-Code")) {
            if (cur_rcpt != null) {
                if (old := cur_rcpt.?.diagnostic_code) unsafe { alloc.free(old); }
                cur_rcpt.?.diagnostic_code = try unsafe { alloc.dupe(u8, stripTypePrefix(val)) };
            }
        } else if (std.ascii.eqlIgnoreCase(key, "Remote-MTA")) {
            if (cur_rcpt != null) {
                if (old := cur_rcpt.?.remote_mta) unsafe { alloc.free(old); }
                cur_rcpt.?.remote_mta = try unsafe { alloc.dupe(u8, stripTypePrefix(val)) };
            }
        }
    }

    if (cur_rcpt != null) {
        try report.recipients.append(alloc, cur_rcpt.?);
    }
    return report;
}

fn stripTypePrefix(val: []const u8): []const u8 {
    if (semi := std.mem.indexOfScalar(u8, val, ';')) {
        return trim(val[semi + 1 ..]);
    }
    return val;
}
