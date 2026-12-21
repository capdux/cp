// packages/nodemailer/src/mime_node.cp
// RFC 5322 / RFC 2045 MimeNode tree builder: headers, boundaries, multipart
// composition, transfer encoding selection, envelope extraction, and raw
// MIME message serialization migrated from nodemailer@10.6.4.

import {
    qpEncodeAndWrap,
    base64EncodeAndWrap,
    normalizeLineEndingsWindows,
} from "./encoding_codecs.cp";
import {
    isPlainText,
    hasLongerLines,
    encodeMimeWords,
    foldHeaderLines,
    normalizeHeaderKey,
} from "./mime_funcs.cp";
import { parseAddresses, formatAddress } from "./addressparser.cp";
import { detectMimeType } from "./mime_types.cp";

const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

pub const MimeHeader = struct {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
};

pub const MimeEnvelope = struct {
    from: []u8,
    to: std.ArrayList([]u8),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.from); }
        for (r of _.to.items) unsafe { alloc.free(r); }
        _.to.deinit(alloc);
    }
};

pub const TransferEncoding = enum(u8) {
    bit7 = 0,
    bit8 = 1,
    quoted_printable = 2,
    base64 = 3,

    pub fn headerValue(): []const u8 {
        return switch (_) {
            .bit7 => "7bit",
            .bit8 => "8bit",
            .quoted_printable => "quoted-printable",
            .base64 => "base64",
        };
    }
};

pub fn generateBoundary(alloc: std.mem.Allocator, seed: u64): ![]u8 {
    const hex = "0123456789ABCDEF";
    let state: u64 = seed ^ 0x4D494D45_2045;
    if (state == 0) state = 0x123456789ABCDEF0;
    let out = OwnedBytes.init(alloc);
    try out.appendSlice("--_NmP-");
    for (i of 0..16) {
        * = i;
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        try out.appendByte(hex[usize(state & 0x0F)]);
    }
    try out.appendSlice("-Part_1");
    return try out.toOwnedSlice();
}

pub fn generateMessageId(alloc: std.mem.Allocator, domain: []const u8, seed: u64): ![]u8 {
    const hex = "0123456789abcdef";
    let state: u64 = seed ^ 0x5322_CAFE_BABE;
    if (state == 0) state = 0xFEEDFACECAFEBABE;
    let out = OwnedBytes.init(alloc);
    try out.appendByte('<');
    for (i of 0..32) {
        if (i == 8 or i == 12 or i == 16 or i == 20) try out.appendByte('-');
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        try out.appendByte(hex[usize(state & 0x0F)]);
    }
    try out.appendByte('@');
    try out.appendSlice(if (domain.len > 0) domain else "localhost");
    try out.appendByte('>');
    return try out.toOwnedSlice();
}

