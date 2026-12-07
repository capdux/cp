// SourceMap: line/column/UTF-8 mapping, multiline annotation layout, and patch splicing.
// Ported 1:1 from annotate-snippets/src/renderer/source_map.rs.

const std = @import("std");
import { Span, Annotation, AnnotationKind, Patch } from "./snippet.cp";
import {
    Loc,
    LineAnnotation,
    LineAnnotationType,
    decodeUtf8At,
    charCount,
    nthCharByteIndex,
    charWidth,
    numOverlap,
    trimWhitespace,
} from "./graphics_types.cp";

fn satSubUsize(a: usize, b: usize): usize {
    if (a > b) return a - b;
    return 0;
}

fn minUsize(a: usize, b: usize): usize {
    if (a < b) return a;
    return b;
}

fn maxUsize(a: usize, b: usize): usize {
    if (a > b) return a;
    return b;
}

/// Line ending classification for byte-offset tracking.
pub enum EndLine {
    Eof,
    Lf,
    Crlf,

    /// Number of bytes occupied by this line ending.
    pub fn byteLen(): usize {
        switch (_) {
            .Eof => return 0,
            .Lf => return 1,
            .Crlf => return 2,
        }
    }
}

/// Metadata for a single line within a `SourceMap`.
pub struct LineInfo {
    pub line: []const u8,
    pub line_index: usize,
    pub start_byte: usize,
    pub end_byte: usize,
    pub end_line_size: usize,
}

/// A source line paired with all `LineAnnotation`s attached to it.
pub struct AnnotatedLineInfo {
    pub line: []const u8,
    pub line_index: usize,
    pub annotations: std.ArrayList(LineAnnotation),
    pub keep: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.annotations.deinit(alloc);
    }
}

/// Pair of start and end `Loc` values returned by `SourceMap.spanToLocations`.
pub struct LocPair {
    pub start: Loc,
    pub end: Loc,
}

/// Result of `SourceMap.annotatedLines`.
pub struct AnnotatedLinesResult {
    pub max_depth: usize,
    pub lines: std.ArrayList(AnnotatedLineInfo),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.lines.items.len) {
            _.lines.items[i].deinit(alloc);
        }
        _.lines.deinit(alloc);
    }
}

/// Intermediate representation of a span crossing multiple source lines.
pub struct MultilineAnnotation {
    pub depth: usize,
    pub start: Loc,
    pub end: Loc,
    pub kind: AnnotationKind,
    pub label: ([]const u8)?,
    pub overlaps_exactly: bool,
    pub highlight_source: bool,

    pub fn increaseDepth(*_) {
        _.depth += 1;
    }

    /// Compare two `MultilineAnnotation`s considering only their start/end `Loc`s.
    pub fn sameSpan(other: MultilineAnnotation): bool {
        return _.start.equals(other.start) && _.end.equals(other.end);
    }

    pub fn asStart(): LineAnnotation {
        return LineAnnotation {
            start: _.start,
            end: Loc {
                line: _.start.line,
                char_col: _.start.char_col + 1,
                display: _.start.display + 1,
                byte: _.start.byte + 1,
            },
            kind: _.kind,
            label: null,
            annotation_type: LineAnnotationType { .MultilineStart = _.depth },
            highlight_source: _.highlight_source,
        };
    }

    pub fn asEnd(): LineAnnotation {
        return LineAnnotation {
            start: Loc {
                line: _.end.line,
                char_col: satSubUsize(_.end.char_col, 1),
                display: satSubUsize(_.end.display, 1),
                byte: satSubUsize(_.end.byte, 1),
            },
            end: _.end,
            kind: _.kind,
            label: _.label,
            annotation_type: LineAnnotationType { .MultilineEnd = _.depth },
            highlight_source: _.highlight_source,
        };
    }

    pub fn asLine(): LineAnnotation {
        return LineAnnotation {
            start: Loc.zero(),
            end: Loc.zero(),
            kind: _.kind,
            label: null,
            annotation_type: LineAnnotationType { .MultilineLine = _.depth },
            highlight_source: _.highlight_source,
        };
    }
}

/// Character span within a single output line of a structured suggestion.
pub struct SubstitutionHighlight {
    pub start: usize,
    pub end: usize,
}

/// Classification of a `TrimmedPatch` edit operation.
pub enum PatchKind {
    Insertion,
    Deletion,
    Replacement,
}

