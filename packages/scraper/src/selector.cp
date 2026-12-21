// scraper/src/selector.cp
// Full CSS3/CSS4 selector parser and DOM matcher matching crates.io/scraper@0.29.0 (src/selector.rs).

const std = @import("std");
import { ManagedVec } from "cap:col";

import { eqIgnoreCase, isSpace, isAlnum, isDigit, startsWith, endsWith } from "cap:ascii";
import { SelectorErrorKind, ScraperError, SelectorError } from "./error.cp";
import { CaseSensitivity, eqWithCase, NodeKind, ElementData, NONE_ID, DomTree } from "./node.cp";

/// CSS combinator connecting two compound selectors.
pub enum Combinator: u8 {
    Descendant = 0,     // A B
    Child = 1,          // A > B
    NextSibling = 2,    // A + B
    LaterSibling = 3,   // A ~ B
}

/// Attribute selector match operator.
pub enum AttrOp: u8 {
    Exists = 0,         // [attr]
    Equals = 1,         // [attr=val]
    Includes = 2,       // [attr~=val]
    DashMatch = 3,      // [attr|=val]
    Prefix = 4,         // [attr^=val]
    Suffix = 5,         // [attr$=val]
    Substring = 6,      // [attr*=val]
}

/// Supported structural & functional CSS pseudo-classes.
pub enum PseudoKind: u8 {
    FirstChild = 0,
    LastChild = 1,
    OnlyChild = 2,
    FirstOfType = 3,
    LastOfType = 4,
    OnlyOfType = 5,
    Empty = 6,
    Root = 7,
    NthChild = 8,
    NthLastChild = 9,
    NthOfType = 10,
    NthLastOfType = 11,
    Not = 12,
    Is = 13,
    Where = 14,
    AnyLink = 15,
    Disabled = 16,
    Enabled = 17,
    Checked = 18,
}

/// Parsed `An+B` formula for `:nth-child()` and related pseudo-classes.
pub struct AnPlusB {
    pub a: i32,
    pub b: i32,

    pub fn matchesIndex(one_based_idx: usize): bool {
        const n: i32 = @intCast(one_based_idx);
        if (_.a == 0) {
            return n == _.b;
        }
        const diff = n - _.b;
        if (_.a > 0) {
            return diff >= 0 and @mod(diff, _.a) == 0;
        }
        return diff <= 0 and @mod(-diff, -_.a) == 0;
    }
}

/// Kind of simple selector inside a compound selector.
pub enum SimpleKind: u8 {
    Universal = 0,
    Type = 1,
    Id = 2,
    Class = 3,
    Attribute = 4,
    Pseudo = 5,
}

/// Single simple selector component.
pub struct SimpleSelector {
    pub kind: SimpleKind,
    pub name: []u8,
    pub value: []u8,
    pub attr_op: AttrOp,
    pub case_sensitivity: CaseSensitivity,
    pub pseudo_kind: PseudoKind,
    pub nth: AnPlusB,
    pub sub_selector: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        if (_.value.len > 0) unsafe { allocator.free(_.value); }
        if (_.sub_selector.len > 0) unsafe { allocator.free(_.sub_selector); }
    }
}

/// A sequence of simple selectors without combinators (e.g., `div.card#main[data-x="1"]`).
pub struct CompoundSelector {
    pub simples: std.ArrayList(SimpleSelector),

    pub static fn init(): CompoundSelector {
        return CompoundSelector { simples: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.simples.items.len) {
            _.simples.items[i].deinit(allocator);
            i += 1;
        }
        _.simples.deinit(allocator);
    }
}

/// A chain of compound selectors joined by combinators (e.g., `ul > li.active + li`).
pub struct ComplexSelector {
    pub compounds: std.ArrayList(CompoundSelector),
    pub combinators: std.ArrayList(Combinator),

    pub static fn init(): ComplexSelector {
        return ComplexSelector { compounds: .empty, combinators: .empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.compounds.items.len) {
            _.compounds.items[i].deinit(allocator);
            i += 1;
        }
        _.compounds.deinit(allocator);
        _.combinators.deinit(allocator);
    }

