// Core graphics types, DecorStyle, ElementStyle, UnderlineParts, TitleStyle,
// LineAnnotation, OUTPUT_REPLACEMENTS, UTF-8 & display-width utilities.

const std = @import("std");
import { SgrStyle } from "cap:ansi";
import { charWidth as uwCharWidth } from "unicode-width";
import { Stylesheet } from "./stylesheet.cp";
import { Level, LevelInner } from "./level.cp";
import { AnnotationKind } from "./snippet.cp";

/// Replacement string used when line numbers are anonymized.
pub const ANONYMIZED_LINE_NUM: []const u8 = "LL";

/// Style category for cells inside `StyledBuffer`.
pub enum ElementStyle {
    MainHeaderMsg,
    HeaderMsg,
    LineAndColumn,
    LineNumber,
    Quotation,
    UnderlinePrimary,
    UnderlineSecondary,
    LabelPrimary,
    LabelSecondary,
    NoStyle,
    LevelError,
    LevelWarning,
    LevelInfo,
    LevelNote,
    LevelHelp,
    Addition,
    Removal,

    /// Construct an `ElementStyle` for a specific `LevelInner`.
    pub static fn fromLevel(lvl: LevelInner): ElementStyle {
        switch (lvl) {
            .Error => return ElementStyle.LevelError,
            .Warning => return ElementStyle.LevelWarning,
            .Info => return ElementStyle.LevelInfo,
            .Note => return ElementStyle.LevelNote,
            .Help => return ElementStyle.LevelHelp,
        }
    }

    /// Resolve this element style to a concrete `SgrStyle` given `level` and `stylesheet`.
    pub fn colorSpec(level: Level, stylesheet: Stylesheet): SgrStyle {
        switch (_) {
            .Addition => return stylesheet.addition,
            .Removal => return stylesheet.removal,
            .LineAndColumn => return stylesheet.none,
            .LineNumber => return stylesheet.line_num,
            .Quotation => return stylesheet.none,
            .MainHeaderMsg => return stylesheet.emphasis,
            .UnderlinePrimary, .LabelPrimary => return level.style(stylesheet),
            .UnderlineSecondary, .LabelSecondary => return stylesheet.context,
            .HeaderMsg, .NoStyle => return stylesheet.none,
            .LevelError => return stylesheet.err_style,
            .LevelWarning => return stylesheet.warning,
            .LevelInfo => return stylesheet.info,
            .LevelNote => return stylesheet.note,
            .LevelHelp => return stylesheet.help,
        }
    }

    /// Structural equality check between two `ElementStyle` values.
    pub fn equals(other: ElementStyle): bool {
        return _ == other;
    }

    /// Returns `true` if this style is `NoStyle` or `Quotation`.
    pub fn isOverwritable(): bool {
        return _ == ElementStyle.NoStyle || _ == ElementStyle.Quotation;
    }
}

/// Box-drawing / underline glyph set for either ASCII or Unicode decor.
pub struct UnderlineParts {
    pub style: ElementStyle,
    pub underline: u21,
    pub label_start: u21,
    pub vertical_text_line: u21,
    pub multiline_vertical: u21,
    pub multiline_horizontal: u21,
    pub multiline_whole_line: u21,
    pub multiline_start_down: u21,
    pub bottom_right: u21,
    pub top_left: u21,
    pub top_right_flat: u21,
    pub bottom_left: u21,
    pub multiline_end_up: u21,
    pub multiline_end_same_line: u21,
    pub multiline_bottom_right_with_text: u21,
}

/// The character set used for rendering diagnostic gutters, arrows, and underlines.
pub enum DecorStyle {
    Ascii,
    Unicode,

    /// Vertical column separator between gutter and source text.
    pub fn colSeparator(): u21 {
        switch (_) {
            .Ascii => return '|',
            .Unicode => return 0x2502, // '│'
        }
    }

    /// Separator prefix before a `note:` / `help:` message line.
    pub fn noteSeparator(is_cont: bool): []const u8 {
        switch (_) {
            .Ascii => return "= ",
            .Unicode => {
                if (is_cont) return "├ ";
                return "╰ ";
            },
        }
    }