/// Result of `asSubstr`: prefix length, trimmed middle slice, suffix length.
pub struct AsSubstrResult {
    pub prefix: usize,
    pub substr: []const u8,
    pub suffix: usize,
}

/// Detect when a suggestion is a superset of `original` (prefix, suffix, or sandwiched).
/// Returns `(prefix_bytes, trimmed_suggestion, suffix_bytes)` if matched, else `null`.
pub fn asSubstr(original: []const u8, suggestion: []const u8): AsSubstrResult? {
    if (std.mem.startsWith(u8, suggestion, original)) {
        return AsSubstrResult {
            prefix: original.len,
            substr: suggestion[original.len..],
            suffix: 0,
        };
    }
    if (std.mem.endsWith(u8, suggestion, original)) {
        return AsSubstrResult {
            prefix: 0,
            substr: suggestion[0 .. suggestion.len - original.len],
            suffix: original.len,
        };
    }

    // Walk matching UTF-8 codepoints from the start to find common prefix byte length.
    let common_prefix: usize = 0;
    let pos_o: usize = 0;
    let pos_s: usize = 0;
    while (pos_o < original.len && pos_s < suggestion.len) {
        const d_o = decodeUtf8At(original, pos_o);
        const d_s = decodeUtf8At(suggestion, pos_s);
        if (d_o.cp != d_s.cp) break;
        common_prefix += d_o.len;
        pos_o += d_o.len;
        pos_s += d_s.len;
    }

    const rem_orig = original[common_prefix..];
    const rem_sugg = suggestion[common_prefix..];
    if (std.mem.endsWith(u8, rem_sugg, rem_orig)) {
        const common_suffix = rem_orig.len;
        return AsSubstrResult {
            prefix: common_prefix,
            substr: rem_sugg[0 .. rem_sugg.len - common_suffix],
            suffix: common_suffix,
        };
    }
    return null;
}

/// A `Patch` normalized to trim unchanged common prefixes/suffixes and classified by `PatchKind`.
pub struct TrimmedPatch {
    pub original_span: Span,
    pub span: Span,
    pub replacement: []const u8,
    pub owned_replacement: ([]u8)?,
    pub kind: PatchKind?,

    /// Construct a `TrimmedPatch` from `patch` and full `source_text`.
    pub static fn init(alloc: std.mem.Allocator, patch: Patch, source_text: []const u8): TrimmedPatch! {
        let span = patch.span;
        let replacement = patch.replacement;
        let owned: ([]u8)? = null;
        const original_span = span;

        if (replacement.len > 0 && span.start <= span.end && span.end <= source_text.len) {
            const snippet = source_text[span.start..span.end];
            if (res := asSubstr(snippet, replacement)) {
                span = Span.init(
                    span.start + res.prefix,
                    satSubUsize(span.end, res.suffix),
                );
                const duped = try alloc.dupe(u8, res.substr);
                owned = duped;
                replacement = duped;
            }
        }

        let replaces_meaningful = false;
        if (span.start <= span.end && span.end <= source_text.len) {
            const sn = source_text[span.start..span.end];
            replaces_meaningful = trimWhitespace(sn).len > 0;
        } else {
            replaces_meaningful = !span.isEmpty();
        }

        let kind: PatchKind? = null;
        if (replacement.len > 0 && !replaces_meaningful) {
            kind = PatchKind.Insertion;
        } else if (trimWhitespace(replacement).len == 0 && replaces_meaningful) {
            kind = PatchKind.Deletion;
        } else if (replacement.len > 0 && replaces_meaningful) {
            kind = PatchKind.Replacement;
        }

        return TrimmedPatch {
            original_span: original_span,
            span: span,
            replacement: replacement,
            owned_replacement: owned,
            kind: kind,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (buf := _.owned_replacement) {
            alloc.free(buf);
            _.owned_replacement = null;
        }
    }

    /// Returns `true` if this patch destructively overwrites source text
    /// (i.e. replacement is not a superset of the original trimmed text).
    pub fn isDestructiveReplacement(sm: SourceMap): bool {
        const k = _.kind orelse return false;
        if (k != PatchKind.Replacement) return false;
        if (s := sm.spanToSnippet(_.span)) {
            return asSubstr(trimWhitespace(s), trimWhitespace(_.replacement)) == null;
        }
        return true;
    }
}

/// Output of `SourceMap.spliceLines`: post-substitution text plus highlight ranges.
pub struct SplicedLines {
    pub complete: []u8,
    pub patches: std.ArrayList(TrimmedPatch),
    pub highlights: std.ArrayList(std.ArrayList(SubstitutionHighlight)),
    pub replaced_highlights: std.ArrayList(std.ArrayList(SubstitutionHighlight)),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.complete);
        for (i of 0.._.patches.items.len) {
            _.patches.items[i].deinit(alloc);
        }
        _.patches.deinit(alloc);
        for (i of 0.._.highlights.items.len) {
            _.highlights.items[i].deinit(alloc);
        }
        _.highlights.deinit(alloc);
        for (i of 0.._.replaced_highlights.items.len) {
            _.replaced_highlights.items[i].deinit(alloc);
        }
        _.replaced_highlights.deinit(alloc);
    }
}

