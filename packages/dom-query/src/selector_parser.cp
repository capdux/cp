// CSS Selector AST and parser supporting standard CSS3/4 selectors and dom_query extensions.
// Mirrors crates.io/dom_query css.rs and selectors integration.
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { isHtmlWhitespace, trimHtmlWhitespace, allocAsciiLower } from "./entities.cp";

pub enum Combinator: u8 {
    Descendant,
    Child,
    NextSibling,
    SubsequentSibling,
}

pub enum AttrOperator: u8 {
    Exists,
    Equals,
    Includes,
    DashMatch,
    Prefix,
    Suffix,
    Substring,
}

pub enum PseudoKind: u8 {
    FirstChild,
    LastChild,
    OnlyChild,
    NthChild,
    NthLastChild,
    FirstOfType,
    LastOfType,
    OnlyOfType,
    NthOfType,
    NthLastOfType,
    Empty,
    Root,
    Enabled,
    Disabled,
    Checked,
    Link,
    AnyLink,
    Not,
    Is,
    Where,
    Has,
    Contains,
    ContainsOwn,
}

pub enum SimpleSelectorKind: u8 {
    Universal,
    Tag,
    Id,
    Class,
    Attr,
    Pseudo,
}

/// An+B expression for `:nth-child(2n+1)`, `:nth-child(odd)`, `:nth-child(even)`, etc.
pub struct NthExpr {
    a: i32,
    b: i32,

    pub fn matches(index_1based: usize): bool {
        const idx: i32 = @intCast(index_1based);
        if (_.a == 0) return idx == _.b;
        const diff = idx - _.b;
        if (_.a > 0) {
            if (diff < 0) return false;
            return @rem(diff, _.a) == 0;
        } else {
            if (diff > 0) return false;
            return @rem(diff, _.a) == 0;
        }
    }
}

pub struct SimpleSelector {
    kind: SimpleSelectorKind,
    name: []u8,
    attr_op: AttrOperator,
    attr_val: []u8,
    case_insensitive: bool,
    pseudo_kind: PseudoKind,
    nth: NthExpr,
    sub_selector: (*SelectorList)?,

    pub static fn initKind(kind: SimpleSelectorKind): SimpleSelector {
        return SimpleSelector {
            kind: kind,
            name: "",
            attr_op: AttrOperator.Exists,
            attr_val: "",
            case_insensitive: false,
            pseudo_kind: PseudoKind.Empty,
            nth: NthExpr { a: 0, b: 0 },
            sub_selector: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.attr_val.len > 0) unsafe { alloc.free(_.attr_val); }
        _.name = "";
        _.attr_val = "";
        if (sub := _.sub_selector) {
            sub.deinit(alloc);
            unsafe { alloc.destroy(sub); }
            _.sub_selector = null;
        }
    }
}

/// Sequence of simple selectors that must all match the same element (e.g. `div.card#main[data-x="1"]`).
pub struct CompoundSelector {
    simples: ManagedVec<SimpleSelector>,

    pub static fn init(alloc: std.mem.Allocator): CompoundSelector {
        return CompoundSelector { simples: ManagedVec<SimpleSelector>.init(alloc) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*s of _.simples.items) s.deinit(alloc);
        _.simples.deinit();
    }
}

/// Link in a complex selector chain (`prev_combinator` connects previous compound to this one).
pub struct ComplexSegment {
    combinator: Combinator?,
    compound: CompoundSelector,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.compound.deinit(alloc);
    }
}

/// Complex selector such as `ul > li.active + li a[href^="https"]`.
pub struct ComplexSelector {
    segments: ManagedVec<ComplexSegment>,

    pub static fn init(alloc: std.mem.Allocator): ComplexSelector {
        return ComplexSelector { segments: ManagedVec<ComplexSegment>.init(alloc) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*seg of _.segments.items) seg.deinit(alloc);
        _.segments.deinit();
    }

