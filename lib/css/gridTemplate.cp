// lib/css/gridTemplate.cp
// Pure Safe CP Strict-RAII CSS Grid Level 1 & Level 2 Typed Template Parser.
//
// Features:
//   1. Track Sizing & Track List AST (`GridTemplateTrackList`):
//      - Units: px, %, fr, em, rem, vw, vh, auto, min-content, max-content, calc(...)
//        (absolute lengths in/cm/mm/q/pt/pc normalized to px; bare 0 -> 0px).
//      - Sizing functions: Single(breadth), MinMax(min, max), FitContent(limit).
//      - Repeat entries: Fixed(N), AutoFill, AutoFit with preserved inner `[line-names]`.
//      - Explicit named line slots with adjacent `[a] [b c]` merging & duplicate preservation.
//      - CSS Grid Level 2 `subgrid` (`subgrid`, `subgrid [a] [b c]`, `subgrid repeat(N|auto-fill, ...)`).
//      - `parseGridTemplateTracks`, `parseGridAutoTracks`, and `serializeGridTemplateTracks`.
//   2. `grid-template-areas` Typed Parser (`GridTemplateAreas` / `GridAreaRect`):
//      - Multi-row quoted strings, `.` / `...` null-cell skipping, column count validation,
//        solid-rectangle validation (`NonRectangularArea`), 1-indexed bounds & `findArea`.
//   3. Grid Placement Parsers (`GridLinePlacement` / `GridTrackPlacementPair` / `GridAreaShorthand`):
//      - Full `<grid-line>` grammar, `grid-column`/`grid-row` `start / end` pairs,
//        and `grid-area` 1~4 segment `/` expansion per CSS Grid §8.4.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

/// Maximum repeat count allowed in a single `repeat(N, ...)` expression.
pub const CSS_GRID_MAX_REPEAT_COUNT: u32 = 10000;
/// Maximum nesting depth for parenthesized expressions such as `calc(...)`.
pub const CSS_GRID_MAX_PAREN_DEPTH: usize = 32;

/// CSS Grid Level 1/2 template and placement parser error set.
pub err GridTemplateError {
    EmptyInput, UnexpectedToken, InvalidNumber, InvalidUnit,
    InvalidTrackBreadth, InvalidTrackSizing, InvalidMinMax, InvalidFitContent,
    InvalidRepeatCount, InvalidRepeatTrackList, NestedRepeatNotAllowed, MultipleAutoRepeatNotAllowed,
    InvalidLineNames, UnclosedBracket, UnclosedParen, InvalidSubgridSyntax,
    UnclosedQuote, EmptyAreaRow, InconsistentAreaColumns, NonRectangularArea, InvalidAreaName,
    InvalidPlacement, InvalidSpanCount, InvalidGridAreaShorthand,
    TrailingTokens, MaxDepthExceeded, OutOfMemory,
}

// ============================================================================
// 1. Track Size & Track List Typed AST
// ============================================================================

/// Byte span into a parent container's `OwnedBytes` string pool.
pub struct GridStrSpan {
    pub off: u32 = 0,
    pub len: u32 = 0,
    pub fn slice(pool: []const u8): []const u8 {
        const s: usize = _.off;
        const e: usize = s + @as(usize, _.len);
        return if (e <= pool.len) pool[s..e] else "";
    }
}

/// CSS Grid track breadth unit / keyword discriminant.
pub enum GridTrackUnit: u8 {
    Px = 0, Percent = 1, Fr = 2, Em = 3, Rem = 4, Vw = 5, Vh = 6,
    Auto = 7, MinContent = 8, MaxContent = 9, Calc = 10,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Px => "px", .Percent => "%", .Fr => "fr", .Em => "em", .Rem => "rem",
            .Vw => "vw", .Vh => "vh", .Auto => "auto", .MinContent => "min-content",
            .MaxContent => "max-content", .Calc => "calc",
        };
    }
    pub fn isFlexible(): bool { return _ == .Fr; }
    pub fn isIntrinsic(): bool { return _ == .Auto || _ == .MinContent || _ == .MaxContent; }
    pub fn isFixedLength(): bool { return _ == .Px || _ == .Em || _ == .Rem || _ == .Vw || _ == .Vh; }
    pub fn isLengthPercentage(): bool { return _.isFixedLength() || _ == .Percent || _ == .Calc; }
}

/// Typed `<track-breadth>` value (length/percentage/fr/keyword or raw `calc(...)` span).
pub struct GridTrackBreadth {
    pub unit: GridTrackUnit = .Auto,
    pub value: f64 = 0.0,
    pub calc_off: u32 = 0,
    pub calc_len: u32 = 0,

    pub static fn auto(): GridTrackBreadth { return GridTrackBreadth{ unit: .Auto }; }
    pub static fn minContent(): GridTrackBreadth { return GridTrackBreadth{ unit: .MinContent }; }
    pub static fn maxContent(): GridTrackBreadth { return GridTrackBreadth{ unit: .MaxContent }; }
    pub static fn px(v: f64): GridTrackBreadth { return GridTrackBreadth{ unit: .Px, value: v }; }
    pub static fn percent(v: f64): GridTrackBreadth { return GridTrackBreadth{ unit: .Percent, value: v }; }
    pub static fn fr(v: f64): GridTrackBreadth { return GridTrackBreadth{ unit: .Fr, value: v }; }
    pub static fn em(v: f64): GridTrackBreadth { return GridTrackBreadth{ unit: .Em, value: v }; }
    pub static fn rem(v: f64): GridTrackBreadth { return GridTrackBreadth{ unit: .Rem, value: v }; }
    pub static fn vw(v: f64): GridTrackBreadth { return GridTrackBreadth{ unit: .Vw, value: v }; }
    pub static fn vh(v: f64): GridTrackBreadth { return GridTrackBreadth{ unit: .Vh, value: v }; }
    pub static fn calcSpan(off: u32, len: u32): GridTrackBreadth { return GridTrackBreadth{ unit: .Calc, calc_off: off, calc_len: len }; }

    pub fn isFlexible(): bool { return _.unit == .Fr; }
    pub fn isIntrinsic(): bool { return _.unit.isIntrinsic(); }
    pub fn isFixedBreadth(): bool { return _.unit.isLengthPercentage(); }
    pub fn isDefinite(): bool { return _.unit.isFixedLength() || _.unit == .Percent; }
    pub fn calcSlice(pool: []const u8): []const u8 {
        return if (_.unit == .Calc) (GridStrSpan{ off: _.calc_off, len: _.calc_len }).slice(pool) else "";
    }
}

/// Discriminant for `GridTrackSizingFunc`.
pub enum GridTrackSizingKind: u8 { Single = 0, MinMax = 1, FitContent = 2 }

/// Typed `<track-size>`: `Single(breadth)`, `MinMax(min, max)`, or `FitContent(limit)`.
pub struct GridTrackSizingFunc {
    pub kind: GridTrackSizingKind = .Single,
    pub breadth: GridTrackBreadth = GridTrackBreadth.auto(),
    pub max_breadth: GridTrackBreadth = GridTrackBreadth.auto(),

    pub static fn single(b: GridTrackBreadth): GridTrackSizingFunc { return GridTrackSizingFunc{ kind: .Single, breadth: b }; }
    pub static fn minMax(min_b: GridTrackBreadth, max_b: GridTrackBreadth): GridTrackSizingFunc {
        return GridTrackSizingFunc{ kind: .MinMax, breadth: min_b, max_breadth: max_b };
    }
    pub static fn fitContent(limit_b: GridTrackBreadth): GridTrackSizingFunc {
        return GridTrackSizingFunc{ kind: .FitContent, breadth: limit_b };
    }

    pub fn minBreadth(): GridTrackBreadth { return _.breadth; }
    pub fn maxBreadth(): GridTrackBreadth { return if (_.kind == .MinMax) _.max_breadth else _.breadth; }
    pub fn fitContentLimit(): GridTrackBreadth? { return if (_.kind == .FitContent) _.breadth else null; }
    pub fn isFixedSize(): bool {
        return switch (_.kind) {
            .Single => _.breadth.isFixedBreadth(),
            .MinMax => _.breadth.isFixedBreadth() || (!_.breadth.isFlexible() && _.max_breadth.isFixedBreadth()),
            .FitContent => false,
        };
    }
}