/// Returns `true` if line `s` is considered meaningful content for multiline elision
/// (excludes blank lines, single delimiters, and non-doc `//` comments).
fn isMeaningfulMultilineLine(s: []const u8): bool {
    const t = trimWhitespace(s);
    if (std.mem.startsWith(u8, t, "//") &&
        !std.mem.startsWith(u8, t, "///") &&
        !std.mem.startsWith(u8, t, "//!"))
    {
        return false;
    }
    if (t.len == 0) return false;
    if (t.len == 1) {
        const c = t[0];
        if (c == '{' || c == '}' || c == '(' || c == ')' || c == '[' || c == ']') {
            return false;
        }
    }
    return true;
}

/// Push slice of `line_opt` between character index `lo.char_col` and optional `hi_opt.char_col`.
fn pushTrailing(
    alloc: std.mem.Allocator,
    buf: *std.ArrayList(u8),
    line_opt: ([]const u8)?,
    lo: Loc,
    hi_opt: Loc?,
): void! {
    const line = line_opt orelse return;
    if (lo_byte := nthCharByteIndex(line, lo.char_col)) {
        if (hi_loc := hi_opt) {
            if (hi_byte := nthCharByteIndex(line, hi_loc.char_col)) {
                if (hi_byte > lo_byte) {
                    try buf.appendSlice(alloc, line[lo_byte..hi_byte]);
                }
            } else {
                try buf.appendSlice(alloc, line[lo_byte..]);
            }
        } else {
            try buf.appendSlice(alloc, line[lo_byte..]);
        }
    }
    if (hi_opt == null) {
        try buf.append(alloc, '\n');
    }
}

/// Measure first-line replacement width where `\t` counts as 4 and every other char counts as 1.
fn replacementSegmentWidth(seg: []const u8): usize {
    let total: usize = 0;
    let pos: usize = 0;
    while (pos < seg.len) {
        const d = decodeUtf8At(seg, pos);
        if (d.cp == '\t') {
            total += 4;
        } else {
            total += 1;
        }
        pos += d.len;
    }
    return total;
}

/// Maps byte spans in a source string to 1-based line numbers, 0-based character/display columns,
/// folded `AnnotatedLineInfo` lists, and spliced suggestion diffs.
pub struct SourceMap {
    pub alloc: std.mem.Allocator,
    pub lines: std.ArrayList(LineInfo),
    pub source_text: []const u8,

    /// Build a `SourceMap` indexing every line of `source_text` starting at 1-based `line_start`.
    pub static fn init(alloc: std.mem.Allocator, source_text: []const u8, line_start: usize): SourceMap! {
        let lines: std.ArrayList(LineInfo) = .empty;
        errdefer lines.deinit(alloc);

        if (source_text.len == 0) {
            try lines.append(alloc, LineInfo {
                line: "",
                line_index: line_start,
                start_byte: 0,
                end_byte: 0,
                end_line_size: 0,
            });
            return SourceMap {
                alloc: alloc,
                lines: lines,
                source_text: source_text,
            };
        }

        let current_index: usize = 0;
        let idx: usize = 0;
        let rest = source_text;
        while (rest.len > 0) {
            let line_slice: []const u8 = rest;
            let end_line = EndLine.Eof;
            if (nl := std.mem.indexOfScalar(u8, rest, '\n')) {
                if (nl > 0 && rest[nl - 1] == '\r') {
                    line_slice = rest[0 .. nl - 1];
                    end_line = EndLine.Crlf;
                } else {
                    line_slice = rest[0..nl];
                    end_line = EndLine.Lf;
                }
                rest = rest[nl + 1 ..];
            } else {
                line_slice = rest;
                end_line = EndLine.Eof;
                rest = "";
            }

            const line_len = line_slice.len;
            const end_line_size = end_line.byteLen();
            try lines.append(alloc, LineInfo {
                line: line_slice,
                line_index: line_start + idx,
                start_byte: current_index,
                end_byte: current_index + line_len + end_line_size,
                end_line_size: end_line_size,
            });
            current_index += line_len + end_line_size;
            idx += 1;
        }

        return SourceMap {
            alloc: alloc,
            lines: lines,
            source_text: source_text,
        };
    }

