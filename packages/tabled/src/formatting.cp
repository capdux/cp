// Formatting settings: TrimStrategy, AlignmentStrategy, TabSize, Charset, UTF8, and Justification.
// Ported from `tabled/src/settings/formatting/{mod.rs, alignment_strategy.rs, charset.rs, justification.rs, trim_strategy.rs}`
// and `tabled/src/settings/format/{mod.rs, format_config.rs, format_content.rs, format_positioned.rs}`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    ANSIBuf,
    Entity,
    Position,
    SpannedConfig,
    VecRecords,
    replaceTab,
} from "../../papergrid/src/index.cp";
import { Color } from "./color.cp";
import { ColoredConfig } from "./grid_config.cp";
import { ResizableRecords } from "./grid_records.cp";
import { Object } from "./object.cp";
import { cleanCharset, toLowerAscii, toUpperAscii, copyStruct } from "./util.cp";

/// Controls how leading and trailing whitespace is trimmed inside cells during rendering.
/// Mirrors `tabled::settings::formatting::TrimStrategy`.
pub enum TrimStrategy {
    Horizontal,
    Vertical,
    Both,
    None,

    pub static fn horizontal(): TrimStrategy {
        return .Horizontal;
    }

    pub static fn vertical(): TrimStrategy {
        return .Vertical;
    }

    pub static fn both(): TrimStrategy {
        return .Both;
    }

    pub static fn none(): TrimStrategy {
        return .None;
    }

    /// Applies this trim strategy to `entity` in `SpannedConfig`.
    pub fn applyEntity(alloc: std.mem.Allocator, cfg: *SpannedConfig, entity: Entity): !void {
        switch (_) {
            .Horizontal => {
                try cfg.setTrimHorizontal(alloc, entity, true);
                try cfg.setTrimVertical(alloc, entity, false);
            },
            .Vertical => {
                try cfg.setTrimHorizontal(alloc, entity, false);
                try cfg.setTrimVertical(alloc, entity, true);
            },
            .Both => {
                try cfg.setTrimHorizontal(alloc, entity, true);
                try cfg.setTrimVertical(alloc, entity, true);
            },
            .None => {
                try cfg.setTrimHorizontal(alloc, entity, false);
                try cfg.setTrimVertical(alloc, entity, false);
            },
        }
    }

    /// Applies this trim strategy globally.
    pub fn applyGlobal(alloc: std.mem.Allocator, cfg: *SpannedConfig): !void {
        try _.applyEntity(alloc, cfg, Entity.global());
    }
}

/// Controls whether horizontal alignment is applied per-cell (preserving relative line indentation)
/// or per-line (aligning every individual line independently).
/// Mirrors `tabled::settings::formatting::AlignmentStrategy`.
pub enum AlignmentStrategy {
    PerCell,
    PerLine,

    pub static fn perCell(): AlignmentStrategy {
        return .PerCell;
    }

    pub static fn perLine(): AlignmentStrategy {
        return .PerLine;
    }

    pub fn isPerLine(): bool {
        return _ == .PerLine;
    }

    /// Applies this alignment strategy to `entity` in `SpannedConfig`.
    pub fn applyEntity(alloc: std.mem.Allocator, cfg: *SpannedConfig, entity: Entity): !void {
        try cfg.setLineAlignment(alloc, entity, _ == .PerLine);
    }

    /// Applies this alignment strategy globally.
    pub fn applyGlobal(alloc: std.mem.Allocator, cfg: *SpannedConfig): !void {
        try _.applyEntity(alloc, cfg, Entity.global());
    }
}

/// Replaces every `\t` character in cell text with `size` spaces.
/// Mirrors `tabled::settings::formatting::TabSize`.
pub struct TabSize {
    pub size: usize = 4,

    pub static fn new(size: usize): TabSize {
        return TabSize { .size = size };
    }

    pub static fn default(): TabSize {
        return TabSize { .size = 4 };
    }

    /// Applies tab expansion to a single cell at `pos`.
    pub fn applyCell(alloc: std.mem.Allocator, records: *ResizableRecords, pos: Position): !void {
        const orig = records.getText(pos);
        if (std.mem.indexOfScalar(u8, orig, '\t') == null) return;
        const expanded = try replaceTab(alloc, orig, _.size);
        defer { unsafe { alloc.free(expanded); } }
        try records.setCell(alloc, pos, expanded);
    }

    /// Applies tab expansion to all cells in `records`.
    pub fn applyAll(alloc: std.mem.Allocator, records: *ResizableRecords): !void {
        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try _.applyCell(alloc, records, Position.init(r, c));
            }
        }
    }

    /// Applies tab expansion to all cells matched by `target`.
    pub fn applyObject(alloc: std.mem.Allocator, records: *ResizableRecords, target: Object): !void {
        let positions = try target.collectPositions(alloc, records.asVecRecords());
        defer positions.deinit(alloc);
        for (pos of positions.items) {
            try _.applyCell(alloc, records, pos);
        }
    }
}

