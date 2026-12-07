// Source: npm/common-tags@1.8.2 (https://github.com/zspecza/common-tags, MIT) | Upstream LOC: 622 -> CP LOC: 526 (84.6%)
const std = @import("std");

pub const CommonTagsError = error{
    UnsupportedTrimSide,
    UnknownStripIndentType,
    MissingReplaceArguments,
    MissingSplitDelimiter,
    OutOfMemory,
};

pub enum SubstitutionKind { str, list, int, float, boolean, nan, null_val }
const EMPTY_STR_LIST: [0][]const u8 = [];
const WS_CHARS: []const u8 = " \t\n\r\x0b\x0c";

pub struct Substitution {
    kind: SubstitutionKind,
    str_val: []const u8 = "",
    list_val: []const []const u8 = EMPTY_STR_LIST[0..0],
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    bool_val: bool = false,

    pub static fn fromStr(s: []const u8): Substitution { return Substitution{ kind: SubstitutionKind.str, str_val: s }; }
    pub static fn fromList(items: []const []const u8): Substitution { return Substitution{ kind: SubstitutionKind.list, list_val: items }; }
    pub static fn fromInt(v: i64): Substitution { return Substitution{ kind: SubstitutionKind.int, int_val: v }; }
    pub static fn fromFloat(v: f64): Substitution {
        return if (std.math.isNan(v)) Substitution{ kind: SubstitutionKind.nan } else Substitution{ kind: SubstitutionKind.float, float_val: v };
    }
    pub static fn fromBool(v: bool): Substitution { return Substitution{ kind: SubstitutionKind.boolean, bool_val: v }; }
    pub static fn fromNull(): Substitution { return Substitution{ kind: SubstitutionKind.null_val }; }
    pub static fn fromNaN(): Substitution { return Substitution{ kind: SubstitutionKind.nan }; }

    pub fn isPrinting(): bool {
        if (_.kind == SubstitutionKind.null_val or _.kind == SubstitutionKind.nan or _.kind == SubstitutionKind.boolean) return false;
        return !(_.kind == SubstitutionKind.float and std.math.isNan(_.float_val));
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .str => allocator.dupe(u8, _.str_val),
            .int => std.fmt.allocPrint(allocator, "{d}", .{_.int_val}),
            .float => std.fmt.allocPrint(allocator, "{d}", .{_.float_val}),
            .boolean => allocator.dupe(u8, if (_.bool_val) "true" else "false"),
            .nan => allocator.dupe(u8, "NaN"),
            .null_val => allocator.dupe(u8, "null"),
            .list => std.mem.join(allocator, ",", _.list_val),
        };
    }
}

pub struct InlineArrayOptions {
    separator: []const u8 = "",
    conjunction: []const u8 = "",
    serial: bool = false,
}

pub enum ResultPatternKind { literal, newline_ws_collapse, all_ws_collapse, newline_leading_ws }
pub enum TransformerKind { trim_result, strip_indent, replace_result, replace_substitution, replace_string, inline_array, split_string, remove_non_printing, custom }

pub struct Transformer {
    kind: TransformerKind,
    side: []const u8 = "",
    indent_type: []const u8 = "initial",
    replace_what: ([]const u8)? = null,
    replace_with: ([]const u8)? = null,
    pattern_kind: ResultPatternKind = ResultPatternKind.literal,
    inline_opts: InlineArrayOptions = InlineArrayOptions{},
    split_by: ([]const u8)? = null,
    on_string_fn: (*const fn (std.mem.Allocator, []const u8): anyerror![]u8)? = null,
    on_substitution_fn: (*const fn (std.mem.Allocator, Substitution, []const u8): anyerror!Substitution)? = null,
    on_end_result_fn: (*const fn (std.mem.Allocator, []const u8): anyerror![]u8)? = null,

    pub static fn custom(
        on_string_fn: (*const fn (std.mem.Allocator, []const u8): anyerror![]u8)?,
        on_substitution_fn: (*const fn (std.mem.Allocator, Substitution, []const u8): anyerror!Substitution)?,
        on_end_result_fn: (*const fn (std.mem.Allocator, []const u8): anyerror![]u8)?,
    ): Transformer {
        return Transformer{
            kind: TransformerKind.custom,
            on_string_fn: on_string_fn,
            on_substitution_fn: on_substitution_fn,
            on_end_result_fn: on_end_result_fn,
        };
    }

