// packages/nodemailer/src/header_validator.cp
// RFC 5322 email header validation, CRLF injection guard, thread References /
// In-Reply-To parser, and Received hop trace parser.

import { trim } from "cap:ascii";
import { MimeHeader } from "./mime_node.cp";

const std = @import("std");

pub const HeaderValidationIssue = enum(u8) {
    crlf_injection = 0,
    invalid_header_name = 1,
    duplicate_singleton = 2,
    missing_from = 3,
    missing_date = 4,
    line_too_long = 5,
};

pub const HeaderLintReport = struct {
    issues: std.ArrayList(HeaderValidationIssue),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.issues.deinit(alloc);
    }

    pub fn isClean(): bool {
        return _.issues.items.len == 0;
    }
};

pub fn isValidHeaderName(name: []const u8): bool {
    if (name.len == 0) return false;
    for (c of name) {
        // RFC 5322 ftext: printable US-ASCII 33..126 except ':' (58)
        if (c < 33 or c > 126 or c == ':') return false;
    }
    return true;
}

pub fn hasCrlfInjection(value: []const u8): bool {
    let i: usize = 0;
    while (i < value.len) {
        if (value[i] == '\r' or value[i] == '\n') {
            // Allow folded whitespace (\r\n followed by space/tab)
            let next = i + 1;
            if (value[i] == '\r' and next < value.len and value[next] == '\n') next += 1;
            if (next >= value.len or (value[next] != ' ' and value[next] != '\t')) {
                return true;
            }
            i = next;
            continue;
        }
        i += 1;
    }
    return false;
}

pub fn validateMessageHeaders(alloc: std.mem.Allocator, headers: []const MimeHeader): !HeaderLintReport {
    let report = HeaderLintReport{ issues: .empty };
    errdefer report.deinit(alloc);

    let from_count: usize = 0;
    let subject_count: usize = 0;
    let date_count: usize = 0;
    let msgid_count: usize = 0;

    for (h of headers) {
        if (!isValidHeaderName(h.key)) {
            try report.issues.append(alloc, .invalid_header_name);
        }
        if (hasCrlfInjection(h.value)) {
            try report.issues.append(alloc, .crlf_injection);
        }
        if (h.key.len + h.value.len + 2 > 998) {
            try report.issues.append(alloc, .line_too_long);
        }
        if (std.ascii.eqlIgnoreCase(h.key, "From")) from_count += 1;
        if (std.ascii.eqlIgnoreCase(h.key, "Subject")) subject_count += 1;
        if (std.ascii.eqlIgnoreCase(h.key, "Date")) date_count += 1;
        if (std.ascii.eqlIgnoreCase(h.key, "Message-ID")) msgid_count += 1;
    }

    if (from_count == 0) try report.issues.append(alloc, .missing_from);
    if (date_count == 0) try report.issues.append(alloc, .missing_date);
    if (from_count > 1 or subject_count > 1 or date_count > 1 or msgid_count > 1) {
        try report.issues.append(alloc, .duplicate_singleton);
    }

    return report;
}

/// Extract `<msg-id@domain>` tokens from a `References` or `In-Reply-To` header.
pub fn parseMessageIdList(alloc: std.mem.Allocator, header_val: []const u8): !std.ArrayList([]u8) {
    let ids: std.ArrayList([]u8) = .empty;
    errdefer {
        for (id of ids.items) unsafe { alloc.free(id); }
        ids.deinit(alloc);
    }

    let i: usize = 0;
    while (i < header_val.len) {
        const lt = std.mem.indexOfScalarPos(u8, header_val, i, '<') orelse break;
        const gt = std.mem.indexOfScalarPos(u8, header_val, lt + 1, '>') orelse break;
        if (gt > lt + 1) {
            try ids.append(alloc, try unsafe { alloc.dupe(u8, header_val[lt .. gt + 1]) });
        }
        i = gt + 1;
    }
    return ids;
}

pub const ReceivedHop = struct {
    from_host: ([]u8)? = null,
    by_host: ([]u8)? = null,
    with_proto: ([]u8)? = null,
    timestamp: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.from_host) unsafe { alloc.free(v); }
        if (v := _.by_host) unsafe { alloc.free(v); }
        if (v := _.with_proto) unsafe { alloc.free(v); }
        if (v := _.timestamp) unsafe { alloc.free(v); }
    }
};

/// Parse a `Received: from <host> by <host> with <proto>; <date>` trace header.
pub fn parseReceivedHeader(alloc: std.mem.Allocator, val: []const u8): !ReceivedHop {
    let hop = ReceivedHop{};
    errdefer hop.deinit(alloc);

    let main_part = val;
    if (semi := std.mem.lastIndexOfScalar(u8, val, ';')) {
        main_part = val[0..semi];
        hop.timestamp = try unsafe { alloc.dupe(u8, trim(val[semi + 1 ..])) };
    }

    if (f := extractTokenAfter(main_part, "from ")) {
        hop.from_host = try unsafe { alloc.dupe(u8, f) };
    }
    if (b := extractTokenAfter(main_part, "by ")) {
        hop.by_host = try unsafe { alloc.dupe(u8, b) };
    }
    if (w := extractTokenAfter(main_part, "with ")) {
        hop.with_proto = try unsafe { alloc.dupe(u8, w) };
    }
    return hop;
}

fn extractTokenAfter(haystack: []const u8, marker: []const u8): ([]const u8)? {
    const pos = std.mem.indexOf(u8, haystack, marker) orelse return null;
    const rest = trim(haystack[pos + marker.len ..]);
    if (rest.len == 0) return null;
    const sp = std.mem.indexOfAny(u8, rest, " \t\r\n;") orelse rest.len;
    if (sp == 0) return null;
    return rest[0..sp];
}
