// Source: npm/d3-chord@3.0.2 (https://github.com/d3/d3-chord, ISC) | Upstream LOC: 272 -> CP LOC: 294 (108.1%)
const std = @import("std");

pub const PI: f64 = std.math.pi;
pub const HALF_PI: f64 = PI / 2.0;
pub const TAU: f64 = PI * 2.0;
pub const EPSILON: f64 = 1e-12;

pub type Comparator = *const fn (f64, f64) i8;

pub fn ascending(a: f64, b: f64): i8 { return if (a < b) -1 else if (a > b) 1 else 0; }
pub fn descending(a: f64, b: f64): i8 { return if (b < a) -1 else if (b > a) 1 else 0; }

/// One endpoint (source or target) of a chord arc.
pub struct ChordSubgroup {
    pub index: usize,
    pub startAngle: f64,
    pub endAngle: f64,
    pub value: f64,
}

/// Pair of source and target subgroups forming a chord connection.
pub struct Chord {
    pub source: ChordSubgroup,
    pub target: ChordSubgroup,
}

/// Outer arc group representing one row/node of the flow matrix.
pub struct ChordGroup {
    pub index: usize,
    pub startAngle: f64,
    pub endAngle: f64,
    pub value: f64,
}

/// Computed chord layout result owning its `chords` and `groups` slices.
pub struct Chords {
    pub chords: []Chord,
    pub groups: []ChordGroup,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.chords); }
        unsafe { allocator.free(_.groups); }
    }
}

struct ChordSlot {
    source: ChordSubgroup? = null,
    target: ChordSubgroup? = null,
}

fn sortIndexByValue(indices: []usize, values: []const f64, cmp: Comparator) {
    let i: usize = 1;
    while (i < indices.len) {
        const key = indices[i];
        let j = i;
        while (j > 0 && cmp(values[indices[j - 1]], values[key]) > 0) {
            indices[j] = indices[j - 1];
            j -= 1;
        }
        indices[j] = key;
        i += 1;
    }
}

fn sortDirectedSubgroups(indices: []isize, row: usize, n: usize, m: []const f64, cmp: Comparator) {
    let i: usize = 1;
    while (i < indices.len) {
        const key = indices[i];
        const kv = if (key < 0) -m[@as(usize, @intCast(~key)) * n + row] else m[row * n + @as(usize, @intCast(key))];
        let j = i;
        while (j > 0) {
            const prev = indices[j - 1];
            const pv = if (prev < 0) -m[@as(usize, @intCast(~prev)) * n + row] else m[row * n + @as(usize, @intCast(prev))];
            if (cmp(pv, kv) <= 0) break;
            indices[j] = prev;
            j -= 1;
        }
        indices[j] = key;
        i += 1;
    }
}

