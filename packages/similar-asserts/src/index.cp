// Source: crates.io/similar-asserts@2.0.0 (https://github.com/mitsuhiko/similar-asserts, Apache-2.0) | Upstream LOC: 865 -> CP LOC: 1024 (118.4%)
//
// Enhances equality assertions with colorized, context-grouped diffs powered by `similar`
// and `cap:ansi`, plus structured Debug and Serde-style formatting.

const std = @import("std");
import { AnsiColor, AnsiStyle } from "cap:ansi";
import { DIFF_DELETE, DIFF_EQUAL, DIFF_INSERT, DiffOp, diffLines } from "similar";

export {
    PrintMode,
    isStringType,
    asStringSlice,
    typeNameOf,
    printObject,
} from "./print.cp";

export {
    DebugSerializer,
    SeqSerializer,
    TupleSerializer,
    MapSerializer,
    StructSerializer,
    formatSerdeDebug,
} from "./serde_impl.cp";

import { PrintMode, printObject } from "./print.cp";
import { formatSerdeDebug } from "./serde_impl.cp";

/// Default maximum characters shown per side in the header before truncation.
pub const DEFAULT_MAX_STRING_LENGTH: usize = 200;
/// Default number of unchanged context lines shown above and below each diff hunk.
pub const DEFAULT_CONTEXT_SIZE: usize = 4;

/// Errors returned by non-panicking assertion helpers.
pub error AssertError {
    AssertionFailed,
}

/// Configuration controlling truncation, context grouping, and ANSI colorization.
pub struct DiffConfig {
    pub max_string_length: usize = DEFAULT_MAX_STRING_LENGTH,
    pub context_size: usize = DEFAULT_CONTEXT_SIZE,
    pub colored: bool = true,

    pub static fn default(): DiffConfig {
        return DiffConfig{};
    }
}

/// Result of UTF-8 codepoint-aware string truncation.
pub struct TruncateResult {
    pub slice: []const u8,
    pub truncated: bool,
}

/// Truncates `s` to at most `max_chars` UTF-8 codepoints.
/// Passing `max_chars == 0` disables truncation.
pub fn truncateStr(s: []const u8, max_chars: usize): TruncateResult {
    if (max_chars == 0) {
        return TruncateResult{ slice: s, truncated: false };
    }
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (count == max_chars) {
            return TruncateResult{ slice: s[0..i], truncated: true };
        }
        const cp_len = std.unicode.utf8ByteSequenceLength(s[i]) catch 1;
        i = @min(i + cp_len, s.len);
        count += 1;
    }
    return TruncateResult{ slice: s, truncated: false };
}

/// Returns the trailing newline sequence of `s` (`"\r\n"`, `"\r"`, `"\n"`, or `""`).
pub fn trailingNewline(s: []const u8): []const u8 {
    if (std.mem.endsWith(u8, s, "\r\n")) {
        return "\r\n";
    } else if (std.mem.endsWith(u8, s, "\r")) {
        return "\r";
    } else if (std.mem.endsWith(u8, s, "\n")) {
        return "\n";
    } else {
        return "";
    }
}

/// Detected newline styles present in a string.
pub struct NewlineKinds {
    pub cr: bool,
    pub crlf: bool,
    pub lf: bool,
}

/// Scans `s` and reports which line-ending conventions (`\r`, `\r\n`, `\n`) appear.
pub fn detectNewlines(s: []const u8): NewlineKinds {
    let last_cr = false;
    let detected_crlf = false;
    let detected_cr = false;
    let detected_lf = false;

    for (b of s) {
        if (b == '\n') {
            if (last_cr) {
                detected_crlf = true;
                last_cr = false;
            } else {
                detected_lf = true;
            }
            continue;
        }
        if (last_cr) {
            detected_cr = true;
        }
        last_cr = (b == '\r');
    }
    if (last_cr) {
        detected_cr = true;
    }

    return NewlineKinds{
        cr: detected_cr,
        crlf: detected_crlf,
        lf: detected_lf,
    };
}

/// Returns `true` if `left` and `right` differ in trailing newline or mix multiple newline styles.
pub fn newlinesMatter(left: []const u8, right: []const u8): bool {
    if (!std.mem.eql(u8, trailingNewline(left), trailingNewline(right))) {
        return true;
    }
    const k1 = detectNewlines(left);
    const k2 = detectNewlines(right);

    let styles: usize = 0;
    if (k1.cr || k2.cr) styles += 1;
    if (k1.crlf || k2.crlf) styles += 1;
    if (k1.lf || k2.lf) styles += 1;

    return styles > 1;
}

