// Source: npm/moo@0.5.3 (https://github.com/tjvr/moo, BSD-3-Clause) | Upstream LOC: 645 -> CP LOC: 675 (104.7%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq, startsWith, findByte, rfindByte } from "cap:ascii";
import { RegexLite, RegexMatch } from "../../regex-lite/src/index.cp";

pub const MooError = error{
    InvalidPattern, EmptyMatchPattern, CaptureGroupNotAllowed, MissingLineBreaks,
    MultipleErrorRules, MultipleFallbackRules, FallbackAndErrorExclusive,
    InheritanceInStateless, StateSwitchInStateless, StateSwitchOnFallback,
    MissingState, InvalidPop, NonexistentIncludeState, InvalidRule, SyntaxError, OutOfMemory,
};

pub const Pattern = union(enum) { literal: string, regex: string };
pub type ValueTransformFn = *const fn (text: string) string;
pub type TypeTransformFn = *const fn (text: string) string?;

pub struct KeywordEntry {
    type_name: string;
    words: []const string;
}

pub struct KeywordMap {
    allocator: std.mem.Allocator;
    map: std.StringHashMap(string);

    pub static fn init(allocator: std.mem.Allocator, entries: []const KeywordEntry): MooError!KeywordMap {
        let m = std.StringHashMap(string).init(allocator);
        errdefer m.deinit();
        for (entry of entries) {
            for (word of entry.words) try m.put(word, entry.type_name);
        }
        return KeywordMap{ allocator: allocator, map: m };
    }
    pub fn deinit(*_) { _.map.deinit(); }
    pub fn lookup(text: string): string? { return _.map.get(text); }
}

pub fn keywords(allocator: std.mem.Allocator, entries: []const KeywordEntry): MooError!KeywordMap {
    return KeywordMap.init(allocator, entries);
}

pub struct RuleSpec {
    type_name: string = "";
    match: []const Pattern = &.{};
    include: string? = null;
    lineBreaks: bool = false;
    pop: u32 = 0;
    next: string? = null;
    push: string? = null;
    error_rule: bool = false;
    fallback: bool = false;
    value: ValueTransformFn? = null;
    type_fn: TypeTransformFn? = null;
    keywords: *const KeywordMap? = null;
}

pub struct StateSpec {
    name: string;
    rules: []const RuleSpec;
}

pub fn errorRule(type_name: string): RuleSpec { return RuleSpec{ type_name: type_name, error_rule: true, lineBreaks: true }; }
pub fn fallbackRule(type_name: string): RuleSpec { return RuleSpec{ type_name: type_name, fallback: true, lineBreaks: true }; }
pub fn includeState(state_name: string): RuleSpec { return RuleSpec{ include: state_name }; }

pub fn reEscape(allocator: std.mem.Allocator, s: string): MooError![]u8 {
    let out = OwnedBytes.init(allocator);
    for (ch of s) {
        if (ch == '-') {
            try out.appendSlice("\\x2d");
        } else if (findByte("/\\^$*+?.()|[]{}", ch, 0) != null) {
            try out.appendByte('\\');
            try out.appendByte(ch);
        } else {
            try out.appendByte(ch);
        }
    }
    return out.toOwnedSlice();
}

pub fn countCaptureGroups(pat: string): usize {
    let count: usize = 0;
    let in_class = false;
    let i: usize = 0;
    while (i < pat.len) : (i += 1) {
        const ch = pat[i];
        if (ch == '\\') { i += 1; continue; }
        if (in_class) { if (ch == ']') in_class = false; continue; }
        if (ch == '[') { in_class = true; }
        else if (ch == '(' && !(i + 1 < pat.len && pat[i + 1] == '?')) { count += 1; }
    }
    return count;
}

fn padLeft(allocator: std.mem.Allocator, s: string, length: usize): MooError![]u8 {
    if (s.len >= length) return unsafe { allocator.dupe(u8, s) };
    let out = try unsafe { allocator.alloc(u8, length) };
    const pad_len = length - s.len;
    for (i of 0..pad_len) out[i] = ' ';
    for (i of 0..s.len) out[pad_len + i] = s[i];
    return out;
}