    pub fn deinit(*_) {
        _.lines.deinit(_.alloc);
    }

    /// Look up the source line text for 1-based `line_idx`.
    pub fn getLine(line_idx: usize): ([]const u8)? {
        for (i of 0.._.lines.items.len) {
            if (_.lines.items[i].line_index == line_idx) {
                return _.lines.items[i].line;
            }
        }
        return null;
    }

    /// Return the `LineInfo` containing `byte_offset` (or the last line as fallback).
    fn findLineInfo(byte_offset: usize): LineInfo {
        for (i of 0.._.lines.items.len) {
            const info = _.lines.items[i];
            if (byte_offset >= info.start_byte && byte_offset < info.end_byte) {
                return info;
            }
        }
        return _.lines.items[_.lines.items.len - 1];
    }

    /// Convert a byte `Span` into `(start_loc, end_loc)` with line, char, display, and byte offsets.
    pub fn spanToLocations(span: Span): LocPair {
        const start_info = _.findLineInfo(span.start);
        const start_rel = satSubUsize(span.start, start_info.start_byte);
        const start_clamped = minUsize(start_rel, start_info.line.len);
        let start_char_pos: usize = 0;
        let start_display_pos: usize = 0;
        let pos: usize = 0;
        while (pos < start_clamped) {
            const d = decodeUtf8At(start_info.line, pos);
            start_char_pos += 1;
            start_display_pos += charWidth(d.cp);
            pos += d.len;
        }
        if (satSubUsize(start_rel, start_info.line.len) > 0) {
            start_char_pos += 1;
        }
        const start_loc = Loc {
            line: start_info.line_index,
            char_col: start_char_pos,
            display: start_display_pos,
            byte: span.start,
        };

        if (span.start == span.end) {
            return LocPair { start: start_loc, end: start_loc };
        }

        const end_info = _.findLineInfo(span.end);
        const end_rel = satSubUsize(span.end, end_info.start_byte);
        const end_clamped = minUsize(end_rel, end_info.line.len);
        let end_char_pos: usize = 0;
        let end_display_pos: usize = 0;
        pos = 0;
        while (pos < end_clamped) {
            const d = decodeUtf8At(end_info.line, pos);
            end_char_pos += 1;
            end_display_pos += charWidth(d.cp);
            pos += d.len;
        }

        let end_loc = Loc {
            line: end_info.line_index,
            char_col: end_char_pos,
            display: end_display_pos,
            byte: span.end,
        };
        if (start_loc.line != end_loc.line &&
            end_loc.byte > satSubUsize(end_info.end_byte, end_info.end_line_size))
        {
            end_loc.char_col += 1;
            end_loc.display += 1;
        }

        return LocPair { start: start_loc, end: end_loc };
    }

    /// Return the slice of `source_text` covered by `span`, or `null` if out of bounds.
    pub fn spanToSnippet(span: Span): ([]const u8)? {
        if (span.start <= span.end && span.end <= _.source_text.len) {
            return _.source_text[span.start..span.end];
        }
        return null;
    }

    /// Collect all `LineInfo`s overlapping `span`.
    pub fn spanToLines(alloc: std.mem.Allocator, span: Span): std.ArrayList(LineInfo)! {
        let out: std.ArrayList(LineInfo) = .empty;
        errdefer out.deinit(alloc);

        for (i of 0.._.lines.items.len) {
            const info = _.lines.items[i];
            if (span.start >= info.end_byte) continue;
            if (span.end < info.start_byte) break;
            try out.append(alloc, info);
        }

        if (out.items.len == 0 && _.lines.items.len > 0) {
            try out.append(alloc, _.lines.items[_.lines.items.len - 1]);
        }
        return out;
    }

