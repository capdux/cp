// Source: native-cp-stdlib (Myers SES Line Diff & Unified Diff)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

type StrSlice = []const u8;

pub enum DiffOpKind {
    Equal,
    Insert,
    Delete,
}

pub struct DiffOp {
    kind: DiffOpKind,
    line: []const u8,
    old_line_no: usize?,
    new_line_no: usize?,
}

pub struct DiffResult {
    ops: []DiffOp,
    added: usize,
    deleted: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            alloc.free(_.ops);
        }
        _.ops = _.ops[0..0];
        _.added = 0;
        _.deleted = 0;
    }
}

fn splitLines(alloc: std.mem.Allocator, text: []const u8): !ManagedVec<StrSlice> {
    let list = ManagedVec<StrSlice>.init(alloc);
    if (text.len == 0) {
        return list;
    }
    errdefer list.deinit();

    let start: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == '\n') {
            list.push(text[start..i]) catch return error.OutOfMemory;
            start = i + 1;
        }
        i = i + 1;
    }
    list.push(text[start..text.len]) catch return error.OutOfMemory;
    return list;
}

fn traceAt(trace: []const isize, d: usize, k: isize): isize {
    const d_i: isize = @intCast(d);
    const base: usize = d * d;
    const rel: usize = @intCast(k + d_i);
    return trace[base + rel];
}

