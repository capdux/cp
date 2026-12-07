// Source: npm/common-tags@1.8.2 (https://github.com/zspecza/common-tags, MIT) | Upstream LOC: 622 -> CP LOC: 999 (160.6%)
// Pure CP 1:1 port of common-tags: composable TemplateTag pipeline, all 8 transformers, and all 16 built-in tags.

const std = @import("std");

/// Errors returned by `common-tags` transformers on invalid configuration.
pub const CommonTagsError = error{
    UnsupportedTrimSide,
    UnknownStripIndentType,
    MissingReplaceArguments,
    MissingSplitDelimiter,
    OutOfMemory,
};

/// Discriminant for template substitution values.
pub enum SubstitutionKind {
    str,
    list,
    int,
    float,
    boolean,
    nan,
    null_val,
}

const EMPTY_STR_LIST: [0][]const u8 = [];

/// Represents a dynamic substitution value passed into a `TemplateTag`.
/// Mirrors JS substitution types: strings, string arrays, numbers, booleans, NaN, and null/undefined.
pub struct Substitution {
    kind: SubstitutionKind,
    str_val: []const u8 = "",
    list_val: []const []const u8 = EMPTY_STR_LIST[0..0],
    int_val: i64 = 0,
    float_val: f64 = 0.0,
    bool_val: bool = false,

    /// Construct a string substitution.
    pub static fn fromStr(s: []const u8): Substitution {
        return Substitution{
            kind: SubstitutionKind.str,
            str_val: s,
        };
    }

    /// Construct a string-array substitution (e.g., for `inlineArrayTransformer` / `commaLists`).
    pub static fn fromList(items: []const []const u8): Substitution {
        return Substitution{
            kind: SubstitutionKind.list,
            list_val: items,
        };
    }

    /// Construct an integer substitution.
    pub static fn fromInt(v: i64): Substitution {
        return Substitution{
            kind: SubstitutionKind.int,
            int_val: v,
        };
    }

    /// Construct a floating-point substitution (automatically marks `NaN` as `SubstitutionKind.nan`).
    pub static fn fromFloat(v: f64): Substitution {
        if (std.math.isNan(v)) {
            return Substitution{ kind: SubstitutionKind.nan };
        }
        return Substitution{
            kind: SubstitutionKind.float,
            float_val: v,
        };
    }

    /// Construct a boolean substitution.
    pub static fn fromBool(v: bool): Substitution {
        return Substitution{
            kind: SubstitutionKind.boolean,
            bool_val: v,
        };
    }

    /// Construct a `null` / `undefined` substitution.
    pub static fn fromNull(): Substitution {
        return Substitution{ kind: SubstitutionKind.null_val };
    }

    /// Construct a `NaN` substitution.
    pub static fn fromNaN(): Substitution {
        return Substitution{ kind: SubstitutionKind.nan };
    }

    /// Returns `true` if this substitution is a printing value (not `null`, `NaN`, or `boolean`).
    /// Mirrors upstream `removeNonPrintingValuesTransformer`'s `isValidValue`.
    pub fn isPrinting(): bool {
        if (_.kind == SubstitutionKind.null_val) return false;
        if (_.kind == SubstitutionKind.nan) return false;
        if (_.kind == SubstitutionKind.boolean) return false;
        if (_.kind == SubstitutionKind.float and std.math.isNan(_.float_val)) return false;
        return true;
    }

    /// Render this substitution to its string representation.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        if (_.kind == SubstitutionKind.str) {
            return try allocator.dupe(u8, _.str_val);
        }
        if (_.kind == SubstitutionKind.int) {
            return try std.fmt.allocPrint(allocator, "{d}", .{_.int_val});
        }
        if (_.kind == SubstitutionKind.float) {
            return try std.fmt.allocPrint(allocator, "{d}", .{_.float_val});
        }
        if (_.kind == SubstitutionKind.boolean) {
            return try allocator.dupe(u8, if (_.bool_val) "true" else "false");
        }
        if (_.kind == SubstitutionKind.nan) {
            return try allocator.dupe(u8, "NaN");
        }
        if (_.kind == SubstitutionKind.null_val) {
            return try allocator.dupe(u8, "null");
        }
        // JS Array.prototype.toString joins with ","
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.list_val.len) {
            if (i > 0) {
                try out.append(allocator, ',');
            }
            try out.appendSlice(allocator, _.list_val[i]);
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }
}

