// Slide geometry, grouping, snap point computation, scroll containment, limits,
// progress, visibility (SlidesInView), and infinite loop points (SlideLooper).

const std = @import("std");
import {
    mathAbs,
    deltaAbs,
    Limit,
    Alignment,
    Axis,
    NodeRect,
    ScrollContainMode,
    SlidesToScrollMode,
} from "./utils.cp";

pub struct SlideSizesInfo {
    pub slide_sizes: []f64 = &.{};
    pub slide_sizes_with_gaps: []f64 = &.{};
    pub start_gap: f64 = 0.0;
    pub end_gap: f64 = 0.0;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.slide_sizes.len > 0) unsafe { allocator.free(_.slide_sizes); }
        if (_.slide_sizes_with_gaps.len > 0) unsafe { allocator.free(_.slide_sizes_with_gaps); }
    }
}

/// Measure slide sizes and inter-slide gaps along the scroll axis.
pub fn computeSlideSizes(
    allocator: std.mem.Allocator,
    axis: Axis,
    container_rect: NodeRect,
    slide_rects: []const NodeRect,
    loop_mode: bool,
): SlideSizesInfo! {
    const n = slide_rects.len;
    if (n == 0) return SlideSizesInfo{};

    let sizes = try unsafe { allocator.alloc(f64, n) };
    let sizes_with_gaps = try unsafe { allocator.alloc(f64, n) };
    let i: usize = 0;
    while (i < n) : (i += 1) {
        sizes[i] = axis.measureSize(slide_rects[i]);
    }

    const start_gap = mathAbs(axis.startEdge(container_rect) - axis.startEdge(slide_rects[0]));
    const end_gap = mathAbs(axis.endEdge(container_rect) - axis.endEdge(slide_rects[n - 1]));

    i = 0;
    while (i < n) : (i += 1) {
        if (i + 1 < n) {
            sizes_with_gaps[i] = mathAbs(axis.startEdge(slide_rects[i + 1]) - axis.startEdge(slide_rects[i]));
        } else {
            sizes_with_gaps[i] = sizes[i] + (if (loop_mode) start_gap else end_gap);
        }
    }

    return SlideSizesInfo{
        slide_sizes: sizes,
        slide_sizes_with_gaps: sizes_with_gaps,
        start_gap: start_gap,
        end_gap: end_gap,
    };
}

pub struct SlideGroup {
    pub indices: []usize = &.{};
}

/// Group slides according to `slidesToScroll` (fixed chunk size or `"auto"` fitting within `view_size`).
pub fn groupSlides(
    allocator: std.mem.Allocator,
    mode: SlidesToScrollMode,
    step: usize,
    slide_sizes_with_gaps: []const f64,
    view_size: f64,
    start_gap: f64,
    end_gap: f64,
    loop_mode: bool,
): ([]SlideGroup)! {
    const n = slide_sizes_with_gaps.len;
    if (n == 0) return unsafe { allocator.alloc(SlideGroup, 0) };

    let groups = std.ArrayList(SlideGroup).empty;
    errdefer groups.deinit(allocator);

    if (mode == SlidesToScrollMode.Fixed) {
        const chunk = if (step == 0) @as(usize, 1) else step;
        let i: usize = 0;
        while (i < n) : (i += chunk) {
            const end = @min(i + chunk, n);
            let idxs = try unsafe { allocator.alloc(usize, end - i) };
            let k: usize = 0;
            while (i + k < end) : (k += 1) idxs[k] = i + k;
            try groups.append(allocator, SlideGroup{ indices: idxs });
        }
        return groups.toOwnedSlice(allocator);
    }

    // Auto grouping: pack consecutive slides up to view_size
    let cur = std.ArrayList(usize).empty;
    defer cur.deinit(allocator);
    let acc: f64 = if (loop_mode) 0.0 else start_gap;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const s = slide_sizes_with_gaps[i];
        const extra = if (i + 1 == n && !loop_mode) end_gap else 0.0;
        if (cur.items.len > 0 && acc + s + extra > view_size + 2.0) {
            try groups.append(allocator, SlideGroup{ indices: try cur.toOwnedSlice(allocator) });
            acc = 0.0;
        }
        try cur.append(allocator, i);
        acc += s;
    }
    if (cur.items.len > 0) {
        try groups.append(allocator, SlideGroup{ indices: try cur.toOwnedSlice(allocator) });
    }
    return groups.toOwnedSlice(allocator);
}

