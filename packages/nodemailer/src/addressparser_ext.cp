// packages/nodemailer/src/addressparser_ext.cp
// Extended RFC 5322 address normalization, Punycode IDNA encoding,
// deduplication, comment stripping, domain literal detection, and list formatting.

import { trim } from "cap:ascii";
import { ParsedAddress, parseAddresses, formatAddress, validateEmailAddress } from "./addressparser.cp";
import { punycodeToASCII, hasNonAscii } from "./punycode.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Normalize an email address: lowercase ASCII domain and Punycode-encode IDN domains.
pub fn normalizeEmailAddress(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    const cleaned = trim(raw);
    const at = std.mem.lastIndexOfScalar(u8, cleaned, '@') orelse return try unsafe { alloc.dupe(u8, cleaned) };
    const local = cleaned[0..at];
    const domain = cleaned[at + 1 ..];

    let norm_domain: []u8 = undefined;
    if (hasNonAscii(domain)) {
        norm_domain = try punycodeToASCII(alloc, domain);
    } else {
        norm_domain = try unsafe { alloc.alloc(u8, domain.len) };
        for (i of 0..domain.len) norm_domain[i] = std.ascii.toLower(domain[i]);
    }
    defer { unsafe { alloc.free(norm_domain); } }

    let out = OwnedBytes.init(alloc);
    try out.appendSlice(local);
    try out.appendByte('@');
    try out.appendSlice(norm_domain);
    return try out.toOwnedSlice();
}

/// Format a slice of ParsedAddress entries into a comma-separated RFC 5322 header value.
pub fn formatAddressList(alloc: std.mem.Allocator, addrs: []const ParsedAddress): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let idx: usize = 0;
    for (a of addrs) {
        if (idx > 0) try out.appendSlice(", ");
        if (a.group.items.len > 0) {
            try out.appendSlice(a.name);
            try out.appendSlice(": ");
            const inner = try formatAddressList(alloc, a.group.items);
            defer { unsafe { alloc.free(inner); } }
            try out.appendSlice(inner);
            try out.appendByte(';');
        } else {
            const single = try formatAddress(alloc, a.name, a.address);
            defer { unsafe { alloc.free(single); } }
            try out.appendSlice(single);
        }
        idx += 1;
    }
    return try out.toOwnedSlice();
}

/// Extract and deduplicate all email addresses across To, Cc, and Bcc headers.
pub fn extractUniqueRecipients(
    alloc: std.mem.Allocator,
    to_hdr: ([]const u8)?,
    cc_hdr: ([]const u8)?,
    bcc_hdr: ([]const u8)?,
): !std.ArrayList([]u8) {
    let out: std.ArrayList([]u8) = .empty;
    errdefer {
        for (r of out.items) unsafe { alloc.free(r); }
        out.deinit(alloc);
    }

    const headers: [3]([]const u8)? = [ to_hdr, cc_hdr, bcc_hdr ];
    for (h_opt of headers) {
        if (h := h_opt) {
            let parsed = try parseAddresses(alloc, h, true);
            defer {
                for (*a of parsed.items) a.deinit(alloc);
                parsed.deinit(alloc);
            }
            for (a of parsed.items) {
                if (a.address.len == 0) continue;
                const norm = try normalizeEmailAddress(alloc, a.address);
                errdefer { unsafe { alloc.free(norm); } }
                let exists = false;
                for (prev of out.items) {
                    if (std.ascii.eqlIgnoreCase(prev, norm)) {
                        exists = true;
                        break;
                    }
                }
                if (exists) {
                    unsafe { alloc.free(norm); }
                } else {
                    try out.append(alloc, norm);
                }
            }
        }
    }
    return out;
}

/// Check if an address uses an RFC 5321 domain literal (e.g. `user@[127.0.0.1]`).
pub fn isDomainLiteralAddress(addr: []const u8): bool {
    const at = std.mem.lastIndexOfScalar(u8, addr, '@') orelse return false;
    const dom = addr[at + 1 ..];
    return dom.len >= 2 and dom[0] == '[' and dom[dom.len - 1] == ']';
}

/// Strip RFC 5322 parenthesized comments from an address header while respecting quotes.
pub fn stripAddressComments(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let in_quote = false;
    let escaped = false;
    let comment_depth: usize = 0;

    for (c of input) {
        if (escaped) {
            if (comment_depth == 0) try out.append(alloc, c);
            escaped = false;
            continue;
        }
        if (c == '\\') {
            escaped = true;
            if (comment_depth == 0) try out.append(alloc, c);
            continue;
        }
        if (c == '"' and comment_depth == 0) {
            in_quote = !in_quote;
            try out.append(alloc, c);
            continue;
        }
        if (!in_quote) {
            if (c == '(') {
                comment_depth += 1;
                continue;
            }
            if (c == ')' and comment_depth > 0) {
                comment_depth -= 1;
                continue;
            }
        }
        if (comment_depth == 0) {
            try out.append(alloc, c);
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Partition a list of raw email addresses into valid and invalid slices.
pub const AddressValidationBatch = struct {
    valid: std.ArrayList([]u8),
    invalid: std.ArrayList([]u8),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (v of _.valid.items) unsafe { alloc.free(v); }
        _.valid.deinit(alloc);
        for (inv of _.invalid.items) unsafe { alloc.free(inv); }
        _.invalid.deinit(alloc);
    }
};

pub fn validateAddressBatch(alloc: std.mem.Allocator, list: []const []const u8): !AddressValidationBatch {
    let batch = AddressValidationBatch{ valid: .empty, invalid: .empty };
    errdefer batch.deinit(alloc);

    for (addr of list) {
        const trimmed = trim(addr);
        if (validateEmailAddress(trimmed)) {
            try batch.valid.append(alloc, try unsafe { alloc.dupe(u8, trimmed) });
        } else {
            try batch.invalid.append(alloc, try unsafe { alloc.dupe(u8, trimmed) });
        }
    }
    return batch;
}
