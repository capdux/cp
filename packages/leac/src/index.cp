// Source: npm/leac@0.7.0 (https://github.com/mxxii/leac.git, MIT) | Upstream LOC: 131 -> CP LOC: 156 (119.1%)
// Composable sticky lexer / tokenizer backed by `regex-lite`.
const std = @import("std");
import { RegexLite } from "../../regex-lite/src/index.cp";

pub const LeacError = error{ EmptyRuleName, EmptyStringRule, GlobalFlagNotAllowed, InvalidPattern };
pub struct Options { line_numbers: bool = false }
pub struct Position { line: usize, column: usize }

pub struct PositionQuery {
    allocator: std.mem.Allocator, offsets: std.ArrayList(i64), line_index: usize,
    pub static fn init(allocator: std.mem.Allocator, str: []const u8): anyerror!PositionQuery {
        let offsets: std.ArrayList(i64) = .empty;
        errdefer offsets.deinit(allocator);
        try offsets.append(allocator, -1);
        let idx: usize = 0;
        while (idx < str.len) { if (str[idx] == '\n') try offsets.append(allocator, @as(i64, @intCast(idx))); idx += 1; }
        return PositionQuery{ allocator: allocator, offsets: offsets, line_index: 1 };
    }
    pub fn deinit(*_) { _.offsets.deinit(_.allocator); }
    pub fn query(*_, offset: usize): Position {
        const off = @as(i64, @intCast(offset));
        while (_.line_index > 1 && off < _.offsets.items[_.line_index - 1]) _.line_index -= 1;
        while (_.line_index < _.offsets.items.len && off > _.offsets.items[_.line_index]) _.line_index += 1;
        return Position{ line: _.line_index, column: @as(usize, @intCast(off - _.offsets.items[_.line_index - 1])) };
    }
}

pub struct Token {
    state: []const u8, name: []const u8, text: []const u8, text_owned: bool,
    offset: usize, len: usize, line: usize, column: usize,
}

pub struct LexerResult {
    allocator: std.mem.Allocator, tokens: std.ArrayList(Token), offset: usize, complete: bool,
    pub fn deinit(*_) {
        for (tok of _.tokens.items) { if (tok.text_owned) _.allocator.free(tok.text); }
        _.tokens.deinit(_.allocator);
    }
}

pub type CustomMatcherFn = *const fn ([]const u8, usize): usize;
pub type ReplacerFn = *const fn (std.mem.Allocator, []const u8): anyerror![]u8;
pub union(enum) RuleKind { exact_name, exact_str: []const u8, regex: []const u8, custom: CustomMatcherFn }

pub struct Rule {
    name: []const u8, kind: RuleKind = RuleKind.exact_name, flags: []const u8 = "",
    discard: bool = false, push: (*const Lexer)? = null, pop: bool = false,
    replace_str: ([]const u8)? = null, replace_fn: ReplacerFn? = null,
    pub static fn literal(name: []const u8): Rule { return Rule{ name: name, kind: RuleKind.exact_name }; }
    pub static fn string(name: []const u8, str: []const u8): Rule { return Rule{ name: name, kind: RuleKind{ exact_str: str } }; }
    pub static fn regex(name: []const u8, pattern: []const u8, flags: []const u8): Rule { return Rule{ name: name, kind: RuleKind{ regex: pattern }, flags: flags }; }
    pub static fn replacement(name: []const u8, pattern: []const u8, flags: []const u8, replace_str: []const u8): Rule { return Rule{ name: name, kind: RuleKind{ regex: pattern }, flags: flags, replace_str: replace_str }; }
    pub static fn custom(name: []const u8, matcher: CustomMatcherFn): Rule { return Rule{ name: name, kind: RuleKind{ custom: matcher } }; }
}

pub fn escapeRegExp(allocator: std.mem.Allocator, str: []const u8): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (ch of str) {
        if (std.mem.indexOfScalar(u8, "-[]{}()*+!<=:?./\\^$|#, \t\n\r\x0c", ch) != null) try out.append(allocator, '\\');
        try out.append(allocator, ch);
    }
    return out.toOwnedSlice(allocator);
}