    /// Computes CSS specificity tuple `(ids, classes_attrs_pseudos, types)`.
    pub fn specificity(): [3]u32 {
        let spec: [3]u32 = [0, 0, 0];
        for (comp of _.compounds.items) {
            for (s of comp.simples.items) {
                switch (s.kind) {
                    SimpleKind.Id => spec[0] += 1,
                    SimpleKind.Class, SimpleKind.Attribute => spec[1] += 1,
                    SimpleKind.Pseudo => {
                        if (s.pseudo_kind != PseudoKind.Where) {
                            spec[1] += 1;
                        }
                    },
                    SimpleKind.Type => spec[2] += 1,
                    SimpleKind.Universal => {},
                }
            }
        }
        return spec;
    }
}

/// Compiled CSS selector list (`scraper::Selector`).
pub struct Selector {
    pub allocator: std.mem.Allocator,
    pub source: []u8,
    pub selectors: std.ArrayList(ComplexSelector),

    /// Parses a CSS selector list (comma-separated) into a compiled `Selector`.
    pub static fn parse(allocator: std.mem.Allocator, input: []const u8): !Selector {
        let err_out = SelectorError.ok();
        return Selector.parseWithError(allocator, input, &err_out);
    }

    /// Parses a CSS selector list, populating `err_out` on failure.
    pub static fn parseWithError(allocator: std.mem.Allocator, input: []const u8, err_out: *SelectorError): !Selector {
        let parser = SelectorParser.init(allocator, input, err_out);
        let list = ManagedVec<ComplexSelector>.init(allocator);
        errdefer {
            let i: usize = 0;
            while (i < list.items.len) {
                list.items[i].deinit(allocator);
                i += 1;
            }
            list.deinit();
        }

        parser.skipWs();
        if (parser.isEof()) {
            err_out.* = SelectorError.init(SelectorErrorKind.EmptySelector, parser.pos, "");
            return ScraperError.EmptySelector;
        }

        while (true) {
            const complex = try parser.parseComplex();
            try list.push(complex);
            parser.skipWs();
            if (parser.isEof()) break;
            if (parser.peek() == ',') {
                parser.pos += 1;
                parser.skipWs();
                if (parser.isEof()) {
                    err_out.* = SelectorError.init(SelectorErrorKind.EmptySelector, parser.pos, ",");
                    return ScraperError.EmptySelector;
                }
                continue;
            }
            err_out.* = SelectorError.init(SelectorErrorKind.UnexpectedToken, parser.pos, input[parser.pos .. parser.pos + 1]);
            return ScraperError.UnexpectedToken;
        }

        const src_dup = try unsafe { allocator.dupe(u8, input) };
        return Selector {
            allocator: allocator,
            source: src_dup,
            selectors: list,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.selectors.items.len) {
            _.selectors.items[i].deinit(_.allocator);
            i += 1;
        }
        _.selectors.deinit(_.allocator);
        unsafe { _.allocator.free(_.source); }
    }

    /// Returns true if the element at `node_id` in `tree` matches any selector in this list.
    pub fn matchesNode(tree: *const DomTree, node_id: usize): bool {
        if (node_id == NONE_ID or node_id >= tree.nodes.items.len) return false;
        if (tree.nodes.items[node_id].value.kind != NodeKind.Element) return false;
        for (complex of _.selectors.items) {
            if (matchComplex(_.allocator, tree, node_id, &complex)) {
                return true;
            }
        }
        return false;
    }

    /// Returns the number of comma-separated selectors in this list.
    pub fn len(): usize {
        return _.selectors.items.len;
    }
}

fn isIdentStart(c: u8): bool {
    return isAlnum(c) or c == '_' or c == '-' or c >= 0x80;
}

fn isIdentChar(c: u8): bool {
    return isAlnum(c) or c == '_' or c == '-' or c >= 0x80;
}

