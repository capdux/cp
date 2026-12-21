// High-performance source rewriter with ranked writers, cuts, and cycle detection (npm/muggle-string@1.0.6)

const std = @import("std");
import { ManagedVec } from "cap:col";

import { MuggleError, Source, RangePiece, Piece, PieceSink, PieceProducer, isRange } from "./piece.cp";

pub const CORE_RANK: i32 = 0x7fffffff;
const SIDE_BEFORE: i32 = 0;
const SIDE_SLOT: i32 = 1;
const SIDE_AFTER: i32 = 2;

pub union(enum) Code {
    text: []const u8,
    range: RangePiece,
    slice: *Cut,
    list: []const Code,
}

union(enum) FlatCode {
    text: []const u8,
    range: RangePiece,
    slice: *Cut,
}

union(enum) StoredCode {
    empty: void,
    single: FlatCode,
    many: []FlatCode,
}

pub struct CutOptions {
    placeholder: Code? = null,
    data: usize = 0,
}

union(enum) RendererRef {
    at_char: struct { rewrite: *SourceRewrite, at: usize },
    cut_parent: *Cut,
}

pub struct Cut {
    rewrite: *SourceRewrite,
    parent: (*Cut)? = null,
    children: std.ArrayList(*Cut) = .empty,
    start: usize,
    end: usize,
    data: usize = 0,
    placeholder: StoredCode = .empty,
    rendered: bool = false,
    first_edit: usize = 0,
    first_removal: usize = 0,
    end_edit: usize = 0,
    end_removal: usize = 0,
    renderers: std.ArrayList(RendererRef) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.children.deinit(alloc);
        _.renderers.deinit(alloc);
        freeStoredCode(alloc, _.placeholder);
    }

    pub fn render(*_, sink: PieceSink): !void {
        try _.rewrite.freeze();
        _.rendered = true;
        _.rewrite.rendering += 1;
        defer _.rewrite.rendering -= 1;
        try _.rewrite.renderSpan(_.start, _.end, _.first_edit, _.first_removal, _.children.items, 0, _.data, sink, false);
    }

    pub fn producer(*_): PieceProducer {
        return PieceProducer{ ctx: unsafe { @ptrCast(_) }, renderFn: renderThunk };
    }

    fn renderThunk(ctx: *anyopaque, sink: PieceSink): !void {
        const cut_ptr: *Cut = unsafe { @ptrCast(@alignCast(ctx)) };
        try cut_ptr.render(sink);
    }
}

struct Edits {
    rank: i32,
    keys: std.ArrayList(i32) = .empty,
    code: std.ArrayList(StoredCode) = .empty,
    sorted: bool = true,

    fn deinit(*_, alloc: std.mem.Allocator) {
        for (c of _.code.items) freeStoredCode(alloc, c);
        _.keys.deinit(alloc);
        _.code.deinit(alloc);
    }

    fn add(*_, alloc: std.mem.Allocator, at: i32, side: i32, stored: StoredCode): !void {
        const key: i32 = at * 4 + side;
        if (_.keys.items.len > 0 and key < _.keys.items[_.keys.items.len - 1]) _.sorted = false;
        try _.keys.append(alloc, key);
        try _.code.append(alloc, stored);
    }

    fn sort(*_, alloc: std.mem.Allocator): !void {
        if (_.sorted) return;
        const size = _.code.items.len;
        const order = try sortOrder(alloc, _.keys.items, size, 1, 4);
        defer { unsafe { alloc.free(order); } }
        let sk = try unsafe { alloc.alloc(i32, size) };
        defer { unsafe { alloc.free(sk); } }
        let sc = try unsafe { alloc.alloc(StoredCode, size) };
        defer { unsafe { alloc.free(sc); } }
        for (i of 0..size) {
            const idx: usize = @intCast(order[i]);
            sk[i] = _.keys.items[idx];
            sc[i] = _.code.items[idx];
        }
        @memcpy(_.keys.items[0..size], sk);
        @memcpy(_.code.items[0..size], sc);
        _.sorted = true;
    }
}

pub struct Writer {
    rewrite: *SourceRewrite,
    rank: i32,

    pub fn insertBefore(offset: usize, code: Code): !void {
        try _.rewrite.insertBeforeRanked(_.rank, offset, code);
    }
    pub fn insertAfter(offset: usize, code: Code): !void {
        try _.rewrite.insertAfterRanked(_.rank, offset, code);
    }
    pub fn replace(start: usize, end: usize, code: Code): !void {
        try _.rewrite.replaceRanked(_.rank, start, end, code);
    }
}

