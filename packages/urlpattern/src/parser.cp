// WHATWG URLPattern Pattern Parser & Regex Generator.
// Mirrors crates.io/urlpattern@0.6.0 src/parser.rs.

const std = @import("std");
import { UrlPatternErr } from "./error.cp";
import { Token, TokenType, TokenizePolicy, tokenize } from "./tokenizer.cp";

pub enum PartType: u8 {
    FixedText = 0,
    Regexp = 1,
    SegmentWildcard = 2,
    FullWildcard = 3,
}

pub enum PartModifier: u8 {
    None = 0,
    Optional = 1,
    ZeroOrMore = 2,
    OneOrMore = 3,

    pub fn toStr(): []const u8 {
        switch (_) {
            PartModifier.None => return "",
            PartModifier.Optional => return "?",
            PartModifier.ZeroOrMore => return "*",
            PartModifier.OneOrMore => return "+",
        }
    }
}

/// A parsed structural unit of a URLPattern component string.
pub struct Part {
    kind: PartType;
    value: []u8;
    modifier: PartModifier;
    name: []u8;
    prefix: []u8;
    suffix: []u8;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.value);
        allocator.free(_.name);
        allocator.free(_.prefix);
        allocator.free(_.suffix);
    }
}

/// Component-specific parsing & compilation options (delimiter, prefix, case-sensitivity).
pub struct PatternOptions {
    delimiter: u8 = 0;
    prefix: u8 = 0;
    ignore_case: bool = false;

    pub static fn defaultOpts(): PatternOptions {
        return .{ .delimiter = 0, .prefix = 0, .ignore_case = false };
    }

    pub static fn hostnameOpts(): PatternOptions {
        return .{ .delimiter = '.', .prefix = '.', .ignore_case = false };
    }

    pub static fn pathnameOpts(ignore_case: bool): PatternOptions {
        return .{ .delimiter = '/', .prefix = '/', .ignore_case = ignore_case };
    }

    pub fn hasDelimiter(): bool {
        return _.delimiter != 0;
    }

    pub fn hasPrefix(): bool {
        return _.prefix != 0;
    }
}

pub const EncodeFn = *const fn (std.mem.Allocator, []const u8) anyerror![]u8;

pub fn identityEncode(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    return allocator.dupe(u8, input);
}

