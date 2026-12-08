// Git patch, raw, name-status, numstat, shortstat, and stat renderers (`blob/unified_diff/*`).

const std = @import("std");
import { ObjectId } from "gix-hash";
import { EntryMode } from "gix-object";
import { ObjectKind, ObjectFinder } from "gix-traverse";
import {
    Algorithm,
    DiffLineStats,
    UnifiedDiffOptions,
    computeBlobLineStats,
    renderUnifiedDiffDetailed,
    isBinaryData,
} from "./blob_unified.cp";
import { EmittedChangeKind, EmittedChange } from "./rewrites_tracker.cp";

/// Options for rendering full Git-format patches (`diff --git ...`).
pub struct GitPatchOptions {
    pub algorithm: Algorithm,
    pub context_lines: u32,
    pub abbrev_len: usize,
    pub src_prefix: []const u8,
    pub dst_prefix: []const u8,
    pub show_binary_notice: bool,

    pub static fn defaultValue(): GitPatchOptions {
        return GitPatchOptions {
            algorithm: Algorithm.Histogram,
            context_lines: 3,
            abbrev_len: 7,
            src_prefix: "a/",
            dst_prefix: "b/",
            show_binary_notice: true,
        };
    }
}

/// Formats an `EntryMode` as a 6-digit octal Git mode string (`100644`, `100755`, `120000`, `040000`, `160000`).
pub fn formatOctalMode(mode: EntryMode, buf: *[6]u8): []const u8 {
    let v = mode.raw;
    let i: usize = 6;
    while (i > 0) {
        i -= 1;
        buf.*[i] = @as(u8, @intCast(v & 7)) + '0';
        v >>= 3;
    }
    return buf[0..6];
}

/// Formats an abbreviated hex prefix of an `ObjectId` into `buf` (`abbrev_len` clamped to full hex length).
pub fn formatAbbrevOid(id: ObjectId, abbrev_len: usize, buf: *[64]u8): []const u8 {
    const full = id.hexToBuf(buf[0..]);
    const n = if (abbrev_len > 0 && abbrev_len < full.len) abbrev_len else full.len;
    return full[0..n];
}

/// Returns the single-letter (or `R100`/`C095`) Git `--name-status` code for a change.
pub fn formatChangeStatusCode(ch: *const EmittedChange, buf: *[8]u8): []const u8 {
    switch (ch.kind) {
        EmittedChangeKind.Addition => {
            buf.*[0] = 'A';
            return buf[0..1];
        },
        EmittedChangeKind.Deletion => {
            buf.*[0] = 'D';
            return buf[0..1];
        },
        EmittedChangeKind.Modification => {
            buf.*[0] = 'M';
            return buf[0..1];
        },
        EmittedChangeKind.Rewrite => {
            const pct: u8 = if (s := ch.similarity) s.percentage() else 100;
            const prefix: u8 = if (ch.copy) 'C' else 'R';
            buf.*[0] = prefix;
            buf.*[1] = (pct / 100) + '0';
            buf.*[2] = ((pct / 10) % 10) + '0';
            buf.*[3] = (pct % 10) + '0';
            return buf[0..4];
        },
    }
}

/// Renders `--name-status` lines for a slice of resolved changes.
pub fn renderNameStatus(alloc: std.mem.Allocator, changes: []const EmittedChange): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let code_buf: [8]u8 = undefined;

    for (ch of changes) {
        const code = formatChangeStatusCode(&ch, &code_buf);
        try out.appendSlice(alloc, code);
        try out.append(alloc, '\t');
        if (ch.kind == EmittedChangeKind.Rewrite) {
            if (src := ch.source_location) {
                try out.appendSlice(alloc, src);
                try out.append(alloc, '\t');
            }
        }
        try out.appendSlice(alloc, ch.location);
        try out.append(alloc, '\n');
    }
    return out.toOwnedSlice(alloc);
}