    /// Separator between consecutive suggestions targeting the same file.
    pub fn multiSuggestionSeparator(): []const u8 {
        switch (_) {
            .Ascii => return "|",
            .Unicode => return "├╴",
        }
    }

    /// Arrow/connector prefix before the primary file origin line.
    pub fn fileStart(is_first: bool, alone: bool): []const u8 {
        switch (_) {
            .Ascii => return "--> ",
            .Unicode => {
                if (is_first && alone) return " ─▸ ";
                if (is_first) return " ╭▸ ";
                return " ├▸ ";
            },
        }
    }

    /// Indicator prefix before a secondary file origin line.
    pub fn secondaryFileStart(): []const u8 {
        switch (_) {
            .Ascii => return "::: ",
            .Unicode => return " ⸬  ",
        }
    }

    /// Character indicating a modified line or replacement underline.
    pub fn diffChar(): u21 {
        switch (_) {
            .Ascii => return '~',
            .Unicode => return 0x00B1, // '±'
        }
    }

    /// Ellipsis marker used when truncating long lines or eliding spans.
    pub fn marginStr(): []const u8 {
        switch (_) {
            .Ascii => return "...",
            .Unicode => return "…",
        }
    }

    /// Return the full `UnderlineParts` glyph table for primary or secondary annotations.
    pub fn underline(is_primary: bool): UnderlineParts {
        switch (_) {
            .Ascii => {
                if (is_primary) {
                    return UnderlineParts {
                        style: ElementStyle.UnderlinePrimary,
                        underline: '^',
                        label_start: '^',
                        vertical_text_line: '|',
                        multiline_vertical: '|',
                        multiline_horizontal: '_',
                        multiline_whole_line: '/',
                        multiline_start_down: '^',
                        bottom_right: '|',
                        top_left: ' ',
                        top_right_flat: '^',
                        bottom_left: '|',
                        multiline_end_up: '^',
                        multiline_end_same_line: '^',
                        multiline_bottom_right_with_text: '|',
                    };
                }
                return UnderlineParts {
                    style: ElementStyle.UnderlineSecondary,
                    underline: '-',
                    label_start: '-',
                    vertical_text_line: '|',
                    multiline_vertical: '|',
                    multiline_horizontal: '_',
                    multiline_whole_line: '/',
                    multiline_start_down: '-',
                    bottom_right: '|',
                    top_left: ' ',
                    top_right_flat: '-',
                    bottom_left: '|',
                    multiline_end_up: '-',
                    multiline_end_same_line: '-',
                    multiline_bottom_right_with_text: '|',
                };
            },
            .Unicode => {
                if (is_primary) {
                    return UnderlineParts {
                        style: ElementStyle.UnderlinePrimary,
                        underline: 0x2501, // '━'
                        label_start: 0x252F, // '┯'
                        vertical_text_line: 0x2502, // '│'
                        multiline_vertical: 0x2503, // '┃'
                        multiline_horizontal: 0x2501, // '━'
                        multiline_whole_line: 0x250F, // '┏'
                        multiline_start_down: 0x257F, // '╿'
                        bottom_right: 0x2519, // '┙'
                        top_left: 0x250F, // '┏'
                        top_right_flat: 0x251B, // '┛'
                        bottom_left: 0x2517, // '┗'
                        multiline_end_up: 0x257F, // '╿'
                        multiline_end_same_line: 0x251B, // '┛'
                        multiline_bottom_right_with_text: 0x2525, // '┥'
                    };
                }
                return UnderlineParts {
                    style: ElementStyle.UnderlineSecondary,
                    underline: 0x2500, // '─'
                    label_start: 0x252C, // '┬'
                    vertical_text_line: 0x2502, // '│'
                    multiline_vertical: 0x2502, // '│'
                    multiline_horizontal: 0x2500, // '─'
                    multiline_whole_line: 0x250C, // '┌'
                    multiline_start_down: 0x2502, // '│'
                    bottom_right: 0x2518, // '┘'
                    top_left: 0x250C, // '┌'
                    top_right_flat: 0x2518, // '┘'
                    bottom_left: 0x2514, // '└'
                    multiline_end_up: 0x2502, // '│'
                    multiline_end_same_line: 0x2518, // '┘'
                    multiline_bottom_right_with_text: 0x2524, // '┤'
                };
            },
        }
    }
}

