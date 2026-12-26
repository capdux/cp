// Origin: _ref/orca/src/main/source-control/ & docs/review/annotate-ai-diff (stablyai/orca MIT, absorbed 2026-12-27)
// @agent/acp/diffReview — Line-Level Diff Annotation Feedback & Unified Diff Hunk Excerptor.
// Enables users to pin multi-line comments on unified diffs, resolve threads, and emit a
// single bounded, file-grouped Markdown review prompt or RFC 8259 JSON payload for AI agents
// (Claude Code / Antigravity `agy` / CapCode).
// 100% Pure Safe Strict-RAII CP: 0 FFI, 0 `unsafe {}`, 0 `var`, 0 `zig{}`, 0 raw allocs.

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

pub const DIFF_REVIEW_VERSION: []const u8 = "0.1.0";

pub err DiffReviewError {
    OutOfMemory,
    InvalidHunk,
    InvalidRange,
}

/// Which side of a unified diff a line-level annotation targets.
pub enum DiffSide: u8 {
    Old = 0,
    New = 1,
    Context = 2,

    pub fn asName(): []const u8 {
        return switch (_) {
            .Old => "old",
            .New => "new",
            .Context => "context",
        };
    }

    pub static fn parseName(label: []const u8): DiffSide? {
        if (std.mem.eql(u8, label, "old")) return .Old;
        if (std.mem.eql(u8, label, "new")) return .New;
        if (std.mem.eql(u8, label, "context")) return .Context;
        return null;
    }
}

/// Actionability severity attached to a diff review annotation.
pub enum AnnotationSeverity: u8 {
    Nit = 0,
    Suggestion = 1,
    MustFix = 2,
    Question = 3,

    pub fn asName(): []const u8 {
        return switch (_) {
            .Nit => "nit",
            .Suggestion => "suggestion",
            .MustFix => "must_fix",
            .Question => "question",
        };
    }

    pub fn badgeLabel(): []const u8 {
        return switch (_) {
            .Nit => "NIT",
            .Suggestion => "SUGGESTION",
            .MustFix => "MUST-FIX",
            .Question => "QUESTION",
        };
    }

    pub static fn parseName(label: []const u8): AnnotationSeverity? {
        if (std.mem.eql(u8, label, "nit")) return .Nit;
        if (std.mem.eql(u8, label, "suggestion")) return .Suggestion;
        if (std.mem.eql(u8, label, "must_fix")) return .MustFix;
        if (std.mem.eql(u8, label, "question")) return .Question;
        return null;
    }
}

/// Single line-anchored review annotation with deterministic Strict-RAII ownership.
pub struct DiffAnnotation {
    pub annotation_id: OwnedStr,
    pub file_path: OwnedStr,
    pub side: DiffSide = .New,
    pub start_line: u32 = 1,
    pub end_line: u32 = 1,
    pub severity: AnnotationSeverity = .Suggestion,
    pub comment: OwnedStr,
    pub code_excerpt: OwnedStr,
    pub resolved: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        id: []const u8,
        file_path: []const u8,
        side: DiffSide,
        start_line: u32,
        end_line: u32,
        severity: AnnotationSeverity,
        comment: []const u8,
        code_excerpt: []const u8,
    ): DiffAnnotation! {
        let owned_id = OwnedStr.fromSlice(alloc, id) catch return DiffReviewError.OutOfMemory;
        errdefer owned_id.deinit();

        let owned_path = OwnedStr.fromSlice(alloc, file_path) catch return DiffReviewError.OutOfMemory;
        errdefer owned_path.deinit();

        let owned_comment = OwnedStr.fromSlice(alloc, comment) catch return DiffReviewError.OutOfMemory;
        errdefer owned_comment.deinit();

        let owned_excerpt = OwnedStr.fromSlice(alloc, code_excerpt) catch return DiffReviewError.OutOfMemory;
        errdefer owned_excerpt.deinit();

        const norm_start: u32 = if (start_line == 0) 1 else start_line;
        const norm_end: u32 = if (end_line < norm_start) norm_start else end_line;

        return DiffAnnotation {
            annotation_id: move owned_id,
            file_path: move owned_path,
            side: side,
            start_line: norm_start,
            end_line: norm_end,
            severity: severity,
            comment: move owned_comment,
            code_excerpt: move owned_excerpt,
            resolved: false,
        };
    }

    pub fn idSlice(): []const u8 {
        return _.annotation_id.asSlice();
    }

    pub fn filePathSlice(): []const u8 {
        return _.file_path.asSlice();
    }

    pub fn commentSlice(): []const u8 {
        return _.comment.asSlice();
    }

    pub fn excerptSlice(): []const u8 {
        return _.code_excerpt.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.annotation_id.deinit();
        _.file_path.deinit();
        _.comment.deinit();
        _.code_excerpt.deinit();
    }
}