pub fn diffLines(alloc: std.mem.Allocator, old_text: []const u8, new_text: []const u8): !DiffResult {
    let old_lines_vec = try splitLines(alloc, old_text);
    defer old_lines_vec.deinit();
    const old_lines = old_lines_vec.asSlice();
    let new_lines_vec = try splitLines(alloc, new_text);
    defer new_lines_vec.deinit();
    const new_lines = new_lines_vec.asSlice();

    const n = old_lines.len;
    const m = new_lines.len;

    if (n == 0 and m == 0) {
        const empty_ops = try unsafe { alloc.alloc(DiffOp, 0) };
        return DiffResult{
            .ops = empty_ops,
            .added = 0,
            .deleted = 0,
        };
    }

    if (n == 0) {
        let ops = try unsafe { alloc.alloc(DiffOp, m) };
        let j: usize = 0;
        while (j < m) {
            ops[j] = DiffOp{
                .kind = DiffOpKind.Insert,
                .line = new_lines[j],
                .old_line_no = null,
                .new_line_no = j + 1,
            };
            j = j + 1;
        }
        return DiffResult{
            .ops = ops,
            .added = m,
            .deleted = 0,
        };
    }

    if (m == 0) {
        let ops = try unsafe { alloc.alloc(DiffOp, n) };
        let i: usize = 0;
        while (i < n) {
            ops[i] = DiffOp{
                .kind = DiffOpKind.Delete,
                .line = old_lines[i],
                .old_line_no = i + 1,
                .new_line_no = null,
            };
            i = i + 1;
        }
        return DiffResult{
            .ops = ops,
            .added = 0,
            .deleted = n,
        };
    }

    const max_d: usize = n + m;
    const offset: isize = @intCast(max_d);
    const n_i: isize = @intCast(n);
    const m_i: isize = @intCast(m);

    const v_len = 2 * max_d + 1;
    let v_vec = ManagedVec<isize>.init(alloc);
    defer v_vec.deinit();
    v_vec.ensureUnusedCapacity(v_len) catch return error.OutOfMemory;
    let vi: usize = 0;
    while (vi < v_len) {
        v_vec.appendAssumeCapacity(0);
        vi = vi + 1;
    }
    let v = v_vec.asMutSlice();

    let trace = ManagedVec<isize>.init(alloc);
    defer trace.deinit();

    let found_d: usize = 0;
    let found = false;
    let d: usize = 0;
    while (d <= max_d and !found) {
        const d_i: isize = @intCast(d);
        let snap_k: isize = -d_i;
        while (snap_k <= d_i) {
            const snap_idx: usize = @intCast(offset + snap_k);
            trace.push(v[snap_idx]) catch return error.OutOfMemory;
            snap_k = snap_k + 1;
        }

        let k: isize = -d_i;
        while (k <= d_i) {
            let x: isize = 0;
            let go_down = false;
            if (k == -d_i) {
                go_down = true;
            } else if (k != d_i) {
                const k_minus_1_idx: usize = @intCast(offset + k - 1);
                const k_plus_1_idx: usize = @intCast(offset + k + 1);
                if (v[k_minus_1_idx] < v[k_plus_1_idx]) {
                    go_down = true;
                }
            }
            if (go_down) {
                const k_plus_1_idx: usize = @intCast(offset + k + 1);
                x = v[k_plus_1_idx];
            } else {
                const k_minus_1_idx: usize = @intCast(offset + k - 1);
                x = v[k_minus_1_idx] + 1;
            }
            let y: isize = x - k;
            while (x < n_i and y < m_i) {
                const xu: usize = @intCast(x);
                const yu: usize = @intCast(y);
                if (!std.mem.eql(u8, old_lines[xu], new_lines[yu])) {
                    break;
                }
                x = x + 1;
                y = y + 1;
            }
            const k_idx: usize = @intCast(offset + k);
            v[k_idx] = x;

            if (x >= n_i and y >= m_i) {
                found_d = d;
                found = true;
                break;
            }
            k = k + 2;
        }
        d = d + 1;
    }

    let rev_ops = ManagedVec<DiffOp>.init(alloc);
    defer rev_ops.deinit();

    let x: isize = n_i;
    let y: isize = m_i;
    let d_back: usize = found_d;
    const trace_slice = trace.items;

    while (d_back > 0) {
        const d_back_i: isize = @intCast(d_back);
        const k: isize = x - y;
        let prev_k: isize = 0;
        if (k == -d_back_i or (k != d_back_i and traceAt(trace_slice, d_back, k - 1) < traceAt(trace_slice, d_back, k + 1))) {
            prev_k = k + 1;
        } else {
            prev_k = k - 1;
        }
        const prev_x: isize = traceAt(trace_slice, d_back, prev_k);
        const prev_y: isize = prev_x - prev_k;

        while (x > prev_x and y > prev_y) {
            x = x - 1;
            y = y - 1;
            const xu: usize = @intCast(x);
            const yu: usize = @intCast(y);
            rev_ops.push(DiffOp{
                .kind = DiffOpKind.Equal,
                .line = old_lines[xu],
                .old_line_no = xu + 1,
                .new_line_no = yu + 1,
            }) catch return error.OutOfMemory;
        }

        if (x == prev_x) {
            const pyu: usize = @intCast(prev_y);
            rev_ops.push(DiffOp{
                .kind = DiffOpKind.Insert,
                .line = new_lines[pyu],
                .old_line_no = null,
                .new_line_no = pyu + 1,
            }) catch return error.OutOfMemory;
        } else {
            const pxu: usize = @intCast(prev_x);
            rev_ops.push(DiffOp{
                .kind = DiffOpKind.Delete,
                .line = old_lines[pxu],
                .old_line_no = pxu + 1,
                .new_line_no = null,
            }) catch return error.OutOfMemory;
        }

        x = prev_x;
        y = prev_y;
        d_back = d_back - 1;
    }

    while (x > 0 and y > 0) {
        x = x - 1;
        y = y - 1;
        const xu: usize = @intCast(x);
        const yu: usize = @intCast(y);
        rev_ops.push(DiffOp{
            .kind = DiffOpKind.Equal,
            .line = old_lines[xu],
            .old_line_no = xu + 1,
            .new_line_no = yu + 1,
        }) catch return error.OutOfMemory;
    }

    const total_ops = rev_ops.items.len;
    let ops = try unsafe { alloc.alloc(DiffOp, total_ops) };
    let added: usize = 0;
    let deleted: usize = 0;
    let idx: usize = 0;
    while (idx < total_ops) {
        const rev_idx: usize = total_ops - 1 - idx;
        const op = rev_ops.items[rev_idx];
        ops[idx] = op;
        if (op.kind == DiffOpKind.Insert) {
            added = added + 1;
        } else if (op.kind == DiffOpKind.Delete) {
            deleted = deleted + 1;
        }
        idx = idx + 1;
    }

    return DiffResult{
        .ops = ops,
        .added = added,
        .deleted = deleted,
    };
}