struct SelectorParser {
    allocator: std.mem.Allocator,
    input: []const u8,
    pos: usize,
    err_out: *SelectorError,

    static fn init(allocator: std.mem.Allocator, input: []const u8, err_out: *SelectorError): SelectorParser {
        return SelectorParser {
            allocator: allocator,
            input: input,
            pos: 0,
            err_out: err_out,
        };
    }

    fn isEof(): bool { return _.pos >= _.input.len; }
    fn peek(): u8 { return if (_.pos < _.input.len) _.input[_.pos] else 0; }
    fn skipWs(*_) {
        while (_.pos < _.input.len and isSpace(_.input[_.pos])) _.pos += 1;
    }

    fn fail(*_, kind: SelectorErrorKind): ScraperError {
        const tok = if (_.pos < _.input.len) _.input[_.pos .. _.pos + 1] else "";
        _.err_out.* = SelectorError.init(kind, _.pos, tok);
        return _.err_out.toError();
    }

    fn parseIdent(*_): ![]const u8 {
        const start = _.pos;
        while (_.pos < _.input.len and isIdentChar(_.input[_.pos])) {
            _.pos += 1;
        }
        if (_.pos == start) return _.fail(SelectorErrorKind.ExpectedIdent);
        return _.input[start.._.pos];
    }

    fn parseQuotedOrIdent(*_): ![]const u8 {
        if (_.isEof()) return _.fail(SelectorErrorKind.ExpectedAttributeValue);
        const q = _.peek();
        if (q == '"' or q == '\'') {
            _.pos += 1;
            const start = _.pos;
            while (_.pos < _.input.len and _.input[_.pos] != q) {
                if (_.input[_.pos] == '\\' and _.pos + 1 < _.input.len) {
                    _.pos += 2;
                } else {
                    _.pos += 1;
                }
            }
            if (_.isEof()) return _.fail(SelectorErrorKind.UnexpectedEof);
            const slice = _.input[start.._.pos];
            _.pos += 1;
            return slice;
        }
        return _.parseIdent();
    }

    fn parseComplex(*_): !ComplexSelector {
        let complex = ComplexSelector.init();
        errdefer complex.deinit(_.allocator);

        _.skipWs();
        const first = try _.parseCompound();
        try complex.compounds.append(_.allocator, first);

        while (true) {
            const ws_start = _.pos;
            _.skipWs();
            const had_ws = _.pos > ws_start;
            if (_.isEof() or _.peek() == ',' or _.peek() == ')') break;

            let comb: Combinator = Combinator.Descendant;
            let explicit_comb = false;
            const c = _.peek();
            if (c == '>') {
                comb = Combinator.Child;
                explicit_comb = true;
                _.pos += 1;
            } else if (c == '+') {
                comb = Combinator.NextSibling;
                explicit_comb = true;
                _.pos += 1;
            } else if (c == '~') {
                comb = Combinator.LaterSibling;
                explicit_comb = true;
                _.pos += 1;
            } else if (!had_ws) {
                break;
            }

            if (explicit_comb) _.skipWs();
            if (_.isEof() or _.peek() == ',' or _.peek() == ')') {
                return _.fail(SelectorErrorKind.DanglingCombinator);
            }
            const next_comp = try _.parseCompound();
            try complex.combinators.append(_.allocator, comb);
            try complex.compounds.append(_.allocator, next_comp);
        }
        return complex;
    }