/// Repeat mode discriminant for `GridRepeatKind`.
pub enum GridRepeatMode: u8 { Fixed = 0, AutoFill = 1, AutoFit = 2 }

/// Repeat specifier: `Fixed(u32)`, `AutoFill`, or `AutoFit`.
pub struct GridRepeatKind {
    pub mode: GridRepeatMode = .Fixed,
    pub count: u32 = 1,

    pub static fn fixed(n: u32): GridRepeatKind { return GridRepeatKind{ mode: .Fixed, count: n }; }
    pub static fn autoFill(): GridRepeatKind { return GridRepeatKind{ mode: .AutoFill, count: 0 }; }
    pub static fn autoFit(): GridRepeatKind { return GridRepeatKind{ mode: .AutoFit, count: 0 }; }
    pub fn isAuto(): bool { return _.mode == .AutoFill || _.mode == .AutoFit; }
    pub fn isAutoFill(): bool { return _.mode == .AutoFill; }
    pub fn isAutoFit(): bool { return _.mode == .AutoFit; }
    pub fn isFixed(): bool { return _.mode == .Fixed; }
}

/// Range of named grid lines (`[a b c]`) referencing `GridTemplateTrackList.name_spans`.
pub struct GridLineNames {
    pub start: u32 = 0,
    pub len: u32 = 0,
    pub fn isEmpty(): bool { return _.len == 0; }
    pub fn count(): usize { return _.len; }
}

/// Discriminant for `GridTrackEntry`.
pub enum GridTrackEntryKind: u8 { Track = 0, Repeat = 1 }

/// Single track entry in an explicit track list: `Track(sizing)` or `Repeat(kind, tracks, inner_line_names)`.
pub struct GridTrackEntry {
    pub kind: GridTrackEntryKind = .Track,
    pub sizing: GridTrackSizingFunc = GridTrackSizingFunc.single(GridTrackBreadth.auto()),
    pub repeat_kind: GridRepeatKind = GridRepeatKind.fixed(1),
    pub repeat_tracks_start: u32 = 0,
    pub repeat_tracks_len: u32 = 0,
    pub inner_lines_start: u32 = 0,
    pub inner_lines_len: u32 = 0,

    pub static fn track(sizing: GridTrackSizingFunc): GridTrackEntry { return GridTrackEntry{ kind: .Track, sizing: sizing }; }
    pub static fn repeat(kind: GridRepeatKind, t_off: u32, t_len: u32, l_off: u32, l_len: u32): GridTrackEntry {
        return GridTrackEntry{
            kind: .Repeat, repeat_kind: kind, repeat_tracks_start: t_off,
            repeat_tracks_len: t_len, inner_lines_start: l_off, inner_lines_len: l_len,
        };
    }
}

/// Discriminant for items inside a CSS Grid Level 2 `subgrid` line-name list.
pub enum GridSubgridItemKind: u8 { LineNames = 0, Repeat = 1 }

/// Element of `subgrid [ <line-names> | <name-repeat> ]*`.
pub struct GridSubgridItem {
    pub kind: GridSubgridItemKind = .LineNames,
    pub line_names: GridLineNames = GridLineNames{},
    pub repeat_kind: GridRepeatKind = GridRepeatKind.fixed(1),
    pub repeat_lines_start: u32 = 0,
    pub repeat_lines_len: u32 = 0,
}

/// Owned CSS Grid Level 2 `subgrid` line-name list (`subgrid`, `subgrid [a] [b c]`, `subgrid repeat(...)`).
pub struct GridSubgridLineList {
    pub items: ManagedVec<GridSubgridItem>,
    pub repeat_lines: ManagedVec<GridLineNames>,

    pub static fn init(alloc: std.mem.Allocator): GridSubgridLineList {
        return GridSubgridLineList{
            items: ManagedVec<GridSubgridItem>.init(alloc),
            repeat_lines: ManagedVec<GridLineNames>.init(alloc),
        };
    }
    ~init() { _.items.deinit(); _.repeat_lines.deinit(); }
    pub fn deinit(*_) { _.~init(); }
    pub fn itemCount(): usize { return _.items.len; }

    pub fn hasAutoFill(): bool {
        let i: usize = 0;
        while (i < _.items.len) : (i += 1) {
            if (_.items.items[i].kind == .Repeat && _.items.items[i].repeat_kind.isAutoFill()) return true;
        }
        return false;
    }

    pub fn repeatLinesOf(item: GridSubgridItem): []const GridLineNames {
        if (item.kind != .Repeat || item.repeat_lines_len == 0) return &.{};
        const s: usize = item.repeat_lines_start;
        const e: usize = s + @as(usize, item.repeat_lines_len);
        return if (e <= _.repeat_lines.len) _.repeat_lines.items[s..e] else &.{};
    }
}

/// Discriminant for `GridTemplateTrackList`.
pub enum GridTemplateTrackListKind: u8 { None = 0, Explicit = 1, Subgrid = 2 }

/// Complete typed representation of `grid-template-columns`, `grid-template-rows`,
/// `grid-auto-columns`, or `grid-auto-rows` with deterministic RAII memory ownership.
pub struct GridTemplateTrackList {
    pub kind: GridTemplateTrackListKind = .None,
    pub entries: ManagedVec<GridTrackEntry>,
    pub line_names: ManagedVec<GridLineNames>,
    pub repeat_tracks: ManagedVec<GridTrackSizingFunc>,
    pub repeat_line_names: ManagedVec<GridLineNames>,
    pub subgrid: GridSubgridLineList,
    pub name_spans: ManagedVec<GridStrSpan>,
    pub text_pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): GridTemplateTrackList {
        return GridTemplateTrackList{
            kind: .None,
            entries: ManagedVec<GridTrackEntry>.init(alloc),
            line_names: ManagedVec<GridLineNames>.init(alloc),
            repeat_tracks: ManagedVec<GridTrackSizingFunc>.init(alloc),
            repeat_line_names: ManagedVec<GridLineNames>.init(alloc),
            subgrid: GridSubgridLineList.init(alloc),
            name_spans: ManagedVec<GridStrSpan>.init(alloc),
            text_pool: OwnedBytes.init(alloc),
        };
    }
    ~init() {
        _.entries.deinit(); _.line_names.deinit(); _.repeat_tracks.deinit();
        _.repeat_line_names.deinit(); _.subgrid.deinit(); _.name_spans.deinit(); _.text_pool.deinit();
    }
    pub fn deinit(*_) { _.~init(); }
    pub fn isNone(): bool { return _.kind == .None; }
    pub fn isExplicit(): bool { return _.kind == .Explicit; }
    pub fn isSubgrid(): bool { return _.kind == .Subgrid; }
    pub fn entryCount(): usize { return _.entries.len; }
    pub fn lineSlotCount(): usize { return _.line_names.len; }
    pub fn entryAt(idx: usize): GridTrackEntry? { return if (idx < _.entries.len) _.entries.items[idx] else null; }
    pub fn lineSlotAt(idx: usize): GridLineNames { return if (idx < _.line_names.len) _.line_names.items[idx] else GridLineNames{}; }
    pub fn lineNameCount(ln: GridLineNames): usize { return ln.len; }
    pub fn breadthCalcExpr(b: GridTrackBreadth): []const u8 { return b.calcSlice(_.text_pool.asSlice()); }

    pub fn lineNameAt(ln: GridLineNames, idx: usize): []const u8 {
        if (idx >= @as(usize, ln.len)) return "";
        const span_idx: usize = @as(usize, ln.start) + idx;
        return if (span_idx < _.name_spans.len) _.name_spans.items[span_idx].slice(_.text_pool.asSlice()) else "";
    }

    pub fn hasLineName(ln: GridLineNames, target: []const u8): bool {
        let i: usize = 0;
        while (i < @as(usize, ln.len)) : (i += 1) { if (std.mem.eql(u8, _.lineNameAt(ln, i), target)) return true; }
        return false;
    }

    pub fn repeatTracksOf(entry: GridTrackEntry): []const GridTrackSizingFunc {
        if (entry.kind != .Repeat || entry.repeat_tracks_len == 0) return &.{};
        const s: usize = entry.repeat_tracks_start;
        const e: usize = s + @as(usize, entry.repeat_tracks_len);
        return if (e <= _.repeat_tracks.len) _.repeat_tracks.items[s..e] else &.{};
    }

    pub fn repeatLineNamesOf(entry: GridTrackEntry): []const GridLineNames {
        if (entry.kind != .Repeat || entry.inner_lines_len == 0) return &.{};
        const s: usize = entry.inner_lines_start;
        const e: usize = s + @as(usize, entry.inner_lines_len);
        return if (e <= _.repeat_line_names.len) _.repeat_line_names.items[s..e] else &.{};
    }

    pub fn hasAutoRepeat(): bool {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            if (_.entries.items[i].kind == .Repeat && _.entries.items[i].repeat_kind.isAuto()) return true;
        }
        return false;
    }

    pub fn hasAutoFit(): bool {
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            if (_.entries.items[i].kind == .Repeat && _.entries.items[i].repeat_kind.isAutoFit()) return true;
        }
        return false;
    }

    /// Counts explicit tracks statically, expanding `repeat(N, ...)` and counting auto-repeat units once.
    pub fn staticTrackCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.entries.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.kind == .Repeat) {
                total += (if (e.repeat_kind.isFixed()) @as(usize, e.repeat_kind.count) else 1) * @as(usize, e.repeat_tracks_len);
            } else {
                total += 1;
            }
        }
        return total;
    }

    pub fn serialize(&_, alloc: std.mem.Allocator): OwnedBytes ! GridTemplateError {
        return serializeGridTemplateTracks(alloc, _);
    }
}