pub struct ScrollSnapsInfo {
    pub snaps: []f64 = &.{};
    pub snaps_aligned: []f64 = &.{};
    pub content_size: f64 = 0.0;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.snaps.len > 0) unsafe { allocator.free(_.snaps); }
        if (_.snaps_aligned.len > 0) unsafe { allocator.free(_.snaps_aligned); }
    }
}

/// Compute raw and alignment-adjusted snap points for each slide group, applying ScrollContain if non-looping.
pub fn computeScrollSnaps(
    allocator: std.mem.Allocator,
    axis: Axis,
    alignment: Alignment,
    container_rect: NodeRect,
    slide_rects: []const NodeRect,
    sizes_info: SlideSizesInfo,
    groups: []const SlideGroup,
    view_size: f64,
    contain_mode: ScrollContainMode,
    loop_mode: bool,
): ScrollSnapsInfo! {
    const n = slide_rects.len;
    if (n == 0 || groups.len == 0) return ScrollSnapsInfo{};

    let content_size: f64 = 0.0;
    for (swg of sizes_info.slide_sizes_with_gaps) content_size += swg;

    let raw_snaps = try unsafe { allocator.alloc(f64, groups.len) };
    let aligned_snaps = try unsafe { allocator.alloc(f64, groups.len) };

    const container_start = axis.startEdge(container_rect);
    let g: usize = 0;
    while (g < groups.len) : (g += 1) {
        const grp = groups[g];
        const first_idx = grp.indices[0];
        const offset = -mathAbs(container_start - axis.startEdge(slide_rects[first_idx]));
        raw_snaps[g] = offset;

        let grp_size: f64 = 0.0;
        for (idx of grp.indices) grp_size += sizes_info.slide_sizes[idx];
        aligned_snaps[g] = offset + alignment.measure(grp_size);
    }

    // Apply ScrollContain when not looping
    if (!loop_mode && contain_mode != ScrollContainMode.None) {
        const max_scroll = -(content_size - view_size);
        if (content_size <= view_size) {
            const centered = alignment.measure(content_size);
            if (contain_mode == ScrollContainMode.TrimSnaps) {
                unsafe { allocator.free(raw_snaps); }
                unsafe { allocator.free(aligned_snaps); }
                let single_raw = try unsafe { allocator.alloc(f64, 1) };
                let single_aligned = try unsafe { allocator.alloc(f64, 1) };
                single_raw[0] = 0.0;
                single_aligned[0] = centered;
                return ScrollSnapsInfo{ snaps: single_raw, snaps_aligned: single_aligned, content_size: content_size };
            }
            for (s of aligned_snaps) {
                * = s;
            }
            let k: usize = 0;
            while (k < aligned_snaps.len) : (k += 1) aligned_snaps[k] = centered;
        } else {
            const scroll_bounds = Limit.init(max_scroll, 0.0);
            let k: usize = 0;
            while (k < aligned_snaps.len) : (k += 1) {
                aligned_snaps[k] = scroll_bounds.constrain(aligned_snaps[k]);
            }
            if (contain_mode == ScrollContainMode.TrimSnaps && aligned_snaps.len > 1) {
                let trimmed_raw = std.ArrayList(f64).empty;
                let trimmed_aligned = std.ArrayList(f64).empty;
                k = 0;
                while (k < aligned_snaps.len) : (k += 1) {
                    if (trimmed_aligned.items.len == 0 || deltaAbs(trimmed_aligned.items[trimmed_aligned.items.len - 1], aligned_snaps[k]) > 0.5) {
                        try trimmed_raw.append(allocator, raw_snaps[k]);
                        try trimmed_aligned.append(allocator, aligned_snaps[k]);
                    }
                }
                unsafe { allocator.free(raw_snaps); }
                unsafe { allocator.free(aligned_snaps); }
                return ScrollSnapsInfo{
                    snaps: try trimmed_raw.toOwnedSlice(allocator),
                    snaps_aligned: try trimmed_aligned.toOwnedSlice(allocator),
                    content_size: content_size,
                };
            }
        }
    }

    return ScrollSnapsInfo{
        snaps: raw_snaps,
        snaps_aligned: aligned_snaps,
        content_size: content_size,
    };
}