/// Rendering style mode for titles and messages.
pub enum TitleStyle {
    Primary,
    Secondary,
    Message,
}

/// A source code location used for error reporting.
pub struct Loc {
    /// The 1-based line number.
    pub line: usize,
    /// The 0-based character column offset.
    pub char_col: usize,
    /// The 0-based display column offset (accounting for tabs and wide chars).
    pub display: usize,
    /// The 0-based byte offset within the full source.
    pub byte: usize,

    pub static fn zero(): Loc {
        return Loc {
            line: 0,
            char_col: 0,
            display: 0,
            byte: 0,
        };
    }

    pub fn equals(other: Loc): bool {
        return _.line == other.line &&
            _.char_col == other.char_col &&
            _.display == other.display &&
            _.byte == other.byte;
    }
}

/// Classification of a `LineAnnotation` within a rendered line.
pub union(enum) LineAnnotationType {
    /// Annotation under a single line of code.
    Singleline,
    /// First character of a multiline span at the given nesting depth.
    MultilineStart: usize,
    /// Last character of a multiline span at the given nesting depth.
    MultilineEnd: usize,
    /// Vertical continuation line placeholder at the given nesting depth.
    MultilineLine: usize,

    pub fn isSingleline(): bool {
        switch (_) {
            .Singleline => return true,
            else => return false,
        }
    }

    pub fn isMultilineLine(): bool {
        switch (_) {
            .MultilineLine => return true,
            else => return false,
        }
    }

    pub fn isMultilineStart(): bool {
        switch (_) {
            .MultilineStart => return true,
            else => return false,
        }
    }

    pub fn isMultilineEnd(): bool {
        switch (_) {
            .MultilineEnd => return true,
            else => return false,
        }
    }

    pub fn depth(): usize? {
        switch (_) {
            .Singleline => return null,
            .MultilineStart => |d| return d,
            .MultilineEnd => |d| return d,
            .MultilineLine => |d| return d,
        }
    }
}

/// An annotation bound to a single rendered line of code.
pub struct LineAnnotation {
    pub start: Loc,
    pub end: Loc,
    pub kind: AnnotationKind,
    pub label: ([]const u8)?,
    pub annotation_type: LineAnnotationType,
    pub highlight_source: bool,

    pub fn isPrimary(): bool {
        return _.kind == AnnotationKind.Primary;
    }

    /// Whether this annotation is a vertical continuation line placeholder.
    pub fn isLine(): bool {
        return _.annotation_type.isMultilineLine();
    }

    /// Display length of this annotation (absolute difference of start/end display columns).
    pub fn len(): usize {
        if (_.end.display >= _.start.display) {
            return _.end.display - _.start.display;
        }
        return _.start.display - _.end.display;
    }

    /// Returns `true` if this annotation has a non-empty label.
    pub fn hasLabel(): bool {
        if (lbl := _.label) {
            return lbl.len > 0;
        }
        return false;
    }

    /// Multiline start/end annotations always reserve vertical space.
    pub fn takesSpace(): bool {
        return _.annotation_type.isMultilineStart() || _.annotation_type.isMultilineEnd();
    }
}

/// Entry in `OUTPUT_REPLACEMENTS` mapping a control/bidi codepoint to its visible replacement.
pub struct OutputReplacement {
    pub codepoint: u21,
    pub replacement: []const u8,
}