    fn parseCompound(*_): !CompoundSelector {
        let comp = CompoundSelector.init();
        errdefer comp.deinit(_.allocator);

        let count: usize = 0;
        while (!_.isEof()) {
            const c = _.peek();
            if (isSpace(c) or c == ',' or c == '>' or c == '+' or c == '~' or c == ')') break;

            if (c == '*') {
                _.pos += 1;
                try comp.simples.append(_.allocator, SimpleSelector {
                    kind: SimpleKind.Universal,
                    name: &.{}, value: &.{}, attr_op: AttrOp.Exists,
                    case_sensitivity: CaseSensitivity.AsciiCaseInsensitive,
                    pseudo_kind: PseudoKind.Root, nth: AnPlusB { a: 0, b: 0 }, sub_selector: &.{},
                });
                count += 1;
            } else if (c == '#') {
                _.pos += 1;
                const id_name = try _.parseIdent();
                try comp.simples.append(_.allocator, SimpleSelector {
                    kind: SimpleKind.Id,
                    name: try unsafe { _.allocator.dupe(u8, id_name) }, value: &.{}, attr_op: AttrOp.Exists,
                    case_sensitivity: CaseSensitivity.CaseSensitive,
                    pseudo_kind: PseudoKind.Root, nth: AnPlusB { a: 0, b: 0 }, sub_selector: &.{},
                });
                count += 1;
            } else if (c == '.') {
                _.pos += 1;
                const cls_name = try _.parseIdent();
                try comp.simples.append(_.allocator, SimpleSelector {
                    kind: SimpleKind.Class,
                    name: try unsafe { _.allocator.dupe(u8, cls_name) }, value: &.{}, attr_op: AttrOp.Exists,
                    case_sensitivity: CaseSensitivity.CaseSensitive,
                    pseudo_kind: PseudoKind.Root, nth: AnPlusB { a: 0, b: 0 }, sub_selector: &.{},
                });
                count += 1;
            } else if (c == '[') {
                const attr_sel = try _.parseAttrSelector();
                try comp.simples.append(_.allocator, attr_sel);
                count += 1;
            } else if (c == ':') {
                const pseudo_sel = try _.parsePseudoSelector();
                try comp.simples.append(_.allocator, pseudo_sel);
                count += 1;
            } else if (count == 0 and isIdentStart(c)) {
                const tag = try _.parseIdent();
                try comp.simples.append(_.allocator, SimpleSelector {
                    kind: SimpleKind.Type,
                    name: try unsafe { _.allocator.dupe(u8, tag) }, value: &.{}, attr_op: AttrOp.Exists,
                    case_sensitivity: CaseSensitivity.AsciiCaseInsensitive,
                    pseudo_kind: PseudoKind.Root, nth: AnPlusB { a: 0, b: 0 }, sub_selector: &.{},
                });
                count += 1;
            } else {
                return _.fail(SelectorErrorKind.UnexpectedToken);
            }
        }
        if (count == 0) return _.fail(SelectorErrorKind.UnexpectedToken);
        return comp;
    }

    fn parseAttrSelector(*_): !SimpleSelector {
        _.pos += 1; // skip '['
        _.skipWs();
        if (_.isEof() or !isIdentStart(_.peek())) return _.fail(SelectorErrorKind.ExpectedAttributeName);
        const attr_name = try _.parseIdent();
        _.skipWs();

        let op: AttrOp = AttrOp.Exists;
        let val: []const u8 = "";
        let cs: CaseSensitivity = CaseSensitivity.CaseSensitive;

        if (!_.isEof() and _.peek() != ']') {
            const c = _.peek();
            if (c == '=') {
                op = AttrOp.Equals;
                _.pos += 1;
            } else if (_.pos + 1 < _.input.len and _.input[_.pos + 1] == '=') {
                if (c == '~') op = AttrOp.Includes
                else if (c == '|') op = AttrOp.DashMatch
                else if (c == '^') op = AttrOp.Prefix
                else if (c == '$') op = AttrOp.Suffix
                else if (c == '*') op = AttrOp.Substring
                else return _.fail(SelectorErrorKind.ExpectedAttributeOperator);
                _.pos += 2;
            } else {
                return _.fail(SelectorErrorKind.ExpectedAttributeOperator);
            }
            _.skipWs();
            val = try _.parseQuotedOrIdent();
            _.skipWs();
            if (!_.isEof() and (_.peek() == 'i' or _.peek() == 'I')) {
                cs = CaseSensitivity.AsciiCaseInsensitive;
                _.pos += 1;
                _.skipWs();
            } else if (!_.isEof() and (_.peek() == 's' or _.peek() == 'S')) {
                cs = CaseSensitivity.CaseSensitive;
                _.pos += 1;
                _.skipWs();
            }
        }

        if (_.isEof() or _.peek() != ']') return _.fail(SelectorErrorKind.ExpectedClosingBracket);
        _.pos += 1;

        return SimpleSelector {
            kind: SimpleKind.Attribute,
            name: try unsafe { _.allocator.dupe(u8, attr_name) },
            value: if (val.len > 0) try unsafe { _.allocator.dupe(u8, val) } else &.{} ,
            attr_op: op,
            case_sensitivity: cs,
            pseudo_kind: PseudoKind.Root,
            nth: AnPlusB { a: 0, b: 0 },
            sub_selector: &.{},
        };
    }

