// Unified diff parser, hunk applier, and `--stat` ASCII histogram renderer.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { FileDiffStat } from "./patch_format.cp";

/// Kind of line inside a parsed unified diff hunk.
pub enum HunkLineKind {
    Context,
    Removal,
    Addition,
}

/// A single line inside a parsed unified diff hunk.
pub struct HunkLine {
    pub kind: HunkLineKind,
    pub text: []u8,
    pub has_newline: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.text); }
    }
}

/// A parsed unified diff hunk (`@@ -old_start,old_count +new_start,new_count @@`).
pub struct ParsedHunk {
    pub old_start: u32,
    pub old_count: u32,
    pub new_start: u32,
    pub new_count: u32,
    pub header_context: []u8,
    pub lines: std.ArrayList(HunkLine),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.header_context); }
        for (i of 0.._.lines.items.len) {
            _.lines.items[i].deinit(alloc);
        }
        _.lines.deinit(alloc);
    }

    pub fn additionsCount(): u32 {
        let n: u32 = 0;
        for (l of _.lines.items) {
            if (l.kind == HunkLineKind.Addition) n += 1;
        }
        return n;
    }

    pub fn removalsCount(): u32 {
        let n: u32 = 0;
        for (l of _.lines.items) {
            if (l.kind == HunkLineKind.Removal) n += 1;
        }
        return n;
    }
}

/// A parsed per-file unified patch containing `---`/`+++` paths and all hunks.
pub struct ParsedFilePatch {
    pub old_path: []u8,
    pub new_path: []u8,
    pub is_binary: bool,
    pub is_new_file: bool,
    pub is_deleted_file: bool,
    pub is_rename: bool,
    pub is_copy: bool,
    pub similarity_pct: u8?,
    pub hunks: std.ArrayList(ParsedHunk),

    pub static fn init(alloc: std.mem.Allocator): !ParsedFilePatch {
        return ParsedFilePatch {
            old_path: try unsafe { alloc.dupe(u8, "") },
            new_path: try unsafe { alloc.dupe(u8, "") },
            is_binary: false,
            is_new_file: false,
            is_deleted_file: false,
            is_rename: false,
            is_copy: false,
            similarity_pct: null,
            hunks: std.ArrayList(ParsedHunk).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.old_path); }
        unsafe { alloc.free(_.new_path); }
        for (i of 0.._.hunks.items.len) {
            _.hunks.items[i].deinit(alloc);
        }
        _.hunks.deinit(alloc);
    }

    pub fn totalAdditions(): u32 {
        let n: u32 = 0;
        for (h of _.hunks.items) {
            n += h.additionsCount();
        }
        return n;
    }

    pub fn totalRemovals(): u32 {
        let n: u32 = 0;
        for (h of _.hunks.items) {
            n += h.removalsCount();
        }
        return n;
    }
}

struct RangePair {
    pub start: u32,
    pub count: u32,
}

fn parseRangePair(spec: []const u8): RangePair? {
    if (comma := std.mem.indexOfScalar(u8, spec, ',')) {
        const s = std.fmt.parseInt(u32, spec[0..comma], 10) catch return null;
        const c = std.fmt.parseInt(u32, spec[comma + 1 ..], 10) catch return null;
        return RangePair { start: s, count: c };
    }
    const s = std.fmt.parseInt(u32, spec, 10) catch return null;
    return RangePair { start: s, count: 1 };
}

fn parseHunkHeaderLine(alloc: std.mem.Allocator, line: []const u8): !ParsedHunk? {
    if (!std.mem.startsWith(u8, line, "@@ -")) return null;
    const after_prefix = line[4..];
    const space_idx = std.mem.indexOfScalar(u8, after_prefix, ' ') orelse return null;
    const old_spec = after_prefix[0..space_idx];
    const rest1 = after_prefix[space_idx + 1 ..];
    if (!std.mem.startsWith(u8, rest1, "+")) return null;
    const end_marker = std.mem.indexOf(u8, rest1, " @@") orelse return null;
    const new_spec = rest1[1..end_marker];
    const ctx_raw = std.mem.trimStart(u8, rest1[end_marker + 3 ..], " \t\r\n");

    const old_pair = parseRangePair(old_spec) orelse return null;
    const new_pair = parseRangePair(new_spec) orelse return null;

    return ParsedHunk {
        old_start: old_pair.start,
        old_count: old_pair.count,
        new_start: new_pair.start,
        new_count: new_pair.count,
        header_context: try unsafe { alloc.dupe(u8, ctx_raw) },
        lines: std.ArrayList(HunkLine).empty,
    };
}