// ============================================================================
// 2. `grid-template-areas` Typed Structures
// ============================================================================

/// 1-indexed bounding grid lines of a named area (`[start, end)` line intervals).
/// Single cell at row 0, col 0 -> `row_start=1, row_end=2, col_start=1, col_end=2`.
pub struct GridAreaRect {
    pub name: []const u8 = "",
    pub name_off: u32 = 0,
    pub name_len: u32 = 0,
    pub row_start: u32 = 0,
    pub row_end: u32 = 0,
    pub col_start: u32 = 0,
    pub col_end: u32 = 0,
}

/// Typed result of `grid-template-areas` with owned area names and solid-rectangle guarantees.
pub struct GridTemplateAreas {
    pub rows: u32 = 0,
    pub cols: u32 = 0,
    pub areas: ManagedVec<GridAreaRect>,
    pub text_pool: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator): GridTemplateAreas {
        return GridTemplateAreas{ areas: ManagedVec<GridAreaRect>.init(alloc), text_pool: OwnedBytes.init(alloc) };
    }
    ~init() { _.areas.deinit(); _.text_pool.deinit(); }
    pub fn deinit(*_) { _.~init(); }
    pub fn isNone(): bool { return _.rows == 0 && _.cols == 0; }
    pub fn areaCount(): usize { return _.areas.len; }

    pub fn findArea(name: []const u8): GridAreaRect? {
        const pool = _.text_pool.asSlice();
        let i: usize = 0;
        while (i < _.areas.len) : (i += 1) {
            const a = _.areas.items[i];
            if (std.mem.eql(u8, (GridStrSpan{ off: a.name_off, len: a.name_len }).slice(pool), name)) return a;
        }
        return null;
    }
}

// ============================================================================
// 3. Grid Placement Structures (`grid-column`, `grid-row`, `grid-area`)
// ============================================================================

/// Discriminant for `<grid-line>` placement.
pub enum GridLinePlacementKind: u8 { Auto = 0, Line = 1, Named = 2, Span = 3, SpanNamed = 4 }

/// Typed `<grid-line>` placement: `Auto`, `Line(i32)`, `Named(name, idx)`, `Span(u32)`, `SpanNamed(u32, name)`.
/// For `Named`: `index == 0` denotes a bare `<custom-ident>`; non-zero `index` denotes explicit `<integer>`.
pub struct GridLinePlacement {
    pub kind: GridLinePlacementKind = .Auto,
    pub index: i32 = 0,
    pub span: u32 = 0,
    pub name_buf: OwnedBytes,

    pub static fn initAuto(alloc: std.mem.Allocator): GridLinePlacement {
        return GridLinePlacement{ kind: .Auto, name_buf: OwnedBytes.init(alloc) };
    }
    pub static fn initLine(alloc: std.mem.Allocator, line: i32): GridLinePlacement {
        return GridLinePlacement{ kind: .Line, index: line, name_buf: OwnedBytes.init(alloc) };
    }
    pub static fn initNamed(alloc: std.mem.Allocator, line_name: []const u8, idx: i32): GridLinePlacement ! GridTemplateError {
        let nb = OwnedBytes.fromSlice(alloc, line_name) catch return GridTemplateError.OutOfMemory;
        return GridLinePlacement{ kind: .Named, index: idx, name_buf: move nb };
    }
    pub static fn initSpan(alloc: std.mem.Allocator, count: u32): GridLinePlacement {
        return GridLinePlacement{ kind: .Span, span: count, name_buf: OwnedBytes.init(alloc) };
    }
    pub static fn initSpanNamed(alloc: std.mem.Allocator, count: u32, line_name: []const u8): GridLinePlacement ! GridTemplateError {
        let nb = OwnedBytes.fromSlice(alloc, line_name) catch return GridTemplateError.OutOfMemory;
        return GridLinePlacement{ kind: .SpanNamed, span: count, name_buf: move nb };
    }
    pub fn clone(alloc: std.mem.Allocator): GridLinePlacement ! GridTemplateError {
        let nb = OwnedBytes.fromSlice(alloc, _.name_buf.asSlice()) catch return GridTemplateError.OutOfMemory;
        return GridLinePlacement{ kind: _.kind, index: _.index, span: _.span, name_buf: move nb };
    }

    ~init() { _.name_buf.deinit(); }
    pub fn deinit(*_) { _.~init(); }
    pub fn name(): []const u8 { return _.name_buf.asSlice(); }
    pub fn isAuto(): bool { return _.kind == .Auto; }
    pub fn isBareCustomIdent(): bool { return _.kind == .Named && _.index == 0; }
    pub fn effectiveIndex(): i32 { return if (_.kind == .Named && _.index == 0) 1 else _.index; }
}

/// Typed `start / end` placement pair for `grid-column` and `grid-row`.
pub struct GridTrackPlacementPair {
    pub start: GridLinePlacement,
    pub end: GridLinePlacement,
    ~init() { _.start.deinit(); _.end.deinit(); }
    pub fn deinit(*_) { _.~init(); }
}

/// Typed 4-line expansion of `grid-area` (`row-start / col-start / row-end / col-end`).
pub struct GridAreaShorthand {
    pub row_start: GridLinePlacement,
    pub col_start: GridLinePlacement,
    pub row_end: GridLinePlacement,
    pub col_end: GridLinePlacement,
    ~init() { _.row_start.deinit(); _.col_start.deinit(); _.row_end.deinit(); _.col_end.deinit(); }
    pub fn deinit(*_) { _.~init(); }
}

// ============================================================================
// 4. Internal Lexer & Parsing Helpers
// ============================================================================