    fn readParenContent(*_): ![]const u8 {
        if (_.isEof() or _.peek() != '(') return _.fail(SelectorErrorKind.UnexpectedToken);
        _.pos += 1;
        const start = _.pos;
        let depth: usize = 1;
        while (_.pos < _.input.len and depth > 0) {
            const ch = _.input[_.pos];
            if (ch == '(') depth += 1
            else if (ch == ')') depth -= 1;
            if (depth > 0) _.pos += 1;
        }
        if (depth != 0) return _.fail(SelectorErrorKind.ExpectedClosingParen);
        const content = _.input[start.._.pos];
        _.pos += 1; // skip ')'
        return content;
    }

    fn parsePseudoSelector(*_): !SimpleSelector {
        _.pos += 1; // skip ':'
        if (!_.isEof() and _.peek() == ':') {
            return _.fail(SelectorErrorKind.UnsupportedPseudoClass);
        }
        const pname = try _.parseIdent();

        let pkind: PseudoKind = PseudoKind.Root;
        let nth = AnPlusB { a: 0, b: 0 };
        let empty_sub: [0]u8 = undefined;
        let sub_sel: []u8 = empty_sub[0..];

        if (eqIgnoreCase(pname, "first-child")) pkind = PseudoKind.FirstChild
        else if (eqIgnoreCase(pname, "last-child")) pkind = PseudoKind.LastChild
        else if (eqIgnoreCase(pname, "only-child")) pkind = PseudoKind.OnlyChild
        else if (eqIgnoreCase(pname, "first-of-type")) pkind = PseudoKind.FirstOfType
        else if (eqIgnoreCase(pname, "last-of-type")) pkind = PseudoKind.LastOfType
        else if (eqIgnoreCase(pname, "only-of-type")) pkind = PseudoKind.OnlyOfType
        else if (eqIgnoreCase(pname, "empty")) pkind = PseudoKind.Empty
        else if (eqIgnoreCase(pname, "root")) pkind = PseudoKind.Root
        else if (eqIgnoreCase(pname, "any-link") or eqIgnoreCase(pname, "link")) pkind = PseudoKind.AnyLink
        else if (eqIgnoreCase(pname, "disabled")) pkind = PseudoKind.Disabled
        else if (eqIgnoreCase(pname, "enabled")) pkind = PseudoKind.Enabled
        else if (eqIgnoreCase(pname, "checked")) pkind = PseudoKind.Checked
        else if (eqIgnoreCase(pname, "nth-child") or eqIgnoreCase(pname, "nth-last-child") or
                 eqIgnoreCase(pname, "nth-of-type") or eqIgnoreCase(pname, "nth-last-of-type")) {
            if (eqIgnoreCase(pname, "nth-child")) pkind = PseudoKind.NthChild
            else if (eqIgnoreCase(pname, "nth-last-child")) pkind = PseudoKind.NthLastChild
            else if (eqIgnoreCase(pname, "nth-of-type")) pkind = PseudoKind.NthOfType
            else pkind = PseudoKind.NthLastOfType;
            const raw = try _.readParenContent();
            nth = parseAnPlusB(raw) ?? return _.fail(SelectorErrorKind.InvalidNthExpression);
        } else if (eqIgnoreCase(pname, "not") or eqIgnoreCase(pname, "is") or eqIgnoreCase(pname, "where")) {
            if (eqIgnoreCase(pname, "not")) pkind = PseudoKind.Not
            else if (eqIgnoreCase(pname, "is")) pkind = PseudoKind.Is
            else pkind = PseudoKind.Where;
            const raw = try _.readParenContent();
            if (std.mem.trim(u8, raw, " \t\r\n").len == 0) {
                return _.fail(SelectorErrorKind.EmptyNegation);
            }
            // Validate inner selector syntax immediately.
            let sub_compiled = try Selector.parseWithError(_.allocator, raw, _.err_out);
            sub_compiled.deinit();
            sub_sel = try unsafe { _.allocator.dupe(u8, raw) };
        } else {
            return _.fail(SelectorErrorKind.UnsupportedPseudoClass);
        }

        return SimpleSelector {
            kind: SimpleKind.Pseudo,
            name: &.{}, value: &.{}, attr_op: AttrOp.Exists,
            case_sensitivity: CaseSensitivity.AsciiCaseInsensitive,
            pseudo_kind: pkind,
            nth: nth,
            sub_selector: sub_sel,
        };
    }
}