fn lastNLines(allocator: std.mem.Allocator, input: string, num_lines: usize): MooError![]string {
    let position: usize = input.len;
    let line_breaks: usize = 0;
    while (position > 0) {
        if (found := rfindByte(input[0..position], '\n')) {
            line_breaks += 1;
            position = found;
            if (line_breaks == num_lines || position == 0) break;
        } else break;
    }
    const start_pos: usize = if (line_breaks < num_lines) 0 else position + 1;
    const tail = input[start_pos..];
    let lines = std.ArrayList(string).empty;
    errdefer lines.deinit(allocator);
    let cur: usize = 0;
    while (cur <= tail.len) {
        const nl = findByte(tail, '\n', cur) orelse tail.len;
        try lines.append(allocator, tail[cur..nl]);
        if (nl == tail.len) break;
        cur = nl + 1;
    }
    return lines.toOwnedSlice(allocator);
}

const CompiledRegex = struct { anchored: RegexLite, unanchored: RegexLite };
const CompiledMatcher = union(enum) { literal: string, regex: CompiledRegex };

const CompiledGroup = struct {
    defaultType: string,
    lineBreaks: bool,
    pop: bool,
    pop_raw: u32,
    next: string?,
    push: string?,
    error_rule: bool,
    fallback: bool,
    shouldThrow: bool,
    value: ValueTransformFn?,
    type_fn: TypeTransformFn?,
    keywords: *const KeywordMap?,
    matchers: []CompiledMatcher,
};

const CompiledState = struct {
    name: string,
    groups: []CompiledGroup,
    fast_groups: []CompiledGroup,
    fast: [256]usize?,
    error_group: CompiledGroup,
    has_fallback: bool,
};

fn defaultErrorGroup(): CompiledGroup {
    return CompiledGroup{
        defaultType: "error", lineBreaks: true, pop: false, pop_raw: 0,
        next: null, push: null, error_rule: true, fallback: false, shouldThrow: true,
        value: null, type_fn: null, keywords: null, matchers: &.{},
    };
}

fn patternLessThan(_ctx: void, a: Pattern, b: Pattern): bool {
    * = _ctx;
    switch (a) {
        .regex => return false,
        .literal => |la| switch (b) {
            .regex => return true,
            .literal => |lb| return la.len > lb.len,
        },
    }
}

fn compileRegexPattern(allocator: std.mem.Allocator, pat: string, line_breaks: bool): MooError!CompiledRegex {
    if (countCaptureGroups(pat) > 0) return MooError.CaptureGroupNotAllowed;
    const unanchored = RegexLite.compile(pat);
    if (!unanchored.isOk()) return MooError.InvalidPattern;
    if (unanchored.findAt("", 0).matched) return MooError.EmptyMatchPattern;
    if (!line_breaks && unanchored.findAt("\n", 0).matched) return MooError.MissingLineBreaks;
    const anchored_pat = try std.fmt.allocPrint(allocator, "^(?:{s})", .{pat});
    defer { unsafe { allocator.free(anchored_pat); } }
    const anchored = RegexLite.compile(anchored_pat);
    if (!anchored.isOk()) return MooError.InvalidPattern;
    return CompiledRegex{ anchored: anchored, unanchored: unanchored };
}

fn freeState(allocator: std.mem.Allocator, st: *CompiledState) {
    for (g of st.groups) {
        if (g.matchers.len > 0) unsafe { allocator.free(g.matchers); }
    }
    unsafe { allocator.free(st.groups); }
    unsafe { allocator.free(st.fast_groups); }
}

