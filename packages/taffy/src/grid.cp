// Source: Absorbed from /data/dev/capsurf/vendor/taffy/src/compute/grid/ | Synced: 2026-12-03
// Pure CP CSS Grid layout algorithm: repeat(count/auto-fill/auto-fit), minmax, sparse/dense auto-placement,
// negative grid lines, ascending-span intrinsic track distribution, iterative fr solving, and track/cell alignment.
// [from vendor/taffy/src/compute/grid/alignment.rs]
// Alignment of tracks and final positioning of items
// [from vendor/taffy/src/compute/grid/explicit_grid.rs]
// Helper functions for initialising GridTrack's from styles
// This mainly consists of evaluating GridAutoTracks
// [from vendor/taffy/src/compute/grid/implicit_grid.rs]
// This module is not required for spec compliance, but is used as a performance optimisation
// to reduce the number of allocations required when creating a grid.
// [from vendor/taffy/src/compute/grid/mod.rs]
// This module is a partial implementation of the CSS Grid Level 1 specification
// <https://www.w3.org/TR/css-grid-1>
// [from vendor/taffy/src/compute/grid/placement.rs]
// Implements placing items in the grid and resolving the implicit grid.
// <https://www.w3.org/TR/css-grid-1/#placement>
// [from vendor/taffy/src/compute/grid/track_sizing.rs]
// Implements the track sizing algorithm
// <https://www.w3.org/TR/css-grid-1/#layout-algorithm>
// [from vendor/taffy/src/compute/grid/types/cell_occupancy.rs]
// Contains CellOccupancyMatrix used to track occupied cells during grid placement
// [from vendor/taffy/src/compute/grid/types/coordinates.rs]
// Taffy uses two coordinate systems to refer to grid lines (the gaps/gutters between rows/columns):
// [from vendor/taffy/src/compute/grid/types/grid_item.rs]
// Contains GridItem used to represent a single grid item during layout
// [from vendor/taffy/src/compute/grid/types/grid_track.rs]
// Contains GridTrack used to represent a single grid track (row/column) during layout
// [from vendor/taffy/src/compute/grid/types/grid_track_counts.rs]
// Contains TrackCounts used to keep track of the number of tracks in the explicit and implicit grids.
// Also contains coordinate conversion functions which depend on those counts
//
// Taffy uses two coordinate systems to refer to grid lines (the gaps/gutters between rows/columns):
//
//   "CSS Grid Line" coordinates are those used in grid-row/grid-column in the CSS grid spec:
//     - 0 is not a valid index
//     - The line at left hand (or top) edge of the explicit grid is line 1
//       (and counts up from there)
//     - The line at the right hand (or bottom) edge of the explicit grid in -1
//       (and counts down from there)
//
//   "OriginZero" coordinates are a normalized form:
//     - The line at left hand (or top) edge of the explicit grid is line 0
//     - The next line to the right (or down) is 1, and so on
//     - The next line to the left (or up) is -1, and so on
//
// Taffy also uses two coordinate systems to refer to grid tracks (rows/columns):
//
//   Both of these systems represent the entire implicit grid, not just the explicit grid.
//
//   "CellOccupancyMatrix track indices":
//       - These are indexes into the CellOccupancyMatrix
//       - The CellOccupancyMatrix stores only tracks
//       - 0 is the leftmost track of the implicit grid, and indexes count up there
//
//   "GridTrackVec track indices":
//       - The GridTrackVecs store both lines and tracks, so:
//           - even indices (0, 2, 4, etc) represent lines
//           - odd indices (1, 3, 5, etc) represent tracks
//           - These is always an odd number of
//       - Index 1 is the leftmost track of the implicit grid. Index 3 is the second leftmost track, etc.
//       - Index 0 is the leftmost grid line. Index 2 is the second leftmost line, etc.
//
// [from vendor/taffy/src/compute/grid/types/mod.rs]
// Structs and enums that are used within the grid module

import {
    Point,
    Size,
    Rect,
    Line,
    AvailableSpace,
    Layout,
    f32Max,
    f32Min,
    f32Clamp,
    rectHorizontalSum,
    rectVerticalSum,
} from "./geometry.cp";
import {
    Display,
    Direction,
    Overflow,
    Position,
    JustifyContent,
    AlignItems,
    AlignContent,
    TrackSizingKind,
    TrackSizingFunction,
    GridPlacement,
    GridTemplateArea,
    NamedGridLine,
    GridAutoFlow,
    LengthPercentageAuto,
    Style,
    resolveAlignSelf,
    resolveRectLp,
    resolveRectLpa,
} from "./style.cp";
import {
    NodeId,
    RunMode,
    SizingMode,
    LayoutInput,
    LayoutOutput,
    TaffyStore,
    ComputeChildFn,
    resolveScrollbarGutter,
    applyAspectRatioToSize,
    resolveNodeExplicitSize,
    resolveNodeMinSize,
    resolveNodeMaxSize,
    markHiddenSubtree,
} from "./store.cp";
import {
    AxisStaticPosition,
    OofCandidate,
    computeAbsoluteChild,
} from "./oof.cp";

const INF_TRACK: f32 = 1.0e30;
// The maximum number of tracks in each direction from the start of the explicit grid (line 0 in
// OriginZero coordinates), and the maximum span of a single grid item. This limits the grid to
// `2 * MAX_GRID_TRACKS` total tracks in each axis (including explicit tracks, which count against
// the positive limit). Grids larger than this limit are clamped.
//
// See: <https://www.w3.org/TR/css-grid-1/#overlarge-grids>
pub const MAX_GRID_TRACKS: u16 = 1000;
// The lowest valid grid line in OriginZero coordinates
pub const MIN_OZ_LINE: i16 = -1000;
// The highest valid grid line in OriginZero coordinates
pub const MAX_OZ_LINE: i16 = 1000;

// The auto-repeat fit strategy to use
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AutoRepeatStrategy {
    // If the grid container has a definite size or max size in the relevant axis:
    //   - then the number of repetitions is the largest possible positive integer that does not cause the grid to overflow the content
    //     box of its grid container.
    MaxRepetitionsThatDoNotOverflow,
    // Otherwise, if the grid container has a definite min size in the relevant axis:
    //   - then the number of repetitions is the smallest possible positive integer that fulfills that minimum requirement
    MinRepetitionsThatDoOverflow,
    Exact,
}

struct AutoRepeatResolution {
    size: f32? = null;
    strategy: AutoRepeatStrategy = .MaxRepetitionsThatDoNotOverflow;
}

// Represents a single grid item
struct GridItem {
    // The id of the node that this item represents
    node: NodeId = 0;
    col_start: usize = 0;
    col_end: usize = 1;
    row_start: usize = 0;
    row_end: usize = 1;
    has_col: bool = false;
    has_row: bool = false;
    col_span: usize = 1;
    row_span: usize = 1;
    position: Position = .Relative;
    inset: Rect<LengthPercentageAuto> = Rect<LengthPercentageAuto>{
        left: LengthPercentageAuto.auto(),
        right: LengthPercentageAuto.auto(),
        top: LengthPercentageAuto.auto(),
        bottom: LengthPercentageAuto.auto(),
    };
    // The item's margin style
    margin: Rect<f32> = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    margin_left_auto: bool = false;
    margin_right_auto: bool = false;
    margin_top_auto: bool = false;
    margin_bottom_auto: bool = false;
    overflow_x: Overflow = .Visible;
    overflow_y: Overflow = .Visible;
    pb_w: f32 = 0.0;
    pb_h: f32 = 0.0;
    exp_w: f32? = null;
    exp_h: f32? = null;
    min_w: f32? = null;
    max_w: f32? = null;
    min_h: f32? = null;
    max_h: f32? = null;
    // The item's justify_self property, or the parent's justify_items property if it is `None`
    justify_self: AlignItems = .Stretch;
    // The item's align_self property, or the parent's align_items property if it is `None`
    align_self: AlignItems = .Stretch;
    // The item's first baseline (horizontal), measured from the top of its border box. Set from the item's
    // intrinsic layout when resolving baseline alignment during track sizing, then from its final layout.
    baseline: f32 = 0.0;
    measured_h: f32 = 0.0;
    has_baseline_measured: bool = false;
    crosses_flex_col: bool = false;
    crosses_intrinsic_col: bool = false;
    crosses_flex_row: bool = false;
    // Whether the item crosses a intrinsic row
    crosses_intrinsic_row: bool = false;
}

// Internal sizing information for a single grid track (row/column)
// Gutters between tracks are sized similarly to actual tracks, so they
// are also represented by this struct
struct GridTrack {
    func: TrackSizingFunction = TrackSizingFunction.auto();
    // The size (width/height as applicable) of the track
    base_size: f32 = 0.0;
    // A temporary scratch value when sizing tracks
    // Note: can be infinity
    growth_limit: f32 = INF_TRACK;
    planned_base_increase: f32 = 0.0;
    planned_limit_increase: f32 = 0.0;
    // A temporary scratch value when "distributing space" to avoid clobbering planned increase variable
    item_incurred_increase: f32 = 0.0;
    // The resolved `fit-content()` limit of the max track sizing function (infinity if it is not `fit-content()`
    // or the limit cannot be resolved). Resolved once per track sizing pass by `resolve_fit_content_limit`.
    fit_content_limit: f32? = null;
    // The distance of the start of the track from the start of the grid container
    offset: f32 = 0.0;
    is_auto_fit: bool = false;
    // Whether the track is a collapsed track/gutter. Collapsed tracks are effectively treated as if
    // they don't exist for the purposes of grid sizing. Gutters between collapsed tracks are also collapsed.
    is_collapsed: bool = false;
    frozen: bool = false;

    // Returns the track's growth limit, capped by its `fit-content()` limit (if any)
    fn fitContentLimitedGrowthLimit(): f32 {
        if (lim := _.fit_content_limit) {
            return f32Min(_.growth_limit, lim);
        }
        return _.growth_limit;
    }
}

struct ExpandedTracks {
    tracks: []GridTrack = [];
    len: usize = 0;
}

fn resolveDefiniteTrackSize(kind: TrackSizingKind, val: f32, container_inner: f32?): f32? {
    if (kind == .Length) {
        return f32Max(0.0, val);
    }
    if (kind == .Percent) {
        if (ci := container_inner) {
            return f32Max(0.0, ci * val);
        }
        return null;
    }
    return null;
}

fn autoRepeatTrackMinContribution(tf: TrackSizingFunction, container_inner: f32?): f32 {
    if (tf.kind == .Length) {
        return f32Max(0.0, tf.value);
    }
    if (tf.kind == .Percent) {
        if (ci := container_inner) {
            return f32Max(0.0, ci * tf.value);
        }
        return 0.0;
    }
    if (tf.kind == .MinMax) {
        if (v := resolveDefiniteTrackSize(tf.min_kind, tf.min_value, container_inner)) {
            return v;
        }
        if (v := resolveDefiniteTrackSize(tf.max_kind, tf.max_value, container_inner)) {
            return v;
        }
    }
    return 0.0;
}

fn initGridTrack(tf: TrackSizingFunction, container_inner: f32?, is_auto_fit: bool): GridTrack {
    let base: f32 = 0.0;
    let limit: f32 = INF_TRACK;
    switch (tf.kind) {
        .Length => {
            base = f32Max(0.0, tf.value);
            limit = base;
        }
        .Percent => {
            if (ci := container_inner) {
                base = f32Max(0.0, ci * tf.value);
                limit = base;
            }
        }
        .MinMax => {
            if (min_v := resolveDefiniteTrackSize(tf.min_kind, tf.min_value, container_inner)) {
                base = min_v;
            }
            if (max_v := resolveDefiniteTrackSize(tf.max_kind, tf.max_value, container_inner)) {
                limit = f32Max(base, max_v);
            }
        }
        else => {}
    }
    return GridTrack{
        func: tf,
        base_size: base,
        growth_limit: limit,
        offset: 0.0,
        is_auto_fit: is_auto_fit,
        is_collapsed: false,
        frozen: false,
    };
}

fn trackHasFixedComponent(tf: TrackSizingFunction): bool {
    if (tf.kind == .Length || tf.kind == .Percent) {
        return true;
    }
    if (tf.kind == .MinMax) {
        if (tf.min_kind == .Length || tf.min_kind == .Percent) {
            return true;
        }
        if (tf.max_kind == .Length || tf.max_kind == .Percent) {
            return true;
        }
    }
    return false;
}

/// CSS Grid §7.2.3.2: treat each track as its max track sizing function if definite,
/// or as its min track sizing function otherwise, flooring max by min if both are definite.
fn autoRepeatTrackDefiniteValue(tf: TrackSizingFunction, container_inner: f32?): f32 {
    if (tf.kind == .Length) {
        return f32Max(0.0, tf.value);
    }
    if (tf.kind == .Percent) {
        if (ci := container_inner) {
            return f32Max(0.0, ci * tf.value);
        }
        return 0.0;
    }
    if (tf.kind == .MinMax) {
        const min_opt = resolveDefiniteTrackSize(tf.min_kind, tf.min_value, container_inner);
        const max_opt = resolveDefiniteTrackSize(tf.max_kind, tf.max_value, container_inner);
        if (max_v := max_opt) {
            if (min_v := min_opt) {
                return f32Max(max_v, min_v);
            }
            return max_v;
        }
        if (min_v := min_opt) {
            return min_v;
        }
    }
    return 0.0;
}

fn resolveAutoRepeatConstraint(
    inner_size: f32?,
    min_size: f32?,
    max_size: f32?,
    avail_size: f32?,
    inset: f32
): AutoRepeatResolution {
    if (sz := inner_size) {
        return AutoRepeatResolution{
            size: sz,
            strategy: .MaxRepetitionsThatDoNotOverflow,
        };
    }
    if (max_v := max_size) {
        return AutoRepeatResolution{
            size: f32Max(0.0, max_v - inset),
            strategy: .MaxRepetitionsThatDoNotOverflow,
        };
    }
    if (min_v := min_size) {
        return AutoRepeatResolution{
            size: f32Max(0.0, min_v - inset),
            strategy: .MinRepetitionsThatDoOverflow,
        };
    }
    if (av := avail_size) {
        return AutoRepeatResolution{
            size: f32Max(0.0, av - inset),
            strategy: .MaxRepetitionsThatDoNotOverflow,
        };
    }
    return AutoRepeatResolution{
        size: null,
        strategy: .MaxRepetitionsThatDoNotOverflow,
    };
}

/// CSS Grid §7.2.3.2 & taffy explicit_grid.rs: compute repetition count for repeat(auto-fill/auto-fit)
/// respecting AutoRepeatStrategy (MaxRepetitionsThatDoNotOverflow / MinRepetitionsThatDoOverflow / Exact).
// Compute the number of rows and columns in the explicit grid
fn computeAutoRepeatCount(
    template: []const TrackSizingFunction,
    auto_idx: usize,
    avail_inner: f32?,
    gap: f32,
    strategy: AutoRepeatStrategy
): usize {
    // Validate that at most one auto-repetition exists and compute insertion point
    let auto_rep_total: usize = 0;
    let insertion_point: usize = 0;
    let non_auto_sum: f32 = 0.0;
    let non_auto_count: usize = 0;

    let i: usize = 0;
    while (i < template.len) {
        const tf = template[i];
        if (tf.kind == .RepeatAutoFill || tf.kind == .RepeatAutoFit) {
            auto_rep_total += 1;
        } else if (tf.kind == .RepeatCount) {
            const reps: usize = if (tf.repeat_count > 0) (tf.repeat_count as usize) else 1;
            const unit_len: usize = if (tf.repeat_tracks.len > 0) tf.repeat_tracks.len else 1;
            if (i < auto_idx) {
                insertion_point += reps * unit_len;
            }
            if (tf.repeat_tracks.len > 0) {
                let j: usize = 0;
                while (j < tf.repeat_tracks.len) {
                    non_auto_sum += autoRepeatTrackDefiniteValue(tf.repeat_tracks[j], avail_inner) * (reps as f32);
                    j += 1;
                }
                non_auto_count += tf.repeat_tracks.len * reps;
            } else {
                non_auto_sum += autoRepeatTrackDefiniteValue(tf.inlineRepeatedTrack(), avail_inner) * (reps as f32);
                non_auto_count += reps;
            }
        } else {
            if (i < auto_idx) {
                insertion_point += 1;
            }
            non_auto_sum += autoRepeatTrackDefiniteValue(tf, avail_inner);
            non_auto_count += 1;
        }
        i += 1;
    }

    if (auto_rep_total != 1) {
        return 1;
    }

    const rep_tf = template[auto_idx];
    let rep_sum: f32 = 0.0;
    let rep_len: usize = 0;
    if (rep_tf.repeat_tracks.len > 0) {
        rep_len = rep_tf.repeat_tracks.len;
        let j: usize = 0;
        while (j < rep_len) {
            rep_sum += autoRepeatTrackDefiniteValue(rep_tf.repeat_tracks[j], avail_inner);
            j += 1;
        }
    } else {
        rep_len = 1;
        rep_sum = autoRepeatTrackDefiniteValue(rep_tf.inlineRepeatedTrack(), avail_inner);
    }

    if (rep_len == 0) {
        return 1;
    }

    const avail = avail_inner orelse return 1;
    const per_rep_gap = (rep_len as f32) * gap;
    const per_rep_used = rep_sum + per_rep_gap;
    if (per_rep_used <= 0.0001) {
        return 1;
    }

    // Special-case the first repetition because gap count depends on non-repeating tracks
    const first_track_total: usize = non_auto_count + rep_len;
    const first_gap_count: usize = if (first_track_total > 0) (first_track_total - 1) else 0;
    const first_rep_used = non_auto_sum + rep_sum + (first_gap_count as f32) * gap;

    let count: usize = 1;
    if (first_rep_used > avail) {
        count = 1;
    } else {
        const num_rep_that_fit = (avail - first_rep_used) / per_rep_used;
        let extra: usize = 0;
        switch (strategy) {
            .MaxRepetitionsThatDoNotOverflow => {
                const fl = @floor(num_rep_that_fit);
                extra = if (fl > 0.0) @as(usize, @intFromFloat(fl)) else 0;
            }
            .MinRepetitionsThatDoOverflow => {
                const cl = @ceil(num_rep_that_fit);
                extra = if (cl > 0.0) @as(usize, @intFromFloat(cl)) else 0;
            }
            .Exact => {
                const rd = @round(num_rep_that_fit);
                extra = if (rd > 0.0) @as(usize, @intFromFloat(rd)) else 0;
            }
        }
        count = extra + 1;
    }

    // Clamp to MAX_GRID_TRACKS based on insertion point (CSS Grid §overlarge-grids)
    const max_tracks_usize = MAX_GRID_TRACKS as usize;
    const remaining_tracks: usize = if (max_tracks_usize > insertion_point) (max_tracks_usize - insertion_point) else 0;
    if (remaining_tracks == 0) {
        return 1;
    }
    const max_reps = (remaining_tracks + rep_len - 1) / rep_len;
    if (count < 1) {
        count = 1;
    }
    if (count > max_reps) {
        count = max_reps;
    }
    if (count > 256) {
        count = 256;
    }
    return count;
}

// Resolve the track sizing functions of explicit tracks, automatically created tracks, and gutters
// given a set of track counts and all of the relevant styles
fn expandTemplateTracks(
    allocator: std.mem.Allocator,
    template: []const TrackSizingFunction,
    container_inner: f32?,
    avail_for_repeat: f32?,
    gap: f32,
    strategy: AutoRepeatStrategy
): ExpandedTracks {
    if (template.len == 0) {
        return ExpandedTracks{ tracks: [], len: 0 };
    }

    // First pass: calculate total expanded track count
    let total: usize = 0;
    let i: usize = 0;
    while (i < template.len) {
        const tf = template[i];
        if (tf.kind == .RepeatCount) {
            const reps: usize = if (tf.repeat_count > 0) (tf.repeat_count as usize) else 1;
            const unit_len: usize = if (tf.repeat_tracks.len > 0) tf.repeat_tracks.len else 1;
            total += reps * unit_len;
        } else if (tf.kind == .RepeatAutoFill || tf.kind == .RepeatAutoFit) {
            const reps = computeAutoRepeatCount(template, i, avail_for_repeat, gap, strategy);
            const unit_len: usize = if (tf.repeat_tracks.len > 0) tf.repeat_tracks.len else 1;
            total += reps * unit_len;
        } else {
            total += 1;
        }
        i += 1;
    }

    if (total == 0) {
        return ExpandedTracks{ tracks: [], len: 0 };
    }

    let out = allocator.alloc(GridTrack, total) catch return ExpandedTracks{ tracks: [], len: 0 };
    let pos: usize = 0;
    i = 0;
    while (i < template.len) {
        const tf = template[i];
        if (tf.kind == .RepeatCount) {
            const reps: usize = if (tf.repeat_count > 0) (tf.repeat_count as usize) else 1;
            let r: usize = 0;
            while (r < reps) {
                if (tf.repeat_tracks.len > 0) {
                    let j: usize = 0;
                    while (j < tf.repeat_tracks.len) {
                        out[pos] = initGridTrack(tf.repeat_tracks[j], container_inner, false);
                        pos += 1;
                        j += 1;
                    }
                } else {
                    out[pos] = initGridTrack(tf.inlineRepeatedTrack(), container_inner, false);
                    pos += 1;
                }
                r += 1;
            }
        } else if (tf.kind == .RepeatAutoFill || tf.kind == .RepeatAutoFit) {
            const is_fit = tf.kind == .RepeatAutoFit;
            const reps = computeAutoRepeatCount(template, i, avail_for_repeat, gap, strategy);
            let r: usize = 0;
            while (r < reps) {
                if (tf.repeat_tracks.len > 0) {
                    let j: usize = 0;
                    while (j < tf.repeat_tracks.len) {
                        out[pos] = initGridTrack(tf.repeat_tracks[j], container_inner, is_fit);
                        pos += 1;
                        j += 1;
                    }
                } else {
                    out[pos] = initGridTrack(tf.inlineRepeatedTrack(), container_inner, is_fit);
                    pos += 1;
                }
                r += 1;
            }
        } else {
            out[pos] = initGridTrack(tf, container_inner, false);
            pos += 1;
        }
        i += 1;
    }

    return ExpandedTracks{ tracks: out, len: pos };
}