pub struct MimeNode {
    alloc: std.mem.Allocator,
    content_type: []u8,
    filename: ([]u8)? = null,
    boundary: ([]u8)? = null,
    headers: std.ArrayList(MimeHeader),
    content: []u8,
    child_nodes: std.ArrayList(*MimeNode),
    is_multipart: bool = false,
    text_encoding: TransferEncoding? = null,
    date_header: ([]u8)? = null,
    boundary_seed: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator, content_type: []const u8, filename: ([]const u8)?): !MimeNode {
        const ct_raw = if (content_type.len > 0)
            content_type
        else if (fn_name := filename)
            detectMimeType(fn_name)
        else
            "application/octet-stream";

        const is_mp = std.mem.startsWith(u8, ct_raw, "multipart/");
        let boundary: ([]u8)? = null;
        if (is_mp) {
            boundary = try generateBoundary(alloc, 0xA1B2C3D4);
        }
        errdefer if (b := boundary) unsafe { alloc.free(b); }

        const dup_ct = try unsafe { alloc.dupe(u8, ct_raw) };
        errdefer { unsafe { alloc.free(dup_ct); } }
        const dup_fn: ([]u8)? = if (fn_name := filename) try unsafe { alloc.dupe(u8, fn_name) } else null;
        errdefer if (f := dup_fn) unsafe { alloc.free(f); }

        let node = MimeNode{
            alloc: alloc,
            content_type: dup_ct,
            filename: dup_fn,
            boundary: boundary,
            headers: .empty,
            content: try unsafe { alloc.dupe(u8, "") },
            child_nodes: .empty,
            is_multipart: is_mp,
            text_encoding: null,
            date_header: null,
            boundary_seed: 1,
        };
        try node.setHeader("Content-Type", ct_raw);
        return node;
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.content_type); }
        if (f := _.filename) unsafe { _.alloc.free(f); }
        if (b := _.boundary) unsafe { _.alloc.free(b); }
        for (*h of _.headers.items) h.deinit(_.alloc);
        _.headers.deinit(_.alloc);
        unsafe { _.alloc.free(_.content); }
        for (c of _.child_nodes.items) {
            c.deinit();
            unsafe { _.alloc.destroy(c); }
        }
        _.child_nodes.deinit(_.alloc);
        if (d := _.date_header) unsafe { _.alloc.free(d); }
    }

    pub fn createChild(*_, content_type: []const u8, filename: ([]const u8)?): !*MimeNode {
        let child = try unsafe { _.alloc.create(MimeNode) };
        errdefer { unsafe { _.alloc.destroy(child); } }
        child.* = try MimeNode.init(_.alloc, content_type, filename);
        if (child.is_multipart) {
            _.boundary_seed += 1;
            if (old := child.boundary) unsafe { _.alloc.free(old); }
            child.boundary = try generateBoundary(_.alloc, _.boundary_seed * 0x9E3779B9);
        }
        try _.child_nodes.append(_.alloc, child);
        return child;
    }

    pub fn setHeader(*_, key: []const u8, value: []const u8): !void {
        const norm_key = try normalizeHeaderKey(_.alloc, key);
        errdefer { unsafe { _.alloc.free(norm_key); } }
        for (*h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.key, norm_key)) {
                unsafe { _.alloc.free(h.value); }
                h.value = try unsafe { _.alloc.dupe(u8, value) };
                unsafe { _.alloc.free(norm_key); }
                return;
            }
        }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        try _.headers.append(_.alloc, .{ key: norm_key, value: v });
    }

    pub fn addHeader(*_, key: []const u8, value: []const u8): !void {
        const norm_key = try normalizeHeaderKey(_.alloc, key);
        errdefer { unsafe { _.alloc.free(norm_key); } }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        try _.headers.append(_.alloc, .{ key: norm_key, value: v });
    }

    pub fn getHeader(key: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.key, key)) return h.value;
        }
        return null;
    }

    pub fn removeHeader(*_, key: []const u8): bool {
        let i: usize = 0;
        while (i < _.headers.items.len) {
            if (std.ascii.eqlIgnoreCase(_.headers.items[i].key, key)) {
                _.headers.items[i].deinit(_.alloc);
                * = _.headers.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn setContent(*_, data: []const u8): !void {
        const dup = try unsafe { _.alloc.dupe(u8, data) };
        unsafe { _.alloc.free(_.content); }
        _.content = dup;
    }

    pub fn selectTransferEncoding(): TransferEncoding {
        if (te := _.text_encoding) return te;
        if (_.is_multipart) return .bit7;
        const is_text = std.mem.startsWith(u8, _.content_type, "text/") or
            std.mem.eql(u8, _.content_type, "application/json");
        if (!is_text) return .base64;
        if (isPlainText(_.content) and !hasLongerLines(_.content, 998)) {
            return .bit7;
        }
        return .quoted_printable;
    }

    pub fn getEnvelope(alloc: std.mem.Allocator): !MimeEnvelope {
        let from_addr = try unsafe { alloc.dupe(u8, "") };
        errdefer { unsafe { alloc.free(from_addr); } }
        let to_list = ManagedVec<[]u8>.init(alloc);
        errdefer {
            for (r of to_list.items) unsafe { alloc.free(r); }
            to_list.deinit();
        }

        if (from_hdr := _.getHeader("From")) {
            let parsed = try parseAddresses(alloc, from_hdr, true);
            defer {
                for (*a of parsed.items) a.deinit(alloc);
                parsed.deinit(alloc);
            }
            if (parsed.items.len > 0 and parsed.items[0].address.len > 0) {
                unsafe { alloc.free(from_addr); }
                from_addr = try unsafe { alloc.dupe(u8, parsed.items[0].address) };
            }
        }

        const rcpt_headers: [3][]const u8 = [ "To", "Cc", "Bcc" ];
        for (hname of rcpt_headers) {
            if (hval := _.getHeader(hname)) {
                let parsed = try parseAddresses(alloc, hval, true);
                defer {
                    for (*a of parsed.items) a.deinit(alloc);
                    parsed.deinit(alloc);
                }
                for (a of parsed.items) {
                    if (a.address.len > 0) {
                        try to_list.push(try unsafe { alloc.dupe(u8, a.address) });
                    }
                }
            }
        }

        return .{ from: from_addr, to: to_list };
    }

    pub fn buildHeaders(alloc: std.mem.Allocator, is_root: bool): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        if (is_root) {
            if (_.getHeader("MIME-Version") == null) {
                try out.appendSlice(alloc, "MIME-Version: 1.0\r\n");
            }
            if (_.getHeader("Message-Id") == null) {
                const mid = try generateMessageId(alloc, "localhost", 0xABCDEF01);
                defer { unsafe { alloc.free(mid); } }
                try out.appendSlice(alloc, "Message-ID: ");
                try out.appendSlice(alloc, mid);
                try out.appendSlice(alloc, "\r\n");
            }
        }

        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.key, "Bcc")) continue; // Never emit Bcc in wire headers
            if (std.ascii.eqlIgnoreCase(h.key, "Content-Type")) {
                try out.appendSlice(alloc, "Content-Type: ");
                try out.appendSlice(alloc, h.value);
                if (_.is_multipart) {
                    if (b := _.boundary) {
                        if (std.mem.indexOf(u8, h.value, "boundary=") == null) {
                            try out.appendSlice(alloc, "; boundary=\"");
                            try out.appendSlice(alloc, b);
                            try out.append(alloc, '"');
                        }
                    }
                } else if (std.mem.startsWith(u8, _.content_type, "text/")) {
                    if (std.mem.indexOf(u8, h.value, "charset=") == null) {
                        try out.appendSlice(alloc, "; charset=utf-8");
                    }
                }
                if (fname := _.filename) {
                    if (std.mem.indexOf(u8, h.value, "name=") == null) {
                        try out.appendSlice(alloc, "; name=\"");
                        try out.appendSlice(alloc, fname);
                        try out.append(alloc, '"');
                    }
                }
                try out.appendSlice(alloc, "\r\n");
                continue;
            }

            const encoded_val = try encodeMimeWords(alloc, h.value, .Q, 52);
            defer { unsafe { alloc.free(encoded_val); } }
            let line = OwnedBytes.init(alloc);
            try line.appendSlice(h.key);
            try line.appendSlice(": ");
            try line.appendSlice(encoded_val);
            const folded = try foldHeaderLines(alloc, line.items, 76, false);
            defer { unsafe { alloc.free(folded); } }
            try out.appendSlice(alloc, folded);
            try out.appendSlice(alloc, "\r\n");
        }

        if (!_.is_multipart and _.getHeader("Content-Transfer-Encoding") == null) {
            const te = _.selectTransferEncoding();
            try out.appendSlice(alloc, "Content-Transfer-Encoding: ");
            try out.appendSlice(alloc, te.headerValue());
            try out.appendSlice(alloc, "\r\n");
        }

        if (fname := _.filename) {
            if (_.getHeader("Content-Disposition") == null) {
                try out.appendSlice(alloc, "Content-Disposition: attachment; filename=\"");
                try out.appendSlice(alloc, fname);
                try out.appendSlice(alloc, "\"\r\n");
            }
        }

        return try out.toOwnedSlice(alloc);
    }

    pub fn build(alloc: std.mem.Allocator): ![]u8 {
        return try _.buildInternal(alloc, true);
    }

    fn buildInternal(alloc: std.mem.Allocator, is_root: bool): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        const hdrs = try _.buildHeaders(alloc, is_root);
        defer { unsafe { alloc.free(hdrs); } }
        try out.appendSlice(alloc, hdrs);
        try out.appendSlice(alloc, "\r\n");

        if (_.is_multipart) {
            const bnd = _.boundary orelse "--_NmP-default";
            for (child of _.child_nodes.items) {
                try out.appendSlice(alloc, "--");
                try out.appendSlice(alloc, bnd);
                try out.appendSlice(alloc, "\r\n");
                const child_raw = try child.buildInternal(alloc, false);
                defer { unsafe { alloc.free(child_raw); } }
                try out.appendSlice(alloc, child_raw);
                if (child_raw.len == 0 or child_raw[child_raw.len - 1] != '\n') {
                    try out.appendSlice(alloc, "\r\n");
                }
            }
            try out.appendSlice(alloc, "--");
            try out.appendSlice(alloc, bnd);
            try out.appendSlice(alloc, "--\r\n");
        } else {
            const te = _.selectTransferEncoding();
            switch (te) {
                .bit7, .bit8 => {
                    const norm = try normalizeLineEndingsWindows(alloc, _.content);
                    defer { unsafe { alloc.free(norm); } }
                    try out.appendSlice(alloc, norm);
                },
                .quoted_printable => {
                    const enc = try qpEncodeAndWrap(alloc, _.content, 76);
                    defer { unsafe { alloc.free(enc); } }
                    try out.appendSlice(alloc, enc);
                },
                .base64 => {
                    const enc = try base64EncodeAndWrap(alloc, _.content, 76);
                    defer { unsafe { alloc.free(enc); } }
                    try out.appendSlice(alloc, enc);
                },
            }
            if (out.items.len < 2 or out.items[out.items.len - 1] != '\n') {
                try out.appendSlice(alloc, "\r\n");
            }
        }
        return try out.toOwnedSlice(alloc);
    }
}
