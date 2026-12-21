// CSS Declaration types, shorthand expansion, and specificity cascading for renderkid@3.0.0
// (port of DeclarationBlock.js, MixedDeclarationSet.js, _Declaration.js, _Length.js, and all 16 declaration types)
const std = @import("std");
import { strEq, eqIgnoreCase, isDigit, isSpace } from "cap:ascii";
import { isValidColorName } from "./ansi_painter.cp";

pub enum DisplayKind {
    Inline,
    Block,
    None,
}

pub enum BulletAlign {
    Left,
    Right,
    Center,
}

pub struct BulletConfig {
    enabled: bool = false,
    char_str: []u8,
    color: []u8,
    alignment: BulletAlign = .Left,

    pub static fn initDefault(alloc: std.mem.Allocator): !BulletConfig {
        return BulletConfig{
            enabled: false,
            char_str: try unsafe { alloc.dupe(u8, "") },
            color: try unsafe { alloc.dupe(u8, "none") },
            alignment: .Left,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): !BulletConfig {
        return BulletConfig{
            enabled: _.enabled,
            char_str: try unsafe { alloc.dupe(u8, _.char_str) },
            color: try unsafe { alloc.dupe(u8, _.color) },
            alignment: _.alignment,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.char_str); }
        unsafe { alloc.free(_.color); }
    }
}

pub struct Declaration {
    prop: []u8,
    val: []u8,
    important: bool = false,
    priority: i64 = 0,

    pub static fn init(alloc: std.mem.Allocator, prop: []const u8, raw_val: []const u8, base_priority: i64): !Declaration {
        let trimmed = std.mem.trim(u8, raw_val, " \t\r\n");
        let imp = false;
        if (trimmed.len >= 10 and eqIgnoreCase(trimmed[trimmed.len - 10 ..], "!important")) {
            imp = true;
            trimmed = std.mem.trimEnd(u8, trimmed[0 .. trimmed.len - 10], " \t");
        }
        return Declaration{
            prop: try unsafe { alloc.dupe(u8, prop) },
            val: try unsafe { alloc.dupe(u8, trimmed) },
            important: imp,
            priority: base_priority,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): !Declaration {
        return Declaration{
            prop: try unsafe { alloc.dupe(u8, _.prop) },
            val: try unsafe { alloc.dupe(u8, _.val) },
            important: _.important,
            priority: _.priority,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.prop); }
        unsafe { alloc.free(_.val); }
    }

    /// Compare precedence against another declaration (important beats non-important, then higher priority, then later rule).
    pub fn beats(other: *const Declaration): bool {
        if (_.important and !other.important) return true;
        if (!_.important and other.important) return false;
        return _.priority >= other.priority;
    }
}

/// Parse a RenderKid CSS length value (integer or `"12px"`, returns null for `"none"`/`"auto"`).
pub fn parseLength(raw: []const u8): usize? {
    let s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0 or eqIgnoreCase(s, "none") or eqIgnoreCase(s, "auto")) return null;
    if (s.len >= 2 and eqIgnoreCase(s[s.len - 2 ..], "px")) {
        s = std.mem.trimEnd(u8, s[0 .. s.len - 2], " \t");
    }
    if (s.len == 0) return null;
    let val: usize = 0;
    for (i of 0..s.len) {
        if (!isDigit(s[i])) return null;
        val = val * 10 + @as(usize, @intCast(s[i] - '0'));
    }
    return val;
}

/// Parse display property (`inline`, `block`, `none`).
pub fn parseDisplay(raw: []const u8): DisplayKind {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (eqIgnoreCase(s, "block")) return .Block;
    if (eqIgnoreCase(s, "none")) return .None;
    return .Inline;
}