/// Renders invisible CR/LF characters with visible Unicode markers (`␍`, `␊`).
pub fn renderVisibleNewlines(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '\r' && i + 1 < s.len && s[i + 1] == '\n') {
            try out.appendSlice(alloc, "␍␊\r\n");
            i += 2;
        } else if (s[i] == '\r') {
            try out.appendSlice(alloc, "␍\r");
            i += 1;
        } else if (s[i] == '\n') {
            try out.appendSlice(alloc, "␊\n");
            i += 1;
        } else {
            try out.append(alloc, s[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn countUtf8Chars(s: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const cp_len = std.unicode.utf8ByteSequenceLength(s[i]) catch 1;
        i = @min(i + cp_len, s.len);
        count += 1;
    }
    return count;
}

fn appendStyled(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    style: AnsiStyle,
    text: []const u8,
    colored: bool,
): !void {
    if (!colored || style.isEmpty()) {
        try out.appendSlice(alloc, text);
        return;
    }
    const needed = text.len + 32;
    let tmp = try alloc.alloc(u8, needed);
    defer alloc.free(tmp);
    if (styled := style.format(text, tmp)) {
        try out.appendSlice(alloc, styled);
    } else {
        try out.appendSlice(alloc, text);
    }
}

fn splitLinesRaw(alloc: std.mem.Allocator, text: []const u8): ![][]const u8 {
    let lines: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer lines.deinit(alloc);
    if (text.len == 0) {
        return try lines.toOwnedSlice(alloc);
    }
    let start: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == '\n') {
            try lines.append(alloc, text[start .. i + 1]);
            start = i + 1;
        }
        i += 1;
    }
    if (start < text.len) {
        try lines.append(alloc, text[start..text.len]);
    }
    return try lines.toOwnedSlice(alloc);
}

/// A console-printable diff mirroring Rust `similar_asserts::SimpleDiff`.
pub struct SimpleDiff {
    pub left_short: []const u8,
    pub right_short: []const u8,
    pub left_expanded: ([]const u8)?,
    pub right_expanded: ([]const u8)?,
    pub left_label: []const u8,
    pub right_label: []const u8,

    /// Creates a diff from two strings and their side labels.
    pub static fn fromStr(
        left_val: []const u8,
        right_val: []const u8,
        left_label: []const u8,
        right_label: []const u8,
    ): SimpleDiff {
        return SimpleDiff{
            left_short: left_val,
            right_short: right_val,
            left_expanded: null,
            right_expanded: null,
            left_label: left_label,
            right_label: right_label,
        };
    }

    /// Creates a diff from optional short and expanded representations.
    pub static fn fromFormatted(
        left_short: ([]const u8)?,
        right_short: ([]const u8)?,
        left_expanded: ([]const u8)?,
        right_expanded: ([]const u8)?,
        left_label: []const u8,
        right_label: []const u8,
    ): SimpleDiff {
        return SimpleDiff{
            left_short: left_short ?? "<unprintable object>",
            right_short: right_short ?? "<unprintable object>",
            left_expanded: left_expanded,
            right_expanded: right_expanded,
            left_label: left_label,
            right_label: right_label,
        };
    }

    /// Returns the left text used for diffing (expanded if present, else short).
    pub fn left(): []const u8 {
        return _.left_expanded ?? _.left_short;
    }

    /// Returns the right text used for diffing (expanded if present, else short).
    pub fn right(): []const u8 {
        return _.right_expanded ?? _.right_short;
    }

    /// Returns the maximum character width of the left and right labels.
    pub fn labelPadding(): usize {
        return @max(countUtf8Chars(_.left_label), countUtf8Chars(_.right_label));
    }

    /// Renders the diff body using `similar.diffLines` and `cap:ansi` styling.
    pub fn formatDiff(alloc: std.mem.Allocator, config: DiffConfig): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        const left_text = _.left();
        const right_text = _.right();
        const show_newlines = newlinesMatter(left_text, right_text);

        const bold_style = AnsiStyle{ bold: true };
        const dim_style = AnsiStyle{ dim: true };
        const red_style = AnsiStyle{ fg: .red };
        const red_dim_style = AnsiStyle{ fg: .red, dim: true };
        const red_marker_style = AnsiStyle{ fg: .red, dim: true, bold: true };
        const green_style = AnsiStyle{ fg: .green };
        const green_dim_style = AnsiStyle{ fg: .green, dim: true };
        const green_marker_style = AnsiStyle{ fg: .green, dim: true, bold: true };
        const eq_marker_style = AnsiStyle{ dim: true, bold: true };

