// packages/nodemailer/src/transports_extra.cp
// Built-in alternative Nodemailer transports: JsonTransport, StreamTransport,
// SendmailTransport (with argument sanitization), and SesTransport (AWS SES).

import { normalizeLineEndingsUnix, normalizeLineEndingsWindows } from "./encoding_codecs.cp";

const std = @import("std");

import { ManagedVec } from "cap:col";

// --- JsonTransport (json-transport/index.js) ---

pub const JsonTransportResult = struct {
    envelope_from: []u8,
    envelope_to_count: usize,
    message_id: []u8,
    json: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.envelope_from); }
        unsafe { alloc.free(_.message_id); }
        unsafe { alloc.free(_.json); }
    }
};

pub struct JsonTransport {
    alloc: std.mem.Allocator,
    name: []const u8 = "JSONTransport",
    version: []const u8 = "10.6.4",
    skipEncoding: bool = false,

    pub static fn init(alloc: std.mem.Allocator, skip_encoding: bool): JsonTransport {
        return .{ alloc: alloc, skipEncoding: skip_encoding };
    }

    pub fn send(
        sender: []const u8,
        to: []const []const u8,
        subject: []const u8,
        text_body: []const u8,
        message_id: []const u8,
    ): !JsonTransportResult {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(_.alloc);

        try out.appendSlice(_.alloc, "{\"from\":\"");
        try appendJsonEscaped(_.alloc, &out, sender);
        try out.appendSlice(_.alloc, "\",\"to\":[");
        let idx: usize = 0;
        for (r of to) {
            if (idx > 0) try out.append(_.alloc, ',');
            try out.append(_.alloc, '"');
            try appendJsonEscaped(_.alloc, &out, r);
            try out.append(_.alloc, '"');
            idx += 1;
        }
        try out.appendSlice(_.alloc, "],\"subject\":\"");
        try appendJsonEscaped(_.alloc, &out, subject);
        try out.appendSlice(_.alloc, "\",\"text\":\"");
        try appendJsonEscaped(_.alloc, &out, text_body);
        try out.appendSlice(_.alloc, "\",\"messageId\":\"");
        try appendJsonEscaped(_.alloc, &out, message_id);
        try out.appendSlice(_.alloc, "\"}");

        const json_str = try out.toOwnedSlice(_.alloc);
        errdefer { unsafe { _.alloc.free(json_str); } }
        const dup_from = try unsafe { _.alloc.dupe(u8, sender) };
        errdefer { unsafe { _.alloc.free(dup_from); } }
        const dup_mid = try unsafe { _.alloc.dupe(u8, message_id) };

        return .{
            envelope_from: dup_from,
            envelope_to_count: to.len,
            message_id: dup_mid,
            json: json_str,
        };
    }
}

fn appendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    for (c of s) {
        if (c == '"') {
            try out.appendSlice(alloc, "\\\"");
        } else if (c == '\\') {
            try out.appendSlice(alloc, "\\\\");
        } else if (c == '\n') {
            try out.appendSlice(alloc, "\\n");
        } else if (c == '\r') {
            try out.appendSlice(alloc, "\\r");
        } else if (c == '\t') {
            try out.appendSlice(alloc, "\\t");
        } else {
            try out.append(alloc, c);
        }
    }
}

// --- StreamTransport (stream-transport/index.js) ---

pub const NewlineMode = enum(u8) {
    unix = 0,
    windows = 1,
};

pub const StreamTransportResult = struct {
    envelope_from: []u8,
    message_id: []u8,
    message: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.envelope_from); }
        unsafe { alloc.free(_.message_id); }
        unsafe { alloc.free(_.message); }
    }
};

pub struct StreamTransport {
    alloc: std.mem.Allocator,
    name: []const u8 = "StreamTransport",
    version: []const u8 = "10.6.4",
    buffer_mode: bool = true,
    newline: NewlineMode = .unix,

    pub static fn init(alloc: std.mem.Allocator, buffer_mode: bool, newline: NewlineMode): StreamTransport {
        return .{ alloc: alloc, buffer_mode: buffer_mode, newline: newline };
    }