fn compileRulesList(allocator: std.mem.Allocator, name: string, rules: []const RuleSpec, has_states: bool): MooError!CompiledState {
    let error_group: CompiledGroup? = null;
    let fast: [256]usize? = [null; 256];
    let fast_allowed = true;
    for (r of rules) { if (r.fallback) fast_allowed = false; }

    let groups = std.ArrayList(CompiledGroup).empty;
    errdefer {
        for (g of groups.items) { if (g.matchers.len > 0) unsafe { allocator.free(g.matchers); } }
        groups.deinit(allocator);
    }
    let fast_groups = std.ArrayList(CompiledGroup).empty;
    errdefer fast_groups.deinit(allocator);

    for (spec of rules) {
        if (spec.include != null) return MooError.InheritanceInStateless;
        if (spec.type_name.len == 0 && !spec.error_rule && !spec.fallback) return MooError.InvalidRule;

        const is_err_or_fb = spec.error_rule || spec.fallback;
        const group_lb = spec.lineBreaks || is_err_or_fb;
        const base_group = CompiledGroup{
            defaultType: if (spec.type_name.len > 0) spec.type_name else "error",
            lineBreaks: group_lb, pop: spec.pop != 0, pop_raw: spec.pop,
            next: spec.next, push: spec.push, error_rule: spec.error_rule,
            fallback: spec.fallback, shouldThrow: false, value: spec.value,
            type_fn: spec.type_fn, keywords: spec.keywords, matchers: &.{},
        };

        if (is_err_or_fb) {
            if (prev := error_group) {
                if (spec.fallback == prev.fallback) {
                    return if (spec.fallback) MooError.MultipleFallbackRules else MooError.MultipleErrorRules;
                }
                return MooError.FallbackAndErrorExclusive;
            }
            error_group = base_group;
        }

        if (spec.pop != 0 || spec.push != null || spec.next != null) {
            if (!has_states) return MooError.StateSwitchInStateless;
            if (spec.fallback) return MooError.StateSwitchOnFallback;
        }
        if (spec.match.len == 0) continue;

        let sorted = try unsafe { allocator.dupe(Pattern, spec.match) };
        defer { unsafe { allocator.free(sorted); } }
        std.mem.sort(Pattern, sorted, {}, patternLessThan);

        let start_idx: usize = 0;
        if (fast_allowed) {
            let added_fast = false;
            const fast_idx: usize = fast_groups.items.len;
            while (start_idx < sorted.len) {
                switch (sorted[start_idx]) {
                    .literal => |lit| {
                        if (lit.len == 1) {
                            if (!added_fast) { try fast_groups.append(allocator, base_group); added_fast = true; }
                            if (fast[lit[0]] == null) fast[lit[0]] = fast_idx;
                            start_idx += 1;
                            continue;
                        }
                    },
                    .regex => {},
                }
                break;
            }
        }
        if (start_idx == sorted.len) continue;
        fast_allowed = false;

        let matchers = std.ArrayList(CompiledMatcher).empty;
        errdefer matchers.deinit(allocator);
        for (i of start_idx..sorted.len) {
            switch (sorted[i]) {
                .literal => |lit| {
                    if (lit.len == 0) return MooError.EmptyMatchPattern;
                    if (!group_lb && findByte(lit, '\n', 0) != null) return MooError.MissingLineBreaks;
                    try matchers.append(allocator, CompiledMatcher{ .literal = lit });
                },
                .regex => |pat| {
                    const cr = try compileRegexPattern(allocator, pat, group_lb);
                    try matchers.append(allocator, CompiledMatcher{ .regex = cr });
                },
            }
        }
        let g = base_group;
        g.matchers = try matchers.toOwnedSlice(allocator);
        try groups.append(allocator, g);
    }

    const final_err = error_group orelse defaultErrorGroup();
    return CompiledState{
        name: name,
        groups: try groups.toOwnedSlice(allocator),
        fast_groups: try fast_groups.toOwnedSlice(allocator),
        fast: fast,
        error_group: final_err,
        has_fallback: final_err.fallback,
    };
}

fn findStateIndex(states: []const CompiledState, name: string): usize? {
    for (i of 0..states.len) { if (strEq(states[i].name, name)) return i; }
    return null;
}

fn checkStateGroup(g: CompiledGroup, states: []const CompiledState): MooError!void {
    if (target := g.push) { if (findStateIndex(states, target) == null) return MooError.MissingState; }
    if (target := g.next) { if (findStateIndex(states, target) == null) return MooError.MissingState; }
    if (g.pop_raw != 0 && g.pop_raw != 1) return MooError.InvalidPop;
}

pub fn compile(allocator: std.mem.Allocator, rules: []const RuleSpec): MooError!Lexer {
    let states = try unsafe { allocator.alloc(CompiledState, 1) };
    errdefer { unsafe { allocator.free(states); } }
    states[0] = try compileRulesList(allocator, "start", rules, false);
    return Lexer.initInternal(allocator, states, 0);
}