    fn addAnnotationToFile(
        alloc: std.mem.Allocator,
        annotated_line_infos: *std.ArrayList(AnnotatedLineInfo),
        line_index: usize,
        line_ann: LineAnnotation,
    ): void! {
        for (i of 0..annotated_line_infos.items.len) {
            if (annotated_line_infos.items[i].line_index == line_index) {
                try annotated_line_infos.items[i].annotations.append(alloc, line_ann);
                return;
            }
        }
        const line_text = _.getLine(line_index) orelse "";
        let anns: std.ArrayList(LineAnnotation) = .empty;
        try anns.append(alloc, line_ann);
        try annotated_line_infos.append(alloc, AnnotatedLineInfo {
            line: line_text,
            line_index: line_index,
            annotations: anns,
            keep: false,
        });
        sortAnnotatedLinesByIndex(annotated_line_infos.items);
    }

    fn keepLine(
        alloc: std.mem.Allocator,
        annotated_line_infos: *std.ArrayList(AnnotatedLineInfo),
        line_index: usize,
    ): void! {
        for (i of 0..annotated_line_infos.items.len) {
            if (annotated_line_infos.items[i].line_index == line_index) {
                annotated_line_infos.items[i].keep = true;
                return;
            }
        }
        const line_text = _.getLine(line_index) orelse "";
        try annotated_line_infos.append(alloc, AnnotatedLineInfo {
            line: line_text,
            line_index: line_index,
            annotations: .empty,
            keep: true,
        });
        sortAnnotatedLinesByIndex(annotated_line_infos.items);
    }