pub struct SourceRewrite {
    alloc: std.mem.Allocator,
    source: *const Source,
    content_ptr: [*]const u8,
    content_len: usize,
    edits_by_rank: std.AutoHashMapUnmanaged(i32, *Edits) = .{},
    removals: std.ArrayList(i32) = .empty,
    removals_sorted: bool = true,
    cuts: std.ArrayList(*Cut) = .empty,
    roots: std.ArrayList(*Cut) = .empty,
    frozen: bool = false,
    rendering: usize = 0,
    merged_keys: std.ArrayList(i32) = .empty,
    merged_code: std.ArrayList(StoredCode) = .empty,

    pub static fn init(alloc: std.mem.Allocator, source: *const Source): !*SourceRewrite {
        let rw = try unsafe { alloc.create(SourceRewrite) };
        rw.* = SourceRewrite{ alloc: alloc, source: source, content_ptr: source.content.ptr, content_len: source.content.len };
        errdefer rw.deinit();
        * = try rw.getOrCreateEdits(CORE_RANK);
        return rw;
    }

    pub fn deinit(*_) {
        let it = _.edits_by_rank.valueIterator();
        while (ed := it.next()) {
            ed.*.deinit(_.alloc);
            unsafe { _.alloc.destroy(ed.*); }
        }
        _.edits_by_rank.deinit(_.alloc);
        _.removals.deinit(_.alloc);
        for (i of 0.._.cuts.items.len) {
            _.cuts.items[i].deinit(_.alloc);
            unsafe { _.alloc.destroy(_.cuts.items[i]); }
        }
        _.cuts.deinit(_.alloc);
        _.roots.deinit(_.alloc);
        _.merged_keys.deinit(_.alloc);
        _.merged_code.deinit(_.alloc);
        unsafe { _.alloc.destroy(_); }
    }

    fn getOrCreateEdits(*_, rank: i32): !*Edits {
        const gop = try _.edits_by_rank.getOrPut(_.alloc, rank);
        if (!gop.found_existing) {
            let ed = try unsafe { _.alloc.create(Edits) };
            ed.* = Edits{ rank: rank };
            gop.value_ptr.* = ed;
        }
        return gop.value_ptr.*;
    }

    pub fn writer(*_, rank: i32): !Writer {
        if (rank < 0 or rank >= CORE_RANK) return MuggleError.InvalidRank;
        * = try _.getOrCreateEdits(rank);
        return Writer{ rewrite: _, rank: rank };
    }

    pub fn insertBefore(*_, offset: usize, code: Code): !void {
        try _.insertBeforeRanked(CORE_RANK, offset, code);
    }
    pub fn insertAfter(*_, offset: usize, code: Code): !void {
        try _.insertAfterRanked(CORE_RANK, offset, code);
    }
    pub fn replace(*_, start: usize, end: usize, code: Code): !void {
        try _.replaceRanked(CORE_RANK, start, end, code);
    }

    fn insertBeforeRanked(*_, rank: i32, offset: usize, code: Code): !void {
        try _.check(offset, offset);
        const stored = try _.writeCode(code, @intCast(offset));
        errdefer freeStoredCode(_.alloc, stored);
        const ed = try _.getOrCreateEdits(rank);
        try ed.add(_.alloc, @intCast(offset), if (offset == _.content_len) SIDE_AFTER else SIDE_BEFORE, stored);
    }

    fn insertAfterRanked(*_, rank: i32, offset: usize, code: Code): !void {
        try _.check(offset, offset);
        const stored = try _.writeCode(code, @as(i64, @intCast(offset)) - 1);
        errdefer freeStoredCode(_.alloc, stored);
        const ed = try _.getOrCreateEdits(rank);
        try ed.add(_.alloc, if (offset > 0) @intCast(offset - 1) else -1, if (offset > 0) SIDE_AFTER else SIDE_BEFORE, stored);
    }