        if (std.mem.eql(u8, left_text, right_text)) {
            try appendStyled(alloc, &out, bold_style, "Invisible differences", config.colored);
            try out.appendSlice(alloc, ": the two values are the same in string form.\n");
            return try out.toOwnedSlice(alloc);
        }

        // Header line: Differences (-left|+right):
        try appendStyled(alloc, &out, bold_style, "Differences", config.colored);
        try out.appendSlice(alloc, " (");
        try appendStyled(alloc, &out, red_dim_style, "-", config.colored);
        try appendStyled(alloc, &out, red_style, _.left_label, config.colored);
        try out.append(alloc, '|');
        try appendStyled(alloc, &out, green_dim_style, "+", config.colored);
        try appendStyled(alloc, &out, green_style, _.right_label, config.colored);
        try out.appendSlice(alloc, "):\n");

        const left_lines = try splitLinesRaw(alloc, left_text);
        defer alloc.free(left_lines);
        const right_lines = try splitLinesRaw(alloc, right_text);
        defer alloc.free(right_lines);

        const max_ops = left_lines.len + right_lines.len + 16;
        let ops_buf = try alloc.alloc(DiffOp, max_ops);
        defer alloc.free(ops_buf);
        const stats = diffLines(left_text, right_text, ops_buf);
        const ops = ops_buf[0..stats.total_ops];

        // Mark which ops should be displayed within `context_size` of any non-equal op.
        let visible = try alloc.alloc(bool, ops.len);
        defer alloc.free(visible);
        for (i of 0..ops.len) {
            visible[i] = false;
        }
        for (i of 0..ops.len) {
            if (ops[i].tag != DIFF_EQUAL) {
                const start_idx = if (i > config.context_size) i - config.context_size else 0;
                const end_idx = @min(ops.len, i + config.context_size + 1);
                for (j of start_idx..end_idx) {
                    visible[j] = true;
                }
            }
        }

        let in_group = false;
        let groups_written: usize = 0;
        for (i of 0..ops.len) {
            if (!visible[i]) {
                in_group = false;
                continue;
            }
            if (!in_group) {
                if (groups_written > 0) {
                    try out.appendSlice(alloc, "@ ");
                    try appendStyled(alloc, &out, dim_style, "~~~", config.colored);
                    try out.append(alloc, '\n');
                }
                in_group = true;
                groups_written += 1;
            }

            const op = ops[i];
            const raw_line = switch (op.tag) {
                DIFF_DELETE => if (op.old_idx < left_lines.len) left_lines[op.old_idx] else "",
                DIFF_INSERT => if (op.new_idx < right_lines.len) right_lines[op.new_idx] else "",
                else => if (op.old_idx < left_lines.len) left_lines[op.old_idx] else "",
            };
            const marker = switch (op.tag) {
                DIFF_DELETE => "-",
                DIFF_INSERT => "+",
                else => " ",
            };
            const m_style = switch (op.tag) {
                DIFF_DELETE => red_marker_style,
                DIFF_INSERT => green_marker_style,
                else => eq_marker_style,
            };
            const l_style = switch (op.tag) {
                DIFF_DELETE => red_style,
                DIFF_INSERT => green_style,
                else => dim_style,
            };

            try appendStyled(alloc, &out, m_style, marker, config.colored);
            if (show_newlines) {
                const vis = try renderVisibleNewlines(alloc, raw_line);
                defer alloc.free(vis);
                try appendStyled(alloc, &out, l_style, vis, config.colored);
            } else {
                try appendStyled(alloc, &out, l_style, raw_line, config.colored);
            }
            if (raw_line.len == 0 || raw_line[raw_line.len - 1] != '\n') {
                try out.append(alloc, '\n');
            }
        }