// ============================================================================
// Internal Unified Diff Parsing, UTF-8 Truncation & RFC 8259 JSON Helpers
// ============================================================================

struct HunkHeader {
    old_start: u32 = 0,
    old_count: u32 = 1,
    new_start: u32 = 0,
    new_count: u32 = 1,
}

fn hasPrefix(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return std.mem.eql(u8, haystack[0..prefix.len], prefix);
}

fn parseUintSpan(src: []const u8, pos: *usize): u32? {
    const start = pos.*;
    let acc: u64 = 0;
    while (pos.* < src.len) {
        const ch = src[pos.*];
        if (ch < '0' || ch > '9') break;
        acc = acc * 10 + @as(u64, ch - '0');
        if (acc > std.math.maxInt(u32)) return null;
        pos.* += 1;
    }
    if (pos.* == start) return null;
    return @intCast(acc);
}

/// Parses a standard unified diff hunk header: `@@ -old_start[,old_cnt] +new_start[,new_cnt] @@...`.
fn parseHunkHeader(line: []const u8): HunkHeader? {
    if (!hasPrefix(line, "@@ -")) return null;
    let cursor: usize = 4;

    const old_start = parseUintSpan(line, *cursor) ?? return null;
    let old_count: u32 = 1;
    if (cursor < line.len && line[cursor] == ',') {
        cursor += 1;
        old_count = parseUintSpan(line, *cursor) ?? return null;
    }

    if (cursor + 2 > line.len || line[cursor] != ' ' || line[cursor + 1] != '+') {
        return null;
    }
    cursor += 2;

    const new_start = parseUintSpan(line, *cursor) ?? return null;
    let new_count: u32 = 1;
    if (cursor < line.len && line[cursor] == ',') {
        cursor += 1;
        new_count = parseUintSpan(line, *cursor) ?? return null;
    }

    if (cursor + 3 > line.len || !hasPrefix(line[cursor..], " @@")) {
        return null;
    }

    return HunkHeader {
        old_start: old_start,
        old_count: old_count,
        new_start: new_start,
        new_count: new_count,
    };
}

fn stripTrailingCr(line: []const u8): []const u8 {
    if (line.len > 0 && line[line.len - 1] == '\r') {
        return line[0 .. line.len - 1];
    }
    return line;
}

fn appendRaw(out: *OwnedBytes, data: []const u8): void! {
    if (data.len > 0) {
        out.appendSlice(data) catch return DiffReviewError.OutOfMemory;
    }
}

fn appendByteSafe(out: *OwnedBytes, ch: u8): void! {
    out.appendByte(ch) catch return DiffReviewError.OutOfMemory;
}

fn appendU32Decimal(out: *OwnedBytes, num: u32): void! {
    let buf: [16]u8 = undefined;
    const text = std.fmt.bufPrint(&buf, "{d}", .{num}) catch return DiffReviewError.OutOfMemory;
    appendRaw(out, text)?;
}

fn appendUsizeDecimal(out: *OwnedBytes, num: usize): void! {
    let buf: [32]u8 = undefined;
    const text = std.fmt.bufPrint(&buf, "{d}", .{num}) catch return DiffReviewError.OutOfMemory;
    appendRaw(out, text)?;
}

fn hexLower(nibble: u8): u8 {
    if (nibble < 10) return '0' + nibble;
    return 'a' + (nibble - 10);
}