    fn replaceRanked(*_, rank: i32, start: usize, end: usize, code: Code): !void {
        try _.check(start, end);
        const is_empty_text = switch (code) { .text => |t| t.len == 0, else => false };
        if (start < end) {
            const stored = try _.writeCode(code, @intCast(start));
            errdefer freeStoredCode(_.alloc, stored);
            const ed = try _.getOrCreateEdits(rank);
            try ed.add(_.alloc, @intCast(start), SIDE_SLOT, stored);
            try _.addRemoval(@intCast(start), @intCast(end));
        } else if (!is_empty_text) {
            const stored = try _.writeCode(code, @intCast(start));
            errdefer freeStoredCode(_.alloc, stored);
            const ed = try _.getOrCreateEdits(rank);
            try ed.add(_.alloc, @intCast(start), SIDE_SLOT, stored);
        }
    }

    fn check(*_, start: usize, end: usize): !void {
        try _.thaw();
        if (!isRange(start, end, _.content_len)) return MuggleError.OutOfRange;
    }

    fn writeCode(*_, code: Code, at: i64): !StoredCode {
        const stored = try readCode(_.alloc, code);
        errdefer freeStoredCode(_.alloc, stored);
        let slices: std.ArrayList(*Cut) = .empty;
        defer slices.deinit(_.alloc);
        try collectSlices(_.alloc, stored, &slices);
        if (slices.items.len == 0 or at < 0 or @as(usize, @intCast(at)) >= _.content_len) return stored;
        const at_u: usize = @intCast(at);
        if (owner := _.ownerAt(at_u)) {
            for (sl of slices.items) {
                if (try renders(_.alloc, sl, owner)) return MuggleError.CyclicCutPlacement;
            }
        }
        for (sl of slices.items) {
            try sl.renderers.append(_.alloc, RendererRef{ .at_char = .{ .rewrite = _, .at = at_u } });
        }
        return stored;
    }

    fn ownerAt(at: usize): (*Cut)? {
        let owner: (*Cut)? = null;
        let children: []const *Cut = _.roots.items;
        while (children.len > 0) {
            let low: usize = 0;
            let high: usize = children.len;
            while (low < high) {
                const mid: usize = (low + high) >> 1;
                if (children[mid].end <= at) low = mid + 1 else high = mid;
            }
            if (low >= children.len or children[low].start > at) break;
            owner = children[low];
            children = children[low].children.items;
        }
        return owner;
    }

    pub fn cut(*_, start: usize, end: usize, options: CutOptions?): !*Cut {
        try _.thaw();
        if (!isRange(start, end, _.content_len)) return MuggleError.OutOfRange;
        if (start == end) return MuggleError.EmptyCut;

        let placeholder: StoredCode = .empty;
        let data: usize = 0;
        let slices: std.ArrayList(*Cut) = .empty;
        defer slices.deinit(_.alloc);
        if (opts := options) {
            data = opts.data;
            if (ph := opts.placeholder) {
                placeholder = try readCode(_.alloc, ph);
                try collectSlices(_.alloc, placeholder, &slices);
            }
        }
        errdefer freeStoredCode(_.alloc, placeholder);

        let parent: (*Cut)? = if (_.cuts.items.len > 0) _.cuts.items[_.cuts.items.len - 1] else null;
        while (p := parent) {
            if (start >= p.start and p.end >= end) break;
            parent = p.parent;
        }

        while (true) {
            let siblings_ptr: *std.ArrayList(*Cut) = if (p := parent) &p.children else &_.roots;
            let low: usize = siblings_ptr.items.len;
            if (low > 0 and siblings_ptr.items[low - 1].end > start) {
                low = 0;
                let high: usize = siblings_ptr.items.len;
                while (low < high) {
                    const mid: usize = (low + high) >> 1;
                    if (siblings_ptr.items[mid].end <= start) low = mid + 1 else high = mid;
                }
            }
            if (low < siblings_ptr.items.len) {
                const first = siblings_ptr.items[low];
                if (first.start <= start and end <= first.end) {
                    parent = first;
                    continue;
                }
            }
            let last: usize = low;
            while (last < siblings_ptr.items.len and siblings_ptr.items[last].start < end) {
                const inner = siblings_ptr.items[last];
                if (inner.start < start or inner.end > end) return MuggleError.CrossingCut;
                last += 1;
            }
            if (slices.items.len > 0) {
                if (p := parent) {
                    for (sl of slices.items) {
                        if (try renders(_.alloc, sl, p)) return MuggleError.CyclicCutPlacement;
                    }
                }
            }

            let new_cut = try unsafe { _.alloc.create(Cut) };
            new_cut.* = Cut{ rewrite: _, parent: parent, start: start, end: end, data: data, placeholder: placeholder };
            placeholder = .empty;

            if (last == siblings_ptr.items.len and low == last) {
                try siblings_ptr.append(_.alloc, new_cut);
            } else {
                const held_count = last - low;
                if (held_count > 0) {
                    try new_cut.children.appendSlice(_.alloc, siblings_ptr.items[low..last]);
                    for (inner of new_cut.children.items) {
                        let c_in = inner;
                        c_in.parent = new_cut;
                    }
                }
                const one_cut: [1]*Cut = [new_cut];
                try siblings_ptr.replaceRange(_.alloc, low, held_count, &one_cut);
            }
            for (sl of slices.items) try sl.renderers.append(_.alloc, RendererRef{ .cut_parent = new_cut });
            try _.cuts.append(_.alloc, new_cut);
            return new_cut;
        }
    }