/// Charset cleaning / normalization options (`clean` removes `\r` and control chars; `utf8` validates UTF-8).
/// Mirrors `tabled::settings::formatting::Charset`.
pub enum CharsetKind {
    Clean,
    Utf8,
}

pub struct Charset {
    pub kind: CharsetKind = .Clean,

    /// Removes carriage returns (`\r`) and non-printable ASCII control bytes from cells.
    pub static fn clean(): Charset {
        return Charset { .kind = .Clean };
    }

    /// Ensures all cell strings are clean UTF-8 without `\r` or invalid byte sequences.
    pub static fn utf8(): Charset {
        return Charset { .kind = .Utf8 };
    }

    pub fn applyCell(alloc: std.mem.Allocator, records: *ResizableRecords, pos: Position): !void {
        const orig = records.getText(pos);
        switch (_.kind) {
            .Clean => {
                const cleaned = try cleanCharset(alloc, orig);
                defer { unsafe { alloc.free(cleaned); } }
                if (!std.mem.eql(u8, orig, cleaned)) {
                    try records.setCell(alloc, pos, cleaned);
                }
            },
            .Utf8 => {
                const cleaned = try normalizeUtf8(alloc, orig);
                defer { unsafe { alloc.free(cleaned); } }
                if (!std.mem.eql(u8, orig, cleaned)) {
                    try records.setCell(alloc, pos, cleaned);
                }
            },
        }
    }

    pub fn applyAll(alloc: std.mem.Allocator, records: *ResizableRecords): !void {
        const n_rows = records.countRows();
        const n_cols = records.countColumns();
        let r: usize = 0;
        while (r < n_rows) {
            defer r += 1;
            let c: usize = 0;
            while (c < n_cols) {
                defer c += 1;
                try _.applyCell(alloc, records, Position.init(r, c));
            }
        }
    }
}

/// Normalizes a byte slice into valid UTF-8, replacing invalid bytes with U+FFFD and stripping `\r`.
pub fn normalizeUtf8(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\r') {
            i += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(input[i]) catch {
            try out.appendSlice("\xef\xbf\xbd");
            i += 1;
            continue;
        };
        const clen: usize = @intCast(seq_len);
        if (i + clen > input.len) {
            try out.appendSlice("\xef\xbf\xbd");
            i += 1;
            continue;
        }
        * = std.unicode.utf8Decode(input[i..i + clen]) catch {
            try out.appendSlice("\xef\xbf\xbd");
            i += 1;
            continue;
        };
        try out.appendSlice(input[i..i + clen]);
        i += clen;
    }

    return try out.toOwnedSlice();
}

/// UTF-8 character set helper namespace.
/// Mirrors `tabled::settings::formatting::UTF8`.
pub struct UTF8 {
    pub static fn clean(): Charset {
        return Charset.utf8();
    }

    pub static fn isValid(s: []const u8): bool {
        return std.unicode.utf8ValidateSlice(s);
    }

    pub static fn normalize(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
        return try normalizeUtf8(alloc, s);
    }
}

/// Configures the fill character (and optional color) used to pad/justify empty cell space.
/// Mirrors `tabled::settings::formatting::Justification`.
pub struct Justification {
    pub fill: u21 = ' ',
    pub color: Color? = null,

    pub static fn new(c: u21): Justification {
        return Justification { .fill = c, .color = null };
    }

    pub static fn default(): Justification {
        return Justification { .fill = ' ', .color = null };
    }

    pub static fn colored(c: u21, clr: Color): Justification {
        return Justification { .fill = c, .color = clr };
    }

    pub fn withColor(clr: Color): Justification {
        let copy = copyStruct(Justification, _);
        copy.color = clr;
        return copy;
    }

    pub fn applyEntity(alloc: std.mem.Allocator, cfg: *SpannedConfig, entity: Entity): !void {
        try cfg.setJustification(alloc, entity, _.fill);
        if (clr := _.color) {
            try cfg.setJustificationColor(alloc, entity, try clr.toAnsiBuf().clone(alloc));
        }
    }

    pub fn applyGlobal(alloc: std.mem.Allocator, cfg: *SpannedConfig): !void {
        try _.applyEntity(alloc, cfg, Entity.global());
    }
}

/// Function pointer type for `Format.content(f)`.
pub type ContentFormatterFn = *const fn (alloc: std.mem.Allocator, text: []const u8) anyerror![]u8;

/// Function pointer type for `Format.positioned(f)`.
pub type PositionedFormatterFn = *const fn (alloc: std.mem.Allocator, text: []const u8, pos: Position) anyerror![]u8;

/// Built-in and custom cell content formatters.
/// Mirrors `tabled::settings::Format` (`Format::content`, `Format::positioned`, plus ergonomic presets).
pub enum FormatTag {
    ContentFn,
    PositionedFn,
    Prefix,
    Suffix,
    PrefixSuffix,
    Replace,
    Uppercase,
    Lowercase,
    TrimWhitespace,
    Constant,
}