/// Parses CSS `An+B` expressions (`odd`, `even`, `2n+1`, `-n+3`, `5`, etc.).
pub fn parseAnPlusB(raw: []const u8): AnPlusB? {
    const s = std.mem.trim(u8, raw, " \t\r\n");
    if (s.len == 0) return null;
    if (eqIgnoreCase(s, "odd")) return AnPlusB { a: 2, b: 1 };
    if (eqIgnoreCase(s, "even")) return AnPlusB { a: 2, b: 0 };

    // Find 'n' or 'N'
    let n_pos: usize? = null;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == 'n' or s[i] == 'N') {
            n_pos = i;
            break;
        }
        i += 1;
    }

    if (n_pos == null) {
        const b_val = std.fmt.parseInt(i32, s, 10) catch return null;
        return AnPlusB { a: 0, b: b_val };
    }

    const idx = n_pos.?;
    const a_part = std.mem.trim(u8, s[0..idx], " \t");
    let a_val: i32 = 1;
    if (a_part.len == 0 or std.mem.eql(u8, a_part, "+")) {
        a_val = 1;
    } else if (std.mem.eql(u8, a_part, "-")) {
        a_val = -1;
    } else {
        a_val = std.fmt.parseInt(i32, a_part, 10) catch return null;
    }

    const b_raw = std.mem.trim(u8, s[idx + 1 ..], " \t");
    let b_val: i32 = 0;
    if (b_raw.len > 0) {
        // Strip internal whitespace between sign and digits (e.g. "+ 1")
        let sign: i32 = 1;
        let k: usize = 0;
        if (b_raw[0] == '+') { sign = 1; k = 1; }
        else if (b_raw[0] == '-') { sign = -1; k = 1; }
        else return null;
        const digits = std.mem.trim(u8, b_raw[k..], " \t");
        if (digits.len == 0 or !isDigit(digits[0])) return null;
        const mag = std.fmt.parseInt(i32, digits, 10) catch return null;
        b_val = sign * mag;
    }
    return AnPlusB { a: a_val, b: b_val };
}

