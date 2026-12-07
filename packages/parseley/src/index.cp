// Source: npm/parseley@0.13.1 (https://github.com/mxxii/parseley.git, MIT) | Upstream LOC: 404 -> CP LOC: 468 (115.8%)
// CSS selectors parser, AST, serializer, normalizer, and specificity comparator (using `leac`).
const std = @import("std");
import { createLexer, Rule, RuleKind, Options, Token } from "../../leac/src/index.cp";

pub const ParseleyError = error{ PartialTokenization, NoMatch, PartialParse, ExpectedOpenParen, ExpectedSelectorList, ExpectedCloseParen, InvalidAstNode };
pub type Specificity = [3]u32;

pub enum AttrMatcher {
    eq, includes, dash_match, prefix, suffix, substring,
    pub fn asStr(): []const u8 { return switch (_) { .eq => "=", .includes => "~=", .dash_match => "|=", .prefix => "^=", .suffix => "$=", .substring => "*=" }; }
}
pub enum AttrModifier {
    i, s,
    pub fn asStr(): []const u8 { return switch (_) { .i => "i", .s => "s" }; }
}
pub enum CombinatorKind {
    descendant, adjacent, child, sibling, column,
    pub fn asStr(): []const u8 { return switch (_) { .descendant => " ", .adjacent => "+", .child => ">", .sibling => "~", .column => "||" }; }
}

pub struct UniversalSelector { namespace: ([]const u8)? = null, specificity: Specificity = [0, 0, 0] }
pub struct TagSelector { name: []const u8, namespace: ([]const u8)? = null, specificity: Specificity = [0, 0, 1] }
pub struct ClassSelector { name: []const u8, specificity: Specificity = [0, 1, 0] }
pub struct IdSelector { name: []const u8, specificity: Specificity = [1, 0, 0] }
pub struct AttributePresenceSelector { name: []const u8, namespace: ([]const u8)? = null, specificity: Specificity = [0, 1, 0] }
pub struct AttributeValueSelector { name: []const u8, namespace: ([]const u8)? = null, matcher: AttrMatcher, value: []const u8, modifier: AttrModifier? = null, specificity: Specificity = [0, 1, 0] }
pub struct PseudoClassSelector { name: []const u8, specificity: Specificity = [0, 1, 0] }
pub struct IsSelector { name: []const u8, list: []CompoundSelector, specificity: Specificity }
pub struct WhereSelector { name: []const u8, list: []CompoundSelector, specificity: Specificity = [0, 0, 0] }
pub struct NotSelector { name: []const u8, list: []CompoundSelector, specificity: Specificity }
pub struct Combinator { combinator: CombinatorKind, left: *CompoundSelector, specificity: Specificity }

pub union(enum) SimpleSelector {
    universal: UniversalSelector, tag: TagSelector, class: ClassSelector, id: IdSelector,
    attr_presence: AttributePresenceSelector, attr_value: AttributeValueSelector, pc: PseudoClassSelector,
    fpc_is: IsSelector, fpc_where: WhereSelector, fpc_not: NotSelector, combinator: Combinator,
    pub fn getSpecificity(): Specificity {
        return switch (_) {
            SimpleSelector.universal(v) => v.specificity, SimpleSelector.tag(v) => v.specificity,
            SimpleSelector.class(v) => v.specificity, SimpleSelector.id(v) => v.specificity,
            SimpleSelector.attr_presence(v) => v.specificity, SimpleSelector.attr_value(v) => v.specificity,
            SimpleSelector.pc(v) => v.specificity, SimpleSelector.fpc_is(v) => v.specificity,
            SimpleSelector.fpc_where(v) => v.specificity, SimpleSelector.fpc_not(v) => v.specificity,
            SimpleSelector.combinator(v) => v.specificity,
        };
    }
}

pub struct CompoundSelector { list: []SimpleSelector, specificity: Specificity }
pub struct ListSelector { list: []CompoundSelector }
pub union(enum) Selector { list: ListSelector, compound: CompoundSelector, simple: SimpleSelector }
pub enum NormalizeMode { html, xml }