fn appendJsonQuoted(out: *OwnedBytes, raw: []const u8): void! {
    appendByteSafe(out, '"')?;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const c = raw[i];
        switch (c) {
            '"' => appendRaw(out, "\\\"")?,
            '\\' => appendRaw(out, "\\\\")?,
            0x08 => appendRaw(out, "\\b")?,
            0x0C => appendRaw(out, "\\f")?,
            '\n' => appendRaw(out, "\\n")?,
            '\r' => appendRaw(out, "\\r")?,
            '\t' => appendRaw(out, "\\t")?,
            else => {
                if (c < 0x20) {
                    let esc: [6]u8 = ['\\', 'u', '0', '0', hexLower(c >> 4), hexLower(c & 0x0F)];
                    appendRaw(out, esc[0..])?;
                } else {
                    appendByteSafe(out, c)?;
                }
            },
        }
    }
    appendByteSafe(out, '"')?;
}

fn utf8SequenceLen(first_byte: u8): usize {
    if (first_byte < 0x80) return 1;
    if ((first_byte & 0xE0) == 0xC0) return 2;
    if ((first_byte & 0xF0) == 0xE0) return 3;
    if ((first_byte & 0xF8) == 0xF0) return 4;
    return 1;
}

/// Computes the largest valid UTF-8 prefix length `<= max_len`.
fn utf8SafeCutIndex(data: []const u8, max_len: usize): usize {
    if (max_len >= data.len) return data.len;
    if (max_len == 0) return 0;

    let cut = max_len;
    while (cut > 0 && (data[cut] & 0xC0) == 0x80) {
        cut -= 1;
    }
    if (cut > 0 && cut == max_len) {
        // Verify the character ending at `cut` is complete.
        let lead = cut - 1;
        let back: usize = 0;
        while (lead > 0 && back < 3 && (data[lead] & 0xC0) == 0x80) {
            lead -= 1;
            back += 1;
        }
        const seq_len = utf8SequenceLen(data[lead]);
        if (lead + seq_len > cut) {
            return lead;
        }
    }
    return cut;
}

fn appendExtractedDiffLine(
    out: *OwnedBytes,
    line_num_opt: u32?,
    prefix_char: u8,
    content: []const u8,
    is_target: bool,
): void! {
    if (is_target) {
        appendRaw(out, "> ")?;
    } else {
        appendRaw(out, "  ")?;
    }
    if (ln := line_num_opt) {
        appendU32Decimal(out, ln)?;
    } else {
        appendByteSafe(out, '-')?;
    }
    appendRaw(out, " | ")?;
    appendByteSafe(out, prefix_char)?;
    appendRaw(out, content)?;
    appendByteSafe(out, '\n')?;
}

