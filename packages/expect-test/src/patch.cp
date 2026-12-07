// Patchwork, string literal location, indentation, and formatting utilities for expect-test.
const std = @import("std");

/// Error set for expect-test operations.
pub error ExpectError {
    AssertionFailed,
    OutOfMemory,
    IoError,
    InvalidLocation,
}

/// String literal delimiter kind used when patching `expect!` invocations in-place.
pub enum StrLitTag {
    Normal,
    Raw,
}

pub struct StrLitKind {
    pub tag: StrLitTag,
    pub hashes: usize = 0,

    pub static fn normal(): StrLitKind {
        return StrLitKind { tag: StrLitTag.Normal, hashes: 0 };
    }

    pub static fn raw(n: usize): StrLitKind {
        return StrLitKind { tag: StrLitTag.Raw, hashes: n };
    }

    pub fn isRaw(): bool {
        return _.tag == StrLitTag.Raw;
    }

    pub fn writeStart(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): ExpectError!void {
        if (_.tag == StrLitTag.Normal) {
            out.append(alloc, '"') catch return ExpectError.OutOfMemory;
            return;
        }
        out.append(alloc, 'r') catch return ExpectError.OutOfMemory;
        for (i of 0.._.hashes) {
            * = i;
            out.append(alloc, '#') catch return ExpectError.OutOfMemory;
        }
        out.append(alloc, '"') catch return ExpectError.OutOfMemory;
    }

    pub fn writeEnd(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): ExpectError!void {
        if (_.tag == StrLitTag.Normal) {
            out.append(alloc, '"') catch return ExpectError.OutOfMemory;
            return;
        }
        out.append(alloc, '"') catch return ExpectError.OutOfMemory;
        for (i of 0.._.hashes) {
            * = i;
            out.append(alloc, '#') catch return ExpectError.OutOfMemory;
        }
    }
}

/// Byte range `[start, end)` within a source file.
pub struct ByteRange {
    pub start: usize,
    pub end: usize,
}

/// Located `expect!` argument position inside source text.
pub struct Location {
    pub line_indent: usize,
    pub literal_range: ByteRange,
}

/// Iterator over lines in a string while preserving trailing `\n` characters.
pub struct LinesWithEnds {
    text: []const u8,

    pub static fn new(text: []const u8): LinesWithEnds {
        return LinesWithEnds { text: text };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.text.len == 0) {
            return null;
        }
        let idx: usize = _.text.len;
        if (nl := std.mem.indexOfScalar(u8, _.text, '\n')) {
            idx = nl + 1;
        }
        const res = _.text[0..idx];
        _.text = _.text[idx..];
        return res;
    }
}

/// Creates a `LinesWithEnds` iterator over `text`.
pub fn linesWithEnds(text: []const u8): LinesWithEnds {
    return LinesWithEnds.new(text);
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0b || c == 0x0c;
}

fn trimStartSpaces(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len && isAsciiSpace(s[i])) {
        i += 1;
    }
    return s[i..];
}