fn stripDiffPrefix(p: []const u8): []const u8 {
    if (std.mem.startsWith(u8, p, "a/") || std.mem.startsWith(u8, p, "b/")) {
        return p[2..];
    }
    return p;
}

/// Parses a multi-file Git / unified diff patch string into a list of `ParsedFilePatch`es.
pub fn parseUnifiedPatch(alloc: std.mem.Allocator, patch_text: []const u8): !std.ArrayList(ParsedFilePatch) {
    let files = std.ArrayList(ParsedFilePatch).empty;
    errdefer {
        for (i of 0..files.items.len) {
            files.items[i].deinit(alloc);
        }
        files.deinit(alloc);
    }

    let line_it = std.mem.splitScalar(u8, patch_text, '\n');
    let cur_file: usize? = null;
    let in_hunk = false;

    while (raw_line := line_it.next()) {
        const line = if (raw_line.len > 0 && raw_line[raw_line.len - 1] == '\r')
            raw_line[0 .. raw_line.len - 1]
        else
            raw_line;

        if (std.mem.startsWith(u8, line, "diff --git ")) {
            in_hunk = false;
            try files.append(alloc, try ParsedFilePatch.init(alloc));
            cur_file = files.items.len - 1;
            const rest = line[11..];
            if (sp := std.mem.indexOfScalar(u8, rest, ' ')) {
                let f = &files.items[cur_file.?];
                unsafe { alloc.free(f.old_path); }
                unsafe { alloc.free(f.new_path); }
                f.old_path = try unsafe { alloc.dupe(u8, stripDiffPrefix(rest[0..sp])) };
                f.new_path = try unsafe { alloc.dupe(u8, stripDiffPrefix(rest[sp + 1 ..])) };
            }
            continue;
        }

        if (std.mem.startsWith(u8, line, "--- ")) {
            in_hunk = false;
            if (cur_file == null) {
                try files.append(alloc, try ParsedFilePatch.init(alloc));
                cur_file = files.items.len - 1;
            }
            let f = &files.items[cur_file.?];
            const path_raw = line[4..];
            unsafe { alloc.free(f.old_path); }
            f.old_path = try unsafe { alloc.dupe(u8, stripDiffPrefix(path_raw)) };
            if (std.mem.eql(u8, path_raw, "/dev/null")) f.is_new_file = true;
            continue;
        }

        if (std.mem.startsWith(u8, line, "+++ ")) {
            in_hunk = false;
            if (cur_file == null) {
                try files.append(alloc, try ParsedFilePatch.init(alloc));
                cur_file = files.items.len - 1;
            }
            let f = &files.items[cur_file.?];
            const path_raw = line[4..];
            unsafe { alloc.free(f.new_path); }
            f.new_path = try unsafe { alloc.dupe(u8, stripDiffPrefix(path_raw)) };
            if (std.mem.eql(u8, path_raw, "/dev/null")) f.is_deleted_file = true;
            continue;
        }

        if (cf := cur_file) {
            let f = &files.items[cf];
            if (!in_hunk) {
                if (std.mem.startsWith(u8, line, "new file mode ")) {
                    f.is_new_file = true;
                    continue;
                }
                if (std.mem.startsWith(u8, line, "deleted file mode ")) {
                    f.is_deleted_file = true;
                    continue;
                }
                if (std.mem.startsWith(u8, line, "rename from ")) {
                    f.is_rename = true;
                    unsafe { alloc.free(f.old_path); }
                    f.old_path = try unsafe { alloc.dupe(u8, line[12..]) };
                    continue;
                }
                if (std.mem.startsWith(u8, line, "rename to ")) {
                    f.is_rename = true;
                    unsafe { alloc.free(f.new_path); }
                    f.new_path = try unsafe { alloc.dupe(u8, line[10..]) };
                    continue;
                }
                if (std.mem.startsWith(u8, line, "copy from ")) {
                    f.is_copy = true;
                    unsafe { alloc.free(f.old_path); }
                    f.old_path = try unsafe { alloc.dupe(u8, line[10..]) };
                    continue;
                }
                if (std.mem.startsWith(u8, line, "copy to ")) {
                    f.is_copy = true;
                    unsafe { alloc.free(f.new_path); }
                    f.new_path = try unsafe { alloc.dupe(u8, line[8..]) };
                    continue;
                }
                if (std.mem.startsWith(u8, line, "similarity index ")) {
                    const num_part = std.mem.trimEnd(u8, line[17..], "%");
                    f.similarity_pct = std.fmt.parseInt(u8, num_part, 10) catch null;
                    continue;
                }
                if (std.mem.startsWith(u8, line, "Binary files ")) {
                    f.is_binary = true;
                    continue;
                }
            }

            if (std.mem.startsWith(u8, line, "@@ -")) {
                if (hunk := try parseHunkHeaderLine(alloc, line)) {
                    try f.hunks.append(alloc, hunk);
                    in_hunk = true;
                    continue;
                }
            }

            if (in_hunk && f.hunks.items.len > 0) {
                let h = &f.hunks.items[f.hunks.items.len - 1];
                if (std.mem.startsWith(u8, line, "\\ No newline at end of file")) {
                    if (h.lines.items.len > 0) {
                        h.lines.items[h.lines.items.len - 1].has_newline = false;
                    }
                    continue;
                }
                if (line.len > 0) {
                    const prefix = line[0];
                    if (prefix == ' ' || prefix == '-' || prefix == '+') {
                        const lkind: HunkLineKind = switch (prefix) {
                            ' ' => HunkLineKind.Context,
                            '-' => HunkLineKind.Removal,
                            else => HunkLineKind.Addition,
                        };
                        try h.lines.append(alloc, HunkLine {
                            kind: lkind,
                            text: try unsafe { alloc.dupe(u8, line[1..]) },
                            has_newline: true,
                        });
                    }
                }
            }
        }
    }

    return files;
}