/// Options for `inlineArrayTransformer`.
pub struct InlineArrayOptions {
    /// The character/string that separates each item (default `""`).
    separator: []const u8 = "",
    /// Replace the last separator with this conjunction, e.g. `"and"` or `"or"` (default `""`).
    conjunction: []const u8 = "",
    /// Include the separator before the conjunction (Oxford comma, default `false`).
    serial: bool = false,
}

/// Pattern modes supported by `replaceResultTransformer` / `replaceResultPatternTransformer`.
pub enum ResultPatternKind {
    /// Literal substring replacement (all occurrences).
    literal,
    /// Matches `/(?:\n(?:\s*))+/g` (used by `oneLine`).
    newline_ws_collapse,
    /// Matches `/(?:\s+)/g` (used by `oneLineCommaLists*` and `oneLineInlineLists`).
    all_ws_collapse,
    /// Matches `/(?:\n\s*)/g` (used by `oneLineTrim`).
    newline_leading_ws,
}

/// Discriminant for built-in and custom `TemplateTag` transformers.
pub enum TransformerKind {
    trim_result,
    strip_indent,
    replace_result,
    replace_substitution,
    replace_string,
    inline_array,
    split_string,
    remove_non_printing,
    custom,
}

/// A composable transformer plugin consumed by `TemplateTag`.
/// Supports all 8 built-in `common-tags` transformers as well as custom hooks
/// (`on_string`, `on_substitution`, `on_end_result`).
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

    /// Create a custom transformer with optional `onString`, `onSubstitution`, and `onEndResult` hooks.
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

    /// Apply this transformer's `onString` hook, if any.
    pub fn applyOnString(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
        if (_.kind == TransformerKind.replace_string) {
            if (_.replace_what == null or _.replace_with == null) {
                return CommonTagsError.MissingReplaceArguments;
            }
            return try replaceAllLiteral(allocator, str, _.replace_what.?, _.replace_with.?);
        }
        if (_.kind == TransformerKind.custom and _.on_string_fn != null) {
            const hook = _.on_string_fn.?;
            return try hook(allocator, str);
        }
        return try allocator.dupe(u8, str);
    }

    /// Apply this transformer's `onSubstitution` hook, if any.
    pub fn applyOnSubstitution(allocator: std.mem.Allocator, substitution: Substitution, result_so_far: []const u8): !Substitution {
        if (_.kind == TransformerKind.split_string) {
            if (_.split_by == null) {
                return CommonTagsError.MissingSplitDelimiter;
            }
            const delim = _.split_by.?;
            if (substitution.kind == SubstitutionKind.str and delim.len > 0 and std.mem.indexOf(u8, substitution.str_val, delim) != null) {
                const parts = try splitBySlice(allocator, substitution.str_val, delim);
                return Substitution.fromList(parts);
            }
            return substitution;
        }
        if (_.kind == TransformerKind.remove_non_printing) {
            if (substitution.kind == SubstitutionKind.list) {
                return substitution;
            }
            if (substitution.isPrinting()) {
                return substitution;
            }
            return Substitution.fromStr("");
        }
        if (_.kind == TransformerKind.inline_array) {
            if (substitution.kind == SubstitutionKind.list) {
                const joined = try applyInlineArray(allocator, substitution.list_val, result_so_far, _.inline_opts);
                return Substitution.fromStr(joined);
            }
            return substitution;
        }
        if (_.kind == TransformerKind.replace_substitution) {
            if (_.replace_what == null or _.replace_with == null) {
                return CommonTagsError.MissingReplaceArguments;
            }
            if (substitution.kind == SubstitutionKind.null_val) {
                return substitution;
            }
            const rendered = try substitution.toString(allocator);
            const replaced = try replaceAllLiteral(allocator, rendered, _.replace_what.?, _.replace_with.?);
            return Substitution.fromStr(replaced);
        }
        if (_.kind == TransformerKind.custom and _.on_substitution_fn != null) {
            const hook = _.on_substitution_fn.?;
            return try hook(allocator, substitution, result_so_far);
        }
        return substitution;
    }

    /// Apply this transformer's `onEndResult` hook, if any.
    pub fn applyOnEndResult(allocator: std.mem.Allocator, end_result: []const u8): ![]u8 {
        if (_.kind == TransformerKind.trim_result) {
            return try applyTrimResult(allocator, end_result, _.side);
        }
        if (_.kind == TransformerKind.strip_indent) {
            return try applyStripIndent(allocator, end_result, _.indent_type);
        }
        if (_.kind == TransformerKind.replace_result) {
            if (_.replace_with == null) {
                return CommonTagsError.MissingReplaceArguments;
            }
            if (_.pattern_kind == ResultPatternKind.literal) {
                if (_.replace_what == null) {
                    return CommonTagsError.MissingReplaceArguments;
                }
                return try replaceAllLiteral(allocator, end_result, _.replace_what.?, _.replace_with.?);
            }
            if (_.pattern_kind == ResultPatternKind.newline_ws_collapse) {
                return try replaceNewlineWsCollapse(allocator, end_result, _.replace_with.?);
            }
            if (_.pattern_kind == ResultPatternKind.all_ws_collapse) {
                return try replaceAllWsCollapse(allocator, end_result, _.replace_with.?);
            }
            return try replaceNewlineLeadingWs(allocator, end_result, _.replace_with.?);
        }
        if (_.kind == TransformerKind.custom and _.on_end_result_fn != null) {
            const hook = _.on_end_result_fn.?;
            return try hook(allocator, end_result);
        }
        return try allocator.dupe(u8, end_result);
    }
}

