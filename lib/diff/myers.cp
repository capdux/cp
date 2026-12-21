// Source: cp/lib/diff/myers.cp (Myers O(ND) Line & Word Diff Engine)
// Pure CP zero-external-dependency Myers O(ND) shortest edit script engine
// with prefix/suffix trimming and 64-bit FNV-1a line hashing optimization.

const std = @import("std");
import { ManagedVec } from "cap:col";

/// Errors returned by diffing, unified patch parsing/application, and 3-way merge.
pub err DiffError {
    InvalidPatch,
    HunkMismatch,
    ContextConflict,
    OutOfMemory,
}

/// Kind of a single edit operation in a diff sequence.
pub enum DiffOpKind: u8 {
    Equal = 0,
    Insert = 1,
    Delete = 2,
}

/// A single edit operation produced by `DiffEngine.diffLines` or `DiffEngine.diffWords`.
pub struct DiffEdit {
    kind: DiffOpKind = DiffOpKind.Equal,
    text: string = "",
    old_line: usize = 0,
    new_line: usize = 0,
}

/// Summary statistics for a sequence of `DiffEdit` operations.
pub struct DiffStats {
    equal_count: usize = 0,
    insert_count: usize = 0,
    delete_count: usize = 0,
}

const MYERS_MAX_D: usize = 4096;

fn hashBytes(s: string): u64 {
    let h: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < s.len) {
        h = (h ^ u64(s[i])) *% 1099511628211;
        i += 1;
    }
    return h;
}

fn isWhitespaceByte(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r';
}

fn isWordByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') ||
           (b >= 'A' && b <= 'Z') ||
           (b >= '0' && b <= '9') ||
           b == '_' ||
           b >= 0x80;
}

fn trimTrailingCr(s: string): string {
    if (s.len > 0 && s[s.len - 1] == '\r') {
        return s[0..s.len - 1];
    }
    return s;
}

/// Splits `text` into lines (without trailing `\n` or `\r\n`), returning an owned slice of line slices.
pub fn splitLinesAlloc(alloc: std.mem.Allocator, text: string): ([]string) ! DiffError {
    if (text.len == 0) {
        return unsafe { alloc.alloc(string, 0) } catch return DiffError.OutOfMemory;
    }

    let list = ManagedVec<string>.init(alloc);
    defer list.deinit();

    let start: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == '\n') {
            const line = trimTrailingCr(text[start..i]);
            list.push(line) catch return DiffError.OutOfMemory;
            start = i + 1;
        }
        i += 1;
    }

    // If text does not end with '\n', emit the final unterminated line.
    if (start < text.len) {
        const line = trimTrailingCr(text[start..text.len]);
        list.push(line) catch return DiffError.OutOfMemory;
    }

    return unsafe { alloc.dupe(string, list.asSlice()) } catch return DiffError.OutOfMemory;
}

/// Splits `text` into lossless word/whitespace/punctuation tokens.
pub fn tokenizeWordsAlloc(alloc: std.mem.Allocator, text: string): ([]string) ! DiffError {
    let list = ManagedVec<string>.init(alloc);
    defer list.deinit();

    let i: usize = 0;
    while (i < text.len) {
        const start = i;
        const b = text[i];
        if (isWhitespaceByte(b)) {
            i += 1;
            while (i < text.len && isWhitespaceByte(text[i])) {
                i += 1;
            }
        } else if (isWordByte(b)) {
            i += 1;
            while (i < text.len && isWordByte(text[i])) {
                i += 1;
            }
        } else {
            i += 1;
        }
        list.push(text[start..i]) catch return DiffError.OutOfMemory;
    }

    return unsafe { alloc.dupe(string, list.asSlice()) } catch return DiffError.OutOfMemory;
}