/// Escapes special ECMA-262 regular expression metacharacters in `input`.
pub fn escapeRegexpString(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of input) {
        switch (c) {
            '.', '+', '*', '?', '^', '$', '{', '}', '(', ')', '|', '[', ']', '\\', '/' => {
                try out.append(allocator, '\\');
                try out.append(allocator, c);
            },
            else => try out.append(allocator, c),
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Escapes URLPattern syntax characters when reconstructing a normalized pattern string.
pub fn escapePatternString(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (c of input) {
        switch (c) {
            '+', '*', '?', ':', '{', '}', '(', ')', '\\' => {
                try out.append(allocator, '\\');
                try out.append(allocator, c);
            },
            else => try out.append(allocator, c),
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Generates the segment wildcard regex string (e.g. `[^\/]+?` for pathname, `[^\.]+?` for hostname, `.+?` otherwise).
pub fn generateSegmentWildcardRegexp(allocator: std.mem.Allocator, opts: PatternOptions): ([]u8)! {
    if (!opts.hasDelimiter()) {
        return allocator.dupe(u8, ".+?");
    }
    let delim_arr: [1]u8 = [ opts.delimiter ];
    const escaped = try escapeRegexpString(allocator, &delim_arr);
    defer allocator.free(escaped);
    return std.fmt.allocPrint(allocator, "[^{s}]+?", .{escaped});
}

struct ParserState {
    tokens: []const Token;
    options: PatternOptions;
    encode_fn: EncodeFn;
    parts: std.ArrayList(Part) = .empty;
    pending_fixed: std.ArrayList(u8) = .empty;
    index: usize = 0;
    next_numeric_name: usize = 0;
    seen_names: std.ArrayList([]const u8) = .empty;

    fn tryConsumeToken(*_, kind: TokenType): Token? {
        if (_.index >= _.tokens.len) return null;
        const tok = _.tokens[_.index];
        if (tok.kind != kind) return null;
        _.index += 1;
        return tok;
    }

    fn tryConsumeModifier(*_): Token? {
        if (t := _.tryConsumeToken(TokenType.OtherModifier)) return t;
        return _.tryConsumeToken(TokenType.Asterisk);
    }

    fn tryConsumeRegexpOrWildcard(*_, has_name: bool): Token? {
        if (t := _.tryConsumeToken(TokenType.Regexp)) return t;
        if (!has_name) {
            return _.tryConsumeToken(TokenType.Asterisk);
        }
        return null;
    }

    fn consumeText(*_, allocator: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        while (true) {
            if (t := _.tryConsumeToken(TokenType.Char)) {
                try out.appendSlice(allocator, t.value);
                continue;
            }
            if (t := _.tryConsumeToken(TokenType.EscapedChar)) {
                try out.appendSlice(allocator, t.value);
                continue;
            }
            break;
        }
        return out.toOwnedSlice(allocator);
    }

    fn flushPendingFixed(*_, allocator: std.mem.Allocator): void! {
        if (_.pending_fixed.items.len == 0) return;
        const encoded = try _.encode_fn(allocator, _.pending_fixed.items);
        _.pending_fixed.clearRetainingCapacity();
        const empty1 = try allocator.alloc(u8, 0);
        const empty2 = try allocator.alloc(u8, 0);
        const empty3 = try allocator.alloc(u8, 0);
        try _.parts.append(allocator, Part {
            .kind = PartType.FixedText,
            .value = encoded,
            .modifier = PartModifier.None,
            .name = empty1,
            .prefix = empty2,
            .suffix = empty3,
        });
    }

    fn hasDuplicateName(name: []const u8): bool {
        for (existing of _.seen_names.items) {
            if (std.mem.eql(u8, existing, name)) return true;
        }
        return false;
    }

    fn addPart(
        *_,
        allocator: std.mem.Allocator,
        prefix_raw: []const u8,
        name_tok: Token?,
        re_or_wild_tok: Token?,
        suffix_raw: []const u8,
        mod_tok: Token?,
    ): void! {
        let modifier = PartModifier.None;
        if (mt := mod_tok) {
            if (mt.value.len == 1) {
                if (mt.value[0] == '?') modifier = PartModifier.Optional
                else if (mt.value[0] == '*') modifier = PartModifier.ZeroOrMore
                else if (mt.value[0] == '+') modifier = PartModifier.OneOrMore;
            }
        }

        if (name_tok == null and re_or_wild_tok == null and modifier == PartModifier.None) {
            try _.pending_fixed.appendSlice(allocator, prefix_raw);
            return;
        }

        try _.flushPendingFixed(allocator);

        if (name_tok == null and re_or_wild_tok == null) {
            if (prefix_raw.len == 0) return;
            const encoded = try _.encode_fn(allocator, prefix_raw);
            const e1 = try allocator.alloc(u8, 0);
            const e2 = try allocator.alloc(u8, 0);
            const e3 = try allocator.alloc(u8, 0);
            try _.parts.append(allocator, Part {
                .kind = PartType.FixedText,
                .value = encoded,
                .modifier = modifier,
                .name = e1,
                .prefix = e2,
                .suffix = e3,
            });
            return;
        }

        let re_val: []const u8 = "";
        if (rt := re_or_wild_tok) {
            if (rt.kind == TokenType.Asterisk) {
                re_val = ".*";
            } else {
                re_val = rt.value;
            }
        }

        const seg_re = try generateSegmentWildcardRegexp(allocator, _.options);
        defer allocator.free(seg_re);

        let part_kind = PartType.Regexp;
        let part_val: []u8 = undefined;
        if (re_val.len == 0 or std.mem.eql(u8, re_val, seg_re)) {
            part_kind = PartType.SegmentWildcard;
            part_val = try allocator.alloc(u8, 0);
        } else if (std.mem.eql(u8, re_val, ".*")) {
            part_kind = PartType.FullWildcard;
            part_val = try allocator.alloc(u8, 0);
        } else {
            part_kind = PartType.Regexp;
            part_val = try allocator.dupe(u8, re_val);
        }
        errdefer allocator.free(part_val);

        let name_owned: []u8 = undefined;
        if (nt := name_tok) {
            name_owned = try allocator.dupe(u8, nt.value);
        } else {
            name_owned = try std.fmt.allocPrint(allocator, "{d}", .{_.next_numeric_name});
            _.next_numeric_name += 1;
        }
        errdefer allocator.free(name_owned);

        if (_.hasDuplicateName(name_owned)) {
            return UrlPatternErr.DuplicateName;
        }
        try _.seen_names.append(allocator, name_owned);

        const enc_prefix = try _.encode_fn(allocator, prefix_raw);
        errdefer allocator.free(enc_prefix);
        const enc_suffix = try _.encode_fn(allocator, suffix_raw);
        errdefer allocator.free(enc_suffix);

        try _.parts.append(allocator, Part {
            .kind = part_kind,
            .value = part_val,
            .modifier = modifier,
            .name = name_owned,
            .prefix = enc_prefix,
            .suffix = enc_suffix,
        });
    }

    fn parseAll(*_, allocator: std.mem.Allocator): void! {
        while (_.index < _.tokens.len) {
            const char_tok = _.tryConsumeToken(TokenType.Char);
            const name_tok = _.tryConsumeToken(TokenType.Name);
            const re_or_wild = _.tryConsumeRegexpOrWildcard(name_tok != null);

            if (name_tok != null or re_or_wild != null) {
                let prefix_str: []const u8 = "";
                if (ct := char_tok) {
                    if (_.options.hasPrefix() and ct.value.len == 1 and ct.value[0] == _.options.prefix) {
                        prefix_str = ct.value;
                    } else {
                        try _.pending_fixed.appendSlice(allocator, ct.value);
                    }
                }
                try _.flushPendingFixed(allocator);
                const mod_tok = _.tryConsumeModifier();
                try _.addPart(allocator, prefix_str, name_tok, re_or_wild, "", mod_tok);
                continue;
            }

            let fixed_tok = char_tok;
            if (fixed_tok == null) {
                fixed_tok = _.tryConsumeToken(TokenType.EscapedChar);
            }
            if (ft := fixed_tok) {
                try _.pending_fixed.appendSlice(allocator, ft.value);
                continue;
            }

            const open_tok = _.tryConsumeToken(TokenType.Open);
            if (open_tok != null) {
                const prefix = try _.consumeText(allocator);
                defer allocator.free(prefix);
                const g_name = _.tryConsumeToken(TokenType.Name);
                const g_re = _.tryConsumeRegexpOrWildcard(g_name != null);
                const suffix = try _.consumeText(allocator);
                defer allocator.free(suffix);
                if (_.tryConsumeToken(TokenType.Close) == null) {
                    return UrlPatternErr.ExpectedToken;
                }
                const mod_tok = _.tryConsumeModifier();
                try _.addPart(allocator, prefix, g_name, g_re, suffix, mod_tok);
                continue;
            }

            try _.flushPendingFixed(allocator);
            if (_.tryConsumeToken(TokenType.End) == null) {
                return UrlPatternErr.ExpectedToken;
            }
            break;
        }
    }
}

/// Parses a URLPattern component string into a list of structured `Part` nodes.
pub fn parsePatternString(
    allocator: std.mem.Allocator,
    input: []const u8,
    options: PatternOptions,
    encode_fn: EncodeFn,
): ([]Part)! {
    const tokens = try tokenize(allocator, input, TokenizePolicy.Strict);
    defer allocator.free(tokens);

    let st = ParserState {
        .tokens = tokens,
        .options = options,
        .encode_fn = encode_fn,
    };
    defer st.pending_fixed.deinit(allocator);
    defer st.seen_names.deinit(allocator);
    errdefer {
        for (p of st.parts.items) {
            let pm = p;
            pm.deinit(allocator);
        }
        st.parts.deinit(allocator);
    }

    try st.parseAll(allocator);
    return st.parts.toOwnedSlice(allocator);
}

pub fn freeParts(allocator: std.mem.Allocator, parts: []Part) {
    for (i of 0..parts.len) {
        parts[i].deinit(allocator);
    }
    allocator.free(parts);
}

/// Result of compiling a `Part` list into a regex pattern string + ordered capture group names.
pub struct CompiledRegexSpec {
    regex: []u8;
    group_names: [][]u8;
    has_regexp_groups: bool;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.regex);
        for (n of _.group_names) {
            allocator.free(n);
        }
        allocator.free(_.group_names);
    }
}

/// Compiles parsed `Part` nodes into an anchored ECMA-262 regular expression and ordered group name list.
pub fn generateRegexAndNameList(
    allocator: std.mem.Allocator,
    parts: []const Part,
    options: PatternOptions,
): CompiledRegexSpec! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let names: std.ArrayList([]u8) = .empty;
    errdefer {
        for (n of names.items) allocator.free(n);
        names.deinit(allocator);
    }

    const seg_re = try generateSegmentWildcardRegexp(allocator, options);
    defer allocator.free(seg_re);

    let has_re_groups = false;
    try out.append(allocator, '^');

    for (part of parts) {
        if (part.kind == PartType.FixedText) {
            const esc = try escapeRegexpString(allocator, part.value);
            defer allocator.free(esc);
            if (part.modifier == PartModifier.None) {
                try out.appendSlice(allocator, esc);
            } else {
                try out.appendSlice(allocator, "(?:");
                try out.appendSlice(allocator, esc);
                try out.append(allocator, ')');
                try out.appendSlice(allocator, part.modifier.toStr());
            }
            continue;
        }

        if (part.kind == PartType.Regexp) {
            has_re_groups = true;
        }

        try names.append(allocator, try allocator.dupe(u8, part.name));

        const body: []const u8 = switch (part.kind) {
            PartType.SegmentWildcard => seg_re,
            PartType.FullWildcard => ".*",
            PartType.Regexp => part.value,
            PartType.FixedText => "",
        };

        if (part.prefix.len == 0 and part.suffix.len == 0) {
            if (part.modifier == PartModifier.None or part.modifier == PartModifier.Optional) {
                try out.append(allocator, '(');
                try out.appendSlice(allocator, body);
                try out.append(allocator, ')');
                try out.appendSlice(allocator, part.modifier.toStr());
            } else {
                try out.appendSlice(allocator, "((?:");
                try out.appendSlice(allocator, body);
                try out.append(allocator, ')');
                try out.appendSlice(allocator, part.modifier.toStr());
                try out.append(allocator, ')');
            }
            continue;
        }

        const esc_prefix = try escapeRegexpString(allocator, part.prefix);
        defer allocator.free(esc_prefix);
        const esc_suffix = try escapeRegexpString(allocator, part.suffix);
        defer allocator.free(esc_suffix);

        if (part.modifier == PartModifier.None or part.modifier == PartModifier.Optional) {
            try out.appendSlice(allocator, "(?:");
            try out.appendSlice(allocator, esc_prefix);
            try out.append(allocator, '(');
            try out.appendSlice(allocator, body);
            try out.append(allocator, ')');
            try out.appendSlice(allocator, esc_suffix);
            try out.append(allocator, ')');
            try out.appendSlice(allocator, part.modifier.toStr());
        } else {
            try out.appendSlice(allocator, "(?:");
            try out.appendSlice(allocator, esc_prefix);
            try out.appendSlice(allocator, "((?:");
            try out.appendSlice(allocator, body);
            try out.appendSlice(allocator, ")(?:");
            try out.appendSlice(allocator, esc_suffix);
            try out.appendSlice(allocator, esc_prefix);
            try out.appendSlice(allocator, "(?:");
            try out.appendSlice(allocator, body);
            try out.appendSlice(allocator, "))*)");
            try out.appendSlice(allocator, esc_suffix);
            try out.append(allocator, ')');
            if (part.modifier == PartModifier.ZeroOrMore) {
                try out.append(allocator, '?');
            }
        }
    }

    try out.append(allocator, '$');
    return CompiledRegexSpec {
        .regex = try out.toOwnedSlice(allocator),
        .group_names = try names.toOwnedSlice(allocator),
        .has_regexp_groups = has_re_groups,
    };
}

/// Reconstructs a normalized WHATWG URLPattern pattern string from parsed `Part` nodes.
pub fn generatePatternString(allocator: std.mem.Allocator, parts: []const Part, options: PatternOptions): ([]u8)! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    for (i of 0..parts.len) {
        const part = parts[i];
        if (part.kind == PartType.FixedText) {
            const esc = try escapePatternString(allocator, part.value);
            defer allocator.free(esc);
            if (part.modifier == PartModifier.None) {
                try out.appendSlice(allocator, esc);
            } else {
                try out.append(allocator, '{');
                try out.appendSlice(allocator, esc);
                try out.append(allocator, '}');
                try out.appendSlice(allocator, part.modifier.toStr());
            }
            continue;
        }

        const custom_name = part.name.len > 0 and !(part.name[0] >= '0' and part.name[0] <= '9');
        let needs_grouping = part.suffix.len > 0 or
            (part.prefix.len > 0 and !(options.hasPrefix() and part.prefix.len == 1 and part.prefix[0] == options.prefix));

        if (needs_grouping) try out.append(allocator, '{');
        if (part.prefix.len > 0) {
            const ep = try escapePatternString(allocator, part.prefix);
            defer allocator.free(ep);
            try out.appendSlice(allocator, ep);
        }
        if (custom_name) {
            try out.append(allocator, ':');
            try out.appendSlice(allocator, part.name);
        }
        switch (part.kind) {
            PartType.Regexp => {
                try out.append(allocator, '(');
                try out.appendSlice(allocator, part.value);
                try out.append(allocator, ')');
            },
            PartType.SegmentWildcard => {
                if (!custom_name) {
                    const seg = try generateSegmentWildcardRegexp(allocator, options);
                    defer allocator.free(seg);
                    try out.append(allocator, '(');
                    try out.appendSlice(allocator, seg);
                    try out.append(allocator, ')');
                }
            },
            PartType.FullWildcard => {
                if (!custom_name) {
                    try out.append(allocator, '*');
                } else {
                    try out.appendSlice(allocator, "(.*)");
                }
            },
            PartType.FixedText => {},
        }
        if (part.suffix.len > 0) {
            const es = try escapePatternString(allocator, part.suffix);
            defer allocator.free(es);
            try out.appendSlice(allocator, es);
        }
        if (needs_grouping) try out.append(allocator, '}');
        try out.appendSlice(allocator, part.modifier.toStr());
    }
    return out.toOwnedSlice(allocator);
}