/// Parses standard unified diff `@@ -old_start,old_cnt +new_start,new_cnt @@` hunks,
/// tracks old/new line numbers accurately, and extracts the annotated line range plus
/// `context_lines` surrounding lines.
pub fn extractDiffHunkExcerpt(
    alloc: std.mem.Allocator,
    unified_diff: []const u8,
    side: DiffSide,
    start_line: u32,
    end_line: u32,
    context_lines: u32,
): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    if (unified_diff.len == 0) return out;

    const req_start: u32 = if (start_line == 0) 1 else start_line;
    const req_end: u32 = if (end_line < req_start) req_start else end_line;
    const win_start: u32 = if (req_start > context_lines) (req_start - context_lines) else 1;
    const win_end: u32 = std.math.add(u32, req_end, context_lines) catch std.math.maxInt(u32);

    let in_hunk = false;
    let old_line: u32 = 0;
    let new_line: u32 = 0;
    let old_rem: u32 = 0;
    let new_rem: u32 = 0;
    let emitted_any = false;
    let hunk_emitted = false;

    let pos: usize = 0;
    while (pos < unified_diff.len) {
        const line_start = pos;
        while (pos < unified_diff.len && unified_diff[pos] != '\n') {
            pos += 1;
        }
        const raw_line = stripTrailingCr(unified_diff[line_start..pos]);
        if (pos < unified_diff.len && unified_diff[pos] == '\n') {
            pos += 1;
        }

        if (hdr := parseHunkHeader(raw_line)) {
            in_hunk = true;
            old_line = hdr.old_start;
            new_line = hdr.new_start;
            old_rem = hdr.old_count;
            new_rem = hdr.new_count;
            hunk_emitted = false;
            continue;
        }

        if (!in_hunk) continue;

        if (hasPrefix(raw_line, "diff --git ") || hasPrefix(raw_line, "Binary files ")) {
            in_hunk = false;
            continue;
        }

        if (hasPrefix(raw_line, "\\ ")) {
            continue;
        }

        if (old_rem == 0 && new_rem == 0) {
            in_hunk = false;
            continue;
        }

        const first_ch: u8 = if (raw_line.len > 0) raw_line[0] else ' ';
        const body: []const u8 = if (raw_line.len > 0) raw_line[1..] else "";

        if (first_ch == ' ') {
            const cur_old = old_line;
            const cur_new = new_line;
            old_line = std.math.add(u32, old_line, 1) catch old_line;
            new_line = std.math.add(u32, new_line, 1) catch new_line;
            if (old_rem > 0) old_rem -= 1;
            if (new_rem > 0) new_rem -= 1;

            let matched = false;
            let is_target = false;
            let display_ln: u32 = cur_new;
            switch (side) {
                .Old => {
                    matched = (cur_old >= win_start && cur_old <= win_end);
                    is_target = (cur_old >= req_start && cur_old <= req_end);
                    display_ln = cur_old;
                },
                .New => {
                    matched = (cur_new >= win_start && cur_new <= win_end);
                    is_target = (cur_new >= req_start && cur_new <= req_end);
                    display_ln = cur_new;
                },
                .Context => {
                    matched = (cur_new >= win_start && cur_new <= win_end)
                        || (cur_old >= win_start && cur_old <= win_end);
                    is_target = (cur_new >= req_start && cur_new <= req_end)
                        || (cur_old >= req_start && cur_old <= req_end);
                    display_ln = cur_new;
                },
            }

            if (matched) {
                if (emitted_any && !hunk_emitted) {
                    appendRaw(*out, "...\n")?;
                }
                appendExtractedDiffLine(*out, display_ln, ' ', body, is_target)?;
                emitted_any = true;
                hunk_emitted = true;
            }
        } else if (first_ch == '-') {
            const cur_old = old_line;
            old_line = std.math.add(u32, old_line, 1) catch old_line;
            if (old_rem > 0) old_rem -= 1;

            let matched = false;
            let is_target = false;
            let display_ln_opt: u32? = cur_old;
            switch (side) {
                .Old => {
                    matched = (cur_old >= win_start && cur_old <= win_end);
                    is_target = (cur_old >= req_start && cur_old <= req_end);
                    display_ln_opt = cur_old;
                },
                .New => {
                    // Include replaced deletions adjacent to the annotated new range when context is requested.
                    matched = (context_lines > 0 && new_line >= req_start && new_line <= req_end);
                    is_target = false;
                    display_ln_opt = null;
                },
                .Context => {
                    matched = (cur_old >= win_start && cur_old <= win_end);
                    is_target = (cur_old >= req_start && cur_old <= req_end);
                    display_ln_opt = cur_old;
                },
            }

            if (matched) {
                if (emitted_any && !hunk_emitted) {
                    appendRaw(*out, "...\n")?;
                }
                appendExtractedDiffLine(*out, display_ln_opt, '-', body, is_target)?;
                emitted_any = true;
                hunk_emitted = true;
            }
        } else if (first_ch == '+') {
            const cur_new = new_line;
            new_line = std.math.add(u32, new_line, 1) catch new_line;
            if (new_rem > 0) new_rem -= 1;

            let matched = false;
            let is_target = false;
            let display_ln_opt: u32? = cur_new;
            switch (side) {
                .Old => {
                    // Include replacement additions adjacent to the annotated old range when context is requested.
                    matched = (context_lines > 0 && old_line > req_start && old_line <= (std.math.add(u32, req_end, 1) catch req_end));
                    is_target = false;
                    display_ln_opt = null;
                },
                .New => {
                    matched = (cur_new >= win_start && cur_new <= win_end);
                    is_target = (cur_new >= req_start && cur_new <= req_end);
                    display_ln_opt = cur_new;
                },
                .Context => {
                    matched = (cur_new >= win_start && cur_new <= win_end);
                    is_target = (cur_new >= req_start && cur_new <= req_end);
                    display_ln_opt = cur_new;
                },
            }

            if (matched) {
                if (emitted_any && !hunk_emitted) {
                    appendRaw(*out, "...\n")?;
                }
                appendExtractedDiffLine(*out, display_ln_opt, '+', body, is_target)?;
                emitted_any = true;
                hunk_emitted = true;
            }
        } else {
            in_hunk = false;
        }
    }

    return out;
}

