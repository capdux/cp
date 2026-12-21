// RFC 8941 Structured Field Values for HTTP (Items, Parameters, Lists, Dictionaries).
// Supports Integer, Decimal, String, Token, Boolean, and Byte Sequence bare items,
// plus full RFC 8941 serialization and parsing.

import { isAlpha, isAlnum, isDigit } from "cap:ascii";
import { encodeAlloc, decodeAlloc, Base64Variant } from "cap:base64";
import { trimOws } from "./parse_utils.cp";

const std = @import("std");

// ============================================================================
// RFC 8941 Bare Item Types
// ============================================================================

/// Kind of RFC 8941 bare item.
pub enum SfBareKind {
    Integer,
    Decimal,
    String,
    Token,
    Boolean,
    ByteSeq,
}

/// A single RFC 8941 bare item (`sf-integer`, `sf-decimal`, `sf-string`, `sf-token`,
/// `sf-boolean`, or `sf-binary`).
pub struct SfBareItem {
    pub kind: SfBareKind,
    pub int_val: i64,
    pub dec_val: f64,
    pub bool_val: bool,
    pub bytes_val: ([]u8)?,
    pub allocator: std.mem.Allocator?,

    pub static fn integer(v: i64): SfBareItem {
        return SfBareItem {
            kind: SfBareKind.Integer,
            int_val: v,
            dec_val: 0.0,
            bool_val: false,
            bytes_val: null,
            allocator: null,
        };
    }

    pub static fn decimal(v: f64): SfBareItem {
        return SfBareItem {
            kind: SfBareKind.Decimal,
            int_val: 0,
            dec_val: v,
            bool_val: false,
            bytes_val: null,
            allocator: null,
        };
    }

    pub static fn boolean(v: bool): SfBareItem {
        return SfBareItem {
            kind: SfBareKind.Boolean,
            int_val: 0,
            dec_val: 0.0,
            bool_val: v,
            bytes_val: null,
            allocator: null,
        };
    }

    pub static fn strItem(allocator: std.mem.Allocator, s: []const u8): !SfBareItem {
        const dup = try unsafe { allocator.dupe(u8, s) };
        return SfBareItem {
            kind: SfBareKind.String,
            int_val: 0,
            dec_val: 0.0,
            bool_val: false,
            bytes_val: dup,
            allocator: allocator,
        };
    }

    pub static fn token(allocator: std.mem.Allocator, t: []const u8): !SfBareItem {
        const dup = try unsafe { allocator.dupe(u8, t) };
        return SfBareItem {
            kind: SfBareKind.Token,
            int_val: 0,
            dec_val: 0.0,
            bool_val: false,
            bytes_val: dup,
            allocator: allocator,
        };
    }

    pub static fn byteSeq(allocator: std.mem.Allocator, b: []const u8): !SfBareItem {
        const dup = try unsafe { allocator.dupe(u8, b) };
        return SfBareItem {
            kind: SfBareKind.ByteSeq,
            int_val: 0,
            dec_val: 0.0,
            bool_val: false,
            bytes_val: dup,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        if (_.bytes_val != null && _.allocator != null) {
            _.allocator.?.free(_.bytes_val.?);
            _.bytes_val = null;
        }
    }

    pub fn asSlice(): []const u8 {
        if (_.bytes_val != null) return _.bytes_val.?;
        return "";
    }

    /// Serialize this bare item per RFC 8941 Section 4.1.
    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        switch (_.kind) {
            SfBareKind.Integer => {
                let buf: [32]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "{d}", .{_.int_val}) catch return error.OutOfMemory;
                try out.appendSlice(allocator, s);
            },
            SfBareKind.Decimal => {
                let buf: [48]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "{d:.3}", .{_.dec_val}) catch return error.OutOfMemory;
                // Trim trailing zeroes after decimal point, keeping at least one digit after '.'
                let end = s.len;
                while (end > 2 && s[end - 1] == '0' && s[end - 2] != '.') {
                    end -= 1;
                }
                try out.appendSlice(allocator, s[0..end]);
            },
            SfBareKind.Boolean => {
                try out.appendSlice(allocator, if (_.bool_val) "?1" else "?0");
            },
            SfBareKind.Token => {
                try out.appendSlice(allocator, _.asSlice());
            },
            SfBareKind.String => {
                try out.append(allocator, '"');
                const s = _.asSlice();
                let i: usize = 0;
                while (i < s.len) {
                    if (s[i] == '"' || s[i] == '\\') try out.append(allocator, '\\');
                    try out.append(allocator, s[i]);
                    i += 1;
                }
                try out.append(allocator, '"');
            },
            SfBareKind.ByteSeq => {
                const encoded = try encodeAlloc(allocator, _.asSlice(), Base64Variant.Standard);
                defer { unsafe { allocator.free(encoded); } }
                try out.append(allocator, ':');
                try out.appendSlice(allocator, encoded);
                try out.append(allocator, ':');
            },
        }
    }
}