fn isAsciiSpace(c: u8): bool { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0c; }
fn isAsciiAlpha(c: u8): bool { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
fn isAsciiDigit(c: u8): bool { return c >= '0' && c <= '9'; }
fn isIdentStartByte(c: u8): bool { return isAsciiAlpha(c) || c == '_' || c >= 0x80; }
fn isIdentContByte(c: u8): bool { return isIdentStartByte(c) || isAsciiDigit(c) || c == '-'; }
fn isAreaNameByte(c: u8): bool { return isAsciiAlpha(c) || isAsciiDigit(c) || c == '_' || c == '-' || c >= 0x80; }
fn eqlIgnoreCaseAscii(a: []const u8, b: []const u8): bool { return std.ascii.eqlIgnoreCase(a, b); }
fn startsWithIgnoreCaseAscii(h: []const u8, p: []const u8): bool { return h.len >= p.len && std.ascii.eqlIgnoreCase(h[0..p.len], p); }
fn putStr(out: *OwnedBytes, s: []const u8): void ! GridTemplateError { out.appendSlice(s) catch return GridTemplateError.OutOfMemory; }
fn putByte(out: *OwnedBytes, b: u8): void ! GridTemplateError { out.appendByte(b) catch return GridTemplateError.OutOfMemory; }

fn putU32(out: *OwnedBytes, n: u32): void ! GridTemplateError {
    let buf: [16]u8 = [0; 16];
    const s = std.fmt.bufPrint(&buf, "{d}", .{n}) catch return GridTemplateError.InvalidNumber;
    return putStr(out, s);
}

fn trimAscii(s: []const u8): []const u8 {
    let lo: usize = 0;
    let hi: usize = s.len;
    while (lo < hi && isAsciiSpace(s[lo])) : (lo += 1) {}
    while (hi > lo && isAsciiSpace(s[hi - 1])) : (hi -= 1) {}
    return s[lo..hi];
}

fn skipCssComment(src: []const u8, start: usize): usize ! GridTemplateError {
    let p = start + 2;
    while (p + 1 < src.len) : (p += 1) { if (src[p] == '*' && src[p + 1] == '/') return p + 2; }
    return GridTemplateError.UnexpectedToken;
}

fn isValidCustomIdent(tok: []const u8): bool {
    if (tok.len == 0 || eqlIgnoreCaseAscii(tok, "span") || eqlIgnoreCaseAscii(tok, "auto")) return false;
    let idx: usize = 0;
    if (tok[0] == '-') {
        if (tok.len < 2 || (tok[1] != '-' && !isIdentStartByte(tok[1]))) return false;
        idx = 2;
    } else if (isIdentStartByte(tok[0])) { idx = 1; } else { return false; }
    while (idx < tok.len) : (idx += 1) { if (!isIdentContByte(tok[idx])) return false; }
    return true;
}

fn appendPoolSpan(pool: *OwnedBytes, src: []const u8): GridStrSpan ! GridTemplateError {
    const off: u32 = @intCast(pool.len);
    putStr(pool, src)?;
    return GridStrSpan{ off: off, len: @intCast(src.len) };
}

struct Cursor {
    src: []const u8,
    pos: usize = 0,
    fn eof(): bool { return _.pos >= _.src.len; }
    fn peek(): u8 { return if (_.pos < _.src.len) _.src[_.pos] else 0; }

    fn skipWsAndComments(*_): void ! GridTemplateError {
        while (_.pos < _.src.len) {
            if (isAsciiSpace(_.src[_.pos])) { _.pos += 1; continue; }
            if (_.pos + 1 < _.src.len && _.src[_.pos] == '/' && _.src[_.pos + 1] == '*') {
                _.pos = skipCssComment(_.src, _.pos)?;
                continue;
            }
            break;
        }
    }

    fn scanBalancedFunc(*_, start_pos: usize, open_paren: usize): []const u8 ! GridTemplateError {
        let p: usize = open_paren + 1;
        let depth: usize = 1;
        while (p < _.src.len && depth > 0) : (p += 1) {
            if (_.src[p] == '(') {
                depth += 1;
                if (depth > CSS_GRID_MAX_PAREN_DEPTH) return GridTemplateError.MaxDepthExceeded;
            } else if (_.src[p] == ')') {
                depth -= 1;
                if (depth == 0) { _.pos = p + 1; return _.src[start_pos .. p + 1]; }
            }
        }
        return GridTemplateError.UnclosedParen;
    }
}

fn parseBracketLineNames(cur: *Cursor, list: *GridTemplateTrackList, count_acc: *u32): void ! GridTemplateError {
    if (cur.eof() || cur.peek() != '[') return GridTemplateError.InvalidLineNames;
    cur.pos += 1;
    let closed = false;
    while (!cur.eof()) {
        cur.skipWsAndComments()?;
        if (cur.eof()) break;
        if (cur.peek() == ']') { cur.pos += 1; closed = true; break; }
        const tok_start = cur.pos;
        while (!cur.eof()) {
            const c = cur.peek();
            if (isAsciiSpace(c) || c == ']' || c == '[' || c == '(' || c == ')' || c == ',') break;
            if (c == '/' && cur.pos + 1 < cur.src.len && cur.src[cur.pos + 1] == '*') break;
            cur.pos += 1;
        }
        if (cur.pos == tok_start) return GridTemplateError.InvalidLineNames;
        const ident = cur.src[tok_start..cur.pos];
        if (!isValidCustomIdent(ident)) return GridTemplateError.InvalidLineNames;
        list.name_spans.push(appendPoolSpan(*list.text_pool, ident)?) catch return GridTemplateError.OutOfMemory;
        count_acc.* += 1;
    }
    if (!closed) return GridTemplateError.UnclosedBracket;
}

fn parseMergedLineNamesSlot(cur: *Cursor, list: *GridTemplateTrackList): GridLineNames ! GridTemplateError {
    const start_idx: u32 = @intCast(list.name_spans.len);
    let count: u32 = 0;
    while (true) {
        cur.skipWsAndComments()?;
        if (cur.eof() || cur.peek() != '[') break;
        parseBracketLineNames(cur, list, *count)?;
    }
    return GridLineNames{ start: start_idx, len: count };
}

fn isMathFuncName(name: []const u8): bool {
    return eqlIgnoreCaseAscii(name, "calc") || eqlIgnoreCaseAscii(name, "min")
        || eqlIgnoreCaseAscii(name, "max") || eqlIgnoreCaseAscii(name, "clamp");
}

struct ScannedNumber { val: f64, end: usize }

fn scanNonNegativeNumber(tok: []const u8): ScannedNumber ! GridTemplateError {
    if (tok.len == 0) return GridTemplateError.InvalidNumber;
    let i: usize = 0;
    if (tok[i] == '+') { i += 1; } else if (tok[i] == '-') { return GridTemplateError.InvalidTrackBreadth; }
    const num_start = i;
    let has_digit = false;
    while (i < tok.len && isAsciiDigit(tok[i])) : (i += 1) { has_digit = true; }
    if (i < tok.len && tok[i] == '.') {
        i += 1;
        let frac = false;
        while (i < tok.len && isAsciiDigit(tok[i])) : (i += 1) { frac = true; has_digit = true; }
        if (!frac) return GridTemplateError.InvalidNumber;
    }
    if (!has_digit) return GridTemplateError.InvalidNumber;
    if (i < tok.len && (tok[i] == 'e' || tok[i] == 'E')) {
        const mark = i;
        let j = i + 1;
        if (j < tok.len && (tok[j] == '+' || tok[j] == '-')) j += 1;
        let exp_d = false;
        while (j < tok.len && isAsciiDigit(tok[j])) : (j += 1) { exp_d = true; }
        i = if (exp_d) j else mark;
    }
    const v = std.fmt.parseFloat(f64, tok[num_start..i]) catch return GridTemplateError.InvalidNumber;
    if (!std.math.isFinite(v) || v < 0.0) return GridTemplateError.InvalidTrackBreadth;
    return ScannedNumber{ val: v, end: i };
}

fn parseTrackBreadthToken(raw_tok: []const u8, pool: *OwnedBytes, allow_flex: bool, allow_intrinsic: bool): GridTrackBreadth ! GridTemplateError {
    const s = trimAscii(raw_tok);
    if (s.len == 0) return GridTemplateError.InvalidTrackBreadth;
    if (eqlIgnoreCaseAscii(s, "auto")) return if (allow_intrinsic) GridTrackBreadth.auto() else GridTemplateError.InvalidTrackBreadth;
    if (eqlIgnoreCaseAscii(s, "min-content")) return if (allow_intrinsic) GridTrackBreadth.minContent() else GridTemplateError.InvalidTrackBreadth;
    if (eqlIgnoreCaseAscii(s, "max-content")) return if (allow_intrinsic) GridTrackBreadth.maxContent() else GridTemplateError.InvalidTrackBreadth;

    if (paren_idx := std.mem.indexOfScalar(u8, s, '(')) {
        if (s[s.len - 1] != ')') return GridTemplateError.UnclosedParen;
        if (!isMathFuncName(trimAscii(s[0..paren_idx])) || trimAscii(s[paren_idx + 1 .. s.len - 1]).len == 0) {
            return GridTemplateError.InvalidTrackBreadth;
        }
        let depth: usize = 0;
        let k: usize = paren_idx;
        while (k < s.len) : (k += 1) {
            if (s[k] == '(') { depth += 1; if (depth > CSS_GRID_MAX_PAREN_DEPTH) return GridTemplateError.MaxDepthExceeded; }
            else if (s[k] == ')') {
                if (depth == 0) return GridTemplateError.UnclosedParen;
                depth -= 1;
                if (depth == 0 && k != s.len - 1) return GridTemplateError.InvalidTrackBreadth;
            }
        }
        if (depth != 0) return GridTemplateError.UnclosedParen;
        const sp = appendPoolSpan(pool, s)?;
        return GridTrackBreadth.calcSpan(sp.off, sp.len);
    }

    const num = scanNonNegativeNumber(s)?;
    const v = num.val;
    const u = s[num.end..];
    if (u.len == 0) return if (v == 0.0) GridTrackBreadth.px(0.0) else GridTemplateError.InvalidUnit;
    if (std.mem.eql(u8, u, "%")) return GridTrackBreadth.percent(v);
    if (eqlIgnoreCaseAscii(u, "px")) return GridTrackBreadth.px(v);
    if (eqlIgnoreCaseAscii(u, "fr")) return if (allow_flex) GridTrackBreadth.fr(v) else GridTemplateError.InvalidTrackBreadth;
    if (eqlIgnoreCaseAscii(u, "em")) return GridTrackBreadth.em(v);
    if (eqlIgnoreCaseAscii(u, "rem")) return GridTrackBreadth.rem(v);
    if (eqlIgnoreCaseAscii(u, "vw")) return GridTrackBreadth.vw(v);
    if (eqlIgnoreCaseAscii(u, "vh")) return GridTrackBreadth.vh(v);
    if (eqlIgnoreCaseAscii(u, "in")) return GridTrackBreadth.px(v * 96.0);
    if (eqlIgnoreCaseAscii(u, "cm")) return GridTrackBreadth.px(v * (96.0 / 2.54));
    if (eqlIgnoreCaseAscii(u, "mm")) return GridTrackBreadth.px(v * (96.0 / 25.4));
    if (eqlIgnoreCaseAscii(u, "q")) return GridTrackBreadth.px(v * (96.0 / 101.6));
    if (eqlIgnoreCaseAscii(u, "pt")) return GridTrackBreadth.px(v * (96.0 / 72.0));
    if (eqlIgnoreCaseAscii(u, "pc")) return GridTrackBreadth.px(v * 16.0);
    return GridTemplateError.InvalidUnit;
}

fn findTopLevelComma(s: []const u8): usize? {
    let depth: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '(') { depth += 1; }
        else if (s[i] == ')') { if (depth > 0) depth -= 1; }
        else if (s[i] == ',' && depth == 0) return i;
    }
    return null;
}