    /// If this complex selector is a single bare tag name (e.g. `div`), return that tag name.
    pub fn bareTagName(): ([]const u8)? {
        if (_.segments.items.len != 1) return null;
        const seg = &_.segments.items[0];
        if (seg.compound.simples.items.len != 1) return null;
        const s = &seg.compound.simples.items[0];
        if (s.kind == SimpleSelectorKind.Tag) return s.name;
        return null;
    }
}

/// Comma-separated list of complex CSS selectors (`h1, h2, .title`).
pub struct SelectorList {
    selectors: ManagedVec<ComplexSelector>,
    bare_tags_only: bool,

    pub static fn init(alloc: std.mem.Allocator): SelectorList {
        return SelectorList { selectors: ManagedVec<ComplexSelector>.init(alloc), bare_tags_only: false };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*sel of _.selectors.items) sel.deinit(alloc);
        _.selectors.deinit();
    }
}

/// Parse a CSS selector list string into a `SelectorList`.
pub fn parseSelectorList(alloc: std.mem.Allocator, input: []const u8): !SelectorList {
    const trimmed = trimHtmlWhitespace(input);
    if (trimmed.len == 0) return error.EmptySelector;

    let p = SelectorParser { alloc: alloc, src: trimmed, pos: 0, depth: 0 };
    let list = try p.parseList();
    errdefer list.deinit(alloc);

    p.skipWs();
    if (p.pos != p.src.len) return error.InvalidSelector;

    // Check bare-tag fast path
    let all_bare = list.selectors.items.len > 0;
    for (*sel of list.selectors.items) {
        if (sel.bareTagName() == null) {
            all_bare = false;
            break;
        }
    }
    list.bare_tags_only = all_bare;
    return list;
}

struct SelectorParser {
    alloc: std.mem.Allocator,
    src: []const u8,
    pos: usize,
    depth: usize,

    fn skipWs(*_) {
        while (_.pos < _.src.len && isHtmlWhitespace(_.src[_.pos])) _.pos += 1;
    }

    fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn isIdentChar(c: u8): bool {
        return std.ascii.isAlphanumeric(c) || c == '-' || c == '_' || c >= 0x80;
    }

    fn parseIdent(*_): ![]const u8 {
        const start = _.pos;
        while (_.pos < _.src.len && isIdentChar(_.src[_.pos])) _.pos += 1;
        if (_.pos == start) return error.ExpectedIdent;
        return _.src[start.._.pos];
    }

    fn parseQuotedOrIdent(*_): ![]u8 {
        _.skipWs();
        const ch = _.peek() orelse return error.ExpectedValue;
        if (ch == '"' || ch == '\'') {
            const quote = ch;
            _.pos += 1;
            let out = OwnedBytes.init(_.alloc);
            while (_.pos < _.src.len) {
                const c = _.src[_.pos];
                _.pos += 1;
                if (c == quote) return try out.toOwnedSlice();
                if (c == '\\' && _.pos < _.src.len) {
                    try out.appendByte(_.src[_.pos]);
                    _.pos += 1;
                } else {
                    try out.appendByte(c);
                }
            }
            return error.UnterminatedString;
        }
        const ident = try _.parseIdent();
        return try unsafe { _.alloc.dupe(u8, ident) };
    }

    fn parseList(*_): !SelectorList {
        if (_.depth > 32) return error.RecursionLimit;
        _.depth += 1;
        defer _.depth -= 1;

        let list = SelectorList.init(_.alloc);
        errdefer list.deinit(_.alloc);

        while (true) {
            _.skipWs();
            const complex = try _.parseComplex();
            try list.selectors.push(complex);
            _.skipWs();
            if (_.peek() == ',') {
                _.pos += 1;
                continue;
            }
            break;
        }
        return list;
    }