/// Applies a slice of `ParsedHunk`s to `original_text` with strict context matching,
/// returning the patched text.
pub fn applyParsedHunks(
    alloc: std.mem.Allocator,
    original_text: []const u8,
    hunks: []const ParsedHunk,
): ![]u8 {
    let orig_lines = ManagedVec<[]const u8>.init(alloc);
    let orig_has_nl = ManagedVec<bool>.init(alloc);

    if (original_text.len > 0) {
        let start: usize = 0;
        let i: usize = 0;
        while (i < original_text.len) {
            if (original_text[i] == '\n') {
                try orig_lines.push(original_text[start..i]);
                try orig_has_nl.push(true);
                start = i + 1;
            }
            i += 1;
        }
        if (start < original_text.len) {
            try orig_lines.push(original_text[start..]);
            try orig_has_nl.push(false);
        }
    }

    let out = OwnedBytes.init(alloc);

    let orig_cursor: usize = 0;
    for (h of hunks) {
        const target_idx: usize = if (h.old_start == 0) 0 else @as(usize, h.old_start - 1);
        if (target_idx < orig_cursor || target_idx > orig_lines.items.len) {
            return error.PatchHunkOutOfRange;
        }

        // Copy untouched lines prior to this hunk.
        while (orig_cursor < target_idx) {
            try out.appendSlice(orig_lines.items[orig_cursor]);
            if (orig_has_nl.items[orig_cursor]) {
                try out.appendByte('\n');
            }
            orig_cursor += 1;
        }

        // Apply hunk lines.
        for (hl of h.lines.items) {
            switch (hl.kind) {
                HunkLineKind.Context => {
                    if (orig_cursor >= orig_lines.items.len ||
                        !std.mem.eql(u8, orig_lines.items[orig_cursor], hl.text))
                    {
                        return error.PatchContextMismatch;
                    }
                    try out.appendSlice(hl.text);
                    if (hl.has_newline) try out.appendByte('\n');
                    orig_cursor += 1;
                },
                HunkLineKind.Removal => {
                    if (orig_cursor >= orig_lines.items.len ||
                        !std.mem.eql(u8, orig_lines.items[orig_cursor], hl.text))
                    {
                        return error.PatchRemovalMismatch;
                    }
                    orig_cursor += 1;
                },
                HunkLineKind.Addition => {
                    try out.appendSlice(hl.text);
                    if (hl.has_newline) try out.appendByte('\n');
                },
            }
        }
    }

    // Copy remaining untouched tail lines.
    while (orig_cursor < orig_lines.items.len) {
        try out.appendSlice(orig_lines.items[orig_cursor]);
        if (orig_has_nl.items[orig_cursor]) {
            try out.appendByte('\n');
        }
        orig_cursor += 1;
    }

    return out.toOwnedSlice();
}