fn sortChordsBySum(items: []Chord, cmp: Comparator) {
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        const kv = key.source.value + key.target.value;
        let j = i;
        while (j > 0 && cmp(items[j - 1].source.value + items[j - 1].target.value, kv) > 0) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

/// D3 chord diagram layout generator (`chord`, `chordDirected`, `chordTranspose`).
pub struct ChordLayout {
    pub directed: bool = false,
    pub transpose: bool = false,
    pub pad_angle: f64 = 0.0,
    pub sort_groups: Comparator? = null,
    pub sort_subgroups: Comparator? = null,
    pub sort_chords: Comparator? = null,

    pub fn padAngle(*_, angle: f64): *ChordLayout { _.pad_angle = @max(0.0, angle); return _; }
    pub fn sortGroups(*_, cmp: Comparator?): *ChordLayout { _.sort_groups = cmp; return _; }
    pub fn sortSubgroups(*_, cmp: Comparator?): *ChordLayout { _.sort_subgroups = cmp; return _; }
    pub fn sortChords(*_, cmp: Comparator?): *ChordLayout { _.sort_chords = cmp; return _; }

    pub fn compute(allocator: std.mem.Allocator, matrix: []const f64, n: usize): !Chords {
        let m = try unsafe { allocator.alloc(f64, n * n) };
        defer { unsafe { allocator.free(m); } }
        for (i of 0..n) {
            for (j of 0..n) {
                m[i * n + j] = if (_.transpose) matrix[j * n + i] else matrix[i * n + j];
            }
        }

        let group_sums = try unsafe { allocator.alloc(f64, n) };
        defer { unsafe { allocator.free(group_sums); } }
        let group_index = try unsafe { allocator.alloc(usize, n) };
        defer { unsafe { allocator.free(group_index); } }
        let slots = try unsafe { allocator.alloc(ChordSlot, n * n) };
        defer { unsafe { allocator.free(slots); } }
        for (idx of 0..slots.len) slots[idx] = ChordSlot {};
        let groups = try unsafe { allocator.alloc(ChordGroup, n) };
        errdefer { unsafe { allocator.free(groups); } }

        let total: f64 = 0.0;
        for (i of 0..n) {
            group_index[i] = i;
            let sum: f64 = 0.0;
            for (j of 0..n) {
                sum += m[i * n + j];
                if (_.directed) sum += m[j * n + i];
            }
            group_sums[i] = sum;
            total += sum;
        }
        const nf: f64 = @floatFromInt(n);
        const k: f64 = if (total != 0.0) @max(0.0, TAU - _.pad_angle * nf) / total else 0.0;
        const dx: f64 = if (k != 0.0) _.pad_angle else if (n > 0) TAU / nf else 0.0;

        if (cmp := _.sort_groups) sortIndexByValue(group_index, group_sums, cmp);

        let x: f64 = 0.0;
        for (gi of 0..n) {
            const i = group_index[gi];
            const x0 = x;
            if (_.directed) {
                let sub: std.ArrayList(isize) = .empty;
                defer sub.deinit(allocator);
                const ni: isize = @intCast(n);
                let j: isize = ~ni + 1;
                while (j < ni) {
                    const v = if (j < 0) m[@as(usize, @intCast(~j)) * n + i] else m[i * n + @as(usize, @intCast(j))];
                    if (v != 0.0) try sub.append(allocator, j);
                    j += 1;
                }
                if (cmp := _.sort_subgroups) sortDirectedSubgroups(sub.items, i, n, m, cmp);
                for (si of 0..sub.items.len) {
                    const sj = sub.items[si];
                    if (sj < 0) {
                        const src: usize = @intCast(~sj);
                        const val = m[src * n + i];
                        const start = x;
                        x += val * k;
                        slots[src * n + i].target = ChordSubgroup { index: i, startAngle: start, endAngle: x, value: val };
                    } else {
                        const dst: usize = @intCast(sj);
                        const val = m[i * n + dst];
                        const start = x;
                        x += val * k;
                        slots[i * n + dst].source = ChordSubgroup { index: i, startAngle: start, endAngle: x, value: val };
                    }
                }
            } else {
                let sub: std.ArrayList(usize) = .empty;
                defer sub.deinit(allocator);
                for (j of 0..n) {
                    if (m[i * n + j] != 0.0 || m[j * n + i] != 0.0) try sub.append(allocator, j);
                }
                if (cmp := _.sort_subgroups) sortIndexByValue(sub.items, m[i * n .. i * n + n], cmp);
                for (si of 0..sub.items.len) {
                    const j = sub.items[si];
                    const val = m[i * n + j];
                    const start = x;
                    x += val * k;
                    const sg = ChordSubgroup { index: i, startAngle: start, endAngle: x, value: val };
                    const slot_idx = if (i < j) i * n + j else j * n + i;
                    if (i < j) {
                        slots[slot_idx].source = sg;
                    } else {
                        slots[slot_idx].target = sg;
                        if (i == j) slots[slot_idx].source = sg;
                    }
                    if (slots[slot_idx].source != null && slots[slot_idx].target != null) {
                        if (slots[slot_idx].source.?.value < slots[slot_idx].target.?.value) {
                            const tmp = slots[slot_idx].source;
                            slots[slot_idx].source = slots[slot_idx].target;
                            slots[slot_idx].target = tmp;
                        }
                    }
                }
            }
            groups[i] = ChordGroup { index: i, startAngle: x0, endAngle: x, value: group_sums[i] };
            x += dx;
        }

        let out_chords: std.ArrayList(Chord) = .empty;
        errdefer out_chords.deinit(allocator);
        for (idx of 0..slots.len) {
            if (slots[idx].source != null && slots[idx].target != null) {
                try out_chords.append(allocator, Chord { source: slots[idx].source.?, target: slots[idx].target.? });
            }
        }
        if (cmp := _.sort_chords) sortChordsBySum(out_chords.items, cmp);
        return Chords { chords: try out_chords.toOwnedSlice(allocator), groups: groups };
    }
}

pub fn chord(): ChordLayout { return ChordLayout {}; }
pub fn chordTranspose(): ChordLayout { return ChordLayout { transpose: true }; }
pub fn chordDirected(): ChordLayout { return ChordLayout { directed: true }; }

fn appendFmt(allocator: std.mem.Allocator, buf: *std.ArrayList(u8), comptime fmt: string, args: anytype): !void {
    const s = try std.fmt.allocPrint(allocator, fmt, args);
    defer { unsafe { allocator.free(s); } }
    try buf.appendSlice(allocator, s);
}

fn appendArc(allocator: std.mem.Allocator, buf: *std.ArrayList(u8), r: f64, a0: f64, a1: f64): !void {
    const da = a1 - a0;
    const large: u8 = if (@abs(da) > PI) 1 else 0;
    const sweep: u8 = if (da >= 0.0) 1 else 0;
    try appendFmt(allocator, buf, "A{d},{d},0,{d},{d},{d},{d}", .{ r, r, large, sweep, r * @cos(a1), r * @sin(a1) });
}

/// SVG ribbon path generator (`ribbon`, `ribbonArrow`).
pub struct RibbonGenerator {
    pub source_radius: f64 = 100.0,
    pub target_radius: f64 = 100.0,
    pub pad_angle: f64 = 0.0,
    pub has_head: bool = false,
    pub head_radius: f64 = 10.0,

    pub fn radius(*_, r: f64): *RibbonGenerator { _.source_radius = r; _.target_radius = r; return _; }
    pub fn sourceRadius(*_, r: f64): *RibbonGenerator { _.source_radius = r; return _; }
    pub fn targetRadius(*_, r: f64): *RibbonGenerator { _.target_radius = r; return _; }
    pub fn padAngle(*_, a: f64): *RibbonGenerator { _.pad_angle = a; return _; }
    pub fn headRadius(*_, r: f64): *RibbonGenerator { _.head_radius = r; return _; }

    pub fn path(allocator: std.mem.Allocator, c: Chord): ![]u8 {
        let sa0 = c.source.startAngle - HALF_PI;
        let sa1 = c.source.endAngle - HALF_PI;
        let ta0 = c.target.startAngle - HALF_PI;
        let ta1 = c.target.endAngle - HALF_PI;
        const ap = _.pad_angle / 2.0;
        if (ap > EPSILON) {
            if (@abs(sa1 - sa0) > ap * 2.0 + EPSILON) {
                if (sa1 > sa0) { sa0 += ap; sa1 -= ap; } else { sa0 -= ap; sa1 += ap; }
            } else { sa0 = (sa0 + sa1) / 2.0; sa1 = sa0; }
            if (@abs(ta1 - ta0) > ap * 2.0 + EPSILON) {
                if (ta1 > ta0) { ta0 += ap; ta1 -= ap; } else { ta0 -= ap; ta1 += ap; }
            } else { ta0 = (ta0 + ta1) / 2.0; ta1 = ta0; }
        }
        const sr = _.source_radius;
        const tr = _.target_radius;
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);
        try appendFmt(allocator, &buf, "M{d},{d}", .{ sr * @cos(sa0), sr * @sin(sa0) });
        try appendArc(allocator, &buf, sr, sa0, sa1);
        if (sa0 != ta0 || sa1 != ta1) {
            if (_.has_head) {
                const tr2 = tr - _.head_radius;
                const ta2 = (ta0 + ta1) / 2.0;
                try appendFmt(allocator, &buf, "Q0,0,{d},{d}L{d},{d}L{d},{d}", .{
                    tr2 * @cos(ta0), tr2 * @sin(ta0), tr * @cos(ta2), tr * @sin(ta2), tr2 * @cos(ta1), tr2 * @sin(ta1),
                });
            } else {
                try appendFmt(allocator, &buf, "Q0,0,{d},{d}", .{ tr * @cos(ta0), tr * @sin(ta0) });
                try appendArc(allocator, &buf, tr, ta0, ta1);
            }
        }
        try appendFmt(allocator, &buf, "Q0,0,{d},{d}Z", .{ sr * @cos(sa0), sr * @sin(sa0) });
        return buf.toOwnedSlice(allocator);
    }
}

pub fn ribbon(): RibbonGenerator { return RibbonGenerator {}; }
pub fn ribbonArrow(): RibbonGenerator { return RibbonGenerator { has_head: true, head_radius: 10.0 }; }