fn strEq(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn strMatchesWithSuffix(full: string, base: string, suffix: string): bool {
    if (full.len != base.len + suffix.len) {
        return false;
    }
    let i: usize = 0;
    while (i < base.len) {
        if (full[i] != base[i]) {
            return false;
        }
        i += 1;
    }
    let j: usize = 0;
    while (j < suffix.len) {
        if (full[base.len + j] != suffix[j]) {
            return false;
        }
        j += 1;
    }
    return true;
}

fn isDotCell(tok: string): bool {
    if (tok.len == 0) {
        return true;
    }
    let i: usize = 0;
    while (i < tok.len) {
        if (tok[i] != '.') {
            return false;
        }
        i += 1;
    }
    return true;
}

fn isSpaceByte(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\r' || b == '\n';
}

struct ParsedTemplateAreas {
    areas: []GridTemplateArea = [];
    len: usize = 0;
    row_count: usize = 0;
    col_count: usize = 0;
}

fn parseAreaRowInto(
    row_str: string,
    row_idx: usize,
    areas_buf: *[]GridTemplateArea,
    areas_len: *usize,
    max_cols: *usize
) {
    let pos: usize = 0;
    let col_idx: usize = 0;
    while (pos < row_str.len) {
        while (pos < row_str.len && isSpaceByte(row_str[pos])) {
            pos += 1;
        }
        if (pos >= row_str.len) {
            break;
        }
        const start = pos;
        while (pos < row_str.len && !isSpaceByte(row_str[pos])) {
            pos += 1;
        }
        const tok = row_str[start..pos];
        if (!isDotCell(tok)) {
            let found = false;
            let ai: usize = 0;
            while (ai < areas_len.*) {
                if (strEq(areas_buf[ai].name, tok)) {
                    const r1: u16 = (row_idx + 1) as u16;
                    const r2: u16 = (row_idx + 2) as u16;
                    const c1: u16 = (col_idx + 1) as u16;
                    const c2: u16 = (col_idx + 2) as u16;
                    if (r1 < areas_buf[ai].row_start) {
                        areas_buf[ai].row_start = r1;
                    }
                    if (r2 > areas_buf[ai].row_end) {
                        areas_buf[ai].row_end = r2;
                    }
                    if (c1 < areas_buf[ai].column_start) {
                        areas_buf[ai].column_start = c1;
                    }
                    if (c2 > areas_buf[ai].column_end) {
                        areas_buf[ai].column_end = c2;
                    }
                    found = true;
                    break;
                }
                ai += 1;
            }
            if (!found && areas_len.* < areas_buf.len) {
                areas_buf[areas_len.*] = GridTemplateArea{
                    name: tok,
                    row_start: (row_idx + 1) as u16,
                    row_end: (row_idx + 2) as u16,
                    column_start: (col_idx + 1) as u16,
                    column_end: (col_idx + 2) as u16,
                };
                areas_len.* += 1;
            }
        }
        col_idx += 1;
    }
    if (col_idx > max_cols.*) {
        max_cols.* = col_idx;
    }
}

pub fn parseGridTemplateAreas(allocator: std.mem.Allocator, area_rows: []const string): []GridTemplateArea {
    const parsed = parseGridTemplateAreasDetailed(allocator, area_rows);
    if (parsed.len == 0) {
        if (parsed.areas.len > 0) {
            allocator.free(parsed.areas);
        }
        return [];
    }
    return parsed.areas[0..parsed.len];
}

fn parseGridTemplateAreasDetailed(allocator: std.mem.Allocator, area_rows: []const string): ParsedTemplateAreas {
    if (area_rows.len == 0) {
        return ParsedTemplateAreas{};
    }
    // Count upper bound of tokens across all rows
    let cap: usize = 16;
    let ri: usize = 0;
    while (ri < area_rows.len) {
        cap += area_rows[ri].len / 2 + 1;
        ri += 1;
    }
    let buf = allocator.alloc(GridTemplateArea, cap) catch return ParsedTemplateAreas{};
    let len: usize = 0;
    let row_count: usize = 0;
    let col_count: usize = 0;

    ri = 0;
    while (ri < area_rows.len) {
        const s = area_rows[ri];
        let has_quote = false;
        let qi: usize = 0;
        while (qi < s.len) {
            if (s[qi] == '"') {
                has_quote = true;
                break;
            }
            qi += 1;
        }
        if (has_quote) {
            let p: usize = 0;
            while (p < s.len) {
                while (p < s.len && s[p] != '"') {
                    p += 1;
                }
                if (p >= s.len) {
                    break;
                }
                p += 1;
                const q_start = p;
                while (p < s.len && s[p] != '"') {
                    p += 1;
                }
                const sub = s[q_start..p];
                parseAreaRowInto(sub, row_count, buf, *len, *col_count);
                row_count += 1;
                if (p < s.len) {
                    p += 1;
                }
            }
        } else {
            parseAreaRowInto(s, row_count, buf, *len, *col_count);
            row_count += 1;
        }
        ri += 1;
    }

    return ParsedTemplateAreas{
        areas: buf,
        len: len,
        row_count: row_count,
        col_count: col_count,
    };
}

fn findNamedArea(areas: []const GridTemplateArea, area_name: string): GridTemplateArea? {
    if (area_name.len == 0) {
        return null;
    }
    let i: usize = 0;
    while (i < areas.len) {
        if (strEq(areas[i].name, area_name)) {
            return areas[i];
        }
        i += 1;
    }
    return null;
}

fn collectMatchingLineIndex(
    name: string,
    nth: i16,
    named_lines: []const NamedGridLine,
    areas: []const GridTemplateArea,
    is_col: bool,
    is_end: bool
): usize? {
    let matches_buf: [64]usize = undefined;
    let mlen: usize = 0;

    // 1. Explicit named grid lines
    let i: usize = 0;
    while (i < named_lines.len && mlen < 64) {
        if (strEq(named_lines[i].name, name) && named_lines[i].line >= 1) {
            matches_buf[mlen] = (named_lines[i].line - 1) as usize;
            mlen += 1;
        }
        i += 1;
    }

    // 2. Implicit <area>-start / <area>-end (and direct <area> shorthand) from grid-template-areas
    i = 0;
    while (i < areas.len && mlen < 64) {
        const a_start: usize = if (is_col) ((areas[i].column_start - 1) as usize) else ((areas[i].row_start - 1) as usize);
        const a_end: usize = if (is_col) ((areas[i].column_end - 1) as usize) else ((areas[i].row_end - 1) as usize);
        if (strMatchesWithSuffix(name, areas[i].name, "-start")) {
            matches_buf[mlen] = a_start;
            mlen += 1;
        } else if (strMatchesWithSuffix(name, areas[i].name, "-end")) {
            matches_buf[mlen] = a_end;
            mlen += 1;
        } else if (strEq(name, areas[i].name)) {
            matches_buf[mlen] = if (is_end) a_end else a_start;
            mlen += 1;
        }
        i += 1;
    }

    if (mlen == 0) {
        return null;
    }

    // Sort matching 0-based line indices ascending (insertion sort)
    let si: usize = 1;
    while (si < mlen) {
        const key = matches_buf[si];
        let sj = si;
        while (sj > 0 && matches_buf[sj - 1] > key) {
            matches_buf[sj] = matches_buf[sj - 1];
            sj -= 1;
        }
        matches_buf[sj] = key;
        si += 1;
    }

    if (nth > 0) {
        const idx = (nth - 1) as usize;
        if (idx < mlen) {
            return matches_buf[idx];
        }
        return matches_buf[mlen - 1] + (idx - (mlen - 1));
    }
    if (nth < 0) {
        const back = (-nth) as usize;
        if (back <= mlen) {
            return matches_buf[mlen - back];
        }
        return 0;
    }
    return matches_buf[0];
}

fn resolveExplicitLineWithNames(
    p: GridPlacement,
    explicit_count: usize,
    named_lines: []const NamedGridLine,
    areas: []const GridTemplateArea,
    is_col: bool,
    is_end: bool
): usize? {
    if (p.isLine()) {
        const raw = p.value;
        if (raw > 0) {
            return (raw - 1) as usize;
        }
        if (raw < 0) {
            const lines_total: i32 = (explicit_count as i32) + 1;
            const resolved: i32 = lines_total + (raw as i32);
            if (resolved >= 0) {
                return resolved as usize;
            }
            return 0;
        }
        return 0;
    }
    if (p.isNamedLine()) {
        return collectMatchingLineIndex(p.name, p.value, named_lines, areas, is_col, is_end);
    }
    return null;
}

fn resolveNamedSpanForward(
    start_line: usize,
    p: GridPlacement,
    named_lines: []const NamedGridLine,
    areas: []const GridTemplateArea,
    is_col: bool
): usize {
    const count: usize = if (p.value > 0) (p.value as usize) else 1;
    let found: usize = 0;
    let best: usize = start_line + count;

    // Collect all candidate lines strictly greater than start_line
    let cands: [64]usize = undefined;
    let clen: usize = 0;
    let i: usize = 0;
    while (i < named_lines.len && clen < 64) {
        if (strEq(named_lines[i].name, p.name) && named_lines[i].line >= 1) {
            const l = (named_lines[i].line - 1) as usize;
            if (l > start_line) {
                cands[clen] = l;
                clen += 1;
            }
        }
        i += 1;
    }
    i = 0;
    while (i < areas.len && clen < 64) {
        const a_start: usize = if (is_col) ((areas[i].column_start - 1) as usize) else ((areas[i].row_start - 1) as usize);
        const a_end: usize = if (is_col) ((areas[i].column_end - 1) as usize) else ((areas[i].row_end - 1) as usize);
        if (strMatchesWithSuffix(p.name, areas[i].name, "-start") && a_start > start_line) {
            cands[clen] = a_start;
            clen += 1;
        } else if (strMatchesWithSuffix(p.name, areas[i].name, "-end") && a_end > start_line) {
            cands[clen] = a_end;
            clen += 1;
        }
        i += 1;
    }
    if (clen > 0) {
        let si: usize = 1;
        while (si < clen) {
            const key = cands[si];
            let sj = si;
            while (sj > 0 && cands[sj - 1] > key) {
                cands[sj] = cands[sj - 1];
                sj -= 1;
            }
            cands[sj] = key;
            si += 1;
        }
        if (count <= clen) {
            best = cands[count - 1];
            found = count;
        }
    }
    if (found == 0) {
        return start_line + count;
    }
    return best;
}

fn resolvePlacementSpan(line: Line<GridPlacement>): usize {
    if (line.start.isSpan() || line.start.isNamedSpan()) {
        return line.start.value as usize;
    }
    if (line.end.isSpan() || line.end.isNamedSpan()) {
        return line.end.value as usize;
    }
    return 1;
}

/// Origin-zero track counts for a single grid axis (taffy implicit_grid.rs / types/grid_track_counts.rs)
// Stores the number of tracks in a given dimension.
// Stores separately the number of tracks in the implicit and explicit grids
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TrackCounts {
    // The number of track in the implicit grid before the explicit grid
    negative_implicit: u16 = 0;
    // The number of tracks in the explicit grid
    explicit: u16 = 0;
    // The number of tracks in the implicit grid after the explicit grid
    positive_implicit: u16 = 0;

    // Create a TrackCounts instance from raw track count numbers
    static fn fromRaw(neg: u16, exp: u16, pos: u16): TrackCounts {
        return TrackCounts{
            negative_implicit: neg,
            explicit: exp,
            positive_implicit: pos,
        };
    }

    fn totalTracks(): usize {
        return (_.negative_implicit as usize) + (_.explicit as usize) + (_.positive_implicit as usize);
    }

    fn ozLineToTrackIndex(oz_line: i16): usize? {
        const neg_i32 = _.negative_implicit as i32;
        const shifted = (oz_line as i32) + neg_i32;
        if (shifted < 0) {
            return null;
        }
        const total = _.totalTracks();
        if ((shifted as usize) > total) {
            return null;
        }
        return shifted as usize;
    }
}

// Kind of OriginZero grid placement (`Auto`, explicit `Line`, or `Span`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum OzPlacementKind {
    Auto,
    Line,
    Span,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OriginZeroPlacement {
    kind: OzPlacementKind = .Auto;
    value: i16 = 0;

    static fn auto(): OriginZeroPlacement {
        return OriginZeroPlacement{ kind: .Auto, value: 0 };
    }

    static fn line(idx: i16): OriginZeroPlacement {
        return OriginZeroPlacement{ kind: .Line, value: idx };
    }

    static fn span(count: u16): OriginZeroPlacement {
        const c: i16 = if (count > 0) (count as i16) else 1;
        return OriginZeroPlacement{ kind: .Span, value: c };
    }

    fn isDefinite(): bool {
        return _.kind == .Line;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ItemOzPlacement {
    horizontal: Line<OriginZeroPlacement> = Line<OriginZeroPlacement>{
        start: OriginZeroPlacement.auto(),
        end: OriginZeroPlacement.auto(),
    };
    vertical: Line<OriginZeroPlacement> = Line<OriginZeroPlacement>{
        start: OriginZeroPlacement.auto(),
        end: OriginZeroPlacement.auto(),
    };
}

struct ChildLineEstimate {
    min_line: i16 = 0;
    max_line: i16 = 0;
    span: u16 = 1;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GridSizeEstimate {
    columns: TrackCounts = TrackCounts{};
    rows: TrackCounts = TrackCounts{};
}

/// Advances the grid auto-placement cursor by one track with saturation (placement.rs:11).
fn advanceGridCursor(position: i16): i16 {
    if (position >= MAX_OZ_LINE) {
        return MAX_OZ_LINE;
    }
    return position + 1;
}

/// Resolves an indefinite span starting at `position` in origin-zero coordinates (placement.rs:17).
pub fn resolveIndefiniteGridSpan(position: i16, span: u16): Line<i16> {
    const pos32 = position as i32;
    const span32 = span as i32;
    const min32 = MIN_OZ_LINE as i32;
    const max32 = MAX_OZ_LINE as i32;
    let s32 = pos32;
    if (s32 < min32) {
        s32 = min32;
    }
    if (s32 > max32) {
        s32 = max32;
    }
    let e32 = pos32 + span32;
    if (e32 < min32) {
        e32 = min32;
    }
    if (e32 > max32) {
        e32 = max32;
    }
    return Line<i16>{ start: s32 as i16, end: e32 as i16 };
}

fn clampOzLine(v: i32): i16 {
    const lo = MIN_OZ_LINE as i32;
    const hi = MAX_OZ_LINE as i32;
    if (v < lo) {
        return MIN_OZ_LINE;
    }
    if (v > hi) {
        return MAX_OZ_LINE;
    }
    return v as i16;
}

// The minimum number of negative implicit track there must be if a grid item starts at this line.
fn impliedNegativeImplicitTracks(min_line: i16): u16 {
    if (min_line < 0) {
        const neg32 = 0 - (min_line as i32);
        return neg32 as u16;
    }
    return 0;
}

// The minimum number of positive implicit track there must be if a grid item end at this line.
fn impliedPositiveImplicitTracks(max_line: i16, explicit_count: u16): u16 {
    const exp32 = explicit_count as i32;
    const max32 = max_line as i32;
    if (max32 > exp32) {
        return (max32 - exp32) as u16;
    }
    return 0;
}

fn placementToOriginZero(
    p: GridPlacement,
    explicit_count: usize,
    names: []const NamedGridLine,
    areas: []const GridTemplateArea,
    is_col: bool,
    is_end: bool
): OriginZeroPlacement {
    switch (p.kind) {
        .Auto => return OriginZeroPlacement.auto(),
        .Span => {
            const sp: u16 = if (p.value > 0) (p.value as u16) else 1;
            return OriginZeroPlacement.span(sp);
        }
        .NamedSpan => {
            const sp: u16 = if (p.value > 0) (p.value as u16) else 1;
            return OriginZeroPlacement.span(sp);
        }
        .Line => {
            if (p.value > 0) {
                return OriginZeroPlacement.line(clampOzLine((p.value as i32) - 1));
            }
            if (p.value < 0) {
                const exp_lines = (explicit_count as i32) + 1;
                return OriginZeroPlacement.line(clampOzLine(exp_lines + (p.value as i32)));
            }
            return OriginZeroPlacement.auto();
        }
        .NamedLine => {
            if (idx := resolveExplicitLineWithNames(p, explicit_count, names, areas, is_col, is_end)) {
                return OriginZeroPlacement.line(clampOzLine(idx as i32));
            }
            return OriginZeroPlacement.auto();
        }
    }
}

/// Helper for computeGridSizeEstimate (implicit_grid.rs:90-162):
/// computes conservative min/max origin-zero lines and indefinite span for one axis of a grid item.
// Helper function for `compute_grid_size_estimate`
// Produces a conservative estimate of the greatest and smallest grid lines used by a single grid item
//
// Values are returned in origin-zero coordinates
fn childMinLineMaxLineSpan(oz_line: Line<OriginZeroPlacement>): ChildLineEstimate {
    const s = oz_line.start;
    const e = oz_line.end;
    let min_v: i32 = 0;
    let max_v: i32 = 0;
    let sp: u16 = 1;

    if (s.kind == .Line && e.kind == .Line) {
        const t1 = s.value as i32;
        const t2 = e.value as i32;
        if (t1 == t2) {
            min_v = t1;
            max_v = t1 + 1;
        } else if (t1 < t2) {
            min_v = t1;
            max_v = t2;
        } else {
            min_v = t2;
            max_v = t1;
        }
    } else if (s.kind == .Line && e.kind == .Auto) {
        const t = s.value as i32;
        min_v = t;
        max_v = t + 1;
    } else if (s.kind == .Line && e.kind == .Span) {
        const t = s.value as i32;
        const sv = if (e.value > 0) (e.value as i32) else 1;
        min_v = t;
        max_v = t + sv;
    } else if (s.kind == .Auto && e.kind == .Line) {
        const t = e.value as i32;
        min_v = t - 1;
        max_v = t;
    } else if (s.kind == .Span && e.kind == .Line) {
        const t = e.value as i32;
        const sv = if (s.value > 0) (s.value as i32) else 1;
        min_v = t - sv;
        max_v = t;
    } else {
        min_v = 0;
        max_v = 0;
        if (s.kind == .Span && s.value > 0) {
            sp = s.value as u16;
        } else if (e.kind == .Span && e.value > 0) {
            sp = e.value as u16;
        } else {
            sp = 1;
        }
    }

    return ChildLineEstimate{
        min_line: clampOzLine(min_v),
        max_line: clampOzLine(max_v),
        span: sp,
    };
}

/// Estimate negative implicit, explicit, and positive implicit track counts for both axes
/// (taffy implicit_grid.rs:18-56).
// Estimate the number of rows and columns in the grid
// This is used as a performance optimisation to pre-size vectors and reduce allocations. It also forms a necessary step
// in the auto-placement
//   - The estimates for the explicit and negative implicit track counts are exact.
//   - However, the estimates for the positive explicit track count is a lower bound as auto-placement can affect this
//     in ways which are impossible to predict until the auto-placement algorithm is run.
//
// Note that this function internally mixes use of grid track numbers and grid line numbers
pub fn computeGridSizeEstimate(
    explicit_col_count: u16,
    explicit_row_count: u16,
    placements: []const ItemOzPlacement
): GridSizeEstimate {
    let col_min: i16 = 0;
    let col_max: i16 = 0;
    let col_max_span: u16 = 0;
    let row_min: i16 = 0;
    let row_max: i16 = 0;
    let row_max_span: u16 = 0;

    let i: usize = 0;
    while (i < placements.len) {
        const ce = childMinLineMaxLineSpan(placements[i].horizontal);
        const re = childMinLineMaxLineSpan(placements[i].vertical);
        if (ce.min_line < col_min) {
            col_min = ce.min_line;
        }
        if (ce.max_line > col_max) {
            col_max = ce.max_line;
        }
        if (ce.span > col_max_span) {
            col_max_span = ce.span;
        }
        if (re.min_line < row_min) {
            row_min = re.min_line;
        }
        if (re.max_line > row_max) {
            row_max = re.max_line;
        }
        if (re.span > row_max_span) {
            row_max_span = re.span;
        }
        i += 1;
    }

    const neg_col = impliedNegativeImplicitTracks(col_min);
    let pos_col = impliedPositiveImplicitTracks(col_max, explicit_col_count);
    const neg_row = impliedNegativeImplicitTracks(row_min);
    let pos_row = impliedPositiveImplicitTracks(row_max, explicit_row_count);

    const tot_col = (neg_col as u32) + (explicit_col_count as u32) + (pos_col as u32);
    if (tot_col < (col_max_span as u32)) {
        const diff = (col_max_span as u32) - (explicit_col_count as u32) - (neg_col as u32);
        pos_col = if (diff > (MAX_GRID_TRACKS as u32)) MAX_GRID_TRACKS else (diff as u16);
    }

    const tot_row = (neg_row as u32) + (explicit_row_count as u32) + (pos_row as u32);
    if (tot_row < (row_max_span as u32)) {
        const diff = (row_max_span as u32) - (explicit_row_count as u32) - (neg_row as u32);
        pos_row = if (diff > (MAX_GRID_TRACKS as u32)) MAX_GRID_TRACKS else (diff as u16);
    }

    return GridSizeEstimate{
        columns: TrackCounts.fromRaw(neg_col, explicit_col_count, pos_col),
        rows: TrackCounts.fromRaw(neg_row, explicit_row_count, pos_row),
    };
}

fn isRegionFree(
    occ: []const bool,
    cols: usize,
    rows: usize,
    c0: usize,
    r0: usize,
    cspan: usize,
    rspan: usize
): bool {
    if (c0 + cspan > cols || r0 + rspan > rows) {
        return false;
    }
    let r = r0;
    while (r < r0 + rspan) {
        let c = c0;
        while (c < c0 + cspan) {
            if (occ[r * cols + c]) {
                return false;
            }
            c += 1;
        }
        r += 1;
    }
    return true;
}

fn markRegion(
    occ: *[]bool,
    cols: usize,
    c0: usize,
    r0: usize,
    cspan: usize,
    rspan: usize
) {
    let r = r0;
    while (r < r0 + rspan) {
        let c = c0;
        while (c < c0 + cspan) {
            occ[r * cols + c] = true;
            c += 1;
        }
        r += 1;
    }
}

fn trackMinKind(func: TrackSizingFunction): TrackSizingKind {
    if (func.kind == .MinMax) {
        return func.min_kind;
    }
    if (func.kind == .Fr) {
        return .Auto;
    }
    return func.kind;
}

fn trackMaxKind(func: TrackSizingFunction): TrackSizingKind {
    if (func.kind == .MinMax) {
        return func.max_kind;
    }
    return func.kind;
}

fn isIntrinsicMinTrack(func: TrackSizingFunction, container_inner: f32?): bool {
    const mk = trackMinKind(func);
    if (mk == .Auto || mk == .MinContent || mk == .MaxContent) {
        return true;
    }
    if (mk == .Percent && container_inner == null) {
        return true;
    }
    return false;
}

fn isContentBasedMinTrack(func: TrackSizingFunction): bool {
    const mk = trackMinKind(func);
    return mk == .MinContent || mk == .MaxContent;
}

fn isMaxContentMinTrack(func: TrackSizingFunction): bool {
    return trackMinKind(func) == .MaxContent;
}

fn isIntrinsicMaxTrack(func: TrackSizingFunction, container_inner: f32?): bool {
    const xk = trackMaxKind(func);
    if (xk == .Auto || xk == .MinContent || xk == .MaxContent) {
        return true;
    }
    if (xk == .Percent && container_inner == null) {
        return true;
    }
    return false;
}

fn isMaxContentMaxTrack(func: TrackSizingFunction, container_inner: f32?): bool {
    const xk = trackMaxKind(func);
    if (xk == .Auto || xk == .MaxContent) {
        return true;
    }
    if (xk == .Percent && container_inner == null) {
        return true;
    }
    return false;
}

fn isFitContentLikeTrack(track: GridTrack): bool {
    return track.func.kind == .MinMax
        && (track.func.min_kind == .Auto || track.func.min_kind == .MinContent)
        && track.growth_limit < INF_TRACK * 0.5;
}

fn isIntrinsicTrack(func: TrackSizingFunction): bool {
    if (func.kind == .Auto || func.kind == .MinContent || func.kind == .MaxContent) {
        return true;
    }
    if (func.kind == .MinMax) {
        if (func.min_kind == .Auto || func.min_kind == .MinContent || func.min_kind == .MaxContent) {
            return true;
        }
        if (func.max_kind == .Auto || func.max_kind == .MinContent || func.max_kind == .MaxContent) {
            return true;
        }
    }
    return false;
}

fn gridChildFirstBaseline(measured_bl: f32?, height: f32, overflow_y: Overflow): f32 {
    if (overflow_y != .Visible) {
        return height;
    }
    return measured_bl orelse height;
}

fn spanAreaBounds(tracks: []const GridTrack, start_t: usize, end_t: usize): Line<f32> {
    if (tracks.len == 0 || start_t >= tracks.len) {
        return Line<f32>{ start: 0.0, end: 0.0 };
    }
    const clamped_end = if (end_t > tracks.len) tracks.len else end_t;
    if (clamped_end <= start_t) {
        const off = tracks[start_t].offset;
        return Line<f32>{ start: off, end: off };
    }
    // Find physical min-start and max-end across non-collapsed tracks (handles both LTR and RTL column orders)
    let found = false;
    let min_start: f32 = tracks[start_t].offset;
    let max_end: f32 = tracks[start_t].offset;
    let t = start_t;
    while (t < clamped_end) {
        if (!tracks[t].is_collapsed) {
            const tr_start = tracks[t].offset;
            const tr_end = tracks[t].offset + tracks[t].base_size;
            if (!found) {
                min_start = tr_start;
                max_end = tr_end;
                found = true;
            } else {
                if (tr_start < min_start) {
                    min_start = tr_start;
                }
                if (tr_end > max_end) {
                    max_end = tr_end;
                }
            }
        }
        t += 1;
    }
    if (!found) {
        return Line<f32>{ start: tracks[start_t].offset, end: tracks[start_t].offset };
    }
    return Line<f32>{ start: min_start, end: f32Max(min_start, max_end) };
}

fn flushPlannedBaseIncreases(tracks: *[]GridTrack) {
    let t: usize = 0;
    while (t < tracks.len) {
        if (tracks[t].planned_base_increase > 0.0) {
            tracks[t].base_size += tracks[t].planned_base_increase;
            if (tracks[t].growth_limit < tracks[t].base_size) {
                tracks[t].growth_limit = tracks[t].base_size;
            }
            tracks[t].planned_base_increase = 0.0;
        }
        t += 1;
    }
}

fn flushPlannedLimitIncreases(tracks: *[]GridTrack) {
    let t: usize = 0;
    while (t < tracks.len) {
        if (tracks[t].planned_limit_increase > 0.0) {
            if (tracks[t].growth_limit >= INF_TRACK * 0.5) {
                tracks[t].growth_limit = tracks[t].base_size + tracks[t].planned_limit_increase;
            } else {
                tracks[t].growth_limit += tracks[t].planned_limit_increase;
            }
            tracks[t].planned_limit_increase = 0.0;
        }
        if (tracks[t].growth_limit < tracks[t].base_size) {
            tracks[t].growth_limit = tracks[t].base_size;
        }
        t += 1;
    }
}

fn countSpanGaps(tracks: []const GridTrack, start_t: usize, end_t: usize, gap: f32): f32 {
    let active: usize = 0;
    let t = start_t;
    while (t < end_t) {
        if (!tracks[t].is_collapsed) {
            active += 1;
        }
        t += 1;
    }
    if (active > 1) {
        const active_gaps: usize = active - 1;
        return gap * (active_gaps as f32);
    }
    return 0.0;
}

/// Filter mode for CSS Grid §11.5.1 distribute_extra_space target selection.
enum TrackDistFilter {
    IntrinsicMin,
    ContentBasedMin,
    MaxContentMin,
    MaxContentOrAutoMin,
    IntrinsicMax,
    MaxContentMax,
    FlexibleOnly,
}

fn trackMatchesFilter(track: GridTrack, filter: TrackDistFilter, container_inner: f32?): bool {
    if (track.is_collapsed) {
        return false;
    }
    switch (filter) {
        .IntrinsicMin => return isIntrinsicMinTrack(track.func, container_inner),
        .ContentBasedMin => return isContentBasedMinTrack(track.func),
        .MaxContentMin => return isMaxContentMinTrack(track.func),
        .MaxContentOrAutoMin => {
            const mk = trackMinKind(track.func);
            const xk = trackMaxKind(track.func);
            return mk == .MaxContent || (mk == .Auto && xk != .MinContent);
        }
        .IntrinsicMax => return isIntrinsicMaxTrack(track.func, container_inner),
        .MaxContentMax => return isMaxContentMaxTrack(track.func, container_inner),
        .FlexibleOnly => return track.func.isFlexible(),
    }
}

/// CSS Grid §11.5.1 distribute_item_space_to_base_size (planned batched increase):
/// distributes extra space across matching tracks in [start_t, end_t), respecting growth_limit first,
/// then spilling overflow to tracks without a finite growth_limit (or all matching tracks).
// 11.5.1. Distributing Extra Space Across Spanned Tracks
// https://www.w3.org/TR/css-grid-1/#extra-space
fn distributePlannedToBaseSize(
    tracks: *[]GridTrack,
    start_t: usize,
    end_t: usize,
    contribution: f32,
    gap: f32,
    filter: TrackDistFilter,
    container_inner: f32?,
    respect_fit_content: bool
) {
    let cur_sum: f32 = countSpanGaps(tracks, start_t, end_t, gap);
    let t = start_t;
    while (t < end_t) {
        if (!tracks[t].is_collapsed) {
            cur_sum += tracks[t].base_size;
        }
        t += 1;
    }
    let remaining = contribution - cur_sum;
    if (remaining <= 0.0001) {
        return;
    }

    // Track per-track tentative additions in local temporary deltas via frozen flag + planned_base_increase
    // First pass: grow matching tracks up to their growth_limit (or fit-content limit)
    let matched_count: usize = 0;
    t = start_t;
    while (t < end_t) {
        tracks[t].frozen = true;
        if (trackMatchesFilter(tracks[t], filter, container_inner)) {
            matched_count += 1;
            const lim = tracks[t].growth_limit;
            if (tracks[t].base_size < lim - 0.0001) {
                tracks[t].frozen = false;
            }
        }
        t += 1;
    }
    if (matched_count == 0) {
        return;
    }

    let local_add: [64]f32 = undefined;
    let zi: usize = 0;
    while (zi < 64) {
        local_add[zi] = 0.0;
        zi += 1;
    }
    const span_len = end_t - start_t;
    let iter: usize = 0;
    while (remaining > 0.0001 && iter < span_len + 2) {
        let unfrozen: usize = 0;
        t = start_t;
        while (t < end_t) {
            if (!tracks[t].frozen) {
                unfrozen += 1;
            }
            t += 1;
        }
        if (unfrozen == 0) {
            break;
        }
        const share = remaining / (unfrozen as f32);
        let hit_limit = false;
        let consumed: f32 = 0.0;
        t = start_t;
        while (t < end_t) {
            if (!tracks[t].frozen) {
                const idx = t - start_t;
                const already = if (idx < 64) local_add[idx] else 0.0;
                const room = tracks[t].growth_limit - (tracks[t].base_size + already);
                if (room <= share + 0.0001) {
                    const add = f32Max(0.0, room);
                    if (idx < 64) {
                        local_add[idx] += add;
                    }
                    tracks[t].frozen = true;
                    consumed += add;
                    hit_limit = true;
                }
            }
            t += 1;
        }
        if (hit_limit) {
            remaining -= consumed;
        } else {
            t = start_t;
            while (t < end_t) {
                if (!tracks[t].frozen) {
                    const idx = t - start_t;
                    if (idx < 64) {
                        local_add[idx] += share;
                    }
                }
                t += 1;
            }
            remaining = 0.0;
            break;
        }
        iter += 1;
    }

    // Second pass (CSS Grid §11.5.1 step 4): if space remains, distribute beyond growth_limit to growable matching tracks
    if (remaining > 0.0001 && !respect_fit_content) {
        let growable: usize = 0;
        t = start_t;
        while (t < end_t) {
            if (trackMatchesFilter(tracks[t], filter, container_inner) && isIntrinsicMaxTrack(tracks[t].func, container_inner)) {
                growable += 1;
            }
            t += 1;
        }
        if (growable > 0) {
            const extra_share = remaining / (growable as f32);
            t = start_t;
            while (t < end_t) {
                if (trackMatchesFilter(tracks[t], filter, container_inner) && isIntrinsicMaxTrack(tracks[t].func, container_inner)) {
                    const idx = t - start_t;
                    if (idx < 64) {
                        local_add[idx] += extra_share;
                    }
                }
                t += 1;
            }
        }
    }

    // Commit maximum planned increase per track for this batch
    t = start_t;
    while (t < end_t) {
        const idx = t - start_t;
        const delta = if (idx < 64) local_add[idx] else 0.0;
        if (delta > tracks[t].planned_base_increase) {
            tracks[t].planned_base_increase = delta;
        }
        t += 1;
    }
}

/// CSS Grid §11.5.1 distribute_item_space_to_growth_limit (planned batched increase)
fn distributePlannedToGrowthLimit(
    tracks: *[]GridTrack,
    start_t: usize,
    end_t: usize,
    contribution: f32,
    gap: f32,
    filter: TrackDistFilter,
    container_inner: f32?
) {
    let cur_sum: f32 = countSpanGaps(tracks, start_t, end_t, gap);
    let eligible: usize = 0;
    let t = start_t;
    while (t < end_t) {
        if (!tracks[t].is_collapsed) {
            const eff = if (tracks[t].growth_limit >= INF_TRACK * 0.5) tracks[t].base_size else tracks[t].growth_limit;
            cur_sum += eff;
            if (trackMatchesFilter(tracks[t], filter, container_inner)) {
                eligible += 1;
            }
        }
        t += 1;
    }
    const extra = contribution - cur_sum;
    if (extra <= 0.0001 || eligible == 0) {
        return;
    }
    const share = extra / (eligible as f32);
    t = start_t;
    while (t < end_t) {
        if (trackMatchesFilter(tracks[t], filter, container_inner)) {
            if (share > tracks[t].planned_limit_increase) {
                tracks[t].planned_limit_increase = share;
            }
        }
        t += 1;
    }
}

/// Batch slice returned by ItemBatcher (taffy track_sizing.rs:19-69).
struct ItemBatchSlice {
    start: usize = 0;
    end: usize = 0;
    is_flex: bool = false;
    span: u16 = 1;
}

/// Batches grid items sorted by (crosses_flexible_track, span) ascending for CSS Grid §11.5 intrinsic sizing.
// Takes an axis, and a list of grid items sorted firstly by whether they cross a flex track
// in the specified axis (items that don't cross a flex track first) and then by the number
// of tracks they cross in specified axis (ascending order).
//
// The list holds references so that the `GridItem`s themselves stay in document order and
// only the (pointer-sized) references are sorted.
struct ItemBatcher {
    is_col_axis: bool = true;
    // The starting index of the current batch
    index_offset: usize = 0;
    // The span of the items in the current batch
    current_span: u16 = 1;
    // Whether the current batch of items cross a flexible track
    current_is_flex: bool = false;

    static fn init(is_col_axis: bool): ItemBatcher {
        return ItemBatcher{
            is_col_axis: is_col_axis,
            index_offset: 0,
            current_span: 1,
            current_is_flex: false,
        };
    }

    // This is basically a manual version of Iterator::next which passes `items`
    // in as a parameter on each iteration to work around borrow checker rules
    fn next(*_, sorted_indices: []const usize, items: []const GridItem): ItemBatchSlice? {
        if (_.current_is_flex || _.index_offset >= sorted_indices.len) {
            return null;
        }

        const first = items[sorted_indices[_.index_offset]];
        const first_span: u16 = if (_.is_col_axis) (first.col_span as u16) else (first.row_span as u16);
        const first_flex = if (_.is_col_axis) first.crosses_flex_col else first.crosses_flex_row;
        _.current_span = first_span;
        _.current_is_flex = first_flex;

        let next_offset = sorted_indices.len;
        if (!_.current_is_flex) {
            let scan = _.index_offset + 1;
            while (scan < sorted_indices.len) {
                const it = items[sorted_indices[scan]];
                const it_flex = if (_.is_col_axis) it.crosses_flex_col else it.crosses_flex_row;
                const it_span: u16 = if (_.is_col_axis) (it.col_span as u16) else (it.row_span as u16);
                if (it_flex || it_span > _.current_span) {
                    next_offset = scan;
                    break;
                }
                scan += 1;
            }
        }

        const batch_start = _.index_offset;
        _.index_offset = next_offset;
        return ItemBatchSlice{
            start: batch_start,
            end: next_offset,
            is_flex: _.current_is_flex,
            span: _.current_span,
        };
    }
}

/// Precompute whether each grid item crosses any flexible or intrinsic track in either axis (track_sizing.rs:238).
// Determine (in each axis) whether the item crosses any flexible tracks
fn determineIfItemCrossesFlexibleOrIntrinsicTracks(
    items: *[]GridItem,
    item_count: usize,
    col_tracks: []const GridTrack,
    row_tracks: []const GridTrack
) {
    let k: usize = 0;
    while (k < item_count) {
        let cf_col = false;
        let ci_col = false;
        let c = items[k].col_start;
        while (c < items[k].col_end && c < col_tracks.len) {
            if (!col_tracks[c].is_collapsed) {
                if (col_tracks[c].func.isFlexible()) {
                    cf_col = true;
                }
                if (isIntrinsicTrack(col_tracks[c].func)) {
                    ci_col = true;
                }
            }
            c += 1;
        }
        items[k].crosses_flex_col = cf_col;
        items[k].crosses_intrinsic_col = ci_col;

        let cf_row = false;
        let ci_row = false;
        let r = items[k].row_start;
        while (r < items[k].row_end && r < row_tracks.len) {
            if (!row_tracks[r].is_collapsed) {
                if (row_tracks[r].func.isFlexible()) {
                    cf_row = true;
                }
                if (isIntrinsicTrack(row_tracks[r].func)) {
                    ci_row = true;
                }
            }
            r += 1;
        }
        items[k].crosses_flex_row = cf_row;
        items[k].crosses_intrinsic_row = ci_row;
        k += 1;
    }
}

/// Stable insertion sort of item indices by (crosses_flex, span) ascending (preserves document order on ties).
fn sortItemIndicesForBatching(indices: *[]usize, count: usize, items: []const GridItem, is_col_axis: bool) {
    let i: usize = 0;
    while (i < count) {
        indices[i] = i;
        i += 1;
    }
    i = 1;
    while (i < count) {
        const key_idx = indices[i];
        const key_item = items[key_idx];
        const key_flex: u8 = if (is_col_axis) (if (key_item.crosses_flex_col) 1 else 0) else (if (key_item.crosses_flex_row) 1 else 0);
        const key_span = if (is_col_axis) key_item.col_span else key_item.row_span;
        let j = i;
        while (j > 0) {
            const prev_item = items[indices[j - 1]];
            const prev_flex: u8 = if (is_col_axis) (if (prev_item.crosses_flex_col) 1 else 0) else (if (prev_item.crosses_flex_row) 1 else 0);
            const prev_span = if (is_col_axis) prev_item.col_span else prev_item.row_span;
            if (prev_flex > key_flex || (prev_flex == key_flex && prev_span > key_span)) {
                indices[j] = indices[j - 1];
                j -= 1;
            } else {
                break;
            }
        }
        indices[j] = key_idx;
        i += 1;
    }
}

/// Helper for evenly distributing space to tracks up to their fit-content-limited growth limits
/// (taffy track_sizing.rs:1444-1504).
// Helper function for distributing space to tracks evenly
// Used by both distribute_item_space_to_base_size and maximise_tracks steps
fn distributeSpaceUpToLimits(space_in: f32, tracks: *[]GridTrack): f32 {
    // Define a small constant to avoid infinite loops due to rounding errors. Rather than stopping distributing
    // extra space when it gets to exactly zero, we will stop when it falls below this amount
    const THRESHOLD: f32 = 0.01;
    const max_iterations = tracks.len + 1;
    let space_to_distribute = space_in;

    let t: usize = 0;
    while (t < tracks.len) {
        tracks[t].item_incurred_increase = 0.0;
        t += 1;
    }

    let iter: usize = 0;
    while (iter < max_iterations) {
        if (space_to_distribute <= THRESHOLD) {
            break;
        }
        let prop_sum: f32 = 0.0;
        let min_increase_limit: f32 = INF_TRACK;
        let has_eligible = false;

        t = 0;
        while (t < tracks.len) {
            if (!tracks[t].is_collapsed && !tracks[t].func.isFlexible()) {
                const lim = tracks[t].fitContentLimitedGrowthLimit();
                if (lim < INF_TRACK * 0.5) {
                    const cur = tracks[t].base_size + tracks[t].item_incurred_increase;
                    if (cur < lim) {
                        prop_sum += 1.0;
                        const room = lim - cur;
                        if (!has_eligible || room < min_increase_limit) {
                            min_increase_limit = room;
                            has_eligible = true;
                        }
                    }
                }
            }
            t += 1;
        }

        if (!has_eligible || prop_sum <= 0.0) {
            break;
        }

        const iter_inc = f32Min(min_increase_limit, space_to_distribute / prop_sum);
        if (iter_inc <= 0.0) {
            break;
        }

        t = 0;
        while (t < tracks.len) {
            if (!tracks[t].is_collapsed && !tracks[t].func.isFlexible()) {
                const lim = tracks[t].fitContentLimitedGrowthLimit();
                if (lim < INF_TRACK * 0.5) {
                    const next_sz = tracks[t].base_size + tracks[t].item_incurred_increase + iter_inc;
                    if (next_sz <= lim + THRESHOLD) {
                        tracks[t].item_incurred_increase += iter_inc;
                        space_to_distribute -= iter_inc;
                    }
                }
            }
            t += 1;
        }
        iter += 1;
    }

    return space_to_distribute;
}

/// CSS Grid §11.6 maximize_tracks (taffy track_sizing.rs:1217-1236):
/// distributes positive free space evenly to tracks with finite growth limits up to their limits.
fn maximizeTracks(tracks: *[]GridTrack, axis_avail: AvailableSpace, gap: f32) {
    if (tracks.len == 0) {
        return;
    }
    if (axis_avail.isMaxContent()) {
        let t: usize = 0;
        while (t < tracks.len) {
            if (!tracks[t].is_collapsed && !tracks[t].func.isFlexible()) {
                const lim = tracks[t].fitContentLimitedGrowthLimit();
                if (lim < INF_TRACK * 0.5 && lim > tracks[t].base_size) {
                    tracks[t].base_size = lim;
                }
            }
            t += 1;
        }
        return;
    }
    const ci = axis_avail.intoOption() orelse return;

    let used: f32 = countSpanGaps(tracks, 0, tracks.len, gap);
    let t: usize = 0;
    while (t < tracks.len) {
        if (!tracks[t].is_collapsed) {
            used += tracks[t].base_size;
        }
        t += 1;
    }
    const free = ci - used;
    if (free <= 0.0001) {
        return;
    }

    * = distributeSpaceUpToLimits(free, tracks);
    t = 0;
    while (t < tracks.len) {
        if (tracks[t].item_incurred_increase > 0.0) {
            tracks[t].base_size += tracks[t].item_incurred_increase;
            tracks[t].item_incurred_increase = 0.0;
        }
        t += 1;
    }
}

/// CSS Grid §11.8 stretch_auto_tracks (taffy track_sizing.rs:1412-1439):
/// when align-content / justify-content is Stretch, divides any remaining positive definite
/// free space equally amongst tracks with an auto max track sizing function.
fn stretchAutoTracks(
    tracks: *[]GridTrack,
    axis_min_size: f32?,
    axis_inner_size: f32?,
    gap: f32,
    content_alignment: AlignContent
) {
    if (content_alignment != .Stretch || tracks.len == 0) {
        return;
    }
    let num_auto: usize = 0;
    let used_space: f32 = countSpanGaps(tracks, 0, tracks.len, gap);
    let t: usize = 0;
    while (t < tracks.len) {
        if (!tracks[t].is_collapsed) {
            used_space += tracks[t].base_size;
            if (trackMaxKind(tracks[t].func) == .Auto) {
                num_auto += 1;
            }
        }
        t += 1;
    }
    if (num_auto == 0) {
        return;
    }

    let free_space: f32 = 0.0;
    if (ci := axis_inner_size) {
        free_space = ci - used_space;
    } else if (min_sz := axis_min_size) {
        free_space = min_sz - used_space;
    }

    if (free_space > 0.0001) {
        const extra = free_space / (num_auto as f32);
        t = 0;
        while (t < tracks.len) {
            if (!tracks[t].is_collapsed && trackMaxKind(tracks[t].func) == .Auto) {
                tracks[t].base_size += extra;
            }
            t += 1;
        }
    }
}

/// CSS Grid §11.7 find_size_of_fr: iterative solver that freezes flexible tracks whose base_size
/// exceeds their proportional fr share, redistributing remaining space to other fr tracks.
fn resolveFrTracks(tracks: *[]GridTrack, container_inner: f32?, gap: f32) {
    if (tracks.len == 0) {
        return;
    }
    const ci = container_inner orelse return;
    const total_gaps = countSpanGaps(tracks, 0, tracks.len, gap);

    let i: usize = 0;
    let flex_count: usize = 0;
    while (i < tracks.len) {
        if (!tracks[i].is_collapsed && tracks[i].func.isFlexible()) {
            tracks[i].frozen = false;
            flex_count += 1;
        } else {
            tracks[i].frozen = true;
        }
        i += 1;
    }
    if (flex_count == 0) {
        return;
    }

    let iter: usize = 0;
    while (iter < flex_count + 2) {
        let sum_fr: f32 = 0.0;
        let used_fixed: f32 = total_gaps;
        i = 0;
        while (i < tracks.len) {
            if (!tracks[i].is_collapsed) {
                if (!tracks[i].frozen) {
                    sum_fr += tracks[i].func.frValue();
                } else {
                    used_fixed += tracks[i].base_size;
                }
            }
            i += 1;
        }
        if (sum_fr <= 0.0) {
            break;
        }

        const free_space = f32Max(0.0, ci - used_fixed);
        const denom = f32Max(1.0, sum_fr);
        const fr_unit = free_space / denom;

        // Check if any unfrozen flexible track has base_size > fr_unit * frValue()
        let froze_any = false;
        i = 0;
        while (i < tracks.len) {
            if (!tracks[i].is_collapsed && !tracks[i].frozen) {
                const candidate = fr_unit * tracks[i].func.frValue();
                if (candidate < tracks[i].base_size - 0.0001) {
                    tracks[i].frozen = true;
                    froze_any = true;
                }
            }
            i += 1;
        }

        if (!froze_any) {
            i = 0;
            while (i < tracks.len) {
                if (!tracks[i].is_collapsed && !tracks[i].frozen) {
                    const candidate = fr_unit * tracks[i].func.frValue();
                    if (candidate > tracks[i].base_size) {
                        tracks[i].base_size = candidate;
                    }
                }
                i += 1;
            }
            break;
        }
        iter += 1;
    }
}

/// Mirror column track offsets across the container inner width for direction: rtl (taffy mod.rs).
fn mirrorColumnTracksRtl(tracks: *[]GridTrack, container_inner_w: f32?, total_used: f32) {
    const ref_w = container_inner_w orelse total_used;
    let i: usize = 0;
    while (i < tracks.len) {
        if (!tracks[i].is_collapsed) {
            tracks[i].offset = ref_w - (tracks[i].offset + tracks[i].base_size);
        } else {
            tracks[i].offset = ref_w - tracks[i].offset;
        }
        i += 1;
    }
}

// Align the grid tracks within the grid according to the align-content (rows) or
// justify-content (columns) property. This only does anything if the size of the
// grid is not equal to the size of the grid container in the axis being aligned.
fn computeTrackOffsetsWithAlignment(
    tracks: *[]GridTrack,
    gap: f32,
    container_inner: f32?,
    align_mode: AlignContent,
    is_rtl: bool
): f32 {
    let active_count: usize = 0;
    let sum_sizes: f32 = 0.0;
    let i: usize = 0;
    while (i < tracks.len) {
        if (!tracks[i].is_collapsed) {
            active_count += 1;
            sum_sizes += tracks[i].base_size;
        }
        i += 1;
    }
    const base_gap_n: usize = if (active_count > 1) active_count - 1 else 0;
    const base_gaps: f32 = gap * (base_gap_n as f32);
    const total_used = sum_sizes + base_gaps;

    let start_offset: f32 = 0.0;
    let extra_gap: f32 = 0.0;
    if (ci := container_inner) {
        const free = ci - total_used;
        if (free > 0.0 && active_count > 0) {
            switch (align_mode) {
                .End, .FlexEnd => start_offset = free,
                .Center => start_offset = free * 0.5,
                .SpaceBetween => {
                    if (active_count > 1) {
                        const sb_cnt: usize = active_count - 1;
                        extra_gap = free / (sb_cnt as f32);
                    }
                }
                .SpaceAround => {
                    const step = free / (active_count as f32);
                    start_offset = step * 0.5;
                    extra_gap = step;
                }
                .SpaceEvenly => {
                    const se_cnt: usize = active_count + 1;
                    const step = free / (se_cnt as f32);
                    start_offset = step;
                    extra_gap = step;
                }
                else => {}
            }
        }
    }

    let cursor: f32 = start_offset;
    let seen_active: usize = 0;
    let last_active_end: f32 = start_offset;
    i = 0;
    while (i < tracks.len) {
        if (!tracks[i].is_collapsed) {
            tracks[i].offset = cursor;
            cursor += tracks[i].base_size;
            last_active_end = cursor;
            seen_active += 1;
            if (seen_active < active_count) {
                cursor += gap + extra_gap;
            }
        } else {
            // Collapsed auto-fit track absorbs zero width and merges adjacent gaps
            tracks[i].offset = last_active_end;
        }
        i += 1;
    }

    if (is_rtl) {
        mirrorColumnTracksRtl(tracks, container_inner, total_used);
    }

    return total_used;
}

/// Resolve a grid line used as a start edge to a physical x/y position in LTR (taffy mod.rs:1015).
fn ltrLineAsStartEdge(tracks: []const GridTrack, index: usize, origin: f32): f32 {
    if (tracks.len == 0) {
        return origin;
    }
    if (index < tracks.len) {
        if (!tracks[index].is_collapsed) {
            return origin + tracks[index].offset;
        }
        // Scan forward past collapsed tracks to find the first active track start
        let scan = index + 1;
        while (scan < tracks.len) {
            if (!tracks[scan].is_collapsed) {
                return origin + tracks[scan].offset;
            }
            scan += 1;
        }
    }
    const last_idx = if (index > 0 && index <= tracks.len) (index - 1) else (tracks.len - 1);
    return origin + tracks[last_idx].offset + tracks[last_idx].base_size;
}

/// Resolve a grid line used as an end edge to a physical x/y position in LTR (taffy mod.rs:1028).
fn ltrLineAsEndEdge(tracks: []const GridTrack, index: usize, origin: f32): f32 {
    if (tracks.len == 0) {
        return origin;
    }
    if (index == 0) {
        return origin + tracks[0].offset;
    }
    const clamped = if (index <= tracks.len) (index - 1) else (tracks.len - 1);
    if (!tracks[clamped].is_collapsed) {
        return origin + tracks[clamped].offset + tracks[clamped].base_size;
    }
    // Scan backward past collapsed tracks to find the preceding active track end
    let scan = clamped;
    while (scan > 0) {
        scan -= 1;
        if (!tracks[scan].is_collapsed) {
            return origin + tracks[scan].offset + tracks[scan].base_size;
        }
    }
    return origin + tracks[0].offset;
}

/// Resolve a grid line used as an inline-start edge to a physical RIGHT x-position in RTL (taffy mod.rs:1044).
pub fn rtlLineAsStartEdge(tracks: []const GridTrack, index: usize, origin_x: f32): f32 {
    if (tracks.len == 0) {
        return origin_x;
    }
    if (index < tracks.len) {
        if (!tracks[index].is_collapsed) {
            return origin_x + tracks[index].offset + tracks[index].base_size;
        }
        let scan = index + 1;
        while (scan < tracks.len) {
            if (!tracks[scan].is_collapsed) {
                return origin_x + tracks[scan].offset + tracks[scan].base_size;
            }
            scan += 1;
        }
    }
    if (index == 0) {
        return origin_x + tracks[0].offset + tracks[0].base_size;
    }
    const prev_idx = if (index <= tracks.len) (index - 1) else (tracks.len - 1);
    return origin_x + tracks[prev_idx].offset;
}

/// Resolve a grid line used as an inline-end edge to a physical LEFT x-position in RTL (taffy mod.rs:1058).
pub fn rtlLineAsEndEdge(tracks: []const GridTrack, index: usize, origin_x: f32): f32 {
    if (tracks.len == 0) {
        return origin_x;
    }
    if (index == 0) {
        return origin_x + tracks[0].offset + tracks[0].base_size;
    }
    const prev_idx = if (index <= tracks.len) (index - 1) else (tracks.len - 1);
    if (!tracks[prev_idx].is_collapsed) {
        return origin_x + tracks[prev_idx].offset;
    }
    let scan = prev_idx;
    while (scan > 0) {
        scan -= 1;
        if (!tracks[scan].is_collapsed) {
            return origin_x + tracks[scan].offset;
        }
    }
    return origin_x + tracks[0].offset + tracks[0].base_size;
}

/// The offset applied to a grid item in a single axis by its `inset` if `position: relative`
/// (taffy alignment.rs:531-541).
// The offset applied to an item in a single axis by its `inset` if it is `position: relative`
pub fn relativeOffset(position: Position, inset: Line<f32?>, direction: Direction): f32 {
    if (position != .Relative) {
        return 0.0;
    }
    if (direction == .Rtl) {
        if (e := inset.end) {
            return 0.0 - e;
        }
        if (s := inset.start) {
            return s;
        }
        return 0.0;
    }
    if (s := inset.start) {
        return s;
    }
    if (e := inset.end) {
        return 0.0 - e;
    }
    return 0.0;
}

struct AlignedItemPosition {
    x: f32 = 0.0;
    y: f32 = 0.0;
    y_without_relative_offset: f32 = 0.0;
}

/// Align and position a grid item within its resolved grid area, applying auto margins,
/// justify-self / align-self, baseline shim, and `position: relative` inset offsets (alignment.rs).
// Align and size a grid item into it's final position
fn alignAndPositionItem(
    item: GridItem,
    area_x: f32,
    area_y: f32,
    area_w: f32,
    area_h: f32,
    child_w: f32,
    child_h: f32,
    actual_bl: f32,
    row_has_bl: bool,
    row_max_asc: f32,
    direction: Direction
): AlignedItemPosition {
    const is_rtl = direction == .Rtl;

    // Inline-axis alignment: auto margins override justify-self; RTL flips Start/End
    const free_x = area_w - child_w - item.margin.left - item.margin.right;
    let x = area_x + item.margin.left;
    if (item.margin_left_auto && item.margin_right_auto) {
        x += f32Max(0.0, free_x) * 0.5;
    } else if (item.margin_left_auto) {
        x += f32Max(0.0, free_x);
    } else if (!item.margin_right_auto) {
        switch (item.justify_self) {
            .Start, .FlexStart, .Stretch, .Baseline => {
                if (is_rtl) {
                    x += free_x;
                }
            }
            .End, .FlexEnd => {
                if (!is_rtl) {
                    x += free_x;
                }
            }
            .Center => x += free_x * 0.5,
        }
    }

    // Block-axis alignment: auto margins override align-self; Baseline uses per-row ascent shim
    const free_y = area_h - child_h - item.margin.top - item.margin.bottom;
    let y = area_y + item.margin.top;
    if (item.margin_top_auto && item.margin_bottom_auto) {
        y += f32Max(0.0, free_y) * 0.5;
    } else if (item.margin_top_auto) {
        y += f32Max(0.0, free_y);
    } else if (!item.margin_bottom_auto) {
        switch (item.align_self) {
            .End, .FlexEnd => y += free_y,
            .Center => y += free_y * 0.5,
            .Baseline => {
                if (row_has_bl) {
                    const shim = f32Max(0.0, row_max_asc - (item.margin.top + actual_bl));
                    y += shim;
                }
            }
            else => {}
        }
    }

    const y_no_rel = y;
    const inset_x = Line<f32?>{
        start: item.inset.left.resolve(area_w),
        end: item.inset.right.resolve(area_w),
    };
    const inset_y = Line<f32?>{
        start: item.inset.top.resolve(area_h),
        end: item.inset.bottom.resolve(area_h),
    };
    x += relativeOffset(item.position, inset_x, direction);
    y += relativeOffset(item.position, inset_y, .Ltr);

    return AlignedItemPosition{
        x: x,
        y: y,
        y_without_relative_offset: y_no_rel,
    };
}

fn resolveAbsoluteGridTrackLine(
    placement: GridPlacement,
    explicit_count: usize,
    names: []const NamedGridLine,
    areas: []const GridTemplateArea,
    is_col: bool,
    is_end: bool,
    tracks: []const GridTrack,
    origin: f32,
    is_rtl: bool
): f32? {
    const idx_opt = resolveExplicitLineWithNames(placement, explicit_count, names, areas, is_col, is_end);
    if (idx := idx_opt) {
        if (is_col && is_rtl) {
            if (is_end) {
                return rtlLineAsEndEdge(tracks, idx, origin);
            }
            return rtlLineAsStartEdge(tracks, idx, origin);
        }
        if (is_end) {
            return ltrLineAsEndEdge(tracks, idx, origin);
        }
        return ltrLineAsStartEdge(tracks, idx, origin);
    }
    return null;
}

fn layoutGridAbsoluteChildren(
    store: *TaffyStore,
    node_id: NodeId,
    style: Style,
    final_w: f32,
    final_h: f32,
    border: Rect<f32>,
    padding: Rect<f32>,
    scrollbar: Size<f32>,
    col_tracks: []const GridTrack,
    row_tracks: []const GridTrack,
    explicit_cols: usize,
    explicit_rows: usize,
    areas_slice: []const GridTemplateArea,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): Size<f32> {
    const child_count = store.nodes[node_id as usize].children_len;
    if (child_count == 0) {
        return Size<f32>{ width: 0.0, height: 0.0 };
    }

    const is_rtl = style.direction == .Rtl;
    const origin_x = border.left + padding.left + (if (is_rtl) scrollbar.width else 0.0);
    const origin_y = border.top + padding.top;
    const pad_left = border.left + (if (is_rtl) scrollbar.width else 0.0);
    const pad_right = f32Max(pad_left, final_w - border.right - (if (is_rtl) 0.0 else scrollbar.width));
    const pad_top = border.top;
    const pad_bottom = f32Max(pad_top, final_h - border.bottom - scrollbar.height);

    let max_ov_w: f32 = 0.0;
    let max_ov_h: f32 = 0.0;

    let ci: usize = 0;
    while (ci < child_count) {
        const cid = store.nodes[node_id as usize].children[ci];
        const cstyle = store.getStyle(cid);
        if (cstyle.display == .None || cstyle.position != .Absolute) {
            ci += 1;
            continue;
        }

        // Resolve explicit grid-area bounds for this absolute item (CSS Grid §9 & mod.rs:1068-1097)
        const area_opt = findNamedArea(areas_slice, cstyle.grid_area);
        let col_start_pos = resolveAbsoluteGridTrackLine(
            cstyle.grid_column.start,
            explicit_cols,
            style.grid_template_column_names,
            areas_slice,
            true,
            false,
            col_tracks,
            origin_x,
            is_rtl
        );
        let col_end_pos = resolveAbsoluteGridTrackLine(
            cstyle.grid_column.end,
            explicit_cols,
            style.grid_template_column_names,
            areas_slice,
            true,
            true,
            col_tracks,
            origin_x,
            is_rtl
        );
        let left_bound: f32? = if (is_rtl) col_end_pos else col_start_pos;
        let right_bound: f32? = if (is_rtl) col_start_pos else col_end_pos;
        if (left_bound == null && right_bound == null) {
            if (area := area_opt) {
                const c0 = (area.column_start - 1) as usize;
                const c1 = (area.column_end - 1) as usize;
                const b = spanAreaBounds(col_tracks, c0, if (c1 > c0) c1 else c0 + 1);
                left_bound = origin_x + b.start;
                right_bound = origin_x + b.end;
            }
        }
        let top_bound = resolveAbsoluteGridTrackLine(
            cstyle.grid_row.start,
            explicit_rows,
            style.grid_template_row_names,
            areas_slice,
            false,
            false,
            row_tracks,
            origin_y,
            false
        );
        let bottom_bound = resolveAbsoluteGridTrackLine(
            cstyle.grid_row.end,
            explicit_rows,
            style.grid_template_row_names,
            areas_slice,
            false,
            true,
            row_tracks,
            origin_y,
            false
        );
        if (top_bound == null && bottom_bound == null) {
            if (area := area_opt) {
                const r0 = (area.row_start - 1) as usize;
                const r1 = (area.row_end - 1) as usize;
                const b = spanAreaBounds(row_tracks, r0, if (r1 > r0) r1 else r0 + 1);
                top_bound = origin_y + b.start;
                bottom_bound = origin_y + b.end;
            }
        }

        const cb_left = left_bound orelse pad_left;
        const cb_right = f32Max(cb_left, right_bound orelse pad_right);
        const cb_top = top_bound orelse pad_top;
        const cb_bottom = f32Max(cb_top, bottom_bound orelse pad_bottom);

        const sp_x = AxisStaticPosition.fromAlignment(
            cstyle.justify_self,
            style.justify_items,
            Line<f32>{ start: cb_left, end: cb_right },
            is_rtl
        );
        const sp_y = AxisStaticPosition.fromAlignment(
            cstyle.align_self,
            style.align_items,
            Line<f32>{ start: cb_top, end: cb_bottom },
            false
        );

        const candidate = OofCandidate{
            node: cid,
            order: ci as u32,
            position: cstyle.position,
            static_position: Point<AxisStaticPosition>{ x: sp_x, y: sp_y },
        };
        const res = computeAbsoluteChild(
            store,
            candidate,
            Size<f32>{ width: cb_right - cb_left, height: cb_bottom - cb_top },
            Point<f32>{ x: cb_left, y: cb_top },
            style.direction,
            style.overflow,
            compute_child
        );

        const child_ov_w = if (res.overflow.x == .Visible)
            f32Max(res.layout.size.width, res.layout.content_size.width)
        else
            res.layout.size.width;
        const child_ov_h = if (res.overflow.y == .Visible)
            f32Max(res.layout.size.height, res.layout.content_size.height)
        else
            res.layout.size.height;
        const right_edge = res.layout.location.x + child_ov_w;
        const bottom_edge = res.layout.location.y + child_ov_h;
        if (right_edge > max_ov_w) {
            max_ov_w = right_edge;
        }
        if (bottom_edge > max_ov_h) {
            max_ov_h = bottom_edge;
        }
        ci += 1;
    }

    return Size<f32>{ width: max_ov_w, height: max_ov_h };
}

fn justifyToAlignContent(jc: JustifyContent?): AlignContent {
    if (v := jc) {
        switch (v) {
            .Start => return .Start,
            .End => return .End,
            .FlexStart => return .FlexStart,
            .FlexEnd => return .FlexEnd,
            .Center => return .Center,
            .Stretch => return .Stretch,
            .SpaceBetween => return .SpaceBetween,
            .SpaceEvenly => return .SpaceEvenly,
            .SpaceAround => return .SpaceAround,
        }
    }
    return .Start;
}

// Grid layout algorithm
// This consists of a few phases:
//   - Resolving the explicit grid
//   - Placing items (which also resolves the implicit grid)
//   - Track (row/column) sizing
//   - Alignment & Final item placement
pub fn computeGridLayout(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    const style = store.getStyle(node_id);
    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    const margin = resolveRectLpa(style.margin, input.parent_width);
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);
    const scrollbar = resolveScrollbarGutter(style);
    const inset_w = pb_w + scrollbar.width;
    const inset_h = pb_h + scrollbar.height;

    let exp_s = Size<f32?>{ width: null, height: null };
    let min_s = Size<f32?>{ width: null, height: null };
    let max_s = Size<f32?>{ width: null, height: null };
    let aspect_ratio: f32? = null;
    if (input.sizing_mode == .InherentSize) {
        aspect_ratio = style.aspect_ratio;
        exp_s = resolveNodeExplicitSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        min_s = resolveNodeMinSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        max_s = resolveNodeMaxSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
    }

    let known_w: f32? = input.known_width orelse exp_s.width;
    let known_h: f32? = input.known_height orelse exp_s.height;
    const ar_known = applyAspectRatioToSize(
        Size<f32?>{ width: known_w, height: known_h },
        aspect_ratio,
        pb_w,
        pb_h,
        style.box_sizing
    );
    known_w = ar_known.width;
    known_h = ar_known.height;

    if (kw := known_w) {
        known_w = f32Max(inset_w, f32Clamp(kw, min_s.width, max_s.width));
    }
    if (kh := known_h) {
        known_h = f32Max(inset_h, f32Clamp(kh, min_s.height, max_s.height));
    }

    let inner_w: f32? = null;
    if (kw := known_w) {
        inner_w = f32Max(0.0, kw - inset_w);
    }
    let inner_h: f32? = null;
    if (kh := known_h) {
        inner_h = f32Max(0.0, kh - inset_h);
    }

    // Available inner size and AutoRepeatStrategy for repeat(auto-fill/auto-fit) resolution (explicit_grid.rs)
    const auto_rep_w = resolveAutoRepeatConstraint(
        inner_w,
        min_s.width,
        max_s.width,
        input.avail_width.intoOption(),
        inset_w
    );
    const auto_rep_h = resolveAutoRepeatConstraint(
        inner_h,
        min_s.height,
        max_s.height,
        input.avail_height.intoOption(),
        inset_h
    );

    const col_gap = style.gap.width.resolveOrZero(inner_w);
    const row_gap = style.gap.height.resolveOrZero(inner_h);

    // 0. Expand explicit column & row templates (including repeat(N), repeat(auto-fill), repeat(auto-fit))
    // Compute the number of rows and columns in the explicit grid
    const exp_col_tracks = expandTemplateTracks(
        store.allocator,
        style.grid_template_columns,
        inner_w,
        auto_rep_w.size,
        col_gap,
        auto_rep_w.strategy
    );
    defer {
        if (exp_col_tracks.tracks.len > 0) {
            store.allocator.free(exp_col_tracks.tracks);
        }
    }
    const exp_row_tracks = expandTemplateTracks(
        store.allocator,
        style.grid_template_rows,
        inner_h,
        auto_rep_h.size,
        row_gap,
        auto_rep_h.strategy
    );
    defer {
        if (exp_row_tracks.tracks.len > 0) {
            store.allocator.free(exp_row_tracks.tracks);
        }
    }

    // 0b. Parse grid-template-areas into named area rects (and implicit <name>-start/<name>-end lines)
    const parsed_areas = parseGridTemplateAreasDetailed(store.allocator, style.grid_template_areas);
    defer {
        if (parsed_areas.areas.len > 0) {
            store.allocator.free(parsed_areas.areas);
        }
    }
    const areas_slice: []const GridTemplateArea = if (parsed_areas.len > 0) parsed_areas.areas[0..parsed_areas.len] else [];

    const explicit_cols = if (exp_col_tracks.len >= parsed_areas.col_count) exp_col_tracks.len else parsed_areas.col_count;
    const explicit_rows = if (exp_row_tracks.len >= parsed_areas.row_count) exp_row_tracks.len else parsed_areas.row_count;

    const child_count = store.nodes[node_id as usize].children_len;

    // 1. Collect in-flow grid items and parse explicit placements (areas, named lines, positive & negative lines)
    let items = store.allocator.alloc(GridItem, if (child_count > 0) child_count else 1) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(items);
    let oz_placements = store.allocator.alloc(ItemOzPlacement, if (child_count > 0) child_count else 1) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(oz_placements);
    let item_count: usize = 0;

    let num_cols: usize = if (explicit_cols > 0) explicit_cols else 1;
    let num_rows: usize = if (explicit_rows > 0) explicit_rows else 1;

    let ci: usize = 0;
    while (ci < child_count) {
        const cid = store.nodes[node_id as usize].children[ci];
        const cstyle = store.getStyle(cid);
        if (cstyle.display == .None) {
            if (input.run_mode == .PerformLayout) {
                markHiddenSubtree(store, cid);
            }
            ci += 1;
            continue;
        }
        if (cstyle.position == .Absolute) {
            ci += 1;
            continue;
        }

        const cpad = resolveRectLp(cstyle.padding, inner_w);
        const cborder = resolveRectLp(cstyle.border, inner_w);
        const cmargin = resolveRectLpa(cstyle.margin, inner_w);
        const cpb_w = rectHorizontalSum(cpad) + rectHorizontalSum(cborder);
        const cpb_h = rectVerticalSum(cpad) + rectVerticalSum(cborder);

        let item = GridItem{};
        item.node = cid;
        item.position = cstyle.position;
        item.inset = cstyle.inset;
        item.margin = cmargin;
        item.margin_left_auto = cstyle.margin.left.isAuto();
        item.margin_right_auto = cstyle.margin.right.isAuto();
        item.margin_top_auto = cstyle.margin.top.isAuto();
        item.margin_bottom_auto = cstyle.margin.bottom.isAuto();
        item.overflow_x = cstyle.overflow.x;
        item.overflow_y = cstyle.overflow.y;
        item.pb_w = cpb_w;
        item.pb_h = cpb_h;
        const cexp = resolveNodeExplicitSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmin = resolveNodeMinSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmax = resolveNodeMaxSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        item.exp_w = cexp.width;
        item.exp_h = cexp.height;
        item.min_w = cmin.width;
        item.max_w = cmax.width;
        item.min_h = cmin.height;
        item.max_h = cmax.height;
        item.justify_self = resolveAlignSelf(cstyle.justify_self, style.justify_items, .Stretch);
        item.align_self = resolveAlignSelf(cstyle.align_self, style.align_items, .Stretch);

        // Check named grid_area shortcut first
        const area_opt = findNamedArea(areas_slice, cstyle.grid_area);

        // Resolve column placement (explicit line / named line / area fallback)
        const cs_opt = resolveExplicitLineWithNames(
            cstyle.grid_column.start,
            explicit_cols,
            style.grid_template_column_names,
            areas_slice,
            true,
            false
        );
        const ce_opt = resolveExplicitLineWithNames(
            cstyle.grid_column.end,
            explicit_cols,
            style.grid_template_column_names,
            areas_slice,
            true,
            true
        );
        item.col_span = resolvePlacementSpan(cstyle.grid_column);
        if (cs := cs_opt) {
            item.col_start = cs;
            if (ce := ce_opt) {
                if (ce > cs) {
                    item.col_end = ce;
                } else if (ce < cs) {
                    // Swap inverted line bounds per CSS Grid spec
                    item.col_start = ce;
                    item.col_end = cs;
                } else {
                    item.col_end = cs + 1;
                }
            } else if (cstyle.grid_column.end.isNamedSpan()) {
                item.col_end = resolveNamedSpanForward(
                    cs,
                    cstyle.grid_column.end,
                    style.grid_template_column_names,
                    areas_slice,
                    true
                );
            } else {
                item.col_end = cs + item.col_span;
            }
            item.col_span = item.col_end - item.col_start;
            item.has_col = true;
            if (item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (ce := ce_opt) {
            const span = item.col_span;
            item.col_start = if (ce >= span) (ce - span) else 0;
            item.col_end = item.col_start + span;
            item.has_col = true;
            if (item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (area := area_opt) {
            item.col_start = (area.column_start - 1) as usize;
            item.col_end = (area.column_end - 1) as usize;
            if (item.col_end <= item.col_start) {
                item.col_end = item.col_start + 1;
            }
            item.col_span = item.col_end - item.col_start;
            item.has_col = true;
            if (item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (item.col_span > num_cols) {
            num_cols = item.col_span;
        }

        // Resolve row placement (explicit line / named line / area fallback)
        const rs_opt = resolveExplicitLineWithNames(
            cstyle.grid_row.start,
            explicit_rows,
            style.grid_template_row_names,
            areas_slice,
            false,
            false
        );
        const re_opt = resolveExplicitLineWithNames(
            cstyle.grid_row.end,
            explicit_rows,
            style.grid_template_row_names,
            areas_slice,
            false,
            true
        );
        item.row_span = resolvePlacementSpan(cstyle.grid_row);
        if (rs := rs_opt) {
            item.row_start = rs;
            if (re := re_opt) {
                if (re > rs) {
                    item.row_end = re;
                } else if (re < rs) {
                    item.row_start = re;
                    item.row_end = rs;
                } else {
                    item.row_end = rs + 1;
                }
            } else if (cstyle.grid_row.end.isNamedSpan()) {
                item.row_end = resolveNamedSpanForward(
                    rs,
                    cstyle.grid_row.end,
                    style.grid_template_row_names,
                    areas_slice,
                    false
                );
            } else {
                item.row_end = rs + item.row_span;
            }
            item.row_span = item.row_end - item.row_start;
            item.has_row = true;
            if (item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (re := re_opt) {
            const span = item.row_span;
            item.row_start = if (re >= span) (re - span) else 0;
            item.row_end = item.row_start + span;
            item.has_row = true;
            if (item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (area := area_opt) {
            item.row_start = (area.row_start - 1) as usize;
            item.row_end = (area.row_end - 1) as usize;
            if (item.row_end <= item.row_start) {
                item.row_end = item.row_start + 1;
            }
            item.row_span = item.row_end - item.row_start;
            item.has_row = true;
            if (item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (item.row_span > num_rows) {
            num_rows = item.row_span;
        }

        oz_placements[item_count] = ItemOzPlacement{
            horizontal: Line<OriginZeroPlacement>{
                start: placementToOriginZero(cstyle.grid_column.start, explicit_cols, style.grid_template_column_names, areas_slice, true, false),
                end: placementToOriginZero(cstyle.grid_column.end, explicit_cols, style.grid_template_column_names, areas_slice, true, true),
            },
            vertical: Line<OriginZeroPlacement>{
                start: placementToOriginZero(cstyle.grid_row.start, explicit_rows, style.grid_template_row_names, areas_slice, false, false),
                end: placementToOriginZero(cstyle.grid_row.end, explicit_rows, style.grid_template_row_names, areas_slice, false, true),
            },
        };
        items[item_count] = item;
        item_count += 1;
        ci += 1;
    }

    // Estimate implicit & explicit track counts via computeGridSizeEstimate (implicit_grid.rs)
    const size_estimate = computeGridSizeEstimate(
        explicit_cols as u16,
        explicit_rows as u16,
        oz_placements[0..item_count]
    );
    const est_cols = size_estimate.columns.totalTracks();
    const est_rows = size_estimate.rows.totalTracks();
    if (est_cols > num_cols) {
        num_cols = est_cols;
    }
    if (est_rows > num_rows) {
        num_rows = est_rows;
    }

    // Estimate upper bound for implicit rows/cols during auto-placement
    const is_col_flow = style.grid_auto_flow.isColumn();
    const is_dense = style.grid_auto_flow.isDense();
    let max_cols = num_cols;
    let max_rows = num_rows;
    {
        let sum_cspan: usize = 0;
        let sum_rspan: usize = 0;
        let k: usize = 0;
        while (k < item_count) {
            sum_cspan += items[k].col_span;
            sum_rspan += items[k].row_span;
            k += 1;
        }
        if (is_col_flow) {
            max_cols = num_cols + sum_cspan;
        } else {
            max_rows = num_rows + sum_rspan;
        }
    }

    // 2. Occupancy-based Grid Placement (Pass 2a: definite both, Pass 2b: definite one, Pass 2c: sparse/dense auto)
    // 8.5. Grid Item Placement Algorithm
    // Place items into the grid, generating new rows/column into the implicit grid as required
    //
    // `items` and `placements` are parallel slices in document order: `placements[i]` holds the `grid-row`/`grid-column`
    // styles of `items[i]`, with named lines already resolved. The placement passes run over these (small) values rather
    // than re-reading the children's styles.
    //
    // [Specification](https://www.w3.org/TR/css-grid-2/#auto-placement-algo)
    let occ = store.allocator.alloc(bool, max_cols * max_rows) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(occ);
    let oi: usize = 0;
    while (oi < occ.len) {
        occ[oi] = false;
        oi += 1;
    }

    // Pass 2a: Definite both axes
    let k: usize = 0;
    while (k < item_count) {
        if (items[k].has_col && items[k].has_row) {
            markRegion(occ, max_cols, items[k].col_start, items[k].row_start, items[k].col_span, items[k].row_span);
        }
        k += 1;
    }

    // Pass 2b: Definite one axis (locked on primary axis, search secondary axis)
    k = 0;
    while (k < item_count) {
        if (items[k].has_row && !items[k].has_col) {
            let c: usize = 0;
            while (c + items[k].col_span <= max_cols) {
                if (isRegionFree(occ, max_cols, max_rows, c, items[k].row_start, items[k].col_span, items[k].row_span)) {
                    items[k].col_start = c;
                    items[k].col_end = c + items[k].col_span;
                    items[k].has_col = true;
                    markRegion(occ, max_cols, items[k].col_start, items[k].row_start, items[k].col_span, items[k].row_span);
                    if (items[k].col_end > num_cols) {
                        num_cols = items[k].col_end;
                    }
                    break;
                }
                c += 1;
            }
        } else if (items[k].has_col && !items[k].has_row) {
            let r: usize = 0;
            while (r + items[k].row_span <= max_rows) {
                if (isRegionFree(occ, max_cols, max_rows, items[k].col_start, r, items[k].col_span, items[k].row_span)) {
                    items[k].row_start = r;
                    items[k].row_end = r + items[k].row_span;
                    items[k].has_row = true;
                    markRegion(occ, max_cols, items[k].col_start, items[k].row_start, items[k].col_span, items[k].row_span);
                    if (items[k].row_end > num_rows) {
                        num_rows = items[k].row_end;
                    }
                    break;
                }
                r += 1;
            }
        }
        k += 1;
    }

    // Pass 2c: Auto-placed items (sparse cursor vs dense hole-filling)
    let cur_c: usize = 0;
    let cur_r: usize = 0;
    k = 0;
    while (k < item_count) {
        if (!items[k].has_col && !items[k].has_row) {
            if (is_dense) {
                cur_c = 0;
                cur_r = 0;
            }
            let placed = false;
            if (!is_col_flow) {
                let r = cur_r;
                while (r + items[k].row_span <= max_rows && !placed) {
                    let c: usize = if (r == cur_r) cur_c else 0;
                    while (c + items[k].col_span <= num_cols) {
                        if (isRegionFree(occ, max_cols, max_rows, c, r, items[k].col_span, items[k].row_span)) {
                            items[k].col_start = c;
                            items[k].col_end = c + items[k].col_span;
                            items[k].row_start = r;
                            items[k].row_end = r + items[k].row_span;
                            items[k].has_col = true;
                            items[k].has_row = true;
                            markRegion(occ, max_cols, c, r, items[k].col_span, items[k].row_span);
                            if (items[k].row_end > num_rows) {
                                num_rows = items[k].row_end;
                            }
                            cur_r = r;
                            cur_c = items[k].col_end;
                            if (cur_c >= num_cols) {
                                cur_c = 0;
                                cur_r += 1;
                            }
                            placed = true;
                            break;
                        }
                        c += 1;
                    }
                    r += 1;
                }
            } else {
                let c = cur_c;
                while (c + items[k].col_span <= max_cols && !placed) {
                    let r: usize = if (c == cur_c) cur_r else 0;
                    while (r + items[k].row_span <= num_rows) {
                        if (isRegionFree(occ, max_cols, max_rows, c, r, items[k].col_span, items[k].row_span)) {
                            items[k].col_start = c;
                            items[k].col_end = c + items[k].col_span;
                            items[k].row_start = r;
                            items[k].row_end = r + items[k].row_span;
                            items[k].has_col = true;
                            items[k].has_row = true;
                            markRegion(occ, max_cols, c, r, items[k].col_span, items[k].row_span);
                            if (items[k].col_end > num_cols) {
                                num_cols = items[k].col_end;
                            }
                            cur_c = c;
                            cur_r = items[k].row_end;
                            if (cur_r >= num_rows) {
                                cur_r = 0;
                                cur_c += 1;
                            }
                            placed = true;
                            break;
                        }
                        r += 1;
                    }
                    c += 1;
                }
            }
        }
        k += 1;
    }

    // 3. Build final column and row track lists (explicit expanded + implicit auto tracks)
    // 11.4 Initialise Track sizes
    // Initialize each track’s base size and growth limit.
    let col_tracks = store.allocator.alloc(GridTrack, num_cols) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(col_tracks);
    let row_tracks = store.allocator.alloc(GridTrack, num_rows) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(row_tracks);

    let ci_t: usize = 0;
    while (ci_t < num_cols) {
        if (ci_t < explicit_cols) {
            col_tracks[ci_t] = exp_col_tracks.tracks[ci_t];
        } else {
            col_tracks[ci_t] = initGridTrack(style.grid_auto_columns, inner_w, false);
        }
        ci_t += 1;
    }

    let ri_t: usize = 0;
    while (ri_t < num_rows) {
        if (ri_t < explicit_rows) {
            row_tracks[ri_t] = exp_row_tracks.tracks[ri_t];
        } else {
            row_tracks[ri_t] = initGridTrack(style.grid_auto_rows, inner_h, false);
        }
        ri_t += 1;
    }

    // Collapse empty repeat(auto-fit) tracks (tracks with no items placed in them)
    {
        let col_used = store.allocator.alloc(bool, num_cols) catch return LayoutOutput.fromSize(inset_w, inset_h);
        defer store.allocator.free(col_used);
        let row_used = store.allocator.alloc(bool, num_rows) catch return LayoutOutput.fromSize(inset_w, inset_h);
        defer store.allocator.free(row_used);
        let t: usize = 0;
        while (t < num_cols) {
            col_used[t] = false;
            t += 1;
        }
        t = 0;
        while (t < num_rows) {
            row_used[t] = false;
            t += 1;
        }
        k = 0;
        while (k < item_count) {
            let c = items[k].col_start;
            while (c < items[k].col_end && c < num_cols) {
                col_used[c] = true;
                c += 1;
            }
            let r = items[k].row_start;
            while (r < items[k].row_end && r < num_rows) {
                row_used[r] = true;
                r += 1;
            }
            k += 1;
        }
        t = 0;
        while (t < num_cols) {
            if (col_tracks[t].is_auto_fit && !col_used[t]) {
                col_tracks[t].is_collapsed = true;
                col_tracks[t].base_size = 0.0;
                col_tracks[t].growth_limit = 0.0;
            }
            t += 1;
        }
        t = 0;
        while (t < num_rows) {
            if (row_tracks[t].is_auto_fit && !row_used[t]) {
                row_tracks[t].is_collapsed = true;
                row_tracks[t].base_size = 0.0;
                row_tracks[t].growth_limit = 0.0;
            }
            t += 1;
        }
    }

    // 4. Size intrinsic column tracks via ItemBatcher (CSS Grid §11.5: ascending non-flex batches, then flex batch)
    // 11.5 Resolve Intrinsic Track Sizes
    determineIfItemCrossesFlexibleOrIntrinsicTracks(items, item_count, col_tracks, row_tracks);
    let sorted_indices = store.allocator.alloc(usize, if (item_count > 0) item_count else 1) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(sorted_indices);
    sortItemIndicesForBatching(sorted_indices, item_count, items, true);

    let col_batcher = ItemBatcher.init(true);
    while (batch := col_batcher.next(sorted_indices[0..item_count], items)) {
        if (!batch.is_flex) {
            let bi = batch.start;
            while (bi < batch.end) {
                const idx = sorted_indices[bi];
                if (items[idx].crosses_intrinsic_col) {
                    const c0 = items[idx].col_start;
                    const c1 = items[idx].col_end;
                    const m_h = items[idx].margin.left + items[idx].margin.right;
                    let min_c_w: f32 = 0.0;
                    let max_c_w: f32 = 0.0;
                    if (ew := items[idx].exp_w) {
                        const cw = f32Max(items[idx].pb_w, f32Clamp(ew, items[idx].min_w, items[idx].max_w)) + m_h;
                        min_c_w = cw;
                        max_c_w = cw;
                    } else {
                        const min_in = LayoutInput{
                            run_mode: .ComputeSize,
                            known_width: null,
                            known_height: items[idx].exp_h,
                            parent_width: inner_w,
                            parent_height: inner_h,
                            avail_width: AvailableSpace.minContent(),
                            avail_height: AvailableSpace.maxContent(),
                        };
                        const min_out = compute_child(store, items[idx].node, min_in);
                        min_c_w = f32Max(items[idx].pb_w, f32Clamp(min_out.size.width, items[idx].min_w, items[idx].max_w)) + m_h;

                        const max_in = LayoutInput{
                            run_mode: .ComputeSize,
                            known_width: null,
                            known_height: items[idx].exp_h,
                            parent_width: inner_w,
                            parent_height: inner_h,
                            avail_width: AvailableSpace.maxContent(),
                            avail_height: AvailableSpace.maxContent(),
                        };
                        const max_out = compute_child(store, items[idx].node, max_in);
                        max_c_w = f32Max(min_c_w, f32Max(items[idx].pb_w, f32Clamp(max_out.size.width, items[idx].min_w, items[idx].max_w)) + m_h);
                    }

                    const is_scroll_x = items[idx].overflow_x.isScrollContainer();
                    const auto_min_w: f32 = if (mw := items[idx].min_w)
                        (f32Max(items[idx].pb_w, mw) + m_h)
                    else if (is_scroll_x)
                        (items[idx].pb_w + m_h)
                    else
                        min_c_w;

                    if (batch.span == 1) {
                        const tr = col_tracks[c0];
                        if (!tr.is_collapsed) {
                            const mk = trackMinKind(tr.func);
                            if (mk == .MinContent) {
                                const d = min_c_w - tr.base_size;
                                if (d > col_tracks[c0].planned_base_increase) {
                                    col_tracks[c0].planned_base_increase = d;
                                }
                            } else if (mk == .MaxContent) {
                                const d = max_c_w - tr.base_size;
                                if (d > col_tracks[c0].planned_base_increase) {
                                    col_tracks[c0].planned_base_increase = d;
                                }
                            } else if (isIntrinsicMinTrack(tr.func, inner_w)) {
                                const target_b = if (input.avail_width.isMaxContent() && !is_scroll_x) max_c_w else auto_min_w;
                                const d = target_b - tr.base_size;
                                if (d > col_tracks[c0].planned_base_increase) {
                                    col_tracks[c0].planned_base_increase = d;
                                }
                            }
                            const eff_lim = if (tr.growth_limit >= INF_TRACK * 0.5) tr.base_size else tr.growth_limit;
                            if (isFitContentLikeTrack(tr)) {
                                const fc_target = f32Min(max_c_w, tr.growth_limit);
                                const d = f32Max(if (!is_scroll_x) min_c_w else 0.0, fc_target) - tr.base_size;
                                if (d > col_tracks[c0].planned_base_increase) {
                                    col_tracks[c0].planned_base_increase = d;
                                }
                            } else if (isMaxContentMaxTrack(tr.func, inner_w)) {
                                const dl = max_c_w - eff_lim;
                                if (dl > col_tracks[c0].planned_limit_increase) {
                                    col_tracks[c0].planned_limit_increase = dl;
                                }
                            } else if (isIntrinsicMaxTrack(tr.func, inner_w)) {
                                const dl = min_c_w - eff_lim;
                                if (dl > col_tracks[c0].planned_limit_increase) {
                                    col_tracks[c0].planned_limit_increase = dl;
                                }
                            }
                        }
                    } else {
                        // Multi-track span > 1 batched distribution (CSS Grid §11.5)
                        distributePlannedToBaseSize(col_tracks, c0, c1, auto_min_w, col_gap, .IntrinsicMin, inner_w, is_scroll_x);
                        distributePlannedToBaseSize(col_tracks, c0, c1, min_c_w, col_gap, .ContentBasedMin, inner_w, is_scroll_x);
                        if (input.avail_width.isMaxContent()) {
                            distributePlannedToBaseSize(col_tracks, c0, c1, max_c_w, col_gap, .MaxContentOrAutoMin, inner_w, is_scroll_x);
                        } else {
                            distributePlannedToBaseSize(col_tracks, c0, c1, max_c_w, col_gap, .MaxContentMin, inner_w, is_scroll_x);
                        }
                        distributePlannedToGrowthLimit(col_tracks, c0, c1, min_c_w, col_gap, .IntrinsicMax, inner_w);
                        distributePlannedToGrowthLimit(col_tracks, c0, c1, max_c_w, col_gap, .MaxContentMax, inner_w);
                    }
                }
                bi += 1;
            }
            flushPlannedLimitIncreases(col_tracks);
            flushPlannedBaseIncreases(col_tracks);
        } else {
            // 4b. Flex-spanning column items (all spans processed together per CSS Grid §11.5 step 4)
            let bi = batch.start;
            while (bi < batch.end) {
                const idx = sorted_indices[bi];
                const c0 = items[idx].col_start;
                const c1 = items[idx].col_end;
                let sum_fr: f32 = 0.0;
                let inflexible_sum: f32 = countSpanGaps(col_tracks, c0, c1, col_gap);
                let t = c0;
                while (t < c1) {
                    if (!col_tracks[t].is_collapsed) {
                        if (col_tracks[t].func.isFlexible()) {
                            sum_fr += col_tracks[t].func.frValue();
                        } else {
                            inflexible_sum += col_tracks[t].base_size;
                        }
                    }
                    t += 1;
                }
                const m_h = items[idx].margin.left + items[idx].margin.right;
                let min_c_w: f32 = 0.0;
                if (ew := items[idx].exp_w) {
                    min_c_w = f32Max(items[idx].pb_w, f32Clamp(ew, items[idx].min_w, items[idx].max_w)) + m_h;
                } else {
                    const min_in = LayoutInput{
                        run_mode: .ComputeSize,
                        known_width: null,
                        known_height: items[idx].exp_h,
                        parent_width: inner_w,
                        parent_height: inner_h,
                        avail_width: AvailableSpace.minContent(),
                        avail_height: AvailableSpace.maxContent(),
                    };
                    const min_out = compute_child(store, items[idx].node, min_in);
                    min_c_w = f32Max(items[idx].pb_w, f32Clamp(min_out.size.width, items[idx].min_w, items[idx].max_w)) + m_h;
                }
                const is_scroll_x = items[idx].overflow_x.isScrollContainer();
                const min_floor = if (mw := items[idx].min_w)
                    (f32Max(items[idx].pb_w, mw) + m_h)
                else if (is_scroll_x)
                    (items[idx].pb_w + m_h)
                else
                    min_c_w;
                const scale = f32Min(sum_fr, 1.0);
                const scaled_contrib = f32Max(min_floor, inflexible_sum + f32Max(0.0, min_c_w - inflexible_sum) * scale);
                distributePlannedToBaseSize(col_tracks, c0, c1, scaled_contrib, col_gap, .FlexibleOnly, inner_w, is_scroll_x);
                bi += 1;
            }
            flushPlannedBaseIncreases(col_tracks);
        }
    }

    // §11.6 Maximize tracks, §11.7 Expand flexible (fr) tracks, §11.8 Stretch auto tracks, & aligned offsets (with RTL mirroring)
    // 11.7. Expand Flexible Tracks
    // This step sizes flexible tracks using the largest value it can assign to an fr without exceeding the available space.
    const is_rtl = style.direction == .Rtl;
    const col_avail_for_sizing = if (iw := inner_w) AvailableSpace.definite(iw) else input.avail_width;
    const col_min_inner: f32? = if (mnw := min_s.width) f32Max(0.0, mnw - inset_w) else null;
    const col_content_align = justifyToAlignContent(style.justify_content);
    maximizeTracks(col_tracks, col_avail_for_sizing, col_gap);
    resolveFrTracks(col_tracks, inner_w, col_gap);
    stretchAutoTracks(col_tracks, col_min_inner, inner_w, col_gap, col_content_align);
    const total_cols_w = computeTrackOffsetsWithAlignment(col_tracks, col_gap, inner_w, col_content_align, is_rtl);

    // 5. Compute per-row baseline groups (same-track & cross-track baseline items share their start row's baseline)
    let row_max_ascent = store.allocator.alloc(f32, num_rows) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(row_max_ascent);
    let row_has_baseline = store.allocator.alloc(bool, num_rows) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(row_has_baseline);
    {
        let ri: usize = 0;
        while (ri < num_rows) {
            row_max_ascent[ri] = 0.0;
            row_has_baseline[ri] = false;
            ri += 1;
        }
    }

    k = 0;
    while (k < item_count) {
        if (items[k].align_self == .Baseline && !items[k].margin_top_auto && !items[k].margin_bottom_auto) {
            const c0 = items[k].col_start;
            const c1 = items[k].col_end;
            const col_b = spanAreaBounds(col_tracks, c0, c1);
            const area_w = col_b.end - col_b.start;
            let known_child_w: f32? = items[k].exp_w;
            if (known_child_w == null && items[k].justify_self == .Stretch && !items[k].margin_left_auto && !items[k].margin_right_auto) {
                const stretched_w = f32Max(items[k].pb_w, area_w - items[k].margin.left - items[k].margin.right);
                known_child_w = f32Max(items[k].pb_w, f32Clamp(stretched_w, items[k].min_w, items[k].max_w));
            } else if (cw := known_child_w) {
                known_child_w = f32Max(items[k].pb_w, f32Clamp(cw, items[k].min_w, items[k].max_w));
            }
            let known_child_h: f32? = items[k].exp_h;
            if (ch := known_child_h) {
                known_child_h = f32Max(items[k].pb_h, f32Clamp(ch, items[k].min_h, items[k].max_h));
            }
            const binput = LayoutInput{
                run_mode: .ComputeSize,
                known_width: known_child_w,
                known_height: known_child_h,
                parent_width: area_w,
                parent_height: inner_h,
                avail_width: AvailableSpace.definite(area_w),
                avail_height: AvailableSpace.maxContent(),
            };
            const bout = compute_child(store, items[k].node, binput);
            const mh = f32Max(items[k].pb_h, f32Clamp(bout.size.height, items[k].min_h, items[k].max_h));
            const bl = gridChildFirstBaseline(bout.first_baseline_y, mh, items[k].overflow_y);
            items[k].measured_h = mh;
            items[k].baseline = bl;
            items[k].has_baseline_measured = true;

            const r0 = items[k].row_start;
            const ascent = items[k].margin.top + bl;
            if (!row_has_baseline[r0] || ascent > row_max_ascent[r0]) {
                row_max_ascent[r0] = ascent;
                row_has_baseline[r0] = true;
            }
        }
        k += 1;
    }

    // 5b. Size intrinsic row tracks via ItemBatcher (CSS Grid §11.5: ascending non-flex batches, then flex batch)
    sortItemIndicesForBatching(sorted_indices, item_count, items, false);
    let row_batcher = ItemBatcher.init(false);
    while (batch := row_batcher.next(sorted_indices[0..item_count], items)) {
        if (!batch.is_flex) {
            let bi = batch.start;
            while (bi < batch.end) {
                const idx = sorted_indices[bi];
                if (items[idx].crosses_intrinsic_row) {
                    const r0 = items[idx].row_start;
                    const r1 = items[idx].row_end;
                    const c0 = items[idx].col_start;
                    const c1 = items[idx].col_end;
                    const col_b = spanAreaBounds(col_tracks, c0, c1);
                    const area_w = col_b.end - col_b.start;
                    let known_child_w: f32? = items[idx].exp_w;
                    if (known_child_w == null && items[idx].justify_self == .Stretch && !items[idx].margin_left_auto && !items[idx].margin_right_auto) {
                        const stretched_w = f32Max(items[idx].pb_w, area_w - items[idx].margin.left - items[idx].margin.right);
                        known_child_w = f32Max(items[idx].pb_w, f32Clamp(stretched_w, items[idx].min_w, items[idx].max_w));
                    }

                    let need_h: f32 = 0.0;
                    if (items[idx].has_baseline_measured) {
                        need_h = items[idx].measured_h;
                    } else if (eh := items[idx].exp_h) {
                        need_h = f32Max(items[idx].pb_h, f32Clamp(eh, items[idx].min_h, items[idx].max_h));
                    } else {
                        const minput = LayoutInput{
                            run_mode: .ComputeSize,
                            known_width: known_child_w,
                            known_height: null,
                            parent_width: area_w,
                            parent_height: inner_h,
                            avail_width: AvailableSpace.definite(area_w),
                            avail_height: AvailableSpace.maxContent(),
                        };
                        const mout = compute_child(store, items[idx].node, minput);
                        need_h = f32Max(items[idx].pb_h, f32Clamp(mout.size.height, items[idx].min_h, items[idx].max_h));
                    }
                    const m_v = items[idx].margin.top + items[idx].margin.bottom;
                    need_h += m_v;
                    if (items[idx].align_self == .Baseline && !items[idx].margin_top_auto && !items[idx].margin_bottom_auto && row_has_baseline[r0]) {
                        const shim = f32Max(0.0, row_max_ascent[r0] - (items[idx].margin.top + items[idx].baseline));
                        need_h += shim;
                    }

                    const is_scroll_y = items[idx].overflow_y.isScrollContainer();
                    const auto_min_h: f32 = if (mh := items[idx].min_h)
                        (f32Max(items[idx].pb_h, mh) + m_v)
                    else if (is_scroll_y)
                        (items[idx].pb_h + m_v)
                    else
                        need_h;

                    if (batch.span == 1) {
                        const tr = row_tracks[r0];
                        if (!tr.is_collapsed) {
                            const mk = trackMinKind(tr.func);
                            if (mk == .MinContent || mk == .MaxContent) {
                                const d = need_h - tr.base_size;
                                if (d > row_tracks[r0].planned_base_increase) {
                                    row_tracks[r0].planned_base_increase = d;
                                }
                            } else if (isIntrinsicMinTrack(tr.func, inner_h)) {
                                const d = auto_min_h - tr.base_size;
                                if (d > row_tracks[r0].planned_base_increase) {
                                    row_tracks[r0].planned_base_increase = d;
                                }
                            }
                            const eff_lim = if (tr.growth_limit >= INF_TRACK * 0.5) tr.base_size else tr.growth_limit;
                            if (isFitContentLikeTrack(tr)) {
                                const fc_target = f32Min(need_h, tr.growth_limit);
                                const d = f32Max(if (!is_scroll_y) need_h else 0.0, fc_target) - tr.base_size;
                                if (d > row_tracks[r0].planned_base_increase) {
                                    row_tracks[r0].planned_base_increase = d;
                                }
                            } else if (isIntrinsicMaxTrack(tr.func, inner_h)) {
                                const dl = need_h - eff_lim;
                                if (dl > row_tracks[r0].planned_limit_increase) {
                                    row_tracks[r0].planned_limit_increase = dl;
                                }
                            }
                        }
                    } else {
                        distributePlannedToBaseSize(row_tracks, r0, r1, auto_min_h, row_gap, .IntrinsicMin, inner_h, is_scroll_y);
                        distributePlannedToBaseSize(row_tracks, r0, r1, need_h, row_gap, .ContentBasedMin, inner_h, is_scroll_y);
                        distributePlannedToGrowthLimit(row_tracks, r0, r1, need_h, row_gap, .IntrinsicMax, inner_h);
                    }
                }
                bi += 1;
            }
            flushPlannedLimitIncreases(row_tracks);
            flushPlannedBaseIncreases(row_tracks);
        } else {
            // 5c. Flex-spanning row items (all spans processed together per CSS Grid §11.5 step 4)
            let bi = batch.start;
            while (bi < batch.end) {
                const idx = sorted_indices[bi];
                const r0 = items[idx].row_start;
                const r1 = items[idx].row_end;
                let sum_fr: f32 = 0.0;
                let inflexible_sum: f32 = countSpanGaps(row_tracks, r0, r1, row_gap);
                let t = r0;
                while (t < r1) {
                    if (!row_tracks[t].is_collapsed) {
                        if (row_tracks[t].func.isFlexible()) {
                            sum_fr += row_tracks[t].func.frValue();
                        } else {
                            inflexible_sum += row_tracks[t].base_size;
                        }
                    }
                    t += 1;
                }
                const c0 = items[idx].col_start;
                const c1 = items[idx].col_end;
                const col_b = spanAreaBounds(col_tracks, c0, c1);
                const area_w = col_b.end - col_b.start;
                let known_child_w: f32? = items[idx].exp_w;
                if (known_child_w == null && items[idx].justify_self == .Stretch && !items[idx].margin_left_auto && !items[idx].margin_right_auto) {
                    const stretched_w = f32Max(items[idx].pb_w, area_w - items[idx].margin.left - items[idx].margin.right);
                    known_child_w = f32Max(items[idx].pb_w, f32Clamp(stretched_w, items[idx].min_w, items[idx].max_w));
                }
                let need_h: f32 = 0.0;
                if (items[idx].has_baseline_measured) {
                    need_h = items[idx].measured_h;
                } else if (eh := items[idx].exp_h) {
                    need_h = f32Max(items[idx].pb_h, f32Clamp(eh, items[idx].min_h, items[idx].max_h));
                } else {
                    const minput = LayoutInput{
                        run_mode: .ComputeSize,
                        known_width: known_child_w,
                        known_height: null,
                        parent_width: area_w,
                        parent_height: inner_h,
                        avail_width: AvailableSpace.definite(area_w),
                        avail_height: AvailableSpace.maxContent(),
                    };
                    const mout = compute_child(store, items[idx].node, minput);
                    need_h = f32Max(items[idx].pb_h, f32Clamp(mout.size.height, items[idx].min_h, items[idx].max_h));
                }
                const m_v = items[idx].margin.top + items[idx].margin.bottom;
                need_h += m_v;
                const is_scroll_y = items[idx].overflow_y.isScrollContainer();
                const min_floor = if (mh := items[idx].min_h)
                    (f32Max(items[idx].pb_h, mh) + m_v)
                else if (is_scroll_y)
                    (items[idx].pb_h + m_v)
                else
                    need_h;
                const scale = f32Min(sum_fr, 1.0);
                const scaled_contrib = f32Max(min_floor, inflexible_sum + f32Max(0.0, need_h - inflexible_sum) * scale);
                distributePlannedToBaseSize(row_tracks, r0, r1, scaled_contrib, row_gap, .FlexibleOnly, inner_h, is_scroll_y);
                bi += 1;
            }
            flushPlannedBaseIncreases(row_tracks);
        }
    }

    // §11.6 Maximize tracks, §11.7 Expand flexible (fr) tracks, §11.8 Stretch auto tracks, & aligned row offsets
    const row_avail_for_sizing = if (ih := inner_h) AvailableSpace.definite(ih) else input.avail_height;
    const row_min_inner: f32? = if (mnh := min_s.height) f32Max(0.0, mnh - inset_h) else null;
    const row_content_align = style.align_content orelse .Start;
    maximizeTracks(row_tracks, row_avail_for_sizing, row_gap);
    resolveFrTracks(row_tracks, inner_h, row_gap);
    stretchAutoTracks(row_tracks, row_min_inner, inner_h, row_gap, row_content_align);
    const total_rows_h = computeTrackOffsetsWithAlignment(row_tracks, row_gap, inner_h, row_content_align, false);

    // 6. Final container size
    let final_w = known_w orelse (inset_w + total_cols_w);
    let final_h = known_h orelse (inset_h + total_rows_h);
    final_w = f32Max(inset_w, f32Clamp(final_w, min_s.width, max_s.width));
    final_h = f32Max(inset_h, f32Clamp(final_h, min_s.height, max_s.height));

    const origin_x = border.left + padding.left + (if (is_rtl) scrollbar.width else 0.0);
    const origin_y = border.top + padding.top;

    if (input.run_mode == .ComputeSize) {
        let est_bl: f32? = null;
        if (num_rows > 0 && row_has_baseline[0] && style.overflow.y == .Visible) {
            est_bl = origin_y + row_tracks[0].offset + row_max_ascent[0];
        }
        return LayoutOutput{
            size: Size<f32>{ width: final_w, height: final_h },
            content_size: Size<f32>{ width: final_w, height: final_h },
            first_baseline_y: est_bl,
        };
    }

    // 7. Layout and position each grid item inside its resolved grid area + relative offset + scrollable overflow
    // Align and size a grid item into it's final position
    let first_baseline_y: f32? = null;
    let found_explicit_baseline = false;
    let max_overflow_x: f32 = final_w;
    let max_overflow_y: f32 = final_h;

    k = 0;
    while (k < item_count) {
        const c0 = items[k].col_start;
        const c1 = items[k].col_end;
        const r0 = items[k].row_start;
        const r1 = items[k].row_end;

        const col_b = spanAreaBounds(col_tracks, c0, c1);
        const row_b = spanAreaBounds(row_tracks, r0, r1);
        const area_x = origin_x + col_b.start;
        const area_y = origin_y + row_b.start;
        const area_w = col_b.end - col_b.start;
        const area_h = row_b.end - row_b.start;

        let child_known_w: f32? = items[k].exp_w;
        if (cw := child_known_w) {
            child_known_w = f32Max(items[k].pb_w, f32Clamp(cw, items[k].min_w, items[k].max_w));
        } else if (items[k].justify_self == .Stretch && !items[k].margin_left_auto && !items[k].margin_right_auto) {
            const stretched = f32Max(items[k].pb_w, area_w - items[k].margin.left - items[k].margin.right);
            child_known_w = f32Max(items[k].pb_w, f32Clamp(stretched, items[k].min_w, items[k].max_w));
        }

        let child_known_h: f32? = items[k].exp_h;
        if (ch := child_known_h) {
            child_known_h = f32Max(items[k].pb_h, f32Clamp(ch, items[k].min_h, items[k].max_h));
        } else if (items[k].align_self == .Stretch && !items[k].margin_top_auto && !items[k].margin_bottom_auto) {
            const stretched = f32Max(items[k].pb_h, area_h - items[k].margin.top - items[k].margin.bottom);
            child_known_h = f32Max(items[k].pb_h, f32Clamp(stretched, items[k].min_h, items[k].max_h));
        }

        const cinput = LayoutInput{
            run_mode: .PerformLayout,
            known_width: child_known_w,
            known_height: child_known_h,
            parent_width: area_w,
            parent_height: area_h,
            avail_width: AvailableSpace.definite(area_w),
            avail_height: AvailableSpace.definite(area_h),
        };
        const cout = compute_child(store, items[k].node, cinput);
        const actual_bl = gridChildFirstBaseline(cout.first_baseline_y, cout.size.height, items[k].overflow_y);

        const pos = alignAndPositionItem(
            items[k],
            area_x,
            area_y,
            area_w,
            area_h,
            cout.size.width,
            cout.size.height,
            actual_bl,
            row_has_baseline[r0],
            row_max_ascent[r0],
            style.direction
        );
        const x = pos.x;
        const y = pos.y;

        store.setLocation(items[k].node, x, y);

        // Accumulate scrollable overflow contribution
        const child_ov_w = if (items[k].overflow_x == .Visible)
            f32Max(cout.size.width, cout.content_size.width)
        else
            cout.size.width;
        const child_ov_h = if (items[k].overflow_y == .Visible)
            f32Max(cout.size.height, cout.content_size.height)
        else
            cout.size.height;
        const right_edge = x + child_ov_w + (if (style.overflow.x.isScrollContainer()) padding.right else 0.0);
        const bottom_edge = y + child_ov_h + (if (style.overflow.y.isScrollContainer()) padding.bottom else 0.0);
        if (right_edge > max_overflow_x) {
            max_overflow_x = right_edge;
        }
        if (bottom_edge > max_overflow_y) {
            max_overflow_y = bottom_edge;
        }

        if (r0 == 0 && style.overflow.y == .Visible) {
            if (items[k].align_self == .Baseline && !found_explicit_baseline) {
                first_baseline_y = pos.y_without_relative_offset + actual_bl;
                found_explicit_baseline = true;
            } else if (first_baseline_y == null) {
                first_baseline_y = pos.y_without_relative_offset + actual_bl;
            }
        }
        k += 1;
    }

    // 8. Lay out absolute grid children against their explicit grid areas or padding box via oof.cp
    const oof_overflow = layoutGridAbsoluteChildren(
        store,
        node_id,
        style,
        final_w,
        final_h,
        border,
        padding,
        scrollbar,
        col_tracks,
        row_tracks,
        explicit_cols,
        explicit_rows,
        areas_slice,
        compute_child
    );
    if (oof_overflow.width > max_overflow_x) {
        max_overflow_x = oof_overflow.width;
    }
    if (oof_overflow.height > max_overflow_y) {
        max_overflow_y = oof_overflow.height;
    }

    const content_w = f32Max(f32Max(final_w, inset_w + total_cols_w), max_overflow_x);
    const content_h = f32Max(f32Max(final_h, inset_h + total_rows_h), max_overflow_y);

    let lay = Layout.zero();
    lay.size = Size<f32>{ width: final_w, height: final_h };
    lay.content_size = Size<f32>{ width: content_w, height: content_h };
    lay.scrollbar_size = scrollbar;
    lay.padding = padding;
    lay.border = border;
    lay.margin = margin;
    store.setLayout(node_id, lay);

    return LayoutOutput{
        size: Size<f32>{ width: final_w, height: final_h },
        content_size: Size<f32>{ width: content_w, height: content_h },
        first_baseline_y: first_baseline_y,
    };
}

// ============================================================================
// DetailedGridInfo / DetailedGridTracksInfo / DetailedGridItemsInfo
// 1:1 port of vendor/taffy/src/compute/grid/mod.rs:1102-1456
// ============================================================================

/// Contiguous range of collapsed auto-fit track indices [start, end).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TrackRange {
    start: usize = 0;
    end: usize = 0;

    fn contains(idx: usize): bool {
        return idx >= _.start && idx < _.end;
    }
}

/// Resolved grid area box (location + size) relative to the grid container's border box.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GridAreaBox {
    location: Point<f32> = Point<f32>{ x: 0.0, y: 0.0 };
    size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
}

/// Grid area information from the placement algorithm (1-indexed grid line numbers, mod.rs:1427-1456).
// Grid area information from the placement algorithm
//
// The values is 1-indexed grid line numbers bounding the area.
// This matches the Chrome and Firefox's format as of 2nd Jan 2024.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DetailedGridItemsInfo {
    // row-start with 1-indexed grid line numbers
    row_start: u16 = 1;
    // row-end with 1-indexed grid line numbers
    row_end: u16 = 2;
    // column-start with 1-indexed grid line numbers
    column_start: u16 = 1;
    // column-end with 1-indexed grid line numbers
    column_end: u16 = 2;

    // Construct from GridItems
    static fn fromGridItem(item: GridItem): DetailedGridItemsInfo {
        return DetailedGridItemsInfo{
            row_start: (item.row_start as u16) + 1,
            row_end: (item.row_end as u16) + 1,
            column_start: (item.col_start as u16) + 1,
            column_end: (item.col_end as u16) + 1,
        };
    }
}

/// Format an f32 pixel size cleanly into `out` (trims trailing fractional zeros, e.g. `100px`, `33.5px`).
fn appendPxSize(out: *std.ArrayList(u8), allocator: std.mem.Allocator, px_val: f32) {
    let val = px_val;
    if (val < 0.0 && val > -0.0005) {
        val = 0.0;
    }
    let tmp: [64]u8 = undefined;
    const rounded = @round(val);
    let slice: []const u8 = "";
    if (@abs(val - rounded) < 0.0005 && @abs(rounded) < 1.0e9) {
        const iv = rounded as i64;
        slice = std.fmt.bufPrint(&tmp, "{d}px", .{ iv }) catch "0px";
    } else {
        const raw = std.fmt.bufPrint(&tmp, "{d:.3}", .{ val }) catch "0";
        let end_idx = raw.len;
        while (end_idx > 0 && raw[end_idx - 1] == '0') {
            end_idx -= 1;
        }
        if (end_idx > 0 && raw[end_idx - 1] == '.') {
            end_idx -= 1;
        }
        out.appendSlice(allocator, raw[0..end_idx]) catch return;
        out.appendSlice(allocator, "px") catch return;
        return;
    }
    out.appendSlice(allocator, slice) catch return;
}

/// Append bracketed line names `[name1 name2]` for a 0-indexed full-grid line if any exist.
fn appendBracketedLineNames(
    out: *std.ArrayList(u8),
    allocator: std.mem.Allocator,
    line_names: []const NamedGridLine,
    negative_implicit: u16,
    line_index: usize,
    needs_leading_space: bool
): bool {
    const neg_u = negative_implicit as usize;
    if (line_index < neg_u || line_names.len == 0) {
        return false;
    }
    const target_line: u16 = ((line_index - neg_u) + 1) as u16;
    let found_any = false;
    let i: usize = 0;
    while (i < line_names.len) {
        if (line_names[i].line == target_line && line_names[i].name.len > 0) {
            if (!found_any) {
                if (needs_leading_space) {
                    out.append(allocator, ' ') catch return false;
                }
                out.append(allocator, '[') catch return false;
                found_any = true;
            } else {
                out.append(allocator, ' ') catch return false;
            }
            out.appendSlice(allocator, line_names[i].name) catch return false;
        }
        i += 1;
    }
    if (found_any) {
        out.append(allocator, ']') catch return false;
    }
    return found_any;
}

/// Detailed track sizing and position information for one grid axis (taffy mod.rs:1273-1420).
// Information from the computation of grids tracks
pub struct DetailedGridTracksInfo {
    // Number of leading implicit grid tracks
    negative_implicit_tracks: u16 = 0;
    // Number of explicit grid tracks
    explicit_tracks: u16 = 0;
    // Number of trailing implicit grid tracks
    positive_implicit_tracks: u16 = 0;
    // The start and end position of each track relative to the grid container's border box.
    // These positions account for the container's border and padding, the `gap` property,
    // content alignment (`align-content`/`justify-content`), and collapsed tracks.
    positions: []Line<f32> = [];
    // Sorted, disjoint ranges of collapsed `auto-fit` tracks (indices into `positions`), whose
    // adjacent gutters overlap when resolving absolute grid-area edges. Empty (and never
    // allocated) unless a track collapsed.
    collapsed_tracks: []TrackRange = [];
    // The position of the axis' single grid line relative to the grid container's border box
    // when the axis has no tracks (an empty grid still contains one grid line in each axis,
    // positioned by content alignment). `None` when the axis has tracks.
    empty_axis_line: f32? = null;
    // The names of each *explicit* grid line. Stored line `i` (0-indexed) bounds the start of
    // explicit track `i`; use [`DetailedGridTracksInfo::names_for_line`] or
    // [`DetailedGridTracksInfo::iter_line_names`] for indices relative to the full grid
    // (including implicit tracks). Empty if the grid has no named lines.
    line_names: []const NamedGridLine = [];

    fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.positions.len > 0) {
            allocator.free(_.positions);
            _.positions = [];
        }
        if (_.collapsed_tracks.len > 0) {
            allocator.free(_.collapsed_tracks);
            _.collapsed_tracks = [];
        }
    }

    static fn fromGridTracks(
        allocator: std.mem.Allocator,
        counts: TrackCounts,
        tracks: []const GridTrack,
        origin: f32,
        // The names of each *explicit* grid line. Stored line `i` (0-indexed) bounds the start of
        // explicit track `i`; use [`DetailedGridTracksInfo::names_for_line`] or
        // [`DetailedGridTracksInfo::iter_line_names`] for indices relative to the full grid
        // (including implicit tracks). Empty if the grid has no named lines.
        line_names: []const NamedGridLine
    ): DetailedGridTracksInfo {
        let pos_list: std.ArrayList(Line<f32>) = .empty;
        let col_list: std.ArrayList(TrackRange) = .empty;
        let i: usize = 0;
        while (i < tracks.len) {
            const tr = tracks[i];
            if (tr.is_collapsed) {
                const idx = pos_list.items.len;
                if (col_list.items.len > 0 && col_list.items[col_list.items.len - 1].end == idx) {
                    col_list.items[col_list.items.len - 1].end += 1;
                } else {
                    col_list.append(allocator, TrackRange{ start: idx, end: idx + 1 }) catch {};
                }
            }
            pos_list.append(allocator, Line<f32>{
                start: origin + tr.offset,
                end: origin + tr.offset + tr.base_size,
            }) catch {};
            i += 1;
        }

        const positions = pos_list.toOwnedSlice(allocator) catch [];
        const collapsed = col_list.toOwnedSlice(allocator) catch [];
        const empty_line: f32? = if (positions.len == 0) origin else null;

        return DetailedGridTracksInfo{
            negative_implicit_tracks: counts.negative_implicit,
            explicit_tracks: counts.explicit,
            positive_implicit_tracks: counts.positive_implicit,
            positions: positions,
            collapsed_tracks: collapsed,
            empty_axis_line: empty_line,
            line_names: line_names,
        };
    }

    /// Resolve a track edge, excluding gutters that overlap across a collapsed track run (mod.rs:1173).
    fn absoluteTrackEdge(index: usize, is_start: bool, is_reversed: bool): f32 {
        let found_range: TrackRange? = null;
        let i: usize = 0;
        while (i < _.collapsed_tracks.len) {
            const r = _.collapsed_tracks[i];
            if (r.contains(index)) {
                found_range = r;
                break;
            }
            if (r.start > index) {
                break;
            }
            i += 1;
        }

        let target_track = _.positions[index];
        if (r := found_range) {
            if (is_start) {
                if (r.end < _.positions.len) {
                    target_track = _.positions[r.end];
                }
            } else {
                if (r.start > 0 && (r.start - 1) < _.positions.len) {
                    target_track = _.positions[r.start - 1];
                }
            }
        }

        if (is_start != is_reversed) {
            return target_track.start;
        }
        return target_track.end;
    }

    /// Resolve an absolute placement in this axis to physical start and end coordinates (mod.rs:1115-1170).
    fn resolveAbsoluteGridAxis(
        placement: Line<GridPlacement>,
        areas: []const GridTemplateArea,
        is_col: bool,
        padding_start: f32,
        padding_end: f32,
        is_reversed: bool
    ): Line<f32> {
        const exp_u = _.explicit_tracks as usize;
        const neg_i = _.negative_implicit_tracks as i32;
        const min_line = 0 - neg_i;
        const max_line = (_.explicit_tracks as i32) + (_.positive_implicit_tracks as i32);

        const s_oz = placementToOriginZero(placement.start, exp_u, _.line_names, areas, is_col, false);
        const e_oz = placementToOriginZero(placement.end, exp_u, _.line_names, areas, is_col, true);

        let start_oz: i32? = null;
        let end_oz: i32? = null;
        if (s_oz.kind == .Line && e_oz.kind == .Line) {
            const t1 = s_oz.value as i32;
            const t2 = e_oz.value as i32;
            if (t1 <= t2) {
                start_oz = t1;
                end_oz = t2;
            } else {
                start_oz = t2;
                end_oz = t1;
            }
        } else if (s_oz.kind == .Line) {
            start_oz = s_oz.value as i32;
            if (e_oz.kind == .Span && e_oz.value > 0) {
                end_oz = (s_oz.value as i32) + (e_oz.value as i32);
            }
        } else if (e_oz.kind == .Line) {
            end_oz = e_oz.value as i32;
            if (s_oz.kind == .Span && s_oz.value > 0) {
                start_oz = (e_oz.value as i32) - (s_oz.value as i32);
            }
        }

        let start_idx: usize? = null;
        if (sv := start_oz) {
            if (sv >= min_line && sv <= max_line) {
                start_idx = (sv + neg_i) as usize;
            }
        }
        let end_idx: usize? = null;
        if (ev := end_oz) {
            if (ev >= min_line && ev <= max_line) {
                end_idx = (ev + neg_i) as usize;
            }
        }

        let start_pos: f32 = if (is_reversed) padding_end else padding_start;
        if (si := start_idx) {
            if (si < _.positions.len) {
                start_pos = _.absoluteTrackEdge(si, true, is_reversed);
            } else if (_.positions.len > 0) {
                const last_t = _.positions[_.positions.len - 1];
                start_pos = if (is_reversed) last_t.start else last_t.end;
            } else if (el := _.empty_axis_line) {
                start_pos = el;
            }
        }

        let end_pos: f32 = if (is_reversed) padding_start else padding_end;
        if (ei := end_idx) {
            if (ei > 0 && (ei - 1) < _.positions.len) {
                end_pos = _.absoluteTrackEdge(ei - 1, false, is_reversed);
            } else if (_.positions.len > 0) {
                const first_t = _.positions[0];
                end_pos = if (is_reversed) first_t.end else first_t.start;
            } else if (el := _.empty_axis_line) {
                end_pos = el;
            }
        }

        if (is_reversed) {
            return Line<f32>{ start: f32Min(start_pos, end_pos), end: start_pos };
        }
        return Line<f32>{ start: start_pos, end: f32Max(start_pos, end_pos) };
    }

    /// Serialize the used track sizes and line names in the resolved value format of
    /// `grid-template-rows` / `grid-template-columns` (CSS Grid §resolved-track-list, mod.rs:1370-1419).
    fn formatTrackList(allocator: std.mem.Allocator, zoom: f32): []u8 {
        let out: std.ArrayList(u8) = .empty;
        if (_.positions.len == 0) {
            out.appendSlice(allocator, "none") catch return [];
            return out.toOwnedSlice(allocator) catch [];
        }

        const eff_zoom: f32 = if (zoom > 0.0001) zoom else 1.0;
        let needs_space = false;
        let i: usize = 0;
        while (i < _.positions.len) {
            const wrote_names = appendBracketedLineNames(
                &out,
                allocator,
                _.line_names,
                _.negative_implicit_tracks,
                i,
                needs_space
            );
            if (wrote_names) {
                needs_space = true;
            }
            if (needs_space) {
                out.append(allocator, ' ') catch break;
            }
            const pos = _.positions[i];
            const sz = f32Max(0.0, pos.end - pos.start) / eff_zoom;
            appendPxSize(&out, allocator, sz);
            needs_space = true;
            i += 1;
        }
        * = appendBracketedLineNames(
            &out,
            allocator,
            _.line_names,
            _.negative_implicit_tracks,
            _.positions.len,
            needs_space
        );
        return out.toOwnedSlice(allocator) catch [];
    }
}

/// Detailed grid layout telemetry for getComputedStyle and absolute-child grid area resolution
/// (taffy mod.rs:1102-1269).
// Information from the computation of grid
pub struct DetailedGridInfo {
    // <https://drafts.csswg.org/css-grid-1/#grid-row>
    rows: DetailedGridTracksInfo = DetailedGridTracksInfo{};
    // <https://drafts.csswg.org/css-grid-1/#grid-column>
    columns: DetailedGridTracksInfo = DetailedGridTracksInfo{};
    // <https://drafts.csswg.org/css-grid-1/#grid-items>
    items: []DetailedGridItemsInfo = [];
    // Grid area edge lookup used to resolve the grid placements of absolutely positioned children
    areas: []GridTemplateArea = [];

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.rows.deinit(allocator);
        _.columns.deinit(allocator);
        if (_.items.len > 0) {
            allocator.free(_.items);
            _.items = [];
        }
        if (_.areas.len > 0) {
            allocator.free(_.areas);
            _.areas = [];
        }
    }

    // Serialize the used row track sizes and line names in the resolved value format of the
    // `grid-template-rows` property (see <https://www.w3.org/TR/css-grid-1/#resolved-track-list>)
    // Track sizes are divided by `zoom` (the container's effective CSS `zoom`, or `1.0`) to give unzoomed px.
    fn gridTemplateRows(allocator: std.mem.Allocator, zoom: f32): []u8 {
        return _.rows.formatTrackList(allocator, zoom);
    }

    // Serialize the used column track sizes and line names in the resolved value format of the
    // `grid-template-columns` property (see <https://www.w3.org/TR/css-grid-1/#resolved-track-list>)
    // Track sizes are divided by `zoom` (the container's effective CSS `zoom`, or `1.0`) to give unzoomed px.
    fn gridTemplateColumns(allocator: std.mem.Allocator, zoom: f32): []u8 {
        return _.columns.formatTrackList(allocator, zoom);
    }

    /// Resolve the physical grid area for an absolutely positioned child (mod.rs:1225-1249).
    fn resolveAbsoluteGridArea(
        grid_row: Line<GridPlacement>,
        grid_column: Line<GridPlacement>,
        direction: Direction,
        padding_box: Rect<f32>
    ): Rect<f32> {
        const cols = _.columns.resolveAbsoluteGridAxis(
            grid_column,
            _.areas,
            true,
            padding_box.left,
            padding_box.right,
            direction == .Rtl
        );
        const rws = _.rows.resolveAbsoluteGridAxis(
            grid_row,
            _.areas,
            false,
            padding_box.top,
            padding_box.bottom,
            false
        );
        return Rect<f32>{
            left: cols.start,
            right: cols.end,
            top: rws.start,
            bottom: rws.end,
        };
    }

    /// Compute location and size of the grid area occupied by `item_index` (mod.rs:1259-1268).
    // Compute the location and size of the grid area occupied by the item at `item_index` (an
    // index into [`DetailedGridInfo::items`]), relative to the grid container's border box.
    //
    // The edges resolve to the edges of the tracks bounding the item's grid area (a start line
    // resolves to the start of the track that follows it and an end line to the end of the track
    // that precedes it), so the area excludes any gutter or content-alignment spacing around it.
    //
    // Returns `None` if `item_index` is out of bounds.
    fn itemGridArea(item_index: usize): GridAreaBox? {
        if (item_index >= _.items.len) {
            return null;
        }
        const item = _.items[item_index];
        if (item.column_start < 1 || item.column_end < 2 || item.row_start < 1 || item.row_end < 2) {
            return null;
        }
        const cs_idx = (item.column_start as usize) - 1;
        const ce_idx = (item.column_end as usize) - 2;
        const rs_idx = (item.row_start as usize) - 1;
        const re_idx = (item.row_end as usize) - 2;
        if (cs_idx >= _.columns.positions.len || ce_idx >= _.columns.positions.len) {
            return null;
        }
        if (rs_idx >= _.rows.positions.len || re_idx >= _.rows.positions.len) {
            return null;
        }
        const start_col = _.columns.positions[cs_idx];
        const end_col = _.columns.positions[ce_idx];
        const left = f32Min(start_col.start, end_col.start);
        const right = f32Max(start_col.end, end_col.end);
        const top = _.rows.positions[rs_idx].start;
        const bottom = _.rows.positions[re_idx].end;
        return GridAreaBox{
            location: Point<f32>{ x: left, y: top },
            size: Size<f32>{ width: f32Max(0.0, right - left), height: f32Max(0.0, bottom - top) },
        };
    }
}

/// Compute DetailedGridInfo (resolved track positions, collapsed runs, named lines, and item grid areas)
/// for browser `getComputedStyle(el).gridTemplateColumns` / `gridTemplateRows` and OOF grid areas.
pub fn computeDetailedGridInfo(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): DetailedGridInfo {
    const style = store.getStyle(node_id);
    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);
    const scrollbar = resolveScrollbarGutter(style);
    const inset_w = pb_w + scrollbar.width;
    const inset_h = pb_h + scrollbar.height;

    let exp_s = Size<f32?>{ width: null, height: null };
    let min_s = Size<f32?>{ width: null, height: null };
    let max_s = Size<f32?>{ width: null, height: null };
    if (input.sizing_mode == .InherentSize) {
        exp_s = resolveNodeExplicitSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        min_s = resolveNodeMinSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        max_s = resolveNodeMaxSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
    }

    let known_w: f32? = input.known_width orelse exp_s.width;
    let known_h: f32? = input.known_height orelse exp_s.height;
    if (kw := known_w) {
        known_w = f32Max(inset_w, f32Clamp(kw, min_s.width, max_s.width));
    }
    if (kh := known_h) {
        known_h = f32Max(inset_h, f32Clamp(kh, min_s.height, max_s.height));
    }

    let inner_w: f32? = null;
    if (kw := known_w) {
        inner_w = f32Max(0.0, kw - inset_w);
    }
    let inner_h: f32? = null;
    if (kh := known_h) {
        inner_h = f32Max(0.0, kh - inset_h);
    }

    const auto_rep_w = resolveAutoRepeatConstraint(inner_w, min_s.width, max_s.width, input.avail_width.intoOption(), inset_w);
    const auto_rep_h = resolveAutoRepeatConstraint(inner_h, min_s.height, max_s.height, input.avail_height.intoOption(), inset_h);
    const col_gap = style.gap.width.resolveOrZero(inner_w);
    const row_gap = style.gap.height.resolveOrZero(inner_h);

    const exp_col_tracks = expandTemplateTracks(store.allocator, style.grid_template_columns, inner_w, auto_rep_w.size, col_gap, auto_rep_w.strategy);
    defer {
        if (exp_col_tracks.tracks.len > 0) {
            store.allocator.free(exp_col_tracks.tracks);
        }
    }
    const exp_row_tracks = expandTemplateTracks(store.allocator, style.grid_template_rows, inner_h, auto_rep_h.size, row_gap, auto_rep_h.strategy);
    defer {
        if (exp_row_tracks.tracks.len > 0) {
            store.allocator.free(exp_row_tracks.tracks);
        }
    }

    const parsed_areas = parseGridTemplateAreasDetailed(store.allocator, style.grid_template_areas);
    const areas_slice: []const GridTemplateArea = if (parsed_areas.len > 0) parsed_areas.areas[0..parsed_areas.len] else [];
    const explicit_cols = if (exp_col_tracks.len >= parsed_areas.col_count) exp_col_tracks.len else parsed_areas.col_count;
    const explicit_rows = if (exp_row_tracks.len >= parsed_areas.row_count) exp_row_tracks.len else parsed_areas.row_count;

    const child_count = store.nodes[node_id as usize].children_len;
    let items = store.allocator.alloc(GridItem, if (child_count > 0) child_count else 1) catch return DetailedGridInfo{};
    defer store.allocator.free(items);
    let oz_placements = store.allocator.alloc(ItemOzPlacement, if (child_count > 0) child_count else 1) catch return DetailedGridInfo{};
    defer store.allocator.free(oz_placements);
    let item_count: usize = 0;

    let num_cols: usize = explicit_cols;
    let num_rows: usize = explicit_rows;

    let ci: usize = 0;
    while (ci < child_count) {
        const cid = store.nodes[node_id as usize].children[ci];
        const cstyle = store.getStyle(cid);
        if (cstyle.display == .None || cstyle.position == .Absolute) {
            ci += 1;
            continue;
        }
        const cpad = resolveRectLp(cstyle.padding, inner_w);
        const cborder = resolveRectLp(cstyle.border, inner_w);
        const cmargin = resolveRectLpa(cstyle.margin, inner_w);
        const cpb_w = rectHorizontalSum(cpad) + rectHorizontalSum(cborder);
        const cpb_h = rectVerticalSum(cpad) + rectVerticalSum(cborder);

        let item = GridItem{};
        item.node = cid;
        item.position = cstyle.position;
        item.inset = cstyle.inset;
        item.margin = cmargin;
        item.pb_w = cpb_w;
        item.pb_h = cpb_h;
        const cexp = resolveNodeExplicitSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmin = resolveNodeMinSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmax = resolveNodeMaxSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        item.exp_w = cexp.width;
        item.exp_h = cexp.height;
        item.min_w = cmin.width;
        item.max_w = cmax.width;
        item.min_h = cmin.height;
        item.max_h = cmax.height;
        item.justify_self = resolveAlignSelf(cstyle.justify_self, style.justify_items, .Stretch);
        item.align_self = resolveAlignSelf(cstyle.align_self, style.align_items, .Stretch);

        const area_opt = findNamedArea(areas_slice, cstyle.grid_area);
        const cs_opt = resolveExplicitLineWithNames(cstyle.grid_column.start, explicit_cols, style.grid_template_column_names, areas_slice, true, false);
        const ce_opt = resolveExplicitLineWithNames(cstyle.grid_column.end, explicit_cols, style.grid_template_column_names, areas_slice, true, true);
        item.col_span = resolvePlacementSpan(cstyle.grid_column);
        if (cs := cs_opt) {
            item.col_start = cs;
            if (ce := ce_opt) {
                if (ce > cs) {
                    item.col_end = ce;
                } else if (ce < cs) {
                    item.col_start = ce;
                    item.col_end = cs;
                } else {
                    item.col_end = cs + 1;
                }
            } else {
                item.col_end = cs + item.col_span;
            }
            item.col_span = item.col_end - item.col_start;
            item.has_col = true;
            if (item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (ce := ce_opt) {
            const span = item.col_span;
            item.col_start = if (ce >= span) (ce - span) else 0;
            item.col_end = item.col_start + span;
            item.has_col = true;
            if (item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (area := area_opt) {
            item.col_start = (area.column_start - 1) as usize;
            item.col_end = (area.column_end - 1) as usize;
            if (item.col_end <= item.col_start) {
                item.col_end = item.col_start + 1;
            }
            item.col_span = item.col_end - item.col_start;
            item.has_col = true;
            if (item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (item.col_span > num_cols) {
            num_cols = item.col_span;
        }

        const rs_opt = resolveExplicitLineWithNames(cstyle.grid_row.start, explicit_rows, style.grid_template_row_names, areas_slice, false, false);
        const re_opt = resolveExplicitLineWithNames(cstyle.grid_row.end, explicit_rows, style.grid_template_row_names, areas_slice, false, true);
        item.row_span = resolvePlacementSpan(cstyle.grid_row);
        if (rs := rs_opt) {
            item.row_start = rs;
            if (re := re_opt) {
                if (re > rs) {
                    item.row_end = re;
                } else if (re < rs) {
                    item.row_start = re;
                    item.row_end = rs;
                } else {
                    item.row_end = rs + 1;
                }
            } else {
                item.row_end = rs + item.row_span;
            }
            item.row_span = item.row_end - item.row_start;
            item.has_row = true;
            if (item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (re := re_opt) {
            const span = item.row_span;
            item.row_start = if (re >= span) (re - span) else 0;
            item.row_end = item.row_start + span;
            item.has_row = true;
            if (item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (area := area_opt) {
            item.row_start = (area.row_start - 1) as usize;
            item.row_end = (area.row_end - 1) as usize;
            if (item.row_end <= item.row_start) {
                item.row_end = item.row_start + 1;
            }
            item.row_span = item.row_end - item.row_start;
            item.has_row = true;
            if (item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (item.row_span > num_rows) {
            num_rows = item.row_span;
        }

        oz_placements[item_count] = ItemOzPlacement{
            horizontal: Line<OriginZeroPlacement>{
                start: placementToOriginZero(cstyle.grid_column.start, explicit_cols, style.grid_template_column_names, areas_slice, true, false),
                end: placementToOriginZero(cstyle.grid_column.end, explicit_cols, style.grid_template_column_names, areas_slice, true, true),
            },
            vertical: Line<OriginZeroPlacement>{
                start: placementToOriginZero(cstyle.grid_row.start, explicit_rows, style.grid_template_row_names, areas_slice, false, false),
                end: placementToOriginZero(cstyle.grid_row.end, explicit_rows, style.grid_template_row_names, areas_slice, false, true),
            },
        };
        items[item_count] = item;
        item_count += 1;
        ci += 1;
    }

    const est = computeGridSizeEstimate(explicit_cols as u16, explicit_rows as u16, oz_placements[0..item_count]);
    if (est.columns.totalTracks() > num_cols) {
        num_cols = est.columns.totalTracks();
    }
    if (est.rows.totalTracks() > num_rows) {
        num_rows = est.rows.totalTracks();
    }
    if (item_count > 0 && num_cols == 0) {
        num_cols = 1;
    }
    if (item_count > 0 && num_rows == 0) {
        num_rows = 1;
    }

    // Auto-place remaining items
    const is_col_flow = style.grid_auto_flow.isColumn();
    const is_dense = style.grid_auto_flow.isDense();
    if (item_count > 0) {
        let max_cols = num_cols;
        let max_rows = num_rows;
        let k: usize = 0;
        while (k < item_count) {
            if (is_col_flow) {
                max_cols += items[k].col_span;
            } else {
                max_rows += items[k].row_span;
            }
            k += 1;
        }
        let occ = store.allocator.alloc(bool, max_cols * max_rows) catch return DetailedGridInfo{};
        defer store.allocator.free(occ);
        let oi: usize = 0;
        while (oi < occ.len) {
            occ[oi] = false;
            oi += 1;
        }
        k = 0;
        while (k < item_count) {
            if (items[k].has_col && items[k].has_row) {
                markRegion(occ, max_cols, items[k].col_start, items[k].row_start, items[k].col_span, items[k].row_span);
            }
            k += 1;
        }
        let cur_c: usize = 0;
        let cur_r: usize = 0;
        k = 0;
        while (k < item_count) {
            if (!items[k].has_col || !items[k].has_row) {
                if (is_dense) {
                    cur_c = 0;
                    cur_r = 0;
                }
                let placed = false;
                let r = if (items[k].has_row) items[k].row_start else cur_r;
                while (r + items[k].row_span <= max_rows && !placed) {
                    let c: usize = if (items[k].has_col) items[k].col_start else (if (r == cur_r) cur_c else 0);
                    const c_limit = if (items[k].has_col) (items[k].col_start + 1) else num_cols;
                    while (c + items[k].col_span <= c_limit) {
                        if (isRegionFree(occ, max_cols, max_rows, c, r, items[k].col_span, items[k].row_span)) {
                            items[k].col_start = c;
                            items[k].col_end = c + items[k].col_span;
                            items[k].row_start = r;
                            items[k].row_end = r + items[k].row_span;
                            items[k].has_col = true;
                            items[k].has_row = true;
                            markRegion(occ, max_cols, c, r, items[k].col_span, items[k].row_span);
                            if (items[k].col_end > num_cols) {
                                num_cols = items[k].col_end;
                            }
                            if (items[k].row_end > num_rows) {
                                num_rows = items[k].row_end;
                            }
                            cur_r = r;
                            cur_c = items[k].col_end;
                            if (cur_c >= num_cols) {
                                cur_c = 0;
                                cur_r += 1;
                            }
                            placed = true;
                            break;
                        }
                        c += 1;
                    }
                    if (items[k].has_row) {
                        break;
                    }
                    r += 1;
                }
            }
            k += 1;
        }
    }

    let col_tracks = store.allocator.alloc(GridTrack, num_cols) catch return DetailedGridInfo{};
    defer {
        if (col_tracks.len > 0) {
            store.allocator.free(col_tracks);
        }
    }
    let row_tracks = store.allocator.alloc(GridTrack, num_rows) catch return DetailedGridInfo{};
    defer {
        if (row_tracks.len > 0) {
            store.allocator.free(row_tracks);
        }
    }

    let t: usize = 0;
    while (t < num_cols) {
        if (t < exp_col_tracks.len) {
            col_tracks[t] = exp_col_tracks.tracks[t];
        } else {
            col_tracks[t] = initGridTrack(style.grid_auto_columns, inner_w, false);
        }
        t += 1;
    }
    t = 0;
    while (t < num_rows) {
        if (t < exp_row_tracks.len) {
            row_tracks[t] = exp_row_tracks.tracks[t];
        } else {
            row_tracks[t] = initGridTrack(style.grid_auto_rows, inner_h, false);
        }
        t += 1;
    }

    // Size intrinsic tracks minimally for DetailedGridInfo and run §11.6-§11.8
    let k: usize = 0;
    while (k < item_count) {
        const c0 = items[k].col_start;
        const r0 = items[k].row_start;
        if (items[k].col_span == 1 && c0 < num_cols && isIntrinsicTrack(col_tracks[c0].func)) {
            const m_h = items[k].margin.left + items[k].margin.right;
            let cw: f32 = 0.0;
            if (ew := items[k].exp_w) {
                cw = f32Max(items[k].pb_w, f32Clamp(ew, items[k].min_w, items[k].max_w)) + m_h;
            } else {
                const mout = compute_child(store, items[k].node, LayoutInput{
                    run_mode: .ComputeSize,
                    known_width: null,
                    known_height: items[k].exp_h,
                    parent_width: inner_w,
                    parent_height: inner_h,
                    avail_width: AvailableSpace.maxContent(),
                    avail_height: AvailableSpace.maxContent(),
                });
                cw = f32Max(items[k].pb_w, f32Clamp(mout.size.width, items[k].min_w, items[k].max_w)) + m_h;
            }
            if (cw > col_tracks[c0].base_size) {
                col_tracks[c0].base_size = cw;
            }
        }
        if (items[k].row_span == 1 && r0 < num_rows && isIntrinsicTrack(row_tracks[r0].func)) {
            const m_v = items[k].margin.top + items[k].margin.bottom;
            let ch: f32 = 0.0;
            if (eh := items[k].exp_h) {
                ch = f32Max(items[k].pb_h, f32Clamp(eh, items[k].min_h, items[k].max_h)) + m_v;
            } else {
                const mout = compute_child(store, items[k].node, LayoutInput{
                    run_mode: .ComputeSize,
                    known_width: items[k].exp_w,
                    known_height: null,
                    parent_width: inner_w,
                    parent_height: inner_h,
                    avail_width: AvailableSpace.maxContent(),
                    avail_height: AvailableSpace.maxContent(),
                });
                ch = f32Max(items[k].pb_h, f32Clamp(mout.size.height, items[k].min_h, items[k].max_h)) + m_v;
            }
            if (ch > row_tracks[r0].base_size) {
                row_tracks[r0].base_size = ch;
            }
        }
        k += 1;
    }

    const is_rtl = style.direction == .Rtl;
    const col_avail_s = if (iw := inner_w) AvailableSpace.definite(iw) else input.avail_width;
    const row_avail_s = if (ih := inner_h) AvailableSpace.definite(ih) else input.avail_height;
    const col_min_in: f32? = if (mnw := min_s.width) f32Max(0.0, mnw - inset_w) else null;
    const row_min_in: f32? = if (mnh := min_s.height) f32Max(0.0, mnh - inset_h) else null;
    const col_ac = justifyToAlignContent(style.justify_content);
    const row_ac = style.align_content orelse .Start;

    maximizeTracks(col_tracks, col_avail_s, col_gap);
    resolveFrTracks(col_tracks, inner_w, col_gap);
    stretchAutoTracks(col_tracks, col_min_in, inner_w, col_gap, col_ac);
    * = computeTrackOffsetsWithAlignment(col_tracks, col_gap, inner_w, col_ac, is_rtl);

    maximizeTracks(row_tracks, row_avail_s, row_gap);
    resolveFrTracks(row_tracks, inner_h, row_gap);
    stretchAutoTracks(row_tracks, row_min_in, inner_h, row_gap, row_ac);
    * = computeTrackOffsetsWithAlignment(row_tracks, row_gap, inner_h, row_ac, false);

    const origin_x = border.left + padding.left + (if (is_rtl) scrollbar.width else 0.0);
    const origin_y = border.top + padding.top;

    const final_col_pos_imp: u16 = if (num_cols > explicit_cols) ((num_cols - explicit_cols) as u16) else 0;
    const final_row_pos_imp: u16 = if (num_rows > explicit_rows) ((num_rows - explicit_rows) as u16) else 0;
    const final_col_counts = TrackCounts.fromRaw(est.columns.negative_implicit, explicit_cols as u16, final_col_pos_imp);
    const final_row_counts = TrackCounts.fromRaw(est.rows.negative_implicit, explicit_rows as u16, final_row_pos_imp);

    let detailed_items: []DetailedGridItemsInfo = [];
    if (item_count > 0) {
        let di = store.allocator.alloc(DetailedGridItemsInfo, item_count) catch [];
        let idx: usize = 0;
        while (idx < di.len) {
            di[idx] = DetailedGridItemsInfo.fromGridItem(items[idx]);
            idx += 1;
        }
        detailed_items = di;
    }

    return DetailedGridInfo{
        rows: DetailedGridTracksInfo.fromGridTracks(
            store.allocator,
            final_row_counts,
            row_tracks,
            origin_y,
            style.grid_template_row_names
        ),
        columns: DetailedGridTracksInfo.fromGridTracks(
            store.allocator,
            final_col_counts,
            col_tracks,
            origin_x,
            style.grid_template_column_names
        ),
        items: detailed_items,
        areas: parsed_areas.areas,
    };
}