    /// Compute `AnnotatedLineInfo`s and maximum multiline nesting depth for `annotations`.
    pub fn annotatedLines(
        alloc: std.mem.Allocator,
        annotations: []const Annotation,
        fold: bool,
    ): AnnotatedLinesResult! {
        let annotated_line_infos: std.ArrayList(AnnotatedLineInfo) = .empty;
        errdefer {
            for (i of 0..annotated_line_infos.items.len) {
                annotated_line_infos.items[i].deinit(alloc);
            }
            annotated_line_infos.deinit(alloc);
        }

        for (i of 0.._.lines.items.len) {
            const info = _.lines.items[i];
            try annotated_line_infos.append(alloc, AnnotatedLineInfo {
                line: info.line,
                line_index: info.line_index,
                annotations: .empty,
                keep: false,
            });
        }

        let multiline_annotations: std.ArrayList(MultilineAnnotation) = .empty;
        defer multiline_annotations.deinit(alloc);

        for (i of 0..annotations.len) {
            const ann = annotations[i];
            const locs = _.spanToLocations(ann.span);
            const lo = locs.start;
            let hi = locs.end;

            if (ann.kind == AnnotationKind.Visible) {
                let line_idx = lo.line;
                while (line_idx <= hi.line) {
                    try _.keepLine(alloc, &annotated_line_infos, line_idx);
                    line_idx += 1;
                }
                continue;
            }

            // Convert empty single-line spans (e.g. 6..6) to width 1 so a caret renders.
            if (lo.display == hi.display && lo.line == hi.line) {
                hi.display += 1;
            }

            if (lo.line == hi.line) {
                const line_ann = LineAnnotation {
                    start: lo,
                    end: hi,
                    kind: ann.kind,
                    label: ann.label,
                    annotation_type: LineAnnotationType.Singleline,
                    highlight_source: ann.highlight_source,
                };
                try _.addAnnotationToFile(alloc, &annotated_line_infos, lo.line, line_ann);
            } else {
                try multiline_annotations.append(alloc, MultilineAnnotation {
                    depth: 1,
                    start: lo,
                    end: hi,
                    kind: ann.kind,
                    label: ann.label,
                    overlaps_exactly: false,
                    highlight_source: ann.highlight_source,
                });
            }
        }

        // Sort multiline annotations by (start.line asc, end.line desc).
        sortMultilineAnnotations(multiline_annotations.items);

        let snapshot: std.ArrayList(MultilineAnnotation) = .empty;
        defer snapshot.deinit(alloc);
        try snapshot.appendSlice(alloc, multiline_annotations.items);

        let primary_starts: std.ArrayList(Loc) = .empty;
        defer primary_starts.deinit(alloc);
        let primary_ends: std.ArrayList(Loc) = .empty;
        defer primary_ends.deinit(alloc);

        for (outer_i of 0..snapshot.items.len) {
            const ann = snapshot.items[outer_i];
            if (ann.kind.isPrimary()) {
                try primary_starts.append(alloc, ann.start);
                try primary_ends.append(alloc, ann.end);
            }
            for (inner_i of 0..multiline_annotations.items.len) {
                let a = &multiline_annotations.items[inner_i];
                if (!ann.sameSpan(a.*) &&
                    numOverlap(ann.start.line, ann.end.line, a.start.line, a.end.line, true))
                {
                    a.increaseDepth();
                } else if (ann.sameSpan(a.*) && outer_i != inner_i) {
                    a.overlaps_exactly = true;
                } else {
                    for (p of 0..primary_starts.items.len) {
                        if (a.start.equals(primary_starts.items[p]) &&
                            a.end.equals(primary_ends.items[p]))
                        {
                            a.kind = AnnotationKind.Primary;
                            break;
                        }
                    }
                    break;
                }
            }
        }

        let max_depth: usize = 0;
        for (i of 0..multiline_annotations.items.len) {
            max_depth = maxUsize(max_depth, multiline_annotations.items[i].depth);
        }
        // Invert depth ordering to minimize line crossings in ASCII/Unicode art.
        for (i of 0..multiline_annotations.items.len) {
            multiline_annotations.items[i].depth = max_depth - multiline_annotations.items[i].depth + 1;
        }

        for (i of 0..multiline_annotations.items.len) {
            const ann = multiline_annotations.items[i];
            let end_ann = ann.asEnd();
            if (ann.overlaps_exactly) {
                end_ann.annotation_type = LineAnnotationType.Singleline;
            } else {
                try _.addAnnotationToFile(alloc, &annotated_line_infos, ann.start.line, ann.asStart());
                const middle = minUsize(ann.start.line + 4, ann.end.line);
                let until = ann.start.line;
                if (middle > ann.start.line) {
                    let probe = middle;
                    while (probe > ann.start.line) {
                        probe -= 1;
                        if (line_text := _.getLine(probe)) {
                            if (isMeaningfulMultilineLine(line_text)) {
                                until = probe + 1;
                                break;
                            }
                        }
                    }
                }
                let line_num = ann.start.line + 1;
                while (line_num < until) {
                    try _.addAnnotationToFile(alloc, &annotated_line_infos, line_num, ann.asLine());
                    line_num += 1;
                }
                const line_end = satSubUsize(ann.end.line, 1);
                let end_is_empty = false;
                if (s := _.getLine(line_end)) {
                    end_is_empty = !isMeaningfulMultilineLine(s);
                }
                if (middle < line_end && !end_is_empty) {
                    try _.addAnnotationToFile(alloc, &annotated_line_infos, line_end, ann.asLine());
                }
            }
            try _.addAnnotationToFile(alloc, &annotated_line_infos, end_ann.end.line, end_ann);
        }

        if (fold) {
            let write_idx: usize = 0;
            for (read_idx of 0..annotated_line_infos.items.len) {
                const keep_entry = annotated_line_infos.items[read_idx].annotations.items.len > 0 ||
                    annotated_line_infos.items[read_idx].keep;
                if (keep_entry) {
                    if (write_idx != read_idx) {
                        annotated_line_infos.items[write_idx] = annotated_line_infos.items[read_idx];
                    }
                    write_idx += 1;
                } else {
                    annotated_line_infos.items[read_idx].deinit(alloc);
                }
            }
            annotated_line_infos.items.len = write_idx;
        }

        return AnnotatedLinesResult {
            max_depth: max_depth,
            lines: annotated_line_infos,
        };
    }