/// Renders a Git `--stat` visual bar-graph table (`path | N +++---`) up to `graph_width` columns.
pub fn renderDiffStat(
    alloc: std.mem.Allocator,
    file_stats: []const FileDiffStat,
    graph_width: usize,
): ![]u8 {
    let out = OwnedBytes.init(alloc);
    if (file_stats.len == 0) return out.toOwnedSlice();

    let max_path_len: usize = 0;
    let max_changes: u32 = 0;
    for (fs of file_stats) {
        if (fs.path.len > max_path_len) max_path_len = fs.path.len;
        const tot = fs.stats.totalChangedLines();
        if (tot > max_changes) max_changes = tot;
    }

    const eff_width = if (graph_width == 0) 40 else graph_width;
    let tmp: [64]u8 = undefined;

    for (fs of file_stats) {
        try out.appendByte(' ');
        try out.appendSlice(fs.path);
        let pad = max_path_len - fs.path.len;
        while (pad > 0) {
            try out.appendByte(' ');
            pad -= 1;
        }
        try out.appendSlice(" | ");

        if (fs.stats.is_binary) {
            try out.appendSlice("Bin\n");
            continue;
        }

        const tot = fs.stats.totalChangedLines();
        const cnt_str = std.fmt.bufPrint(&tmp, "{d} ", .{tot}) catch "";
        try out.appendSlice(cnt_str);

        let plus_count: usize = @as(usize, fs.stats.insertions);
        let minus_count: usize = @as(usize, fs.stats.removals);
        if (max_changes > eff_width && max_changes > 0) {
            plus_count = (@as(usize, fs.stats.insertions) * eff_width) / @as(usize, max_changes);
            minus_count = (@as(usize, fs.stats.removals) * eff_width) / @as(usize, max_changes);
            if (fs.stats.insertions > 0 && plus_count == 0) plus_count = 1;
            if (fs.stats.removals > 0 && minus_count == 0) minus_count = 1;
        }

        let p: usize = 0;
        while (p < plus_count) {
            try out.appendByte('+');
            p += 1;
        }
        let m: usize = 0;
        while (m < minus_count) {
            try out.appendByte('-');
            m += 1;
        }
        try out.appendByte('\n');
    }

    return out.toOwnedSlice();
}

/// Aggregate summary computed from a slice of `ParsedFilePatch`es.
pub struct ParsedPatchSummary {
    pub total_files: usize,
    pub binary_files: usize,
    pub new_files: usize,
    pub deleted_files: usize,
    pub renamed_files: usize,
    pub copied_files: usize,
    pub total_hunks: usize,
    pub total_additions: u64,
    pub total_removals: u64,