pub fn matchStickyPattern(pattern: []const u8, input: []const u8, offset: usize, ci: bool): usize {
    if (offset > input.len) return 0;
    const re = RegexLite.compile(pattern);
    if (!re.isOk()) return 0;
    if (!ci) {
        const m = re.find(input[offset..]);
        return if (m.matched && m.start == 0) m.end else 0;
    }
    let ibuf: [1024]u8 = undefined;
    const ilen = @min(input.len - offset, ibuf.len);
    const m = re.find(std.ascii.lowerString(ibuf[0..ilen], input[offset .. offset + ilen]));
    return if (m.matched && m.start == 0) m.end else 0;
}

fn applyReplaceTemplate(allocator: std.mem.Allocator, matched: []const u8, tmpl: []const u8): anyerror![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < tmpl.len) {
        if (tmpl[i] == '$' && i + 1 < tmpl.len) {
            if (tmpl[i + 1] == '&') { try out.appendSlice(allocator, matched); i += 2; continue; }
            if (tmpl[i + 1] == '$') { try out.append(allocator, '$'); i += 2; continue; }
        }
        try out.append(allocator, tmpl[i]);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

pub struct Lexer {
    rules: []const Rule, state: []const u8, options: Options,

    pub static fn init(rules: []const Rule, state: []const u8, options: Options): anyerror!Lexer {
        for (rule of rules) {
            if (rule.name.len == 0) return LeacError.EmptyRuleName;
            switch (rule.kind) {
                RuleKind.exact_str(s) => { if (s.len == 0) return LeacError.EmptyStringRule; },
                RuleKind.regex(_) => { if (std.mem.indexOfScalar(u8, rule.flags, 'g') != null) return LeacError.GlobalFlagNotAllowed; },
                else => {},
            }
        }
        return Lexer{ rules: rules, state: state, options: options };
    }

    pub fn lex(allocator: std.mem.Allocator, str: []const u8, offset: usize): anyerror!LexerResult {
        let pos_query: PositionQuery? = if (_.options.line_numbers) try PositionQuery.init(allocator, str) else null;
        defer { if (pos_query != null) pos_query.?.deinit(); }
        let pos = Position{ line: 0, column: 0 };
        let cur = offset;
        let tokens: std.ArrayList(Token) = .empty;
        errdefer { for (t of tokens.items) { if (t.text_owned) allocator.free(t.text); } tokens.deinit(allocator); }
        let should_pop = false;
        while (cur < str.len && !should_pop) {
            let any_match = false;
            for (rule of _.rules) {
                const mlen: usize = switch (rule.kind) {
                    RuleKind.exact_name => if (std.mem.startsWith(u8, str[cur..], rule.name)) rule.name.len else 0,
                    RuleKind.exact_str(s) => if (std.mem.startsWith(u8, str[cur..], s)) s.len else 0,
                    RuleKind.regex(pat) => matchStickyPattern(pat, str, cur, std.mem.indexOfScalar(u8, rule.flags, 'i') != null),
                    RuleKind.custom(cb) => cb(str, cur),
                };
                if (mlen == 0) continue;
                const matched = str[cur .. cur + mlen];
                if (!rule.discard) {
                    if (pos_query != null) pos = pos_query.?.query(cur);
                    let out_text: []const u8 = matched;
                    let owned = false;
                    if (rfn := rule.replace_fn) { out_text = try rfn(allocator, matched); owned = true; }
                    else if (rstr := rule.replace_str) { out_text = try applyReplaceTemplate(allocator, matched, rstr); owned = true; }
                    try tokens.append(allocator, Token{ state: _.state, name: rule.name, text: out_text, text_owned: owned, offset: cur, len: mlen, line: pos.line, column: pos.column });
                }
                cur += mlen;
                any_match = true;
                if (sub := rule.push) {
                    let sub_res = try sub.lex(allocator, str, cur);
                    defer sub_res.tokens.deinit(allocator);
                    try tokens.appendSlice(allocator, sub_res.tokens.items);
                    cur = sub_res.offset;
                }
                if (rule.pop) should_pop = true;
                break;
            }
            if (!any_match) break;
        }
        return LexerResult{ allocator: allocator, tokens: tokens, offset: cur, complete: str.len <= cur };
    }
}

pub fn createLexer(rules: []const Rule, state: []const u8, options: Options): anyerror!Lexer { return Lexer.init(rules, state, options); }
pub fn createLexerWithOptions(rules: []const Rule, options: Options): anyerror!Lexer { return Lexer.init(rules, "", options); }
