// Magnet URI (`magnet:?xt=urn:...&dn=...&tr=...&xl=...`) parser and builder.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { formUrlDecode, formUrlEncode } from "./form_query.cp";

pub error MagnetError {
    NotMagnetScheme,
    MissingExactTopic,
    InvalidExactLength,
    OutOfMemory,
}

/// Parsed Magnet URI supporting `xt` (exact topic), `dn` (display name), `xl` (exact length),
/// `tr` (tracker URLs), `ws` (web seeds), and `kt` (keyword topics).
pub struct MagnetUri {
    pub alloc: std.mem.Allocator,
    pub exact_topics: std.ArrayListUnmanaged([]u8),
    pub display_name: ([]u8)?,
    pub exact_length: u64?,
    pub trackers: std.ArrayListUnmanaged([]u8),
    pub web_seeds: std.ArrayListUnmanaged([]u8),
    pub keywords: std.ArrayListUnmanaged([]u8),

    pub static fn init(alloc: std.mem.Allocator): MagnetUri {
        return MagnetUri {
            alloc: alloc,
            exact_topics: .empty,
            display_name: null,
            exact_length: null,
            trackers: .empty,
            web_seeds: .empty,
            keywords: .empty,
        };
    }

    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !MagnetUri {
        if (input.len < 8 || !std.ascii.eqlIgnoreCase(input[0..8], "magnet:?")) {
            return MagnetError.NotMagnetScheme;
        }
        let m = MagnetUri.init(alloc);
        errdefer m.deinit();

        const query = input[8..];
        let it = std.mem.splitScalar(u8, query, '&');
        while (part := it.next()) {
            if (part.len == 0) continue;
            const eq = std.mem.indexOfScalar(u8, part, '=') orelse continue;
            const k = part[0..eq];
            const v_raw = part[eq + 1 ..];
            const v = try formUrlDecode(alloc, v_raw);
            errdefer { unsafe { alloc.free(v); } }

            if (std.mem.eql(u8, k, "xt") || std.mem.startsWith(u8, k, "xt.")) {
                try m.exact_topics.append(alloc, v);
            } else if (std.mem.eql(u8, k, "dn")) {
                if (old := m.display_name) unsafe { alloc.free(old); }
                m.display_name = v;
            } else if (std.mem.eql(u8, k, "xl")) {
                const len_val = std.fmt.parseInt(u64, v, 10) catch {
                    unsafe { alloc.free(v); }
                    return MagnetError.InvalidExactLength;
                };
                unsafe { alloc.free(v); }
                m.exact_length = len_val;
            } else if (std.mem.eql(u8, k, "tr")) {
                try m.trackers.append(alloc, v);
            } else if (std.mem.eql(u8, k, "ws")) {
                try m.web_seeds.append(alloc, v);
            } else if (std.mem.eql(u8, k, "kt")) {
                try m.keywords.append(alloc, v);
            } else {
                unsafe { alloc.free(v); }
            }
        }

        if (m.exact_topics.items.len == 0) {
            return MagnetError.MissingExactTopic;
        }
        return m;
    }

    pub fn deinit(*_) {
        for (i of 0.._.exact_topics.items.len) unsafe { _.alloc.free(_.exact_topics.items[i]); }
        _.exact_topics.deinit(_.alloc);
        if (dn := _.display_name) unsafe { _.alloc.free(dn); }
        for (i of 0.._.trackers.items.len) unsafe { _.alloc.free(_.trackers.items[i]); }
        _.trackers.deinit(_.alloc);
        for (i of 0.._.web_seeds.items.len) unsafe { _.alloc.free(_.web_seeds.items[i]); }
        _.web_seeds.deinit(_.alloc);
        for (i of 0.._.keywords.items.len) unsafe { _.alloc.free(_.keywords.items[i]); }
        _.keywords.deinit(_.alloc);
    }

    /// Returns the BitTorrent info-hash (`urn:btih:<hash>`) if present in `exact_topics`.
    pub fn btihHash(): ([]const u8)? {
        for (i of 0.._.exact_topics.items.len) {
            const xt = _.exact_topics.items[i];
            if (xt.len > 9 && std.ascii.eqlIgnoreCase(xt[0..9], "urn:btih:")) {
                return xt[9..];
            }
        }
        return null;
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("magnet:?");
        let first = true;

        for (i of 0.._.exact_topics.items.len) {
            if (!first) try out.appendByte('&');
            first = false;
            try out.appendSlice("xt=");
            try out.appendSlice(_.exact_topics.items[i]);
        }
        if (dn := _.display_name) {
            if (!first) try out.appendByte('&');
            first = false;
            try out.appendSlice("dn=");
            const enc = try formUrlEncode(alloc, dn);
            defer { unsafe { alloc.free(enc); } }
            try out.appendSlice(enc);
        }
        if (xl := _.exact_length) {
            if (!first) try out.appendByte('&');
            first = false;
            let nbuf: [32]u8 = undefined;
            const ns = std.fmt.bufPrint(&nbuf, "xl={d}", .{xl}) catch unreachable;
            try out.appendSlice(ns);
        }
        for (i of 0.._.trackers.items.len) {
            if (!first) try out.appendByte('&');
            first = false;
            try out.appendSlice("tr=");
            const enc = try formUrlEncode(alloc, _.trackers.items[i]);
            defer { unsafe { alloc.free(enc); } }
            try out.appendSlice(enc);
        }
        return try out.toOwnedSlice();
    }
}