pub fn compileStates(allocator: std.mem.Allocator, raw_states: []const StateSpec, start: string?): MooError!Lexer {
    const empty_rules: [0]RuleSpec = [];
    let all_rules: []const RuleSpec = &empty_rules;
    let state_count: usize = 0;
    for (st of raw_states) {
        if (strEq(st.name, "$all")) all_rules = st.rules else state_count += 1;
    }
    if (state_count == 0) return MooError.MissingState;

    let names = try unsafe { allocator.alloc(string, state_count) };
    defer { unsafe { allocator.free(names); } }
    let expanded = try unsafe { allocator.alloc(std.ArrayList(RuleSpec), state_count) };
    defer {
        for (i of 0..state_count) expanded[i].deinit(allocator);
        unsafe { allocator.free(expanded); }
    }

    let idx: usize = 0;
    for (st of raw_states) {
        if (strEq(st.name, "$all")) continue;
        names[idx] = st.name;
        expanded[idx] = std.ArrayList(RuleSpec).empty;
        try expanded[idx].appendSlice(allocator, st.rules);
        try expanded[idx].appendSlice(allocator, all_rules);
        idx += 1;
    }

    for (i of 0..state_count) {
        let included = std.StringHashMap(bool).init(allocator);
        defer included.deinit();
        let j: usize = 0;
        while (j < expanded[i].items.len) {
            const rule = expanded[i].items[j];
            if (inc_name := rule.include) {
                * = expanded[i].orderedRemove(j);
                if (!strEq(inc_name, names[i]) && !included.contains(inc_name)) {
                    try included.put(inc_name, true);
                    let src_idx: usize? = null;
                    for (s of 0..state_count) {
                        if (strEq(names[s], inc_name)) { src_idx = s; break; }
                    }
                    const s_idx = src_idx orelse return MooError.NonexistentIncludeState;
                    let ins_pos = j;
                    for (new_rule of expanded[s_idx].items) {
                        try expanded[i].insert(allocator, ins_pos, new_rule);
                        ins_pos += 1;
                    }
                }
                continue;
            }
            j += 1;
        }
    }

    let compiled = try unsafe { allocator.alloc(CompiledState, state_count) };
    let built: usize = 0;
    errdefer {
        for (i of 0..built) freeState(allocator, &compiled[i]);
        unsafe { allocator.free(compiled); }
    }
    for (i of 0..state_count) {
        compiled[i] = try compileRulesList(allocator, names[i], expanded[i].items, true);
        built += 1;
    }
    for (st of compiled) {
        for (g of st.groups) try checkStateGroup(g, compiled);
        for (fg of st.fast_groups) try checkStateGroup(fg, compiled);
        try checkStateGroup(st.error_group, compiled);
    }
    let start_idx: usize = 0;
    if (s := start) {
        start_idx = findStateIndex(compiled, s) orelse return MooError.MissingState;
    }
    return Lexer.initInternal(allocator, compiled, start_idx);
}

pub struct Token {
    type: string;
    value: string;
    text: string;
    offset: usize;
    lineBreaks: usize;
    line: usize;
    col: usize;

    pub fn toString(): string { return _.value; }
}

pub struct LexerState {
    line: usize;
    col: usize;
    state: string;
    stack: []usize;
    queued_group: usize?;
    queued_text: string;

    pub fn deinit(allocator: std.mem.Allocator) { unsafe { allocator.free(_.stack); } }
}

pub struct Lexer {
    allocator: std.mem.Allocator;
    states: []CompiledState;
    start_state: usize;
    state_idx: usize;
    buffer: string;
    index: usize;
    line: usize;
    col: usize;
    stack: std.ArrayList(usize);
    queued_group: usize?;
    queued_text: string;

    static fn initInternal(allocator: std.mem.Allocator, states: []CompiledState, start_state: usize): Lexer {
        return Lexer{
            allocator: allocator, states: states, start_state: start_state, state_idx: start_state,
            buffer: "", index: 0, line: 1, col: 1,
            stack: std.ArrayList(usize).empty, queued_group: null, queued_text: "",
        };
    }

    pub fn deinit(*_) {
        _.stack.deinit(_.allocator);
        for (i of 0.._.states.len) freeState(_.allocator, &_.states[i]);
        unsafe { _.allocator.free(_.states); }
    }

    pub fn currentState(): string { return _.states[_.state_idx].name; }

    pub fn reset(*_, data: string, info: LexerState?): MooError!void {
        _.buffer = data;
        _.index = 0;
        _.stack.clearRetainingCapacity();
        if (st := info) {
            _.line = st.line;
            _.col = st.col;
            _.queued_group = st.queued_group;
            _.queued_text = st.queued_text;
            _.setState(st.state);
            try _.stack.appendSlice(_.allocator, st.stack);
        } else {
            _.line = 1;
            _.col = 1;
            _.queued_group = null;
            _.queued_text = "";
            _.state_idx = _.start_state;
        }
    }