    pub fn render(*_, start: usize, end: usize, sink: PieceSink, data: usize): !void {
        if (!isRange(start, end, _.content_len)) return MuggleError.OutOfRange;
        try _.freeze();

        const roots = _.roots.items;
        let index: usize = 0;
        let high: usize = roots.len;
        while (index < high) {
            const mid: usize = (index + high) >> 1;
            if (roots[mid].end <= start) index = mid + 1 else high = mid;
        }
        let pos: usize = start;
        if (index < roots.len and roots[index].start < start) {
            pos = if (roots[index].end < end) roots[index].end else end;
            index += 1;
        }
        let edit: usize = 0;
        if (start > 0) {
            const pos_key: i32 = @intCast(pos * 4);
            let e_high: usize = _.merged_code.items.len;
            while (edit < e_high) {
                const mid: usize = (edit + e_high) >> 1;
                if (_.merged_keys.items[mid] < pos_key) edit = mid + 1 else e_high = mid;
            }
        }
        let removal: usize = 0;
        let r_high: usize = _.removals.items.len >> 1;
        const pos_i32: i32 = @intCast(pos);
        while (removal < r_high) {
            const mid: usize = (removal + r_high) >> 1;
            if (_.removals.items[2 * mid + 1] <= pos_i32) removal = mid + 1 else r_high = mid;
        }

        _.rendering += 1;
        defer _.rendering -= 1;
        try _.renderSpan(pos, end, edit, removal * 2, roots, index, data, sink, end == _.content_len);
    }

    pub fn fullProducer(*_): PieceProducer {
        return PieceProducer{ ctx: unsafe { @ptrCast(_) }, renderFn: fullRenderThunk };
    }

    static fn fullRenderThunk(ctx: *anyopaque, sink: PieceSink): !void {
        const rw: *SourceRewrite = unsafe { @ptrCast(@alignCast(ctx)) };
        try rw.render(0, rw.content_len, sink, 0);
    }

    pub fn unrendered(alloc: std.mem.Allocator): ![]*Cut {
        let out: std.ArrayList(*Cut) = .empty;
        errdefer out.deinit(alloc);
        for (c of _.cuts.items) {
            if (!c.rendered) try out.append(alloc, c);
        }
        return try out.toOwnedSlice(alloc);
    }

    fn renderSpan(
        *_,
        start_pos: usize,
        end: usize,
        start_edit: usize,
        start_removal: usize,
        children: []const *Cut,
        start_index: usize,
        data: usize,
        sink: PieceSink,
        tail: bool,
    ): !void {
        const keys = _.merged_keys.items;
        const code = _.merged_code.items;
        const removals = _.removals.items;
        const removals_size = removals.len;
        const count = code.len;
        let pos = start_pos;
        let edit = start_edit;
        let removal = start_removal;
        let index = start_index;

        while (true) {
            const child: (*Cut)? = if (index < children.len) children[index] else null;
            const stop: usize = if (c := child) (if (c.start < end) c.start else end) else end;
            const last: i32 = @intCast(stop * 4);

            while (true) {
                const has_key = edit < count and keys[edit] < last;
                const key: i32 = if (has_key) keys[edit] else -8;
                const to: usize = if (!has_key) stop else blk: {
                    const base: i32 = (key >> 2) + (if ((key & 3) == SIDE_AFTER) @as(i32, 1) else @as(i32, 0));
                    break :blk if (base < 0) 0 else @intCast(base);
                };

                while (pos < to) {
                    while (removal < removals_size and @as(usize, @intCast(removals[removal + 1])) <= pos) removal += 2;
                    if (removal < removals_size and @as(usize, @intCast(removals[removal])) <= pos) {
                        const rem_end: usize = @intCast(removals[removal + 1]);
                        pos = if (rem_end < to) rem_end else to;
                        continue;
                    }
                    const run_end: usize = if (removal < removals_size and @as(usize, @intCast(removals[removal])) < to)
                        @intCast(removals[removal])
                    else
                        to;
                    try sink.emit(Piece{ .range = RangePiece{ source: _.source, start: pos, end: run_end, data: data } });
                    pos = run_end;
                }
                if (!has_key) break;
                try renderStoredCode(code[edit], sink);
                edit += 1;
            }
            if (stop == end) break;
            const c = child.?;
            try renderStoredCode(c.placeholder, sink);
            if (c.end > end) return;
            pos = c.end;
            edit = c.end_edit;
            removal = c.end_removal;
            index += 1;
        }
        if (tail) {
            while (edit < count) {
                try renderStoredCode(code[edit], sink);
                edit += 1;
            }
        }
    }

