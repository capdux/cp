// packages/gix-config/src/format.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/format.rs` and `src/parse/format.rs`.

const std = @import("std");
import { EventKind, EventRef, ParseError } from "./parse_event.cp";
import { Events } from "./parse_bytes.cp";

/// Kind of indentation for `format::Indent`.
pub enum IndentKind: u8 {
    Tabs = 0,
    Spaces = 1,
}

/// How lines beneath a section header are indented.
pub struct Indent {
    pub kind: IndentKind = IndentKind.Tabs,
    pub count: usize = 1,

    pub static fn tabs(n: usize): Indent {
        return Indent { kind: IndentKind.Tabs, count: n };
    }

    pub static fn spaces(n: usize): Indent {
        return Indent { kind: IndentKind.Spaces, count: n };
    }

    pub fn appendTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): bool {
        const ch: u8 = if (_.kind == IndentKind.Tabs) '\t' else ' ';
        for (i of 0.._.count) {
            * = i;
            out.append(alloc, ch) catch return false;
        }
        return true;
    }

    pub fn eql(other: Indent): bool {
        return _.kind == other.kind && _.count == other.count;
    }
}

/// Which newline sequence to write between lines.
pub enum Newline: u8 {
    /// Use the first newline sequence found in the input, falling back to `\n`.
    Detect = 0,
    /// Always use Unix newline (`\n`).
    Lf = 1,
    /// Always use Windows newline (`\r\n`).
    CrLf = 2,
}

/// Options controlling `formatNormalize()`.
pub struct FormatOptions {
    /// How to indent root-level comments. If `null`, existing indentation is preserved.
    /// Defaults to `Indent.spaces(0)`.
    pub root_comment_indent: Indent? = Indent.spaces(0),
    /// How to indent key/value and standalone comment lines beneath a section header.
    /// Defaults to one tab (`Indent.tabs(1)`), matching Git's writer.
    pub key_value_indent: Indent = Indent.tabs(1),
    /// If `true`, emit ` = `; if `false`, emit `=`. Defaults to `true`.
    pub spaces_around_separator: bool = true,
    /// Newline sequence to emit between lines. Defaults to `Newline.Detect`.
    pub newline: Newline = Newline.Detect,
    /// If `true`, ensure a non-empty file ends with exactly one newline. Defaults to `true`.
    pub ensure_trailing_newline: bool = true,
    /// If set, cap the run of blank lines before the first content.
    pub max_leading_blank_lines: usize? = null,
    /// If set, cap runs of consecutive blank lines after the first content.
    pub max_consecutive_blank_lines: usize? = null,

    pub static fn defaultOptions(): FormatOptions {
        return FormatOptions {};
    }
}

/// Result wrapper for `formatNormalize()`.
pub struct FormatResult {
    pub bytes: ([]u8)? = null,
    pub err: ParseError = ParseError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (b := _.bytes) {
            unsafe { alloc.free(b); }
        }
        _.bytes = null;
        _.err.deinit(alloc);
    }
}

/// Return true if `slice` contains byte `b`.
fn containsByte(slice: []const u8, b: u8): bool {
    for (i of 0..slice.len) {
        if (slice[i] == b) return true;
    }
    return false;
}

/// Strip a trailing `\r` if present.
fn stripTrailingCr(slice: []const u8): []const u8 {
    if (slice.len > 0 && slice[slice.len - 1] == '\r') {
        return slice[0 .. slice.len - 1];
    }
    return slice;
}

/// Return the style of the first newline in `events`, falling back to LF if none is present.
pub fn detectNewline(events: []const EventRef): []const u8 {
    let i: usize = 0;
    while (i < events.len) : (i += 1) {
        const ev = events[i];
        if (ev.kind == EventKind.Newline) {
            const cr_attached_to_comment = (i > 0) &&
                events[i - 1].kind == EventKind.Comment &&
                events[i - 1].bytes.len > 0 &&
                events[i - 1].bytes[events[i - 1].bytes.len - 1] == '\r';
            if (containsByte(ev.bytes, '\r') || cr_attached_to_comment) {
                return "\r\n";
            }
            return "\n";
        }
    }
    return "\n";
}