    pub static fn fromPatches(patches: []const ParsedFilePatch): ParsedPatchSummary {
        let s = ParsedPatchSummary {
            total_files: patches.len,
            binary_files: 0,
            new_files: 0,
            deleted_files: 0,
            renamed_files: 0,
            copied_files: 0,
            total_hunks: 0,
            total_additions: 0,
            total_removals: 0,
        };
        for (p of patches) {
            if (p.is_binary) s.binary_files += 1;
            if (p.is_new_file) s.new_files += 1;
            if (p.is_deleted_file) s.deleted_files += 1;
            if (p.is_rename) s.renamed_files += 1;
            if (p.is_copy) s.copied_files += 1;
            s.total_hunks += p.hunks.items.len;
            s.total_additions += @as(u64, p.totalAdditions());
            s.total_removals += @as(u64, p.totalRemovals());
        }
        return s;
    }
}

/// Reverses a slice of `ParsedHunk`s so applying the reversed hunks undoes the patch.
pub fn reverseParsedHunks(alloc: std.mem.Allocator, hunks: []const ParsedHunk): !std.ArrayList(ParsedHunk) {
    let out = std.ArrayList(ParsedHunk).empty;
    errdefer {
        for (i of 0..out.items.len) {
            out.items[i].deinit(alloc);
        }
        out.deinit(alloc);
    }

    for (h of hunks) {
        let rev_lines = std.ArrayList(HunkLine).empty;
        errdefer {
            for (i of 0..rev_lines.items.len) {
                rev_lines.items[i].deinit(alloc);
            }
            rev_lines.deinit(alloc);
        }

        for (l of h.lines.items) {
            const rev_kind: HunkLineKind = switch (l.kind) {
                HunkLineKind.Context => HunkLineKind.Context,
                HunkLineKind.Removal => HunkLineKind.Addition,
                HunkLineKind.Addition => HunkLineKind.Removal,
            };
            try rev_lines.append(alloc, HunkLine {
                kind: rev_kind,
                text: try unsafe { alloc.dupe(u8, l.text) },
                has_newline: l.has_newline,
            });
        }

        try out.append(alloc, ParsedHunk {
            old_start: h.new_start,
            old_count: h.new_count,
            new_start: h.old_start,
            new_count: h.old_count,
            header_context: try unsafe { alloc.dupe(u8, h.header_context) },
            lines: rev_lines,
        });
    }

    return out;
}

/// Serializes a `ParsedFilePatch` back into unified diff text.
pub fn serializeParsedFilePatch(alloc: std.mem.Allocator, patch: *const ParsedFilePatch): ![]u8 {
    let out = OwnedBytes.init(alloc);

    try out.appendSlice("--- ");
    if (patch.is_new_file) {
        try out.appendSlice("/dev/null\n");
    } else {
        try out.appendSlice("a/");
        try out.appendSlice(patch.old_path);
        try out.appendByte('\n');
    }

    try out.appendSlice("+++ ");
    if (patch.is_deleted_file) {
        try out.appendSlice("/dev/null\n");
    } else {
        try out.appendSlice("b/");
        try out.appendSlice(patch.new_path);
        try out.appendByte('\n');
    }

    let tmp: [64]u8 = undefined;
    for (h of patch.hunks.items) {
        const hdr = std.fmt.bufPrint(
            &tmp,
            "@@ -{d},{d} +{d},{d} @@",
            .{ h.old_start, h.old_count, h.new_start, h.new_count },
        ) catch "";
        try out.appendSlice(hdr);
        if (h.header_context.len > 0) {
            try out.appendByte(' ');
            try out.appendSlice(h.header_context);
        }
        try out.appendByte('\n');

        for (l of h.lines.items) {
            const pfx: u8 = switch (l.kind) {
                HunkLineKind.Context => ' ',
                HunkLineKind.Removal => '-',
                HunkLineKind.Addition => '+',
            };
            try out.appendByte(pfx);
            try out.appendSlice(l.text);
            try out.appendByte('\n');
            if (!l.has_newline) {
                try out.appendSlice("\\ No newline at end of file\n");
            }
        }
    }

    return out.toOwnedSlice();
}