    fn parseComplex(*_): !ComplexSelector {
        let cs = ComplexSelector.init(_.alloc);
        errdefer cs.deinit(_.alloc);

        let first = try _.parseCompound();
        try cs.segments.push(ComplexSegment { combinator: null, compound: first });

        while (_.pos < _.src.len) {
            const before_ws = _.pos;
            _.skipWs();
            const had_ws = _.pos > before_ws;
            const ch = _.peek() orelse break;
            if (ch == ',' || ch == ')') break;

            let comb: Combinator? = null;
            if (ch == '>') {
                _.pos += 1;
                _.skipWs();
                comb = Combinator.Child;
            } else if (ch == '+') {
                _.pos += 1;
                _.skipWs();
                comb = Combinator.NextSibling;
            } else if (ch == '~') {
                _.pos += 1;
                _.skipWs();
                comb = Combinator.SubsequentSibling;
            } else if (had_ws) {
                comb = Combinator.Descendant;
            } else {
                break;
            }

            let next_comp = try _.parseCompound();
            try cs.segments.push(ComplexSegment { combinator: comb, compound: next_comp });
        }

        return cs;
    }

    fn parseCompound(*_): !CompoundSelector {
        let comp = CompoundSelector.init(_.alloc);
        errdefer comp.deinit(_.alloc);

        while (_.pos < _.src.len) {
            const ch = _.src[_.pos];
            if (ch == '*') {
                _.pos += 1;
                try comp.simples.push(SimpleSelector.initKind(SimpleSelectorKind.Universal));
            } else if (ch == '#') {
                _.pos += 1;
                const id_str = try _.parseIdent();
                let s = SimpleSelector.initKind(SimpleSelectorKind.Id);
                s.name = try unsafe { _.alloc.dupe(u8, id_str) };
                try comp.simples.push(s);
            } else if (ch == '.') {
                _.pos += 1;
                const cls_str = try _.parseIdent();
                let s = SimpleSelector.initKind(SimpleSelectorKind.Class);
                s.name = try unsafe { _.alloc.dupe(u8, cls_str) };
                try comp.simples.push(s);
            } else if (ch == '[') {
                const attr_sel = try _.parseAttrSelector();
                try comp.simples.push(attr_sel);
            } else if (ch == ':') {
                const pseudo_sel = try _.parsePseudoSelector();
                try comp.simples.push(pseudo_sel);
            } else if (comp.simples.items.len == 0 && (std.ascii.isAlphabetic(ch) || ch == '_')) {
                const tag_str = try _.parseIdent();
                let s = SimpleSelector.initKind(SimpleSelectorKind.Tag);
                s.name = try allocAsciiLower(_.alloc, tag_str);
                try comp.simples.push(s);
            } else {
                break;
            }
        }

        if (comp.simples.items.len == 0) return error.ExpectedSelector;
        return comp;
    }

    fn parseAttrSelector(*_): !SimpleSelector {
        _.pos += 1; // skip '['
        _.skipWs();
        const attr_name = try _.parseIdent();
        let s = SimpleSelector.initKind(SimpleSelectorKind.Attr);
        s.name = try allocAsciiLower(_.alloc, attr_name);
        errdefer s.deinit(_.alloc);

        _.skipWs();
        if (_.peek() == ']') {
            _.pos += 1;
            s.attr_op = AttrOperator.Exists;
            return s;
        }

        const c = _.peek() orelse return error.InvalidAttrSelector;
        if (c == '=') {
            _.pos += 1;
            s.attr_op = AttrOperator.Equals;
        } else if (_.pos + 1 < _.src.len && _.src[_.pos + 1] == '=') {
            s.attr_op = switch (c) {
                '~' => AttrOperator.Includes,
                '|' => AttrOperator.DashMatch,
                '^' => AttrOperator.Prefix,
                '$' => AttrOperator.Suffix,
                '*' => AttrOperator.Substring,
                else => return error.InvalidAttrSelector,
            };
            _.pos += 2;
        } else {
            return error.InvalidAttrSelector;
        }

        s.attr_val = try _.parseQuotedOrIdent();
        _.skipWs();
        if (flag := _.peek()) {
            if (flag == 'i' || flag == 'I') {
                s.case_insensitive = true;
                _.pos += 1;
                _.skipWs();
            } else if (flag == 's' || flag == 'S') {
                s.case_insensitive = false;
                _.pos += 1;
                _.skipWs();
            }
        }
        if (_.peek() != ']') return error.ExpectedClosingBracket;
        _.pos += 1;
        return s;
    }