// ============================================================================
// DiffAnnotationSet — Batched Review Feedback Manager (Strict-RAII)
// ============================================================================

/// Collection of line-level diff annotations with resolution tracking, bounded Markdown
/// prompt compilation grouped by file, and RFC 8259 JSON serialization.
pub struct DiffAnnotationSet {
    alloc: std.mem.Allocator,
    annotations: ManagedVec<DiffAnnotation>,
    active: bool = false,

    pub static fn init(alloc: std.mem.Allocator): DiffAnnotationSet {
        return DiffAnnotationSet {
            alloc: alloc,
            annotations: ManagedVec<DiffAnnotation>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.annotations.items.len) : (i += 1) {
                let item = *_.annotations.items[i];
                item.deinit();
            }
            _.annotations.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn addAnnotation(
        *_,
        id: []const u8,
        file_path: []const u8,
        side: DiffSide,
        start_line: u32,
        end_line: u32,
        severity: AnnotationSeverity,
        comment: []const u8,
        excerpt: []const u8,
    ): void! {
        let entry = DiffAnnotation.init(
            _.alloc,
            id,
            file_path,
            side,
            start_line,
            end_line,
            severity,
            comment,
            excerpt,
        )?;
        errdefer entry.deinit();
        _.annotations.push(move entry) catch return DiffReviewError.OutOfMemory;
    }

    pub fn resolveAnnotation(*_, id: []const u8): bool {
        let i: usize = 0;
        while (i < _.annotations.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.annotations.items[i].annotation_id.asSlice(), id)) {
                _.annotations.items[i].resolved = true;
                return true;
            }
        }
        return false;
    }

    pub fn unresolveAnnotation(*_, id: []const u8): bool {
        let i: usize = 0;
        while (i < _.annotations.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.annotations.items[i].annotation_id.asSlice(), id)) {
                _.annotations.items[i].resolved = false;
                return true;
            }
        }
        return false;
    }

    pub fn count(): usize {
        return _.annotations.items.len;
    }

    pub fn unresolvedCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.annotations.items.len) : (i += 1) {
            if (!_.annotations.items[i].resolved) {
                n += 1;
            }
        }
        return n;
    }

    /// Formats unresolved annotations grouped by `file_path` into a focused, bounded
    /// Markdown review prompt ready to feed back to Claude Code / `agy` / CapCode.
    /// `max_bytes == 0` disables byte truncation.
    pub fn buildAgentFeedbackPrompt(
        alloc: std.mem.Allocator,
        workspace_path: []const u8,
        max_bytes: usize,
    ): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        const open_count = _.unresolvedCount();
        appendRaw(*out, "# Diff Review Feedback\n")?;
        if (workspace_path.len > 0) {
            appendRaw(*out, "Workspace: `")?;
            appendRaw(*out, workspace_path)?;
            appendRaw(*out, "`\n")?;
        }
        appendRaw(*out, "Unresolved annotations: ")?;
        appendUsizeDecimal(*out, open_count)?;
        appendRaw(*out, "\n\n")?;

        if (open_count == 0) {
            appendRaw(*out, "All review annotations are resolved.\n")?;
            applyBoundedPromptLimit(*out, max_bytes)?;
            return out;
        }

        appendRaw(
            *out,
            "Please address all line-anchored annotations below in a single coherent revision pass:\n",
        )?;

        const total = _.annotations.items.len;
        let visited = ManagedVec<bool>.init(alloc);
        defer visited.deinit();

        let init_i: usize = 0;
        while (init_i < total) : (init_i += 1) {
            visited.push(false) catch return DiffReviewError.OutOfMemory;
        }

        let i: usize = 0;
        while (i < total) : (i += 1) {
            if (visited.items[i] || _.annotations.items[i].resolved) {
                visited.items[i] = true;
                continue;
            }

            const group_path = _.annotations.items[i].file_path.asSlice();
            appendRaw(*out, "\n## `")?;
            appendRaw(*out, group_path)?;
            appendRaw(*out, "`\n")?;

            let j: usize = i;
            while (j < total) : (j += 1) {
                if (visited.items[j] || _.annotations.items[j].resolved) continue;
                if (!std.mem.eql(u8, _.annotations.items[j].file_path.asSlice(), group_path)) continue;

                visited.items[j] = true;
                const ann = _.annotations.items[j];

                appendRaw(*out, "- **[")?;
                appendRaw(*out, ann.severity.badgeLabel())?;
                appendRaw(*out, "]** `")?;
                appendRaw(*out, ann.annotation_id.asSlice())?;
                appendRaw(*out, "` (")?;
                appendRaw(*out, ann.side.asName())?;
                appendRaw(*out, " L")?;
                appendU32Decimal(*out, ann.start_line)?;
                if (ann.end_line > ann.start_line) {
                    appendRaw(*out, "-L")?;
                    appendU32Decimal(*out, ann.end_line)?;
                }
                appendRaw(*out, "): ")?;
                appendRaw(*out, ann.comment.asSlice())?;
                appendByteSafe(*out, '\n')?;

                const excerpt = ann.code_excerpt.asSlice();
                if (excerpt.len > 0) {
                    appendRaw(*out, "  ```diff\n")?;
                    appendIndentedBlock(*out, excerpt, "  ")?;
                    appendRaw(*out, "  ```\n")?;
                }
            }
        }

        applyBoundedPromptLimit(*out, max_bytes)?;
        return out;
    }

    /// Serializes the full annotation set (resolved and unresolved) to RFC 8259 JSON.
    pub fn serializeJson(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        appendRaw(*out, "{\"total\":")?;
        appendUsizeDecimal(*out, _.count())?;
        appendRaw(*out, ",\"unresolved\":")?;
        appendUsizeDecimal(*out, _.unresolvedCount())?;
        appendRaw(*out, ",\"annotations\":[")?;

        let i: usize = 0;
        while (i < _.annotations.items.len) : (i += 1) {
            if (i > 0) {
                appendByteSafe(*out, ',')?;
            }
            const ann = _.annotations.items[i];
            appendRaw(*out, "{\"annotation_id\":")?;
            appendJsonQuoted(*out, ann.annotation_id.asSlice())?;
            appendRaw(*out, ",\"file_path\":")?;
            appendJsonQuoted(*out, ann.file_path.asSlice())?;
            appendRaw(*out, ",\"side\":")?;
            appendJsonQuoted(*out, ann.side.asName())?;
            appendRaw(*out, ",\"start_line\":")?;
            appendU32Decimal(*out, ann.start_line)?;
            appendRaw(*out, ",\"end_line\":")?;
            appendU32Decimal(*out, ann.end_line)?;
            appendRaw(*out, ",\"severity\":")?;
            appendJsonQuoted(*out, ann.severity.asName())?;
            appendRaw(*out, ",\"comment\":")?;
            appendJsonQuoted(*out, ann.comment.asSlice())?;
            appendRaw(*out, ",\"code_excerpt\":")?;
            appendJsonQuoted(*out, ann.code_excerpt.asSlice())?;
            appendRaw(*out, ",\"resolved\":")?;
            if (ann.resolved) {
                appendRaw(*out, "true")?;
            } else {
                appendRaw(*out, "false")?;
            }
            appendByteSafe(*out, '}')?;
        }

        appendRaw(*out, "]}")?;
        return out;
    }
}

fn appendIndentedBlock(out: *OwnedBytes, block: []const u8, indent: []const u8): void! {
    let pos: usize = 0;
    while (pos < block.len) {
        const line_start = pos;
        while (pos < block.len && block[pos] != '\n') {
            pos += 1;
        }
        const line = stripTrailingCr(block[line_start..pos]);
        appendRaw(out, indent)?;
        appendRaw(out, line)?;
        appendByteSafe(out, '\n')?;
        if (pos < block.len && block[pos] == '\n') {
            pos += 1;
        }
    }
}

fn applyBoundedPromptLimit(out: *OwnedBytes, max_bytes: usize): void! {
    if (max_bytes == 0 || out.len <= max_bytes) {
        return;
    }

    const suffix = "\n... (truncated)\n";
    if (max_bytes > suffix.len) {
        const budget = max_bytes - suffix.len;
        const cut = utf8SafeCutIndex(out.asSlice(), budget);
        out.truncate(cut);
        appendRaw(out, suffix)?;
    } else {
        const cut = utf8SafeCutIndex(out.asSlice(), max_bytes);
        out.truncate(cut);
    }
}