    pub fn send(sender: []const u8, message_id: []const u8, raw_mime: []const u8): !StreamTransportResult {
        const msg = switch (_.newline) {
            .unix => try normalizeLineEndingsUnix(_.alloc, raw_mime),
            .windows => try normalizeLineEndingsWindows(_.alloc, raw_mime),
        };
        errdefer { unsafe { _.alloc.free(msg); } }
        const dup_from = try unsafe { _.alloc.dupe(u8, sender) };
        errdefer { unsafe { _.alloc.free(dup_from); } }
        const dup_mid = try unsafe { _.alloc.dupe(u8, message_id) };

        return .{
            envelope_from: dup_from,
            message_id: dup_mid,
            message: msg,
        };
    }
}

// --- SendmailTransport (sendmail-transport/index.js) ---

pub struct SendmailTransport {
    alloc: std.mem.Allocator,
    name: []const u8 = "Sendmail",
    version: []const u8 = "10.6.4",
    path: []const u8 = "/usr/sbin/sendmail",
    newline: NewlineMode = .unix,
    extra_args: []const []const u8 = &.{},

    pub static fn init(alloc: std.mem.Allocator, path: ([]const u8)?, newline: NewlineMode): SendmailTransport {
        return .{
            alloc: alloc,
            path: path orelse "/usr/sbin/sendmail",
            newline: newline,
            extra_args: &.{},
        };
    }

    pub fn hasInvalidRecipient(recipients: []const []const u8): bool {
        for (r of recipients) {
            // Prevent sendmail option injection via leading '-'
            if (r.len == 0 or r[0] == '-') return true;
            if (std.mem.indexOfAny(u8, r, "\r\n") != null) return true;
        }
        return false;
    }

    pub fn buildArgs(sender: []const u8, recipients: []const []const u8): !std.ArrayList([]u8) {
        if (sender.len > 0 and sender[0] == '-') return error.InvalidSender;
        if (_.hasInvalidRecipient(recipients)) return error.InvalidRecipient;

        let args: std.ArrayList([]u8) = .empty;
        errdefer {
            for (a of args.items) unsafe { _.alloc.free(a); }
            args.deinit(_.alloc);
        }
        try args.append(_.alloc, try unsafe { _.alloc.dupe(u8, "-i") });
        if (sender.len > 0) {
            try args.append(_.alloc, try unsafe { _.alloc.dupe(u8, "-f") });
            try args.append(_.alloc, try unsafe { _.alloc.dupe(u8, sender) });
        }
        for (r of recipients) {
            try args.append(_.alloc, try unsafe { _.alloc.dupe(u8, r) });
        }
        return args;
    }
}

// --- SesTransport (ses-transport/index.js) ---

pub const SesOptions = struct {
    region: []const u8 = "us-east-1",
    sendingRate: usize = 14,
    maxConnections: usize = 5,
    configurationSetName: ([]const u8)? = null,
};

pub const SesRawEmailPayload = struct {
    source: []u8,
    destinations: std.ArrayList([]u8),
    raw_data: []u8,
    region: []const u8,
    configuration_set: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.source); }
        for (d of _.destinations.items) unsafe { alloc.free(d); }
        _.destinations.deinit(alloc);
        unsafe { alloc.free(_.raw_data); }
        if (cs := _.configuration_set) unsafe { alloc.free(cs); }
    }
};

pub struct SesTransport {
    alloc: std.mem.Allocator,
    name: []const u8 = "SESTransport",
    version: []const u8 = "10.6.4",
    opts: SesOptions,
    sent_count: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator, opts: SesOptions): SesTransport {
        return .{ alloc: alloc, opts: opts, sent_count: 0 };
    }

    pub fn buildRawEmailRequest(*_, sender: []const u8, to: []const []const u8, raw_mime: []const u8): !SesRawEmailPayload {
        let dests = ManagedVec<[]u8>.init(_.alloc);
        errdefer {
            for (d of dests.items) unsafe { _.alloc.free(d); }
            dests.deinit();
        }
        for (r of to) try dests.push(try unsafe { _.alloc.dupe(u8, r) });

        const src = try unsafe { _.alloc.dupe(u8, sender) };
        errdefer { unsafe { _.alloc.free(src); } }
        const raw = try unsafe { _.alloc.dupe(u8, raw_mime) };
        errdefer { unsafe { _.alloc.free(raw); } }
        const cs: ([]u8)? = if (c := _.opts.configurationSetName) try unsafe { _.alloc.dupe(u8, c) } else null;

        _.sent_count += 1;
        return .{
            source: src,
            destinations: dests,
            raw_data: raw,
            region: _.opts.region,
            configuration_set: cs,
        };
    }
}