/// Compute scroll limit from snap list and content size.
pub fn computeScrollLimit(content_size: f64, snaps_aligned: []const f64, loop_mode: bool): Limit {
    if (snaps_aligned.len == 0) return Limit.init(0.0, 0.0);
    const max_snap = snaps_aligned[0];
    const last_snap = snaps_aligned[snaps_aligned.len - 1];
    const min_snap = if (loop_mode) max_snap - content_size else last_snap;
    return Limit.init(min_snap, max_snap);
}

/// Normalize scroll location into `[0, 1]` progress (or looping progress).
pub struct ScrollProgress {
    pub limit: Limit = Limit{},

    pub static fn init(limit: Limit): ScrollProgress {
        return ScrollProgress{ limit: limit };
    }

    pub fn get(location: f64): f64 {
        if (_.limit.length == 0.0) return 0.0;
        const current = location - _.limit.max;
        return current / -_.limit.length;
    }
}

/// Determine which slide indices are currently visible in the viewport given `location` and `threshold`.
pub fn computeSlidesInView(
    allocator: std.mem.Allocator,
    axis: Axis,
    container_rect: NodeRect,
    slide_rects: []const NodeRect,
    location: f64,
    view_size: f64,
    threshold: f64,
): ([]usize)! {
    let visible = std.ArrayList(usize).empty;
    errdefer visible.deinit(allocator);

    const container_start = axis.startEdge(container_rect);
    let i: usize = 0;
    while (i < slide_rects.len) : (i += 1) {
        const slide_size = axis.measureSize(slide_rects[i]);
        const slide_start = mathAbs(container_start - axis.startEdge(slide_rects[i])) + location;
        const slide_end = slide_start + slide_size;
        const overlap_start = @max(0.0, slide_start);
        const overlap_end = @min(view_size, slide_end);
        const overlap = @max(0.0, overlap_end - overlap_start);
        const ratio = if (slide_size > 0.0) overlap / slide_size else 0.0;
        if (threshold <= 0.0) {
            if (overlap > 0.0) try visible.append(allocator, i);
        } else {
            if (ratio >= threshold) try visible.append(allocator, i);
        }
    }
    return visible.toOwnedSlice(allocator);
}

pub struct LoopPoint {
    pub index: usize = 0;
    pub loop_point: f64 = 0.0;
    pub target_offset: f64 = 0.0;
}

/// Compute whether the carousel has enough content to loop seamlessly and generate LoopPoints.
pub struct SlideLooper {
    pub can_loop: bool = false;
    pub loop_points: []LoopPoint = &.{};

    pub static fn init(
        allocator: std.mem.Allocator,
        view_size: f64,
        content_size: f64,
        slide_sizes_with_gaps: []const f64,
        snaps: []const f64,
    ): SlideLooper! {
        const n = slide_sizes_with_gaps.len;
        if (n == 0 || content_size <= view_size) {
            return SlideLooper{ can_loop: false, loop_points: try unsafe { allocator.alloc(LoopPoint, 0) } };
        }
        let max_slide: f64 = 0.0;
        for (s of slide_sizes_with_gaps) {
            if (s > max_slide) max_slide = s;
        }
        const can = content_size - max_slide >= view_size;
        if (!can) {
            return SlideLooper{ can_loop: false, loop_points: try unsafe { allocator.alloc(LoopPoint, 0) } };
        }

        let pts = std.ArrayList(LoopPoint).empty;
        errdefer pts.deinit(allocator);
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const snap_pos = if (i < snaps.len) snaps[i] else 0.0;
            try pts.append(allocator, LoopPoint{
                index: i,
                loop_point: snap_pos - content_size,
                target_offset: content_size,
            });
        }
        return SlideLooper{
            can_loop: true,
            loop_points: try pts.toOwnedSlice(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.loop_points.len > 0) unsafe { allocator.free(_.loop_points); }
    }
}