pub struct PrefixSuffixPair {
    pub prefix: []const u8,
    pub suffix: []const u8,
}

pub struct ReplacePair {
    pub needle: []const u8,
    pub replacement: []const u8,
}

pub const Format = union(FormatTag) {
    ContentFn: ContentFormatterFn,
    PositionedFn: PositionedFormatterFn,
    Prefix: []const u8,
    Suffix: []const u8,
    PrefixSuffix: PrefixSuffixPair,
    Replace: ReplacePair,
    Uppercase: void,
    Lowercase: void,
    TrimWhitespace: void,
    Constant: []const u8,

    pub static fn content(f: ContentFormatterFn): Format {
        return Format { .ContentFn = f };
    }

    pub static fn positioned(f: PositionedFormatterFn): Format {
        return Format { .PositionedFn = f };
    }

    pub static fn prefix(p: []const u8): Format {
        return Format { .Prefix = p };
    }

    pub static fn suffix(s: []const u8): Format {
        return Format { .Suffix = s };
    }

    pub static fn wrap(p: []const u8, s: []const u8): Format {
        return Format { .PrefixSuffix = PrefixSuffixPair { .prefix = p, .suffix = s } };
    }

    pub static fn replace(needle: []const u8, replacement: []const u8): Format {
        return Format { .Replace = ReplacePair { .needle = needle, .replacement = replacement } };
    }

    pub static fn uppercase(): Format {
        return Format { .Uppercase = std.mem.zeroes(void) };
    }

    pub static fn lowercase(): Format {
        return Format { .Lowercase = std.mem.zeroes(void) };
    }

    pub static fn trimWhitespace(): Format {
        return Format { .TrimWhitespace = std.mem.zeroes(void) };
    }

    pub static fn constant(val: []const u8): Format {
        return Format { .Constant = val };
    }

    /// Formats a single cell's text and returns a newly allocated string.
    pub fn formatText(alloc: std.mem.Allocator, text: []const u8, pos: Position): ![]u8 {
        switch (_) {
            .ContentFn => |f| return try f(alloc, text),
            .PositionedFn => |f| return try f(alloc, text, pos),
            .Prefix => |p| {
                let out: std.ArrayList(u8) = .empty;
                errdefer out.deinit(alloc);
                try out.appendSlice(alloc, p);
                try out.appendSlice(alloc, text);
                return try out.toOwnedSlice(alloc);
            },
            .Suffix => |s| {
                let out: std.ArrayList(u8) = .empty;
                errdefer out.deinit(alloc);
                try out.appendSlice(alloc, text);
                try out.appendSlice(alloc, s);
                return try out.toOwnedSlice(alloc);
            },
            .PrefixSuffix => |ps| {
                let out: std.ArrayList(u8) = .empty;
                errdefer out.deinit(alloc);
                try out.appendSlice(alloc, ps.prefix);
                try out.appendSlice(alloc, text);
                try out.appendSlice(alloc, ps.suffix);
                return try out.toOwnedSlice(alloc);
            },
            .Replace => |rp| {
                if (rp.needle.len == 0) {
                    return try unsafe { alloc.dupe(u8, text) };
                }
                let out: std.ArrayList(u8) = .empty;
                errdefer out.deinit(alloc);
                let i: usize = 0;
                while (i < text.len) {
                    if (i + rp.needle.len <= text.len && std.mem.eql(u8, text[i..i + rp.needle.len], rp.needle)) {
                        try out.appendSlice(alloc, rp.replacement);
                        i += rp.needle.len;
                    } else {
                        try out.append(alloc, text[i]);
                        i += 1;
                    }
                }
                return try out.toOwnedSlice(alloc);
            },
            .Uppercase => return try toUpperAscii(alloc, text),
            .Lowercase => return try toLowerAscii(alloc, text),
            .TrimWhitespace => {
                const trimmed = std.mem.trim(u8, text, " \t\r\n");
                return try unsafe { alloc.dupe(u8, trimmed) };
            },
            .Constant => |val| return try unsafe { alloc.dupe(u8, val) },
        }
    }

    /// Applies this formatter to a single cell in `records`.
    pub fn applyCell(alloc: std.mem.Allocator, records: *ResizableRecords, pos: Position): !void {
        const orig = records.getText(pos);
        const formatted = try _.formatText(alloc, orig, pos);
        defer { unsafe { alloc.free(formatted); } }
        try records.setCell(alloc, pos, formatted);
    }

    /// Applies this formatter to all cells matched by `entity`.
    pub fn applyEntity(alloc: std.mem.Allocator, records: *ResizableRecords, entity: Entity): !void {
        let it = entity.iter(records.countRows(), records.countColumns());
        while (pos := it.next()) {
            try _.applyCell(alloc, records, pos);
        }
    }
};