fn diffTokenSlices(alloc: std.mem.Allocator, old_tokens: []const string, new_tokens: []const string): ([]DiffEdit) ! DiffError {
    const old_len = old_tokens.len;
    const new_len = new_tokens.len;

    let prefix: usize = 0;
    while (prefix < old_len && prefix < new_len && std.mem.eql(u8, old_tokens[prefix], new_tokens[prefix])) {
        prefix += 1;
    }

    let suffix: usize = 0;
    while (prefix + suffix < old_len &&
           prefix + suffix < new_len &&
           std.mem.eql(u8, old_tokens[old_len - 1 - suffix], new_tokens[new_len - 1 - suffix]))
    {
        suffix += 1;
    }

    const mid_old_len = old_len - prefix - suffix;
    const mid_new_len = new_len - prefix - suffix;

    let out = ManagedVec<DiffEdit>.init(alloc);
    defer out.deinit();

    // Emit common prefix
    let pi: usize = 0;
    while (pi < prefix) {
        out.push(DiffEdit{
            kind: DiffOpKind.Equal,
            text: old_tokens[pi],
            old_line: pi + 1,
            new_line: pi + 1,
        }) catch return DiffError.OutOfMemory;
        pi += 1;
    }

    if (mid_old_len == 0 && mid_new_len == 0) {
        // Nothing in the middle
    } else if (mid_old_len == 0) {
        let ni: usize = 0;
        while (ni < mid_new_len) {
            out.push(DiffEdit{
                kind: DiffOpKind.Insert,
                text: new_tokens[prefix + ni],
                old_line: 0,
                new_line: prefix + ni + 1,
            }) catch return DiffError.OutOfMemory;
            ni += 1;
        }
    } else if (mid_new_len == 0) {
        let oi: usize = 0;
        while (oi < mid_old_len) {
            out.push(DiffEdit{
                kind: DiffOpKind.Delete,
                text: old_tokens[prefix + oi],
                old_line: prefix + oi + 1,
                new_line: 0,
            }) catch return DiffError.OutOfMemory;
            oi += 1;
        }
    } else {
        const mid_old = old_tokens[prefix .. prefix + mid_old_len];
        const mid_new = new_tokens[prefix .. prefix + mid_new_len];

        let old_hashes_vec = ManagedVec<u64>.init(alloc);
        defer old_hashes_vec.deinit();
        old_hashes_vec.ensureUnusedCapacity(mid_old_len) catch return DiffError.OutOfMemory;

        let new_hashes_vec = ManagedVec<u64>.init(alloc);
        defer new_hashes_vec.deinit();
        new_hashes_vec.ensureUnusedCapacity(mid_new_len) catch return DiffError.OutOfMemory;

        let hi: usize = 0;
        while (hi < mid_old_len) {
            old_hashes_vec.appendAssumeCapacity(hashBytes(mid_old[hi]));
            hi += 1;
        }
        hi = 0;
        while (hi < mid_new_len) {
            new_hashes_vec.appendAssumeCapacity(hashBytes(mid_new[hi]));
            hi += 1;
        }
        const old_hashes = old_hashes_vec.asSlice();
        const new_hashes = new_hashes_vec.asSlice();

        const total_len = mid_old_len + mid_new_len;
        const max_d = if (total_len < MYERS_MAX_D) total_len else MYERS_MAX_D;
        const v_len = 2 * max_d + 1;
        const offset: isize = isize(max_d);

        let v_vec = ManagedVec<isize>.init(alloc);
        defer v_vec.deinit();
        v_vec.ensureUnusedCapacity(v_len) catch return DiffError.OutOfMemory;
        let vi: usize = 0;
        while (vi < v_len) {
            v_vec.appendAssumeCapacity(0);
            vi += 1;
        }
        let v = v_vec.asMutSlice();

        let trace = ManagedVec<isize>.init(alloc);
        defer trace.deinit();
        let trace_starts = ManagedVec<usize>.init(alloc);
        defer trace_starts.deinit();

        let found = false;
        let found_d: usize = 0;
        let d: usize = 0;

        while (d <= max_d) {
            const d_s: isize = isize(d);
            const neg_d: isize = 0 - d_s;

            let k: isize = neg_d;
            while (k <= d_s) {
                const go_down = (k == neg_d) || (k != d_s && v[usize(offset + k - 1)] < v[usize(offset + k + 1)]);
                let x: isize = if (go_down) v[usize(offset + k + 1)] else v[usize(offset + k - 1)] + 1;
                let y: isize = x - k;

                while (x >= 0 && y >= 0 && usize(x) < mid_old_len && usize(y) < mid_new_len) {
                    const ux = usize(x);
                    const uy = usize(y);
                    if (old_hashes[ux] != new_hashes[uy]) {
                        break;
                    }
                    if (!std.mem.eql(u8, mid_old[ux], mid_new[uy])) {
                        break;
                    }
                    x += 1;
                    y += 1;
                }

                v[usize(offset + k)] = x;

                if (usize(x) >= mid_old_len && usize(y) >= mid_new_len) {
                    found = true;
                    found_d = d;
                    break;
                }
                k += 2;
            }

            if (found) {
                break;
            }

            // Snapshot completed step `d` (diagonals -d, -d+2, ..., +d) for backtracking step d+1
            trace_starts.push(trace.items.len) catch return DiffError.OutOfMemory;
            let tk: isize = neg_d;
            while (tk <= d_s) {
                trace.push(v[usize(offset + tk)]) catch return DiffError.OutOfMemory;
                tk += 2;
            }
            d += 1;
        }

        if (!found) {
            // Fallback for extreme edit distances exceeding MYERS_MAX_D
            let oi: usize = 0;
            while (oi < mid_old_len) {
                out.push(DiffEdit{
                    kind: DiffOpKind.Delete,
                    text: mid_old[oi],
                    old_line: prefix + oi + 1,
                    new_line: 0,
                }) catch return DiffError.OutOfMemory;
                oi += 1;
            }
            let ni: usize = 0;
            while (ni < mid_new_len) {
                out.push(DiffEdit{
                    kind: DiffOpKind.Insert,
                    text: mid_new[ni],
                    old_line: 0,
                    new_line: prefix + ni + 1,
                }) catch return DiffError.OutOfMemory;
                ni += 1;
            }
        } else {
            let rev_edits = ManagedVec<DiffEdit>.init(alloc);
            defer rev_edits.deinit();

            let cx: isize = isize(mid_old_len);
            let cy: isize = isize(mid_new_len);
            let bd: isize = isize(found_d);

            while (bd >= 0) {
                if (bd == 0) {
                    while (cx > 0 && cy > 0) {
                        cx -= 1;
                        cy -= 1;
                        const ux = usize(cx);
                        const uy = usize(cy);
                        rev_edits.push(DiffEdit{
                            kind: DiffOpKind.Equal,
                            text: mid_old[ux],
                            old_line: prefix + ux + 1,
                            new_line: prefix + uy + 1,
                        }) catch return DiffError.OutOfMemory;
                    }
                    break;
                }

                const prev_d: isize = bd - 1;
                const snap_start = trace_starts.items[usize(prev_d)];
                const k = cx - cy;
                const prev_left = if (k == -bd) 0 else trace.items[snap_start + usize(@divTrunc(k - 1 + prev_d, 2))];
                const prev_right = if (k == bd) 0 else trace.items[snap_start + usize(@divTrunc(k + 1 + prev_d, 2))];
                const go_down = (k == -bd) || (k != bd && prev_left < prev_right);
                const prev_k = if (go_down) k + 1 else k - 1;
                const prev_x = trace.items[snap_start + usize(@divTrunc(prev_k + prev_d, 2))];
                const prev_y = prev_x - prev_k;

                while (cx > prev_x && cy > prev_y && cx > 0 && cy > 0) {
                    cx -= 1;
                    cy -= 1;
                    const ux = usize(cx);
                    const uy = usize(cy);
                    rev_edits.push(DiffEdit{
                        kind: DiffOpKind.Equal,
                        text: mid_old[ux],
                        old_line: prefix + ux + 1,
                        new_line: prefix + uy + 1,
                    }) catch return DiffError.OutOfMemory;
                }

                if (cx == prev_x && cy > 0) {
                    cy -= 1;
                    const uy = usize(cy);
                    rev_edits.push(DiffEdit{
                        kind: DiffOpKind.Insert,
                        text: mid_new[uy],
                        old_line: 0,
                        new_line: prefix + uy + 1,
                    }) catch return DiffError.OutOfMemory;
                } else if (cx > 0) {
                    cx -= 1;
                    const ux = usize(cx);
                    rev_edits.push(DiffEdit{
                        kind: DiffOpKind.Delete,
                        text: mid_old[ux],
                        old_line: prefix + ux + 1,
                        new_line: 0,
                    }) catch return DiffError.OutOfMemory;
                }

                bd -= 1;
            }

            let ri = rev_edits.items.len;
            while (ri > 0) {
                ri -= 1;
                out.push(rev_edits.items[ri]) catch return DiffError.OutOfMemory;
            }
        }
    }

    // Emit common suffix
    let si: usize = 0;
    while (si < suffix) {
        const oi = old_len - suffix + si;
        const ni = new_len - suffix + si;
        out.push(DiffEdit{
            kind: DiffOpKind.Equal,
            text: old_tokens[oi],
            old_line: oi + 1,
            new_line: ni + 1,
        }) catch return DiffError.OutOfMemory;
        si += 1;
    }

    return unsafe { alloc.dupe(DiffEdit, out.asSlice()) } catch return DiffError.OutOfMemory;
}