/// Renders `--raw` format lines (`:<old_mode> <new_mode> <old_oid> <new_oid> <status>\t<path>`).
pub fn renderRawFormat(
    alloc: std.mem.Allocator,
    changes: []const EmittedChange,
    abbrev_len: usize,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    let m1_buf: [6]u8 = undefined;
    let m2_buf: [6]u8 = undefined;
    let h1_buf: [64]u8 = undefined;
    let h2_buf: [64]u8 = undefined;
    let code_buf: [8]u8 = undefined;

    for (ch of changes) {
        const zero_oid = ObjectId.nullId(ch.id.kind());
        let old_mode_str: []const u8 = "000000";
        let new_mode_str: []const u8 = "000000";
        let old_id = zero_oid;
        let new_id = zero_oid;

        switch (ch.kind) {
            EmittedChangeKind.Addition => {
                new_mode_str = formatOctalMode(ch.entry_mode, &m2_buf);
                new_id = ch.id;
            },
            EmittedChangeKind.Deletion => {
                old_mode_str = formatOctalMode(ch.entry_mode, &m1_buf);
                old_id = ch.id;
            },
            EmittedChangeKind.Modification, EmittedChangeKind.Rewrite => {
                if (ch.source_entry_mode != null) {
                    old_mode_str = formatOctalMode(ch.source_entry_mode.?, &m1_buf);
                }
                new_mode_str = formatOctalMode(ch.entry_mode, &m2_buf);
                if (ch.source_id != null) {
                    old_id = ch.source_id.?;
                }
                new_id = ch.id;
            },
        }

        try out.append(alloc, ':');
        try out.appendSlice(alloc, old_mode_str);
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, new_mode_str);
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, formatAbbrevOid(old_id, abbrev_len, &h1_buf));
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, formatAbbrevOid(new_id, abbrev_len, &h2_buf));
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, formatChangeStatusCode(&ch, &code_buf));
        try out.append(alloc, '\t');
        if (ch.kind == EmittedChangeKind.Rewrite) {
            if (src := ch.source_location) {
                try out.appendSlice(alloc, src);
                try out.append(alloc, '\t');
            }
        }
        try out.appendSlice(alloc, ch.location);
        try out.append(alloc, '\n');
    }
    return out.toOwnedSlice(alloc);
}

/// Per-file statistics entry used by `--numstat`, `--stat`, and `--shortstat`.
pub struct FileDiffStat {
    pub path: []u8,
    pub source_path: ([]u8)?,
    pub stats: DiffLineStats,
    pub kind: EmittedChangeKind,
    pub is_copy: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.path);
        if (sp := _.source_path) {
            alloc.free(sp);
        }
    }
}

/// Loads blob bytes for `id` from `finder` into `out` (returns empty slice for null/missing).
fn loadBlobBytes(
    alloc: std.mem.Allocator,
    finder: ObjectFinder,
    id: ObjectId,
    out: *std.ArrayList(u8),
): !void {
    out.clearRetainingCapacity();
    if (id.isNull()) return;
    * = finder.find(id.asOid(), out, alloc);
}

/// Computes `FileDiffStat` for every change in `changes` using `finder`.
pub fn computeFileDiffStats(
    alloc: std.mem.Allocator,
    changes: []const EmittedChange,
    finder: ObjectFinder,
    algorithm: Algorithm,
): !std.ArrayList(FileDiffStat) {
    let out = std.ArrayList(FileDiffStat).empty;
    errdefer {
        for (i of 0..out.items.len) {
            out.items[i].deinit(alloc);
        }
        out.deinit(alloc);
    }

    let old_buf = std.ArrayList(u8).empty;
    defer old_buf.deinit(alloc);
    let new_buf = std.ArrayList(u8).empty;
    defer new_buf.deinit(alloc);

    for (ch of changes) {
        old_buf.clearRetainingCapacity();
        new_buf.clearRetainingCapacity();
        switch (ch.kind) {
            EmittedChangeKind.Addition => {
                try loadBlobBytes(alloc, finder, ch.id, &new_buf);
            },
            EmittedChangeKind.Deletion => {
                try loadBlobBytes(alloc, finder, ch.id, &old_buf);
            },
            EmittedChangeKind.Modification, EmittedChangeKind.Rewrite => {
                if (sid := ch.source_id) {
                    try loadBlobBytes(alloc, finder, sid, &old_buf);
                }
                try loadBlobBytes(alloc, finder, ch.id, &new_buf);
            },
        }
        const st = try computeBlobLineStats(alloc, old_buf.items, new_buf.items, algorithm);
        const dup_path = try alloc.dupe(u8, ch.location);
        errdefer alloc.free(dup_path);
        let dup_src: ([]u8)? = null;
        if (sl := ch.source_location) {
            dup_src = try alloc.dupe(u8, sl);
        }
        try out.append(alloc, FileDiffStat {
            path: dup_path,
            source_path: dup_src,
            stats: st,
            kind: ch.kind,
            is_copy: ch.copy,
        });
    }
    return out;
}

/// Renders `--numstat` lines (`<ins>\t<del>\t<path>` or `-\t-\t<path>` for binary).
pub fn renderNumstat(alloc: std.mem.Allocator, file_stats: []const FileDiffStat): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let tmp: [64]u8 = undefined;

    for (fs of file_stats) {
        if (fs.stats.is_binary) {
            try out.appendSlice(alloc, "-\t-\t");
        } else {
            const line = std.fmt.bufPrint(&tmp, "{d}\t{d}\t", .{ fs.stats.insertions, fs.stats.removals }) catch "";
            try out.appendSlice(alloc, line);
        }
        if (sp := fs.source_path) {
            try out.appendSlice(alloc, sp);
            try out.appendSlice(alloc, " => ");
        }
        try out.appendSlice(alloc, fs.path);
        try out.append(alloc, '\n');
    }
    return out.toOwnedSlice(alloc);
}