/// Sorted table of control and directional characters replaced for consistent terminal alignment.
/// Kept strictly sorted by `codepoint` for O(log N) binary search.
pub const OUTPUT_REPLACEMENTS: [42]OutputReplacement = [
    OutputReplacement { codepoint: 0x0000, replacement: "␀" },
    OutputReplacement { codepoint: 0x0001, replacement: "␁" },
    OutputReplacement { codepoint: 0x0002, replacement: "␂" },
    OutputReplacement { codepoint: 0x0003, replacement: "␃" },
    OutputReplacement { codepoint: 0x0004, replacement: "␄" },
    OutputReplacement { codepoint: 0x0005, replacement: "␅" },
    OutputReplacement { codepoint: 0x0006, replacement: "␆" },
    OutputReplacement { codepoint: 0x0007, replacement: "␇" },
    OutputReplacement { codepoint: 0x0008, replacement: "␈" },
    OutputReplacement { codepoint: 0x0009, replacement: "    " },
    OutputReplacement { codepoint: 0x000B, replacement: "␋" },
    OutputReplacement { codepoint: 0x000C, replacement: "␌" },
    OutputReplacement { codepoint: 0x000D, replacement: "␍" },
    OutputReplacement { codepoint: 0x000E, replacement: "␎" },
    OutputReplacement { codepoint: 0x000F, replacement: "␏" },
    OutputReplacement { codepoint: 0x0010, replacement: "␐" },
    OutputReplacement { codepoint: 0x0011, replacement: "␑" },
    OutputReplacement { codepoint: 0x0012, replacement: "␒" },
    OutputReplacement { codepoint: 0x0013, replacement: "␓" },
    OutputReplacement { codepoint: 0x0014, replacement: "␔" },
    OutputReplacement { codepoint: 0x0015, replacement: "␕" },
    OutputReplacement { codepoint: 0x0016, replacement: "␖" },
    OutputReplacement { codepoint: 0x0017, replacement: "␗" },
    OutputReplacement { codepoint: 0x0018, replacement: "␘" },
    OutputReplacement { codepoint: 0x0019, replacement: "␙" },
    OutputReplacement { codepoint: 0x001A, replacement: "␚" },
    OutputReplacement { codepoint: 0x001B, replacement: "␛" },
    OutputReplacement { codepoint: 0x001C, replacement: "␜" },
    OutputReplacement { codepoint: 0x001D, replacement: "␝" },
    OutputReplacement { codepoint: 0x001E, replacement: "␞" },
    OutputReplacement { codepoint: 0x001F, replacement: "␟" },
    OutputReplacement { codepoint: 0x007F, replacement: "␡" },
    OutputReplacement { codepoint: 0x200D, replacement: "" },
    OutputReplacement { codepoint: 0x202A, replacement: "\xEF\xBF\xBD" },
    OutputReplacement { codepoint: 0x202B, replacement: "\xEF\xBF\xBD" },
    OutputReplacement { codepoint: 0x202C, replacement: "\xEF\xBF\xBD" },
    OutputReplacement { codepoint: 0x202D, replacement: "\xEF\xBF\xBD" },
    OutputReplacement { codepoint: 0x202E, replacement: "\xEF\xBF\xBD" },
    OutputReplacement { codepoint: 0x2066, replacement: "\xEF\xBF\xBD" },
    OutputReplacement { codepoint: 0x2067, replacement: "\xEF\xBF\xBD" },
    OutputReplacement { codepoint: 0x2068, replacement: "\xEF\xBF\xBD" },
    OutputReplacement { codepoint: 0x2069, replacement: "\xEF\xBF\xBD" },
];

/// Binary search `OUTPUT_REPLACEMENTS` for `cp`. Returns replacement slice or `null`.
pub fn lookupOutputReplacement(cp: u21): ([]const u8)? {
    let lo: usize = 0;
    let hi: usize = OUTPUT_REPLACEMENTS.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const entry = OUTPUT_REPLACEMENTS[mid];
        if (entry.codepoint == cp) {
            return entry.replacement;
        }
        if (entry.codepoint < cp) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return null;
}

/// Decoded UTF-8 codepoint and its byte length.
pub struct DecodedChar {
    pub cp: u21,
    pub len: usize,
}