/// Myers O(ND) line-level and word-level diff engine.
pub static class DiffEngine {
    /// Computes the shortest line-level edit script between `old_text` and `new_text`.
    pub fn diffLines(alloc: std.mem.Allocator, old_text: string, new_text: string): ([]DiffEdit) ! DiffError {
        const old_lines = splitLinesAlloc(alloc, old_text)?;
        defer {
            unsafe { alloc.free(old_lines); }
        }
        const new_lines = splitLinesAlloc(alloc, new_text)?;
        defer {
            unsafe { alloc.free(new_lines); }
        }
        return diffTokenSlices(alloc, old_lines, new_lines);
    }

    /// Computes a word/token-level edit script between `old_text` and `new_text`.
    pub fn diffWords(alloc: std.mem.Allocator, old_text: string, new_text: string): ([]DiffEdit) ! DiffError {
        const old_words = tokenizeWordsAlloc(alloc, old_text)?;
        defer {
            unsafe { alloc.free(old_words); }
        }
        const new_words = tokenizeWordsAlloc(alloc, new_text)?;
        defer {
            unsafe { alloc.free(new_words); }
        }
        return diffTokenSlices(alloc, old_words, new_words);
    }

    /// Computes summary counts of equal, inserted, and deleted operations.
    pub fn computeStats(edits: []const DiffEdit): DiffStats {
        let stats = DiffStats{};
        let i: usize = 0;
        while (i < edits.len) {
            switch (edits[i].kind) {
                .Equal => { stats.equal_count += 1; },
                .Insert => { stats.insert_count += 1; },
                .Delete => { stats.delete_count += 1; },
            }
            i += 1;
        }
        return stats;
    }
}