const EMPTY_ATTR_LIST: [0][]const u8 = [];
pub struct NormalizeOptions {
    mode: NormalizeMode = NormalizeMode.html,
    attributes_with_normalized_values: []const []const u8 = &EMPTY_ATTR_LIST,
    allow_unspecified_case_sensitivity_for_attributes: bool = false,
}

pub fn sumSpec(a: Specificity, b: Specificity): Specificity { return [a[0] + b[0], a[1] + b[1], a[2] + b[2]]; }
pub fn maxSpec(a: Specificity, b: Specificity): Specificity { return if (compareSpecificity(a, b) >= 0) a else b; }
pub fn compareSpecificity(a: Specificity, b: Specificity): i8 {
    if (a[0] != b[0]) return if (a[0] > b[0]) 1 else -1;
    if (a[1] != b[1]) return if (a[1] > b[1]) 1 else -1;
    if (a[2] != b[2]) return if (a[2] > b[2]) 1 else -1;
    return 0;
}
pub fn compareSelectors(a: SimpleSelector, b: SimpleSelector): i8 { return compareSpecificity(a.getSpecificity(), b.getSpecificity()); }
pub fn compareCompoundSelectors(a: CompoundSelector, b: CompoundSelector): i8 { return compareSpecificity(a.specificity, b.specificity); }

// --- CSS Lexer (backed by `leac`) ---
fn isHex(c: u8): bool { return std.ascii.isHex(c); }
fn isCssWs(c: u8): bool { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\x0c'; }
fn isNmStart(c: u8): bool { return std.ascii.isAlphabetic(c) || c == '_' || c >= 0x80; }
fn isNmChar(c: u8): bool { return isNmStart(c) || std.ascii.isDigit(c) || c == '-'; }
fn matchEsc(s: []const u8, pos: usize): usize {
    if (pos + 1 >= s.len || s[pos] != '\\') return 0;
    const c = s[pos + 1];
    if (c == '\n' || c == '\r' || c == '\x0c') return 0;
    if (!isHex(c)) return 2;
    let i: usize = pos + 1;
    let n: usize = 0;
    while (i < s.len && n < 6 && isHex(s[i])) { i += 1; n += 1; }
    if (i < s.len && isCssWs(s[i])) i += if (s[i] == '\r' && i + 1 < s.len && s[i + 1] == '\n') 2 else 1;
    return i - pos;
}
fn matchIdentAt(s: []const u8, pos: usize): usize {
    let i = pos;
    if (i < s.len && s[i] == '-') i += 1;
    if (i >= s.len) return 0;
    if (s[i] == '\\') { const e = matchEsc(s, i); if (e == 0) return 0; i += e; }
    else if (isNmStart(s[i]) || (i > pos && s[i] == '-')) { i += 1; }
    else return 0;
    while (i < s.len) {
        if (s[i] == '\\') { const e = matchEsc(s, i); if (e == 0) break; i += e; }
        else if (isNmChar(s[i])) { i += 1; }
        else break;
    }
    return i - pos;
}
fn matchHashAt(s: []const u8, pos: usize): usize {
    if (pos + 1 >= s.len || s[pos] != '#') return 0;
    let i = pos + 1;
    while (i < s.len) {
        if (s[i] == '\\') { const e = matchEsc(s, i); if (e == 0) break; i += e; }
        else if (isNmChar(s[i])) { i += 1; }
        else break;
    }
    return if (i > pos + 1) i - pos else 0;
}
fn matchStrAt(s: []const u8, pos: usize): usize {
    if (pos >= s.len || (s[pos] != '"' && s[pos] != '\'')) return 0;
    const q = s[pos];
    let i = pos + 1;
    while (i < s.len) {
        if (s[i] == q) return i + 1 - pos;
        if (s[i] == '\\') { const e = matchEsc(s, i); i += if (e > 0) e else 2; }
        else if (s[i] == '\n' || s[i] == '\r') return 0;
        else i += 1;
    }
    return 0;
}
fn matchWsAt(s: []const u8, pos: usize): usize {
    let i = pos;
    while (i < s.len && isCssWs(s[i])) i += 1;
    return i - pos;
}

const CSS_LEX_RULES: [23]Rule = [
    Rule.custom("ws", matchWsAt), Rule.string("col", "||"),
    Rule.string("inc", "~="), Rule.string("dash", "|="), Rule.string("pre", "^="), Rule.string("suf", "$="), Rule.string("sub", "*="),
    Rule.literal("="), Rule.literal(">"), Rule.literal("+"), Rule.literal("~"), Rule.literal(","),
    Rule.literal("["), Rule.literal("]"), Rule.literal("("), Rule.literal(")"), Rule.literal("|"), Rule.literal("*"),
    Rule.literal("."), Rule.literal(":"), Rule.custom("hash", matchHashAt), Rule.custom("str", matchStrAt), Rule.custom("ident", matchIdentAt),
];

pub fn unescapeCss(allocator: std.mem.Allocator, escaped: []const u8): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < escaped.len) {
        if (escaped[i] == '\\' && i + 1 < escaped.len) {
            if (isHex(escaped[i + 1])) {
                let cp: u21 = 0;
                let n: usize = 0;
                i += 1;
                while (i < escaped.len && n < 6 && isHex(escaped[i])) {
                    cp = cp * 16 + @as(u21, std.fmt.charToDigit(escaped[i], 16) catch 0);
                    i += 1; n += 1;
                }
                if (i < escaped.len && isCssWs(escaped[i])) i += if (escaped[i] == '\r' && i + 1 < escaped.len && escaped[i + 1] == '\n') 2 else 1;
                let ubuf: [4]u8 = undefined;
                const ulen = std.unicode.utf8Encode(if (cp == 0 || cp > 0x10FFFF) 0xFFFD else cp, &ubuf) catch 0;
                try out.appendSlice(allocator, ubuf[0..ulen]);
            } else { try out.append(allocator, escaped[i + 1]); i += 2; }
        } else { try out.append(allocator, escaped[i]); i += 1; }
    }
    return out.toOwnedSlice(allocator);
}

