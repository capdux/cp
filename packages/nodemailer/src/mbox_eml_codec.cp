// packages/nodemailer/src/mbox_eml_codec.cp
// RFC 4155 MBOX multi-message archive codec (`From ` line escaping/unescaping),
// EML message wrapper, and RFC 5256 email thread grouping helpers.

import { trim } from "cap:ascii";
import { parseRawMimePart, ParsedMimePart } from "./mime_advanced.cp";
import { parseMessageIdList } from "./header_validator.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Escape lines beginning with `From ` (or `>*From `) per MBOXRD (RFC 4155).
pub fn mboxEscapeBody(alloc: std.mem.Allocator, raw_eml: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);

    let it = std.mem.splitScalar(u8, raw_eml, '\n');
    let first = true;
    while (line_raw := it.next()) {
        if (!first) try out.appendByte('\n');
        first = false;
        const line = if (line_raw.len > 0 and line_raw[line_raw.len - 1] == '\r')
            line_raw[0 .. line_raw.len - 1]
        else
            line_raw;

        if (isMboxFromLine(line)) {
            try out.appendByte('>');
        }
        try out.appendSlice(line);
    }
    return try out.toOwnedSlice();
}

/// Unescape MBOXRD `>From ` lines back to original RFC 5322 message text.
pub fn mboxUnescapeBody(alloc: std.mem.Allocator, mbox_body: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);

    let it = std.mem.splitScalar(u8, mbox_body, '\n');
    let first = true;
    while (line_raw := it.next()) {
        if (!first) try out.appendByte('\n');
        first = false;
        const line = if (line_raw.len > 0 and line_raw[line_raw.len - 1] == '\r')
            line_raw[0 .. line_raw.len - 1]
        else
            line_raw;

        if (line.len > 0 and line[0] == '>' and isMboxFromLine(line[1..])) {
            try out.appendSlice(line[1..]);
        } else {
            try out.appendSlice(line);
        }
    }
    return try out.toOwnedSlice();
}

fn isMboxFromLine(line: []const u8): bool {
    let i: usize = 0;
    while (i < line.len and line[i] == '>') i += 1;
    return std.mem.startsWith(u8, line[i..], "From ");
}

pub const MboxEntry = struct {
    envelope_sender: []u8,
    timestamp_str: []u8,
    raw_message: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.envelope_sender); }
        unsafe { alloc.free(_.timestamp_str); }
        unsafe { alloc.free(_.raw_message); }
    }
};

pub struct MboxArchive {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(MboxEntry),

    pub static fn init(alloc: std.mem.Allocator): MboxArchive {
        return .{ alloc: alloc, entries: .empty };
    }

    pub fn deinit(*_) {
        for (*e of _.entries.items) e.deinit(_.alloc);
        _.entries.deinit(_.alloc);
    }

    pub fn appendMessage(*_, sender: []const u8, timestamp: []const u8, raw_eml: []const u8): !void {
        const s = try unsafe { _.alloc.dupe(u8, if (sender.len > 0) sender else "MAILER-DAEMON") };
        errdefer { unsafe { _.alloc.free(s); } }
        const ts = try unsafe { _.alloc.dupe(u8, if (timestamp.len > 0) timestamp else "Thu Jan  1 00:00:00 1970") };
        errdefer { unsafe { _.alloc.free(ts); } }
        const msg = try unsafe { _.alloc.dupe(u8, raw_eml) };
        try _.entries.append(_.alloc, .{
            envelope_sender: s,
            timestamp_str: ts,
            raw_message: msg,
        });
    }

    pub fn serialize(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        for (e of _.entries.items) {
            try out.appendSlice("From ");
            try out.appendSlice(e.envelope_sender);
            try out.appendByte(' ');
            try out.appendSlice(e.timestamp_str);
            try out.appendByte('\n');
            const escaped = try mboxEscapeBody(alloc, e.raw_message);
            defer { unsafe { alloc.free(escaped); } }
            try out.appendSlice(escaped);
            if (escaped.len == 0 or escaped[escaped.len - 1] != '\n') {
                try out.appendByte('\n');
            }
            try out.appendByte('\n');
        }
        return try out.toOwnedSlice();
    }