    fn addRemoval(*_, start: i32, end: i32): !void {
        const size = _.removals.items.len;
        if (size > 0 and start < _.removals.items[size - 2]) _.removals_sorted = false;
        try _.removals.append(_.alloc, start);
        try _.removals.append(_.alloc, end);
    }

    fn thaw(*_): !void {
        if (_.rendering > 0) return MuggleError.AlreadyRendering;
        _.frozen = false;
    }

    fn freeze(*_): !void {
        if (_.source.content.ptr != _.content_ptr or _.source.content.len != _.content_len) {
            return MuggleError.SourceContentChanged;
        }
        if (_.frozen) return;
        let writers = ManagedVec<*Edits>.init(_.alloc);
        let it = _.edits_by_rank.valueIterator();
        while (ed := it.next()) {
            if (ed.*.code.items.len > 0) {
                try ed.*.sort(_.alloc);
                try writers.push(ed.*);
            }
        }
        try _.mergeRemovals();
        try _.compile(writers.items);
        _.frozen = true;
    }

    fn compile(*_, writers: []const *Edits): !void {
        _.merged_keys.clearRetainingCapacity();
        _.merged_code.clearRetainingCapacity();
        try mergeEdits(_.alloc, writers, &_.merged_keys, &_.merged_code);
        if (_.cuts.items.len == 0) return;

        const keys = _.merged_keys.items;
        const count = _.merged_code.items.len;
        const removals = _.removals.items;
        const removals_size = removals.len;
        let edit: usize = 0;
        let removal: usize = 0;
        let path: std.ArrayList((*Cut)?) = .empty;
        defer path.deinit(_.alloc);
        let next_child = ManagedVec<usize>.init(_.alloc);
        let owner: (*Cut)? = null;
        let children: []const *Cut = _.roots.items;
        let index: usize = 0;

        while (true) {
            const child: (*Cut)? = if (index < children.len) children[index] else null;
            const has_at = child != null or owner != null;
            const at: usize = if (c := child) c.start else if (o := owner) o.end else 0;
            if (has_at) {
                const at_key: i32 = @intCast(at * 4);
                while (edit < count and keys[edit] < at_key) edit += 1;
                const at_i32: i32 = @intCast(at);
                while (removal < removals_size and removals[removal + 1] <= at_i32) removal += 2;
            } else {
                edit = count;
                removal = removals_size;
            }
            if (c := child) {
                c.first_edit = edit;
                c.first_removal = removal;
                try path.append(_.alloc, owner);
                try next_child.push(index + 1);
                children = c.children.items;
                owner = c;
                index = 0;
                continue;
            }
            if (o := owner) {
                o.end_edit = edit;
                o.end_removal = removal;
                owner = path.pop() ?? null;
                index = next_child.pop() ?? 0;
                children = if (po := owner) po.children.items else _.roots.items;
            } else {
                break;
            }
        }
    }