    pub fn save(allocator: std.mem.Allocator): MooError!LexerState {
        return LexerState{
            line: _.line, col: _.col, state: _.states[_.state_idx].name,
            stack: try unsafe { allocator.dupe(usize, _.stack.items) },
            queued_group: _.queued_group, queued_text: _.queued_text,
        };
    }

    pub fn setState(*_, state_name: string) {
        if (idx := findStateIndex(_.states, state_name)) _.state_idx = idx;
    }

    pub fn pushState(*_, state_name: string): MooError!void {
        if (idx := findStateIndex(_.states, state_name)) {
            try _.stack.append(_.allocator, _.state_idx);
            _.state_idx = idx;
        }
    }

    pub fn popState(*_) {
        if (_.stack.items.len > 0) _.state_idx = _.stack.pop().?;
    }

    fn matchGroupSticky(g: CompiledGroup, slice: string): usize? {
        for (m of g.matchers) {
            switch (m) {
                .literal => |lit| { if (startsWith(slice, lit)) return lit.len; },
                .regex => |cr| {
                    const hit = cr.anchored.findAt(slice, 0);
                    if (hit.matched && hit.start == 0 && hit.end > 0) return hit.end;
                },
            }
        }
        return null;
    }

    fn matchGroupFind(g: CompiledGroup, buf: string, start_pos: usize): RegexMatch {
        let best = RegexMatch{ matched: false, start: buf.len, end: 0 };
        for (m of g.matchers) {
            switch (m) {
                .literal => |lit| {
                    if (pos := std.mem.indexOfPos(u8, buf, start_pos, lit)) {
                        if (!best.matched || pos < best.start) {
                            best = RegexMatch{ matched: true, start: pos, end: pos + lit.len };
                        }
                    }
                },
                .regex => |cr| {
                    const hit = cr.unanchored.findAt(buf, start_pos);
                    if (hit.matched && (!best.matched || hit.start < best.start)) best = hit;
                },
            }
        }
        return best;
    }

    fn makeToken(*_, group: CompiledGroup, text: string, offset: usize): MooError!Token {
        let line_breaks: usize = 0;
        let last_nl: usize = 1;
        if (group.lineBreaks) {
            if (text.len == 1 && text[0] == '\n') {
                line_breaks = 1;
            } else {
                let pos: usize = 0;
                while (pos < text.len) {
                    if (nl := findByte(text, '\n', pos)) {
                        line_breaks += 1;
                        last_nl = nl + 1;
                        pos = nl + 1;
                    } else break;
                }
            }
        }

        let tok_type = group.defaultType;
        if (kw := group.keywords) {
            if (mapped := kw.lookup(text)) tok_type = mapped;
        } else if (tf := group.type_fn) {
            if (mapped := tf(text)) tok_type = mapped;
        }
        let tok_val = text;
        if (vf := group.value) tok_val = vf(text);

        const tok = Token{
            type: tok_type, value: tok_val, text: text,
            offset: offset, lineBreaks: line_breaks, line: _.line, col: _.col,
        };

        _.index += text.len;
        _.line += line_breaks;
        if (line_breaks != 0) _.col = text.len - last_nl + 1 else _.col += text.len;

        if (group.shouldThrow) return MooError.SyntaxError;
        if (group.pop) { _.popState(); }
        else if (push_st := group.push) { try _.pushState(push_st); }
        else if (next_st := group.next) { _.setState(next_st); }
        return tok;
    }