fn scanTrackToken(cur: *Cursor): []const u8 ! GridTemplateError {
    const start = cur.pos;
    while (!cur.eof()) {
        const c = cur.peek();
        if (isAsciiSpace(c) || c == '[' || c == ']' || c == ',') break;
        if (c == '/' && cur.pos + 1 < cur.src.len && cur.src[cur.pos + 1] == '*') break;
        if (c == '(') return cur.scanBalancedFunc(start, cur.pos);
        if (c == ')') return GridTemplateError.UnexpectedToken;
        cur.pos += 1;
    }
    if (cur.pos == start) return GridTemplateError.UnexpectedToken;
    return cur.src[start..cur.pos];
}

fn parseTrackSizingFuncToken(tok: []const u8, pool: *OwnedBytes): GridTrackSizingFunc ! GridTemplateError {
    const s = trimAscii(tok);
    if (s.len == 0) return GridTemplateError.InvalidTrackSizing;
    if (startsWithIgnoreCaseAscii(s, "minmax(")) {
        if (s[s.len - 1] != ')') return GridTemplateError.UnclosedParen;
        const inner = trimAscii(s[7 .. s.len - 1]);
        const comma = findTopLevelComma(inner) ?? return GridTemplateError.InvalidMinMax;
        const max_str = trimAscii(inner[comma + 1 ..]);
        if (findTopLevelComma(max_str) != null) return GridTemplateError.InvalidMinMax;
        const min_b = parseTrackBreadthToken(inner[0..comma], pool, false, true) catch return GridTemplateError.InvalidMinMax;
        const max_b = parseTrackBreadthToken(max_str, pool, true, true) catch return GridTemplateError.InvalidMinMax;
        return GridTrackSizingFunc.minMax(min_b, max_b);
    }
    if (startsWithIgnoreCaseAscii(s, "fit-content(")) {
        if (s[s.len - 1] != ')') return GridTemplateError.UnclosedParen;
        const inner = trimAscii(s[12 .. s.len - 1]);
        if (findTopLevelComma(inner) != null) return GridTemplateError.InvalidFitContent;
        const lim_b = parseTrackBreadthToken(inner, pool, false, false) catch return GridTemplateError.InvalidFitContent;
        return GridTrackSizingFunc.fitContent(lim_b);
    }
    return GridTrackSizingFunc.single(parseTrackBreadthToken(s, pool, true, true)?);
}

fn parsePositiveRepeatCount(count_raw: []const u8): u32 ! GridTemplateError {
    const k: usize = if (count_raw.len > 0 && count_raw[0] == '+') 1 else 0;
    if (k >= count_raw.len) return GridTemplateError.InvalidRepeatCount;
    let d: usize = k;
    while (d < count_raw.len) : (d += 1) { if (!isAsciiDigit(count_raw[d])) return GridTemplateError.InvalidRepeatCount; }
    const n = std.fmt.parseUnsigned(u32, count_raw[k..], 10) catch return GridTemplateError.InvalidRepeatCount;
    if (n == 0 || n > CSS_GRID_MAX_REPEAT_COUNT) return GridTemplateError.InvalidRepeatCount;
    return n;
}

struct RepeatSplit { count: []const u8, body: []const u8 }

fn splitRepeatCall(tok: []const u8): RepeatSplit? {
    if (tok.len < 8 || !startsWithIgnoreCaseAscii(tok, "repeat(") || tok[tok.len - 1] != ')') return null;
    const inner = trimAscii(tok[7 .. tok.len - 1]);
    const comma = findTopLevelComma(inner) ?? return null;
    const count_raw = trimAscii(inner[0..comma]);
    const body_raw = trimAscii(inner[comma + 1 ..]);
    if (count_raw.len == 0 || body_raw.len == 0) return null;
    return RepeatSplit{ count: count_raw, body: body_raw };
}

fn parseRepeatEntry(tok: []const u8, list: *GridTemplateTrackList, seen_auto_repeat: *bool): GridTrackEntry ! GridTemplateError {
    const sp = splitRepeatCall(tok) ?? return GridTemplateError.InvalidRepeatTrackList;
    let rep_kind = GridRepeatKind.fixed(1);
    if (eqlIgnoreCaseAscii(sp.count, "auto-fill") || eqlIgnoreCaseAscii(sp.count, "auto-fit")) {
        if (seen_auto_repeat.*) return GridTemplateError.MultipleAutoRepeatNotAllowed;
        seen_auto_repeat.* = true;
        rep_kind = if (eqlIgnoreCaseAscii(sp.count, "auto-fill")) GridRepeatKind.autoFill() else GridRepeatKind.autoFit();
    } else {
        rep_kind = GridRepeatKind.fixed(parsePositiveRepeatCount(sp.count)?);
    }

    const tracks_start: u32 = @intCast(list.repeat_tracks.len);
    const lines_start: u32 = @intCast(list.repeat_line_names.len);
    let bcur = Cursor{ src: sp.body, pos: 0 };
    list.repeat_line_names.push(parseMergedLineNamesSlot(*bcur, list)?) catch return GridTemplateError.OutOfMemory;

    let track_cnt: u32 = 0;
    while (true) {
        bcur.skipWsAndComments()?;
        if (bcur.eof()) break;
        const t_tok = scanTrackToken(*bcur)?;
        if (startsWithIgnoreCaseAscii(t_tok, "repeat(")) return GridTemplateError.NestedRepeatNotAllowed;
        const sizing = parseTrackSizingFuncToken(t_tok, *list.text_pool)?;
        if (rep_kind.isAuto() && !sizing.isFixedSize()) return GridTemplateError.InvalidRepeatTrackList;
        list.repeat_tracks.push(sizing) catch return GridTemplateError.OutOfMemory;
        track_cnt += 1;
        list.repeat_line_names.push(parseMergedLineNamesSlot(*bcur, list)?) catch return GridTemplateError.OutOfMemory;
    }
    if (track_cnt == 0) return GridTemplateError.InvalidRepeatTrackList;
    return GridTrackEntry.repeat(rep_kind, tracks_start, track_cnt, lines_start, track_cnt + 1);
}