    fn mergeRemovals(*_): !void {
        const pairs = _.removals.items.len >> 1;
        if (pairs == 0) { _.removals_sorted = true; return; }
        if (!_.removals_sorted) {
            const order = try sortOrder(_.alloc, _.removals.items, pairs, 2, 0);
            defer { unsafe { _.alloc.free(order); } }
            let copy = try unsafe { _.alloc.alloc(i32, 2 * pairs) };
            defer { unsafe { _.alloc.free(copy); } }
            for (i of 0..pairs) {
                const idx: usize = @intCast(order[i]);
                copy[2 * i] = _.removals.items[2 * idx];
                copy[2 * i + 1] = _.removals.items[2 * idx + 1];
            }
            @memcpy(_.removals.items[0 .. 2 * pairs], copy);
        }
        let merged: usize = 0;
        for (pair of 0..pairs) {
            const start = _.removals.items[2 * pair];
            const end = _.removals.items[2 * pair + 1];
            if (merged > 0 and start <= _.removals.items[merged - 1]) {
                if (end > _.removals.items[merged - 1]) _.removals.items[merged - 1] = end;
            } else {
                _.removals.items[merged] = start;
                _.removals.items[merged + 1] = end;
                merged += 2;
            }
        }
        _.removals.shrinkRetainingCapacity(merged);
        _.removals_sorted = true;
    }
}

fn sortOrder(alloc: std.mem.Allocator, values: []const i32, size: usize, stride: usize, bias: i32): ![]i32 {
    let order = try unsafe { alloc.alloc(i32, size) };
    errdefer { unsafe { alloc.free(order); } }
    for (i of 0..size) order[i] = @intCast(i);
    if (size <= 16) {
        for (i of 1..size) {
            const value = values[i * stride];
            let at: usize = i;
            while (at > 0 and values[@as(usize, @intCast(order[at - 1])) * stride] > value) {
                order[at] = order[at - 1];
                at -= 1;
            }
            order[at] = @intCast(i);
        }
        return order;
    }
    let next = try unsafe { alloc.alloc(i32, size) };
    defer { unsafe { alloc.free(next); } }
    let counts: [256]usize = undefined;
    let shift: u5 = 0;
    while (true) {
        for (d of 0..256) counts[d] = 0;
        for (i of 0..size) counts[(@as(u32, @bitCast(values[i * stride] + bias)) >> shift) & 255] += 1;
        const first_bucket: usize = (@as(u32, @bitCast(values[0] + bias)) >> shift) & 255;
        if (counts[first_bucket] != size) {
            let total: usize = 0;
            for (d of 0..256) { const c = counts[d]; counts[d] = total; total += c; }
            for (i of 0..size) {
                const at_idx = order[i];
                const b: usize = (@as(u32, @bitCast(values[@as(usize, @intCast(at_idx)) * stride] + bias)) >> shift) & 255;
                next[counts[b]] = at_idx;
                counts[b] += 1;
            }
            const tmp = order;
            order = next;
            next = tmp;
        }
        if (shift == 24) break;
        shift += 8;
    }
    return order;
}

fn mergeEdits(alloc: std.mem.Allocator, writers: []const *Edits, out_keys: *std.ArrayList(i32), out_code: *std.ArrayList(StoredCode)): !void {
    if (writers.len == 0) return;
    if (writers.len == 1) {
        try out_keys.appendSlice(alloc, writers[0].keys.items);
        try out_code.appendSlice(alloc, writers[0].code.items);
        return;
    }
    let total: usize = 0;
    for (ed of writers) total += ed.code.items.len;
    try out_keys.ensureTotalCapacity(alloc, total);
    try out_code.ensureTotalCapacity(alloc, total);
    let next = try unsafe { alloc.alloc(usize, writers.len) };
    defer { unsafe { alloc.free(next); } }
    for (i of 0..writers.len) next[i] = 0;

    while (true) {
        let best: usize? = null;
        let best_key: i32 = std.math.maxInt(i32);
        let bound: i32 = std.math.maxInt(i32);
        for (w of 0..writers.len) {
            const ed = writers[w];
            const e_idx = next[w];
            if (e_idx < ed.code.items.len) {
                const key = ed.keys.items[e_idx];
                const wins = if (b := best)
                    (key < best_key or (key == best_key and (if ((key & 3) == SIDE_BEFORE) ed.rank > writers[b].rank else ed.rank < writers[b].rank)))
                else
                    true;
                if (wins) {
                    if (best != null) bound = best_key;
                    best = w;
                    best_key = key;
                } else if (key < bound) {
                    bound = key;
                }
            }
        }
        const chosen = best ?? return;
        const ed = writers[chosen];
        let e_idx = next[chosen];
        while (true) {
            try out_keys.append(alloc, ed.keys.items[e_idx]);
            try out_code.append(alloc, ed.code.items[e_idx]);
            e_idx += 1;
            if (e_idx >= ed.code.items.len or ed.keys.items[e_idx] >= bound) break;
        }
        next[chosen] = e_idx;
    }
}