    pub fn applyOnString(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
        if (_.kind == TransformerKind.replace_string) {
            if (_.replace_what == null or _.replace_with == null) return CommonTagsError.MissingReplaceArguments;
            return try replaceAllLiteral(allocator, str, _.replace_what.?, _.replace_with.?);
        }
        if (_.kind == TransformerKind.custom and _.on_string_fn != null) {
            return try _.on_string_fn.?(allocator, str);
        }
        return try allocator.dupe(u8, str);
    }

    pub fn applyOnSubstitution(allocator: std.mem.Allocator, substitution: Substitution, result_so_far: []const u8): !Substitution {
        if (_.kind == TransformerKind.split_string) {
            const delim = _.split_by ?? return CommonTagsError.MissingSplitDelimiter;
            if (substitution.kind == SubstitutionKind.str and delim.len > 0 and std.mem.indexOf(u8, substitution.str_val, delim) != null) {
                return Substitution.fromList(try splitBySlice(allocator, substitution.str_val, delim));
            }
            return substitution;
        }
        if (_.kind == TransformerKind.remove_non_printing) {
            if (substitution.kind == SubstitutionKind.list or substitution.isPrinting()) return substitution;
            return Substitution.fromStr("");
        }
        if (_.kind == TransformerKind.inline_array) {
            if (substitution.kind == SubstitutionKind.list) {
                return Substitution.fromStr(try applyInlineArray(allocator, substitution.list_val, result_so_far, _.inline_opts));
            }
            return substitution;
        }
        if (_.kind == TransformerKind.replace_substitution) {
            if (_.replace_what == null or _.replace_with == null) return CommonTagsError.MissingReplaceArguments;
            if (substitution.kind == SubstitutionKind.null_val) return substitution;
            const rendered = try substitution.toString(allocator);
            return Substitution.fromStr(try replaceAllLiteral(allocator, rendered, _.replace_what.?, _.replace_with.?));
        }
        if (_.kind == TransformerKind.custom and _.on_substitution_fn != null) {
            return try _.on_substitution_fn.?(allocator, substitution, result_so_far);
        }
        return substitution;
    }

    pub fn applyOnEndResult(allocator: std.mem.Allocator, end_result: []const u8): ![]u8 {
        if (_.kind == TransformerKind.trim_result) return try applyTrimResult(allocator, end_result, _.side);
        if (_.kind == TransformerKind.strip_indent) return try applyStripIndent(allocator, end_result, _.indent_type);
        if (_.kind == TransformerKind.replace_result) {
            const rw = _.replace_with ?? return CommonTagsError.MissingReplaceArguments;
            return switch (_.pattern_kind) {
                .literal => {
                    const what = _.replace_what ?? return CommonTagsError.MissingReplaceArguments;
                    return try replaceAllLiteral(allocator, end_result, what, rw);
                },
                .newline_ws_collapse, .newline_leading_ws => try replaceWsPattern(allocator, end_result, rw, true),
                .all_ws_collapse => try replaceWsPattern(allocator, end_result, rw, false),
            };
        }
        if (_.kind == TransformerKind.custom and _.on_end_result_fn != null) {
            return try _.on_end_result_fn.?(allocator, end_result);
        }
        return try allocator.dupe(u8, end_result);
    }
}

fn isWhitespace(ch: u8): bool {
    return ch == ' ' or ch == '\t' or ch == '\n' or ch == '\r' or ch == 0x0b or ch == 0x0c;
}

fn isHorizontalWhitespace(ch: u8): bool {
    return ch == ' ' or ch == '\t' or ch == '\r' or ch == 0x0b or ch == 0x0c;
}