fn parseSubgridLineList(cur: *Cursor, list: *GridTemplateTrackList): void ! GridTemplateError {
    list.kind = .Subgrid;
    let seen_auto_fill = false;
    while (true) {
        cur.skipWsAndComments()?;
        if (cur.eof()) break;
        if (cur.peek() == '[') {
            const start_idx: u32 = @intCast(list.name_spans.len);
            let cnt: u32 = 0;
            parseBracketLineNames(cur, list, *cnt)?;
            list.subgrid.items.push(GridSubgridItem{
                kind: .LineNames, line_names: GridLineNames{ start: start_idx, len: cnt },
            }) catch return GridTemplateError.OutOfMemory;
            continue;
        }
        const sp = splitRepeatCall(scanTrackToken(cur)?) ?? return GridTemplateError.InvalidSubgridSyntax;
        let rep_kind = GridRepeatKind.fixed(1);
        if (eqlIgnoreCaseAscii(sp.count, "auto-fill")) {
            if (seen_auto_fill) return GridTemplateError.MultipleAutoRepeatNotAllowed;
            seen_auto_fill = true;
            rep_kind = GridRepeatKind.autoFill();
        } else {
            rep_kind = GridRepeatKind.fixed(parsePositiveRepeatCount(sp.count) catch return GridTemplateError.InvalidSubgridSyntax);
        }
        const rep_start: u32 = @intCast(list.subgrid.repeat_lines.len);
        let rep_cnt: u32 = 0;
        let bcur = Cursor{ src: sp.body, pos: 0 };
        while (true) {
            bcur.skipWsAndComments()?;
            if (bcur.eof()) break;
            if (bcur.peek() != '[') return GridTemplateError.InvalidSubgridSyntax;
            const s_idx: u32 = @intCast(list.name_spans.len);
            let n_cnt: u32 = 0;
            parseBracketLineNames(*bcur, list, *n_cnt)?;
            list.subgrid.repeat_lines.push(GridLineNames{ start: s_idx, len: n_cnt }) catch return GridTemplateError.OutOfMemory;
            rep_cnt += 1;
        }
        if (rep_cnt == 0) return GridTemplateError.InvalidSubgridSyntax;
        list.subgrid.items.push(GridSubgridItem{
            kind: .Repeat, repeat_kind: rep_kind, repeat_lines_start: rep_start, repeat_lines_len: rep_cnt,
        }) catch return GridTemplateError.OutOfMemory;
    }
}

// ============================================================================
// 5. Public Track List Parsers & Serializer
// ============================================================================

/// Parses CSS `grid-template-columns` or `grid-template-rows` into a typed `GridTemplateTrackList`.
pub fn parseGridTemplateTracks(alloc: std.mem.Allocator, input: []const u8): GridTemplateTrackList ! GridTemplateError {
    let out = GridTemplateTrackList.init(alloc);
    let cur = Cursor{ src: input, pos: 0 };
    cur.skipWsAndComments()?;
    if (cur.eof()) return GridTemplateError.EmptyInput;

    if (cur.peek() != '[') {
        const saved = cur.pos;
        const first_tok = scanTrackToken(*cur)?;
        if (eqlIgnoreCaseAscii(first_tok, "none")) {
            cur.skipWsAndComments()?;
            if (!cur.eof()) return GridTemplateError.TrailingTokens;
            out.kind = .None;
            return out;
        }
        if (eqlIgnoreCaseAscii(first_tok, "subgrid")) { parseSubgridLineList(*cur, *out)?; return out; }
        cur.pos = saved;
    }

    out.kind = .Explicit;
    let seen_auto_repeat = false;
    out.line_names.push(parseMergedLineNamesSlot(*cur, *out)?) catch return GridTemplateError.OutOfMemory;

    while (true) {
        cur.skipWsAndComments()?;
        if (cur.eof()) break;
        const tok = scanTrackToken(*cur)?;
        if (startsWithIgnoreCaseAscii(tok, "repeat(")) {
            out.entries.push(parseRepeatEntry(tok, *out, *seen_auto_repeat)?) catch return GridTemplateError.OutOfMemory;
        } else {
            out.entries.push(GridTrackEntry.track(parseTrackSizingFuncToken(tok, *out.text_pool)?)) catch return GridTemplateError.OutOfMemory;
        }
        out.line_names.push(parseMergedLineNamesSlot(*cur, *out)?) catch return GridTemplateError.OutOfMemory;
    }
    if (out.entries.len == 0) return GridTemplateError.InvalidTrackSizing;
    return out;
}

/// Parses CSS `grid-auto-columns` or `grid-auto-rows` (`<track-size>+`).
pub fn parseGridAutoTracks(alloc: std.mem.Allocator, input: []const u8): GridTemplateTrackList ! GridTemplateError {
    let out = GridTemplateTrackList.init(alloc);
    let cur = Cursor{ src: input, pos: 0 };
    cur.skipWsAndComments()?;
    if (cur.eof()) return GridTemplateError.EmptyInput;

    out.kind = .Explicit;
    out.line_names.push(GridLineNames{}) catch return GridTemplateError.OutOfMemory;
    while (true) {
        cur.skipWsAndComments()?;
        if (cur.eof()) break;
        if (cur.peek() == '[') return GridTemplateError.UnexpectedToken;
        const tok = scanTrackToken(*cur)?;
        if (eqlIgnoreCaseAscii(tok, "none") || eqlIgnoreCaseAscii(tok, "subgrid") || startsWithIgnoreCaseAscii(tok, "repeat(")) {
            return GridTemplateError.InvalidTrackSizing;
        }
        out.entries.push(GridTrackEntry.track(parseTrackSizingFuncToken(tok, *out.text_pool)?)) catch return GridTemplateError.OutOfMemory;
        out.line_names.push(GridLineNames{}) catch return GridTemplateError.OutOfMemory;
    }
    if (out.entries.len == 0) return GridTemplateError.EmptyInput;
    return out;
}

fn appendBreadth(out: *OwnedBytes, b: GridTrackBreadth, pool: []const u8): void ! GridTemplateError {
    switch (b.unit) {
        .Auto => putStr(out, "auto")?,
        .MinContent => putStr(out, "min-content")?,
        .MaxContent => putStr(out, "max-content")?,
        .Calc => putStr(out, b.calcSlice(pool))?,
        .Px, .Percent, .Fr, .Em, .Rem, .Vw, .Vh => {
            let buf: [64]u8 = [0; 64];
            const fs = std.fmt.bufPrint(&buf, "{d}", .{if (b.value == 0.0) 0.0 else b.value}) catch return GridTemplateError.InvalidNumber;
            putStr(out, fs)?;
            putStr(out, b.unit.asStr())?;
        },
    }
}

fn appendSizingFunc(out: *OwnedBytes, sf: GridTrackSizingFunc, pool: []const u8): void ! GridTemplateError {
    switch (sf.kind) {
        .Single => appendBreadth(out, sf.breadth, pool)?,
        .MinMax => {
            putStr(out, "minmax(")?; appendBreadth(out, sf.breadth, pool)?;
            putStr(out, ", ")?; appendBreadth(out, sf.max_breadth, pool)?; putByte(out, ')')?;
        },
        .FitContent => { putStr(out, "fit-content(")?; appendBreadth(out, sf.breadth, pool)?; putByte(out, ')')?; },
    }
}