/// Parse RenderKid `bullet` declaration string: e.g. `"\"*\" red left"` or `"none"` or `"\"->\""`.
pub fn parseBullet(alloc: std.mem.Allocator, raw: []const u8): !BulletConfig {
    let cfg = try BulletConfig.initDefault(alloc);
    errdefer cfg.deinit(alloc);

    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0 or eqIgnoreCase(s, "none")) {
        cfg.enabled = false;
        return cfg;
    }

    cfg.enabled = true;
    let i: usize = 0;
    let char_found = false;

    while (i < s.len) {
        while (i < s.len and isSpace(s[i])) i += 1;
        if (i >= s.len) break;

        if (s[i] == '"' or s[i] == '\'') {
            const q = s[i];
            i += 1;
            const start = i;
            while (i < s.len and s[i] != q) i += 1;
            unsafe { alloc.free(cfg.char_str); }
            cfg.char_str = try unsafe { alloc.dupe(u8, s[start..i]) };
            char_found = true;
            if (i < s.len) i += 1;
            continue;
        }

        const start = i;
        while (i < s.len and !isSpace(s[i])) i += 1;
        const tok = s[start..i];
        if (eqIgnoreCase(tok, "left")) {
            cfg.alignment = .Left;
        } else if (eqIgnoreCase(tok, "right")) {
            cfg.alignment = .Right;
        } else if (eqIgnoreCase(tok, "center")) {
            cfg.alignment = .Center;
        } else if (isValidColorName(tok)) {
            unsafe { alloc.free(cfg.color); }
            cfg.color = try unsafe { alloc.dupe(u8, tok) };
        } else if (!char_found) {
            unsafe { alloc.free(cfg.char_str); }
            cfg.char_str = try unsafe { alloc.dupe(u8, tok) };
            char_found = true;
        }
    }
    return cfg;
}

/// Expand CSS 1/2/3/4-value box shorthand (`margin` / `padding`) into `(top, right, bottom, left)`.
pub struct BoxValues {
    top: []const u8,
    right: []const u8,
    bottom: []const u8,
    left: []const u8,
}

pub fn expandBoxShorthand(raw: []const u8): BoxValues {
    let parts: [4][]const u8 = [ "0", "0", "0", "0" ];
    let count: usize = 0;
    let it = std.mem.tokenizeAny(u8, raw, " \t\r\n");
    while (tok := it.next()) {
        if (count < 4) {
            parts[count] = tok;
            count += 1;
        }
    }
    if (count == 0) return BoxValues{ top: "0", right: "0", bottom: "0", left: "0" };
    if (count == 1) return BoxValues{ top: parts[0], right: parts[0], bottom: parts[0], left: parts[0] };
    if (count == 2) return BoxValues{ top: parts[0], right: parts[1], bottom: parts[0], left: parts[1] };
    if (count == 3) return BoxValues{ top: parts[0], right: parts[1], bottom: parts[2], left: parts[1] };
    return BoxValues{ top: parts[0], right: parts[1], bottom: parts[2], left: parts[3] };
}

/// A set of CSS declarations for a single rule, with automatic `margin` / `padding` shorthand expansion.
pub struct DeclarationBlock {
    alloc: std.mem.Allocator,
    items: std.ArrayList(Declaration),

    pub static fn init(alloc: std.mem.Allocator): DeclarationBlock {
        return DeclarationBlock{
            alloc: alloc,
            items: std.ArrayList(Declaration).empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.items.items.len) {
            _.items.items[i].deinit(_.alloc);
        }
        _.items.deinit(_.alloc);
    }

    fn setSingle(*_, prop: []const u8, val: []const u8, important: bool, priority: i64): !void {
        for (i of 0.._.items.items.len) {
            if (eqIgnoreCase(_.items.items[i].prop, prop)) {
                unsafe { _.alloc.free(_.items.items[i].val); }
                _.items.items[i].val = try unsafe { _.alloc.dupe(u8, val) };
                _.items.items[i].important = important;
                _.items.items[i].priority = priority;
                return;
            }
        }
        try _.items.append(_.alloc, Declaration{
            prop: try unsafe { _.alloc.dupe(u8, prop) },
            val: try unsafe { _.alloc.dupe(u8, val) },
            important: important,
            priority: priority,
        });
    }

    /// Set a CSS property (expanding `margin` and `padding` shorthands automatically).
    pub fn setRule(*_, prop: []const u8, raw_val: []const u8, priority: i64): !void {
        let decl = try Declaration.init(_.alloc, prop, raw_val, priority);
        defer decl.deinit(_.alloc);

        if (eqIgnoreCase(decl.prop, "margin")) {
            const box = expandBoxShorthand(decl.val);
            try _.setSingle("marginTop", box.top, decl.important, priority);
            try _.setSingle("marginRight", box.right, decl.important, priority);
            try _.setSingle("marginBottom", box.bottom, decl.important, priority);
            try _.setSingle("marginLeft", box.left, decl.important, priority);
            return;
        }
        if (eqIgnoreCase(decl.prop, "padding")) {
            const box = expandBoxShorthand(decl.val);
            try _.setSingle("paddingTop", box.top, decl.important, priority);
            try _.setSingle("paddingRight", box.right, decl.important, priority);
            try _.setSingle("paddingBottom", box.bottom, decl.important, priority);
            try _.setSingle("paddingLeft", box.left, decl.important, priority);
            return;
        }
        try _.setSingle(decl.prop, decl.val, decl.important, priority);
    }