    /// Splice a set of disjoint `Patch`es into the source text and compute highlight spans.
    pub fn spliceLines(
        alloc: std.mem.Allocator,
        patches_in: []const Patch,
        fold: bool,
    ): (SplicedLines?)! {
        let sorted_patches: std.ArrayList(Patch) = .empty;
        defer sorted_patches.deinit(alloc);
        try sorted_patches.appendSlice(alloc, patches_in);
        sortPatchesByStart(sorted_patches.items);

        const source_len = _.source_text.len;
        let lo: usize = 0;
        let hi: usize = source_len;
        if (fold) {
            if (sorted_patches.items.len == 0) return null;
            lo = sorted_patches.items[0].span.start;
            hi = sorted_patches.items[0].span.end;
            for (i of 1..sorted_patches.items.len) {
                lo = minUsize(lo, sorted_patches.items[i].span.start);
                hi = maxUsize(hi, sorted_patches.items[i].span.end);
            }
        }

        let lines = try _.spanToLines(alloc, Span.init(lo, hi));
        defer lines.deinit(alloc);
        const bounding = _.spanToLocations(Span.init(lo, hi));
        const bounding_lo = bounding.start;
        const bounding_hi = bounding.end;

        let trimmed_patches: std.ArrayList(TrimmedPatch) = .empty;
        errdefer {
            for (i of 0..trimmed_patches.items.len) trimmed_patches.items[i].deinit(alloc);
            trimmed_patches.deinit(alloc);
        }
        for (i of 0..sorted_patches.items.len) {
            const tp = try TrimmedPatch.init(alloc, sorted_patches.items[i], _.source_text);
            try trimmed_patches.append(alloc, tp);
        }

        let highlights: std.ArrayList(std.ArrayList(SubstitutionHighlight)) = .empty;
        errdefer {
            for (i of 0..highlights.items.len) highlights.items[i].deinit(alloc);
            highlights.deinit(alloc);
        }

        let prev_hi = bounding_lo;
        prev_hi.char_col = 0;
        let prev_line: ([]const u8)? = if (lines.items.len > 0) lines.items[0].line else null;
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(alloc);

        let line_highlight: std.ArrayList(SubstitutionHighlight) = .empty;
        errdefer line_highlight.deinit(alloc);

        let acc: isize = 0;
        for (i of 0..trimmed_patches.items.len) {
            const part = trimmed_patches.items[i];
            const cur = _.spanToLocations(part.span);
            const cur_lo = cur.start;
            const cur_hi = cur.end;

            if (prev_hi.line == cur_lo.line) {
                try pushTrailing(alloc, &buf, prev_line, prev_hi, cur_lo);
            } else {
                acc = 0;
                try highlights.append(alloc, line_highlight);
                line_highlight = .empty;
                try pushTrailing(alloc, &buf, prev_line, prev_hi, null);

                let idx = prev_hi.line + 1;
                while (idx < cur_lo.line) {
                    if (mid_line := _.getLine(idx)) {
                        try buf.appendSlice(alloc, mid_line);
                        try buf.append(alloc, '\n');
                        try highlights.append(alloc, line_highlight);
                        line_highlight = .empty;
                    }
                    idx += 1;
                }
                if (cur_line := _.getLine(cur_lo.line)) {
                    const end_b = nthCharByteIndex(cur_line, cur_lo.char_col) orelse cur_line.len;
                    try buf.appendSlice(alloc, cur_line[0..end_b]);
                }
            }

            // Measure first segment of replacement (up to first '\n').
            const first_nl = std.mem.indexOfScalar(u8, part.replacement, '\n');
            let first_seg: []const u8 = part.replacement;
            if (nl := first_nl) {
                first_seg = part.replacement[0..nl];
            }
            const seg_len: isize = @intCast(replacementSegmentWidth(first_seg));
            const start_signed: isize = @as(isize, @intCast(cur_lo.char_col)) + acc;
            const end_signed: isize = start_signed + seg_len;
            try line_highlight.append(alloc, SubstitutionHighlight {
                start: if (start_signed > 0) @intCast(start_signed) else 0,
                end: if (end_signed > 0) @intCast(end_signed) else 0,
            });
            try buf.appendSlice(alloc, part.replacement);

            acc += seg_len - (@as(isize, @intCast(cur_hi.char_col)) - @as(isize, @intCast(cur_lo.char_col)));
            prev_hi = cur_hi;
            prev_line = _.getLine(prev_hi.line);

            if (nl_pos := first_nl) {
                let rem = part.replacement[nl_pos + 1 ..];
                while (true) {
                    acc = 0;
                    try highlights.append(alloc, line_highlight);
                    line_highlight = .empty;
                    const next_nl = std.mem.indexOfScalar(u8, rem, '\n');
                    let seg: []const u8 = rem;
                    if (p := next_nl) {
                        seg = rem[0..p];
                    }
                    const end_col = replacementSegmentWidth(seg);
                    try line_highlight.append(alloc, SubstitutionHighlight {
                        start: 0,
                        end: end_col,
                    });
                    if (p := next_nl) {
                        rem = rem[p + 1 ..];
                    } else {
                        break;
                    }
                }
            }
        }

        try highlights.append(alloc, line_highlight);
        line_highlight = .empty;

        if (fold) {
            if (buf.items.len == 0 || buf.items[buf.items.len - 1] != '\n') {
                try pushTrailing(alloc, &buf, prev_line, prev_hi, null);
            }
        } else {
            if (tail := _.spanToSnippet(Span.init(prev_hi.byte, source_len))) {
                try buf.appendSlice(alloc, tail);
                for (k of 0..tail.len) {
                    if (tail[k] == '\n') {
                        try highlights.append(alloc, .empty);
                    }
                }
            }
        }

        while (buf.items.len > 0 && buf.items[buf.items.len - 1] == '\n') {
            buf.items.len -= 1;
        }

        const line_count = satSubUsize(bounding_hi.line, bounding_lo.line) + 1;
        let replaced_highlights: std.ArrayList(std.ArrayList(SubstitutionHighlight)) = .empty;
        errdefer {
            for (i of 0..replaced_highlights.items.len) replaced_highlights.items[i].deinit(alloc);
            replaced_highlights.deinit(alloc);
        }
        for (i of 0..line_count) {
            * = i;
            try replaced_highlights.append(alloc, .empty);
        }

        for (i of 0..trimmed_patches.items.len) {
            const part = trimmed_patches.items[i];
            const cur = _.spanToLocations(part.span);
            const cur_lo = cur.start;
            const cur_hi = cur.end;
            let ln = cur_lo.line;
            while (ln <= cur_hi.line) {
                const s_col = if (ln == cur_lo.line) cur_lo.char_col else 0;
                const e_col = if (ln == cur_hi.line)
                    cur_hi.char_col
                else
                    charCount(_.getLine(ln) orelse "");
                const rel = satSubUsize(ln, bounding_lo.line);
                if (rel < replaced_highlights.items.len) {
                    try replaced_highlights.items[rel].append(alloc, SubstitutionHighlight {
                        start: s_col,
                        end: e_col,
                    });
                }
                ln += 1;
            }
        }

        let any_highlight = false;
        for (i of 0..highlights.items.len) {
            if (highlights.items[i].items.len > 0) {
                any_highlight = true;
                break;
            }
        }
        if (!any_highlight) {
            buf.deinit(alloc);
            for (i of 0..trimmed_patches.items.len) trimmed_patches.items[i].deinit(alloc);
            trimmed_patches.deinit(alloc);
            for (i of 0..highlights.items.len) highlights.items[i].deinit(alloc);
            highlights.deinit(alloc);
            for (i of 0..replaced_highlights.items.len) replaced_highlights.items[i].deinit(alloc);
            replaced_highlights.deinit(alloc);
            return null;
        }

        const complete_owned = try buf.toOwnedSlice(alloc);
        return SplicedLines {
            complete: complete_owned,
            patches: trimmed_patches,
            highlights: highlights,
            replaced_highlights: replaced_highlights,
        };
    }
}

/// Stable insertion sort of `AnnotatedLineInfo` by ascending `line_index`.
fn sortAnnotatedLinesByIndex(items: []AnnotatedLineInfo) {
    if (items.len <= 1) return;
    for (i of 1..items.len) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].line_index > key.line_index) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

/// Stable insertion sort of `MultilineAnnotation` by `(start.line asc, end.line desc)`.
fn sortMultilineAnnotations(items: []MultilineAnnotation) {
    if (items.len <= 1) return;
    for (i of 1..items.len) {
        const key = items[i];
        let j = i;
        while (j > 0) {
            const prev = items[j - 1];
            const should_swap = (prev.start.line > key.start.line) ||
                (prev.start.line == key.start.line && prev.end.line < key.end.line);
            if (!should_swap) break;
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
    }
}

/// Stable insertion sort of `Patch` by ascending `span.start`.
fn sortPatchesByStart(items: []Patch) {
    if (items.len <= 1) return;
    for (i of 1..items.len) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].span.start > key.span.start) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}