        return try out.toOwnedSlice(alloc);
    }

    /// Formats the complete assertion failure report including aligned labels,
    /// truncated debug strings, and the colorized diff.
    pub fn formatFailureMessage(
        alloc: std.mem.Allocator,
        hint: []const u8,
        config: DiffConfig,
    ): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        const left_t = truncateStr(_.left_short, config.max_string_length);
        const right_t = truncateStr(_.right_short, config.max_string_length);
        const pad = _.labelPadding();

        try out.appendSlice(alloc, "assertion failed: `(");
        try out.appendSlice(alloc, _.left_label);
        try out.appendSlice(alloc, " == ");
        try out.appendSlice(alloc, _.right_label);
        try out.appendSlice(alloc, ")`");
        if (hint.len > 0) {
            try out.appendSlice(alloc, ": ");
            try out.appendSlice(alloc, hint);
        }

        // Left summary line
        try out.appendSlice(alloc, "\n ");
        const left_pad = pad - countUtf8Chars(_.left_label);
        for (_i of 0..left_pad) {
            * = _i;
            try out.append(alloc, ' ');
        }
        try out.appendSlice(alloc, _.left_label);
        try out.appendSlice(alloc, ": `\"");
        try out.appendSlice(alloc, left_t.slice);
        if (left_t.truncated) try out.appendSlice(alloc, "...");
        try out.appendSlice(alloc, "\"`");
        if (left_t.truncated) try out.appendSlice(alloc, " (truncated)");

        // Right summary line
        try out.appendSlice(alloc, "\n ");
        const right_pad = pad - countUtf8Chars(_.right_label);
        for (_i of 0..right_pad) {
            * = _i;
            try out.append(alloc, ' ');
        }
        try out.appendSlice(alloc, _.right_label);
        try out.appendSlice(alloc, ": `\"");
        try out.appendSlice(alloc, right_t.slice);
        if (right_t.truncated) try out.appendSlice(alloc, "...");
        try out.appendSlice(alloc, "\"`");
        if (right_t.truncated) try out.appendSlice(alloc, " (truncated)");

        try out.appendSlice(alloc, "\n\n");
        const diff_body = try _.formatDiff(alloc, config);
        defer alloc.free(diff_body);
        try out.appendSlice(alloc, diff_body);

        return try out.toOwnedSlice(alloc);
    }
}

/// Checks equality of two values; returns `null` if equal, or a formatted diff failure message if unequal.
pub fn checkEqLabeled(
    comptime T: type,
    alloc: std.mem.Allocator,
    left_label: []const u8,
    left_val: T,
    right_label: []const u8,
    right_val: T,
    hint: []const u8,
    config: DiffConfig,
): !([]u8)? {
    if (std.meta.eql(left_val, right_val)) {
        return null;
    }
    const left_short = try printObject(T, alloc, left_val, .Default);
    defer if (s := left_short) { alloc.free(s); }
    const right_short = try printObject(T, alloc, right_val, .Default);
    defer if (s := right_short) { alloc.free(s); }
    const left_exp = try printObject(T, alloc, left_val, .Expanded);
    defer if (s := left_exp) { alloc.free(s); }
    const right_exp = try printObject(T, alloc, right_val, .Expanded);
    defer if (s := right_exp) { alloc.free(s); }

    const diff = SimpleDiff.fromFormatted(
        left_short,
        right_short,
        left_exp,
        right_exp,
        left_label,
        right_label,
    );
    const msg = try diff.formatFailureMessage(alloc, hint, config);
    return msg;
}

/// Checks equality of two values using default `"left"` and `"right"` labels.
pub fn checkEq(
    comptime T: type,
    alloc: std.mem.Allocator,
    left_val: T,
    right_val: T,
    config: DiffConfig,
): !([]u8)? {
    return checkEqLabeled(T, alloc, "left", left_val, "right", right_val, "", config);
}

/// Checks equality of two strings; returns `null` if equal, or a formatted diff failure message if unequal.
pub fn checkStrEq(
    alloc: std.mem.Allocator,
    left_label: []const u8,
    left_str: []const u8,
    right_label: []const u8,
    right_str: []const u8,
    hint: []const u8,
    config: DiffConfig,
): !([]u8)? {
    if (std.mem.eql(u8, left_str, right_str)) {
        return null;
    }
    const diff = SimpleDiff.fromStr(left_str, right_str, left_label, right_label);
    const msg = try diff.formatFailureMessage(alloc, hint, config);
    return msg;
}

/// Checks equality of two values using `serde_impl.formatSerdeDebug` for both compact and expanded diffs.
pub fn checkSerdeEq(
    comptime T: type,
    alloc: std.mem.Allocator,
    left_label: []const u8,
    left_val: T,
    right_label: []const u8,
    right_val: T,
    hint: []const u8,
    config: DiffConfig,
): !([]u8)? {
    if (std.meta.eql(left_val, right_val)) {
        return null;
    }
    const left_short = try formatSerdeDebug(T, alloc, left_val, false);
    defer alloc.free(left_short);
    const right_short = try formatSerdeDebug(T, alloc, right_val, false);
    defer alloc.free(right_short);
    const left_exp = try formatSerdeDebug(T, alloc, left_val, true);
    defer alloc.free(left_exp);
    const right_exp = try formatSerdeDebug(T, alloc, right_val, true);
    defer alloc.free(right_exp);

    const diff = SimpleDiff.fromFormatted(
        left_short,
        right_short,
        left_exp,
        right_exp,
        left_label,
        right_label,
    );
    const msg = try diff.formatFailureMessage(alloc, hint, config);
    return msg;
}