// ============================================================================
// Internal string & whitespace utilities
// ============================================================================

fn isWhitespace(ch: u8): bool {
    return ch == ' ' or ch == '\t' or ch == '\n' or ch == '\r' or ch == 0x0b or ch == 0x0c;
}

fn isHorizontalWhitespace(ch: u8): bool {
    return ch == ' ' or ch == '\t' or ch == '\r' or ch == 0x0b or ch == 0x0c;
}

fn eqlIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' and ca <= 'Z') ca += 32;
        if (cb >= 'A' and cb <= 'Z') cb += 32;
        if (ca != cb) return false;
        i += 1;
    }
    return true;
}

/// Replace all literal occurrences of `needle` with `replacement` in `haystack`.
fn replaceAllLiteral(allocator: std.mem.Allocator, haystack: []const u8, needle: []const u8, replacement: []const u8): ![]u8 {
    if (needle.len == 0) {
        return try allocator.dupe(u8, haystack);
    }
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

/// Split `input` by delimiter `delim` into a slice of sub-slices.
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

/// Apply `/(?:\n(?:\s*))+/g` replacement (used by `oneLine`).
fn replaceNewlineWsCollapse(allocator: std.mem.Allocator, input: []const u8, replacement: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\n') {
            while (i < input.len and isWhitespace(input[i])) {
                i += 1;
            }
            try out.appendSlice(allocator, replacement);
        } else {
            try out.append(allocator, input[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Apply `/(?:\s+)/g` replacement (used by `oneLineCommaLists*` and `oneLineInlineLists`).
fn replaceAllWsCollapse(allocator: std.mem.Allocator, input: []const u8, replacement: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (isWhitespace(input[i])) {
            while (i < input.len and isWhitespace(input[i])) {
                i += 1;
            }
            try out.appendSlice(allocator, replacement);
        } else {
            try out.append(allocator, input[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Apply `/(?:\n\s*)/g` replacement (used by `oneLineTrim`).
fn replaceNewlineLeadingWs(allocator: std.mem.Allocator, input: []const u8, replacement: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\n') {
            i += 1;
            while (i < input.len and isWhitespace(input[i])) {
                i += 1;
            }
            try out.appendSlice(allocator, replacement);
        } else {
            try out.append(allocator, input[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Apply `trimResultTransformer` logic (`""`, `"start"`, `"left"`, `"end"`, `"right"`).
fn applyTrimResult(allocator: std.mem.Allocator, end_result: []const u8, side: []const u8): ![]u8 {
    if (side.len == 0) {
        let start: usize = 0;
        while (start < end_result.len and isWhitespace(end_result[start])) {
            start += 1;
        }
        let end: usize = end_result.len;
        while (end > start and isWhitespace(end_result[end - 1])) {
            end -= 1;
        }
        return try allocator.dupe(u8, end_result[start..end]);
    }
    if (eqlIgnoreCaseAscii(side, "start") or eqlIgnoreCaseAscii(side, "left")) {
        let start: usize = 0;
        while (start < end_result.len and isWhitespace(end_result[start])) {
            start += 1;
        }
        return try allocator.dupe(u8, end_result[start..]);
    }
    if (eqlIgnoreCaseAscii(side, "end") or eqlIgnoreCaseAscii(side, "right")) {
        let end: usize = end_result.len;
        while (end > 0 and isWhitespace(end_result[end - 1])) {
            end -= 1;
        }
        return try allocator.dupe(u8, end_result[0..end]);
    }
    return CommonTagsError.UnsupportedTrimSide;
}

/// Apply `stripIndentTransformer` logic (`"initial"` or `"all"`).
fn applyStripIndent(allocator: std.mem.Allocator, end_result: []const u8, indent_type: []const u8): ![]u8 {
    if (std.mem.eql(u8, indent_type, "initial")) {
        // Find shortest leading horizontal-whitespace indentation on lines containing non-whitespace.
        let min_indent: usize? = null;
        let line_start: usize = 0;
        while (line_start <= end_result.len) {
            let line_end = line_start;
            while (line_end < end_result.len and end_result[line_end] != '\n') {
                line_end += 1;
            }
            let ws: usize = 0;
            while (line_start + ws < line_end and isHorizontalWhitespace(end_result[line_start + ws])) {
                ws += 1;
            }
            if (line_start + ws < line_end) {
                if (min_indent == null or ws < min_indent.?) {
                    min_indent = ws;
                }
            }
            if (line_end >= end_result.len) {
                break;
            }
            line_start = line_end + 1;
        }

        if (min_indent == null or min_indent.? == 0) {
            return try allocator.dupe(u8, end_result);
        }
        const strip_len = min_indent.?;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        let pos: usize = 0;
        while (pos <= end_result.len) {
            let line_end = pos;
            while (line_end < end_result.len and end_result[line_end] != '\n') {
                line_end += 1;
            }
            const line_len = line_end - pos;
            if (line_len >= strip_len) {
                try out.appendSlice(allocator, end_result[pos + strip_len .. line_end]);
            } else {
                try out.appendSlice(allocator, end_result[pos..line_end]);
            }
            if (line_end >= end_result.len) {
                break;
            }
            try out.append(allocator, '\n');
            pos = line_end + 1;
        }
        return try out.toOwnedSlice(allocator);
    }

    if (std.mem.eql(u8, indent_type, "all")) {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        let pos: usize = 0;
        while (pos <= end_result.len) {
            let line_end = pos;
            while (line_end < end_result.len and end_result[line_end] != '\n') {
                line_end += 1;
            }
            let ws = pos;
            while (ws < line_end and isHorizontalWhitespace(end_result[ws])) {
                ws += 1;
            }
            try out.appendSlice(allocator, end_result[ws..line_end]);
            if (line_end >= end_result.len) {
                break;
            }
            try out.append(allocator, '\n');
            pos = line_end + 1;
        }
        return try out.toOwnedSlice(allocator);
    }

    return CommonTagsError.UnknownStripIndentType;
}

/// Match trailing `/(\n?[^\S\n]+)$/` on `result_so_far` for `inlineArrayTransformer`.
fn matchTrailingIndent(result_so_far: []const u8): ([]const u8)? {
    if (result_so_far.len == 0) {
        return null;
    }
    let idx = result_so_far.len;
    while (idx > 0 and isHorizontalWhitespace(result_so_far[idx - 1])) {
        idx -= 1;
    }
    if (idx == result_so_far.len) {
        return null;
    }
    if (idx > 0 and result_so_far[idx - 1] == '\n') {
        idx -= 1;
    }
    return result_so_far[idx..];
}

/// Apply `inlineArrayTransformer` logic to an array substitution.
fn applyInlineArray(
    allocator: std.mem.Allocator,
    items: []const []const u8,
    result_so_far: []const u8,
    opts: InlineArrayOptions,
): ![]u8 {
    let joiner: []u8 = undefined;
    if (indent := matchTrailingIndent(result_so_far)) {
        joiner = try std.fmt.allocPrint(allocator, "{s}{s}", .{ opts.separator, indent });
    } else {
        joiner = try std.fmt.allocPrint(allocator, "{s} ", .{opts.separator});
    }

    let joined_buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer joined_buf.deinit(allocator);
    let i: usize = 0;
    while (i < items.len) {
        if (i > 0) {
            try joined_buf.appendSlice(allocator, joiner);
        }
        try joined_buf.appendSlice(allocator, items[i]);
        i += 1;
    }
    const joined = try joined_buf.toOwnedSlice(allocator);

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

// ============================================================================
// Core: TemplateTag
// ============================================================================

/// Consumes a pipeline of composable transformer plugins and produces a template tag.
pub struct TemplateTag {
    transformers: []const Transformer,

    /// Construct a `TemplateTag` from a slice of transformers.
    pub static fn init(transformers: []const Transformer): TemplateTag {
        return TemplateTag{
            transformers: transformers,
        };
    }

    /// Iterate through each transformer, applying `onString` before substitutions are processed.
    pub fn transformString(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
        let arena = std.heap.ArenaAllocator.init(allocator);
        defer arena.deinit();
        const a = arena.allocator();

        let current: []const u8 = str;
        let i: usize = 0;
        while (i < _.transformers.len) {
            current = try _.transformers[i].applyOnString(a, current);
            i += 1;
        }
        return try allocator.dupe(u8, current);
    }

    /// Iterate through each transformer, applying `onSubstitution` to a substitution value.
    pub fn transformSubstitution(allocator: std.mem.Allocator, substitution: Substitution, result_so_far: []const u8): !Substitution {
        let current = substitution;
        let i: usize = 0;
        while (i < _.transformers.len) {
            current = try _.transformers[i].applyOnSubstitution(allocator, current, result_so_far);
            i += 1;
        }
        return current;
    }

    /// Iterate through each transformer, applying `onEndResult` after all substitutions are joined.
    pub fn transformEndResult(allocator: std.mem.Allocator, end_result: []const u8): ![]u8 {
        let arena = std.heap.ArenaAllocator.init(allocator);
        defer arena.deinit();
        const a = arena.allocator();

        let current: []const u8 = end_result;
        let i: usize = 0;
        while (i < _.transformers.len) {
            current = try _.transformers[i].applyOnEndResult(a, current);
            i += 1;
        }
        return try allocator.dupe(u8, current);
    }

    /// Transform a plain string directly (mirrors `tag('...')` overload in JS).
    pub fn tagString(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
        return try _.transformEndResult(allocator, str);
    }

    /// Compose this tag with `previous_tag` (mirrors `tag(otherTag)\`...\`` / `interimTag`).
    pub fn interimTag(
        allocator: std.mem.Allocator,
        previous_tag: TemplateTag,
        template: []const []const u8,
        substitutions: []const Substitution,
    ): ![]u8 {
        const inner = try previous_tag.tag(allocator, template, substitutions);
        defer allocator.free(inner);
        const parts: [2][]const u8 = ["", ""];
        const subs: [1]Substitution = [Substitution.fromStr(inner)];
        return try _.tag(allocator, parts[0..2], subs[0..1]);
    }

    /// Apply all transformers to a tagged template (`strings` chunks and `expressions` substitutions).
    pub fn tag(
        allocator: std.mem.Allocator,
        strings: []const []const u8,
        expressions: []const Substitution,
    ): ![]u8 {
        if (strings.len == 0) {
            return try _.transformEndResult(allocator, "");
        }

        let arena = std.heap.ArenaAllocator.init(allocator);
        defer arena.deinit();
        const a = arena.allocator();

        // Step 1: transform each template string chunk via `onString`
        let transformed_strings = try a.alloc([]const u8, strings.len);
        let s_idx: usize = 0;
        while (s_idx < strings.len) {
            let cur: []const u8 = strings[s_idx];
            let t_idx: usize = 0;
            while (t_idx < _.transformers.len) {
                cur = try _.transformers[t_idx].applyOnString(a, cur);
                t_idx += 1;
            }
            transformed_strings[s_idx] = cur;
            s_idx += 1;
        }

        // Step 2: reduce chunks with `processSubstitutions`
        let result_so_far: std.ArrayListUnmanaged(u8) = .empty;
        try result_so_far.appendSlice(a, transformed_strings[0]);

        let i: usize = 1;
        while (i < transformed_strings.len) {
            const sub_idx = i - 1;
            const raw_sub = if (sub_idx < expressions.len) expressions[sub_idx] else Substitution.fromStr("");
            const transformed_sub = try _.transformSubstitution(a, raw_sub, result_so_far.items);
            const sub_str = try transformed_sub.toString(a);
            try result_so_far.appendSlice(a, sub_str);
            try result_so_far.appendSlice(a, transformed_strings[i]);
            i += 1;
        }

        // Step 3: apply `onEndResult` pipeline and dupe onto caller allocator
        let final_str: []const u8 = result_so_far.items;
        let t_idx: usize = 0;
        while (t_idx < _.transformers.len) {
            final_str = try _.transformers[t_idx].applyOnEndResult(a, final_str);
            t_idx += 1;
        }
        return try allocator.dupe(u8, final_str);
    }
}

// ============================================================================
// All 8 Transformers (1:1 exports)
// ============================================================================

/// TemplateTag transformer that trims whitespace on the end result of a tagged template.
/// `side` can be `""` (both), `"start"` / `"left"`, or `"end"` / `"right"`.
pub fn trimResultTransformer(side: []const u8): Transformer {
    return Transformer{
        kind: TransformerKind.trim_result,
        side: side,
    };
}

/// Strips indentation from a template literal.
/// `indent_type` can be `"initial"` (shortest common leading indent) or `"all"` (all leading indent).
pub fn stripIndentTransformer(indent_type: []const u8): Transformer {
    return Transformer{
        kind: TransformerKind.strip_indent,
        indent_type: indent_type,
    };
}

/// Replaces occurrences of `replace_what` with `replace_with` on the end result.
pub fn replaceResultTransformer(replace_what: ([]const u8)?, replace_with: ([]const u8)?): Transformer {
    return Transformer{
        kind: TransformerKind.replace_result,
        replace_what: replace_what,
        replace_with: replace_with,
        pattern_kind: ResultPatternKind.literal,
    };
}

/// Replaces built-in regex whitespace patterns on the end result.
pub fn replaceResultPatternTransformer(pattern_kind: ResultPatternKind, replace_with: []const u8): Transformer {
    return Transformer{
        kind: TransformerKind.replace_result,
        replace_what: "",
        replace_with: replace_with,
        pattern_kind: pattern_kind,
    };
}

/// Replaces occurrences of `replace_what` with `replace_with` on each non-null substitution.
pub fn replaceSubstitutionTransformer(replace_what: ([]const u8)?, replace_with: ([]const u8)?): Transformer {
    return Transformer{
        kind: TransformerKind.replace_substitution,
        replace_what: replace_what,
        replace_with: replace_with,
    };
}

/// Replaces occurrences of `replace_what` with `replace_with` on each template string chunk.
pub fn replaceStringTransformer(replace_what: ([]const u8)?, replace_with: ([]const u8)?): Transformer {
    return Transformer{
        kind: TransformerKind.replace_string,
        replace_what: replace_what,
        replace_with: replace_with,
    };
}

/// Converts an array substitution to a string containing an inline list, preserving indentation.
pub fn inlineArrayTransformer(opts: InlineArrayOptions): Transformer {
    return Transformer{
        kind: TransformerKind.inline_array,
        inline_opts: opts,
    };
}

/// Splits a string substitution containing `split_by` into an array substitution.
pub fn splitStringTransformer(split_by: ([]const u8)?): Transformer {
    return Transformer{
        kind: TransformerKind.split_string,
        split_by: split_by,
    };
}

/// Removes non-printing substitution values (`null`, `NaN`, `boolean`) by replacing them with `""`.
pub fn removeNonPrintingValuesTransformer(): Transformer {
    return Transformer{
        kind: TransformerKind.remove_non_printing,
    };
}

// ============================================================================
// All 16 Built-in Tags (1:1 exports)
// ============================================================================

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

/// Return the `commaLists` `TemplateTag` instance.
pub fn commaListsTag(): TemplateTag { return TemplateTag.init(COMMA_LISTS_PIPE[0..3]); }
/// Render a template using `commaLists`.
pub fn commaLists(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try commaListsTag().tag(allocator, strings, subs);
}

/// Return the `commaListsAnd` `TemplateTag` instance.
pub fn commaListsAndTag(): TemplateTag { return TemplateTag.init(COMMA_LISTS_AND_PIPE[0..3]); }
/// Render a template using `commaListsAnd`.
pub fn commaListsAnd(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try commaListsAndTag().tag(allocator, strings, subs);
}

/// Return the `commaListsOr` `TemplateTag` instance.
pub fn commaListsOrTag(): TemplateTag { return TemplateTag.init(COMMA_LISTS_OR_PIPE[0..3]); }
/// Render a template using `commaListsOr`.
pub fn commaListsOr(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try commaListsOrTag().tag(allocator, strings, subs);
}

/// Return the `html` `TemplateTag` instance.
pub fn htmlTag(): TemplateTag { return TemplateTag.init(HTML_PIPE[0..5]); }
/// Render a template using `html`.
pub fn html(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try htmlTag().tag(allocator, strings, subs);
}

/// Return the `codeBlock` `TemplateTag` instance (alias of `html`).
pub fn codeBlockTag(): TemplateTag { return htmlTag(); }
/// Render a template using `codeBlock` (alias of `html`).
pub fn codeBlock(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try html(allocator, strings, subs);
}

/// Return the `source` `TemplateTag` instance (alias of `html`).
pub fn sourceTag(): TemplateTag { return htmlTag(); }
/// Render a template using `source` (alias of `html`).
pub fn source(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try html(allocator, strings, subs);
}

/// Return the `safeHtml` `TemplateTag` instance.
pub fn safeHtmlTag(): TemplateTag { return TemplateTag.init(SAFE_HTML_PIPE[0..10]); }
/// Render a template using `safeHtml`.
pub fn safeHtml(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try safeHtmlTag().tag(allocator, strings, subs);
}

/// Return the `oneLine` `TemplateTag` instance.
pub fn oneLineTag(): TemplateTag { return TemplateTag.init(ONE_LINE_PIPE[0..2]); }
/// Render a template using `oneLine`.
pub fn oneLine(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try oneLineTag().tag(allocator, strings, subs);
}

/// Return the `oneLineTrim` `TemplateTag` instance.
pub fn oneLineTrimTag(): TemplateTag { return TemplateTag.init(ONE_LINE_TRIM_PIPE[0..2]); }
/// Render a template using `oneLineTrim`.
pub fn oneLineTrim(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try oneLineTrimTag().tag(allocator, strings, subs);
}

/// Return the `oneLineCommaLists` `TemplateTag` instance.
pub fn oneLineCommaListsTag(): TemplateTag { return TemplateTag.init(ONE_LINE_COMMA_LISTS_PIPE[0..3]); }
/// Render a template using `oneLineCommaLists`.
pub fn oneLineCommaLists(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try oneLineCommaListsTag().tag(allocator, strings, subs);
}

/// Return the `oneLineCommaListsAnd` `TemplateTag` instance.
pub fn oneLineCommaListsAndTag(): TemplateTag { return TemplateTag.init(ONE_LINE_COMMA_LISTS_AND_PIPE[0..3]); }
/// Render a template using `oneLineCommaListsAnd`.
pub fn oneLineCommaListsAnd(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try oneLineCommaListsAndTag().tag(allocator, strings, subs);
}

/// Return the `oneLineCommaListsOr` `TemplateTag` instance.
pub fn oneLineCommaListsOrTag(): TemplateTag { return TemplateTag.init(ONE_LINE_COMMA_LISTS_OR_PIPE[0..3]); }
/// Render a template using `oneLineCommaListsOr`.
pub fn oneLineCommaListsOr(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try oneLineCommaListsOrTag().tag(allocator, strings, subs);
}

/// Return the `inlineLists` `TemplateTag` instance.
pub fn inlineListsTag(): TemplateTag { return TemplateTag.init(INLINE_LISTS_PIPE[0..3]); }
/// Render a template using `inlineLists`.
pub fn inlineLists(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try inlineListsTag().tag(allocator, strings, subs);
}

/// Return the `oneLineInlineLists` `TemplateTag` instance.
pub fn oneLineInlineListsTag(): TemplateTag { return TemplateTag.init(ONE_LINE_INLINE_LISTS_PIPE[0..3]); }
/// Render a template using `oneLineInlineLists`.
pub fn oneLineInlineLists(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try oneLineInlineListsTag().tag(allocator, strings, subs);
}

/// Return the `stripIndent` `TemplateTag` instance.
pub fn stripIndentTag(): TemplateTag { return TemplateTag.init(STRIP_INDENT_PIPE[0..2]); }
/// Render a template using `stripIndent`.
pub fn stripIndent(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try stripIndentTag().tag(allocator, strings, subs);
}

/// Return the `stripIndents` `TemplateTag` instance.
pub fn stripIndentsTag(): TemplateTag { return TemplateTag.init(STRIP_INDENTS_PIPE[0..2]); }
/// Render a template using `stripIndents`.
pub fn stripIndents(allocator: std.mem.Allocator, strings: []const []const u8, subs: []const Substitution): ![]u8 {
    return try stripIndentsTag().tag(allocator, strings, subs);
}
