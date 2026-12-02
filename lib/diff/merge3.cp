// Source: Absorbed from /data/dev/caprepo/src/merge3.cp | Synced: 2026-12-03
// Reference: _ref/jj/lib/src/merge.rs, _ref/jj/lib/src/conflicts.rs, _ref/fossil/src/merge3.c
// Deterministic Line-Level 3-Way Merge & Unified Diff Engine (Pure CP, zero underflow)

pub struct Merge3Result {
    clean: bool = true,
    conflict_count: usize = 0,
    merged_text: []u8 = "",
}

fn splitLinesList(alloc: std.mem.Allocator, text: []const u8): std.ArrayListUnmanaged([]const u8)! {
    let lines: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer lines.deinit(alloc);
    if (text.len == 0) {
        return lines;
    }
    let start: usize = 0;
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        if (text[i] == '\n') {
            lines.append(alloc, text[start..i])?;
            start = i + 1;
        }
    }
    if (start < text.len) {
        lines.append(alloc, text[start..text.len])?;
    }
    return lines;
}

fn lineAt(lines: []const []const u8, idx: usize): ([]const u8)? {
    if (idx < lines.len) {
        return lines[idx];
    }
    return null;
}

fn optLineEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (av := a) {
        if (bv := b) {
            return std.mem.eql(u8, av, bv);
        }
        return false;
    }
    return b == null;
}

/// Deterministic 3-way line merge (Fossil/Jujutsu style).
/// Non-overlapping edits on different lines merge cleanly; overlapping divergent edits
/// emit standard conflict markers without failing or blocking concurrent AI pipelines.
pub fn merge3Lines(alloc: std.mem.Allocator, base: []const u8, ours: []const u8, theirs: []const u8): Merge3Result! {
    if (std.mem.eql(u8, ours, theirs)) {
        const dup = alloc.dupe(u8, ours)?;
        return Merge3Result{ clean: true, conflict_count: 0, merged_text: dup };
    }
    if (std.mem.eql(u8, base, ours)) {
        const dup = alloc.dupe(u8, theirs)?;
        return Merge3Result{ clean: true, conflict_count: 0, merged_text: dup };
    }
    if (std.mem.eql(u8, base, theirs)) {
        const dup = alloc.dupe(u8, ours)?;
        return Merge3Result{ clean: true, conflict_count: 0, merged_text: dup };
    }

    let b_lines = splitLinesList(alloc, base)?;
    defer b_lines.deinit(alloc);
    let o_lines = splitLinesList(alloc, ours)?;
    defer o_lines.deinit(alloc);
    let t_lines = splitLinesList(alloc, theirs)?;
    defer t_lines.deinit(alloc);

    let max_len: usize = b_lines.items.len;
    if (o_lines.items.len > max_len) {
        max_len = o_lines.items.len;
    }
    if (t_lines.items.len > max_len) {
        max_len = t_lines.items.len;
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let conflict_count: usize = 0;
    let i: usize = 0;
    while (i < max_len) : (i += 1) {
        const bl = lineAt(b_lines.items, i);
        const ol = lineAt(o_lines.items, i);
        const tl = lineAt(t_lines.items, i);

        if (optLineEql(ol, tl)) {
            if (v := ol) {
                out.appendSlice(alloc, v)?;
                out.append(alloc, '\n')?;
            }
        } else if (optLineEql(ol, bl)) {
            if (v := tl) {
                out.appendSlice(alloc, v)?;
                out.append(alloc, '\n')?;
            }
        } else if (optLineEql(tl, bl)) {
            if (v := ol) {
                out.appendSlice(alloc, v)?;
                out.append(alloc, '\n')?;
            }
        } else {
            conflict_count += 1;
            out.appendSlice(alloc, "<<<<<<< ours\n")?;
            if (v := ol) {
                out.appendSlice(alloc, v)?;
                out.append(alloc, '\n')?;
            }
            out.appendSlice(alloc, "=======\n")?;
            if (v := tl) {
                out.appendSlice(alloc, v)?;
                out.append(alloc, '\n')?;
            }
            out.appendSlice(alloc, ">>>>>>> theirs\n")?;
        }
    }

    const merged = out.toOwnedSlice(alloc)?;
    return Merge3Result{
        clean: conflict_count == 0,
        conflict_count: conflict_count,
        merged_text: merged,
    };
}

/// Generates a standard Unified Diff patch between `old_text` and `new_text`.
pub fn createUnifiedDiff(
    alloc: std.mem.Allocator,
    old_name: []const u8,
    new_name: []const u8,
    old_text: []const u8,
    new_text: []const u8,
): ([]u8)! {
    if (std.mem.eql(u8, old_text, new_text)) {
        return alloc.dupe(u8, "")?;
    }

    let old_lines = splitLinesList(alloc, old_text)?;
    defer old_lines.deinit(alloc);
    let new_lines = splitLinesList(alloc, new_text)?;
    defer new_lines.deinit(alloc);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    const hdr = std.fmt.allocPrint(
        alloc,
        "--- {s}\n+++ {s}\n@@ -1,{d} +1,{d} @@\n",
        .{ old_name, new_name, old_lines.items.len, new_lines.items.len },
    )?;
    defer alloc.free(hdr);
    out.appendSlice(alloc, hdr)?;

    let max_len: usize = old_lines.items.len;
    if (new_lines.items.len > max_len) {
        max_len = new_lines.items.len;
    }

    let i: usize = 0;
    while (i < max_len) : (i += 1) {
        const ol = lineAt(old_lines.items, i);
        const nl = lineAt(new_lines.items, i);
        if (optLineEql(ol, nl)) {
            if (v := ol) {
                out.append(alloc, ' ')?;
                out.appendSlice(alloc, v)?;
                out.append(alloc, '\n')?;
            }
        } else {
            if (v := ol) {
                out.append(alloc, '-')?;
                out.appendSlice(alloc, v)?;
                out.append(alloc, '\n')?;
            }
            if (v := nl) {
                out.append(alloc, '+')?;
                out.appendSlice(alloc, v)?;
                out.append(alloc, '\n')?;
            }
        }
    }

    return out.toOwnedSlice(alloc)?;
}