pub fn prettyPrintPosition(allocator: std.mem.Allocator, str: []const u8, offset: usize, len: usize): anyerror![]u8 {
    const start = if (offset >= 20) offset - 20 else 0;
    const end = @min(str.len, offset + 20);
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, str[start..end]);
    try out.append(allocator, '\n');
    try out.appendNTimes(allocator, ' ', offset - start);
    try out.appendNTimes(allocator, '^', @max(len, 1));
    return out.toOwnedSlice(allocator);
}

// --- Recursive Descent Parser ---
struct Parser {
    alloc: std.mem.Allocator, toks: []const Token, pos: usize,
    fn is(name: []const u8): bool { return _.pos < _.toks.len && std.mem.eql(u8, _.toks[_.pos].name, name); }
    fn skipWs(*_) { while (_.is("ws")) _.pos += 1; }
    fn take(*_): Token { const t = _.toks[_.pos]; _.pos += 1; return t; }

    fn parseNs(*_): anyerror!([]const u8)? {
        if (_.is("|")) { _.pos += 1; return ""; }
        if (_.pos + 1 < _.toks.len && std.mem.eql(u8, _.toks[_.pos + 1].name, "|") && (_.is("*") || _.is("ident"))) {
            const ns: []const u8 = if (_.is("*")) "*" else try unescapeCss(_.alloc, _.toks[_.pos].text);
            _.pos += 2;
            return ns;
        }
        return null;
    }

    fn parseList(*_): anyerror![]CompoundSelector {
        let items: std.ArrayList(CompoundSelector) = .empty;
        _.skipWs();
        try items.append(_.alloc, try _.parseComplex());
        while (true) {
            _.skipWs();
            if (!_.is(",")) break;
            _.pos += 1; _.skipWs();
            try items.append(_.alloc, try _.parseComplex());
        }
        return items.toOwnedSlice(_.alloc);
    }

