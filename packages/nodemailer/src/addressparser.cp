// packages/nodemailer/src/addressparser.cp
// RFC 5322 email address tokenizer & parser (groups, comments, quoted strings,
// display names, angle-addr, flattening, formatting) migrated from nodemailer@10.6.4.

import { trim } from "cap:ascii";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const AddressTokenKind = enum(u8) {
    operator = 0,
    text = 1,
};

pub const AddressToken = struct {
    kind: AddressTokenKind,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.value); }
    }
};

pub const ParsedAddress = struct {
    name: []u8,
    address: []u8,
    group: std.ArrayList(ParsedAddress),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.address); }
        for (*g of _.group.items) g.deinit(alloc);
        _.group.deinit(alloc);
    }

    pub fn isGroup(): bool {
        return _.group.items.len > 0 or (_.address.len == 0 and _.name.len > 0);
    }
};

pub const TokenizerState = enum(u8) {
    normal = 0,
    escaped = 1,
    quoted = 2,
    comment = 3,
};

/// Tokenize an RFC 5322 address list string into operator & text tokens.
pub fn tokenizeAddresses(alloc: std.mem.Allocator, input: []const u8): !std.ArrayList(AddressToken) {
    let tokens: std.ArrayList(AddressToken) = .empty;
    errdefer {
        for (*t of tokens.items) t.deinit(alloc);
        tokens.deinit(alloc);
    }

    let current: std.ArrayList(u8) = .empty;
    defer current.deinit(alloc);

    let state: TokenizerState = .normal;
    let prev_state: TokenizerState = .normal;
    let comment_depth: usize = 0;

    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        i += 1;

        switch (state) {
            .escaped => {
                if (prev_state != .comment) {
                    try current.append(alloc, ch);
                }
                state = prev_state;
            },
            .quoted => {
                if (ch == '\\') {
                    prev_state = .quoted;
                    state = .escaped;
                } else if (ch == '"') {
                    state = .normal;
                } else {
                    try current.append(alloc, ch);
                }
            },
            .comment => {
                if (ch == '\\') {
                    prev_state = .comment;
                    state = .escaped;
                } else if (ch == '(') {
                    comment_depth += 1;
                } else if (ch == ')') {
                    if (comment_depth > 0) comment_depth -= 1;
                    if (comment_depth == 0) {
                        // Emit comment as operator-delimited hint if non-empty
                        state = .normal;
                    }
                }
            },
            .normal => {
                if (ch == '\\') {
                    prev_state = .normal;
                    state = .escaped;
                } else if (ch == '"') {
                    state = .quoted;
                } else if (ch == '(') {
                    comment_depth = 1;
                    state = .comment;
                } else if (ch == ',' or ch == ';' or ch == ':' or ch == '<' or ch == '>') {
                    const flushed = trim(current.items);
                    if (flushed.len > 0) {
                        try tokens.append(alloc, .{
                            kind: .text,
                            value: try unsafe { alloc.dupe(u8, flushed) },
                        });
                    }
                    current.clearRetainingCapacity();
                    const op_slice: [1]u8 = [ch];
                    try tokens.append(alloc, .{
                        kind: .operator,
                        value: try unsafe { alloc.dupe(u8, op_slice[0..]) },
                    });
                } else {
                    try current.append(alloc, ch);
                }
            },
        }
    }

    const tail = trim(current.items);
    if (tail.len > 0) {
        try tokens.append(alloc, .{
            kind: .text,
            value: try unsafe { alloc.dupe(u8, tail) },
        });
    }
    return tokens;
}

/// Parse an RFC 5322 address header into structured ParsedAddress entries (supporting groups).
pub fn parseAddresses(alloc: std.mem.Allocator, input: []const u8, flatten: bool): !std.ArrayList(ParsedAddress) {
    let tokens = try tokenizeAddresses(alloc, input);
    defer {
        for (*t of tokens.items) t.deinit(alloc);
        tokens.deinit(alloc);
    }

    let result: std.ArrayList(ParsedAddress) = .empty;
    errdefer {
        for (*a of result.items) a.deinit(alloc);
        result.deinit(alloc);
    }

    let seg: std.ArrayList(AddressToken) = .empty;
    defer seg.deinit(alloc);

    let in_group = false;
    let group_name: ([]u8)? = null;
    defer if (gn := group_name) unsafe { alloc.free(gn); }
    let group_members: std.ArrayList(ParsedAddress) = .empty;
    defer {
        for (*m of group_members.items) m.deinit(alloc);
        group_members.deinit(alloc);
    }

    for (tok of tokens.items) {
        if (tok.kind == .operator and tok.value.len == 1) {
            const op = tok.value[0];
            if (op == ':' and !in_group) {
                // Start of group
                const gname = try joinSegmentText(alloc, seg.items);
                if (old := group_name) unsafe { alloc.free(old); }
                group_name = gname;
                seg.clearRetainingCapacity();
                in_group = true;
                continue;
            }
            if (op == ';') {
                if (seg.items.len > 0) {
                    if (parsed := try parseSingleSegment(alloc, seg.items)) {
                        if (in_group) {
                            try group_members.append(alloc, parsed);
                        } else {
                            try result.append(alloc, parsed);
                        }
                    }
                    seg.clearRetainingCapacity();
                }
                if (in_group) {
                    if (flatten) {
                        for (m of group_members.items) {
                            try result.append(alloc, m);
                        }
                        group_members.clearRetainingCapacity();
                    } else {
                        let members_moved = group_members;
                        group_members = .empty;
                        const gname_owned = if (gn := group_name) try unsafe { alloc.dupe(u8, gn) } else try unsafe { alloc.dupe(u8, "") };
                        try result.append(alloc, .{
                            name: gname_owned,
                            address: try unsafe { alloc.dupe(u8, "") },
                            group: members_moved,
                        });
                    }
                    in_group = false;
                }
                continue;
            }
            if (op == ',') {
                if (seg.items.len > 0) {
                    if (parsed := try parseSingleSegment(alloc, seg.items)) {
                        if (in_group) {
                            try group_members.append(alloc, parsed);
                        } else {
                            try result.append(alloc, parsed);
                        }
                    }
                    seg.clearRetainingCapacity();
                }
                continue;
            }
        }
        try seg.append(alloc, tok);
    }

    if (seg.items.len > 0) {
        if (parsed := try parseSingleSegment(alloc, seg.items)) {
            if (in_group) {
                try group_members.append(alloc, parsed);
            } else {
                try result.append(alloc, parsed);
            }
        }
    }

    if (in_group) {
        if (flatten) {
            for (m of group_members.items) try result.append(alloc, m);
            group_members.clearRetainingCapacity();
        } else {
            let members_moved = group_members;
            group_members = .empty;
            const gname_owned = if (gn := group_name) try unsafe { alloc.dupe(u8, gn) } else try unsafe { alloc.dupe(u8, "") };
            try result.append(alloc, .{
                name: gname_owned,
                address: try unsafe { alloc.dupe(u8, "") },
                group: members_moved,
            });
        }
    }

    return result;
}