fn matchAttr(elem: *const ElementData, s: *const SimpleSelector): bool {
    const val_opt = elem.attr(s.name);
    if (val_opt == null) return false;
    const actual = val_opt.?;
    return switch (s.attr_op) {
        AttrOp.Exists => true,
        AttrOp.Equals => eqWithCase(actual, s.value, s.case_sensitivity),
        AttrOp.Includes => blk: {
            if (s.value.len == 0) break :blk false;
            let i: usize = 0;
            while (i < actual.len) {
                while (i < actual.len and isSpace(actual[i])) i += 1;
                const st = i;
                while (i < actual.len and !isSpace(actual[i])) i += 1;
                if (i > st and eqWithCase(actual[st..i], s.value, s.case_sensitivity)) {
                    break :blk true;
                }
            }
            break :blk false;
        },
        AttrOp.DashMatch => blk: {
            if (eqWithCase(actual, s.value, s.case_sensitivity)) break :blk true;
            if (actual.len > s.value.len and actual[s.value.len] == '-') {
                break :blk eqWithCase(actual[0..s.value.len], s.value, s.case_sensitivity);
            }
            break :blk false;
        },
        AttrOp.Prefix => blk: {
            if (s.value.len == 0 or actual.len < s.value.len) break :blk false;
            break :blk eqWithCase(actual[0..s.value.len], s.value, s.case_sensitivity);
        },
        AttrOp.Suffix => blk: {
            if (s.value.len == 0 or actual.len < s.value.len) break :blk false;
            break :blk eqWithCase(actual[actual.len - s.value.len ..], s.value, s.case_sensitivity);
        },
        AttrOp.Substring => blk: {
            if (s.value.len == 0 or actual.len < s.value.len) break :blk false;
            let i: usize = 0;
            while (i + s.value.len <= actual.len) {
                if (eqWithCase(actual[i .. i + s.value.len], s.value, s.case_sensitivity)) {
                    break :blk true;
                }
                i += 1;
            }
            break :blk false;
        },
    };
}

fn elementChildIndex(tree: *const DomTree, node_id: usize, from_end: bool, same_type: bool): usize {
    const my_tag = tree.nodes.items[node_id].value.element.tag_name;
    let idx: usize = 1;
    let cur = if (from_end) tree.nodes.items[node_id].next_sibling else tree.nodes.items[node_id].prev_sibling;
    while (cur != NONE_ID) {
        if (tree.nodes.items[cur].value.kind == NodeKind.Element) {
            if (!same_type or eqIgnoreCase(tree.nodes.items[cur].value.element.tag_name, my_tag)) {
                idx += 1;
            }
        }
        cur = if (from_end) tree.nodes.items[cur].next_sibling else tree.nodes.items[cur].prev_sibling;
    }
    return idx;
}

fn matchPseudo(allocator: std.mem.Allocator, tree: *const DomTree, node_id: usize, s: *const SimpleSelector): bool {
    const elem = &tree.nodes.items[node_id].value.element;
    return switch (s.pseudo_kind) {
        PseudoKind.FirstChild => tree.prevElementSibling(node_id) == NONE_ID,
        PseudoKind.LastChild => tree.nextElementSibling(node_id) == NONE_ID,
        PseudoKind.OnlyChild => tree.prevElementSibling(node_id) == NONE_ID and tree.nextElementSibling(node_id) == NONE_ID,
        PseudoKind.FirstOfType => elementChildIndex(tree, node_id, false, true) == 1,
        PseudoKind.LastOfType => elementChildIndex(tree, node_id, true, true) == 1,
        PseudoKind.OnlyOfType => elementChildIndex(tree, node_id, false, true) == 1 and elementChildIndex(tree, node_id, true, true) == 1,
        PseudoKind.Empty => blk: {
            let child = tree.nodes.items[node_id].first_child;
            while (child != NONE_ID) {
                const k = tree.nodes.items[child].value.kind;
                if (k == NodeKind.Element) break :blk false;
                if (k == NodeKind.Text and tree.nodes.items[child].value.text_data.len > 0) break :blk false;
                child = tree.nodes.items[child].next_sibling;
            }
            break :blk true;
        },
        PseudoKind.Root => tree.parentElement(node_id) == NONE_ID,
        PseudoKind.NthChild => s.nth.matchesIndex(elementChildIndex(tree, node_id, false, false)),
        PseudoKind.NthLastChild => s.nth.matchesIndex(elementChildIndex(tree, node_id, true, false)),
        PseudoKind.NthOfType => s.nth.matchesIndex(elementChildIndex(tree, node_id, false, true)),
        PseudoKind.NthLastOfType => s.nth.matchesIndex(elementChildIndex(tree, node_id, true, true)),
        PseudoKind.AnyLink => (eqIgnoreCase(elem.tag_name, "a") or eqIgnoreCase(elem.tag_name, "area") or eqIgnoreCase(elem.tag_name, "link")) and elem.attr("href") != null,
        PseudoKind.Disabled => elem.attr("disabled") != null,
        PseudoKind.Enabled => elem.attr("disabled") == null,
        PseudoKind.Checked => elem.attr("checked") != null or elem.attr("selected") != null,
        PseudoKind.Not => blk: {
            let sub = Selector.parse(allocator, s.sub_selector) catch break :blk false;
            defer sub.deinit();
            break :blk !sub.matchesNode(tree, node_id);
        },
        PseudoKind.Is, PseudoKind.Where => blk: {
            let sub = Selector.parse(allocator, s.sub_selector) catch break :blk false;
            defer sub.deinit();
            break :blk sub.matchesNode(tree, node_id);
        },
    };
}