    fn parseComplex(*_): anyerror!CompoundSelector {
        let cur = try _.parseCompound();
        while (true) {
            const had_ws = _.is("ws");
            _.skipWs();
            let comb: CombinatorKind? = null;
            if (_.is(">")) { comb = CombinatorKind.child; _.pos += 1; }
            else if (_.is("+")) { comb = CombinatorKind.adjacent; _.pos += 1; }
            else if (_.is("~")) { comb = CombinatorKind.sibling; _.pos += 1; }
            else if (_.is("col")) { comb = CombinatorKind.column; _.pos += 1; }
            else if (had_ws && _.pos < _.toks.len && !_.is(",") && !_.is(")")) { comb = CombinatorKind.descendant; }
            if (comb == null) break;
            _.skipWs();
            const right = try _.parseCompound();
            let left_ptr = try _.alloc.create(CompoundSelector);
            left_ptr.* = cur;
            let merged: std.ArrayList(SimpleSelector) = .empty;
            try merged.appendSlice(_.alloc, right.list);
            try merged.append(_.alloc, SimpleSelector{ combinator: Combinator{ combinator: comb.?, left: left_ptr, specificity: cur.specificity } });
            cur = CompoundSelector{ list: try merged.toOwnedSlice(_.alloc), specificity: sumSpec(right.specificity, cur.specificity) };
        }
        return cur;
    }

    fn parseCompound(*_): anyerror!CompoundSelector {
        let list: std.ArrayList(SimpleSelector) = .empty;
        let spec: Specificity = [0, 0, 0];
        const ns = try _.parseNs();
        if (_.is("*")) { _.pos += 1; try list.append(_.alloc, SimpleSelector{ universal: UniversalSelector{ namespace: ns } }); }
        else if (_.is("ident")) {
            const s = SimpleSelector{ tag: TagSelector{ name: try unescapeCss(_.alloc, _.take().text), namespace: ns } };
            spec = sumSpec(spec, s.getSpecificity()); try list.append(_.alloc, s);
        } else if (ns != null) return ParseleyError.NoMatch;
        while (_.pos < _.toks.len) {
            const s: SimpleSelector = if (_.is("hash")) SimpleSelector{ id: IdSelector{ name: try unescapeCss(_.alloc, _.take().text[1..]) } }
                else if (_.is(".")) blk: { _.pos += 1; if (!_.is("ident")) return ParseleyError.NoMatch; break :blk SimpleSelector{ class: ClassSelector{ name: try unescapeCss(_.alloc, _.take().text) } }; }
                else if (_.is("[")) try _.parseAttr()
                else if (_.is(":")) try _.parsePseudo()
                else break;
            spec = sumSpec(spec, s.getSpecificity());
            try list.append(_.alloc, s);
        }
        if (list.items.len == 0) return ParseleyError.NoMatch;
        return CompoundSelector{ list: try list.toOwnedSlice(_.alloc), specificity: spec };
    }

    fn parseAttr(*_): anyerror!SimpleSelector {
        _.pos += 1; _.skipWs();
        const ns = try _.parseNs();
        if (!_.is("ident")) return ParseleyError.NoMatch;
        const name = try unescapeCss(_.alloc, _.take().text);
        _.skipWs();
        if (_.is("]")) { _.pos += 1; return SimpleSelector{ attr_presence: AttributePresenceSelector{ name: name, namespace: ns } }; }
        const matcher: AttrMatcher = if (_.is("=")) AttrMatcher.eq else if (_.is("inc")) AttrMatcher.includes
            else if (_.is("dash")) AttrMatcher.dash_match else if (_.is("pre")) AttrMatcher.prefix
            else if (_.is("suf")) AttrMatcher.suffix else if (_.is("sub")) AttrMatcher.substring else return ParseleyError.NoMatch;
        _.pos += 1; _.skipWs();
        const val: []const u8 = if (_.is("str")) blk: { const raw = _.take().text; break :blk try unescapeCss(_.alloc, raw[1 .. raw.len - 1]); }
            else if (_.is("ident")) try unescapeCss(_.alloc, _.take().text)
            else return ParseleyError.NoMatch;
        _.skipWs();
        let mod: AttrModifier? = null;
        if (_.is("ident")) {
            const m = _.take().text;
            if (std.ascii.eqlIgnoreCase(m, "i")) mod = AttrModifier.i
            else if (std.ascii.eqlIgnoreCase(m, "s")) mod = AttrModifier.s
            else return ParseleyError.NoMatch;
            _.skipWs();
        }
        if (!_.is("]")) return ParseleyError.NoMatch;
        _.pos += 1;
        return SimpleSelector{ attr_value: AttributeValueSelector{ name: name, namespace: ns, matcher: matcher, value: val, modifier: mod } };
    }