    fn parseBalancedParenArg(*_): ![]const u8 {
        if (_.peek() != '(') return error.ExpectedLParen;
        _.pos += 1;
        const start = _.pos;
        let depth: usize = 1;
        let in_quote: u8 = 0;
        while (_.pos < _.src.len && depth > 0) {
            const c = _.src[_.pos];
            if (in_quote != 0) {
                if (c == '\\' && _.pos + 1 < _.src.len) {
                    _.pos += 2;
                    continue;
                }
                if (c == in_quote) in_quote = 0;
            } else {
                if (c == '"' || c == '\'') {
                    in_quote = c;
                } else if (c == '(') {
                    depth += 1;
                } else if (c == ')') {
                    depth -= 1;
                    if (depth == 0) {
                        const res = _.src[start.._.pos];
                        _.pos += 1;
                        return res;
                    }
                }
            }
            _.pos += 1;
        }
        return error.UnclosedParen;
    }

    fn parsePseudoSelector(*_): !SimpleSelector {
        _.pos += 1; // skip ':'
        if (_.peek() == ':') _.pos += 1; // tolerate '::'
        const raw_name = try _.parseIdent();
        const name = try allocAsciiLower(_.alloc, raw_name);
        defer { unsafe { _.alloc.free(name); } }

        let s = SimpleSelector.initKind(SimpleSelectorKind.Pseudo);
        errdefer s.deinit(_.alloc);

        if (std.mem.eql(u8, name, "first-child")) { s.pseudo_kind = PseudoKind.FirstChild; return s; }
        if (std.mem.eql(u8, name, "last-child")) { s.pseudo_kind = PseudoKind.LastChild; return s; }
        if (std.mem.eql(u8, name, "only-child")) { s.pseudo_kind = PseudoKind.OnlyChild; return s; }
        if (std.mem.eql(u8, name, "first-of-type")) { s.pseudo_kind = PseudoKind.FirstOfType; return s; }
        if (std.mem.eql(u8, name, "last-of-type")) { s.pseudo_kind = PseudoKind.LastOfType; return s; }
        if (std.mem.eql(u8, name, "only-of-type")) { s.pseudo_kind = PseudoKind.OnlyOfType; return s; }
        if (std.mem.eql(u8, name, "empty")) { s.pseudo_kind = PseudoKind.Empty; return s; }
        if (std.mem.eql(u8, name, "root")) { s.pseudo_kind = PseudoKind.Root; return s; }
        if (std.mem.eql(u8, name, "enabled")) { s.pseudo_kind = PseudoKind.Enabled; return s; }
        if (std.mem.eql(u8, name, "disabled")) { s.pseudo_kind = PseudoKind.Disabled; return s; }
        if (std.mem.eql(u8, name, "checked")) { s.pseudo_kind = PseudoKind.Checked; return s; }
        if (std.mem.eql(u8, name, "link")) { s.pseudo_kind = PseudoKind.Link; return s; }
        if (std.mem.eql(u8, name, "any-link")) { s.pseudo_kind = PseudoKind.AnyLink; return s; }

        if (std.mem.eql(u8, name, "nth-child") ||
            std.mem.eql(u8, name, "nth-last-child") ||
            std.mem.eql(u8, name, "nth-of-type") ||
            std.mem.eql(u8, name, "nth-last-of-type"))
        {
            const arg = try _.parseBalancedParenArg();
            s.nth = try parseNthExpr(arg);
            if (std.mem.eql(u8, name, "nth-child")) s.pseudo_kind = PseudoKind.NthChild
            else if (std.mem.eql(u8, name, "nth-last-child")) s.pseudo_kind = PseudoKind.NthLastChild
            else if (std.mem.eql(u8, name, "nth-of-type")) s.pseudo_kind = PseudoKind.NthOfType
            else s.pseudo_kind = PseudoKind.NthLastOfType;
            return s;
        }

        if (std.mem.eql(u8, name, "not") || std.mem.eql(u8, name, "is") ||
            std.mem.eql(u8, name, "where") || std.mem.eql(u8, name, "has"))
        {
            const arg = try _.parseBalancedParenArg();
            let sub = try parseSelectorList(_.alloc, arg);
            errdefer sub.deinit(_.alloc);
            let ptr = try unsafe { _.alloc.create(SelectorList) };
            ptr.* = sub;
            s.sub_selector = ptr;
            if (std.mem.eql(u8, name, "not")) s.pseudo_kind = PseudoKind.Not
            else if (std.mem.eql(u8, name, "is")) s.pseudo_kind = PseudoKind.Is
            else if (std.mem.eql(u8, name, "where")) s.pseudo_kind = PseudoKind.Where
            else s.pseudo_kind = PseudoKind.Has;
            return s;
        }

        if (std.mem.eql(u8, name, "contains") || std.mem.eql(u8, name, "contains-own")) {
            const arg = trimHtmlWhitespace(try _.parseBalancedParenArg());
            let clean = arg;
            if (clean.len >= 2 && ((clean[0] == '"' && clean[clean.len - 1] == '"') ||
                (clean[0] == '\'' && clean[clean.len - 1] == '\'')))
            {
                clean = clean[1..clean.len - 1];
            }
            s.attr_val = try unsafe { _.alloc.dupe(u8, clean) };
            s.pseudo_kind = if (std.mem.eql(u8, name, "contains")) PseudoKind.Contains else PseudoKind.ContainsOwn;
            return s;
        }

        return error.UnsupportedPseudoClass;
    }
}