/// Normalize a slice of `EventRef` according to `options`.
pub fn normalizeEvents(
    alloc: std.mem.Allocator,
    events: []const EventRef,
    options: FormatOptions,
): ([]u8)? {
    const newline: []const u8 = switch (options.newline) {
        .Detect => detectNewline(events),
        .Lf => "\n",
        .CrLf => "\r\n",
    };

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    out.ensureTotalCapacity(alloc, events.len * 8) catch return null;

    let in_section = false;
    let line_has_content = false;
    let has_seen_content = false;
    let consecutive_blank_lines: usize = 0;

    let i: usize = 0;
    while (i < events.len) : (i += 1) {
        const ev = events[i];
        switch (ev.kind) {
            .Whitespace => {
                const next_is_comment = (i + 1 < events.len) && events[i + 1].kind == EventKind.Comment;
                const precedes_root_comment = !in_section && !line_has_content && next_is_comment;
                if (precedes_root_comment && options.root_comment_indent == null) {
                    if (!ev.writeTo(alloc, &out)) return null;
                }
            },
            .SectionHeader => {
                if (!ev.writeTo(alloc, &out)) return null;
                in_section = true;
                line_has_content = true;
                consecutive_blank_lines = 0;
            },
            .SectionValueName => {
                if (in_section && !line_has_content) {
                    if (!options.key_value_indent.appendTo(alloc, &out)) return null;
                }
                if (!ev.writeTo(alloc, &out)) return null;
                line_has_content = true;
                consecutive_blank_lines = 0;
            },
            .KeyValueSeparator => {
                if (options.spaces_around_separator) {
                    out.appendSlice(alloc, " = ") catch return null;
                } else {
                    out.append(alloc, '=') catch return null;
                }
                line_has_content = true;
                consecutive_blank_lines = 0;
            },
            .Value, .ValueNotDone, .ValueDone => {
                if (!ev.writeTo(alloc, &out)) return null;
                line_has_content = true;
                consecutive_blank_lines = 0;
            },
            .Comment => {
                if (line_has_content) {
                    out.append(alloc, ' ') catch return null;
                } else if (in_section) {
                    if (!options.key_value_indent.appendTo(alloc, &out)) return null;
                } else if (root_indent := options.root_comment_indent) {
                    if (!root_indent.appendTo(alloc, &out)) return null;
                }
                out.append(alloc, ev.comment_tag) catch return null;
                const newline_follows = (i + 1 < events.len) && events[i + 1].kind == EventKind.Newline;
                const text = if (newline_follows) stripTrailingCr(ev.bytes) else ev.bytes;
                out.appendSlice(alloc, text) catch return null;
                line_has_content = true;
                consecutive_blank_lines = 0;
            },
            .Newline => {
                let nl_count: usize = 0;
                for (k of 0..ev.bytes.len) {
                    if (ev.bytes[k] == '\n') nl_count += 1;
                }
                for (n of 0..nl_count) {
                    * = n;
                    const is_blank_line = !line_has_content;
                    const max_blank = if (has_seen_content) options.max_consecutive_blank_lines else options.max_leading_blank_lines;
                    let should_emit = true;
                    if (mb := max_blank) {
                        should_emit = !is_blank_line || consecutive_blank_lines < mb;
                    }
                    if (should_emit) {
                        out.appendSlice(alloc, newline) catch return null;
                    }
                    if (is_blank_line) {
                        consecutive_blank_lines += 1;
                    } else {
                        has_seen_content = true;
                        consecutive_blank_lines = 0;
                    }
                    line_has_content = false;
                }
            },
        }
    }

    if (options.ensure_trailing_newline && out.items.len > 0) {
        while (out.items.len > 0) {
            const last = out.items[out.items.len - 1];
            if (last == '\n' || last == '\r') {
                out.items.len -= 1;
            } else {
                break;
            }
        }
        out.appendSlice(alloc, newline) catch return null;
    }

    return out.toOwnedSlice(alloc) catch null;
}

/// Parse `input` as a single git-config file and return it with whitespace normalized per `options`.
///
/// Includes are never resolved. Values, comments, and section headers are preserved byte-for-byte;
/// only insignificant whitespace, newlines, and the `=` separator are rewritten.
pub fn formatNormalize(
    alloc: std.mem.Allocator,
    input: []const u8,
    options: FormatOptions,
): FormatResult {
    let parsed_res = Events.fromBytes(alloc, input, null);
    if (!parsed_res.isOk()) {
        return FormatResult { err: parsed_res.err };
    }
    defer parsed_res.value.deinit(alloc);

    let all_events = parsed_res.value.collectAllEvents(alloc) ?? return FormatResult {
        err: ParseError.outOfMemory(),
    };
    defer all_events.deinit(alloc);

    const out = normalizeEvents(alloc, all_events.items, options) ?? return FormatResult {
        err: ParseError.outOfMemory(),
    };
    return FormatResult { bytes: out };
}

/// Legacy `parse::format::Indentation` style (Tab / Spaces(n) / None).
pub enum ParseIndentationKind: u8 {
    Tab = 0,
    Spaces = 1,
    None = 2,
}

pub struct ParseIndentation {
    pub kind: ParseIndentationKind = ParseIndentationKind.Spaces,
    pub spaces: usize = 2,

    pub static fn tab(): ParseIndentation {
        return ParseIndentation { kind: ParseIndentationKind.Tab, spaces: 0 };
    }

    pub static fn spacesCount(n: usize): ParseIndentation {
        return ParseIndentation { kind: ParseIndentationKind.Spaces, spaces: n };
    }

    pub static fn none(): ParseIndentation {
        return ParseIndentation { kind: ParseIndentationKind.None, spaces: 0 };
    }

    pub fn toIndent(): Indent {
        return switch (_.kind) {
            .Tab => Indent.tabs(1),
            .Spaces => Indent.spaces(_.spaces),
            .None => Indent.spaces(0),
        };
    }
}

/// Options matching `parse::format::Options` (defaults to 2-space indentation).
pub struct ParseFormatOptions {
    pub indentation: ParseIndentation = ParseIndentation.spacesCount(2),
    pub spaces_around_separator: bool = true,
    pub newline: Newline = Newline.Detect,
    pub ensure_trailing_newline: bool = true,
    pub max_consecutive_blank_lines: usize? = null,

    pub static fn defaultOptions(): ParseFormatOptions {
        return ParseFormatOptions {};
    }

    pub fn toFormatOptions(): FormatOptions {
        return FormatOptions {
            root_comment_indent: Indent.spaces(0),
            key_value_indent: _.indentation.toIndent(),
            spaces_around_separator: _.spaces_around_separator,
            newline: _.newline,
            ensure_trailing_newline: _.ensure_trailing_newline,
            max_leading_blank_lines: _.max_consecutive_blank_lines,
            max_consecutive_blank_lines: _.max_consecutive_blank_lines,
        };
    }
}

/// Convenience wrapper matching `gix_config::parse::format::normalize()`.
pub fn parseFormatNormalize(
    alloc: std.mem.Allocator,
    input: []const u8,
    options: ParseFormatOptions,
): FormatResult {
    return formatNormalize(alloc, input, options.toFormatOptions());
}