    fn parsePseudo(*_): anyerror!SimpleSelector {
        _.pos += 1;
        if (!_.is("ident")) return ParseleyError.NoMatch;
        const name = try unescapeCss(_.alloc, _.take().text);
        if (!_.is("(")) return SimpleSelector{ pc: PseudoClassSelector{ name: name } };
        _.pos += 1;
        const inner = _.parseList() catch return ParseleyError.ExpectedSelectorList;
        _.skipWs();
        if (!_.is(")")) return ParseleyError.ExpectedCloseParen;
        _.pos += 1;
        let max_s: Specificity = [0, 0, 0];
        for (c of inner) max_s = maxSpec(max_s, c.specificity);
        if (std.ascii.eqlIgnoreCase(name, "is")) return SimpleSelector{ fpc_is: IsSelector{ name: name, list: inner, specificity: max_s } };
        if (std.ascii.eqlIgnoreCase(name, "where")) return SimpleSelector{ fpc_where: WhereSelector{ name: name, list: inner } };
        if (std.ascii.eqlIgnoreCase(name, "not")) return SimpleSelector{ fpc_not: NotSelector{ name: name, list: inner, specificity: max_s } };
        return ParseleyError.NoMatch;
    }
}

pub fn parse(allocator: std.mem.Allocator, str: []const u8): anyerror!ListSelector {
    const lexer = try createLexer(&CSS_LEX_RULES, "css", Options{});
    let lex_res = try lexer.lex(allocator, str, 0);
    defer lex_res.deinit();
    if (!lex_res.complete) return ParseleyError.PartialTokenization;
    let p = Parser{ alloc: allocator, toks: lex_res.tokens.items, pos: 0 };
    const list = try p.parseList();
    p.skipWs();
    if (p.pos < p.toks.len) return ParseleyError.PartialParse;
    return ListSelector{ list: list };
}

pub fn parse1(allocator: std.mem.Allocator, str: []const u8): anyerror!CompoundSelector {
    const res = try parse(allocator, str);
    if (res.list.len != 1) return ParseleyError.PartialParse;
    return res.list[0];
}

// --- Serializer ---
fn serIdent(alloc: std.mem.Allocator, str: []const u8): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    let idx: usize = 0;
    while (idx < str.len) {
        const c = str[idx];
        if ((idx == 0 && std.ascii.isDigit(c)) || c <= 0x1f || c == 0x7f) try out.appendSlice(alloc, try std.fmt.allocPrint(alloc, "\\{x} ", .{c}))
        else if (isNmChar(c)) try out.append(alloc, c)
        else { try out.append(alloc, '\\'); try out.append(alloc, c); }
        idx += 1;
    }
    return out.toOwnedSlice(alloc);
}
fn serStr(alloc: std.mem.Allocator, str: []const u8): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    try out.append(alloc, '"');
    for (c of str) {
        if (c == '"' || c == '\\') { try out.append(alloc, '\\'); try out.append(alloc, c); }
        else if (c <= 0x1f || c == 0x7f) try out.appendSlice(alloc, try std.fmt.allocPrint(alloc, "\\{x} ", .{c}))
        else try out.append(alloc, c);
    }
    try out.append(alloc, '"');
    return out.toOwnedSlice(alloc);
}
fn serNs(alloc: std.mem.Allocator, ns_opt: ([]const u8)?): anyerror![]u8 {
    const ns = ns_opt orelse return alloc.dupe(u8, "");
    if (ns.len == 0) return alloc.dupe(u8, "|");
    if (std.mem.eql(u8, ns, "*")) return alloc.dupe(u8, "*|");
    return std.fmt.allocPrint(alloc, "{s}|", .{try serIdent(alloc, ns)});
}
fn serFpc(alloc: std.mem.Allocator, name: []const u8, list: []CompoundSelector): anyerror![]u8 {
    return std.fmt.allocPrint(alloc, ":{s}({s})", .{ try serIdent(alloc, name), try serializeList(alloc, ListSelector{ list: list }) });
}