pub fn reconstructNew(alloc: std.mem.Allocator, ops: []const DiffOp): ![]u8 {
    let out = OwnedBytes.init(alloc);
    defer out.deinit();

    let first = true;
    for (op of ops) {
        if (op.kind == DiffOpKind.Delete) {
            continue;
        }
        if (!first) {
            out.appendByte('\n') catch return error.OutOfMemory;
        }
        out.appendSlice(op.line) catch return error.OutOfMemory;
        first = false;
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

struct HunkRange {
    start: usize,
    end: usize,
}

pub fn formatUnifiedDiff(
    alloc: std.mem.Allocator,
    old_name: []const u8,
    new_name: []const u8,
    old_text: []const u8,
    new_text: []const u8,
    context_lines: usize,
): ![]u8 {
    let res = try diffLines(alloc, old_text, new_text);
    defer res.deinit(alloc);

    if (res.added == 0 and res.deleted == 0) {
        return try unsafe { alloc.alloc(u8, 0) };
    }

    const ops = res.ops;
    let hunks = ManagedVec<HunkRange>.init(alloc);
    defer hunks.deinit();

    let i: usize = 0;
    while (i < ops.len) {
        if (ops[i].kind != DiffOpKind.Equal) {
            let h_start: usize = 0;
            if (i > context_lines) {
                h_start = i - context_lines;
            }
            let h_end: usize = i + context_lines;
            if (h_end >= ops.len) {
                h_end = ops.len - 1;
            }

            if (hunks.items.len > 0) {
                const last_idx: usize = hunks.items.len - 1;
                if (h_start <= hunks.items[last_idx].end + 1) {
                    if (h_end > hunks.items[last_idx].end) {
                        hunks.items[last_idx].end = h_end;
                    }
                } else {
                    hunks.push(HunkRange{ .start = h_start, .end = h_end }) catch return error.OutOfMemory;
                }
            } else {
                hunks.push(HunkRange{ .start = h_start, .end = h_end }) catch return error.OutOfMemory;
            }
        }
        i = i + 1;
    }

    let out = OwnedBytes.init(alloc);
    defer out.deinit();

    out.appendSlice("--- ") catch return error.OutOfMemory;
    out.appendSlice(old_name) catch return error.OutOfMemory;
    out.appendByte('\n') catch return error.OutOfMemory;
    out.appendSlice("+++ ") catch return error.OutOfMemory;
    out.appendSlice(new_name) catch return error.OutOfMemory;
    out.appendByte('\n') catch return error.OutOfMemory;

    for (h of hunks.items) {
        let old_count: usize = 0;
        let new_count: usize = 0;
        let old_start: usize = 0;
        let new_start: usize = 0;
        let has_old = false;
        let has_new = false;

        let hi: usize = h.start;
        while (hi <= h.end) {
            const op = ops[hi];
            if (op.kind == DiffOpKind.Equal or op.kind == DiffOpKind.Delete) {
                old_count = old_count + 1;
                if (!has_old) {
                    if (line_no := op.old_line_no) {
                        old_start = line_no;
                        has_old = true;
                    }
                }
            }
            if (op.kind == DiffOpKind.Equal or op.kind == DiffOpKind.Insert) {
                new_count = new_count + 1;
                if (!has_new) {
                    if (line_no := op.new_line_no) {
                        new_start = line_no;
                        has_new = true;
                    }
                }
            }
            hi = hi + 1;
        }

        out.appendFmt(
            "@@ -{d},{d} +{d},{d} @@\n",
            .{ old_start, old_count, new_start, new_count },
        ) catch return error.OutOfMemory;

        let pj: usize = h.start;
        while (pj <= h.end) {
            const op = ops[pj];
            if (op.kind == DiffOpKind.Equal) {
                out.appendByte(' ') catch return error.OutOfMemory;
            } else if (op.kind == DiffOpKind.Delete) {
                out.appendByte('-') catch return error.OutOfMemory;
            } else {
                out.appendByte('+') catch return error.OutOfMemory;
            }
            out.appendSlice(op.line) catch return error.OutOfMemory;
            out.appendByte('\n') catch return error.OutOfMemory;
            pj = pj + 1;
        }
    }

    return out.toOwnedSlice() catch return error.OutOfMemory;
}