/// Decode one UTF-8 codepoint starting at `s[pos]`.
/// On invalid UTF-8, yields U+FFFD and advances by 1 byte.
pub fn decodeUtf8At(s: []const u8, pos: usize): DecodedChar {
    const b0 = s[pos];
    if (b0 < 0x80) {
        return DecodedChar { cp: b0 as u21, len: 1 };
    }
    if ((b0 & 0xE0) == 0xC0 && pos + 1 < s.len && (s[pos + 1] & 0xC0) == 0x80) {
        const cp = (((b0 & 0x1F) as u21) << 6) | ((s[pos + 1] & 0x3F) as u21);
        return DecodedChar { cp: cp, len: 2 };
    }
    if ((b0 & 0xF0) == 0xE0 && pos + 2 < s.len &&
        (s[pos + 1] & 0xC0) == 0x80 && (s[pos + 2] & 0xC0) == 0x80)
    {
        const cp = (((b0 & 0x0F) as u21) << 12) |
            (((s[pos + 1] & 0x3F) as u21) << 6) |
            ((s[pos + 2] & 0x3F) as u21);
        return DecodedChar { cp: cp, len: 3 };
    }
    if ((b0 & 0xF8) == 0xF0 && pos + 3 < s.len &&
        (s[pos + 1] & 0xC0) == 0x80 && (s[pos + 2] & 0xC0) == 0x80 && (s[pos + 3] & 0xC0) == 0x80)
    {
        const cp = (((b0 & 0x07) as u21) << 18) |
            (((s[pos + 1] & 0x3F) as u21) << 12) |
            (((s[pos + 2] & 0x3F) as u21) << 6) |
            ((s[pos + 3] & 0x3F) as u21);
        return DecodedChar { cp: cp, len: 4 };
    }
    return DecodedChar { cp: 0xFFFD, len: 1 };
}

/// Append UTF-8 encoding of codepoint `cp` to `out`.
pub fn appendUtf8Char(alloc: std.mem.Allocator, out: *std.ArrayList(u8), cp: u21): void! {
    let buf: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(cp, &buf) catch 0;
    if (n > 0) {
        try out.appendSlice(alloc, buf[0..n]);
    }
}

/// Count Unicode scalar values (characters) in UTF-8 slice `s`.
pub fn charCount(s: []const u8): usize {
    let count: usize = 0;
    let pos: usize = 0;
    while (pos < s.len) {
        const d = decodeUtf8At(s, pos);
        count += 1;
        pos += d.len;
    }
    return count;
}

/// Return the byte offset of the `n`-th Unicode scalar value in `s`, or `null` if out of range.
pub fn nthCharByteIndex(s: []const u8, n: usize): usize? {
    let count: usize = 0;
    let pos: usize = 0;
    while (pos < s.len) {
        if (count == n) return pos;
        const d = decodeUtf8At(s, pos);
        count += 1;
        pos += d.len;
    }
    return null;
}

/// Returns `true` if `cp` is Unicode whitespace (matches Rust's `char::is_whitespace`).
pub fn isUnicodeWhitespace(cp: u21): bool {
    if (cp == ' ' || (cp >= 0x09 && cp <= 0x0D)) return true;
    if (cp == 0x0085 || cp == 0x00A0 || cp == 0x1680) return true;
    if (cp >= 0x2000 && cp <= 0x200A) return true;
    if (cp == 0x2028 || cp == 0x2029 || cp == 0x202F || cp == 0x205F || cp == 0x3000) return true;
    return false;
}

/// Returns `true` if every character in `s` is Unicode whitespace (or `s` is empty).
pub fn isAllWhitespace(s: []const u8): bool {
    let pos: usize = 0;
    while (pos < s.len) {
        const d = decodeUtf8At(s, pos);
        if (!isUnicodeWhitespace(d.cp)) return false;
        pos += d.len;
    }
    return true;
}

/// Trim leading Unicode whitespace from `s`.
pub fn trimStartWhitespace(s: []const u8): []const u8 {
    let pos: usize = 0;
    while (pos < s.len) {
        const d = decodeUtf8At(s, pos);
        if (!isUnicodeWhitespace(d.cp)) break;
        pos += d.len;
    }
    return s[pos..];
}

/// Trim leading and trailing Unicode whitespace from `s`.
pub fn trimWhitespace(s: []const u8): []const u8 {
    const start_trimmed = trimStartWhitespace(s);
    if (start_trimmed.len == 0) return start_trimmed;
    let last_non_ws_end: usize = 0;
    let pos: usize = 0;
    while (pos < start_trimmed.len) {
        const d = decodeUtf8At(start_trimmed, pos);
        pos += d.len;
        if (!isUnicodeWhitespace(d.cp)) {
            last_non_ws_end = pos;
        }
    }
    return start_trimmed[0..last_non_ws_end];
}

/// Trim trailing `\n` characters from `s`.
pub fn trimEndNewlines(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && s[end - 1] == '\n') {
        end -= 1;
    }
    return s[0..end];
}