    pub fn next(*_): MooError!Token? {
        const idx = _.index;
        const st = _.states[_.state_idx];

        if (q_idx := _.queued_group) {
            const text = _.queued_text;
            _.queued_group = null;
            _.queued_text = "";
            return try _.makeToken(st.groups[q_idx], text, idx);
        }
        if (idx >= _.buffer.len) return null;

        if (fast_idx := st.fast[_.buffer[idx]]) {
            return try _.makeToken(st.fast_groups[fast_idx], _.buffer[idx .. idx + 1], idx);
        }
        if (!st.has_fallback) {
            const slice = _.buffer[idx..];
            for (g of st.groups) {
                if (mlen := _.matchGroupSticky(g, slice)) return try _.makeToken(g, slice[0..mlen], idx);
            }
            return try _.makeToken(st.error_group, _.buffer[idx..], idx);
        }

        let best_group: usize? = null;
        let best_match = RegexMatch{ matched: false, start: _.buffer.len, end: 0 };
        for (gi of 0..st.groups.len) {
            const hit = _.matchGroupFind(st.groups[gi], _.buffer, idx);
            if (hit.matched && (!best_match.matched || hit.start < best_match.start)) {
                best_match = hit;
                best_group = gi;
                if (hit.start == idx) break;
            }
        }
        if (bg := best_group) {
            if (best_match.start != idx) {
                _.queued_group = bg;
                _.queued_text = _.buffer[best_match.start..best_match.end];
                return try _.makeToken(st.error_group, _.buffer[idx..best_match.start], idx);
            }
            return try _.makeToken(st.groups[bg], _.buffer[best_match.start..best_match.end], idx);
        }
        return try _.makeToken(st.error_group, _.buffer[idx..], idx);
    }

    pub fn formatError(allocator: std.mem.Allocator, token_opt: Token?, message: string): MooError![]u8 {
        const tok = token_opt orelse Token{
            type: "error", value: _.buffer[_.index..], text: _.buffer[_.index..],
            offset: _.index, lineBreaks: if (findByte(_.buffer[_.index..], '\n', 0) == null) 0 else 1,
            line: _.line, col: _.col,
        };
        const num_around: usize = 2;
        const first_line: usize = if (tok.line > num_around) tok.line - num_around else 1;
        const last_line: usize = tok.line + num_around;
        let digits_buf: [32]u8 = undefined;
        const last_digits_s: []const u8 = std.fmt.bufPrint(&digits_buf, "{d}", .{last_line}) catch "1";
        const last_digits = last_digits_s.len;

        const all_lines = try lastNLines(allocator, _.buffer, (_.line - tok.line) + num_around + 1);
        defer { unsafe { allocator.free(all_lines); } }
        const show_count = if (all_lines.len > 5) 5 else all_lines.len;

        let out = OwnedBytes.init(allocator);
        const hdr = try std.fmt.allocPrint(allocator, "{s} at line {d} col {d}:\n\n", .{ message, tok.line, tok.col });
        defer { unsafe { allocator.free(hdr); } }
        try out.appendSlice(hdr);

        let i: usize = 0;
        while (i < show_count) : (i += 1) {
            const line_no = first_line + i;
            let num_buf: [32]u8 = undefined;
            const num_str: []const u8 = std.fmt.bufPrint(&num_buf, "{d}", .{line_no}) catch "0";
            const padded = try padLeft(allocator, num_str, last_digits);
            defer { unsafe { allocator.free(padded); } }
            if (i > 0) try out.appendByte('\n');
            try out.appendSlice(padded);
            try out.appendSlice("  ");
            try out.appendSlice(all_lines[i]);
            if (line_no == tok.line) {
                try out.appendByte('\n');
                const spaces = try padLeft(allocator, "", last_digits + tok.col + 1);
                defer { unsafe { allocator.free(spaces); } }
                try out.appendSlice(spaces);
                try out.appendByte('^');
            }
        }
        return out.toOwnedSlice();
    }

    pub fn has(token_type: string): bool { * = token_type; return true; }

    pub fn clone(allocator: std.mem.Allocator): MooError!Lexer {
        let copied = try unsafe { allocator.alloc(CompiledState, _.states.len) };
        let built: usize = 0;
        errdefer {
            for (i of 0..built) freeState(allocator, &copied[i]);
            unsafe { allocator.free(copied); }
        }
        for (i of 0.._.states.len) {
            const src = _.states[i];
            let grps = try unsafe { allocator.alloc(CompiledGroup, src.groups.len) };
            for (gi of 0..src.groups.len) {
                grps[gi] = src.groups[gi];
                grps[gi].matchers = if (src.groups[gi].matchers.len > 0) try unsafe { allocator.dupe(CompiledMatcher, src.groups[gi].matchers) } else &.{};
            }
            copied[i] = CompiledState{
                name: src.name, groups: grps,
                fast_groups: try unsafe { allocator.dupe(CompiledGroup, src.fast_groups) },
                fast: src.fast, error_group: src.error_group, has_fallback: src.has_fallback,
            };
            built += 1;
        }
        return Lexer.initInternal(allocator, copied, _.state_idx);
    }
}