fn trimAllSpaces(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

/// Removes common leading indentation from a multiline string literal, matching
/// rust-analyzer's `expect_test::trim_indent` semantics.
pub fn trimIndent(alloc: std.mem.Allocator, raw_text: []const u8): ExpectError![]u8 {
    let text = raw_text;
    if (text.len > 0 && text[0] == '\n') {
        text = text[1..];
    }

    let min_indent: usize = std.math.maxInt(usize);
    let has_non_empty = false;
    let scan = LinesWithEnds.new(text);
    while (line := scan.next()) {
        if (trimAllSpaces(line).len == 0) {
            continue;
        }
        has_non_empty = true;
        let lead: usize = 0;
        while (lead < line.len && isAsciiSpace(line[lead])) {
            lead += 1;
        }
        if (lead < min_indent) {
            min_indent = lead;
        }
    }
    const indent_width: usize = if (has_non_empty) min_indent else 0;

    let out = std.ArrayList(u8).initCapacity(alloc, text.len) catch return ExpectError.OutOfMemory;
    errdefer out.deinit(alloc);

    let it = LinesWithEnds.new(text);
    while (line := it.next()) {
        if (line.len <= indent_width) {
            let s: usize = 0;
            while (s < line.len && line[s] == ' ') {
                s += 1;
            }
            out.appendSlice(alloc, line[s..]) catch return ExpectError.OutOfMemory;
        } else {
            out.appendSlice(alloc, line[indent_width..]) catch return ExpectError.OutOfMemory;
        }
    }

    return out.toOwnedSlice(alloc) catch return ExpectError.OutOfMemory;
}

/// Alias for `trimIndent` matching `unindent` convention.
pub fn unindent(alloc: std.mem.Allocator, raw_text: []const u8): ExpectError![]u8 {
    return trimIndent(alloc, raw_text);
}

/// Indents every non-empty line in `text` by `spaces` space characters.
pub fn indentText(alloc: std.mem.Allocator, text: []const u8, spaces: usize): ExpectError![]u8 {
    let out = std.ArrayList(u8).initCapacity(alloc, text.len + spaces * 4) catch return ExpectError.OutOfMemory;
    errdefer out.deinit(alloc);

    let it = LinesWithEnds.new(text);
    while (line := it.next()) {
        if (trimAllSpaces(line).len > 0) {
            for (k of 0..spaces) {
                * = k;
                out.append(alloc, ' ') catch return ExpectError.OutOfMemory;
            }
        }
        out.appendSlice(alloc, line) catch return ExpectError.OutOfMemory;
    }
    return out.toOwnedSlice(alloc) catch return ExpectError.OutOfMemory;
}

/// Chooses the minimal Rust-style string literal delimiter (`"..."`, `r#"..."#`, etc.)
/// required to represent `patch` cleanly without escaping.
pub fn litKindForPatch(patch: []const u8): StrLitKind {
    const has_dquote = std.mem.indexOfScalar(u8, patch, '"') != null;
    if (!has_dquote) {
        const has_bslash = std.mem.indexOfScalar(u8, patch, '\\') != null;
        const has_nl = std.mem.indexOfScalar(u8, patch, '\n') != null;
        if (has_bslash || has_nl) {
            return StrLitKind.raw(1);
        }
        return StrLitKind.normal();
    }

    let max_hashes: usize = 0;
    let i: usize = 0;
    while (i < patch.len) {
        if (patch[i] == '"') {
            let h: usize = 0;
            let j = i + 1;
            while (j < patch.len && patch[j] == '#') {
                h += 1;
                j += 1;
            }
            if (h > max_hashes) {
                max_hashes = h;
            }
            i = j;
        } else {
            i += 1;
        }
    }
    return StrLitKind.raw(max_hashes + 1);
}

/// Formats an updated `expect!` literal payload with optional base indentation.
pub fn formatPatch(alloc: std.mem.Allocator, desired_indent: usize?, patch: []const u8): ExpectError![]u8 {
    const lit_kind = litKindForPatch(patch);
    const is_multiline = std.mem.indexOfScalar(u8, patch, '\n') != null;

    let out = std.ArrayList(u8).initCapacity(alloc, patch.len + 32) catch return ExpectError.OutOfMemory;
    errdefer out.deinit(alloc);

    if (lit_kind.isRaw()) {
        out.append(alloc, '[') catch return ExpectError.OutOfMemory;
    }
    try lit_kind.writeStart(alloc, &out);
    if (is_multiline) {
        out.append(alloc, '\n') catch return ExpectError.OutOfMemory;
    }

    let final_newline = false;
    let it = LinesWithEnds.new(patch);
    while (line := it.next()) {
        if (is_multiline && trimAllSpaces(line).len > 0) {
            if (ind := desired_indent) {
                for (k of 0..ind) {
                    * = k;
                    out.append(alloc, ' ') catch return ExpectError.OutOfMemory;
                }
                out.appendSlice(alloc, "    ") catch return ExpectError.OutOfMemory;
            }
        }
        out.appendSlice(alloc, line) catch return ExpectError.OutOfMemory;
        final_newline = line.len > 0 && line[line.len - 1] == '\n';
    }

    if (final_newline) {
        if (ind := desired_indent) {
            for (k of 0..ind) {
                * = k;
                out.append(alloc, ' ') catch return ExpectError.OutOfMemory;
            }
        }
    }

    try lit_kind.writeEnd(alloc, &out);
    if (lit_kind.isRaw()) {
        out.append(alloc, ']') catch return ExpectError.OutOfMemory;
    }
    return out.toOwnedSlice(alloc) catch return ExpectError.OutOfMemory;
}

/// Finds the byte length of the `expect!` argument starting at `arg_start_to_eof`.
pub fn locateEnd(arg_start_to_eof: []const u8): usize? {
    if (arg_start_to_eof.len == 0) return null;
    const first = arg_start_to_eof[0];
    if (isAsciiSpace(first)) return null;

    if (first == '[') {
        const after_bracket = arg_start_to_eof[1..];
        const str_start = trimStartSpaces(after_bracket);
        const str_len = findStrLitLen(str_start) ?? return null;
        const str_end = str_start[str_len..];
        const closing = std.mem.indexOfScalar(u8, str_end, ']') ?? return null;
        return (arg_start_to_eof.len - str_end.len) + closing + 1;
    }

    if (first == ']' || first == '}' || first == ')') {
        return 0;
    }

    return findStrLitLen(arg_start_to_eof);
}

/// Parses a Rust/CP string literal (`"..."` or `r#"..."#`) returning its byte length.
pub fn findStrLitLen(s: []const u8): usize? {
    if (s.len == 0) return null;
    let i: usize = 0;
    let kind = StrLitKind.normal();

    if (s[0] == '"') {
        i = 1;
        kind = StrLitKind.normal();
    } else if (s[0] == 'r') {
        i = 1;
        let hashes: usize = 0;
        while (i < s.len && s[i] == '#') {
            hashes += 1;
            i += 1;
        }
        if (i >= s.len || s[i] != '"') return null;
        i += 1;
        kind = StrLitKind.raw(hashes);
    } else {
        return null;
    }

    while (i < s.len) {
        const c = s[i];
        if (!kind.isRaw()) {
            if (c == '\\') {
                if (i + 1 >= s.len) return null;
                i += 2;
                continue;
            }
            if (c == '"') {
                return i + 1;
            }
            i += 1;
        } else {
            if (c == '"') {
                let seen: usize = 0;
                let j = i + 1;
                while (seen < kind.hashes && j < s.len && s[j] == '#') {
                    seen += 1;
                    j += 1;
                }
                if (seen == kind.hashes) {
                    return j;
                }
                i += 1;
            } else {
                i += 1;
            }
        }
    }
    return null;
}

/// Recorded edit (deleted original byte range + inserted byte length) for `Patchwork`.
pub struct Indel {
    pub delete_start: usize,
    pub delete_end: usize,
    pub insert_len: usize,
}

/// Applies multiple out-of-order source patches while maintaining original coordinate offsets.
pub struct Patchwork {
    text: std.ArrayList(u8),
    indels: std.ArrayList(Indel),

    pub static fn new(alloc: std.mem.Allocator, initial_text: []const u8): ExpectError!Patchwork {
        let text = std.ArrayList(u8).initCapacity(alloc, initial_text.len) catch return ExpectError.OutOfMemory;
        errdefer text.deinit(alloc);
        text.appendSlice(alloc, initial_text) catch return ExpectError.OutOfMemory;
        return Patchwork {
            text: text,
            indels: std.ArrayList(Indel).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.text.deinit(alloc);
        _.indels.deinit(alloc);
    }

    pub fn asStr(): []const u8 {
        return _.text.items;
    }

    pub fn patch(*_, alloc: std.mem.Allocator, orig_range: ByteRange, replacement: []const u8): ExpectError!void {
        _.indels.append(alloc, Indel {
            delete_start: orig_range.start,
            delete_end: orig_range.end,
            insert_len: replacement.len,
        }) catch return ExpectError.OutOfMemory;

        // Sort indels by original delete_start (insertion sort for small N)
        let n = _.indels.items.len;
        let idx: usize = 1;
        while (idx < n) {
            const key = _.indels.items[idx];
            let j: usize = idx;
            while (j > 0 && _.indels.items[j - 1].delete_start > key.delete_start) {
                _.indels.items[j] = _.indels.items[j - 1];
                j -= 1;
            }
            _.indels.items[j] = key;
            idx += 1;
        }

        let del_sum: usize = 0;
        let ins_sum: usize = 0;
        for (indel of _.indels.items) {
            if (indel.delete_start < orig_range.start) {
                del_sum += indel.delete_end - indel.delete_start;
                ins_sum += indel.insert_len;
            } else {
                break;
            }
        }

        const adj_start = orig_range.start + ins_sum - del_sum;
        const adj_end = orig_range.end + ins_sum - del_sum;

        _.text.replaceRange(alloc, adj_start, adj_end - adj_start, replacement) catch return ExpectError.OutOfMemory;
    }
}