fn matchCompound(allocator: std.mem.Allocator, tree: *const DomTree, node_id: usize, comp: *const CompoundSelector): bool {
    const elem = &tree.nodes.items[node_id].value.element;
    for (s of comp.simples.items) {
        const ok = switch (s.kind) {
            SimpleKind.Universal => true,
            SimpleKind.Type => eqIgnoreCase(elem.tag_name, s.name),
            SimpleKind.Id => elem.hasId(s.name, s.case_sensitivity),
            SimpleKind.Class => elem.hasClass(s.name, s.case_sensitivity),
            SimpleKind.Attribute => matchAttr(elem, &s),
            SimpleKind.Pseudo => matchPseudo(allocator, tree, node_id, &s),
        };
        if (!ok) return false;
    }
    return true;
}

fn matchComplexFrom(allocator: std.mem.Allocator, tree: *const DomTree, node_id: usize, complex: *const ComplexSelector, comp_idx: usize): bool {
    if (!matchCompound(allocator, tree, node_id, &complex.compounds.items[comp_idx])) {
        return false;
    }
    if (comp_idx == 0) return true;

    const comb = complex.combinators.items[comp_idx - 1];
    return switch (comb) {
        Combinator.Child => blk: {
            const p = tree.parentElement(node_id);
            if (p == NONE_ID) break :blk false;
            break :blk matchComplexFrom(allocator, tree, p, complex, comp_idx - 1);
        },
        Combinator.Descendant => blk: {
            let p = tree.parentElement(node_id);
            while (p != NONE_ID) {
                if (matchComplexFrom(allocator, tree, p, complex, comp_idx - 1)) break :blk true;
                p = tree.parentElement(p);
            }
            break :blk false;
        },
        Combinator.NextSibling => blk: {
            const prev = tree.prevElementSibling(node_id);
            if (prev == NONE_ID) break :blk false;
            break :blk matchComplexFrom(allocator, tree, prev, complex, comp_idx - 1);
        },
        Combinator.LaterSibling => blk: {
            let prev = tree.prevElementSibling(node_id);
            while (prev != NONE_ID) {
                if (matchComplexFrom(allocator, tree, prev, complex, comp_idx - 1)) break :blk true;
                prev = tree.prevElementSibling(prev);
            }
            break :blk false;
        },
    };
}

fn matchComplex(allocator: std.mem.Allocator, tree: *const DomTree, node_id: usize, complex: *const ComplexSelector): bool {
    if (complex.compounds.items.len == 0) return false;
    return matchComplexFrom(allocator, tree, node_id, complex, complex.compounds.items.len - 1);
}

export {
    Combinator,
    AttrOp,
    PseudoKind,
    AnPlusB,
    SimpleKind,
    SimpleSelector,
    CompoundSelector,
    ComplexSelector,
    Selector,
    parseAnPlusB,
};