/// Parse an `An+B` expression (`odd`, `even`, `3`, `2n+1`, `-n+3`, `3n-1`).
pub fn parseNthExpr(raw: []const u8): !NthExpr {
    const s = trimHtmlWhitespace(raw);
    if (s.len == 0) return error.InvalidNthExpr;
    if (std.ascii.eqlIgnoreCase(s, "odd")) return NthExpr { a: 2, b: 1 };
    if (std.ascii.eqlIgnoreCase(s, "even")) return NthExpr { a: 2, b: 0 };

    // Strip spaces for simple An+B parsing
    let buf: [64]u8 = undefined;
    let blen: usize = 0;
    for (c of s) {
        if (!isHtmlWhitespace(c)) {
            if (blen >= buf.len) return error.InvalidNthExpr;
            buf[blen] = std.ascii.toLower(c);
            blen += 1;
        }
    }
    const clean = buf[0..blen];

    let n_pos: usize? = null;
    let i: usize = 0;
    while (i < clean.len) {
        if (clean[i] == 'n') {
            n_pos = i;
            break;
        }
        i += 1;
    }

    if (np := n_pos) {
        const a_part = clean[0..np];
        const b_part = clean[np + 1..];
        const a: i32 = if (a_part.len == 0 || std.mem.eql(u8, a_part, "+")) 1
            else if (std.mem.eql(u8, a_part, "-")) -1
            else std.fmt.parseInt(i32, a_part, 10) catch return error.InvalidNthExpr;
        const b: i32 = if (b_part.len == 0) 0
            else std.fmt.parseInt(i32, b_part, 10) catch return error.InvalidNthExpr;
        return NthExpr { a: a, b: b };
    }

    const b_only = std.fmt.parseInt(i32, clean, 10) catch return error.InvalidNthExpr;
    return NthExpr { a: 0, b: b_only };
}