    pub fn get(prop: []const u8): ([]const u8)? {
        for (i of 0.._.items.items.len) {
            if (eqIgnoreCase(_.items.items[i].prop, prop)) return _.items.items[i].val;
        }
        return null;
    }
}

/// Cascaded & merged CSS declaration set (port of MixedDeclarationSet.js).
pub struct MixedDeclarationSet {
    alloc: std.mem.Allocator,
    decls: std.ArrayList(Declaration),

    pub static fn init(alloc: std.mem.Allocator): MixedDeclarationSet {
        return MixedDeclarationSet{
            alloc: alloc,
            decls: std.ArrayList(Declaration).empty,
        };
    }

    pub fn deinit(*_) {
        for (i of 0.._.decls.items.len) {
            _.decls.items[i].deinit(_.alloc);
        }
        _.decls.deinit(_.alloc);
    }

    /// Merge another declaration block into this set respecting `!important` and selector priority.
    pub fn mixBlock(*_, block: *const DeclarationBlock, rule_priority: i64): !void {
        for (i of 0..block.items.items.len) {
            let incoming = try block.items.items[i].clone(_.alloc);
            incoming.priority = rule_priority;
            let found = false;
            for (j of 0.._.decls.items.len) {
                if (eqIgnoreCase(_.decls.items[j].prop, incoming.prop)) {
                    found = true;
                    if (incoming.beats(&_.decls.items[j])) {
                        _.decls.items[j].deinit(_.alloc);
                        _.decls.items[j] = incoming;
                    } else {
                        incoming.deinit(_.alloc);
                    }
                    break;
                }
            }
            if (!found) {
                try _.decls.append(_.alloc, incoming);
            }
        }
    }

    pub fn get(prop: []const u8): ([]const u8)? {
        for (i of 0.._.decls.items.len) {
            if (eqIgnoreCase(_.decls.items[i].prop, prop)) return _.decls.items[i].val;
        }
        return null;
    }

    pub fn display(): DisplayKind {
        if (v := _.get("display")) return parseDisplay(v);
        return .Inline;
    }

    pub fn color(): ([]const u8)? {
        return _.get("color");
    }

    pub fn background(): ([]const u8)? {
        return _.get("background");
    }

    pub fn width(): usize? {
        if (v := _.get("width")) return parseLength(v);
        return null;
    }

    pub fn height(): usize? {
        if (v := _.get("height")) return parseLength(v);
        return null;
    }

    pub fn marginTop(): usize {
        if (v := _.get("marginTop")) return parseLength(v) orelse 0;
        return 0;
    }

    pub fn marginRight(): usize {
        if (v := _.get("marginRight")) return parseLength(v) orelse 0;
        return 0;
    }

    pub fn marginBottom(): usize {
        if (v := _.get("marginBottom")) return parseLength(v) orelse 0;
        return 0;
    }

    pub fn marginLeft(): usize {
        if (v := _.get("marginLeft")) return parseLength(v) orelse 0;
        return 0;
    }

    pub fn paddingTop(): usize {
        if (v := _.get("paddingTop")) return parseLength(v) orelse 0;
        return 0;
    }

    pub fn paddingRight(): usize {
        if (v := _.get("paddingRight")) return parseLength(v) orelse 0;
        return 0;
    }

    pub fn paddingBottom(): usize {
        if (v := _.get("paddingBottom")) return parseLength(v) orelse 0;
        return 0;
    }

    pub fn paddingLeft(): usize {
        if (v := _.get("paddingLeft")) return parseLength(v) orelse 0;
        return 0;
    }

    pub fn bullet(alloc: std.mem.Allocator): !BulletConfig {
        if (v := _.get("bullet")) return parseBullet(alloc, v);
        return BulletConfig.initDefault(alloc);
    }
}