/// Renders a `--shortstat` summary line (`N files changed, X insertions(+), Y deletions(-)`).
pub fn renderShortstat(alloc: std.mem.Allocator, file_stats: []const FileDiffStat): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    if (file_stats.len == 0) return out.toOwnedSlice(alloc);

    let total_ins: u64 = 0;
    let total_del: u64 = 0;
    for (fs of file_stats) {
        total_ins += @as(u64, fs.stats.insertions);
        total_del += @as(u64, fs.stats.removals);
    }

    let tmp: [128]u8 = undefined;
    const files_str = std.fmt.bufPrint(
        &tmp,
        " {d} file{s} changed",
        .{ file_stats.len, if (file_stats.len == 1) "" else "s" },
    ) catch "";
    try out.appendSlice(alloc, files_str);

    if (total_ins > 0) {
        const ins_str = std.fmt.bufPrint(
            &tmp,
            ", {d} insertion{s}(+)",
            .{ total_ins, if (total_ins == 1) "" else "s" },
        ) catch "";
        try out.appendSlice(alloc, ins_str);
    }
    if (total_del > 0) {
        const del_str = std.fmt.bufPrint(
            &tmp,
            ", {d} deletion{s}(-)",
            .{ total_del, if (total_del == 1) "" else "s" },
        ) catch "";
        try out.appendSlice(alloc, del_str);
    }
    try out.append(alloc, '\n');
    return out.toOwnedSlice(alloc);
}

