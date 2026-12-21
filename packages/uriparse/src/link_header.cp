// RFC 8288 Web Linking (`Link` HTTP header) parser, query helper, and formatter.
// Example: `<https://api.example.com/items?page=2>; rel="next"; title="Page 2", <...>; rel="last"`.
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub error LinkHeaderError {
    MissingOpenAngle,
    MissingCloseAngle,
    InvalidParameter,
    UnterminatedQuote,
    OutOfMemory,
}

/// A single parameter (`key=value`) attached to a Web Link entry.
pub struct LinkParam {
    pub key: []u8,
    pub value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
}

/// One parsed link entry `<target-uri>; param1=val1; param2="val2"`.
pub struct LinkEntry {
    pub alloc: std.mem.Allocator,
    pub target: []u8,
    pub params: std.ArrayListUnmanaged(LinkParam),

    pub static fn init(alloc: std.mem.Allocator, target: []const u8): !LinkEntry {
        return LinkEntry {
            alloc: alloc,
            target: try unsafe { alloc.dupe(u8, target) },
            params: .empty,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.target); }
        for (i of 0.._.params.items.len) {
            _.params.items[i].deinit(_.alloc);
        }
        _.params.deinit(_.alloc);
    }

    pub fn addParam(*_, key: []const u8, value: []const u8): !void {
        const k = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        errdefer { unsafe { _.alloc.free(v); } }
        try _.params.append(_.alloc, LinkParam { key: k, value: v });
    }

    pub fn getParam(key: []const u8): ([]const u8)? {
        for (i of 0.._.params.items.len) {
            if (std.ascii.eqlIgnoreCase(_.params.items[i].key, key)) {
                return _.params.items[i].value;
            }
        }
        return null;
    }

    pub fn rel(): ([]const u8)? { return _.getParam("rel"); }
    pub fn title(): ([]const u8)? { return _.getParam("title"); }
    pub fn mediaType(): ([]const u8)? { return _.getParam("type"); }
    pub fn hreflang(): ([]const u8)? { return _.getParam("hreflang"); }

    pub fn hasRel(expected: []const u8): bool {
        const r = _.rel() orelse return false;
        let it = std.mem.tokenizeAny(u8, r, " \t");
        while (tok := it.next()) {
            if (std.ascii.eqlIgnoreCase(tok, expected)) return true;
        }
        return false;
    }

    pub fn writeTo(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        try out.append(alloc, '<');
        try out.appendSlice(alloc, _.target);
        try out.append(alloc, '>');
        for (i of 0.._.params.items.len) {
            try out.appendSlice(alloc, "; ");
            try out.appendSlice(alloc, _.params.items[i].key);
            try out.appendSlice(alloc, "=\"");
            const val = _.params.items[i].value;
            for (j of 0..val.len) {
                if (val[j] == '"' || val[j] == '\\') {
                    try out.append(alloc, '\\');
                }
                try out.append(alloc, val[j]);
            }
            try out.append(alloc, '"');
        }
    }
}

/// Collection of parsed RFC 8288 `Link` header entries.
pub struct LinkHeader {
    pub alloc: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(LinkEntry),

    pub static fn init(alloc: std.mem.Allocator): LinkHeader {
        return LinkHeader { alloc: alloc, entries: .empty };
    }

    pub fn deinit(*_) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit();
        }
        _.entries.deinit(_.alloc);
    }

    pub fn len(): usize { return _.entries.items.len; }
    pub fn isEmpty(): bool { return _.entries.items.len == 0; }

    /// Finds the first link target URI whose `rel` attribute contains `rel_name`.
    pub fn findByRel(rel_name: []const u8): ([]const u8)? {
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].hasRel(rel_name)) {
                return _.entries.items[i].target;
            }
        }
        return null;
    }

    /// Parses an RFC 8288 `Link` header value containing one or more comma-separated links.
    pub static fn parse(alloc: std.mem.Allocator, input: []const u8): !LinkHeader {
        let header = LinkHeader.init(alloc);
        errdefer header.deinit();

        let i: usize = 0;
        while (i < input.len) {
            while (i < input.len && (input[i] == ' ' || input[i] == '\t' || input[i] == ',')) {
                i += 1;
            }
            if (i >= input.len) break;
            if (input[i] != '<') return LinkHeaderError.MissingOpenAngle;
            i += 1;
            const close = std.mem.indexOfScalarPos(u8, input, i, '>') orelse return LinkHeaderError.MissingCloseAngle;
            let entry = try LinkEntry.init(alloc, input[i..close]);
            errdefer entry.deinit();
            i = close + 1;

            // Parse `; key=val` parameters until `,` or end of input
            while (i < input.len) {
                while (i < input.len && (input[i] == ' ' || input[i] == '\t')) i += 1;
                if (i >= input.len || input[i] == ',') break;
                if (input[i] != ';') return LinkHeaderError.InvalidParameter;
                i += 1;
                while (i < input.len && (input[i] == ' ' || input[i] == '\t')) i += 1;
                const k_start = i;
                while (i < input.len && input[i] != '=' && input[i] != ';' && input[i] != ',') i += 1;
                const key = std.mem.trim(u8, input[k_start..i], " \t");
                if (key.len == 0) return LinkHeaderError.InvalidParameter;

                if (i >= input.len || input[i] != '=') {
                    try entry.addParam(key, "");
                    continue;
                }
                i += 1;
                while (i < input.len && (input[i] == ' ' || input[i] == '\t')) i += 1;

                if (i < input.len && input[i] == '"') {
                    i += 1;
                    let val_buf = OwnedBytes.init(alloc);
                    let closed = false;
                    while (i < input.len) {
                        if (input[i] == '\\' && i + 1 < input.len) {
                            try val_buf.appendByte(input[i + 1]);
                            i += 2;
                        } else if (input[i] == '"') {
                            i += 1;
                            closed = true;
                            break;
                        } else {
                            try val_buf.appendByte(input[i]);
                            i += 1;
                        }
                    }
                    if (!closed) return LinkHeaderError.UnterminatedQuote;
                    try entry.addParam(key, val_buf.items);
                } else {
                    const v_start = i;
                    while (i < input.len && input[i] != ';' && input[i] != ',') i += 1;
                    const val = std.mem.trim(u8, input[v_start..i], " \t");
                    try entry.addParam(key, val);
                }
            }
            try header.entries.append(alloc, entry);
        }
        return header;
    }

    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        for (i of 0.._.entries.items.len) {
            if (i > 0) try out.appendSlice(alloc, ", ");
            try _.entries.items[i].writeTo(&out, alloc);
        }
        return try out.toOwnedSlice(alloc);
    }
}