    pub static fn parse(alloc: std.mem.Allocator, raw_mbox: []const u8): !MboxArchive {
        let arch = MboxArchive.init(alloc);
        errdefer arch.deinit();

        let cur_sender: ([]u8)? = null;
        defer if (s := cur_sender) unsafe { alloc.free(s); }
        let cur_ts: ([]u8)? = null;
        defer if (t := cur_ts) unsafe { alloc.free(t); }
        let cur_body = OwnedBytes.init(alloc);
        let have_msg = false;

        let it = std.mem.splitScalar(u8, raw_mbox, '\n');
        while (line_raw := it.next()) {
            const line = if (line_raw.len > 0 and line_raw[line_raw.len - 1] == '\r')
                line_raw[0 .. line_raw.len - 1]
            else
                line_raw;

            if (std.mem.startsWith(u8, line, "From ")) {
                if (have_msg) {
                    const unesc = try mboxUnescapeBody(alloc, trimTrailingBlank(cur_body.items));
                    defer { unsafe { alloc.free(unesc); } }
                    try arch.appendMessage(cur_sender orelse "", cur_ts orelse "", unesc);
                    cur_body.clearRetainingCapacity();
                }
                const rest = line["From ".len..];
                const sp = std.mem.indexOfScalar(u8, rest, ' ') orelse rest.len;
                if (old := cur_sender) unsafe { alloc.free(old); }
                if (old := cur_ts) unsafe { alloc.free(old); }
                cur_sender = try unsafe { alloc.dupe(u8, rest[0..sp]) };
                cur_ts = try unsafe { alloc.dupe(u8, if (sp < rest.len) trim(rest[sp + 1 ..]) else "") };
                have_msg = true;
            } else if (have_msg) {
                if (cur_body.items.len > 0) try cur_body.appendByte('\n');
                try cur_body.appendSlice(line);
            }
        }

        if (have_msg) {
            const unesc = try mboxUnescapeBody(alloc, trimTrailingBlank(cur_body.items));
            defer { unsafe { alloc.free(unesc); } }
            try arch.appendMessage(cur_sender orelse "", cur_ts orelse "", unesc);
        }
        return arch;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}

fn trimTrailingBlank(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 and (s[end - 1] == '\n' or s[end - 1] == '\r')) {
        end -= 1;
    }
    return s[0..end];
}

// --- Email Subject Normalization & Thread Key Extraction ---

/// Strip `Re:`, `Fwd:`, `Fw:`, `Aw:` prefixes repeatedly to obtain canonical thread subject.
pub fn normalizeThreadSubject(raw_subject: []const u8): []const u8 {
    let s = trim(raw_subject);
    while (true) {
        if (startsWithCI(s, "re:")) {
            s = trim(s[3..]);
        } else if (startsWithCI(s, "fwd:")) {
            s = trim(s[4..]);
        } else if (startsWithCI(s, "fw:")) {
            s = trim(s[3..]);
        } else if (startsWithCI(s, "aw:")) {
            s = trim(s[3..]);
        } else {
            break;
        }
    }
    return s;
}

fn startsWithCI(hay: []const u8, pfx: []const u8): bool {
    if (hay.len < pfx.len) return false;
    return std.ascii.eqlIgnoreCase(hay[0..pfx.len], pfx);
}

pub const ThreadSummary = struct {
    root_message_id: []u8,
    normalized_subject: []u8,
    message_count: usize = 1,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.root_message_id); }
        unsafe { alloc.free(_.normalized_subject); }
    }
};

/// Compute the root thread identifier for a parsed MIME message.
pub fn extractThreadRootId(alloc: std.mem.Allocator, part: *const ParsedMimePart): ![]u8 {
    if (refs := part.getHeader("References")) {
        let ids = try parseMessageIdList(alloc, refs);
        defer {
            for (id of ids.items) unsafe { alloc.free(id); }
            ids.deinit(alloc);
        }
        if (ids.items.len > 0) return try unsafe { alloc.dupe(u8, ids.items[0]) };
    }
    if (irt := part.getHeader("In-Reply-To")) {
        let ids = try parseMessageIdList(alloc, irt);
        defer {
            for (id of ids.items) unsafe { alloc.free(id); }
            ids.deinit(alloc);
        }
        if (ids.items.len > 0) return try unsafe { alloc.dupe(u8, ids.items[0]) };
    }
    if (mid := part.getHeader("Message-ID")) {
        return try unsafe { alloc.dupe(u8, trim(mid)) };
    }
    return try unsafe { alloc.dupe(u8, "") };
}