/// Normalize control characters, tabs (`-> 4 spaces`), ZWJ, and bidi overrides in `s`.
/// Always returns a newly allocated `[]u8` owned by `alloc`.
pub fn normalizeWhitespace(alloc: std.mem.Allocator, s: []const u8): []u8! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, s.len);

    let pos: usize = 0;
    while (pos < s.len) {
        const d = decodeUtf8At(s, pos);
        if (rep := lookupOutputReplacement(d.cp)) {
            try out.appendSlice(alloc, rep);
        } else {
            try out.appendSlice(alloc, s[pos .. pos + d.len]);
        }
        pos += d.len;
    }
    return out.toOwnedSlice(alloc);
}

/// Display column width of a single Unicode codepoint, matching `annotate-snippets`
/// (tabs = 4, replaced control/bidi chars = 1, other chars via `unicode-width`).
pub fn charWidth(cp: u21): usize {
    if (cp == '\t') return 4;
    if ((cp <= 0x0008) ||
        (cp >= 0x000B && cp <= 0x001F) ||
        cp == 0x007F ||
        cp == 0x202A || cp == 0x202B || cp == 0x202C || cp == 0x202D || cp == 0x202E ||
        cp == 0x2066 || cp == 0x2067 || cp == 0x2068 || cp == 0x2069)
    {
        return 1;
    }
    return uwCharWidth(cp as u32);
}

/// Total display column width of UTF-8 string `s`.
pub fn strWidth(s: []const u8): usize {
    let total: usize = 0;
    let pos: usize = 0;
    while (pos < s.len) {
        const d = decodeUtf8At(s, pos);
        total += charWidth(d.cp);
        pos += d.len;
    }
    return total;
}

/// Check if two numeric intervals `[a_start, a_end)` and `[b_start, b_end)` overlap
/// (or closed intervals when `inclusive == true`).
pub fn numOverlap(
    a_start: usize,
    a_end: usize,
    b_start: usize,
    b_end: usize,
    inclusive: bool,
): bool {
    const extra: usize = if (inclusive) 1 else 0;
    const b_hi = b_end + extra;
    const a_hi = a_end + extra;
    return (a_start >= b_start && a_start < b_hi) ||
        (b_start >= a_start && b_start < a_hi);
}

/// Check whether two `LineAnnotation`s overlap horizontally with `padding` after `a1`.
pub fn overlaps(a1: LineAnnotation, a2: LineAnnotation, padding: usize): bool {
    return numOverlap(
        a1.start.display,
        a1.end.display + padding,
        a2.start.display,
        a2.end.display,
        false,
    );
}

/// Number of decimal digits required to format `num` (returns 0 for `null`).
pub fn numDecimalDigits(num_opt: usize?): usize {
    const num = num_opt orelse return 0;
    const max_digits: usize = 20;
    let lim: usize = 10;
    for (num_digits of 1..max_digits) {
        if (num < lim) return num_digits;
        lim = lim *% 10;
    }
    return max_digits;
}

/// Count extra display columns from tabs in the first `n` characters of `s`.
/// Each tab is displayed as 4 spaces, so the extra width per tab is 3.
pub fn extraWidthFromTabs(s: []const u8, n: usize): usize {
    let tabs: usize = 0;
    let count: usize = 0;
    let pos: usize = 0;
    while (pos < s.len && count < n) {
        const d = decodeUtf8At(s, pos);
        if (d.cp == '\t') tabs += 1;
        count += 1;
        pos += d.len;
    }
    return tabs * 3;
}

/// OSC 8 terminal hyperlink helper.
pub struct Hyperlink {
    pub url: ([]const u8)?,

    pub static fn none(): Hyperlink {
        return Hyperlink { url: null };
    }

    pub static fn withUrl(u: []const u8): Hyperlink {
        return Hyperlink { url: u };
    }

    pub fn appendOpen(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): void! {
        if (u := _.url) {
            try out.appendSlice(alloc, "\x1b]8;;");
            try out.appendSlice(alloc, u);
            try out.appendSlice(alloc, "\x1b\\");
        }
    }

    pub fn appendClose(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): void! {
        if (_.url != null) {
            try out.appendSlice(alloc, "\x1b]8;;\x1b\\");
        }
    }
}
