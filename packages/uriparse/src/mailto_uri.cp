// RFC 6068 `mailto:` URI parser and builder (recipients, cc, bcc, subject, body, custom headers).
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { percentDecode, percentEncodeUnreserved } from "./utility.cp";

pub error MailtoError {
    NotMailtoScheme,
    InvalidAddress,
    InvalidPercentEncoding,
    OutOfMemory,
}

/// A single decoded header field (`name=value`) from a `mailto:` query string.
pub struct MailtoHeader {
    pub name: []u8,
    pub value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.value); }
    }
}

/// Basic RFC 6068 email address sanity validator (`local@domain`).
pub fn isValidEmailAddr(addr: []const u8): bool {
    const at = std.mem.indexOfScalar(u8, addr, '@') orelse return false;
    if (at == 0 || at + 1 >= addr.len) return false;
    if (std.mem.indexOfScalarPos(u8, addr, at + 1, '@') != null) return false;
    return true;
}

/// Parsed RFC 6068 `mailto:` URI (`mailto:to1,to2?subject=...&body=...`).
pub struct MailtoUri {
    pub alloc: std.mem.Allocator,
    pub to: std.ArrayListUnmanaged([]u8),
    pub headers: std.ArrayListUnmanaged(MailtoHeader),

    pub static fn init(alloc: std.mem.Allocator): MailtoUri {
        return MailtoUri {
            alloc: alloc,
            to: .empty,
            headers: .empty,
        };
    }

    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !MailtoUri {
        if (input.len < 7 || !std.ascii.eqlIgnoreCase(input[0..7], "mailto:")) {
            return MailtoError.NotMailtoScheme;
        }
        let m = MailtoUri.init(alloc);
        errdefer m.deinit();

        const rest = input[7..];
        let to_part = rest;
        let query_part: ([]const u8)? = null;
        if (q_idx := std.mem.indexOfScalar(u8, rest, '?')) {
            to_part = rest[0..q_idx];
            query_part = rest[q_idx + 1 ..];
        }

        if (to_part.len > 0) {
            let it = std.mem.splitScalar(u8, to_part, ',');
            while (raw_addr := it.next()) {
                const decoded = percentDecode(alloc, raw_addr) catch return MailtoError.InvalidPercentEncoding;
                errdefer { unsafe { alloc.free(decoded); } }
                if (!isValidEmailAddr(decoded)) return MailtoError.InvalidAddress;
                try m.to.append(alloc, decoded);
            }
        }

        if (qp := query_part) {
            let qit = std.mem.splitScalar(u8, qp, '&');
            while (pair := qit.next()) {
                if (pair.len == 0) continue;
                if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
                    const k = percentDecode(alloc, pair[0..eq]) catch return MailtoError.InvalidPercentEncoding;
                    errdefer { unsafe { alloc.free(k); } }
                    const v = percentDecode(alloc, pair[eq + 1 ..]) catch return MailtoError.InvalidPercentEncoding;
                    errdefer { unsafe { alloc.free(v); } }
                    try m.headers.append(alloc, MailtoHeader { name: k, value: v });
                } else {
                    const k = percentDecode(alloc, pair) catch return MailtoError.InvalidPercentEncoding;
                    errdefer { unsafe { alloc.free(k); } }
                    const v = try unsafe { alloc.dupe(u8, "") };
                    errdefer { unsafe { alloc.free(v); } }
                    try m.headers.append(alloc, MailtoHeader { name: k, value: v });
                }
            }
        }
        return m;
    }

    pub fn deinit(*_) {
        for (i of 0.._.to.items.len) unsafe { _.alloc.free(_.to.items[i]); }
        _.to.deinit(_.alloc);
        for (i of 0.._.headers.items.len) _.headers.items[i].deinit(_.alloc);
        _.headers.deinit(_.alloc);
    }

    pub fn addTo(*_, addr: []const u8): !void {
        if (!isValidEmailAddr(addr)) return MailtoError.InvalidAddress;
        try _.to.append(_.alloc, try unsafe { _.alloc.dupe(u8, addr) });
    }

    pub fn addHeader(*_, name: []const u8, value: []const u8): !void {
        const k = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        errdefer { unsafe { _.alloc.free(v); } }
        try _.headers.append(_.alloc, MailtoHeader { name: k, value: v });
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (i of 0.._.headers.items.len) {
            if (std.ascii.eqlIgnoreCase(_.headers.items[i].name, name)) {
                return _.headers.items[i].value;
            }
        }
        return null;
    }

    pub fn subject(): ([]const u8)? { return _.getHeader("subject"); }
    pub fn body(): ([]const u8)? { return _.getHeader("body"); }
    pub fn cc(): ([]const u8)? { return _.getHeader("cc"); }
    pub fn bcc(): ([]const u8)? { return _.getHeader("bcc"); }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("mailto:");
        for (i of 0.._.to.items.len) {
            if (i > 0) try out.appendByte(',');
            try out.appendSlice(_.to.items[i]);
        }
        if (_.headers.items.len > 0) {
            try out.appendByte('?');
            for (i of 0.._.headers.items.len) {
                if (i > 0) try out.appendByte('&');
                const ek = try percentEncodeUnreserved(alloc, _.headers.items[i].name);
                defer { unsafe { alloc.free(ek); } }
                const ev = try percentEncodeUnreserved(alloc, _.headers.items[i].value);
                defer { unsafe { alloc.free(ev); } }
                try out.appendSlice(ek);
                try out.appendByte('=');
                try out.appendSlice(ev);
            }
        }
        return try out.toOwnedSlice();
    }
}
