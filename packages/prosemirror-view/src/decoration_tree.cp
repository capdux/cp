const std = @import("std");
import { Decoration, DecorationSet, DecorationKind } from "./decoration";

pub const DecoSpan = struct {
    pub from: usize,
    pub to: usize,
    pub inlineCount: usize,
    pub combinedClass: []u8,
    pub combinedStyle: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.combinedClass); }
        unsafe { alloc.free(_.combinedStyle); }
    }
};

pub const DecoDiffRange = struct {
    pub from: usize,
    pub to: usize,
    pub changed: bool,
};

/// Computes the minimal document range `[from, to]` where `oldSet` and `newSet`
/// differ, enabling targeted ViewDesc dirty-marking instead of full re-renders.
pub fn diffDecorationSets(oldSet: *const DecorationSet, newSet: *const DecorationSet): DecoDiffRange {
    if (oldSet.eq(newSet)) {
        return DecoDiffRange{ from: 0, to: 0, changed: false };
    }

    let minPos: usize = std.math.maxInt(usize);
    let maxPos: usize = 0;
    let foundDiff = false;

    for (d of oldSet.local.items) {
        if (!containsDecoration(newSet, d)) {
            if (d.from < minPos) minPos = d.from;
            if (d.to > maxPos) maxPos = d.to;
            foundDiff = true;
        }
    }
    for (d of newSet.local.items) {
        if (!containsDecoration(oldSet, d)) {
            if (d.from < minPos) minPos = d.from;
            if (d.to > maxPos) maxPos = d.to;
            foundDiff = true;
        }
    }

    if (!foundDiff) {
        return DecoDiffRange{ from: 0, to: 0, changed: false };
    }
    return DecoDiffRange{ from: minPos, to: maxPos, changed: true };
}

fn containsDecoration(set: *const DecorationSet, target: Decoration): bool {
    for (d of set.local.items) {
        if (d.eq(target, 0)) return true;
    }
    return false;
}

/// Splits `[0, docLen]` into non-overlapping spans with merged CSS classes and
/// inline styles from all overlapping inline decorations in `set`.
pub fn buildDecoratedSpans(
    alloc: std.mem.Allocator,
    set: *const DecorationSet,
    docLen: usize,
): !std.ArrayListUnmanaged(DecoSpan) {
    let cuts = std.ArrayListUnmanaged(usize).empty;
    defer cuts.deinit(alloc);
    try cuts.append(alloc, 0);
    if (docLen > 0) try cuts.append(alloc, docLen);

    for (d of set.local.items) {
        if (!d.isInline()) continue;
        try insertSortedUnique(&cuts, alloc, @min(d.from, docLen));
        try insertSortedUnique(&cuts, alloc, @min(d.to, docLen));
    }

    let spans = std.ArrayListUnmanaged(DecoSpan).empty;
    errdefer {
        for (*sp of spans.items) sp.deinit(alloc);
        spans.deinit(alloc);
    }

    let i: usize = 0;
    while (i + 1 < cuts.items.len) : (i += 1) {
        const s = cuts.items[i];
        const e = cuts.items[i + 1];
        if (e <= s) continue;

        let clsBuf = std.ArrayListUnmanaged(u8).empty;
        errdefer clsBuf.deinit(alloc);
        let styleBuf = std.ArrayListUnmanaged(u8).empty;
        errdefer styleBuf.deinit(alloc);
        let count: usize = 0;

        for (d of set.local.items) {
            if (!d.isInline()) continue;
            if (d.from <= s && d.to >= e) {
                count += 1;
                if (d.spec.className.len > 0) {
                    if (clsBuf.items.len > 0) try clsBuf.append(alloc, ' ');
                    try clsBuf.appendSlice(alloc, d.spec.className);
                }
                if (d.spec.style.len > 0) {
                    if (styleBuf.items.len > 0) try styleBuf.appendSlice(alloc, "; ");
                    try styleBuf.appendSlice(alloc, d.spec.style);
                }
            }
        }

        try spans.append(alloc, DecoSpan{
            from: s,
            to: e,
            inlineCount: count,
            combinedClass: try clsBuf.toOwnedSlice(alloc),
            combinedStyle: try styleBuf.toOwnedSlice(alloc),
        });
    }

    return spans;
}

/// Partitioned range index over decorations for fast viewport queries.
pub const DecorationRangeIndex = struct {
    pub alloc: std.mem.Allocator,
    pub widgets: std.ArrayListUnmanaged(Decoration),
    pub inlines: std.ArrayListUnmanaged(Decoration),
    pub nodes: std.ArrayListUnmanaged(Decoration),

    pub static fn build(alloc: std.mem.Allocator, set: *const DecorationSet): !DecorationRangeIndex {
        let idx = DecorationRangeIndex{
            alloc: alloc,
            widgets: std.ArrayListUnmanaged(Decoration).empty,
            inlines: std.ArrayListUnmanaged(Decoration).empty,
            nodes: std.ArrayListUnmanaged(Decoration).empty,
        };
        errdefer idx.deinit();
        for (d of set.local.items) {
            switch (d.kind) {
                .widget => try idx.widgets.append(alloc, d),
                .inline_deco => try idx.inlines.append(alloc, d),
                .node_deco => try idx.nodes.append(alloc, d),
            }
        }
        return idx;
    }

    pub fn deinit(*_) {
        _.widgets.deinit(_.alloc);
        _.inlines.deinit(_.alloc);
        _.nodes.deinit(_.alloc);
    }

    pub fn widgetsAt(pos: usize, out: []Decoration): usize {
        let n: usize = 0;
        for (w of _.widgets.items) {
            if (w.from == pos && n < out.len) {
                out[n] = w;
                n += 1;
            }
        }
        return n;
    }

    pub fn inlinesCovering(pos: usize, out: []Decoration): usize {
        let n: usize = 0;
        for (d of _.inlines.items) {
            if (d.from <= pos && pos < d.to && n < out.len) {
                out[n] = d;
                n += 1;
            }
        }
        return n;
    }

    pub fn nodesCovering(startPos: usize, to: usize, out: []Decoration): usize {
        let n: usize = 0;
        for (d of _.nodes.items) {
            if (d.from <= startPos && d.to >= to && n < out.len) {
                out[n] = d;
                n += 1;
            }
        }
        return n;
    }

    pub fn countByKind(kind: DecorationKind): usize {
        return switch (kind) {
            .widget => _.widgets.items.len,
            .inline_deco => _.inlines.items.len,
            .node_deco => _.nodes.items.len,
        };
    }

    pub fn hasIgnoreSelectionWidgetAt(pos: usize): bool {
        for (w of _.widgets.items) {
            if (w.from == pos && w.spec.ignoreSelection) return true;
        }
        return false;
    }
};

fn insertSortedUnique(list: *std.ArrayListUnmanaged(usize), alloc: std.mem.Allocator, val: usize): !void {
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        if (list.items[i] == val) return;
        if (list.items[i] > val) {
            try list.insert(alloc, i, val);
            return;
        }
    }
    try list.append(alloc, val);
}