// ============================================================================
// SfParam & SfItem (Bare Item + Ordered Parameters)
// ============================================================================

/// A single `;key=value` parameter on an RFC 8941 Item.
pub struct SfParam {
    pub key: []u8,
    pub value: SfBareItem,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        _.value.deinit();
    }
}

/// An RFC 8941 Structured Field Item (`bare-item` + optional parameters).
pub struct SfItem {
    pub bare: SfBareItem,
    pub params: std.ArrayList(SfParam),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, bare: SfBareItem): SfItem {
        return SfItem {
            bare: bare,
            params: std.ArrayList(SfParam).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.bare.deinit();
        let i: usize = 0;
        while (i < _.params.items.len) {
            _.params.items[i].deinit(_.allocator);
            i += 1;
        }
        _.params.deinit(_.allocator);
    }

    pub fn setParam(*_, key: []const u8, val: SfBareItem): !void {
        let i: usize = 0;
        while (i < _.params.items.len) {
            if (std.mem.eql(u8, _.params.items[i].key, key)) {
                _.params.items[i].value.deinit();
                _.params.items[i].value = val;
                return;
            }
            i += 1;
        }
        const k = try unsafe { _.allocator.dupe(u8, key) };
        try _.params.append(_.allocator, SfParam { key: k, value: val });
    }

    pub fn getParam(*_, key: []const u8): (*const SfBareItem)? {
        let i: usize = 0;
        while (i < _.params.items.len) {
            if (std.mem.eql(u8, _.params.items[i].key, key)) {
                return &_.params.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try _.bare.writeTo(allocator, out);
        let i: usize = 0;
        while (i < _.params.items.len) {
            try out.append(allocator, ';');
            try out.appendSlice(allocator, _.params.items[i].key);
            const pval = _.params.items[i].value;
            // RFC 8941 Section 4.1.1.2: omit `=?1` for boolean true parameters
            if (!(pval.kind == SfBareKind.Boolean && pval.bool_val)) {
                try out.append(allocator, '=');
                try pval.writeTo(allocator, out);
            }
            i += 1;
        }
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try _.writeTo(allocator, &out);
        return out.toOwnedSlice(allocator);
    }
}

// ============================================================================
// RFC 8941 Dictionary (`SfDict`)
// ============================================================================

/// A single `key=item` entry in an RFC 8941 Dictionary.
pub struct SfDictEntry {
    pub key: []u8,
    pub item: SfItem,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        _.item.deinit();
    }
}

/// An RFC 8941 Structured Field Dictionary (e.g. `u=3, i` for HTTP `Priority`).
pub struct SfDict {
    pub entries: std.ArrayList(SfDictEntry),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): SfDict {
        return SfDict {
            entries: std.ArrayList(SfDictEntry).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub fn set(*_, key: []const u8, item: SfItem): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.entries.items[i].item.deinit();
                _.entries.items[i].item = item;
                return;
            }
            i += 1;
        }
        const k = try unsafe { _.allocator.dupe(u8, key) };
        try _.entries.append(_.allocator, SfDictEntry { key: k, item: item });
    }

    pub fn get(*_, key: []const u8): (*const SfItem)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                return &_.entries.items[i].item;
            }
            i += 1;
        }
        return null;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            try out.appendSlice(allocator, _.entries.items[i].key);
            const it = _.entries.items[i].item;
            if (it.bare.kind == SfBareKind.Boolean && it.bare.bool_val) {
                // RFC 8941 Section 4.1.2: omit `=?1`, still serialize params if any
                let j: usize = 0;
                while (j < it.params.items.len) {
                    try out.append(allocator, ';');
                    try out.appendSlice(allocator, it.params.items[j].key);
                    const pv = it.params.items[j].value;
                    if (!(pv.kind == SfBareKind.Boolean && pv.bool_val)) {
                        try out.append(allocator, '=');
                        try pv.writeTo(allocator, &out);
                    }
                    j += 1;
                }
            } else {
                try out.append(allocator, '=');
                try it.writeTo(allocator, &out);
            }
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }
}

// ============================================================================
// RFC 8941 Bare Item & Dictionary Parser
// ============================================================================