fn appendLineNamesBlock(out: *OwnedBytes, list: &GridTemplateTrackList, ln: GridLineNames, emit_empty: bool): void ! GridTemplateError {
    if (ln.len == 0 && !emit_empty) return;
    putByte(out, '[')?;
    let i: usize = 0;
    while (i < @as(usize, ln.len)) : (i += 1) {
        if (i > 0) putByte(out, ' ')?;
        putStr(out, list.lineNameAt(ln, i))?;
    }
    putByte(out, ']')?;
}

fn appendRepeatKind(out: *OwnedBytes, rk: GridRepeatKind): void ! GridTemplateError {
    switch (rk.mode) {
        .AutoFill => putStr(out, "auto-fill")?,
        .AutoFit => putStr(out, "auto-fit")?,
        .Fixed => putU32(out, rk.count)?,
    }
}

/// Serializes a `GridTemplateTrackList` back into canonical CSS syntax.
pub fn serializeGridTemplateTracks(alloc: std.mem.Allocator, list: &GridTemplateTrackList): OwnedBytes ! GridTemplateError {
    let out = OwnedBytes.init(alloc);
    const pool = list.text_pool.asSlice();

    switch (list.kind) {
        .None => { putStr(*out, "none")?; return out; },
        .Subgrid => {
            putStr(*out, "subgrid")?;
            let i: usize = 0;
            while (i < list.subgrid.items.len) : (i += 1) {
                const it = list.subgrid.items.items[i];
                putByte(*out, ' ')?;
                if (it.kind == .LineNames) {
                    appendLineNamesBlock(*out, list, it.line_names, true)?;
                } else {
                    putStr(*out, "repeat(")?; appendRepeatKind(*out, it.repeat_kind)?; putStr(*out, ", ")?;
                    const rlines = list.subgrid.repeatLinesOf(it);
                    let r: usize = 0;
                    while (r < rlines.len) : (r += 1) {
                        if (r > 0) putByte(*out, ' ')?;
                        appendLineNamesBlock(*out, list, rlines[r], true)?;
                    }
                    putByte(*out, ')')?;
                }
            }
            return out;
        },
        .Explicit => {
            if (!list.lineSlotAt(0).isEmpty()) appendLineNamesBlock(*out, list, list.lineSlotAt(0), false)?;
            let i: usize = 0;
            while (i < list.entries.len) : (i += 1) {
                const entry = list.entries.items[i];
                if (out.len > 0 && out.items[out.len - 1] != ' ') putByte(*out, ' ')?;
                if (entry.kind == .Track) {
                    appendSizingFunc(*out, entry.sizing, pool)?;
                } else {
                    putStr(*out, "repeat(")?; appendRepeatKind(*out, entry.repeat_kind)?; putStr(*out, ", ")?;
                    const rtracks = list.repeatTracksOf(entry);
                    const rlines = list.repeatLineNamesOf(entry);
                    let need_sp = false;
                    if (rlines.len > 0 && !rlines[0].isEmpty()) { appendLineNamesBlock(*out, list, rlines[0], false)?; need_sp = true; }
                    let rt: usize = 0;
                    while (rt < rtracks.len) : (rt += 1) {
                        if (need_sp) putByte(*out, ' ')?;
                        appendSizingFunc(*out, rtracks[rt], pool)?;
                        need_sp = true;
                        if (rt + 1 < rlines.len && !rlines[rt + 1].isEmpty()) {
                            putByte(*out, ' ')?; appendLineNamesBlock(*out, list, rlines[rt + 1], false)?;
                        }
                    }
                    putByte(*out, ')')?;
                }
                if (!list.lineSlotAt(i + 1).isEmpty()) { putByte(*out, ' ')?; appendLineNamesBlock(*out, list, list.lineSlotAt(i + 1), false)?; }
            }
            return out;
        },
    }
}

// ============================================================================
// 6. `grid-template-areas` Parser & Solid Rectangle Validator
// ============================================================================

struct AreaAccum { name_off: u32, name_len: u32, min_r: u32, max_r: u32, min_c: u32, max_c: u32, cell_count: u64 }

/// Parses CSS `grid-template-areas` (`none` or quoted row strings), validating consistent column
/// counts and contiguous solid rectangles (`NonRectangularArea`). Ignores `.` / `...` null cells.
pub fn parseGridTemplateAreas(alloc: std.mem.Allocator, input: []const u8): GridTemplateAreas ! GridTemplateError {
    let out = GridTemplateAreas.init(alloc);
    let cur = Cursor{ src: input, pos: 0 };
    cur.skipWsAndComments()?;
    if (cur.eof()) return GridTemplateError.EmptyInput;

    if (cur.peek() != '"' && cur.peek() != '\'') {
        if (eqlIgnoreCaseAscii(scanTrackToken(*cur)?, "none")) {
            cur.skipWsAndComments()?;
            if (!cur.eof()) return GridTemplateError.TrailingTokens;
            return out;
        }
        return GridTemplateError.UnexpectedToken;
    }

    let accums = ManagedVec<AreaAccum>.init(alloc);
    let expected_cols: u32 = 0;
    let row_idx: u32 = 0;

    while (true) {
        cur.skipWsAndComments()?;
        if (cur.eof()) break;
        const quote = cur.peek();
        if (quote != '"' && quote != '\'') return GridTemplateError.UnexpectedToken;
        cur.pos += 1;
        const row_start = cur.pos;
        let closed = false;
        while (!cur.eof()) {
            const c = cur.src[cur.pos];
            if (c == quote) { closed = true; break; }
            if (c == '\n' || c == '\r') return GridTemplateError.UnclosedQuote;
            cur.pos += 1;
        }
        if (!closed) return GridTemplateError.UnclosedQuote;
        const row_str = cur.src[row_start..cur.pos];
        cur.pos += 1;

        let col_idx: u32 = 0;
        let p: usize = 0;
        while (p < row_str.len) {
            if (isAsciiSpace(row_str[p])) { p += 1; continue; }
            if (row_str[p] == '.') { while (p < row_str.len && row_str[p] == '.') : (p += 1) {} col_idx += 1; continue; }
            if (!isAreaNameByte(row_str[p])) return GridTemplateError.InvalidAreaName;
            const ns = p;
            while (p < row_str.len && isAreaNameByte(row_str[p])) : (p += 1) {}
            const name_tok = row_str[ns..p];

            let found_idx: usize? = null;
            let k: usize = 0;
            const pool_sl = out.text_pool.asSlice();
            while (k < accums.len) : (k += 1) {
                if (std.mem.eql(u8, (GridStrSpan{ off: accums.items[k].name_off, len: accums.items[k].name_len }).slice(pool_sl), name_tok)) {
                    found_idx = k; break;
                }
            }
            if (fi := found_idx) {
                if (row_idx < accums.items[fi].min_r) accums.items[fi].min_r = row_idx;
                if (row_idx > accums.items[fi].max_r) accums.items[fi].max_r = row_idx;
                if (col_idx < accums.items[fi].min_c) accums.items[fi].min_c = col_idx;
                if (col_idx > accums.items[fi].max_c) accums.items[fi].max_c = col_idx;
                accums.items[fi].cell_count += 1;
            } else {
                const sp = appendPoolSpan(*out.text_pool, name_tok)?;
                accums.push(AreaAccum{
                    name_off: sp.off, name_len: sp.len,
                    min_r: row_idx, max_r: row_idx, min_c: col_idx, max_c: col_idx, cell_count: 1,
                }) catch return GridTemplateError.OutOfMemory;
            }
            col_idx += 1;
        }
        if (col_idx == 0) return GridTemplateError.EmptyAreaRow;
        if (row_idx == 0) { expected_cols = col_idx; } else if (col_idx != expected_cols) { return GridTemplateError.InconsistentAreaColumns; }
        row_idx += 1;
    }
    if (row_idx == 0) return GridTemplateError.EmptyInput;

    const final_pool = out.text_pool.asSlice();
    let i: usize = 0;
    while (i < accums.len) : (i += 1) {
        const a = accums.items[i];
        if (a.cell_count != (@as(u64, a.max_r - a.min_r) + 1) * (@as(u64, a.max_c - a.min_c) + 1)) {
            return GridTemplateError.NonRectangularArea;
        }
        out.areas.push(GridAreaRect{
            name: (GridStrSpan{ off: a.name_off, len: a.name_len }).slice(final_pool),
            name_off: a.name_off, name_len: a.name_len,
            row_start: a.min_r + 1, row_end: a.max_r + 2, col_start: a.min_c + 1, col_end: a.max_c + 2,
        }) catch return GridTemplateError.OutOfMemory;
    }
    out.rows = row_idx;
    out.cols = expected_cols;
    return out;
}