fn freeStoredCode(alloc: std.mem.Allocator, stored: StoredCode) {
    switch (stored) {
        .many => |arr| unsafe { alloc.free(arr) },
        else => {},
    }
}

fn readCode(alloc: std.mem.Allocator, code: Code): !StoredCode {
    switch (code) {
        .text => |t| return if (t.len == 0) .empty else StoredCode{ .single = FlatCode{ .text = t } },
        .range => |r| {
            if (!isRange(r.start, r.end, r.source.content.len)) return MuggleError.OutOfRange;
            return StoredCode{ .single = FlatCode{ .range = r } };
        },
        .slice => |s| return StoredCode{ .single = FlatCode{ .slice = s } },
        .list => |items| {
            let flat: std.ArrayList(FlatCode) = .empty;
            errdefer flat.deinit(alloc);
            try flattenCode(alloc, items, &flat);
            if (flat.items.len == 0) { flat.deinit(alloc); return .empty; }
            if (flat.items.len == 1) { const only = flat.items[0]; flat.deinit(alloc); return StoredCode{ .single = only }; }
            return StoredCode{ .many = try flat.toOwnedSlice(alloc) };
        },
    }
}

fn flattenCode(alloc: std.mem.Allocator, items: []const Code, flat: *std.ArrayList(FlatCode)): !void {
    for (item of items) {
        switch (item) {
            .text => |t| { if (t.len > 0) try flat.append(alloc, FlatCode{ .text = t }); },
            .range => |r| {
                if (!isRange(r.start, r.end, r.source.content.len)) return MuggleError.OutOfRange;
                try flat.append(alloc, FlatCode{ .range = r });
            },
            .slice => |s| try flat.append(alloc, FlatCode{ .slice = s }),
            .list => |nested| try flattenCode(alloc, nested, flat),
        }
    }
}

fn collectSlices(alloc: std.mem.Allocator, stored: StoredCode, out: *std.ArrayList(*Cut)): !void {
    switch (stored) {
        .empty => {},
        .single => |atom| switch (atom) { .slice => |s| try out.append(alloc, s), else => {} },
        .many => |arr| {
            for (atom of arr) switch (atom) { .slice => |s| try out.append(alloc, s), else => {} };
        },
    }
}

fn renders(alloc: std.mem.Allocator, slice: *Cut, owner: *Cut): !bool {
    if (slice == owner) return true;
    let seen: std.AutoHashMapUnmanaged(usize, void) = .{};
    defer seen.deinit(alloc);
    try seen.put(alloc, unsafe { @intFromPtr(owner) }, {});
    let walk = ManagedVec<*Cut>.init(alloc);
    try walk.push(owner);

    while (walk.items.len > 0) {
        const cur = walk.pop().?;
        for (rref of cur.renderers.items) {
            const by_opt: (*Cut)? = switch (rref) {
                .at_char => |ac| ac.rewrite.ownerAt(ac.at),
                .cut_parent => |cp| cp.parent,
            };
            if (by := by_opt) {
                if (by == slice) return true;
                const key: usize = unsafe { @intFromPtr(by) };
                if (!seen.contains(key)) {
                    try seen.put(alloc, key, {});
                    try walk.push(by);
                }
            }
        }
    }
    return false;
}

fn renderFlatCode(atom: FlatCode, sink: PieceSink): !void {
    switch (atom) {
        .text => |t| { if (t.len > 0) try sink.emit(Piece{ .text = t }); },
        .range => |r| try sink.emit(Piece{ .range = r }),
        .slice => |s| try s.render(sink),
    }
}

fn renderStoredCode(stored: StoredCode, sink: PieceSink): !void {
    switch (stored) {
        .empty => {},
        .single => |atom| try renderFlatCode(atom, sink),
        .many => |arr| {
            for (atom of arr) try renderFlatCode(atom, sink);
        },
    }
}

pub fn createSourceRewrite(alloc: std.mem.Allocator, source: *const Source): !*SourceRewrite {
    return try SourceRewrite.init(alloc, source);
}