pub fn serializeSimple(alloc: std.mem.Allocator, node: SimpleSelector): anyerror![]u8 {
    return switch (node) {
        SimpleSelector.universal(u) => std.fmt.allocPrint(alloc, "{s}*", .{try serNs(alloc, u.namespace)}),
        SimpleSelector.tag(t) => std.fmt.allocPrint(alloc, "{s}{s}", .{ try serNs(alloc, t.namespace), try serIdent(alloc, t.name) }),
        SimpleSelector.class(c) => std.fmt.allocPrint(alloc, ".{s}", .{try serIdent(alloc, c.name)}),
        SimpleSelector.id(id) => std.fmt.allocPrint(alloc, "#{s}", .{try serIdent(alloc, id.name)}),
        SimpleSelector.attr_presence(a) => std.fmt.allocPrint(alloc, "[{s}{s}]", .{ try serNs(alloc, a.namespace), try serIdent(alloc, a.name) }),
        SimpleSelector.attr_value(a) => std.fmt.allocPrint(alloc, "[{s}{s}{s}{s}{s}]", .{ try serNs(alloc, a.namespace), try serIdent(alloc, a.name), a.matcher.asStr(), try serStr(alloc, a.value), if (a.modifier != null) a.modifier.?.asStr() else "" }),
        SimpleSelector.pc(p) => std.fmt.allocPrint(alloc, ":{s}", .{try serIdent(alloc, p.name)}),
        SimpleSelector.fpc_is(f) => serFpc(alloc, f.name, f.list),
        SimpleSelector.fpc_where(f) => serFpc(alloc, f.name, f.list),
        SimpleSelector.fpc_not(f) => serFpc(alloc, f.name, f.list),
        SimpleSelector.combinator(c) => std.fmt.allocPrint(alloc, "{s}{s}", .{ try serializeCompound(alloc, c.left.*), c.combinator.asStr() }),
    };
}

pub fn serializeCompound(alloc: std.mem.Allocator, comp: CompoundSelector): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    if (comp.list.len > 0) {
        switch (comp.list[comp.list.len - 1]) { SimpleSelector.combinator(_) => try out.appendSlice(alloc, try serializeSimple(alloc, comp.list[comp.list.len - 1])), else => {} }
    }
    for (item of comp.list) {
        switch (item) { SimpleSelector.combinator(_) => {}, else => try out.appendSlice(alloc, try serializeSimple(alloc, item)) }
    }
    return out.toOwnedSlice(alloc);
}