// ============================================================================
// 7. Grid Placement Parsers (`grid-line`, `grid-column`/`row`, `grid-area`)
// ============================================================================

fn tryParseCssInteger(tok: []const u8): i32? {
    if (tok.len == 0) return null;
    let i: usize = if (tok[0] == '+' || tok[0] == '-') 1 else 0;
    if (i >= tok.len) return null;
    while (i < tok.len) : (i += 1) { if (!isAsciiDigit(tok[i])) return null; }
    return std.fmt.parseInt(i32, tok, 10) catch null;
}

/// Parses a single `<grid-line>` placement (`auto`, `<integer>`, `<custom-ident>`,
/// `<integer> && <custom-ident>`, `span && [<integer [1,∞]> || <custom-ident>]`).
pub fn parseGridLinePlacement(alloc: std.mem.Allocator, input: []const u8): GridLinePlacement ! GridTemplateError {
    let cur = Cursor{ src: input, pos: 0 };
    let tokens: [4][]const u8 = [""; 4];
    let tok_len: usize = 0;

    while (true) {
        cur.skipWsAndComments()?;
        if (cur.eof()) break;
        const start = cur.pos;
        while (!cur.eof()) {
            const c = cur.peek();
            if (isAsciiSpace(c)) break;
            if (c == '/' && cur.pos + 1 < cur.src.len && cur.src[cur.pos + 1] == '*') break;
            if (c == '/' || c == ',' || c == '[' || c == ']' || c == '(' || c == ')') return GridTemplateError.InvalidPlacement;
            cur.pos += 1;
        }
        if (cur.pos == start || tok_len >= 3) return GridTemplateError.InvalidPlacement;
        tokens[tok_len] = cur.src[start..cur.pos];
        tok_len += 1;
    }
    if (tok_len == 0) return GridTemplateError.EmptyInput;
    if (tok_len == 1 && eqlIgnoreCaseAscii(tokens[0], "auto")) return GridLinePlacement.initAuto(alloc);

    let has_span = false;
    let has_int = false;
    let int_val: i32 = 0;
    let has_ident = false;
    let ident_str: []const u8 = "";

    let i: usize = 0;
    while (i < tok_len) : (i += 1) {
        const t = tokens[i];
        if (eqlIgnoreCaseAscii(t, "auto")) return GridTemplateError.InvalidPlacement;
        if (eqlIgnoreCaseAscii(t, "span")) {
            if (has_span) return GridTemplateError.InvalidPlacement;
            has_span = true;
        } else if (v := tryParseCssInteger(t)) {
            if (has_int) return GridTemplateError.InvalidPlacement;
            has_int = true; int_val = v;
        } else if (isValidCustomIdent(t)) {
            if (has_ident) return GridTemplateError.InvalidPlacement;
            has_ident = true; ident_str = t;
        } else { return GridTemplateError.InvalidPlacement; }
    }

    if (has_span) {
        if (!has_int && !has_ident) return GridTemplateError.InvalidPlacement;
        let span_u: u32 = 1;
        if (has_int) { if (int_val <= 0) return GridTemplateError.InvalidSpanCount; span_u = @intCast(int_val); }
        return if (has_ident) GridLinePlacement.initSpanNamed(alloc, span_u, ident_str) else GridLinePlacement.initSpan(alloc, span_u);
    }
    if (has_int) {
        if (int_val == 0) return GridTemplateError.InvalidPlacement;
        return if (has_ident) GridLinePlacement.initNamed(alloc, ident_str, int_val) else GridLinePlacement.initLine(alloc, int_val);
    }
    return if (has_ident) GridLinePlacement.initNamed(alloc, ident_str, 0) else GridTemplateError.InvalidPlacement;
}

fn splitSlashSegments(input: []const u8, max_parts: usize, out_parts: *[4][]const u8): usize ! GridTemplateError {
    let count: usize = 0;
    let seg_start: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        if (i + 1 < input.len && input[i] == '/' && input[i + 1] == '*') { i = skipCssComment(input, i)?; continue; }
        if (input[i] == '/') {
            if (count + 1 >= max_parts) return GridTemplateError.InvalidPlacement;
            out_parts.*[count] = input[seg_start..i];
            count += 1; i += 1; seg_start = i;
            continue;
        }
        i += 1;
    }
    if (count >= max_parts) return GridTemplateError.InvalidPlacement;
    out_parts.*[count] = input[seg_start..];
    return count + 1;
}

/// Parses CSS `grid-column` or `grid-row` (`<grid-line> [ / <grid-line> ]?`).
pub fn parseGridTrackPlacementPair(alloc: std.mem.Allocator, input: []const u8): GridTrackPlacementPair ! GridTemplateError {
    if (trimAscii(input).len == 0) return GridTemplateError.EmptyInput;
    let parts: [4][]const u8 = [""; 4];
    const n = splitSlashSegments(input, 2, *parts)?;
    let start_p = parseGridLinePlacement(alloc, parts[0])?;

    if (n == 2) {
        let end_p = parseGridLinePlacement(alloc, parts[1])?;
        return GridTrackPlacementPair{ start: move start_p, end: move end_p };
    } else if (start_p.isBareCustomIdent()) {
        let end_p = start_p.clone(alloc)?;
        return GridTrackPlacementPair{ start: move start_p, end: move end_p };
    } else {
        return GridTrackPlacementPair{ start: move start_p, end: GridLinePlacement.initAuto(alloc) };
    }
}

/// Parses CSS `grid-area` shorthand (`<grid-line> [ / <grid-line> ]{0,3}`) per CSS Grid §8.4.
pub fn parseGridAreaShorthand(alloc: std.mem.Allocator, input: []const u8): GridAreaShorthand ! GridTemplateError {
    if (trimAscii(input).len == 0) return GridTemplateError.EmptyInput;
    let parts: [4][]const u8 = [""; 4];
    const n = splitSlashSegments(input, 4, *parts) catch return GridTemplateError.InvalidGridAreaShorthand;
    let p0 = parseGridLinePlacement(alloc, parts[0])?;

    if (n == 1) {
        if (p0.isBareCustomIdent()) {
            let cs = p0.clone(alloc)?; let re = p0.clone(alloc)?; let ce = p0.clone(alloc)?;
            return GridAreaShorthand{ row_start: move p0, col_start: move cs, row_end: move re, col_end: move ce };
        } else {
            return GridAreaShorthand{
                row_start: move p0, col_start: GridLinePlacement.initAuto(alloc),
                row_end: GridLinePlacement.initAuto(alloc), col_end: GridLinePlacement.initAuto(alloc),
            };
        }
    } else if (n == 2) {
        let p1 = parseGridLinePlacement(alloc, parts[1])?;
        let re = if (p0.isBareCustomIdent()) p0.clone(alloc)? else GridLinePlacement.initAuto(alloc);
        let ce = if (p1.isBareCustomIdent()) p1.clone(alloc)? else GridLinePlacement.initAuto(alloc);
        return GridAreaShorthand{ row_start: move p0, col_start: move p1, row_end: move re, col_end: move ce };
    } else if (n == 3) {
        let p1 = parseGridLinePlacement(alloc, parts[1])?;
        let p2 = parseGridLinePlacement(alloc, parts[2])?;
        let ce = if (p1.isBareCustomIdent()) p1.clone(alloc)? else GridLinePlacement.initAuto(alloc);
        return GridAreaShorthand{ row_start: move p0, col_start: move p1, row_end: move p2, col_end: move ce };
    } else {
        let p1 = parseGridLinePlacement(alloc, parts[1])?;
        let p2 = parseGridLinePlacement(alloc, parts[2])?;
        let p3 = parseGridLinePlacement(alloc, parts[3])?;
        return GridAreaShorthand{ row_start: move p0, col_start: move p1, row_end: move p2, col_end: move p3 };
    }
}