fn isSfKeyChar(b: u8): bool {
    return (b >= 'a' && b <= 'z') || isDigit(b) || b == '_' || b == '-' || b == '.' || b == '*';
}

fn isSfTokenChar(b: u8): bool {
    return isAlnum(b) || b == '!' || b == '#' || b == '$' || b == '%' || b == '&'
        || b == '\'' || b == '*' || b == '+' || b == '-' || b == '.' || b == '^'
        || b == '_' || b == '`' || b == '|' || b == '~' || b == ':' || b == '/';
}

/// Parse a single RFC 8941 bare item from `raw` (trimmed).
pub fn parseSfBareItem(allocator: std.mem.Allocator, raw: []const u8): SfBareItem? {
    const s = trimOws(raw);
    if (s.len == 0) return null;

    // Boolean: ?0 or ?1
    if (s[0] == '?') {
        if (s.len == 2 && s[1] == '1') return SfBareItem.boolean(true);
        if (s.len == 2 && s[1] == '0') return SfBareItem.boolean(false);
        return null;
    }

    // String: "..."
    if (s[0] == '"') {
        if (s.len < 2 || s[s.len - 1] != '"') return null;
        let out = std.ArrayList(u8).empty;
        defer out.deinit(allocator);
        let i: usize = 1;
        while (i + 1 < s.len) {
            if (s[i] == '\\') {
                i += 1;
                if (i + 1 >= s.len) return null;
                out.append(allocator, s[i]) catch return null;
                i += 1;
            } else {
                out.append(allocator, s[i]) catch return null;
                i += 1;
            }
        }
        return SfBareItem.strItem(allocator, out.items) catch null;
    }

    // Byte Sequence: :base64:
    if (s[0] == ':') {
        if (s.len < 2 || s[s.len - 1] != ':') return null;
        const inner = s[1 .. s.len - 1];
        const decoded = decodeAlloc(allocator, inner, Base64Variant.Standard) catch return null;
        defer { unsafe { allocator.free(decoded); } }
        return SfBareItem.byteSeq(allocator, decoded) catch null;
    }

    // Integer or Decimal
    if (isDigit(s[0]) || s[0] == '-') {
        let has_dot = false;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == '.') has_dot = true;
            i += 1;
        }
        if (has_dot) {
            const fv = std.fmt.parseFloat(f64, s) catch return null;
            return SfBareItem.decimal(fv);
        }
        const iv = std.fmt.parseInt(i64, s, 10) catch return null;
        return SfBareItem.integer(iv);
    }

    // Token
    if (isAlpha(s[0]) || s[0] == '*') {
        let i: usize = 0;
        while (i < s.len) {
            if (!isSfTokenChar(s[i])) return null;
            i += 1;
        }
        return SfBareItem.token(allocator, s) catch null;
    }

    return null;
}

/// Parse an RFC 8941 Dictionary header string (e.g. `"u=3, i"` or `"a=1, b=\"hello\""`).
pub fn parseSfDict(allocator: std.mem.Allocator, raw: []const u8): SfDict? {
    let dict = SfDict.init(allocator);
    let pos: usize = 0;
    while (pos < raw.len) {
        while (pos < raw.len && (raw[pos] == ' ' || raw[pos] == '\t' || raw[pos] == ',')) pos += 1;
        if (pos >= raw.len) break;

        // Parse key
        const k_start = pos;
        while (pos < raw.len && isSfKeyChar(raw[pos])) pos += 1;
        if (pos == k_start) {
            dict.deinit();
            return null;
        }
        const key = raw[k_start..pos];

        if (pos < raw.len && raw[pos] == '=') {
            pos += 1;
            const v_start = pos;
            let in_quotes = false;
            while (pos < raw.len) {
                if (raw[pos] == '"' && (pos == 0 || raw[pos - 1] != '\\')) in_quotes = !in_quotes;
                if (!in_quotes && raw[pos] == ',') break;
                pos += 1;
            }
            const bare = parseSfBareItem(allocator, raw[v_start..pos]) orelse {
                dict.deinit();
                return null;
            };
            const item = SfItem.init(allocator, bare);
            dict.set(key, item) catch {
                let tmp = item;
                tmp.deinit();
                dict.deinit();
                return null;
            };
        } else {
            const item = SfItem.init(allocator, SfBareItem.boolean(true));
            dict.set(key, item) catch {
                let tmp = item;
                tmp.deinit();
                dict.deinit();
                return null;
            };
        }
    }
    return dict;
}