fn replaceAllLiteral(allocator: std.mem.Allocator, haystack: []const u8, needle: []const u8, replacement: []const u8): ![]u8 {
    if (needle.len == 0) return try allocator.dupe(u8, haystack);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let pos: usize = 0;
    while (pos < haystack.len) {
        if (found := std.mem.indexOfPos(u8, haystack, pos, needle)) {
            try out.appendSlice(allocator, haystack[pos..found]);
            try out.appendSlice(allocator, replacement);
            pos = found + needle.len;
        } else {
            try out.appendSlice(allocator, haystack[pos..]);
            break;
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn splitBySlice(allocator: std.mem.Allocator, input: []const u8, delim: []const u8): ![][]const u8 {
    let parts: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer parts.deinit(allocator);
    let pos: usize = 0;
    while (true) {
        if (found := std.mem.indexOfPos(u8, input, pos, delim)) {
            try parts.append(allocator, input[pos..found]);
            pos = found + delim.len;
        } else {
            try parts.append(allocator, input[pos..]);
            break;
        }
    }
    return try parts.toOwnedSlice(allocator);
}

fn replaceWsPattern(allocator: std.mem.Allocator, input: []const u8, replacement: []const u8, require_newline: bool): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (if (require_newline) input[i] == '\n' else isWhitespace(input[i])) {
            while (i < input.len and isWhitespace(input[i])) i += 1;
            try out.appendSlice(allocator, replacement);
        } else {
            try out.append(allocator, input[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn applyTrimResult(allocator: std.mem.Allocator, end_result: []const u8, side: []const u8): ![]u8 {
    if (side.len == 0) return try allocator.dupe(u8, std.mem.trim(u8, end_result, WS_CHARS));
    if (std.ascii.eqlIgnoreCase(side, "start") or std.ascii.eqlIgnoreCase(side, "left")) {
        return try allocator.dupe(u8, std.mem.trimLeft(u8, end_result, WS_CHARS));
    }
    if (std.ascii.eqlIgnoreCase(side, "end") or std.ascii.eqlIgnoreCase(side, "right")) {
        return try allocator.dupe(u8, std.mem.trimRight(u8, end_result, WS_CHARS));
    }
    return CommonTagsError.UnsupportedTrimSide;
}

fn applyStripIndent(allocator: std.mem.Allocator, end_result: []const u8, indent_type: []const u8): ![]u8 {
    const is_initial = std.mem.eql(u8, indent_type, "initial");
    const is_all = std.mem.eql(u8, indent_type, "all");
    if (!is_initial and !is_all) return CommonTagsError.UnknownStripIndentType;

    let min_indent: usize? = null;
    if (is_initial) {
        let pos: usize = 0;
        while (pos <= end_result.len) {
            let end = pos;
            while (end < end_result.len and end_result[end] != '\n') end += 1;
            let ws: usize = 0;
            while (pos + ws < end and isHorizontalWhitespace(end_result[pos + ws])) ws += 1;
            if (pos + ws < end and (min_indent == null or ws < min_indent.?)) min_indent = ws;
            if (end >= end_result.len) break;
            pos = end + 1;
        }
        if (min_indent == null or min_indent.? == 0) return try allocator.dupe(u8, end_result);
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let pos: usize = 0;
    while (pos <= end_result.len) {
        let end = pos;
        while (end < end_result.len and end_result[end] != '\n') end += 1;
        let start = pos;
        if (is_initial) {
            const strip_len = min_indent.?;
            if (end - pos >= strip_len) start = pos + strip_len;
        } else {
            while (start < end and isHorizontalWhitespace(end_result[start])) start += 1;
        }
        try out.appendSlice(allocator, end_result[start..end]);
        if (end >= end_result.len) break;
        try out.append(allocator, '\n');
        pos = end + 1;
    }
    return try out.toOwnedSlice(allocator);
}

fn matchTrailingIndent(result_so_far: []const u8): ([]const u8)? {
    if (result_so_far.len == 0) return null;
    let idx = result_so_far.len;
    while (idx > 0 and isHorizontalWhitespace(result_so_far[idx - 1])) idx -= 1;
    if (idx == result_so_far.len) return null;
    if (idx > 0 and result_so_far[idx - 1] == '\n') idx -= 1;
    return result_so_far[idx..];
}

fn applyInlineArray(allocator: std.mem.Allocator, items: []const []const u8, result_so_far: []const u8, opts: InlineArrayOptions): ![]u8 {
    const joiner = if (indent := matchTrailingIndent(result_so_far))
        try std.fmt.allocPrint(allocator, "{s}{s}", .{ opts.separator, indent })
    else
        try std.fmt.allocPrint(allocator, "{s} ", .{opts.separator});

    const joined = try std.mem.join(allocator, joiner, items);
    if (opts.conjunction.len > 0 and items.len > 1 and opts.separator.len > 0) {
        if (sep_idx := std.mem.lastIndexOf(u8, joined, opts.separator)) {
            const prefix = joined[0..sep_idx];
            const suffix = joined[sep_idx + opts.separator.len ..];
            const mid = if (opts.serial) opts.separator else "";
            return try std.fmt.allocPrint(allocator, "{s}{s} {s}{s}", .{ prefix, mid, opts.conjunction, suffix });
        }
    }
    return joined;
}

pub struct TemplateTag {
    transformers: []const Transformer,

    pub static fn init(transformers: []const Transformer): TemplateTag {
        return TemplateTag{ transformers: transformers };
    }

    pub fn transformString(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
        let arena = std.heap.ArenaAllocator.init(allocator);
        defer arena.deinit();
        let current: []const u8 = str;
        for (t of _.transformers) current = try t.applyOnString(arena.allocator(), current);
        return try allocator.dupe(u8, current);
    }

    pub fn transformSubstitution(allocator: std.mem.Allocator, substitution: Substitution, result_so_far: []const u8): !Substitution {
        let current = substitution;
        for (t of _.transformers) current = try t.applyOnSubstitution(allocator, current, result_so_far);
        return current;
    }

    pub fn transformEndResult(allocator: std.mem.Allocator, end_result: []const u8): ![]u8 {
        let arena = std.heap.ArenaAllocator.init(allocator);
        defer arena.deinit();
        let current: []const u8 = end_result;
        for (t of _.transformers) current = try t.applyOnEndResult(arena.allocator(), current);
        return try allocator.dupe(u8, current);
    }

    pub fn tagString(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
        return try _.transformEndResult(allocator, str);
    }

    pub fn interimTag(allocator: std.mem.Allocator, previous_tag: TemplateTag, template: []const []const u8, substitutions: []const Substitution): ![]u8 {
        const inner = try previous_tag.tag(allocator, template, substitutions);
        defer allocator.free(inner);
        const parts: [2][]const u8 = ["", ""];
        const subs: [1]Substitution = [Substitution.fromStr(inner)];
        return try _.tag(allocator, parts[0..2], subs[0..1]);
    }

    pub fn tag(allocator: std.mem.Allocator, strings: []const []const u8, expressions: []const Substitution): ![]u8 {
        if (strings.len == 0) return try _.transformEndResult(allocator, "");
        let arena = std.heap.ArenaAllocator.init(allocator);
        defer arena.deinit();
        const a = arena.allocator();

        let transformed = try a.alloc([]const u8, strings.len);
        let s_idx: usize = 0;
        while (s_idx < strings.len) {
            let cur: []const u8 = strings[s_idx];
            for (t of _.transformers) cur = try t.applyOnString(a, cur);
            transformed[s_idx] = cur;
            s_idx += 1;
        }

        let result_so_far: std.ArrayListUnmanaged(u8) = .empty;
        try result_so_far.appendSlice(a, transformed[0]);
        let i: usize = 1;
        while (i < transformed.len) {
            const raw_sub = if (i - 1 < expressions.len) expressions[i - 1] else Substitution.fromStr("");
            const sub_str = try (try _.transformSubstitution(a, raw_sub, result_so_far.items)).toString(a);
            try result_so_far.appendSlice(a, sub_str);
            try result_so_far.appendSlice(a, transformed[i]);
            i += 1;
        }

        let final_str: []const u8 = result_so_far.items;
        for (t of _.transformers) final_str = try t.applyOnEndResult(a, final_str);
        return try allocator.dupe(u8, final_str);
    }
}

pub fn trimResultTransformer(side: []const u8): Transformer {
    return Transformer{ kind: TransformerKind.trim_result, side: side };
}
pub fn stripIndentTransformer(indent_type: []const u8): Transformer {
    return Transformer{ kind: TransformerKind.strip_indent, indent_type: indent_type };
}
pub fn replaceResultTransformer(replace_what: ([]const u8)?, replace_with: ([]const u8)?): Transformer {
    return Transformer{ kind: TransformerKind.replace_result, replace_what: replace_what, replace_with: replace_with, pattern_kind: ResultPatternKind.literal };
}
pub fn replaceResultPatternTransformer(pattern_kind: ResultPatternKind, replace_with: []const u8): Transformer {
    return Transformer{ kind: TransformerKind.replace_result, replace_what: "", replace_with: replace_with, pattern_kind: pattern_kind };
}
pub fn replaceSubstitutionTransformer(replace_what: ([]const u8)?, replace_with: ([]const u8)?): Transformer {
    return Transformer{ kind: TransformerKind.replace_substitution, replace_what: replace_what, replace_with: replace_with };
}
pub fn replaceStringTransformer(replace_what: ([]const u8)?, replace_with: ([]const u8)?): Transformer {
    return Transformer{ kind: TransformerKind.replace_string, replace_what: replace_what, replace_with: replace_with };
}
pub fn inlineArrayTransformer(opts: InlineArrayOptions): Transformer {
    return Transformer{ kind: TransformerKind.inline_array, inline_opts: opts };
}
pub fn splitStringTransformer(split_by: ([]const u8)?): Transformer {
    return Transformer{ kind: TransformerKind.split_string, split_by: split_by };
}
pub fn removeNonPrintingValuesTransformer(): Transformer {
    return Transformer{ kind: TransformerKind.remove_non_printing };
}

const COMMA_LISTS_PIPE: [3]Transformer = [
    inlineArrayTransformer(InlineArrayOptions{ separator: "," }),
    stripIndentTransformer("initial"),
    trimResultTransformer(""),
];
const COMMA_LISTS_AND_PIPE: [3]Transformer = [
    inlineArrayTransformer(InlineArrayOptions{ separator: ",", conjunction: "and" }),
    stripIndentTransformer("initial"),
    trimResultTransformer(""),
];
const COMMA_LISTS_OR_PIPE: [3]Transformer = [
    inlineArrayTransformer(InlineArrayOptions{ separator: ",", conjunction: "or" }),
    stripIndentTransformer("initial"),
    trimResultTransformer(""),
];
const HTML_PIPE: [5]Transformer = [
    splitStringTransformer("\n"),
    removeNonPrintingValuesTransformer(),
    inlineArrayTransformer(InlineArrayOptions{}),
    stripIndentTransformer("initial"),
    trimResultTransformer(""),
];
const SAFE_HTML_PIPE: [10]Transformer = [
    splitStringTransformer("\n"),
    inlineArrayTransformer(InlineArrayOptions{}),
    stripIndentTransformer("initial"),
    trimResultTransformer(""),
    replaceSubstitutionTransformer("&", "&amp;"),
    replaceSubstitutionTransformer("<", "&lt;"),
    replaceSubstitutionTransformer(">", "&gt;"),
    replaceSubstitutionTransformer("\"", "&quot;"),
    replaceSubstitutionTransformer("'", "&#x27;"),
    replaceSubstitutionTransformer("`", "&#x60;"),
];
const ONE_LINE_PIPE: [2]Transformer = [
    replaceResultPatternTransformer(ResultPatternKind.newline_ws_collapse, " "),
    trimResultTransformer(""),
];
const ONE_LINE_TRIM_PIPE: [2]Transformer = [
    replaceResultPatternTransformer(ResultPatternKind.newline_leading_ws, ""),
    trimResultTransformer(""),
];
const ONE_LINE_COMMA_LISTS_PIPE: [3]Transformer = [
    inlineArrayTransformer(InlineArrayOptions{ separator: "," }),
    replaceResultPatternTransformer(ResultPatternKind.all_ws_collapse, " "),
    trimResultTransformer(""),
];
const ONE_LINE_COMMA_LISTS_AND_PIPE: [3]Transformer = [
    inlineArrayTransformer(InlineArrayOptions{ separator: ",", conjunction: "and" }),
    replaceResultPatternTransformer(ResultPatternKind.all_ws_collapse, " "),
    trimResultTransformer(""),
];
const ONE_LINE_COMMA_LISTS_OR_PIPE: [3]Transformer = [
    inlineArrayTransformer(InlineArrayOptions{ separator: ",", conjunction: "or" }),
    replaceResultPatternTransformer(ResultPatternKind.all_ws_collapse, " "),
    trimResultTransformer(""),
];
const INLINE_LISTS_PIPE: [3]Transformer = [
    inlineArrayTransformer(InlineArrayOptions{}),
    stripIndentTransformer("initial"),
    trimResultTransformer(""),
];
const ONE_LINE_INLINE_LISTS_PIPE: [3]Transformer = [
    inlineArrayTransformer(InlineArrayOptions{}),
    replaceResultPatternTransformer(ResultPatternKind.all_ws_collapse, " "),
    trimResultTransformer(""),
];
const STRIP_INDENT_PIPE: [2]Transformer = [
    stripIndentTransformer("initial"),
    trimResultTransformer(""),
];
const STRIP_INDENTS_PIPE: [2]Transformer = [
    stripIndentTransformer("all"),
    trimResultTransformer(""),
];

pub fn commaListsTag(): TemplateTag { return TemplateTag.init(COMMA_LISTS_PIPE[0..3]); }
pub fn commaLists(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try commaListsTag().tag(allocator, strings, subs);
}
pub fn commaListsAndTag(): TemplateTag { return TemplateTag.init(COMMA_LISTS_AND_PIPE[0..3]); }
pub fn commaListsAnd(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try commaListsAndTag().tag(allocator, strings, subs);
}
pub fn commaListsOrTag(): TemplateTag { return TemplateTag.init(COMMA_LISTS_OR_PIPE[0..3]); }
pub fn commaListsOr(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try commaListsOrTag().tag(allocator, strings, subs);
}
pub fn htmlTag(): TemplateTag { return TemplateTag.init(HTML_PIPE[0..5]); }
pub fn html(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try htmlTag().tag(allocator, strings, subs);
}
pub fn codeBlockTag(): TemplateTag { return htmlTag(); }
pub fn codeBlock(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try html(allocator, strings, subs);
}
pub fn sourceTag(): TemplateTag { return htmlTag(); }
pub fn source(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try html(allocator, strings, subs);
}
pub fn safeHtmlTag(): TemplateTag { return TemplateTag.init(SAFE_HTML_PIPE[0..10]); }
pub fn safeHtml(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try safeHtmlTag().tag(allocator, strings, subs);
}
pub fn oneLineTag(): TemplateTag { return TemplateTag.init(ONE_LINE_PIPE[0..2]); }
pub fn oneLine(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try oneLineTag().tag(allocator, strings, subs);
}
pub fn oneLineTrimTag(): TemplateTag { return TemplateTag.init(ONE_LINE_TRIM_PIPE[0..2]); }
pub fn oneLineTrim(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try oneLineTrimTag().tag(allocator, strings, subs);
}
pub fn oneLineCommaListsTag(): TemplateTag { return TemplateTag.init(ONE_LINE_COMMA_LISTS_PIPE[0..3]); }
pub fn oneLineCommaLists(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try oneLineCommaListsTag().tag(allocator, strings, subs);
}
pub fn oneLineCommaListsAndTag(): TemplateTag { return TemplateTag.init(ONE_LINE_COMMA_LISTS_AND_PIPE[0..3]); }
pub fn oneLineCommaListsAnd(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try oneLineCommaListsAndTag().tag(allocator, strings, subs);
}
pub fn oneLineCommaListsOrTag(): TemplateTag { return TemplateTag.init(ONE_LINE_COMMA_LISTS_OR_PIPE[0..3]); }
pub fn oneLineCommaListsOr(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try oneLineCommaListsOrTag().tag(allocator, strings, subs);
}
pub fn inlineListsTag(): TemplateTag { return TemplateTag.init(INLINE_LISTS_PIPE[0..3]); }
pub fn inlineLists(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try inlineListsTag().tag(allocator, strings, subs);
}
pub fn oneLineInlineListsTag(): TemplateTag { return TemplateTag.init(ONE_LINE_INLINE_LISTS_PIPE[0..3]); }
pub fn oneLineInlineLists(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try oneLineInlineListsTag().tag(allocator, strings, subs);
}
pub fn stripIndentTag(): TemplateTag { return TemplateTag.init(STRIP_INDENT_PIPE[0..2]); }
pub fn stripIndent(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try stripIndentTag().tag(allocator, strings, subs);
}
pub fn stripIndentsTag(): TemplateTag { return TemplateTag.init(STRIP_INDENTS_PIPE[0..2]); }
pub fn stripIndents(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try stripIndentsTag().tag(allocator, strings, subs);
}