fn joinSegmentText(alloc: std.mem.Allocator, seg: []const AddressToken): ![]u8 {
    let out = OwnedBytes.init(alloc);
    for (t of seg) {
        if (t.kind == .text) {
            if (out.items.len > 0) try out.appendByte(' ');
            try out.appendSlice(t.value);
        }
    }
    return try out.toOwnedSlice();
}

fn parseSingleSegment(alloc: std.mem.Allocator, seg: []const AddressToken): !ParsedAddress? {
    let name_buf = OwnedBytes.init(alloc);
    let addr_buf = OwnedBytes.init(alloc);

    let in_angle = false;
    let found_angle = false;

    for (tok of seg) {
        if (tok.kind == .operator and tok.value.len == 1) {
            if (tok.value[0] == '<') {
                in_angle = true;
                found_angle = true;
                continue;
            }
            if (tok.value[0] == '>') {
                in_angle = false;
                continue;
            }
        }
        if (tok.kind == .text) {
            if (in_angle) {
                try addr_buf.appendSlice(tok.value);
            } else if (!found_angle and std.mem.indexOfScalar(u8, tok.value, '@') != null) {
                // Bare email address possibly mixed with name words
                let it = std.mem.splitScalar(u8, tok.value, ' ');
                while (word := it.next()) {
                    const w = trim(word);
                    if (w.len == 0) continue;
                    if (std.mem.indexOfScalar(u8, w, '@') != null and addr_buf.items.len == 0) {
                        try addr_buf.appendSlice(w);
                    } else {
                        if (name_buf.items.len > 0) try name_buf.appendByte(' ');
                        try name_buf.appendSlice(w);
                    }
                }
            } else {
                if (name_buf.items.len > 0) try name_buf.appendByte(' ');
                try name_buf.appendSlice(tok.value);
            }
        }
    }

    const name_clean = trim(name_buf.items);
    const addr_clean = trim(addr_buf.items);
    if (name_clean.len == 0 and addr_clean.len == 0) return null;

    const dup_name = try unsafe { alloc.dupe(u8, name_clean) };
    errdefer { unsafe { alloc.free(dup_name); } }
    const dup_addr = try unsafe { alloc.dupe(u8, addr_clean) };
    return .{
        name: dup_name,
        address: dup_addr,
        group: .empty,
    };
}

pub fn formatAddress(alloc: std.mem.Allocator, name: []const u8, address: []const u8): ![]u8 {
    if (name.len == 0) return try unsafe { alloc.dupe(u8, address) };
    let needs_quote = false;
    for (c of name) {
        if (c == ',' or c == ';' or c == ':' or c == '<' or c == '>' or c == '"' or c == '\\' or c == '.' or c == '@') {
            needs_quote = true;
            break;
        }
    }
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    if (needs_quote) {
        try out.append(alloc, '"');
        for (c of name) {
            if (c == '"' or c == '\\') try out.append(alloc, '\\');
            try out.append(alloc, c);
        }
        try out.append(alloc, '"');
    } else {
        try out.appendSlice(alloc, name);
    }
    try out.appendSlice(alloc, " <");
    try out.appendSlice(alloc, address);
    try out.append(alloc, '>');
    return try out.toOwnedSlice(alloc);
}

pub fn validateEmailAddress(addr: []const u8): bool {
    if (addr.len < 3 or addr.len > 254) return false;
    if (std.mem.indexOfAny(u8, addr, "\r\n \t") != null) return false;
    const at = std.mem.indexOfScalar(u8, addr, '@') orelse return false;
    if (at == 0 or at + 1 >= addr.len) return false;
    if (std.mem.indexOfScalarPos(u8, addr, at + 1, '@') != null) return false;
    const domain = addr[at + 1 ..];
    if (domain[0] == '.' or domain[domain.len - 1] == '.') return false;
    return true;
}

pub fn extractEmailDomain(addr: []const u8): ([]const u8)? {
    const at = std.mem.lastIndexOfScalar(u8, addr, '@') orelse return null;
    if (at + 1 >= addr.len) return null;
    return addr[at + 1 ..];
}