/// Renders a complete Git unified patch (`diff --git ...`) for a slice of resolved changes.
pub fn renderGitPatch(
    alloc: std.mem.Allocator,
    changes: []const EmittedChange,
    finder: ObjectFinder,
    opts: GitPatchOptions,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    let old_buf = std.ArrayList(u8).empty;
    defer old_buf.deinit(alloc);
    let new_buf = std.ArrayList(u8).empty;
    defer new_buf.deinit(alloc);

    let m1_buf: [6]u8 = undefined;
    let m2_buf: [6]u8 = undefined;
    let h1_buf: [64]u8 = undefined;
    let h2_buf: [64]u8 = undefined;
    let pct_buf: [32]u8 = undefined;

    for (ch of changes) {
        const a_rel = ch.source_location orelse ch.location;
        const b_rel = ch.location;

        try out.appendSlice(alloc, "diff --git ");
        try out.appendSlice(alloc, opts.src_prefix);
        try out.appendSlice(alloc, a_rel);
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, opts.dst_prefix);
        try out.appendSlice(alloc, b_rel);
        try out.append(alloc, '\n');

        old_buf.clearRetainingCapacity();
        new_buf.clearRetainingCapacity();
        const zero_oid = ObjectId.nullId(ch.id.kind());
        let old_id = zero_oid;
        let new_id = zero_oid;
        let show_mode_on_index = false;
        let index_mode = ch.entry_mode;

        switch (ch.kind) {
            EmittedChangeKind.Addition => {
                try out.appendSlice(alloc, "new file mode ");
                try out.appendSlice(alloc, formatOctalMode(ch.entry_mode, &m2_buf));
                try out.append(alloc, '\n');
                new_id = ch.id;
                try loadBlobBytes(alloc, finder, ch.id, &new_buf);
            },
            EmittedChangeKind.Deletion => {
                try out.appendSlice(alloc, "deleted file mode ");
                try out.appendSlice(alloc, formatOctalMode(ch.entry_mode, &m1_buf));
                try out.append(alloc, '\n');
                old_id = ch.id;
                try loadBlobBytes(alloc, finder, ch.id, &old_buf);
            },
            EmittedChangeKind.Modification => {
                if (sm := ch.source_entry_mode) {
                    if (sm.raw != ch.entry_mode.raw) {
                        try out.appendSlice(alloc, "old mode ");
                        try out.appendSlice(alloc, formatOctalMode(sm, &m1_buf));
                        try out.append(alloc, '\n');
                        try out.appendSlice(alloc, "new mode ");
                        try out.appendSlice(alloc, formatOctalMode(ch.entry_mode, &m2_buf));
                        try out.append(alloc, '\n');
                    } else {
                        show_mode_on_index = true;
                    }
                } else {
                    show_mode_on_index = true;
                }
                if (sid := ch.source_id) {
                    old_id = sid;
                    try loadBlobBytes(alloc, finder, sid, &old_buf);
                }
                new_id = ch.id;
                try loadBlobBytes(alloc, finder, ch.id, &new_buf);
            },
            EmittedChangeKind.Rewrite => {
                const pct: u8 = if (s := ch.similarity) s.percentage() else 100;
                const sline = std.fmt.bufPrint(&pct_buf, "similarity index {d}%\n", .{pct}) catch "";
                try out.appendSlice(alloc, sline);
                if (ch.copy) {
                    try out.appendSlice(alloc, "copy from ");
                    try out.appendSlice(alloc, a_rel);
                    try out.append(alloc, '\n');
                    try out.appendSlice(alloc, "copy to ");
                    try out.appendSlice(alloc, b_rel);
                    try out.append(alloc, '\n');
                } else {
                    try out.appendSlice(alloc, "rename from ");
                    try out.appendSlice(alloc, a_rel);
                    try out.append(alloc, '\n');
                    try out.appendSlice(alloc, "rename to ");
                    try out.appendSlice(alloc, b_rel);
                    try out.append(alloc, '\n');
                }
                if (sm := ch.source_entry_mode) {
                    if (sm.raw != ch.entry_mode.raw) {
                        try out.appendSlice(alloc, "old mode ");
                        try out.appendSlice(alloc, formatOctalMode(sm, &m1_buf));
                        try out.append(alloc, '\n');
                        try out.appendSlice(alloc, "new mode ");
                        try out.appendSlice(alloc, formatOctalMode(ch.entry_mode, &m2_buf));
                        try out.append(alloc, '\n');
                    }
                }
                if (sid := ch.source_id) {
                    old_id = sid;
                    try loadBlobBytes(alloc, finder, sid, &old_buf);
                }
                new_id = ch.id;
                try loadBlobBytes(alloc, finder, ch.id, &new_buf);
            },
        }

        if (!old_id.eql(new_id)) {
            try out.appendSlice(alloc, "index ");
            try out.appendSlice(alloc, formatAbbrevOid(old_id, opts.abbrev_len, &h1_buf));
            try out.appendSlice(alloc, "..");
            try out.appendSlice(alloc, formatAbbrevOid(new_id, opts.abbrev_len, &h2_buf));
            if (show_mode_on_index) {
                try out.append(alloc, ' ');
                try out.appendSlice(alloc, formatOctalMode(index_mode, &m2_buf));
            }
            try out.append(alloc, '\n');

            if (isBinaryData(old_buf.items) || isBinaryData(new_buf.items)) {
                if (opts.show_binary_notice) {
                    try out.appendSlice(alloc, "Binary files ");
                    try out.appendSlice(alloc, if (ch.kind == EmittedChangeKind.Addition) "/dev/null" else opts.src_prefix);
                    if (ch.kind != EmittedChangeKind.Addition) try out.appendSlice(alloc, a_rel);
                    try out.appendSlice(alloc, " and ");
                    try out.appendSlice(alloc, if (ch.kind == EmittedChangeKind.Deletion) "/dev/null" else opts.dst_prefix);
                    if (ch.kind != EmittedChangeKind.Deletion) try out.appendSlice(alloc, b_rel);
                    try out.appendSlice(alloc, " differ\n");
                }
            } else {
                let old_hdr = std.ArrayList(u8).empty;
                defer old_hdr.deinit(alloc);
                let new_hdr = std.ArrayList(u8).empty;
                defer new_hdr.deinit(alloc);

                if (ch.kind == EmittedChangeKind.Addition) {
                    try old_hdr.appendSlice(alloc, "/dev/null");
                } else {
                    try old_hdr.appendSlice(alloc, opts.src_prefix);
                    try old_hdr.appendSlice(alloc, a_rel);
                }
                if (ch.kind == EmittedChangeKind.Deletion) {
                    try new_hdr.appendSlice(alloc, "/dev/null");
                } else {
                    try new_hdr.appendSlice(alloc, opts.dst_prefix);
                    try new_hdr.appendSlice(alloc, b_rel);
                }

                let uopts = UnifiedDiffOptions.defaultValue();
                uopts.algorithm = opts.algorithm;
                uopts.context.before = opts.context_lines;
                uopts.context.after = opts.context_lines;
                uopts.include_file_headers = true;
                uopts.old_path = old_hdr.items;
                uopts.new_path = new_hdr.items;

                const body = try renderUnifiedDiffDetailed(alloc, old_buf.items, new_buf.items, uopts);
                defer alloc.free(body);
                try out.appendSlice(alloc, body);
            }
        }
    }

    return out.toOwnedSlice(alloc);
}