pub fn serializeList(alloc: std.mem.Allocator, list_sel: ListSelector): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    let i: usize = 0;
    while (i < list_sel.list.len) {
        if (i > 0) try out.append(alloc, ',');
        try out.appendSlice(alloc, try serializeCompound(alloc, list_sel.list[i]));
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

pub fn serialize(alloc: std.mem.Allocator, selector: Selector): anyerror![]u8 {
    return switch (selector) {
        Selector.list(l) => serializeList(alloc, l),
        Selector.compound(c) => serializeCompound(alloc, c),
        Selector.simple(s) => serializeSimple(alloc, s),
    };
}

// --- Normalizer ---
fn allocLower(alloc: std.mem.Allocator, s: []const u8): anyerror![]u8 {
    let out = try alloc.alloc(u8, s.len);
    return std.ascii.lowerString(out, s);
}
fn containsCI(list: []const []const u8, target: []const u8): bool {
    for (item of list) { if (std.ascii.eqlIgnoreCase(item, target)) return true; }
    return false;
}
fn prioRank(node: SimpleSelector): u8 {
    return switch (node) {
        SimpleSelector.universal(_) => 1, SimpleSelector.tag(_) => 1, SimpleSelector.id(_) => 2, SimpleSelector.class(_) => 3,
        SimpleSelector.attr_presence(_) => 4, SimpleSelector.attr_value(_) => 5, SimpleSelector.pc(_) => 6,
        SimpleSelector.fpc_is(_) => 7, SimpleSelector.fpc_where(_) => 7, SimpleSelector.fpc_not(_) => 7, SimpleSelector.combinator(_) => 15,
    };
}
fn lessSimple(alloc: std.mem.Allocator, a: SimpleSelector, b: SimpleSelector): anyerror!bool {
    const ra = prioRank(a); const rb = prioRank(b);
    if (ra != rb) return ra < rb;
    if (ra <= 2) return false;
    return std.mem.lessThan(u8, try serializeSimple(alloc, a), try serializeSimple(alloc, b));
}
fn normList(alloc: std.mem.Allocator, items: []CompoundSelector, opts: NormalizeOptions): anyerror!void {
    let i: usize = 0;
    while (i < items.len) { try normCompound(alloc, &items[i], opts); i += 1; }
    i = 1;
    while (i < items.len) {
        const key = items[i]; const kser = try serializeCompound(alloc, key);
        let j = i;
        while (j > 0 && std.mem.lessThan(u8, kser, try serializeCompound(alloc, items[j - 1]))) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key; i += 1;
    }
}
fn normSimple(alloc: std.mem.Allocator, node: *SimpleSelector, opts: NormalizeOptions): anyerror!void {
    const html = opts.mode == NormalizeMode.html;
    switch (node.*) {
        SimpleSelector.universal(u) => { if (html) { if (ns := u.namespace) node.*.universal.namespace = try allocLower(alloc, ns); } },
        SimpleSelector.tag(t) => { if (html) { node.*.tag.name = try allocLower(alloc, t.name); if (ns := t.namespace) node.*.tag.namespace = try allocLower(alloc, ns); } },
        SimpleSelector.attr_presence(a) => { if (html) { node.*.attr_presence.name = try allocLower(alloc, a.name); if (ns := a.namespace) node.*.attr_presence.namespace = try allocLower(alloc, ns); } },
        SimpleSelector.attr_value(a) => {
            if (html) { node.*.attr_value.name = try allocLower(alloc, a.name); if (ns := a.namespace) node.*.attr_value.namespace = try allocLower(alloc, ns); }
            const ci = (a.modifier != null && a.modifier.? == AttrModifier.i) || (a.modifier == null && containsCI(opts.attributes_with_normalized_values, a.name));
            if (ci) node.*.attr_value.value = try allocLower(alloc, a.value);
            if (!opts.allow_unspecified_case_sensitivity_for_attributes && a.modifier == null) node.*.attr_value.modifier = if (ci) AttrModifier.i else AttrModifier.s;
        },
        SimpleSelector.pc(p) => { node.*.pc.name = try allocLower(alloc, p.name); },
        SimpleSelector.fpc_is(f) => { node.*.fpc_is.name = try allocLower(alloc, f.name); try normList(alloc, node.*.fpc_is.list, opts); },
        SimpleSelector.fpc_where(f) => { node.*.fpc_where.name = try allocLower(alloc, f.name); try normList(alloc, node.*.fpc_where.list, opts); },
        SimpleSelector.fpc_not(f) => { node.*.fpc_not.name = try allocLower(alloc, f.name); try normList(alloc, node.*.fpc_not.list, opts); },
        SimpleSelector.combinator(c) => { try normCompound(alloc, c.left, opts); },
        else => {},
    }
}
fn normCompound(alloc: std.mem.Allocator, comp: *CompoundSelector, opts: NormalizeOptions): anyerror!void {
    let i: usize = 0;
    while (i < comp.list.len) { try normSimple(alloc, &comp.list[i], opts); i += 1; }
    i = 1;
    while (i < comp.list.len) {
        const key = comp.list[i];
        let j = i;
        while (j > 0 && try lessSimple(alloc, key, comp.list[j - 1])) { comp.list[j] = comp.list[j - 1]; j -= 1; }
        comp.list[j] = key; i += 1;
    }
}

pub fn normalize(alloc: std.mem.Allocator, selector: *Selector, opts: NormalizeOptions): anyerror!*Selector {
    switch (selector.*) {
        Selector.list(_) => try normList(alloc, selector.*.list.list, opts),
        Selector.compound(_) => try normCompound(alloc, &selector.*.compound, opts),
        Selector.simple(_) => try normSimple(alloc, &selector.*.simple, opts),
    }
    return selector;
}
