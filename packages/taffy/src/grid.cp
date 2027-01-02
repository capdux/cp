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

import { ManagedVec, OwnedBytes } from "cap:col";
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
    WritingMode,
    Overflow,
    Position,
    JustifyContent,
    AlignItems,
    AlignContent,
    TrackSizingKind,
    // The occupied cells of a single track, stored as a sorted list of disjoint intervals in
    // OriginZero line coordinates. Gaps between intervals are unoccupied. Touching intervals
    // with the same state are merged.
    TrackSizingFunction,
    GridPlacement,
    GridTemplateArea,
    NamedGridLine,
    GridAutoFlow,
    // The item's border style
    LengthPercentage,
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
    // Mark an area of the matrix as occupied, expanding the allocated space as necessary to accommodate the passed area.
    markHiddenSubtree,
} from "./store.cp";
import {
    AxisStaticPosition,
    OofCandidate,
    computeAbsoluteChild,
    computeAbsoluteChildWithOriginalArea,
} from "./oof.cp";
import {
    subgridAutoSpanFromLineNames,
    mergeSubgridNamedLines,
    resolveSubgridLine1Based,
    resolveSubgridNamedSpan1Based,
    clampSubgridPlacementAxis,
} from "./grid_named.cp";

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
// Out-of-flow candidates bubbled out of this item's subtree (anchors relative to the
// container's border box)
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
        // The item's max_size style
        // The item's padding style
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
    // The item's own align_content property (applies along the item's own block axis for content-baseline)
    align_content: AlignContent? = null;
    is_block_container: bool = false;
    // Writing mode, replaced status, and baseline containment of the grid item
    writing_mode: WritingMode = .HorizontalTb;
    is_replaced: bool = false;
    suppresses_baseline: bool = false;
    // The item's first baseline (horizontal), measured from the top of its border box. Set from the item's
    // intrinsic layout when resolving baseline alignment during track sizing, then from its final layout.
    baseline: f32 = 0.0;
    // The item's last baseline (horizontal), measured from the top of its border box.
    last_baseline_y: f32 = 0.0;
    has_real_baseline_y: bool = false;
    measured_h: f32 = 0.0;
    has_baseline_measured: bool = false;
    row_baseline_participates: bool = false;
    row_baseline_is_last: bool = false;
    row_baseline_is_content: bool = false;
    row_baseline_track: usize = 0;
    // The item's vertical baseline (physical X), measured from the left of its border box.
    baseline_x: f32 = 0.0;
    measured_w: f32 = 0.0;
    has_col_baseline_measured: bool = false;
    has_real_baseline_x: bool = false;
    col_baseline_participates: bool = false;
    col_baseline_is_last: bool = false;
    col_baseline_is_content: bool = false;
    col_baseline_align_right: bool = false;
    col_baseline_margin_right: bool = false;
    col_baseline_track: usize = 0;
    crosses_flex_col: bool = false;
    crosses_intrinsic_col: bool = false;
    crosses_flex_row: bool = false;
    // Whether the item crosses a intrinsic row
    crosses_intrinsic_row: bool = false;
    // CSS Grid Level 2 Subgrid metadata
    subgrid_cols: bool = false;
    subgrid_rows: bool = false;
    subgrid_flip_col: bool = false;
    subgrid_flip_row: bool = false;
    is_virtual_subgrid: bool = false;
    is_edge_strut: bool = false;
    skip_col_sizing: bool = false;
    skip_row_sizing: bool = false;
    standalone_area_w: f32? = null;
    standalone_area_h: f32? = null;
    owner_subgrid_item_idx: usize = 0;
    owner_subgrid_node: NodeId = 0;
    local_col_start: usize = 0;
    local_col_end: usize = 1;
    local_row_start: usize = 0;
    local_row_end: usize = 1;
}

// Internal sizing information for a single grid track (row/column)
// Gutters between tracks are sized similarly to actual tracks, so they
// are also represented by this struct
struct GridTrack {
    // The maximum track sizing function of the track
    func: TrackSizingFunction = TrackSizingFunction.auto();
    // The size (width/height as applicable) of the track
    base_size: f32 = 0.0;
    // A temporary scratch value when sizing tracks
    // Note: can be infinity
    // Similar to the spanned_track_limit, but excludes FitContent arguments from the limit.
    // Used to clamp the automatic minimum contributions of an item
    growth_limit: f32 = INF_TRACK;
    planned_base_increase: f32 = 0.0;
    planned_limit_increase: f32 = 0.0;
    // A temporary scratch value when "distributing space" to avoid clobbering planned increase variable
    // A temporary scratch value when "distributing space"
    // See: https://www.w3.org/TR/css3-grid-layout/#infinitely-growable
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
    infinitely_growable: bool = false;

    // Returns the track's growth limit, capped by its `fit-content()` limit (if any)
    fn fitContentLimitedGrowthLimit(): f32 {
        // Returns the resolved `fit-content()` limit of the track (infinity if the track is not `fit-content()`)
        if (lim := _.fit_content_limit) {
            return f32Min(_.growth_limit, lim);
        }
        return _.growth_limit;
    }
}

struct ExpandedTracks {
    tracks: ManagedVec<GridTrack>;
    len: usize = 0;

    fn deinit(*_) {
        _.tracks.deinit();
    }
}

struct RowSpanContrib {
    r0: usize = 0;
    r1: usize = 0;
    auto_min: f32 = 0.0;
    min_c: f32 = 0.0;
    max_c: f32 = 0.0;
    is_scroll: bool = false;
}

// Simple pass-through function to `LayoutPartialTreeExt::calc`
// If the item is a compressible replaced element, and has a definite preferred size or maximum size in the
// relevant axis, the size suggestion is capped by those sizes; for this purpose, any indefinite percentages
// in these sizes are resolved against zero (and considered definite).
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
    // Mark a GridTrack as collapsed. Also sets both of the track's sizing functions
    // to fixed zero-sized sizing functions.
    return null;
}

// it is not a scroll container (handled above)
// it spans at least one track in that axis whose min track sizing function is auto
// Retrieve the item's minimum contribution from the cache or compute it using the provided parameters
// The minimum track sizing function of the track
// Create new GridTrack representing an actual track (not a gutter)
// Returns the track's flex factor if it is a flex track, else 0.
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

// The grid container's resolved box, size constraints, alignment styles and available space,
// computed once from the container's style and the layout inputs before the grid is laid out
// Whether a track:
//   - has an Auto MIN track sizing function
//   - Does not have a MinContent MAX track sizing function
//
// The latter condition was added in order to match Chrome. But I believe it is due to the provision
// under minmax here https://www.w3.org/TR/css-grid-1/#track-sizes which states that:
//
//    "If the max is less than the min, then the max will be floored by the min (essentially yielding minmax(min, min))"
// 6. For max-content maximums: Lastly continue to increase the growth limit of tracks with a max track sizing function of max-content
// by distributing extra space as needed to account for these items' max-content contributions. However, limit the growth of any
// fit-content() tracks by their fit-content() argument.
// Whether a GridTrack represents an actual track or a gutter.
fn initGridTrack(tf: TrackSizingFunction, container_inner: f32?, is_auto_fit: bool): GridTrack {
    let base: f32 = 0.0;
    let limit: f32 = INF_TRACK;
    let fc_limit: f32? = null;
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
        .FitContentPx => {
            fc_limit = f32Max(0.0, tf.value);
        }
        .FitContentPercent => {
            if (ci := container_inner) {
                fc_limit = f32Max(0.0, ci * tf.value);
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
        fit_content_limit: fc_limit,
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
// If a track is a flexible track, then it has flexible max track sizing function
// It cannot also have an intrinsic max track sizing function, so these steps do not apply.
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
        // The container's content-box size, if definite
        // ...treating each track as its max track sizing function if that is definite or as its minimum track sizing function
        // otherwise, flooring the max track sizing function by the min track sizing function if both are definite
        // Compute the amount of space that a single repetition of the repeated track list takes
        // We special case the first repetition here because the number of gaps in the first repetition
        // depends on the number of non-repeating tracks in the template
        // If a single repetition already overflows the container then we return 1 as the repetition count
        // (the number of repetitions is floored at 1)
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
    // If the container size is a preferred or maximum size:
    //   Then we return the maximum number of repetitions that fit into the container without overflowing.
    // If the container size is a minimum size:
    //   - Then we return the minimum number of repetitions required to overflow the size.
    //
    // In all cases we add the additional repetition that was already accounted for in the special-case computation above
    // Note: as-casts from f32 to u32 saturate, so a huge or infinite number of repetitions
    // (e.g. due to zero-sized tracks) resolves to u32::MAX and is clamped below
    // Clamp the number of repetitions based on the auto-repeat's insertion point so that tracks
    // before it are preserved and tracks after it are truncated in source order.
    // https://www.w3.org/TR/css-grid-1/#overlarge-grids
    return 0.0;
}

fn resolveAutoRepeatConstraint(
    inner_size: f32?,
    // The container's border-box min size, if definite
    // The item's size style
    // The item's min_size style
    // A definite preferred size is clamped by the minimum and maximum sizes. For a replaced element (but
    // not a form control), an indefinite percentage maximum size is resolved against zero. The spec also
    // applies this to form controls (https://drafts.csswg.org/css-sizing-3/#min-content-zero) but no
    // browser does (https://github.com/w3c/csswg-drafts/issues/6348).
    min_size: f32?,
    // The container's border-box max size, if definite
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
                    // If there are any repetitions that contains no tracks, then the whole definition should be considered invalid
                    // and we default to no explicit tracks
                    non_auto_sum += autoRepeatTrackDefiniteValue(tf.repeat_tracks[j], avail_inner) * (reps as f32);
                    j += 1;
                }
                // If there are no repetitions, then the number of explicit tracks is simply equal to the lengths of the track definition
                // vector (as each item in the Vec represents one track).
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

    // If the template is invalid because it contains multiple auto-repetition definitions or it combines an auto-repetition
    // definition with non-fixed-size track sizing functions, then disregard it entirely and default to zero explicit tracks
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
    // If template contains no tracks, then there are trivially zero explicit tracks
    // Compute that number of track generated by single track definition and repetitions with a fixed repetition count
    // (clamping to the maximum track limit to prevent arithmetic overflow)
    const first_track_total: usize = non_auto_count + rep_len;
    const first_gap_count: usize = if (first_track_total > 0) (first_track_total - 1) else 0;
    const first_rep_used = non_auto_sum + rep_sum + (first_gap_count as f32) * gap;

    let count: usize = 1;
    if (first_rep_used > avail) {
        count = 1;
    } else {
        // Determine the number of repetitions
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
    let out = ManagedVec<GridTrack>.init(allocator);
    if (template.len == 0) {
        return ExpandedTracks{ tracks: out, len: 0 };
    }

    let i: usize = 0;
    while (i < template.len) {
        const tf = template[i];
        if (tf.kind == .RepeatCount) {
            const reps: usize = if (tf.repeat_count > 0) (tf.repeat_count as usize) else 1;
            let r: usize = 0;
            while (r < reps) {
                if (tf.repeat_tracks.len > 0) {
                    let j: usize = 0;
                    while (j < tf.repeat_tracks.len) {
                        out.push(initGridTrack(tf.repeat_tracks[j], container_inner, false)) catch break;
                        j += 1;
                    }
                } else {
                    out.push(initGridTrack(tf.inlineRepeatedTrack(), container_inner, false)) catch break;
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
                        out.push(initGridTrack(tf.repeat_tracks[j], container_inner, is_fit)) catch break;
                        j += 1;
                    }
                } else {
                    out.push(initGridTrack(tf.inlineRepeatedTrack(), container_inner, is_fit)) catch break;
                }
                r += 1;
            }
        } else {
            out.push(initGridTrack(tf, container_inner, false)) catch break;
        }
        i += 1;
    }

    const total = out.items.len;
    return ExpandedTracks{ tracks: out, len: total };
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

// The occupancy state of a single grid cell
// The occupancy state of every cell within this interval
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
    areas_vec: ManagedVec<GridTemplateArea> = ManagedVec<GridTemplateArea>.init(std.heap.page_allocator);
    areas: []GridTemplateArea = [];
    len: usize = 0;
    row_count: usize = 0;
    col_count: usize = 0;

    fn deinit(*_) {
        _.areas_vec.deinit();
        _.areas = [];
        _.len = 0;
    }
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
    let parsed = parseGridTemplateAreasDetailed(allocator, area_rows);
    if (parsed.len == 0) {
        parsed.deinit();
        return [];
    }
    return parsed.areas_vec.toOwnedSlice() catch [];
}

fn parseGridTemplateAreasDetailed(allocator: std.mem.Allocator, area_rows: []const string): ParsedTemplateAreas {
    if (area_rows.len == 0) {
        return ParsedTemplateAreas{
            areas_vec: ManagedVec<GridTemplateArea>.init(allocator),
        };
    }
    // Count upper bound of tokens across all rows
    let cap: usize = 16;
    let ri: usize = 0;
    while (ri < area_rows.len) {
        cap += area_rows[ri].len / 2 + 1;
        ri += 1;
    }
    let areas_vec = ManagedVec<GridTemplateArea>.init(allocator);
    areas_vec.reserve(cap) catch return ParsedTemplateAreas{
        areas_vec: ManagedVec<GridTemplateArea>.init(allocator),
    };
    areas_vec.len = cap;
    areas_vec.items = areas_vec.buf[0..cap];
    let buf = areas_vec.items;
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

    areas_vec.truncate(len);
    return ParsedTemplateAreas{
        areas_vec: areas_vec,
        areas: areas_vec.items,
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
        if (strEq(areas[i].name, area_name) && areas[i].column_start >= 1 && areas[i].row_start >= 1) {
            return areas[i];
        }
        i += 1;
    }
    return null;
}

/// Looks up a named grid area valid on a single axis (`is_col=true` for columns, `false` for rows),
/// supporting subgrid per-axis inherited areas where only one axis overlaps (e.g. `row_start == 0`).
fn findNamedAreaForAxis(areas: []const GridTemplateArea, area_name: string, is_col: bool): GridTemplateArea? {
    if (area_name.len == 0) {
        return null;
    }
    let i: usize = 0;
    while (i < areas.len) {
        if (strEq(areas[i].name, area_name)) {
            const valid = if (is_col)
                (areas[i].column_start >= 1 && areas[i].column_end > areas[i].column_start)
            else
                (areas[i].row_start >= 1 && areas[i].row_end > areas[i].row_start);
            if (valid) {
                return areas[i];
            }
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
    // CSS Grid §8.3: for bare `<custom-ident>` (`nth == 0 || nth == 1` without `-start`/`-end`),
    // prioritize `<ident>-start` (start) / `<ident>-end` (end) from explicit named lines & areas
    // before falling back to literal `<ident>` lines.
    const is_edge_suffixed = (name.len > 6 && strEq(name[name.len - 6 ..], "-start"))
        || (name.len > 4 && strEq(name[name.len - 4 ..], "-end"));
    if (!is_edge_suffixed && (nth == 0 || nth == 1)) {
        const want_suffix: string = if (is_end) "-end" else "-start";
        let best_edge: usize? = null;
        let ei: usize = 0;
        while (ei < named_lines.len) : (ei += 1) {
            if (named_lines[ei].line >= 1 && strMatchesWithSuffix(named_lines[ei].name, name, want_suffix)) {
                const ln = (named_lines[ei].line - 1) as usize;
                if (be := best_edge) {
                    if (ln < be) best_edge = ln;
                } else {
                    best_edge = ln;
                }
            }
        }
        ei = 0;
        while (ei < areas.len) : (ei += 1) {
            if (strEq(name, areas[ei].name)) {
                const raw_s: u16 = if (is_col) areas[ei].column_start else areas[ei].row_start;
                const raw_e: u16 = if (is_col) areas[ei].column_end else areas[ei].row_end;
                if (raw_s >= 1 && raw_e >= 1) {
                    const ln: usize = if (is_end) ((raw_e - 1) as usize) else ((raw_s - 1) as usize);
                    if (be := best_edge) {
                        if (ln < be) best_edge = ln;
                    } else {
                        best_edge = ln;
                    }
                }
            }
        }
        if (be := best_edge) {
            return be;
        }
    }

    let matches_buf: [256]usize = undefined;
    let mlen: usize = 0;
    let overflow_count: usize = 0;

    // 1. Explicit named grid lines (deduplicated by 0-based line index)
    let i: usize = 0;
    while (i < named_lines.len) {
        if (strEq(named_lines[i].name, name) && named_lines[i].line >= 1) {
            const ln = (named_lines[i].line - 1) as usize;
            let dup = false;
            let k: usize = 0;
            while (k < mlen) : (k += 1) {
                if (matches_buf[k] == ln) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                if (mlen < 256) {
                    matches_buf[mlen] = ln;
                    mlen += 1;
                } else {
                    overflow_count += 1;
                }
            }
        }
        i += 1;
    }

    // 2. Implicit <area>-start / <area>-end from grid-template-areas
    if (is_edge_suffixed) {
        i = 0;
        while (i < areas.len) {
            const raw_s: u16 = if (is_col) areas[i].column_start else areas[i].row_start;
            const raw_e: u16 = if (is_col) areas[i].column_end else areas[i].row_end;
            if (raw_s < 1 || raw_e < 1) {
                i += 1;
                continue;
            }
            const a_start: usize = (raw_s - 1) as usize;
            const a_end: usize = (raw_e - 1) as usize;
            let cand_opt: usize? = null;
            if (strMatchesWithSuffix(name, areas[i].name, "-start")) {
                cand_opt = a_start;
            } else if (strMatchesWithSuffix(name, areas[i].name, "-end")) {
                cand_opt = a_end;
            }
            if (ln := cand_opt) {
                let dup = false;
                let k: usize = 0;
                while (k < mlen) : (k += 1) {
                    if (matches_buf[k] == ln) {
                        dup = true;
                        break;
                    }
                }
                if (!dup && mlen < 256) {
                    matches_buf[mlen] = ln;
                    mlen += 1;
                }
            }
            i += 1;
        }
    }

    const total_m = mlen + overflow_count;
    if (total_m == 0) {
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
        return matches_buf[mlen - 1] + (idx - (total_m - 1));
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

    // Collect all unique candidate lines strictly greater than start_line
    let cands: [256]usize = undefined;
    let clen: usize = 0;
    let i: usize = 0;
    while (i < named_lines.len) {
        if (strEq(named_lines[i].name, p.name) && named_lines[i].line >= 1) {
            const l = (named_lines[i].line - 1) as usize;
            if (l > start_line) {
                let dup = false;
                let dk: usize = 0;
                while (dk < clen) : (dk += 1) {
                    if (cands[dk] == l) {
                        dup = true;
                        break;
                    }
                }
                if (!dup && clen < 256) {
                    cands[clen] = l;
                    clen += 1;
                }
            }
        }
        i += 1;
    }
    i = 0;
    while (i < areas.len) {
        const raw_s: u16 = if (is_col) areas[i].column_start else areas[i].row_start;
        const raw_e: u16 = if (is_col) areas[i].column_end else areas[i].row_end;
        if (raw_s < 1 || raw_e < 1) {
            i += 1;
            continue;
        }
        const a_start: usize = (raw_s - 1) as usize;
        const a_end: usize = (raw_e - 1) as usize;
        let cand_l: usize? = null;
        if (strMatchesWithSuffix(p.name, areas[i].name, "-start") && a_start > start_line) {
            cand_l = a_start;
        } else if (strMatchesWithSuffix(p.name, areas[i].name, "-end") && a_end > start_line) {
            cand_l = a_end;
        }
        if (l := cand_l) {
            let dup = false;
            let dk: usize = 0;
            while (dk < clen) : (dk += 1) {
                if (cands[dk] == l) {
                    dup = true;
                    break;
                }
            }
            if (!dup && clen < 256) {
                cands[clen] = l;
                clen += 1;
            }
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
// Conversion functions between OriginZero coordinates and CellOccupancyMatrix track indexes
pub struct TrackCounts {
    // The number of track in the implicit grid before the explicit grid
    negative_implicit: u16 = 0;
    // The number of tracks in the explicit grid
    explicit: u16 = 0;
    // The number of tracks in the implicit grid after the explicit grid
    positive_implicit: u16 = 0;

    // Create a TrackCounts instance from raw track count numbers
    static fn fromRaw(neg: u16, exp: u16, pos: u16): TrackCounts {
        // OriginZero grid line cannot be more than the number of positive grid lines
        return TrackCounts{
            negative_implicit: neg,
            explicit: exp,
            positive_implicit: pos,
        };
    }

    // Count the total number of tracks in the axis
    fn totalTracks(): usize {
        return (_.negative_implicit as usize) + (_.explicit as usize) + (_.positive_implicit as usize);
    }

    fn ozLineToTrackIndex(oz_line: i16): usize? {
        // Converts a grid line in OriginZero coordinates into the track immediately
        // following that grid line as an index into the CellOccupancyMatrix.
        // Converts a track as an index into the CellOccupancyMatrix into the grid line immediately
        // preceding that track in OriginZero coordinates.
        const neg_i32 = _.negative_implicit as i32;
        // Converts start and end grid lines in OriginZero coordinates into a range of tracks
        // as indexes into the CellOccupancyMatrix
        // Converts a range of tracks as indexes into the CellOccupancyMatrix into
        // start and end grid lines in OriginZero coordinates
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
        // The sorted, disjoint list of occupied intervals within the track
        // The furthest end line of an auto-placed item starting in this secondary-axis track
        // Advances the sparse placement cursor to at least `primary_end`.
        // The secondary-axis track must already exist in the matrix.
        return OriginZeroPlacement{ kind: .Auto, value: 0 };
    }

    // Add and Sub with u16
    static fn line(idx: i16): OriginZeroPlacement {
        // Given a span of tracks in `axis` (in OriginZero coordinates), returns the next search
        // position past all non-empty tracks within the span, or `None` if all tracks within the
        // span are entirely unoccupied. Used to place items which span every track in the other
        // axis (such items can only fit in a stripe of entirely unoccupied tracks).
        // Add and Sub with Self
        return OriginZeroPlacement{ kind: .Line, value: idx };
    }

    // The number of tracks between the start and end lines
    // Returns the number of tracks that this item spans in the specified axis
    static fn span(count: u16): OriginZeroPlacement {
        // A trait for the different coordinates used to define grid lines.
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
        // The sparse placement cursor for items starting in the given secondary-axis track.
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
    // Returns the track counts of this CellOccunpancyMatrix in the relevant axis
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
// Resolves an indefinite span starting at `position`.
pub fn resolveIndefiniteGridSpan(position: i16, span: u16): Line<i16> {
    const pos32 = position as i32;
    const span32 = span as i32;
    // A grid item's `grid-row`/`grid-column` styles with named lines resolved, in origin-zero coordinates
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
        // Create an `OriginZeroLine`, clamping the line into the limited grid `[-MAX_GRID_TRACKS, MAX_GRID_TRACKS]`
        .Line => {
            if (p.value > 0) {
                // Convert into OriginZero coordinates using the specified explicit track count.
                //
                // The result is clamped into the limited grid `[-MAX_GRID_TRACKS, MAX_GRID_TRACKS]`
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
// Iterate over the children's `grid-row`/`grid-column` styles (named lines resolved), producing an estimate of the
// min and max grid *lines* along with the span of each item
//
// Min and max grid lines are returned in origin-zero coordinates)
// The span is measured in tracks spanned
// Clamp a placement into the limited grid, preserving a span of at least 1 track.
// Items placed outside of the limited grid are clamped into it.
//
// See: <https://www.w3.org/TR/css-grid-1/#overlarge-grids>
fn childMinLineMaxLineSpan(oz_line: Line<OriginZeroPlacement>): ChildLineEstimate {
    // 8.3.1. Grid Placement Conflict Handling
    // A. If the placement for a grid item contains two lines, and the start line is further end-ward than the end line, swap the two lines.
    // B. If the start line is equal to the end line, remove the end line.
    // C. If the placement contains two spans, remove the one contributed by the end grid-placement property.
    // D. If the placement contains only a span for a named line, replace it with a span of 1.
    // Only spans or autos
    // We ignore spans here by returning 0 which never effect the estimate as these are accounted for separately
    // Only spans or autos
    // We ignore spans here by returning 0 which never effect the estimate as these are accounted for separately
    // Calculate span only for indefinitely placed items as we don't need for other items (whose required space will
    // be taken into account by min and max)
    const s = oz_line.start;
    // Both tracks specified
    // See rules A and B above
    // Both tracks specified
    // See rules A and B above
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

    // Start track specified
    // Start track specified
    return ChildLineEstimate{
        // End track specified
        // An auto start with a definite end resolves to a span of 1 ending at that line
        // End track specified
        // Clamp the min and max lines into the limited grid so that the estimated implicit track counts
        // stay within the maximum track limit (https://www.w3.org/TR/css-grid-1/#overlarge-grids).
        // This matches the clamping of the actual item placements performed during placement.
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
        // Note: that the children reference the lines in between (and around) the tracks not tracks themselves,
        // and thus we must subtract 1 to get an accurate estimate of the number of tracks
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

    // Iterate over children, producing an estimate of the min and max grid lines (in origin-zero coordinates where)
    // along with the span of each item
    // Compute *track* count estimates for each axis from:
    //   - The explicit track counts
    //   - The origin-zero coordinate min and max grid line variables
    const neg_col = impliedNegativeImplicitTracks(col_min);
    let pos_col = impliedPositiveImplicitTracks(col_max, explicit_col_count);
    const neg_row = impliedNegativeImplicitTracks(row_min);
    // In each axis, adjust positive track estimate if any items have a span that does not fit within
    // the total number of tracks in the estimate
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
    if (func.kind == .Fr || func.kind == .FitContentPx || func.kind == .FitContentPercent) {
        return .Auto;
    }
    return func.kind;
}

fn trackMaxKind(func: TrackSizingFunction): TrackSizingKind {
    if (func.kind == .MinMax) {
        return func.max_kind;
    }
    if (func.kind == .FitContentPx || func.kind == .FitContentPercent) {
        return .MaxContent;
    }
    return func.kind;
}

// When accommodating minimum contributions or accommodating min-content contributions:
//   - any affected track that happens to also have an intrinsic max track sizing function;
// When accommodating max-content contributions:
//   - any affected track that happens to also have a max-content max track sizing function
// Returns true if the track has an intrinsic min and or max sizing function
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

// If any of the tracks spanned by the item have a MaxContent min track sizing function then
// distribute space only to those tracks. Otherwise distribute space to tracks with an Auto min
// track sizing function.
//
// Note: this prioritisation of MaxContent over Auto is not mentioned in the spec (which suggests that
// we ought to distribute space evenly between MaxContent and Auto tracks). But it is implemented like
// this in both Chrome and Firefox (and it does have a certain logic to it), so we implement it too for
// compatibility.
//
// See: https://www.w3.org/TR/css-grid-1/#track-size-max-content-min
// In all cases, continue to increase the base size of tracks with a min track sizing function of max-content by distributing
// extra space as needed to account for these items' max-content contributions.
fn isMaxContentMinTrack(func: TrackSizingFunction): bool {
    // Whether a track has a MaxContent min track sizing function
    // Whether the track is a full track, a gutter, or a placeholder that has not yet been initialised
    // GridTrack constructor with all configuration parameters for the other constructors exposed
    // Returns true if the track is flexible (has a Flex MaxTrackSizingFunction), else false.
    return trackMinKind(func) == .MaxContent;
}

// 5. For intrinsic maximums: Next increase the growth limit of tracks with an intrinsic max track sizing function by
// distributing extra space as needed to account for these items' min-content contributions.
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
    if ((track.func.kind == .FitContentPx || track.func.kind == .FitContentPercent) && track.fit_content_limit != null) {
        return true;
    }
    return track.func.kind == .MinMax
        // Track is an actual track
        && track.func.min_kind == .Auto
        // For an item spanning multiple tracks, the upper limit used to calculate its limited min-/max-content contribution is the
        // sum of the fixed max track sizing functions of any tracks it spans, and is applied if it only spans such tracks.
        && track.growth_limit < INF_TRACK * 0.5;
}

fn isIntrinsicTrack(func: TrackSizingFunction): bool {
    if (func.kind == .Auto || func.kind == .MinContent || func.kind == .MaxContent || func.kind == .FitContentPx || func.kind == .FitContentPercent) {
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

/// Resolves a grid item's horizontal baseline (physical Y, measured from border-box top edge).
/// Per CSS Box Alignment §9.1, orthogonal (vertical writing-mode) items, replaced elements,
/// scroll containers, and layout-contained boxes synthesize their horizontal baseline at
/// the border-box bottom (under) edge (`height`).
pub fn gridChildBaselineY(
    first_bl: f32?,
    last_bl: f32?,
    height: f32,
    overflow_y: Overflow,
    writing_mode: WritingMode,
    is_replaced: bool,
    suppresses_baseline: bool,
    is_last: bool
): f32 {
    if (suppresses_baseline || is_replaced || overflow_y != .Visible || writing_mode.isVertical()) {
        return height;
    }
    if (is_last) {
        return last_bl orelse (first_bl orelse height);
    }
    return first_bl orelse height;
}

/// Returns true if the grid item supplies a real (non-synthesized) horizontal baseline.
pub fn gridChildHasRealBaselineY(
    first_bl: f32?,
    last_bl: f32?,
    overflow_y: Overflow,
    writing_mode: WritingMode,
    is_replaced: bool,
    suppresses_baseline: bool,
    is_last: bool
): bool {
    if (suppresses_baseline || is_replaced || overflow_y != .Visible || writing_mode.isVertical()) {
        return false;
    }
    if (is_last) {
        return last_bl != null || first_bl != null;
    }
    return first_bl != null;
}

/// Resolves a grid item's vertical baseline (physical X, measured from border-box left edge).
/// Per CSS Box Alignment §9.1 & CSS Writing Modes §4.2, orthogonal (`horizontal-tb`) items,
/// replaced elements, scroll containers, and layout-contained boxes synthesize their vertical
/// baseline at the border-box line-under edge, which is physical left (`0.0`) for both
/// `vertical-lr` and `vertical-rl`.
pub fn gridChildBaselineX(
    first_bl: f32?,
    last_bl: f32?,
    width: f32,
    overflow_x: Overflow,
    writing_mode: WritingMode,
    is_replaced: bool,
    suppresses_baseline: bool,
    is_last: bool
): f32 {
    * = width;
    if (suppresses_baseline || is_replaced || overflow_x != .Visible || !writing_mode.isVertical()) {
        return 0.0;
    }
    if (is_last) {
        return last_bl orelse (first_bl orelse 0.0);
    }
    return first_bl orelse 0.0;
}

/// Returns true if the grid item supplies a real (non-synthesized) vertical baseline.
pub fn gridChildHasRealBaselineX(
    first_bl: f32?,
    last_bl: f32?,
    overflow_x: Overflow,
    writing_mode: WritingMode,
    is_replaced: bool,
    suppresses_baseline: bool,
    is_last: bool
): bool {
    if (suppresses_baseline || is_replaced || overflow_x != .Visible || !writing_mode.isVertical()) {
        return false;
    }
    if (is_last) {
        return last_bl != null || first_bl != null;
    }
    return first_bl != null;
}

/// Determines which physical horizontal edge (right = true, left = false) a grid item's
/// column-axis (`justify-self: baseline | last baseline`) baseline sharing group aligns against.
/// Per CSS Box Alignment §9.2, items share a baseline-sharing group iff they align to the same
/// physical side of the same track.
pub fn gridItemXBaselineAlignsRight(
    item_wm: WritingMode,
    grid_wm: WritingMode,
    grid_dir: Direction,
    is_last: bool
): bool {
    if (item_wm == .VerticalRl) {
        return !is_last;
    }
    if (item_wm == .VerticalLr) {
        return is_last;
    }
    const grid_x_is_rtl = (grid_wm == .VerticalRl) || (grid_wm == .HorizontalTb && grid_dir == .Rtl);
    return if (grid_x_is_rtl) !is_last else is_last;
}

/// Determines which physical horizontal margin edge (right = true, left = false) contributes
/// to a column-axis baseline metric, based on the grid container's alignment side.
pub fn gridXBaselineMarginIsRight(
    grid_wm: WritingMode,
    grid_dir: Direction,
    is_last: bool
): bool {
    const grid_x_is_rtl = (grid_wm == .VerticalRl) || (grid_wm == .HorizontalTb && grid_dir == .Rtl);
    return if (grid_x_is_rtl) !is_last else is_last;
}

fn spanHasDefiniteTracks(tracks: []const GridTrack, start_t: usize, end_t: usize, container_inner: f32?): bool {
    let t = start_t;
    while (t < end_t && t < tracks.len) {
        if (!tracks[t].is_collapsed) {
            const f = tracks[t].func;
            if (f.isFlexible()
                || isFitContentLikeTrack(tracks[t])
                || isIntrinsicMinTrack(f, container_inner)
                || isIntrinsicMaxTrack(f, container_inner))
            {
                return false;
            }
        }
        t += 1;
    }
    return true;
}

/// Computes the exact definite size of a track span `[start_t, end_t)` (including intervening gaps)
/// when every non-collapsed track in the span already has a uniquely determined size (fixed length,
/// resolved percentage, equal definite min/max, or inherited finalized subgrid track).
/// Returns `null` if any non-collapsed track in the span is intrinsic, flexible, fit-content, or
/// still has an unresolved `base_size != growth_limit` range.
fn definiteTrackSpanSize(
    tracks: []const GridTrack,
    start_t: usize,
    end_t: usize,
    gap: f32,
    container_inner: f32?,
    is_subgrid_inherited: bool
): f32? {
    if (tracks.len == 0 || start_t >= tracks.len) {
        return null;
    }
    const clamped_end = if (end_t > tracks.len) tracks.len else end_t;
    if (clamped_end <= start_t) {
        return null;
    }
    if (is_subgrid_inherited) {
        const b = spanAreaBounds(tracks, start_t, clamped_end);
        return f32Max(0.0, b.end - b.start);
    }
    let sum: f32 = 0.0;
    let active: usize = 0;
    let t = start_t;
    while (t < clamped_end) : (t += 1) {
        if (!tracks[t].is_collapsed) {
            const tr = tracks[t];
            if (tr.growth_limit >= INF_TRACK * 0.5) {
                return null;
            }
            const f = tr.func;
            if (f.isFlexible()
                || isFitContentLikeTrack(tr)
                || isIntrinsicMinTrack(f, container_inner)
                || isIntrinsicMaxTrack(f, container_inner))
            {
                return null;
            }
            if (@abs(tr.growth_limit - tr.base_size) > 0.0001) {
                return null;
            }
            sum += tr.base_size;
            active += 1;
        }
    }
    if (active > 1) {
        const active_gaps: usize = active - 1;
        sum += gap * (active_gaps as f32);
    }
    return f32Max(0.0, sum);
}

struct TrackBaselineGroup {
    first_max: f32 = 0.0;
    first_has: bool = false;
    first_count: usize = 0;
    last_max: f32 = 0.0;
    last_has: bool = false;
    last_count: usize = 0;
    fin_first_max: f32 = 0.0;
    fin_first_seen: bool = false;
    fin_last_max: f32 = 0.0;
    fin_last_seen: bool = false;
}

struct GridItemFinalMetrics {
    w: f32 = 0.0;
    h: f32 = 0.0;
    cw: f32 = 0.0;
    ch: f32 = 0.0;
    fb_y: f32 = 0.0;
    lb_y: f32 = 0.0;
    bl_x: f32 = 0.0;
    fb_x: f32 = 0.0;
    lb_x: f32 = 0.0;
}

fn itemColBaselineShim(
    item: GridItem,
    col_groups: []const TrackBaselineGroup
): f32 {
    if (!item.col_baseline_participates) {
        return 0.0;
    }
    const ti = item.col_baseline_track;
    if (ti >= col_groups.len) {
        return 0.0;
    }
    const bl_margin = if (item.col_baseline_margin_right) item.margin.right else item.margin.left;
    if (item.col_baseline_align_right) {
        if (col_groups[ti].last_has) {
            const metric = bl_margin + f32Max(0.0, item.measured_w - item.baseline_x);
            return f32Max(0.0, col_groups[ti].last_max - metric);
        }
        return 0.0;
    }
    if (col_groups[ti].first_has) {
        const metric = bl_margin + item.baseline_x;
        return f32Max(0.0, col_groups[ti].first_max - metric);
    }
    return 0.0;
}

fn itemRowBaselineShim(
    item: GridItem,
    row_groups: []const TrackBaselineGroup
): f32 {
    if (!item.row_baseline_participates) {
        return 0.0;
    }
    const rt = item.row_baseline_track;
    if (rt >= row_groups.len) {
        return 0.0;
    }
    if (item.row_baseline_is_last) {
        if (row_groups[rt].last_has) {
            const descent = item.margin.bottom + f32Max(0.0, item.measured_h - item.last_baseline_y);
            return f32Max(0.0, row_groups[rt].last_max - descent);
        }
        return 0.0;
    }
    if (row_groups[rt].first_has) {
        const ascent = item.margin.top + item.baseline;
        return f32Max(0.0, row_groups[rt].first_max - ascent);
    }
    return 0.0;
}

// Determines whether a grid area specified by the bounding grid lines in OriginZero coordinates
// is entirely unnocupied. Returns true if all grid cells within the grid area are unnocupied, else false.
// Checks the specified area for occupied cells (`primary_span` and `secondary_span` are
// bounding grid lines in OriginZero coordinates). Returns `None` if the area is entirely
// unoccupied. Otherwise returns the next search position (in OriginZero coordinates, along
// `primary_axis`) that is not guaranteed to collide with the occupied cells found in the
// area. This allows the auto-placement search cursor to jump past collisions rather than
// advancing one track at a time.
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
    // Out of bounds cells are considered unoccupied, so clamp the secondary range to the
    // tracks which actually exist
    return Line<f32>{ start: min_start, end: f32Max(min_start, max_end) };
}

fn flushPlannedBaseIncreases(tracks: *[]GridTrack) {
    let t: usize = 0;
    while (t < tracks.len) {
        if (tracks[t].planned_base_increase > 0.0) {
            // Add any planned base size increases to the base size after a round of distributing space to base sizes
            // Reset the planed base size increase to zero ready for the next round.
            // A temporary scratch value when "distributing space" to avoid clobbering the main variable
            tracks[t].base_size += tracks[t].planned_base_increase;
            if (tracks[t].growth_limit < tracks[t].base_size) {
                tracks[t].growth_limit = tracks[t].base_size;
            }
            tracks[t].planned_base_increase = 0.0;
        }
        t += 1;
    }
}

// CSS Grid §12.5 step 2: An item's contribution sets its track's growth limit even when it is
// zero, so initialize below any contribution to distinguish "no item" from "a zero contribution".
fn initSpan1PlannedLimits(tracks: *[]GridTrack) {
    let t: usize = 0;
    while (t < tracks.len) {
        tracks[t].planned_limit_increase = -std.math.inf(f32);
        t += 1;
    }
}

// Flush span-1 planned growth limits (CSS Grid §12.5 step 2), updating even zero contributions.
fn flushSpan1LimitIncreases(tracks: *[]GridTrack) {
    let t: usize = 0;
    while (t < tracks.len) {
        if (tracks[t].planned_limit_increase != -std.math.inf(f32)) {
            if (tracks[t].growth_limit >= INF_TRACK * 0.5) {
                tracks[t].growth_limit = tracks[t].planned_limit_increase;
            } else {
                tracks[t].growth_limit = f32Max(tracks[t].growth_limit, tracks[t].planned_limit_increase);
            }
        }
        tracks[t].infinitely_growable = false;
        tracks[t].planned_limit_increase = 0.0;
        if (tracks[t].growth_limit < tracks[t].base_size) {
            tracks[t].growth_limit = tracks[t].base_size;
        }
        t += 1;
    }
}

// Mark any tracks whose growth limit changed from infinite to finite in this step as infinitely growable for the next step.
// Mark any tracks whose growth limit changed from infinite to finite in this step as infinitely growable for the next step.
fn flushPlannedLimitIncreases(tracks: *[]GridTrack) {
    let t: usize = 0;
    while (t < tracks.len) {
        // Add any planned growth limit increases to the growth limit after a round of distributing space to growth limits
        // Reset the planed growth limit increase to zero ready for the next round.
        if (tracks[t].planned_limit_increase > 0.0) {
            // 4. If at this point any track’s growth limit is now less than its base size, increase its growth limit to match its base size.
            if (tracks[t].growth_limit >= INF_TRACK * 0.5) {
                tracks[t].growth_limit = tracks[t].base_size + tracks[t].planned_limit_increase;
                tracks[t].infinitely_growable = true;
            } else {
                // A temporary scratch value when "distributing space" to avoid clobbering the main variable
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

// Construct DetailedGridTracksInfo from TrackCounts and GridTracks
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
// 11.5.1 Shim baseline-aligned items so their intrinsic size contributions reflect their baseline alignment.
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
            return mk == .MaxContent || (mk == .Auto && xk != .MinContent && track.fit_content_limit == null);
        }
        .IntrinsicMax => return isIntrinsicMaxTrack(track.func, container_inner),
        .MaxContentMax => return isMaxContentMaxTrack(track.func, container_inner),
        // Returns true if the track is flexible (has a Flex MaxTrackSizingFunction), else false.
        .FlexibleOnly => return track.func.isFlexible() && isIntrinsicMinTrack(track.func, container_inner),
    }
}

/// CSS Grid §11.5.1 distribute_item_space_to_base_size (planned batched increase):
/// distributes extra space across matching tracks in [start_t, end_t), respecting growth_limit first,
/// then spilling overflow to tracks without a finite growth_limit (or all matching tracks).
// 11.5.1. Distributing Extra Space Across Spanned Tracks
// https://www.w3.org/TR/css-grid-1/#extra-space
// Inner function that doesn't account for differences due to distributing to flex items
// This difference is handled by the closure passed in above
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
        // If there are no such tracks (matching filter above), then use all affected tracks.
        tracks[t].frozen = true;
        // Step 5. If any track still has an infinite growth limit (because, for example, it had no items placed
        // in it or it is a flexible track), set its growth limit to its base size.
        // NOTE: this step is super-important to ensure that the "Maximise Tracks" step doesn't affect flexible tracks
        // If the sum of the flex factors of the affected tracks is greater than zero, distribute
        // space according to the ratios of the tracks' flex factors. Otherwise distribute space equally.
        //
        // Note: the spec says to compute the sum over all flexible tracks spanned by the item, and to
        // blend flex-factor-proportional and equal distribution when the sum is below one. But Chrome
        // computes the sum over only the affected tracks and uses pure flex-factor ratios whenever
        // that sum is non-zero, so we do the same for compatibility.
        if (trackMatchesFilter(tracks[t], filter, container_inner)) {
            matched_count += 1;
            const lim = tracks[t].fitContentLimitedGrowthLimit();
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
                const room = tracks[t].fitContentLimitedGrowthLimit() - (tracks[t].base_size + already);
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

    // Step 3 (CSS Grid §12.5.1, w3c/csswg-drafts#3648):
    // Distribute space left once affected tracks reach their limits into the item's other
    // spanned (non-affected) tracks, up to their own limits, before growing any track past
    // its growth limit.
    if (remaining > 0.0001) {
        t = start_t;
        while (t < end_t) {
            tracks[t].frozen = true;
            if (!tracks[t].is_collapsed && !trackMatchesFilter(tracks[t], filter, container_inner)) {
                const idx = t - start_t;
                const already = if (idx < 64) local_add[idx] else 0.0;
                const lim = tracks[t].fitContentLimitedGrowthLimit();
                if (tracks[t].base_size + already < lim - 0.0001) {
                    tracks[t].frozen = false;
                }
            }
            t += 1;
        }
        let na_iter: usize = 0;
        while (remaining > 0.0001 && na_iter < span_len + 2) {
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
                    const room = tracks[t].fitContentLimitedGrowthLimit() - (tracks[t].base_size + already);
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
            na_iter += 1;
        }
    }

    // Step 4 (CSS Grid §12.5.1): if space remains, distribute beyond growth_limit to growable matching tracks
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
            // 1. Find the space to distribute
            // 2. Distribute space up to limits:
            // For growth limits the limit is the growth limit itself unless the track is marked infinitely growable (or its
            // growth limit is still infinite), in which case it is the track's fit-content() argument if it has one, or
            // infinity if it does not. As the affected size of a track that isn't growable is its growth limit, those
            // tracks won't receive any space in this step.
            // The content-based minimum size is additionally clamped by the sum of any fixed max track sizing
            // functions of the tracks the item spans. Note that this clamp does not apply to explicitly specified
            // preferred or minimum sizes, and that the argument to fit-content() does not clamp the content-based
            // minimum size in the same way as a fixed max track sizing function. The clamp is a stretch fit of
            // the item's margin box (including its baseline shim) into the limit, so it does not shrink the
            // item below its padding + border.
            const eff = if (tracks[t].growth_limit >= INF_TRACK * 0.5) tracks[t].base_size else tracks[t].growth_limit;
            cur_sum += eff;
            // Skip this distribution if there is either
            //   - no space to distribute
            //   - no affected tracks to distribute space to
            if (trackMatchesFilter(tracks[t], filter, container_inner)) {
                eligible += 1;
            }
        }
        t += 1;
    }
    let remaining = contribution - cur_sum;
    if (remaining <= 0.0001 || eligible == 0) {
        return;
    }
    // 3. Distribute space up to fit-content() limits iteratively, then spill overflow to uncapped tracks.
    let local_add: [64]f32 = undefined;
    let zi: usize = 0;
    while (zi < 64) {
        local_add[zi] = 0.0;
        zi += 1;
    }
    t = start_t;
    while (t < end_t) {
        tracks[t].frozen = true;
        if (!tracks[t].is_collapsed && trackMatchesFilter(tracks[t], filter, container_inner)) {
            if (tracks[t].growth_limit >= INF_TRACK * 0.5 || tracks[t].infinitely_growable) {
                if (fc_lim := tracks[t].fit_content_limit) {
                    const eff = if (tracks[t].growth_limit >= INF_TRACK * 0.5) tracks[t].base_size else tracks[t].growth_limit;
                    if (eff < fc_lim - 0.0001) {
                        tracks[t].frozen = false;
                    }
                } else {
                    tracks[t].frozen = false;
                }
            }
        }
        t += 1;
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
            // CSS Grid §11.5.1 step 3: if all eligible tracks were finite (not infinitely_growable),
            // allow them to grow beyond their current growth_limit (still respecting fit_content_limit).
            if (iter == 0) {
                t = start_t;
                while (t < end_t) {
                    if (!tracks[t].is_collapsed && trackMatchesFilter(tracks[t], filter, container_inner)) {
                        if (fc_lim := tracks[t].fit_content_limit) {
                            const eff = if (tracks[t].growth_limit >= INF_TRACK * 0.5) tracks[t].base_size else tracks[t].growth_limit;
                            if (eff < fc_lim - 0.0001) {
                                tracks[t].frozen = false;
                                unfrozen += 1;
                            }
                        } else {
                            tracks[t].frozen = false;
                            unfrozen += 1;
                        }
                    }
                    t += 1;
                }
            }
            if (unfrozen == 0) {
                break;
            }
        }
        const share = remaining / (unfrozen as f32);
        let hit_limit = false;
        let consumed: f32 = 0.0;
        t = start_t;
        while (t < end_t) {
            if (!tracks[t].frozen) {
                if (fc_lim := tracks[t].fit_content_limit) {
                    const idx = t - start_t;
                    const already = if (idx < 64) local_add[idx] else 0.0;
                    const eff = if (tracks[t].growth_limit >= INF_TRACK * 0.5) tracks[t].base_size else tracks[t].growth_limit;
                    const room = fc_lim - (eff + already);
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
    t = start_t;
    while (t < end_t) {
        // 4. For each affected track, if the track’s item-incurred increase is larger than the track’s planned increase
        // set the track’s planned increase to that value.
        if (trackMatchesFilter(tracks[t], filter, container_inner)) {
            const idx = t - start_t;
            const delta = if (idx < 64) local_add[idx] else 0.0;
            if (delta > tracks[t].planned_limit_increase) {
                tracks[t].planned_limit_increase = delta;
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
        // Create a new ItemBatcher for the specified axis
        return ItemBatcher{
            // The axis in which the ItemBatcher is operating. Used when querying properties from items.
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

        // Get the row index of the current row
        // Determines whether the specified row contains any items
        const first = items[sorted_indices[_.index_offset]];
        // The tracks in the opposite axis to the one we are currently sizing
        const first_span: u16 = if (_.is_col_axis) (first.col_span as u16) else (first.row_span as u16);
        // A function that computes an estimate of an other-axis track's size which is passed to
        // the child size measurement functions
        // The axis we are currently sizing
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
            // As for the intrinsic minimums above: scale the space beyond the spanned inflexible
            // tracks by the crossed flex factor sum, clamped at one. Anchoring at the inflexible
            // track sizes rather than the current base sizes keeps this pass from compounding with
            // the scaling already applied to the min-content contribution.
            is_flex: _.current_is_flex,
            span: _.current_span,
        };
    }
}

/// Precompute whether each grid item crosses any flexible or intrinsic track in either axis (track_sizing.rs:238).
// Determine (in each axis) whether the item crosses any flexible tracks
// Whether the item crosses a intrinsic column
// Returns the pre-computed value indicating whether the grid item crosses a flexible track in
// the specified axis
// Returns the pre-computed value indicating whether the grid item crosses an intrinsic track in
// the specified axis
fn determineIfItemCrossesFlexibleOrIntrinsicTracks(
    items: *[]GridItem,
    item_count: usize,
    col_tracks: []const GridTrack,
    // Utility function for repeating logic of creating implicit tracks
    // The sum of the flex factors of the flexible tracks in an item's spanned track range
    // Track is a gutter (aka grid line) (aka gap)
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
// Sort items by track in the other axis (row) start position so that we can iterate items in groups which
// are in the same track in the other axis (row)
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
// Skip this distribution if there is either
//   - no space to distribute
//   - no affected tracks to distribute space to
// When distributing beyond limits, growth limits are ignored, but the argument
// to any fit-content() max track sizing function still caps growth.
fn distributeSpaceUpToLimits(space_in: f32, tracks: *[]GridTrack): f32 {
    // Define a small constant to avoid infinite loops due to rounding errors. Rather than stopping distributing
    // extra space when it gets to exactly zero, we will stop when it falls below this amount
    const THRESHOLD: f32 = 0.01;
    // Each iteration freezes at least one track at its limit, so the loop always completes within
    // `tracks.len() + 1` iterations. Non-finite values (which can arise from non-finite style inputs) can
    // prevent any space from being distributed, so we bound the iteration count to guarantee termination.
    const max_iterations = tracks.len + 1;
    let space_to_distribute = space_in;

    let t: usize = 0;
    while (t < tracks.len) {
        tracks[t].item_incurred_increase = 0.0;
        t += 1;
    }

    let iter: usize = 0;
    while (iter < max_iterations) {
        // 3. Distribute remaining span beyond limits (if any)
        if (space_to_distribute <= THRESHOLD) {
            break;
        }
        let prop_sum: f32 = 0.0;
        let min_increase_limit: f32 = INF_TRACK;
        let has_eligible = false;

        t = 0;
        while (t < tracks.len) {
            if (!tracks[t].is_collapsed && !tracks[t].func.isFlexible()) {
                // Cache the `fit-content()` limit of the max track sizing function (if any), resolved against the
                // container's inner size in this axis. Percentage and calc() limits resolve to infinity if that size is
                // indefinite, as do tracks which are not `fit-content()`.
                if (tracks[t].growth_limit >= INF_TRACK * 0.5) {
                    t += 1;
                    continue;
                }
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
                // Compute item-incurred increase for this iteration
                if (tracks[t].growth_limit >= INF_TRACK * 0.5) {
                    t += 1;
                    continue;
                }
                const lim = tracks[t].fitContentLimitedGrowthLimit();
                if (lim < INF_TRACK * 0.5) {
                    // 1. Find the space to distribute
                    // 4. For each affected track, if the track’s item-incurred increase is larger than the track’s planned increase
                    // set the track’s planned increase to that value.
                    const next_sz = tracks[t].base_size + tracks[t].item_incurred_increase + iter_inc;
                    // 2. Distribute space up to limits:
                    // Note: there are two exit conditions to this loop:
                    //   - We run out of space to distribute (extra_space falls below THRESHOLD)
                    //   - We run out of growable tracks to distribute to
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
// The space available to size the grid tracks in each axis
// Retrieve the item's min content contribution from the cache or compute it using the provided parameters
// Retrieve the item's max content contribution from the cache or compute it using the provided parameters
// The minimum contribution of an item is the smallest outer size it can have.
// Specifically:
//   - If the item’s computed preferred size behaves as auto or depends on the size of its containing block in the relevant axis:
//     Its minimum contribution is the outer size that would result from assuming the item’s used minimum size as its preferred size;
//   - Else the item’s minimum contribution is its min-content contribution.
//
// Because the minimum contribution often depends on the size of the item’s content, it is considered a type of intrinsic size contribution.
// Whether any track spanned by this item in the specified axis satisfies `predicate`
// Automatic minimum size. See https://www.w3.org/TR/css-grid-1/#min-size-auto
// if it spans more than one track in that axis, none of those tracks are flexible
fn maximizeTracks(tracks: *[]GridTrack, axis_avail: AvailableSpace, gap: f32) {
    if (tracks.len == 0) {
        return;
    }
    // Compute the item's max content contribution from the provided parameters
    if (axis_avail.isMaxContent()) {
        let t: usize = 0;
        while (t < tracks.len) {
            if (!tracks[t].is_collapsed && !tracks[t].func.isFlexible()) {
                if (tracks[t].growth_limit >= INF_TRACK * 0.5) {
                    t += 1;
                    continue;
                }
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
            // Reset the item_incurresed increase ready for the next space distribution
            tracks[t].item_incurred_increase = 0.0;
        }
        t += 1;
    }
}

/// CSS Grid §11.8 stretch_auto_tracks (taffy track_sizing.rs:1412-1439):
/// when align-content / justify-content is Stretch, divides any remaining positive definite
/// free space equally amongst tracks with an auto max track sizing function.
// 11.8. Stretch auto Tracks
// This step expands tracks that have an auto max track sizing function by dividing any remaining positive, definite free space equally amongst them.
// To provide a more reasonable default minimum size for grid items, the used value of its automatic minimum size
// in a given axis is the content-based minimum size if all of the following are true:
fn stretchAutoTracks(
    tracks: *[]GridTrack,
    // A preferred size that is a sizing keyword other than `stretch` does not behave as auto,
    // so the minimum contribution is the min-content contribution.
    axis_min_size: f32?,
    // If the item's size in the axis being measured is already known then that size is its contribution,
    // and we can avoid calling into the child entirely.
    // If the item's size in the axis being measured is already known then that size is its contribution,
    // and we can avoid calling into the child entirely.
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
        // If the free space is indefinite, but the grid container has a definite min-width/height
        // use that size to calculate the free space for this step instead.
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
fn resolveFrTracks(tracks: *[]GridTrack, container_inner: f32?, gap: f32, min_flex_fraction: f32) {
    if (tracks.len == 0) {
        return;
    }
    let ci: f32 = 0.0;
    if (v := container_inner) {
        ci = v;
    } else {
        // CSS Grid §11.7 indefinite free space: flex fraction is the max of
        // (track.base_size / max(1, fr)) across flexible tracks and the
        // item max-content contributions passed in via min_flex_fraction.
        let flex_fraction: f32 = min_flex_fraction;
        let j: usize = 0;
        while (j < tracks.len) {
            if (!tracks[j].is_collapsed && tracks[j].func.isFlexible()) {
                const fr = tracks[j].func.frValue();
                const candidate = tracks[j].base_size / f32Max(1.0, fr);
                if (candidate > flex_fraction) {
                    flex_fraction = candidate;
                }
            }
            j += 1;
        }
        if (flex_fraction > 0.0) {
            j = 0;
            while (j < tracks.len) {
                if (!tracks[j].is_collapsed && tracks[j].func.isFlexible()) {
                    const fr = tracks[j].func.frValue();
                    tracks[j].base_size = f32Max(tracks[j].base_size, flex_fraction * fr);
                }
                j += 1;
            }
        }
        return;
    }
    const total_gaps = countSpanGaps(tracks, 0, tracks.len, gap);

    // For each grid item that crosses a flexible track, the result of finding the size of an fr using all the grid tracks
    // that the item crosses and a space to fill of the item’s max-content contribution.
    let i: usize = 0;
    let flex_count: usize = 0;
    // For each flexible track, if the flexible track’s flex factor is greater than one,
    // the result of dividing the track’s base size by its flex factor; otherwise, the track’s base size.
    // Every restart of the algorithm treats at least one more flexible track as inflexible, so a valid
    // hypothetical fr size is always found within `tracks.len() + 1` iterations. Non-finite values (which
    // can arise from non-finite style inputs) break that invariant as comparisons against `NaN` are always
    // false, so we bound the iteration count to guarantee termination.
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
    // First, find the grid’s used flex fraction:
    while (iter < flex_count + 2) {
        let sum_fr: f32 = 0.0;
        let used_fixed: f32 = total_gaps;
        i = 0;
        while (i < tracks.len) {
            if (!tracks[i].is_collapsed) {
                // For each flexible track, if the product of the used flex fraction and the track’s flex factor is greater
                // than the track’s base size, set its base size to that product.
                if (!tracks[i].frozen) {
                    sum_fr += tracks[i].func.frValue();
                } else {
                    // If using this flex fraction would cause the grid to be smaller than the grid container’s min-width/height (or larger than the
                    // grid container’s max-width/height), then redo this step, treating the free space as definite and the available grid space as equal
                    // to the grid container’s inner size when it’s sized to its min-width/height (max-width/height).
                    // (Note: min_size takes precedence over max_size)
                    // 11.7.1. Find the Size of an fr
                    // This algorithm finds the largest size that an fr unit can be without exceeding the target size.
                    // It must be called with a set of grid tracks and some quantity of space to fill.
                    used_fixed += tracks[i].base_size;
                }
            }
            i += 1;
        }
        if (sum_fr <= 0.0) {
            break;
        }

        // If the free space is zero:
        //    The used flex fraction is zero.
        // Otherwise, if the free space is a definite length:
        //   The used flex fraction is the result of finding the size of an fr using all of the grid tracks and
        //   a space to fill of the available grid space.
        // If ... sizing the grid container under a min-content constraint the used flex fraction is zero.
        // Otherwise, if the free space is an indefinite length:
        // Handle the trivial case where there is no space to fill
        // Do not remove as otherwise the loop below will loop infinitely
        // Let leftover space be the space to fill minus the base sizes of the non-flexible grid tracks.
        // Let flex factor sum be the sum of the flex factors of the flexible tracks. If this value is less than 1, set it to 1 instead.
        // We compute both of these in a single loop to avoid iterating over the data twice
        const free_space = f32Max(0.0, ci - used_fixed);
        // The used flex fraction is the maximum of:
        const denom = f32Max(1.0, sum_fr);
        const fr_unit = free_space / denom;

        // Check if any unfrozen flexible track has base_size > fr_unit * frValue()
        let froze_any = false;
        i = 0;
        while (i < tracks.len) {
            // Tracks for which flex_factor * hypothetical_fr_size < track.base_size are treated as inflexible
            if (!tracks[i].is_collapsed && !tracks[i].frozen) {
                const candidate = fr_unit * tracks[i].func.frValue();
                // If the product of the hypothetical fr size (computed below) and any flexible track’s flex factor
                // is less than the track’s base size, then we must restart this algorithm treating all such tracks as inflexible.
                // We therefore wrap the entire algorithm in a loop, with an hypothetical_fr_size of INFINITY such that the above
                // condition can never be true for the first iteration.
                // Let the hypothetical fr size be the leftover space divided by the flex factor sum.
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
                        // If the product of the hypothetical fr size and a flexible track’s flex factor is less than the track’s base size,
                        // restart this algorithm treating all such tracks as inflexible.
                        // We keep track of the hypothetical_fr_size
                        // Return the hypothetical fr size.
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
// For each column track: the occupied intervals within that column (in row coordinates)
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
        // Count the number of non-collapsed tracks (not counting gutters)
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
    // Grid layout treats gaps as full tracks rather than applying them at alignment so we
    // simply pass zero here. Grid layout is never reversed.
    let extra_gap: f32 = 0.0;
    if (ci := container_inner) {
        // Compute offsets. Tracks are stored in logical order; when the axis is reversed (RTL)
        // physical offsets are assigned right-to-left by iterating the tracks in reverse.
        const free = ci - total_used;
        if (active_count > 0) {
            switch (align_mode) {
                .End, .FlexEnd, .LastBaseline => start_offset = free,
                .Center => start_offset = free * 0.5,
                .SpaceBetween => {
                    if (free > 0.0 && active_count > 1) {
                        const sb_cnt: usize = active_count - 1;
                        extra_gap = free / (sb_cnt as f32);
                    }
                }
                .SpaceAround => {
                    if (free > 0.0) {
                        const step = free / (active_count as f32);
                        // If every track is collapsed then no track receives the alignment offset below, but the
                        // grid's lines should still be aligned within the container (e.g. at the inline-start edge
                        // for RTL), so apply the offset to the origin instead.
                        start_offset = step * 0.5;
                        extra_gap = step;
                    }
                }
                .SpaceEvenly => {
                    if (free > 0.0) {
                        const se_cnt: usize = active_count + 1;
                        const step = free / (se_cnt as f32);
                        start_offset = step;
                        extra_gap = step;
                    }
                }
                else => {}
            }
        }
    }

    let cursor: f32 = start_offset;
    let seen_active: usize = 0;
    // Odd tracks are gutters (but slices are zero-indexed, so odd tracks have even indices)
    // The painted range, merged with the preceding interval if it touches and has the same state
    let last_active_end: f32 = start_offset;
    i = 0;
    while (i < tracks.len) {
        // Alignment offsets should be applied only to non-collapsed tracks.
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
// Get the start and end position of each track relative to the grid container's border box,
// along with the index ranges of any runs of collapsed `auto-fit` tracks
// Conversion from the indexes of Vec<GridTrack> into 1-indexed grid line numbers. See [`GridItem::row_indexes`] or [`GridItem::column_indexes`]
// Index out of bounds: no tracks to search
fn ltrLineAsStartEdge(tracks: []const GridTrack, index: usize, origin: f32): f32 {
    if (tracks.len == 0) {
        return origin;
    }
    // Resolve a grid line (by track vector index) used as a start edge to a position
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
    // Resolve a grid line (by track vector index) used as an end edge to a position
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
// In RTL, tracks remain in logical order but physical offsets are assigned
// right-to-left: a line used as an inline-start edge resolves to the physical
// *right* edge of the track that follows it (its gutter's offset), and a line
// used as an inline-end edge resolves to the physical *left* edge (offset) of
// the track that precedes it.
// Resolve a grid line used as an inline-start edge to a physical right x-position (RTL)
pub fn rtlLineAsStartEdge(tracks: []const GridTrack, index: usize, origin_x: f32): f32 {
    if (tracks.len == 0) {
        return origin_x;
    }
    if (index < tracks.len) {
        if (!tracks[index].is_collapsed) {
            // The gutter's offset is the physical right edge of the track that follows the line
            // No track follows the line: resolve to the line itself, which is the physical
            // left edge of the track that precedes it (the trailing gutter is assigned its
            // offset before any alignment offset is applied, so it cannot be used here)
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
    x_without_relative_offset: f32 = 0.0;
    y_without_relative_offset: f32 = 0.0;
}

/// Align and position a grid item within its resolved grid area, applying auto margins,
/// justify-self / align-self, first/last baseline shims on both axes, and `position: relative` inset offsets (alignment.rs).
// Align and size a grid item into it's final position
fn alignAndPositionItem(
    item: GridItem,
    area_x: f32,
    area_y: f32,
    area_w: f32,
    area_h: f32,
    child_w: f32,
    child_h: f32,
    actual_first_bl_y: f32,
    actual_last_bl_y: f32,
    row_has_first_bl: bool,
    row_first_max: f32,
    row_has_last_bl: bool,
    row_last_max: f32,
    actual_bl_x: f32,
    col_has_bl: bool,
    col_max_metric: f32,
    direction: Direction,
    grid_writing_mode: WritingMode
): AlignedItemPosition {
    const is_rtl = direction == .Rtl;

    // Inline/X-axis alignment: auto margins override justify-self; Baseline/LastBaseline align
    // against their physical sharing-group side (left or right) per CSS Box Alignment §9.2.
    const free_x = area_w - child_w - item.margin.left - item.margin.right;
    let x = area_x + item.margin.left;
    // Expand auto margins to fill available space
    if (item.margin_left_auto && item.margin_right_auto) {
        x += f32Max(0.0, free_x) * 0.5;
    } else if (item.margin_left_auto) {
        x += f32Max(0.0, free_x);
    } else if (!item.margin_right_auto) {
        switch (item.justify_self) {
            .Start, .FlexStart, .Stretch => {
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
            .Baseline, .LastBaseline => {
                const is_last_x = item.justify_self == .LastBaseline;
                const align_right = gridItemXBaselineAlignsRight(item.writing_mode, grid_writing_mode, direction, is_last_x);
                if (item.col_baseline_participates && col_has_bl) {
                    const bl_margin = if (item.col_baseline_margin_right) item.margin.right else item.margin.left;
                    if (align_right) {
                        const metric = bl_margin + f32Max(0.0, child_w - actual_bl_x);
                        const shim = f32Max(0.0, col_max_metric - metric);
                        x = area_x + area_w - item.margin.right - shim - child_w;
                    } else {
                        const metric = bl_margin + actual_bl_x;
                        const shim = f32Max(0.0, col_max_metric - metric);
                        x = area_x + item.margin.left + shim;
                    }
                } else if (align_right) {
                    x += free_x;
                }
            }
        }
    }

    // Block/Y-axis alignment: auto margins override align-self; FirstBaseline aligns to top edge
    // via ascent shim, LastBaseline aligns to bottom edge via descent shim.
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
                if (item.row_baseline_participates && row_has_first_bl) {
                    const shim = f32Max(0.0, row_first_max - (item.margin.top + actual_first_bl_y));
                    y += shim;
                }
            }
            .LastBaseline => {
                if (item.row_baseline_participates && row_has_last_bl) {
                    const descent = item.margin.bottom + f32Max(0.0, child_h - actual_last_bl_y);
                    const shim = f32Max(0.0, row_last_max - descent);
                    y = area_y + area_h - item.margin.bottom - shim - child_h;
                } else {
                    y += free_y;
                }
            }
            else => {}
        }
    }

    const x_no_rel = x;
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
        x_without_relative_offset: x_no_rel,
        y_without_relative_offset: y_no_rel,
    };
}

// Convert into "CSS Grid Line" coordinates using the specified explicit track count.
//
// The inverse of [`GridLine::into_origin_zero_line`]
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

fn normalizeAbsoluteSubgridAxis(
    pl: Line<GridPlacement>,
    explicit_count: usize,
    names: []const NamedGridLine,
    areas: []const GridTemplateArea,
    is_col: bool
): Line<GridPlacement> {
    const max_ln: i32 = (explicit_count as i32) + 1;
    let s = pl.start;
    let e = pl.end;
    if (s.kind == .NamedLine) {
        if (ln := resolveSubgridLine1Based(s, max_ln, names, areas, is_col, false)) {
            s = if (ln >= 1 && ln <= max_ln) GridPlacement.line(ln as i16) else GridPlacement.auto();
        } else {
            s = GridPlacement.auto();
        }
    }
    if (e.kind == .NamedLine) {
        if (ln := resolveSubgridLine1Based(e, max_ln, names, areas, is_col, true)) {
            e = if (ln >= 1 && ln <= max_ln) GridPlacement.line(ln as i16) else GridPlacement.auto();
        } else {
            e = GridPlacement.auto();
        }
    }
    if (s.kind == .Line && e.kind == .NamedSpan) {
        const s_ln: i32 = if (s.value > 0) (s.value as i32) else (max_ln + 1 + (s.value as i32));
        const t_ln = resolveSubgridNamedSpan1Based(e.name, e.value, s_ln, true, max_ln, names, areas, is_col);
        e = if (t_ln >= 1 && t_ln <= max_ln) GridPlacement.line(t_ln as i16) else GridPlacement.auto();
    } else if (e.kind == .Line && s.kind == .NamedSpan) {
        const e_ln: i32 = if (e.value > 0) (e.value as i32) else (max_ln + 1 + (e.value as i32));
        const t_ln = resolveSubgridNamedSpan1Based(s.name, s.value, e_ln, false, max_ln, names, areas, is_col);
        s = if (t_ln >= 1 && t_ln <= max_ln) GridPlacement.line(t_ln as i16) else GridPlacement.auto();
    }
    return Line<GridPlacement>{ start: s, end: e };
}

fn layoutGridAbsoluteChildren(
    store: *TaffyStore,
    node_id: NodeId,
    style: Style,
    // Which positioning schemes the container is a containing block for
    final_w: f32,
    final_h: f32,
    // The container's resolved border
    border: Rect<f32>,
    // The container's resolved padding
    padding: Rect<f32>,
    scrollbar: Size<f32>,
    col_tracks: []const GridTrack,
    row_tracks: []const GridTrack,
    explicit_cols: usize,
    // The known_dimensions computed for a grid item for a given grid area size
    explicit_rows: usize,
    eff_col_names: []const NamedGridLine,
    eff_row_names: []const NamedGridLine,
    areas_slice: []const GridTemplateArea,
    transposed_axes: bool,
    sg_has_cols: bool,
    sg_has_rows: bool,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): Size<f32> {
    const child_count = store.nodes[node_id as usize].children_len;
    if (child_count == 0) {
        return Size<f32>{ width: 0.0, height: 0.0 };
    }

    // The container's `direction` style
    const is_rtl = style.direction == .Rtl;
    const origin_x = border.left + padding.left + (if (is_rtl) scrollbar.width else 0.0);
    // The sum of padding and border in each axis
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

        // Resolve explicit grid-area bounds for this absolute item (CSS Grid §9 & CSS Grid L2 §2.3)
        let c_col_pl = if (transposed_axes) cstyle.grid_row else cstyle.grid_column;
        let c_row_pl = if (transposed_axes) cstyle.grid_column else cstyle.grid_row;
        if (sg_has_cols && explicit_cols > 0) {
            c_col_pl = normalizeAbsoluteSubgridAxis(c_col_pl, explicit_cols, eff_col_names, areas_slice, true);
        }
        if (sg_has_rows && explicit_rows > 0) {
            c_row_pl = normalizeAbsoluteSubgridAxis(c_row_pl, explicit_rows, eff_row_names, areas_slice, false);
        }
        const col_area_opt = findNamedAreaForAxis(areas_slice, cstyle.grid_area, true);
        const row_area_opt = findNamedAreaForAxis(areas_slice, cstyle.grid_area, false);
        let col_start_pos = resolveAbsoluteGridTrackLine(
            c_col_pl.start,
            explicit_cols,
            eff_col_names,
            areas_slice,
            true,
            false,
            col_tracks,
            origin_x,
            is_rtl
        );
        let col_end_pos = resolveAbsoluteGridTrackLine(
            c_col_pl.end,
            explicit_cols,
            eff_col_names,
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
            if (area := col_area_opt) {
                const c0 = (area.column_start - 1) as usize;
                const c1 = (area.column_end - 1) as usize;
                const b = spanAreaBounds(col_tracks, c0, if (c1 > c0) c1 else c0 + 1);
                left_bound = origin_x + b.start;
                right_bound = origin_x + b.end;
            }
        }
        let top_bound = resolveAbsoluteGridTrackLine(
            c_row_pl.start,
            explicit_rows,
            eff_row_names,
            areas_slice,
            false,
            false,
            row_tracks,
            origin_y,
            false
        );
        let bottom_bound = resolveAbsoluteGridTrackLine(
            c_row_pl.end,
            explicit_rows,
            eff_row_names,
            areas_slice,
            false,
            true,
            row_tracks,
            origin_y,
            false
        );
        if (top_bound == null && bottom_bound == null) {
            if (area := row_area_opt) {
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

        const sp_x = AxisStaticPosition.fromAlignmentWithSafety(
            cstyle.justify_self,
            cstyle.justify_self_safety,
            style.justify_items,
            style.justify_items_safety,
            Line<f32>{ start: cb_left, end: cb_right },
            is_rtl
        );
        // As items never cross the outermost gutters in a grid, we can simplify our calculations by
        // treating Start and End the same. The safety modifier doesn't influence gutter weight;
        // overflow fallback is handled when offsets are computed.
        const sp_y = AxisStaticPosition.fromAlignmentWithSafety(
            cstyle.align_self,
            cstyle.align_self_safety,
            style.align_items,
            style.align_items_safety,
            Line<f32>{ start: cb_top, end: cb_bottom },
            false
        );

        const candidate = OofCandidate{
            node: cid,
            order: ci as u32,
            position: cstyle.position,
            static_position: Point<AxisStaticPosition>{ x: sp_x, y: sp_y },
        };
        const res = computeAbsoluteChildWithOriginalArea(
            store,
            candidate,
            Size<f32>{ width: cb_right - cb_left, height: cb_bottom - cb_top },
            // The item's overflow style
            Point<f32>{ x: cb_left, y: cb_top },
            Size<f32>{ width: pad_right - pad_left, height: pad_bottom - pad_top },
            Point<f32>{ x: pad_left, y: pad_top },
            style.direction,
            style.overflow,
            compute_child
        );

        const child_ov_w = if (res.overflow.x == .Visible)
            f32Max(res.layout.size.width, res.layout.content_size.width)
        else
            res.layout.size.width;
        const child_ov_h = if (res.overflow.y == .Visible)
            // Cache for the max-content size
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

// The container's `align-content` style
// The container's `justify-content` style
fn justifyToAlignContent(jc: JustifyContent?): AlignContent {
    if (v := jc) {
        switch (v) {
            .Start => return .Start,
            .End => return .End,
            .FlexStart => return .FlexStart,
            .FlexEnd => return .FlexEnd,
            .Center => return .Center,
            // Normal is resolved to Stretch in `compute_grid_layout`
            .Stretch => return .Stretch,
            .SpaceBetween => return .SpaceBetween,
            .SpaceEvenly => return .SpaceEvenly,
            .SpaceAround => return .SpaceAround,
        }
    }
    return .Stretch;
}

// Grid layout algorithm
// This consists of a few phases:
//   - Resolving the explicit grid
//   - Placing items (which also resolves the implicit grid)
//   - Track (row/column) sizing
//   - Alignment & Final item placement
// ============================================================================
// CSS Grid Level 2 Subgrid Context, Axis Normalization & Recursive Sizing
// ============================================================================

struct NormalizedGridStyle {
    style: Style;
    transposed: bool = false;
    orig_dir_rtl: bool = false;
}

/// Normalizes a Grid/Subgrid `Style` onto Taffy's physical X (columns) / Y (rows) axes.
/// When `style.grid_subgrid_logical_axes` is true and `style.writing_mode.isVertical()`,
/// logical CSS columns map to physical Y (`row_*`) and logical CSS rows map to physical X (`col_*`).
fn normalizeGridStyleForPhysicalAxes(store: *TaffyStore, node_id: NodeId): NormalizedGridStyle {
    let s = store.getStyle(node_id);
    const orig_rtl = s.direction == .Rtl;
    if (!s.grid_subgrid_logical_axes || !s.writing_mode.isVertical()) {
        return NormalizedGridStyle{
            style: s,
            transposed: false,
            orig_dir_rtl: orig_rtl,
        };
    }
    const raw_wm = s.writing_mode;
    const tmp_tracks = s.grid_template_columns;
    s.grid_template_columns = s.grid_template_rows;
    s.grid_template_rows = tmp_tracks;

    const tmp_names = s.grid_template_column_names;
    s.grid_template_column_names = s.grid_template_row_names;
    s.grid_template_row_names = tmp_names;

    const tmp_auto = s.grid_auto_columns;
    s.grid_auto_columns = s.grid_auto_rows;
    s.grid_auto_rows = tmp_auto;

    const tmp_auto_list = s.grid_auto_columns_list;
    s.grid_auto_columns_list = s.grid_auto_rows_list;
    s.grid_auto_rows_list = tmp_auto_list;

    const tmp_sub = s.grid_subgrid_columns;
    s.grid_subgrid_columns = s.grid_subgrid_rows;
    s.grid_subgrid_rows = tmp_sub;

    const tmp_sub_raw = s.grid_subgrid_column_line_names_raw;
    s.grid_subgrid_column_line_names_raw = s.grid_subgrid_row_line_names_raw;
    s.grid_subgrid_row_line_names_raw = tmp_sub_raw;

    const tmp_sub_rep = s.grid_subgrid_column_repeat_names;
    s.grid_subgrid_column_repeat_names = s.grid_subgrid_row_repeat_names;
    s.grid_subgrid_row_repeat_names = tmp_sub_rep;

    const tmp_sub_per = s.grid_subgrid_column_repeat_period;
    s.grid_subgrid_column_repeat_period = s.grid_subgrid_row_repeat_period;
    s.grid_subgrid_row_repeat_period = tmp_sub_per;

    const tmp_gap_inh = s.grid_subgrid_column_gap_inherit;
    s.grid_subgrid_column_gap_inherit = s.grid_subgrid_row_gap_inherit;
    s.grid_subgrid_row_gap_inherit = tmp_gap_inh;

    const tmp_gap = s.gap.width;
    s.gap.width = s.gap.height;
    s.gap.height = tmp_gap;

    const tmp_ai = s.align_items;
    s.align_items = s.justify_items;
    s.justify_items = tmp_ai;

    const orig_jc = s.justify_content;
    const orig_ac = s.align_content;
    s.align_content = if (jc := orig_jc) justifyToAlignContent(jc) else null;
    s.justify_content = if (ac := orig_ac)
        switch (ac) {
            .Start => JustifyContent.Start,
            .End => JustifyContent.End,
            .FlexStart => JustifyContent.FlexStart,
            .FlexEnd => JustifyContent.FlexEnd,
            .Center => JustifyContent.Center,
            .Stretch => JustifyContent.Stretch,
            .SpaceBetween => JustifyContent.SpaceBetween,
            .SpaceEvenly => JustifyContent.SpaceEvenly,
            .SpaceAround => JustifyContent.SpaceAround,
            .Baseline => JustifyContent.Start,
            .LastBaseline => JustifyContent.End,
        }
    else
        null;

    s.grid_auto_flow = switch (s.grid_auto_flow) {
        .Row => .Column,
        .Column => .Row,
        .RowDense => .ColumnDense,
        .ColumnDense => .RowDense,
    };
    s.direction = if (raw_wm == .VerticalRl) .Rtl else .Ltr;

    return NormalizedGridStyle{
        style: s,
        transposed: true,
        orig_dir_rtl: orig_rtl,
    };
}

struct SubgridAxisOverride {
    active: bool = false;
    tracks: []const GridTrack = [];
    gap: f32 = 0.0;
    names: []const NamedGridLine = [];
    areas: []const GridTemplateArea = [];
    flip_axis: bool = false;
    bl_groups: []const TrackBaselineGroup = [];
}

struct SubgridContext {
    cols: SubgridAxisOverride = SubgridAxisOverride{};
    rows: SubgridAxisOverride = SubgridAxisOverride{};
}

fn clampU16Range(v: usize, lo: usize, hi: usize): u16 {
    if (v < lo) return lo as u16;
    if (v > hi) return hi as u16;
    return v as u16;
}

/// Builds merged + clamped `GridTemplateArea` list for a subgrid by combining its own areas
/// (clamped to `[1..=span+1]` on subgridded axes) with inherited parent areas overlapping its span.
fn mergeSubgridAreas(
    alloc: std.mem.Allocator,
    own_areas: []const GridTemplateArea,
    parent_areas: []const GridTemplateArea,
    has_sub_cols: bool,
    p_c0: usize,
    c_span: usize,
    flip_col: bool,
    has_sub_rows: bool,
    p_r0: usize,
    r_span: usize,
    flip_row: bool
): ManagedVec<GridTemplateArea> {
    let out = ManagedVec<GridTemplateArea>.init(alloc);
    const max_c_ln = (if (c_span > 0) c_span else 1) + 1;
    const max_r_ln = (if (r_span > 0) r_span else 1) + 1;

    // 1. Subgrid's own `grid-template-areas`, clamped on subgridded axes (WPT line-names-013)
    let i: usize = 0;
    while (i < own_areas.len) : (i += 1) {
        let a = own_areas[i];
        if (has_sub_cols) {
            let cs = clampU16Range(a.column_start as usize, 1, max_c_ln);
            let ce = clampU16Range(a.column_end as usize, 1, max_c_ln);
            if (ce <= cs) {
                if (cs >= max_c_ln as u16) {
                    cs = if (max_c_ln > 1) ((max_c_ln - 1) as u16) else 1;
                    ce = max_c_ln as u16;
                } else {
                    ce = cs + 1;
                }
            }
            a.column_start = cs;
            a.column_end = ce;
        }
        if (has_sub_rows) {
            let rs = clampU16Range(a.row_start as usize, 1, max_r_ln);
            let re = clampU16Range(a.row_end as usize, 1, max_r_ln);
            if (re <= rs) {
                if (rs >= max_r_ln as u16) {
                    rs = if (max_r_ln > 1) ((max_r_ln - 1) as u16) else 1;
                    re = max_r_ln as u16;
                } else {
                    re = rs + 1;
                }
            }
            a.row_start = rs;
            a.row_end = re;
        }
        out.push(a) catch break;
    }

    // 2. Inherit parent areas per subgridded axis independently (CSS Grid L2 §2.3):
    // e.g. a subgrid in row 2 of a parent with `grid-template-areas: 'a b c d'` still inherits
    // column line names `c-start`/`c-end` even though row 2 does not overlap row 1 (WPT line-names-010).
    const pc_start_1 = p_c0 + 1;
    const pc_end_1 = pc_start_1 + (if (c_span > 0) c_span else 1);
    const pr_start_1 = p_r0 + 1;
    const pr_end_1 = pr_start_1 + (if (r_span > 0) r_span else 1);
    i = 0;
    while (i < parent_areas.len) : (i += 1) {
        const pa = parent_areas[i];
        let a = GridTemplateArea{
            name: pa.name,
            column_start: 0,
            column_end: 0,
            row_start: 0,
            row_end: 0,
        };
        let col_ok = false;
        let row_ok = false;
        if (has_sub_cols && pa.column_start >= 1 && pa.column_end > pa.column_start) {
            const acs = pa.column_start as usize;
            const ace = pa.column_end as usize;
            if (ace > pc_start_1 && acs < pc_end_1) {
                const cs_c = if (acs < pc_start_1) pc_start_1 else acs;
                const ce_c = if (ace > pc_end_1) pc_end_1 else ace;
                if (flip_col) {
                    a.column_start = (pc_end_1 - ce_c + 1) as u16;
                    a.column_end = (pc_end_1 - cs_c + 1) as u16;
                } else {
                    a.column_start = (cs_c - pc_start_1 + 1) as u16;
                    a.column_end = (ce_c - pc_start_1 + 1) as u16;
                }
                col_ok = true;
            }
        }
        if (has_sub_rows && pa.row_start >= 1 && pa.row_end > pa.row_start) {
            const ars = pa.row_start as usize;
            const are = pa.row_end as usize;
            if (are > pr_start_1 && ars < pr_end_1) {
                const rs_c = if (ars < pr_start_1) pr_start_1 else ars;
                const re_c = if (are > pr_end_1) pr_end_1 else are;
                if (flip_row) {
                    a.row_start = (pr_end_1 - re_c + 1) as u16;
                    a.row_end = (pr_end_1 - rs_c + 1) as u16;
                } else {
                    a.row_start = (rs_c - pr_start_1 + 1) as u16;
                    a.row_end = (re_c - pr_start_1 + 1) as u16;
                }
                row_ok = true;
            }
        }
        if (col_ok || row_ok) {
            out.push(a) catch break;
        }
    }
    return out;
}

/// Builds the adjusted local `GridTrack` slice inherited by a subgrid from parent tracks `[p0..p1)`.
/// Accounts for subgrid margin+border+padding+scrollbar at physical first/last edges (carrying MBP
/// deficits cleanly into adjacent tracks by clamping every track edge into `[phys_left, phys_right]`),
/// custom subgrid gap deltas (`(s_gap - p_gap) * 0.5`), and axis flipping (CSS Grid Level 2 §2.5).
fn buildInheritedSubgridTracks(
    alloc: std.mem.Allocator,
    parent_tracks: []const GridTrack,
    p0: usize,
    p1: usize,
    p_gap: f32,
    s_gap: f32,
    s_mbp_start_phys: f32,
    s_mbp_end_phys: f32,
    parent_is_rtl: bool,
    flip_axis: bool
): ManagedVec<GridTrack> {
    let out = ManagedVec<GridTrack>.init(alloc);
    if (p1 <= p0 || p0 >= parent_tracks.len) {
        return out;
    }
    const clamped_p1 = if (p1 > parent_tracks.len) parent_tracks.len else p1;
    const span = clamped_p1 - p0;
    const area_b = spanAreaBounds(parent_tracks, p0, clamped_p1);
    const phys_left = area_b.start + s_mbp_start_phys;
    const phys_right = f32Max(phys_left, area_b.end - s_mbp_end_phys);
    const half_diff = (s_gap - p_gap) * 0.5;

    let li: usize = 0;
    while (li < span) : (li += 1) {
        const pi: usize = if (flip_axis) (clamped_p1 - 1 - li) else (p0 + li);
        const pt = parent_tracks[pi];
        const pt_start = pt.offset;
        const pt_end = pt.offset + pt.base_size;
        const is_phys_first = if (parent_is_rtl) (pi == clamped_p1 - 1) else (pi == p0);
        const is_phys_last = if (parent_is_rtl) (pi == p0) else (pi == clamped_p1 - 1);
        // Clamp parent track start into [phys_left, phys_right] for MBP deficit carry (abs-pos-002),
        // then add half_diff without re-clamping above phys_right so large subgrid gaps > 2x track
        // size keep exact shifted offsets (WPT grid-gap-012).
        const adj_start = if (is_phys_first)
            phys_left
        else
            f32Max(phys_left, f32Min(phys_right, pt_start) + half_diff);
        const raw_end = if (is_phys_last) phys_right else (pt_end - half_diff);
        const adj_end = f32Max(adj_start, f32Min(phys_right, f32Max(phys_left, raw_end)));
        const local_sz = f32Max(0.0, adj_end - adj_start);
        out.push(GridTrack{
            func: TrackSizingFunction.length(local_sz),
            base_size: local_sz,
            growth_limit: local_sz,
            offset: adj_start - phys_left,
            is_collapsed: pt.is_collapsed,
        }) catch break;
    }
    return out;
}

/// Builds inherited baseline sharing groups for a subgrid axis from parent's finalized baseline groups,
/// subtracting subgrid MBP on physical boundary tracks and `half_diff` on interior tracks so baselines
/// align seamlessly across subgrid boundaries (CSS Grid Level 2 §2.5).
fn buildInheritedSubgridBaselineGroups(
    alloc: std.mem.Allocator,
    parent_groups: []const TrackBaselineGroup,
    p0: usize,
    p1: usize,
    p_gap: f32,
    s_gap: f32,
    s_mbp_start_phys: f32,
    s_mbp_end_phys: f32,
    parent_is_rtl: bool,
    flip_axis: bool
): ManagedVec<TrackBaselineGroup> {
    let out = ManagedVec<TrackBaselineGroup>.init(alloc);
    if (p1 <= p0 || p0 >= parent_groups.len) {
        return out;
    }
    const clamped_p1 = if (p1 > parent_groups.len) parent_groups.len else p1;
    const span = clamped_p1 - p0;
    const half_diff = (s_gap - p_gap) * 0.5;
    let li: usize = 0;
    while (li < span) : (li += 1) {
        const pi: usize = if (flip_axis) (clamped_p1 - 1 - li) else (p0 + li);
        let g = parent_groups[pi];
        const is_phys_first = if (parent_is_rtl) (pi == clamped_p1 - 1) else (pi == p0);
        const is_phys_last = if (parent_is_rtl) (pi == p0) else (pi == clamped_p1 - 1);
        const start_sub = if (is_phys_first) s_mbp_start_phys else half_diff;
        const end_sub = if (is_phys_last) s_mbp_end_phys else half_diff;
        g.first_max = f32Max(0.0, g.first_max - start_sub);
        g.fin_first_max = f32Max(0.0, g.fin_first_max - start_sub);
        g.last_max = f32Max(0.0, g.last_max - end_sub);
        g.fin_last_max = f32Max(0.0, g.fin_last_max - end_sub);
        g.fin_first_seen = g.first_has;
        g.fin_last_seen = g.last_has;
        out.push(g) catch break;
    }
    return out;
}

/// Places a subgrid's in-flow children locally (clamping subgridded axes strictly within `[0..span)`)
/// and recursively emits virtual `GridItem` contributions + MBP edge struts into the parent grid's
/// `items_vec` so subgrid descendants directly drive parent track sizing & baseline alignment (CSS Grid L2 §2.5).
fn collectSubgridContributions(
    store: *TaffyStore,
    sub_node: NodeId,
    owner_direct_idx: usize,
    parent_c0: usize,
    parent_c1: usize,
    parent_r0: usize,
    parent_r1: usize,
    imm_c0: usize,
    imm_r0: usize,
    share_cols: bool,
    share_rows: bool,
    root_is_rtl: bool,
    root_y_rtl: bool,
    imm_is_rtl: bool,
    imm_y_rtl: bool,
    parent_col_gap: f32,
    parent_row_gap: f32,
    parent_inner_w: f32?,
    parent_inner_h: f32?,
    spanned_w_opt: f32?,
    spanned_h_opt: f32?,
    parent_col_names: []const NamedGridLine,
    parent_row_names: []const NamedGridLine,
    parent_areas: []const GridTemplateArea,
    acc_extra_m: Rect<f32>,
    acc_half_diff_x: f32,
    acc_half_diff_y: f32,
    out_items: *ManagedVec<GridItem>,
    depth: u32
) {
    if (depth > 16) return;
    const s_norm = normalizeGridStyleForPhysicalAxes(store, sub_node);
    const s_style = s_norm.style;

    const s_pad = resolveRectLp(s_style.padding, parent_inner_w);
    const s_border = resolveRectLp(s_style.border, parent_inner_w);
    const s_margin = resolveRectLpa(s_style.margin, parent_inner_w);
    const s_sb = resolveScrollbarGutter(s_style);
    const s_is_rtl = s_style.direction == .Rtl;
    const s_y_rtl = (s_norm.transposed && s_norm.orig_dir_rtl)
        || (!s_norm.transposed && s_style.writing_mode == .VerticalLr && s_style.direction == .Rtl);
    const s_sb_l: f32 = if (s_is_rtl) s_sb.width else 0.0;
    const s_sb_r: f32 = if (s_is_rtl) 0.0 else s_sb.width;

    const s_m_l: f32 = if (share_cols && s_style.margin.left.isAuto()) 0.0 else s_margin.left;
    const s_m_r: f32 = if (share_cols && s_style.margin.right.isAuto()) 0.0 else s_margin.right;
    const s_m_t: f32 = if (share_rows && s_style.margin.top.isAuto()) 0.0 else s_margin.top;
    const s_m_b: f32 = if (share_rows && s_style.margin.bottom.isAuto()) 0.0 else s_margin.bottom;

    const mbp_l = s_m_l + s_border.left + s_pad.left + s_sb_l;
    const mbp_r = s_m_r + s_border.right + s_pad.right + s_sb_r;
    const mbp_t = s_m_t + s_border.top + s_pad.top;
    const mbp_b = s_m_b + s_border.bottom + s_pad.bottom + s_sb.height;

    // CSS Grid L2 §2.5 / CSS Align §8: `%` gap on a subgrid resolves against the subgrid's own inner size.
    const sub_span_inner_w: f32? = if (sw := spanned_w_opt)
        f32Max(0.0, sw - mbp_l - mbp_r)
    else if (pw := parent_inner_w)
        f32Max(0.0, pw - mbp_l - mbp_r)
    else
        null;
    const sub_span_inner_h: f32? = if (sh := spanned_h_opt)
        f32Max(0.0, sh - mbp_t - mbp_b)
    else if (ph := parent_inner_h)
        f32Max(0.0, ph - mbp_t - mbp_b)
    else
        null;
    const s_col_gap: f32 = if (share_cols && s_style.grid_subgrid_column_gap_inherit)
        parent_col_gap
    else
        s_style.gap.width.resolveOrZero(if (s_style.gap.width.kind == .Percent) sub_span_inner_w else parent_inner_w);
    const s_row_gap: f32 = if (share_rows && s_style.grid_subgrid_row_gap_inherit)
        parent_row_gap
    else
        s_style.gap.height.resolveOrZero(if (s_style.gap.height.kind == .Percent) sub_span_inner_h else parent_inner_h);
    const col_half_diff: f32 = if (share_cols) (s_col_gap - parent_col_gap) * 0.5 else 0.0;
    const row_half_diff: f32 = if (share_rows) (s_row_gap - parent_row_gap) * 0.5 else 0.0;
    const total_col_half_diff: f32 = if (share_cols) (acc_half_diff_x + col_half_diff) else 0.0;
    const total_row_half_diff: f32 = if (share_rows) (acc_half_diff_y + row_half_diff) else 0.0;

    // Line-name / area flip is relative to the immediate parent; physical coordinate mapping is relative to root.
    const flip_col_imm = share_cols && (s_is_rtl != imm_is_rtl);
    const flip_row_imm = share_rows && (s_y_rtl != imm_y_rtl);
    const flip_col_root = share_cols && (s_is_rtl != root_is_rtl);
    const flip_row_root = share_rows && (s_y_rtl != root_y_rtl);

    const c_span: usize = if (parent_c1 > parent_c0) (parent_c1 - parent_c0) else 1;
    const r_span: usize = if (parent_r1 > parent_r0) (parent_r1 - parent_r0) else 1;

    // Emit edge struts for this subgrid's own MBP on each shared axis so empty / sparse subgrids size auto tracks.
    // Note: `half_diff` is only contributed by actual subgrid items, never unconditionally on empty tracks (CSS Grid L2 §2.5).
    if (share_cols && (mbp_l + acc_extra_m.left > 0.0 || mbp_r + acc_extra_m.right > 0.0)) {
        if (c_span == 1) {
            const total_mbp_x = mbp_l + acc_extra_m.left + mbp_r + acc_extra_m.right;
            out_items.push(GridItem{
                node: sub_node,
                col_start: parent_c0,
                col_end: parent_c0 + 1,
                row_start: parent_r0,
                row_end: parent_r1,
                col_span: 1,
                row_span: r_span,
                pb_w: total_mbp_x,
                exp_w: total_mbp_x,
                is_virtual_subgrid: true,
                is_edge_strut: true,
                skip_col_sizing: false,
                skip_row_sizing: true,
                owner_subgrid_item_idx: owner_direct_idx,
                owner_subgrid_node: sub_node,
            }) catch {};
        } else {
            const phys_left_col = if (root_is_rtl) (parent_c1 - 1) else parent_c0;
            const phys_right_col = if (root_is_rtl) parent_c0 else (parent_c1 - 1);
            if (mbp_l + acc_extra_m.left > 0.0) {
                const lw = mbp_l + acc_extra_m.left;
                out_items.push(GridItem{
                    node: sub_node,
                    col_start: phys_left_col,
                    col_end: phys_left_col + 1,
                    row_start: parent_r0,
                    row_end: parent_r1,
                    col_span: 1,
                    row_span: r_span,
                    pb_w: lw,
                    exp_w: lw,
                    is_virtual_subgrid: true,
                    is_edge_strut: true,
                    skip_col_sizing: false,
                    skip_row_sizing: true,
                    owner_subgrid_item_idx: owner_direct_idx,
                    owner_subgrid_node: sub_node,
                }) catch {};
            }
            if (mbp_r + acc_extra_m.right > 0.0) {
                const rw = mbp_r + acc_extra_m.right;
                out_items.push(GridItem{
                    node: sub_node,
                    col_start: phys_right_col,
                    col_end: phys_right_col + 1,
                    row_start: parent_r0,
                    row_end: parent_r1,
                    col_span: 1,
                    row_span: r_span,
                    pb_w: rw,
                    exp_w: rw,
                    is_virtual_subgrid: true,
                    is_edge_strut: true,
                    skip_col_sizing: false,
                    skip_row_sizing: true,
                    owner_subgrid_item_idx: owner_direct_idx,
                    owner_subgrid_node: sub_node,
                }) catch {};
            }
        }
    }
    if (share_rows && (mbp_t + acc_extra_m.top > 0.0 || mbp_b + acc_extra_m.bottom > 0.0)) {
        if (r_span == 1) {
            const total_mbp_y = mbp_t + acc_extra_m.top + mbp_b + acc_extra_m.bottom;
            out_items.push(GridItem{
                node: sub_node,
                col_start: parent_c0,
                col_end: parent_c1,
                row_start: parent_r0,
                row_end: parent_r0 + 1,
                col_span: c_span,
                row_span: 1,
                pb_h: total_mbp_y,
                exp_h: total_mbp_y,
                is_virtual_subgrid: true,
                is_edge_strut: true,
                skip_col_sizing: true,
                skip_row_sizing: false,
                owner_subgrid_item_idx: owner_direct_idx,
                owner_subgrid_node: sub_node,
            }) catch {};
        } else {
            const phys_top_row = if (root_y_rtl) (parent_r1 - 1) else parent_r0;
            const phys_bot_row = if (root_y_rtl) parent_r0 else (parent_r1 - 1);
            if (mbp_t + acc_extra_m.top > 0.0) {
                const th = mbp_t + acc_extra_m.top;
                out_items.push(GridItem{
                    node: sub_node,
                    col_start: parent_c0,
                    col_end: parent_c1,
                    row_start: phys_top_row,
                    row_end: phys_top_row + 1,
                    col_span: c_span,
                    row_span: 1,
                    pb_h: th,
                    exp_h: th,
                    is_virtual_subgrid: true,
                    is_edge_strut: true,
                    skip_col_sizing: true,
                    skip_row_sizing: false,
                    owner_subgrid_item_idx: owner_direct_idx,
                    owner_subgrid_node: sub_node,
                }) catch {};
            }
            if (mbp_b + acc_extra_m.bottom > 0.0) {
                const bh = mbp_b + acc_extra_m.bottom;
                out_items.push(GridItem{
                    node: sub_node,
                    col_start: parent_c0,
                    col_end: parent_c1,
                    row_start: phys_bot_row,
                    row_end: phys_bot_row + 1,
                    col_span: c_span,
                    row_span: 1,
                    pb_h: bh,
                    exp_h: bh,
                    is_virtual_subgrid: true,
                    is_edge_strut: true,
                    skip_col_sizing: true,
                    skip_row_sizing: false,
                    owner_subgrid_item_idx: owner_direct_idx,
                    owner_subgrid_node: sub_node,
                }) catch {};
            }
        }
    }

    const s_child_count = store.nodes[sub_node as usize].children_len;
    if (s_child_count == 0) return;

    // Parse subgrid's own areas & merge inherited named lines + areas using immediate parent's local offset
    let own_parsed_areas = parseGridTemplateAreasDetailed(store.allocator, s_style.grid_template_areas);
    defer own_parsed_areas.deinit();
    const own_areas_slice: []const GridTemplateArea = if (own_parsed_areas.len > 0) own_parsed_areas.areas[0..own_parsed_areas.len] else [];

    let merged_areas = mergeSubgridAreas(
        store.allocator,
        own_areas_slice,
        parent_areas,
        share_cols,
        imm_c0,
        c_span,
        flip_col_imm,
        share_rows,
        imm_r0,
        r_span,
        flip_row_imm
    );
    defer merged_areas.deinit();

    let merged_col_names = if (share_cols)
        mergeSubgridNamedLines(
            store.allocator,
            parent_col_names,
            parent_areas,
            true,
            imm_c0,
            c_span,
            flip_col_imm,
            s_style.grid_template_column_names,
            s_style.grid_subgrid_column_line_names_raw,
            s_style.grid_subgrid_column_repeat_names,
            s_style.grid_subgrid_column_repeat_period,
            merged_areas.items
        )
    else
        ManagedVec<NamedGridLine>.init(store.allocator);
    defer merged_col_names.deinit();
    const eff_col_names: []const NamedGridLine = if (share_cols) merged_col_names.items else s_style.grid_template_column_names;

    let merged_row_names = if (share_rows)
        mergeSubgridNamedLines(
            store.allocator,
            parent_row_names,
            parent_areas,
            false,
            imm_r0,
            r_span,
            flip_row_imm,
            s_style.grid_template_row_names,
            s_style.grid_subgrid_row_line_names_raw,
            s_style.grid_subgrid_row_repeat_names,
            s_style.grid_subgrid_row_repeat_period,
            merged_areas.items
        )
    else
        ManagedVec<NamedGridLine>.init(store.allocator);
    defer merged_row_names.deinit();
    const eff_row_names: []const NamedGridLine = if (share_rows) merged_row_names.items else s_style.grid_template_row_names;

    // Determine local track counts for placing subgrid's direct children
    const exp_c_cnt: usize = if (share_cols) c_span else @max(@as(usize, 1), @max(s_style.grid_template_columns.len, own_parsed_areas.col_count));
    const exp_r_cnt: usize = if (share_rows) r_span else @max(@as(usize, 1), @max(s_style.grid_template_rows.len, own_parsed_areas.row_count));
    let loc_cols: usize = exp_c_cnt;
    let loc_rows: usize = exp_r_cnt;

    let local_items = ManagedVec<GridItem>.init(store.allocator);
    defer local_items.deinit();

    let ci: usize = 0;
    while (ci < s_child_count) : (ci += 1) {
        const cid = store.nodes[sub_node as usize].children[ci];
        const cstyle = store.getStyle(cid);
        if (cstyle.display == .None || cstyle.position == .Absolute) continue;

        let c_col_pl = if (s_norm.transposed) cstyle.grid_row else cstyle.grid_column;
        let c_row_pl = if (s_norm.transposed) cstyle.grid_column else cstyle.grid_row;
        const c_align_s = if (s_norm.transposed) cstyle.justify_self else cstyle.align_self;
        const c_justify_s = if (s_norm.transposed) cstyle.align_self else cstyle.justify_self;

        if (share_cols) {
            c_col_pl = clampSubgridPlacementAxis(c_col_pl, c_span, eff_col_names, merged_areas.items, true);
        }
        if (share_rows) {
            c_row_pl = clampSubgridPlacementAxis(c_row_pl, r_span, eff_row_names, merged_areas.items, false);
        }

        const cpad = resolveRectLp(cstyle.padding, parent_inner_w);
        const cborder = resolveRectLp(cstyle.border, parent_inner_w);
        const cmargin = resolveRectLpa(cstyle.margin, parent_inner_w);
        const cpb_w = rectHorizontalSum(cpad) + rectHorizontalSum(cborder);
        const cpb_h = rectVerticalSum(cpad) + rectVerticalSum(cborder);
        const cexp = resolveNodeExplicitSize(cstyle, parent_inner_w, parent_inner_h, cpb_w, cpb_h);
        const cmin = resolveNodeMinSize(cstyle, parent_inner_w, parent_inner_h, cpb_w, cpb_h);
        const cmax = resolveNodeMaxSize(cstyle, parent_inner_w, parent_inner_h, cpb_w, cpb_h);

        let li = GridItem{};
        li.node = cid;
        li.position = cstyle.position;
        li.inset = cstyle.inset;
        li.margin = cmargin;
        li.margin_left_auto = cstyle.margin.left.isAuto();
        li.margin_right_auto = cstyle.margin.right.isAuto();
        li.margin_top_auto = cstyle.margin.top.isAuto();
        li.margin_bottom_auto = cstyle.margin.bottom.isAuto();
        li.overflow_x = cstyle.overflow.x;
        li.overflow_y = cstyle.overflow.y;
        li.pb_w = cpb_w;
        li.pb_h = cpb_h;
        li.exp_w = cexp.width;
        li.exp_h = cexp.height;
        li.min_w = cmin.width;
        li.max_w = cmax.width;
        li.min_h = cmin.height;
        li.max_h = cmax.height;
        li.justify_self = resolveAlignSelf(c_justify_s, s_style.justify_items, .Stretch);
        li.align_self = resolveAlignSelf(c_align_s, s_style.align_items, .Stretch);
        li.align_content = cstyle.align_content;
        li.is_block_container = (cstyle.display == .Block || cstyle.is_block_container);
        li.writing_mode = cstyle.writing_mode;
        li.is_replaced = cstyle.is_replaced;
        li.suppresses_baseline = cstyle.contain.suppressesBaseline();

        if (cstyle.display == .Grid && !cstyle.contain.prohibitsSubgrid()) {
            const cn = normalizeGridStyleForPhysicalAxes(store, cid);
            li.subgrid_cols = cn.style.grid_subgrid_columns;
            li.subgrid_rows = cn.style.grid_subgrid_rows;
        }

        const col_area_opt = findNamedAreaForAxis(merged_areas.items, cstyle.grid_area, true);
        const row_area_opt = findNamedAreaForAxis(merged_areas.items, cstyle.grid_area, false);
        // Local column placement
        const cs_opt = resolveExplicitLineWithNames(c_col_pl.start, exp_c_cnt, eff_col_names, merged_areas.items, true, false);
        const ce_opt = resolveExplicitLineWithNames(c_col_pl.end, exp_c_cnt, eff_col_names, merged_areas.items, true, true);
        li.col_span = resolvePlacementSpan(c_col_pl);
        if (li.subgrid_cols && c_col_pl.start.kind == .Auto && c_col_pl.end.kind == .Auto) {
            const cn = normalizeGridStyleForPhysicalAxes(store, cid);
            const auto_sp = subgridAutoSpanFromLineNames(cn.style.grid_subgrid_column_line_names_raw, cn.style.grid_template_column_names);
            li.col_span = if (share_cols && auto_sp > c_span) c_span else auto_sp;
        }
        if (cs := cs_opt) {
            li.col_start = cs;
            if (ce := ce_opt) {
                if (ce > cs) {
                    li.col_end = ce;
                } else if (ce < cs) {
                    li.col_start = ce;
                    li.col_end = cs;
                } else {
                    li.col_end = cs + 1;
                }
            } else if (c_col_pl.end.isNamedSpan()) {
                li.col_end = resolveNamedSpanForward(cs, c_col_pl.end, eff_col_names, merged_areas.items, true);
            } else {
                li.col_end = cs + li.col_span;
            }
            if (share_cols) {
                if (li.col_start >= c_span) li.col_start = c_span - 1;
                if (li.col_end > c_span) li.col_end = c_span;
                if (li.col_end <= li.col_start) li.col_end = li.col_start + 1;
            }
            li.col_span = li.col_end - li.col_start;
            li.has_col = true;
            if (!share_cols && li.col_end > loc_cols) loc_cols = li.col_end;
        } else if (ce := ce_opt) {
            const sp = if (share_cols && li.col_span > c_span) c_span else li.col_span;
            li.col_start = if (ce >= sp) (ce - sp) else 0;
            li.col_end = li.col_start + sp;
            if (share_cols && li.col_end > c_span) {
                li.col_end = c_span;
                li.col_start = if (c_span >= sp) (c_span - sp) else 0;
            }
            li.col_span = li.col_end - li.col_start;
            li.has_col = true;
            if (!share_cols && li.col_end > loc_cols) loc_cols = li.col_end;
        } else if (area := col_area_opt) {
            li.col_start = (area.column_start - 1) as usize;
            li.col_end = (area.column_end - 1) as usize;
            if (li.col_end <= li.col_start) li.col_end = li.col_start + 1;
            if (share_cols) {
                if (li.col_start >= c_span) li.col_start = c_span - 1;
                if (li.col_end > c_span) li.col_end = c_span;
                if (li.col_end <= li.col_start) li.col_end = li.col_start + 1;
            }
            li.col_span = li.col_end - li.col_start;
            li.has_col = true;
            if (!share_cols && li.col_end > loc_cols) loc_cols = li.col_end;
        } else {
            if (share_cols && li.col_span > c_span) li.col_span = c_span;
            if (!share_cols && li.col_span > loc_cols) loc_cols = li.col_span;
        }

        // Local row placement
        const rs_opt = resolveExplicitLineWithNames(c_row_pl.start, exp_r_cnt, eff_row_names, merged_areas.items, false, false);
        const re_opt = resolveExplicitLineWithNames(c_row_pl.end, exp_r_cnt, eff_row_names, merged_areas.items, false, true);
        li.row_span = resolvePlacementSpan(c_row_pl);
        if (li.subgrid_rows && c_row_pl.start.kind == .Auto && c_row_pl.end.kind == .Auto) {
            const cn = normalizeGridStyleForPhysicalAxes(store, cid);
            const auto_sp = subgridAutoSpanFromLineNames(cn.style.grid_subgrid_row_line_names_raw, cn.style.grid_template_row_names);
            li.row_span = if (share_rows && auto_sp > r_span) r_span else auto_sp;
        }
        if (rs := rs_opt) {
            li.row_start = rs;
            if (re := re_opt) {
                if (re > rs) {
                    li.row_end = re;
                } else if (re < rs) {
                    li.row_start = re;
                    li.row_end = rs;
                } else {
                    li.row_end = rs + 1;
                }
            } else if (c_row_pl.end.isNamedSpan()) {
                li.row_end = resolveNamedSpanForward(rs, c_row_pl.end, eff_row_names, merged_areas.items, false);
            } else {
                li.row_end = rs + li.row_span;
            }
            if (share_rows) {
                if (li.row_start >= r_span) li.row_start = r_span - 1;
                if (li.row_end > r_span) li.row_end = r_span;
                if (li.row_end <= li.row_start) li.row_end = li.row_start + 1;
            }
            li.row_span = li.row_end - li.row_start;
            li.has_row = true;
            if (!share_rows && li.row_end > loc_rows) loc_rows = li.row_end;
        } else if (re := re_opt) {
            const sp = if (share_rows && li.row_span > r_span) r_span else li.row_span;
            li.row_start = if (re >= sp) (re - sp) else 0;
            li.row_end = li.row_start + sp;
            if (share_rows && li.row_end > r_span) {
                li.row_end = r_span;
                li.row_start = if (r_span >= sp) (r_span - sp) else 0;
            }
            li.row_span = li.row_end - li.row_start;
            li.has_row = true;
            if (!share_rows && li.row_end > loc_rows) loc_rows = li.row_end;
        } else if (area := row_area_opt) {
            li.row_start = (area.row_start - 1) as usize;
            li.row_end = (area.row_end - 1) as usize;
            if (li.row_end <= li.row_start) li.row_end = li.row_start + 1;
            if (share_rows) {
                if (li.row_start >= r_span) li.row_start = r_span - 1;
                if (li.row_end > r_span) li.row_end = r_span;
                if (li.row_end <= li.row_start) li.row_end = li.row_start + 1;
            }
            li.row_span = li.row_end - li.row_start;
            li.has_row = true;
            if (!share_rows && li.row_end > loc_rows) loc_rows = li.row_end;
        } else {
            if (share_rows && li.row_span > r_span) li.row_span = r_span;
            if (!share_rows && li.row_span > loc_rows) loc_rows = li.row_span;
        }

        local_items.push(li) catch break;
    }

    // Run local occupancy auto-placement (strictly clamped on subgridded axes)
    const is_col_flow = s_style.grid_auto_flow.isColumn();
    const is_dense = s_style.grid_auto_flow.isDense();
    let max_lc = loc_cols;
    let max_lr = loc_rows;
    if (!share_cols && is_col_flow) {
        let sum_c: usize = 0;
        let k: usize = 0;
        while (k < local_items.items.len) : (k += 1) {
            sum_c += local_items.items[k].col_span;
        }
        max_lc = loc_cols + sum_c;
    }
    if (!share_rows && !is_col_flow) {
        let sum_r: usize = 0;
        let k: usize = 0;
        while (k < local_items.items.len) : (k += 1) {
            sum_r += local_items.items[k].row_span;
        }
        max_lr = loc_rows + sum_r;
    }
    let occ = ManagedVec<bool>.init(store.allocator);
    defer occ.deinit();
    const occ_len = max_lc * max_lr;
    {
        let oi: usize = 0;
        while (oi < occ_len) : (oi += 1) {
            occ.push(false) catch return;
        }
    }
    let k: usize = 0;
    while (k < local_items.items.len) : (k += 1) {
        if (local_items.items[k].has_col && local_items.items[k].has_row) {
            markRegion(occ.items, max_lc, local_items.items[k].col_start, local_items.items[k].row_start, local_items.items[k].col_span, local_items.items[k].row_span);
        }
    }
    // Pass 2b: CSS Grid §8.5 Step 2 — place items locked to the primary axis only
    k = 0;
    while (k < local_items.items.len) : (k += 1) {
        if (!is_col_flow && local_items.items[k].has_row && !local_items.items[k].has_col) {
            let placed = false;
            let c: usize = 0;
            while (c + local_items.items[k].col_span <= max_lc) : (c += 1) {
                if (isRegionFree(occ.items, max_lc, max_lr, c, local_items.items[k].row_start, local_items.items[k].col_span, local_items.items[k].row_span)) {
                    local_items.items[k].col_start = c;
                    local_items.items[k].col_end = c + local_items.items[k].col_span;
                    local_items.items[k].has_col = true;
                    markRegion(occ.items, max_lc, c, local_items.items[k].row_start, local_items.items[k].col_span, local_items.items[k].row_span);
                    if (!share_cols && local_items.items[k].col_end > loc_cols) loc_cols = local_items.items[k].col_end;
                    placed = true;
                    break;
                }
            }
            if (!placed) {
                const cs = if (max_lc >= local_items.items[k].col_span) (max_lc - local_items.items[k].col_span) else 0;
                local_items.items[k].col_start = cs;
                local_items.items[k].col_end = cs + local_items.items[k].col_span;
                local_items.items[k].has_col = true;
            }
        } else if (is_col_flow && local_items.items[k].has_col && !local_items.items[k].has_row) {
            let placed = false;
            let r: usize = 0;
            while (r + local_items.items[k].row_span <= max_lr) : (r += 1) {
                if (isRegionFree(occ.items, max_lc, max_lr, local_items.items[k].col_start, r, local_items.items[k].col_span, local_items.items[k].row_span)) {
                    local_items.items[k].row_start = r;
                    local_items.items[k].row_end = r + local_items.items[k].row_span;
                    local_items.items[k].has_row = true;
                    markRegion(occ.items, max_lc, local_items.items[k].col_start, r, local_items.items[k].col_span, local_items.items[k].row_span);
                    if (!share_rows && local_items.items[k].row_end > loc_rows) loc_rows = local_items.items[k].row_end;
                    placed = true;
                    break;
                }
            }
            if (!placed) {
                const rs = if (max_lr >= local_items.items[k].row_span) (max_lr - local_items.items[k].row_span) else 0;
                local_items.items[k].row_start = rs;
                local_items.items[k].row_end = rs + local_items.items[k].row_span;
                local_items.items[k].has_row = true;
            }
        }
    }
    // Pass 2c: CSS Grid §8.5 Step 4 — place secondary-axis-locked and fully-auto items in DOM order
    let cur_c: usize = 0;
    let cur_r: usize = 0;
    k = 0;
    while (k < local_items.items.len) : (k += 1) {
        if (!is_col_flow && local_items.items[k].has_col && !local_items.items[k].has_row) {
            const target_c = local_items.items[k].col_start;
            let r: usize = if (is_dense) 0 else (if (target_c < cur_c) (cur_r + 1) else cur_r);
            let placed = false;
            while (r + local_items.items[k].row_span <= max_lr) : (r += 1) {
                if (isRegionFree(occ.items, max_lc, max_lr, target_c, r, local_items.items[k].col_span, local_items.items[k].row_span)) {
                    local_items.items[k].row_start = r;
                    local_items.items[k].row_end = r + local_items.items[k].row_span;
                    local_items.items[k].has_row = true;
                    markRegion(occ.items, max_lc, target_c, r, local_items.items[k].col_span, local_items.items[k].row_span);
                    if (!share_rows && local_items.items[k].row_end > loc_rows) loc_rows = local_items.items[k].row_end;
                    if (!is_dense) {
                        cur_r = r;
                        cur_c = target_c;
                    }
                    placed = true;
                    break;
                }
            }
            if (!placed) {
                const rs = if (max_lr >= local_items.items[k].row_span) (max_lr - local_items.items[k].row_span) else 0;
                local_items.items[k].row_start = rs;
                local_items.items[k].row_end = rs + local_items.items[k].row_span;
                local_items.items[k].has_row = true;
                markRegion(occ.items, max_lc, target_c, rs, local_items.items[k].col_span, local_items.items[k].row_span);
                if (!share_rows && local_items.items[k].row_end > loc_rows) loc_rows = local_items.items[k].row_end;
            }
        } else if (is_col_flow && local_items.items[k].has_row && !local_items.items[k].has_col) {
            const target_r = local_items.items[k].row_start;
            let c: usize = if (is_dense) 0 else (if (target_r < cur_r) (cur_c + 1) else cur_c);
            let placed = false;
            while (c + local_items.items[k].col_span <= max_lc) : (c += 1) {
                if (isRegionFree(occ.items, max_lc, max_lr, c, target_r, local_items.items[k].col_span, local_items.items[k].row_span)) {
                    local_items.items[k].col_start = c;
                    local_items.items[k].col_end = c + local_items.items[k].col_span;
                    local_items.items[k].has_col = true;
                    markRegion(occ.items, max_lc, c, target_r, local_items.items[k].col_span, local_items.items[k].row_span);
                    if (!share_cols && local_items.items[k].col_end > loc_cols) loc_cols = local_items.items[k].col_end;
                    if (!is_dense) {
                        cur_c = c;
                        cur_r = target_r;
                    }
                    placed = true;
                    break;
                }
            }
            if (!placed) {
                const cs = if (max_lc >= local_items.items[k].col_span) (max_lc - local_items.items[k].col_span) else 0;
                local_items.items[k].col_start = cs;
                local_items.items[k].col_end = cs + local_items.items[k].col_span;
                local_items.items[k].has_col = true;
                markRegion(occ.items, max_lc, cs, target_r, local_items.items[k].col_span, local_items.items[k].row_span);
                if (!share_cols && local_items.items[k].col_end > loc_cols) loc_cols = local_items.items[k].col_end;
            }
        } else if (!local_items.items[k].has_col && !local_items.items[k].has_row) {
            if (is_dense) {
                cur_c = 0;
                cur_r = 0;
            }
            let placed = false;
            if (!is_col_flow) {
                let r = cur_r;
                while (r + local_items.items[k].row_span <= max_lr && !placed) : (r += 1) {
                    let c: usize = if (r == cur_r) cur_c else 0;
                    while (c + local_items.items[k].col_span <= loc_cols) : (c += 1) {
                        if (isRegionFree(occ.items, max_lc, max_lr, c, r, local_items.items[k].col_span, local_items.items[k].row_span)) {
                            local_items.items[k].col_start = c;
                            local_items.items[k].col_end = c + local_items.items[k].col_span;
                            local_items.items[k].row_start = r;
                            local_items.items[k].row_end = r + local_items.items[k].row_span;
                            local_items.items[k].has_col = true;
                            local_items.items[k].has_row = true;
                            markRegion(occ.items, max_lc, c, r, local_items.items[k].col_span, local_items.items[k].row_span);
                            if (!share_rows && local_items.items[k].row_end > loc_rows) loc_rows = local_items.items[k].row_end;
                            cur_r = r;
                            cur_c = local_items.items[k].col_end;
                            if (cur_c >= loc_cols) {
                                cur_c = 0;
                                cur_r += 1;
                            }
                            placed = true;
                            break;
                        }
                    }
                }
            } else {
                let c = cur_c;
                while (c + local_items.items[k].col_span <= max_lc && !placed) : (c += 1) {
                    let r: usize = if (c == cur_c) cur_r else 0;
                    while (r + local_items.items[k].row_span <= loc_rows) : (r += 1) {
                        if (isRegionFree(occ.items, max_lc, max_lr, c, r, local_items.items[k].col_span, local_items.items[k].row_span)) {
                            local_items.items[k].col_start = c;
                            local_items.items[k].col_end = c + local_items.items[k].col_span;
                            local_items.items[k].row_start = r;
                            local_items.items[k].row_end = r + local_items.items[k].row_span;
                            local_items.items[k].has_col = true;
                            local_items.items[k].has_row = true;
                            markRegion(occ.items, max_lc, c, r, local_items.items[k].col_span, local_items.items[k].row_span);
                            if (!share_cols && local_items.items[k].col_end > loc_cols) loc_cols = local_items.items[k].col_end;
                            cur_c = c;
                            cur_r = local_items.items[k].row_end;
                            if (cur_r >= loc_rows) {
                                cur_r = 0;
                                cur_c += 1;
                            }
                            placed = true;
                            break;
                        }
                    }
                }
            }
            if (!placed) {
                const cs = if (loc_cols >= local_items.items[k].col_span) (loc_cols - local_items.items[k].col_span) else 0;
                const rs = if (loc_rows >= local_items.items[k].row_span) (loc_rows - local_items.items[k].row_span) else 0;
                local_items.items[k].col_start = cs;
                local_items.items[k].col_end = cs + local_items.items[k].col_span;
                local_items.items[k].row_start = rs;
                local_items.items[k].row_end = rs + local_items.items[k].row_span;
                local_items.items[k].has_col = true;
                local_items.items[k].has_row = true;
            }
        }
    }

    // Map each local child into parent grid coordinates (or recurse for nested subgrids!)
    k = 0;
    while (k < local_items.items.len) : (k += 1) {
        let li = local_items.items[k];
        const loc_c0 = li.col_start;
        const loc_c1 = li.col_end;
        const loc_r0 = li.row_start;
        const loc_r1 = li.row_end;
        const pc0: usize = if (share_cols) (if (flip_col_root) (parent_c1 - loc_c1) else (parent_c0 + loc_c0)) else parent_c0;
        const pc1: usize = if (share_cols) (if (flip_col_root) (parent_c1 - loc_c0) else (parent_c0 + loc_c1)) else parent_c1;
        const pr0: usize = if (share_rows) (if (flip_row_root) (parent_r1 - loc_r1) else (parent_r0 + loc_r0)) else parent_r0;
        const pr1: usize = if (share_rows) (if (flip_row_root) (parent_r1 - loc_r0) else (parent_r0 + loc_r1)) else parent_r1;

        let child_extra = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
        if (share_cols) {
            const touches_phys_left = if (root_is_rtl) (pc1 == parent_c1) else (pc0 == parent_c0);
            const touches_phys_right = if (root_is_rtl) (pc0 == parent_c0) else (pc1 == parent_c1);
            child_extra.left = if (touches_phys_left) (acc_extra_m.left + mbp_l) else total_col_half_diff;
            child_extra.right = if (touches_phys_right) (acc_extra_m.right + mbp_r) else total_col_half_diff;
        }
        if (share_rows) {
            const touches_top = if (root_y_rtl) (pr1 == parent_r1) else (pr0 == parent_r0);
            const touches_bottom = if (root_y_rtl) (pr0 == parent_r0) else (pr1 == parent_r1);
            child_extra.top = if (touches_top) (acc_extra_m.top + mbp_t) else total_row_half_diff;
            child_extra.bottom = if (touches_bottom) (acc_extra_m.bottom + mbp_b) else total_row_half_diff;
        }

        const child_share_cols = share_cols && li.subgrid_cols;
        const child_share_rows = share_rows && li.subgrid_rows;
        if (child_share_cols || child_share_rows) {
            collectSubgridContributions(
                store,
                li.node,
                owner_direct_idx,
                pc0,
                pc1,
                pr0,
                pr1,
                loc_c0,
                loc_r0,
                child_share_cols,
                child_share_rows,
                root_is_rtl,
                root_y_rtl,
                s_is_rtl,
                s_y_rtl,
                s_col_gap,
                s_row_gap,
                parent_inner_w,
                parent_inner_h,
                sub_span_inner_w,
                sub_span_inner_h,
                eff_col_names,
                eff_row_names,
                merged_areas.items,
                child_extra,
                total_col_half_diff,
                total_row_half_diff,
                out_items,
                depth + 1
            );
            if ((share_cols && !child_share_cols) || (share_rows && !child_share_rows)) {
                li.local_col_start = loc_c0;
                li.local_col_end = loc_c1;
                li.local_row_start = loc_r0;
                li.local_row_end = loc_r1;
                li.col_start = pc0;
                li.col_end = pc1;
                li.col_span = if (pc1 > pc0) (pc1 - pc0) else 1;
                li.row_start = pr0;
                li.row_end = pr1;
                li.row_span = if (pr1 > pr0) (pr1 - pr0) else 1;
                li.margin.left = li.margin.left + child_extra.left;
                li.margin.right = li.margin.right + child_extra.right;
                li.margin.top = li.margin.top + child_extra.top;
                li.margin.bottom = li.margin.bottom + child_extra.bottom;
                li.is_virtual_subgrid = true;
                li.skip_col_sizing = !(share_cols && !child_share_cols);
                li.skip_row_sizing = !(share_rows && !child_share_rows);
                li.owner_subgrid_item_idx = owner_direct_idx;
                li.owner_subgrid_node = sub_node;
                out_items.push(li) catch {};
            }
        } else {
            li.local_col_start = loc_c0;
            li.local_col_end = loc_c1;
            li.local_row_start = loc_r0;
            li.local_row_end = loc_r1;
            li.col_start = pc0;
            li.col_end = pc1;
            li.col_span = if (pc1 > pc0) (pc1 - pc0) else 1;
            li.row_start = pr0;
            li.row_end = pr1;
            li.row_span = if (pr1 > pr0) (pr1 - pr0) else 1;
            li.margin.left = li.margin.left + child_extra.left;
            li.margin.right = li.margin.right + child_extra.right;
            li.margin.top = li.margin.top + child_extra.top;
            li.margin.bottom = li.margin.bottom + child_extra.bottom;
            li.is_virtual_subgrid = true;
            li.skip_col_sizing = !share_cols;
            li.skip_row_sizing = !share_rows;
            li.owner_subgrid_item_idx = owner_direct_idx;
            li.owner_subgrid_node = sub_node;
            out_items.push(li) catch {};
        }
    }
}

/// Resolves standalone row track heights for a column-only subgrid (`subgrid_cols && !subgrid_rows`,
/// recursively descending into nested column-only subgrids) BEFORE parent Step 3.5 / Step 4 column
/// sizing so orthogonal (`vertical-lr`/`vertical-rl`) virtual items wrap at exact standalone row heights.
fn resolveColSubgridStandaloneRowHeights(
    store: *TaffyStore,
    sub_node: NodeId,
    owner_idx: usize,
    parent_area_h_opt: f32?,
    items: []GridItem,
    direct_item_count: usize,
    depth: u32
) {
    if (depth > 16) return;
    const s_norm = normalizeGridStyleForPhysicalAxes(store, sub_node);
    const s_style = s_norm.style;
    if (s_style.grid_subgrid_rows) {
        // Shared rows: propagate definite parent row span minus MBP into nested column-only subgrids
        const s_pad = resolveRectLp(s_style.padding, null);
        const s_border = resolveRectLp(s_style.border, null);
        const s_margin = resolveRectLpa(s_style.margin, null);
        const s_sb = resolveScrollbarGutter(s_style);
        const s_inset_h = rectVerticalSum(s_pad) + rectVerticalSum(s_border) + s_sb.height;
        const inner_h_opt: f32? = if (ph := parent_area_h_opt)
            f32Max(0.0, ph - s_margin.top - s_margin.bottom - s_inset_h)
        else
            null;
        if (ih := inner_h_opt) {
            let vi = direct_item_count;
            while (vi < items.len) : (vi += 1) {
                if (items[vi].owner_subgrid_node == sub_node && !items[vi].is_edge_strut && items[vi].skip_row_sizing) {
                    items[vi].standalone_area_h = ih;
                }
            }
        }
        const ch_cnt = store.nodes[sub_node as usize].children_len;
        let ci: usize = 0;
        while (ci < ch_cnt) : (ci += 1) {
            const cid = store.nodes[sub_node as usize].children[ci];
            const cst = store.getStyle(cid);
            if (cst.display == .Grid && !cst.contain.prohibitsSubgrid()) {
                const cn = normalizeGridStyleForPhysicalAxes(store, cid);
                if (cn.style.grid_subgrid_columns) {
                    resolveColSubgridStandaloneRowHeights(store, cid, owner_idx, inner_h_opt, items, direct_item_count, depth + 1);
                }
            }
        }
        return;
    }

    const s_pad = resolveRectLp(s_style.padding, null);
    const s_border = resolveRectLp(s_style.border, null);
    const s_margin = resolveRectLpa(s_style.margin, null);
    const s_sb = resolveScrollbarGutter(s_style);
    const s_pb_h = rectVerticalSum(s_pad) + rectVerticalSum(s_border);
    const s_inset_h = s_pb_h + s_sb.height;
    const s_exp = resolveNodeExplicitSize(s_style, null, parent_area_h_opt, 0.0, s_pb_h);
    const s_min = resolveNodeMinSize(s_style, null, parent_area_h_opt, 0.0, s_pb_h);
    const s_max = resolveNodeMaxSize(s_style, null, parent_area_h_opt, 0.0, s_pb_h);
    let sub_inner_h_opt: f32? = null;
    if (eh := s_exp.height) {
        const clamped_h = f32Max(s_inset_h, f32Clamp(eh, s_min.height, s_max.height));
        sub_inner_h_opt = f32Max(0.0, clamped_h - s_inset_h);
    } else if (ph := parent_area_h_opt) {
        const stretched_h = f32Max(s_inset_h, f32Clamp(ph - s_margin.top - s_margin.bottom, s_min.height, s_max.height));
        sub_inner_h_opt = f32Max(0.0, stretched_h - s_inset_h);
    }
    const sub_row_gap = s_style.gap.height.resolveOrZero(sub_inner_h_opt);
    const auto_rep = resolveAutoRepeatConstraint(sub_inner_h_opt, s_min.height, s_max.height, sub_inner_h_opt, s_inset_h);
    let exp_rows = expandTemplateTracks(store.allocator, s_style.grid_template_rows, sub_inner_h_opt, auto_rep.size, sub_row_gap, auto_rep.strategy);
    defer exp_rows.deinit();

    let max_r: usize = if (exp_rows.len > 0) exp_rows.len else 1;
    let vi = direct_item_count;
    while (vi < items.len) : (vi += 1) {
        if (items[vi].owner_subgrid_node == sub_node && !items[vi].is_edge_strut && items[vi].local_row_end > max_r) {
            max_r = items[vi].local_row_end;
        }
    }
    let s_tracks = ManagedVec<GridTrack>.init(store.allocator);
    defer s_tracks.deinit();
    let ri: usize = 0;
    while (ri < max_r) : (ri += 1) {
        if (ri < exp_rows.tracks.items.len) {
            s_tracks.push(exp_rows.tracks.items[ri]) catch return;
        } else {
            const imp = ri - exp_rows.tracks.items.len;
            const afn = if (s_style.grid_auto_rows_list.len > 0) s_style.grid_auto_rows_list[imp % s_style.grid_auto_rows_list.len] else s_style.grid_auto_rows;
            s_tracks.push(initGridTrack(afn, sub_inner_h_opt, false)) catch return;
        }
    }

    // Resolve definite / fr / stretched standalone row track heights when subgrid inner height is known
    let has_resolved_tracks = false;
    if (sih := sub_inner_h_opt) {
        const s_align = s_style.align_content orelse .Stretch;
        maximizeTracks(s_tracks.items, AvailableSpace.definite(sih), sub_row_gap);
        resolveFrTracks(s_tracks.items, sih, sub_row_gap, 0.0);
        stretchAutoTracks(s_tracks.items, null, sih, sub_row_gap, s_align);
        * = computeTrackOffsetsWithAlignment(s_tracks.items, sub_row_gap, sih, s_align, false);
        has_resolved_tracks = true;
    }

    vi = direct_item_count;
    while (vi < items.len) : (vi += 1) {
        if (items[vi].owner_subgrid_node == sub_node && !items[vi].is_edge_strut) {
            const lr0 = items[vi].local_row_start;
            const lr1 = items[vi].local_row_end;
            if (lr1 > lr0 && lr1 <= s_tracks.items.len) {
                if (has_resolved_tracks) {
                    const b = spanAreaBounds(s_tracks.items, lr0, lr1);
                    items[vi].standalone_area_h = f32Max(0.0, b.end - b.start);
                } else if (dh := definiteTrackSpanSize(s_tracks.items, lr0, lr1, sub_row_gap, sub_inner_h_opt, false)) {
                    items[vi].standalone_area_h = dh;
                }
            }
        }
    }

    // Recurse into direct child column-subgrids passing their resolved standalone row track height
    const ch_cnt = store.nodes[sub_node as usize].children_len;
    let ci: usize = 0;
    while (ci < ch_cnt) : (ci += 1) {
        const cid = store.nodes[sub_node as usize].children[ci];
        const cst = store.getStyle(cid);
        if (cst.display == .Grid && !cst.contain.prohibitsSubgrid()) {
            const cn = normalizeGridStyleForPhysicalAxes(store, cid);
            if (cn.style.grid_subgrid_columns) {
                let child_row_h: f32? = sub_inner_h_opt;
                if (s_tracks.items.len > 0) {
                    if (has_resolved_tracks) {
                        const b = spanAreaBounds(s_tracks.items, 0, 1);
                        child_row_h = f32Max(0.0, b.end - b.start);
                    } else if (dh := definiteTrackSpanSize(s_tracks.items, 0, 1, sub_row_gap, sub_inner_h_opt, false)) {
                        child_row_h = dh;
                    }
                }
                resolveColSubgridStandaloneRowHeights(store, cid, owner_idx, child_row_h, items, direct_item_count, depth + 1);
            }
        }
    }
}

/// Recursively resolves standalone column widths for row-subgrids (including nested subgrids that
/// mix `subgrid` and standalone column tracks, e.g. WPT `auto-track-sizing-002`) once parent columns
/// have finalized, updating `standalone_area_w` on virtual row-sizing items.
fn resolveRowSubgridStandaloneColWidths(
    store: *TaffyStore,
    sub_node: NodeId,
    owner_idx: usize,
    parent_area_w: f32,
    items: []GridItem,
    direct_item_count: usize,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput,
    depth: u32
) {
    if (depth > 16) return;
    const s_norm = normalizeGridStyleForPhysicalAxes(store, sub_node);
    const s_style = s_norm.style;
    const s_pad = resolveRectLp(s_style.padding, parent_area_w);
    const s_border = resolveRectLp(s_style.border, parent_area_w);
    const s_margin = resolveRectLpa(s_style.margin, parent_area_w);
    const s_sb = resolveScrollbarGutter(s_style);
    const s_pb_w = rectHorizontalSum(s_pad) + rectHorizontalSum(s_border);
    const s_inset_w = s_pb_w + s_sb.width;

    if (s_style.grid_subgrid_columns) {
        // Shared columns: subtract this subgrid's MBP from inherited width and recurse into nested row-subgrids.
        const m_l: f32 = if (s_style.margin.left.isAuto()) 0.0 else s_margin.left;
        const m_r: f32 = if (s_style.margin.right.isAuto()) 0.0 else s_margin.right;
        const sub_inner_w = f32Max(0.0, parent_area_w - m_l - m_r - s_inset_w);
        let vi = direct_item_count;
        while (vi < items.len) : (vi += 1) {
            if (items[vi].owner_subgrid_node == sub_node && !items[vi].is_edge_strut && depth > 0 && items[vi].skip_col_sizing) {
                items[vi].standalone_area_w = sub_inner_w;
            }
        }
        const ch_cnt = store.nodes[sub_node as usize].children_len;
        let ci: usize = 0;
        while (ci < ch_cnt) : (ci += 1) {
            const cid = store.nodes[sub_node as usize].children[ci];
            const cst = store.getStyle(cid);
            if (cst.display == .Grid && !cst.contain.prohibitsSubgrid()) {
                const cn = normalizeGridStyleForPhysicalAxes(store, cid);
                if (cn.style.grid_subgrid_rows) {
                    resolveRowSubgridStandaloneColWidths(store, cid, owner_idx, sub_inner_w, items, direct_item_count, compute_child, depth + 1);
                }
            }
        }
        return;
    }

    const s_exp = resolveNodeExplicitSize(s_style, parent_area_w, null, s_pb_w, 0.0);
    const s_min = resolveNodeMinSize(s_style, parent_area_w, null, s_pb_w, 0.0);
    const s_max = resolveNodeMaxSize(s_style, parent_area_w, null, s_pb_w, 0.0);
    const outer_w = if (ew := s_exp.width)
        f32Max(s_inset_w, f32Clamp(ew, s_min.width, s_max.width))
    else
        f32Max(s_inset_w, f32Clamp(parent_area_w - s_margin.left - s_margin.right, s_min.width, s_max.width));
    const sub_inner_w = f32Max(0.0, outer_w - s_inset_w);
    const sub_col_gap = s_style.gap.width.resolveOrZero(sub_inner_w);

    const auto_rep = resolveAutoRepeatConstraint(sub_inner_w, s_min.width, s_max.width, sub_inner_w, s_inset_w);
    let exp_cols = expandTemplateTracks(store.allocator, s_style.grid_template_columns, sub_inner_w, auto_rep.size, sub_col_gap, auto_rep.strategy);
    defer exp_cols.deinit();
    let max_c: usize = if (exp_cols.len > 0) exp_cols.len else 1;
    let vi = direct_item_count;
    while (vi < items.len) : (vi += 1) {
        if (items[vi].owner_subgrid_node == sub_node && !items[vi].is_edge_strut && items[vi].local_col_end > max_c) {
            max_c = items[vi].local_col_end;
        }
    }
    let s_tracks = ManagedVec<GridTrack>.init(store.allocator);
    defer s_tracks.deinit();
    let ci: usize = 0;
    while (ci < max_c) : (ci += 1) {
        if (ci < exp_cols.tracks.items.len) {
            s_tracks.push(exp_cols.tracks.items[ci]) catch return;
        } else {
            const imp = ci - exp_cols.tracks.items.len;
            const afn = if (s_style.grid_auto_columns_list.len > 0) s_style.grid_auto_columns_list[imp % s_style.grid_auto_columns_list.len] else s_style.grid_auto_columns;
            s_tracks.push(initGridTrack(afn, sub_inner_w, false)) catch return;
        }
    }
    // CSS Grid §11.5: size intrinsic standalone columns using min-content -> base_size and
    // max-content -> growth_limit, then maximizeTracks against definite(sub_inner_w) so long
    // wrappable text does not leak unwrapped max-content widths into parent row sizing
    // (WPT auto-track-sizing-001, subgrid-item-block-size-001).
    initSpan1PlannedLimits(s_tracks.items);
    vi = direct_item_count;
    while (vi < items.len) : (vi += 1) {
        if (items[vi].owner_subgrid_node == sub_node && !items[vi].is_edge_strut) {
            const lc0 = items[vi].local_col_start;
            const lc1 = items[vi].local_col_end;
            if (lc1 == lc0 + 1 && lc0 < s_tracks.items.len && isIntrinsicTrack(s_tracks.items[lc0].func)) {
                const tr = s_tracks.items[lc0];
                if (!tr.is_collapsed) {
                    const m_h = items[vi].margin.left + items[vi].margin.right;
                    const c_st = store.getStyle(items[vi].node);
                    const cyclic_pct_w = c_st.size.width.kind == .Percent;
                    const max_w_eff: f32? = if (cyclic_pct_w && c_st.max_size.width.kind == .Percent) null else items[vi].max_w;
                    let min_c_w: f32 = 0.0;
                    let max_c_w: f32 = 0.0;
                    if (items[vi].exp_w != null && !cyclic_pct_w) {
                        const ew = items[vi].exp_w.?;
                        const cw = f32Max(0.0, f32Max(items[vi].pb_w, f32Clamp(ew, items[vi].min_w, max_w_eff)) + m_h);
                        min_c_w = cw;
                        max_c_w = cw;
                    } else {
                        const min_out = compute_child(store, items[vi].node, LayoutInput{
                            run_mode: .ComputeSize,
                            known_width: null,
                            known_height: items[vi].exp_h,
                            parent_width: if (cyclic_pct_w) null else sub_inner_w,
                            parent_height: null,
                            avail_width: AvailableSpace.minContent(),
                            avail_height: AvailableSpace.maxContent(),
                        });
                        min_c_w = f32Max(0.0, f32Max(items[vi].pb_w, f32Clamp(min_out.size.width, items[vi].min_w, max_w_eff)) + m_h);
                        const max_out = compute_child(store, items[vi].node, LayoutInput{
                            run_mode: .ComputeSize,
                            known_width: null,
                            known_height: items[vi].exp_h,
                            parent_width: if (cyclic_pct_w) null else sub_inner_w,
                            parent_height: null,
                            avail_width: AvailableSpace.maxContent(),
                            avail_height: AvailableSpace.maxContent(),
                        });
                        max_c_w = f32Max(min_c_w, f32Max(0.0, f32Max(items[vi].pb_w, f32Clamp(max_out.size.width, items[vi].min_w, max_w_eff)) + m_h));
                    }

                    const is_scroll_x = items[vi].overflow_x.isScrollContainer();
                    const has_fixed_max = !tr.func.isFlexible() && tr.fit_content_limit == null && !isIntrinsicMaxTrack(tr.func, sub_inner_w) && tr.growth_limit < INF_TRACK * 0.5;
                    let auto_min_w: f32 = if (mw := items[vi].min_w)
                        f32Max(0.0, f32Max(items[vi].pb_w, mw) + m_h)
                    else if (is_scroll_x)
                        f32Max(0.0, items[vi].pb_w + m_h)
                    else
                        min_c_w;
                    if (items[vi].min_w == null && has_fixed_max) {
                        auto_min_w = f32Min(auto_min_w, tr.growth_limit);
                    }

                    const mk = trackMinKind(tr.func);
                    if (mk == .MinContent) {
                        const d = min_c_w - tr.base_size;
                        if (d > s_tracks.items[lc0].planned_base_increase) {
                            s_tracks.items[lc0].planned_base_increase = d;
                        }
                    } else if (mk == .MaxContent) {
                        const d = max_c_w - tr.base_size;
                        if (d > s_tracks.items[lc0].planned_base_increase) {
                            s_tracks.items[lc0].planned_base_increase = d;
                        }
                    } else if (isIntrinsicMinTrack(tr.func, sub_inner_w)) {
                        const d = auto_min_w - tr.base_size;
                        if (d > s_tracks.items[lc0].planned_base_increase) {
                            s_tracks.items[lc0].planned_base_increase = d;
                        }
                    }

                    if (isFitContentLikeTrack(tr)) {
                        const fc_lim = tr.fitContentLimitedGrowthLimit();
                        const fc_target = f32Min(max_c_w, fc_lim);
                        if (tr.fit_content_limit == null) {
                            const d = f32Max(if (!is_scroll_x) auto_min_w else 0.0, fc_target) - tr.base_size;
                            if (d > s_tracks.items[lc0].planned_base_increase) {
                                s_tracks.items[lc0].planned_base_increase = d;
                            }
                        } else {
                            if (fc_target > s_tracks.items[lc0].planned_limit_increase) {
                                s_tracks.items[lc0].planned_limit_increase = fc_target;
                            }
                        }
                    } else if (isMaxContentMaxTrack(tr.func, sub_inner_w)) {
                        if (max_c_w > s_tracks.items[lc0].planned_limit_increase) {
                            s_tracks.items[lc0].planned_limit_increase = max_c_w;
                        }
                    } else if (isIntrinsicMaxTrack(tr.func, sub_inner_w)) {
                        if (min_c_w > s_tracks.items[lc0].planned_limit_increase) {
                            s_tracks.items[lc0].planned_limit_increase = min_c_w;
                        }
                    }
                }
            }
        }
    }
    flushSpan1LimitIncreases(s_tracks.items);
    flushPlannedBaseIncreases(s_tracks.items);
    const s_align = justifyToAlignContent(s_style.justify_content);
    maximizeTracks(s_tracks.items, AvailableSpace.definite(sub_inner_w), sub_col_gap);
    resolveFrTracks(s_tracks.items, sub_inner_w, sub_col_gap, 0.0);
    stretchAutoTracks(s_tracks.items, null, sub_inner_w, sub_col_gap, s_align);
    * = computeTrackOffsetsWithAlignment(s_tracks.items, sub_col_gap, sub_inner_w, s_align, s_style.direction == .Rtl);

    vi = direct_item_count;
    while (vi < items.len) : (vi += 1) {
        if (items[vi].owner_subgrid_node == sub_node && !items[vi].is_edge_strut) {
            const b = spanAreaBounds(s_tracks.items, items[vi].local_col_start, items[vi].local_col_end);
            items[vi].standalone_area_w = f32Max(0.0, b.end - b.start);
        }
    }

    // Recurse into direct child row-subgrids with their resolved standalone column width
    const ch_cnt = store.nodes[sub_node as usize].children_len;
    let cki: usize = 0;
    while (cki < ch_cnt) : (cki += 1) {
        const cid = store.nodes[sub_node as usize].children[cki];
        const cst = store.getStyle(cid);
        if (cst.display == .Grid && !cst.contain.prohibitsSubgrid()) {
            const cn = normalizeGridStyleForPhysicalAxes(store, cid);
            if (cn.style.grid_subgrid_rows) {
                const c_area_w = if (s_tracks.items.len > 0)
                    f32Max(0.0, spanAreaBounds(s_tracks.items, 0, 1).end - spanAreaBounds(s_tracks.items, 0, 1).start)
                else
                    sub_inner_w;
                resolveRowSubgridStandaloneColWidths(store, cid, owner_idx, c_area_w, items, direct_item_count, compute_child, depth + 1);
            }
        }
    }
}

/// Core CSS Grid layout engine (100% backwards-compatible public entrypoint).
pub fn computeGridLayout(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    return computeGridLayoutInternal(store, node_id, input, null, compute_child);
}

/// Builds a `SubgridContext` inheriting finalized parent tracks, gaps, named lines, areas,
/// and baseline-sharing groups for a direct subgrid child, and invokes `computeGridLayoutInternal`.
fn computeSubgridChildWithContext(
    store: *TaffyStore,
    item: GridItem,
    cinput: LayoutInput,
    area_w: f32,
    area_h: f32,
    col_tracks: []const GridTrack,
    row_tracks: []const GridTrack,
    col_gap: f32,
    row_gap: f32,
    eff_col_names: []const NamedGridLine,
    eff_row_names: []const NamedGridLine,
    areas_slice: []const GridTemplateArea,
    col_bl_groups: []const TrackBaselineGroup,
    row_bl_groups: []const TrackBaselineGroup,
    is_rtl: bool,
    self_y_rtl: bool,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    const c0 = item.col_start;
    const c1 = item.col_end;
    const r0 = item.row_start;
    const r1 = item.row_end;
    const cs_n = normalizeGridStyleForPhysicalAxes(store, item.node);
    const cs_st = cs_n.style;
    const cs_pad = resolveRectLp(cs_st.padding, area_w);
    const cs_bdr = resolveRectLp(cs_st.border, area_w);
    const cs_sb = resolveScrollbarGutter(cs_st);
    const cs_is_rtl = cs_st.direction == .Rtl;
    const cs_mbp_l = item.margin.left + cs_bdr.left + cs_pad.left + (if (cs_is_rtl) cs_sb.width else 0.0);
    const cs_mbp_r = item.margin.right + cs_bdr.right + cs_pad.right + (if (cs_is_rtl) 0.0 else cs_sb.width);
    const cs_mbp_t = item.margin.top + cs_bdr.top + cs_pad.top;
    const cs_mbp_b = item.margin.bottom + cs_bdr.bottom + cs_pad.bottom + cs_sb.height;
    // CSS Grid L2 §2.5 / CSS Align §8: `%` gap on a subgrid resolves against its spanned inner box size.
    const cs_spanned_inner_w = f32Max(0.0, area_w - cs_mbp_l - cs_mbp_r);
    const cs_spanned_inner_h = f32Max(0.0, area_h - cs_mbp_t - cs_mbp_b);
    const cs_cgap_basis = if (cs_st.gap.width.kind == .Percent && cs_spanned_inner_w > 0.0) cs_spanned_inner_w else area_w;
    const cs_rgap_basis = if (cs_st.gap.height.kind == .Percent && cs_spanned_inner_h > 0.0) cs_spanned_inner_h else area_h;
    const cs_cgap = if (item.subgrid_cols && cs_st.grid_subgrid_column_gap_inherit) col_gap else cs_st.gap.width.resolveOrZero(cs_cgap_basis);
    const cs_rgap = if (item.subgrid_rows && cs_st.grid_subgrid_row_gap_inherit) row_gap else cs_st.gap.height.resolveOrZero(cs_rgap_basis);

    let cs_own_a = parseGridTemplateAreasDetailed(store.allocator, cs_st.grid_template_areas);
    defer cs_own_a.deinit();
    const cs_own_as: []const GridTemplateArea = if (cs_own_a.len > 0) cs_own_a.areas[0..cs_own_a.len] else [];
    let cs_ma = mergeSubgridAreas(
        store.allocator,
        cs_own_as,
        areas_slice,
        item.subgrid_cols,
        c0,
        c1 - c0,
        item.subgrid_flip_col,
        item.subgrid_rows,
        r0,
        r1 - r0,
        item.subgrid_flip_row
    );
    defer cs_ma.deinit();

    let inh_cols = if (item.subgrid_cols)
        buildInheritedSubgridTracks(store.allocator, col_tracks, c0, c1, col_gap, cs_cgap, cs_mbp_l, cs_mbp_r, is_rtl, item.subgrid_flip_col)
    else
        ManagedVec<GridTrack>.init(store.allocator);
    defer inh_cols.deinit();
    let inh_col_names = if (item.subgrid_cols)
        mergeSubgridNamedLines(store.allocator, eff_col_names, areas_slice, true, c0, c1 - c0, item.subgrid_flip_col, cs_st.grid_template_column_names, cs_st.grid_subgrid_column_line_names_raw, cs_st.grid_subgrid_column_repeat_names, cs_st.grid_subgrid_column_repeat_period, cs_ma.items)
    else
        ManagedVec<NamedGridLine>.init(store.allocator);
    defer inh_col_names.deinit();
    let inh_col_bl = if (item.subgrid_cols)
        buildInheritedSubgridBaselineGroups(store.allocator, col_bl_groups, c0, c1, col_gap, cs_cgap, cs_mbp_l, cs_mbp_r, is_rtl, item.subgrid_flip_col)
    else
        ManagedVec<TrackBaselineGroup>.init(store.allocator);
    defer inh_col_bl.deinit();

    let inh_rows = if (item.subgrid_rows)
        buildInheritedSubgridTracks(store.allocator, row_tracks, r0, r1, row_gap, cs_rgap, cs_mbp_t, cs_mbp_b, self_y_rtl, item.subgrid_flip_row)
    else
        ManagedVec<GridTrack>.init(store.allocator);
    defer inh_rows.deinit();
    let inh_row_names = if (item.subgrid_rows)
        mergeSubgridNamedLines(store.allocator, eff_row_names, areas_slice, false, r0, r1 - r0, item.subgrid_flip_row, cs_st.grid_template_row_names, cs_st.grid_subgrid_row_line_names_raw, cs_st.grid_subgrid_row_repeat_names, cs_st.grid_subgrid_row_repeat_period, cs_ma.items)
    else
        ManagedVec<NamedGridLine>.init(store.allocator);
    defer inh_row_names.deinit();
    let inh_row_bl = if (item.subgrid_rows)
        buildInheritedSubgridBaselineGroups(store.allocator, row_bl_groups, r0, r1, row_gap, cs_rgap, cs_mbp_t, cs_mbp_b, self_y_rtl, item.subgrid_flip_row)
    else
        ManagedVec<TrackBaselineGroup>.init(store.allocator);
    defer inh_row_bl.deinit();

    const child_sg_ctx = SubgridContext{
        cols: SubgridAxisOverride{
            active: item.subgrid_cols,
            tracks: inh_cols.items,
            gap: cs_cgap,
            names: inh_col_names.items,
            areas: cs_ma.items,
            flip_axis: item.subgrid_flip_col,
            bl_groups: inh_col_bl.items,
        },
        rows: SubgridAxisOverride{
            active: item.subgrid_rows,
            tracks: inh_rows.items,
            gap: cs_rgap,
            names: inh_row_names.items,
            areas: cs_ma.items,
            flip_axis: item.subgrid_flip_row,
            bl_groups: inh_row_bl.items,
        },
    };
    return computeGridLayoutInternal(store, item.node, cinput, &child_sg_ctx, compute_child);
}

fn computeGridLayoutInternal(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    subgrid_ctx_opt: (*const SubgridContext)?,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    const norm_self = normalizeGridStyleForPhysicalAxes(store, node_id);
    const style = norm_self.style;
    const sg_has_cols = if (sg := subgrid_ctx_opt) sg.cols.active else false;
    const sg_has_rows = if (sg := subgrid_ctx_opt) sg.rows.active else false;
    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    const margin = resolveRectLpa(style.margin, input.parent_width);
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);
    // The space reserved for scrollbars in each axis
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
    // CSS Grid L2 §2.6: Subgrid ignores size / min-size / max-size on subgridded axes.
    if (sg_has_cols) {
        exp_s.width = null;
        min_s.width = null;
        max_s.width = null;
    }
    if (sg_has_rows) {
        exp_s.height = null;
        min_s.height = null;
        max_s.height = null;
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

    const col_gap = if (sg_has_cols) subgrid_ctx_opt.?.cols.gap else style.gap.width.resolveOrZero(inner_w);
    const row_gap = if (sg_has_rows) subgrid_ctx_opt.?.rows.gap else style.gap.height.resolveOrZero(inner_h);

    // 0. Expand explicit column & row templates (or adopt inherited subgrid track count)
    let exp_col_tracks = if (sg_has_cols)
        ExpandedTracks{ tracks: ManagedVec<GridTrack>.init(store.allocator), len: subgrid_ctx_opt.?.cols.tracks.len }
    else
        expandTemplateTracks(
            store.allocator,
            style.grid_template_columns,
            inner_w,
            auto_rep_w.size,
            col_gap,
            auto_rep_w.strategy
        );
    defer exp_col_tracks.deinit();
    let exp_row_tracks = if (sg_has_rows)
        ExpandedTracks{ tracks: ManagedVec<GridTrack>.init(store.allocator), len: subgrid_ctx_opt.?.rows.tracks.len }
    else
        expandTemplateTracks(
            store.allocator,
            style.grid_template_rows,
            inner_h,
            auto_rep_h.size,
            row_gap,
            auto_rep_h.strategy
        );
    defer exp_row_tracks.deinit();

    // 0b. Parse grid-template-areas & resolve effective named lines (including inherited subgrid lines/areas)
    let parsed_areas = parseGridTemplateAreasDetailed(store.allocator, style.grid_template_areas);
    defer parsed_areas.deinit();
    const own_areas_slice: []const GridTemplateArea = if (parsed_areas.len > 0) parsed_areas.areas[0..parsed_areas.len] else [];
    const areas_slice: []const GridTemplateArea = if (sg_has_cols && subgrid_ctx_opt.?.cols.areas.len > 0)
        subgrid_ctx_opt.?.cols.areas
    else if (sg_has_rows && subgrid_ctx_opt.?.rows.areas.len > 0)
        subgrid_ctx_opt.?.rows.areas
    else
        own_areas_slice;

    const eff_col_names: []const NamedGridLine = if (sg_has_cols)
        subgrid_ctx_opt.?.cols.names
    else
        style.grid_template_column_names;
    const eff_row_names: []const NamedGridLine = if (sg_has_rows)
        subgrid_ctx_opt.?.rows.names
    else
        style.grid_template_row_names;

    const explicit_cols = if (sg_has_cols)
        @max(@as(usize, 1), subgrid_ctx_opt.?.cols.tracks.len)
    else if (exp_col_tracks.len >= parsed_areas.col_count)
        exp_col_tracks.len
    else
        parsed_areas.col_count;
    const explicit_rows = if (sg_has_rows)
        @max(@as(usize, 1), subgrid_ctx_opt.?.rows.tracks.len)
    else if (exp_row_tracks.len >= parsed_areas.row_count)
        exp_row_tracks.len
    else
        parsed_areas.row_count;

    const child_count = store.nodes[node_id as usize].children_len;
    let items_vec = ManagedVec<GridItem>.init(store.allocator);
    defer items_vec.deinit();
    let oz_placements_vec = ManagedVec<ItemOzPlacement>.init(store.allocator);
    defer oz_placements_vec.deinit();

    let num_cols: usize = if (explicit_cols > 0) explicit_cols else 1;
    let num_rows: usize = if (explicit_rows > 0) explicit_rows else 1;
    let has_any_subgrid_child = false;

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

        const c_justify_s = if (norm_self.transposed) cstyle.align_self else cstyle.justify_self;
        const c_align_s = if (norm_self.transposed) cstyle.justify_self else cstyle.align_self;
        item.justify_self = resolveAlignSelf(c_justify_s, style.justify_items, .Stretch);
        item.align_self = resolveAlignSelf(c_align_s, style.align_items, .Stretch);
        item.align_content = cstyle.align_content;
        item.is_block_container = (cstyle.display == .Block || cstyle.is_block_container);
        item.writing_mode = cstyle.writing_mode;
        item.is_replaced = cstyle.is_replaced;
        item.suppresses_baseline = cstyle.contain.suppressesBaseline();

        // Detect CSS Grid Level 2 subgrid child & apply §2.6 subgridded-axis sizing overrides
        if (cstyle.display == .Grid && !cstyle.contain.prohibitsSubgrid()) {
            const c_norm = normalizeGridStyleForPhysicalAxes(store, cid);
            item.subgrid_cols = c_norm.style.grid_subgrid_columns;
            item.subgrid_rows = c_norm.style.grid_subgrid_rows;
            if (item.subgrid_cols || item.subgrid_rows) {
                has_any_subgrid_child = true;
                item.subgrid_flip_col = (c_norm.style.direction == .Rtl) != (style.direction == .Rtl);
                const self_y_rtl_chk = (norm_self.transposed && norm_self.orig_dir_rtl)
                    || (!norm_self.transposed && style.writing_mode == .VerticalLr && style.direction == .Rtl);
                const child_y_rtl_chk = (c_norm.transposed && c_norm.orig_dir_rtl)
                    || (!c_norm.transposed && c_norm.style.writing_mode == .VerticalLr && c_norm.style.direction == .Rtl);
                item.subgrid_flip_row = child_y_rtl_chk != self_y_rtl_chk;
            }
            if (item.subgrid_cols) {
                item.exp_w = null;
                item.min_w = null;
                item.max_w = null;
                if (item.justify_self != .Baseline && item.justify_self != .LastBaseline) {
                    item.justify_self = .Stretch;
                }
                item.margin_left_auto = false;
                item.margin_right_auto = false;
                if (cstyle.margin.left.isAuto()) item.margin.left = 0.0;
                if (cstyle.margin.right.isAuto()) item.margin.right = 0.0;
                item.skip_col_sizing = true;
            }
            if (item.subgrid_rows) {
                item.exp_h = null;
                item.min_h = null;
                item.max_h = null;
                if (item.align_self != .Baseline && item.align_self != .LastBaseline) {
                    item.align_self = .Stretch;
                }
                item.margin_top_auto = false;
                item.margin_bottom_auto = false;
                if (cstyle.margin.top.isAuto()) item.margin.top = 0.0;
                if (cstyle.margin.bottom.isAuto()) item.margin.bottom = 0.0;
                item.skip_row_sizing = true;
            }
        }

        let c_col_pl = if (norm_self.transposed) cstyle.grid_row else cstyle.grid_column;
        let c_row_pl = if (norm_self.transposed) cstyle.grid_column else cstyle.grid_row;
        if (sg_has_cols) {
            c_col_pl = clampSubgridPlacementAxis(c_col_pl, explicit_cols, eff_col_names, areas_slice, true);
        }
        if (sg_has_rows) {
            c_row_pl = clampSubgridPlacementAxis(c_row_pl, explicit_rows, eff_row_names, areas_slice, false);
        }

        const col_area_opt = findNamedAreaForAxis(areas_slice, cstyle.grid_area, true);
        const row_area_opt = findNamedAreaForAxis(areas_slice, cstyle.grid_area, false);

        // Resolve column placement (explicit line / named line / area fallback)
        const cs_opt = resolveExplicitLineWithNames(
            c_col_pl.start,
            explicit_cols,
            eff_col_names,
            areas_slice,
            true,
            false
        );
        const ce_opt = resolveExplicitLineWithNames(
            c_col_pl.end,
            explicit_cols,
            eff_col_names,
            areas_slice,
            true,
            true
        );
        item.col_span = resolvePlacementSpan(c_col_pl);
        if (item.subgrid_cols && c_col_pl.start.kind == .Auto && c_col_pl.end.kind == .Auto) {
            const c_norm_sp = normalizeGridStyleForPhysicalAxes(store, cid);
            const auto_sp = subgridAutoSpanFromLineNames(
                c_norm_sp.style.grid_subgrid_column_line_names_raw,
                c_norm_sp.style.grid_template_column_names
            );
            item.col_span = if (sg_has_cols && auto_sp > explicit_cols) explicit_cols else auto_sp;
        }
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
            } else if (c_col_pl.end.isNamedSpan()) {
                item.col_end = resolveNamedSpanForward(
                    cs,
                    c_col_pl.end,
                    eff_col_names,
                    areas_slice,
                    true
                );
            } else {
                item.col_end = cs + item.col_span;
            }
            if (sg_has_cols) {
                if (item.col_start >= explicit_cols) item.col_start = explicit_cols - 1;
                if (item.col_end > explicit_cols) item.col_end = explicit_cols;
                if (item.col_end <= item.col_start) item.col_end = item.col_start + 1;
            }
            item.col_span = item.col_end - item.col_start;
            item.has_col = true;
            if (!sg_has_cols && item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (ce := ce_opt) {
            const span = if (sg_has_cols && item.col_span > explicit_cols) explicit_cols else item.col_span;
            item.col_start = if (ce >= span) (ce - span) else 0;
            item.col_end = item.col_start + span;
            if (sg_has_cols && item.col_end > explicit_cols) {
                item.col_end = explicit_cols;
                item.col_start = if (explicit_cols >= span) (explicit_cols - span) else 0;
            }
            item.col_span = item.col_end - item.col_start;
            item.has_col = true;
            if (!sg_has_cols && item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (area := col_area_opt) {
            item.col_start = (area.column_start - 1) as usize;
            item.col_end = (area.column_end - 1) as usize;
            if (item.col_end <= item.col_start) {
                item.col_end = item.col_start + 1;
            }
            if (sg_has_cols) {
                if (item.col_start >= explicit_cols) item.col_start = explicit_cols - 1;
                if (item.col_end > explicit_cols) item.col_end = explicit_cols;
                if (item.col_end <= item.col_start) item.col_end = item.col_start + 1;
            }
            item.col_span = item.col_end - item.col_start;
            item.has_col = true;
            if (!sg_has_cols && item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else {
            if (sg_has_cols && item.col_span > explicit_cols) {
                item.col_span = explicit_cols;
            } else if (!sg_has_cols && item.col_span > num_cols) {
                num_cols = item.col_span;
            }
        }

        // Resolve row placement (explicit line / named line / area fallback)
        const rs_opt = resolveExplicitLineWithNames(
            c_row_pl.start,
            explicit_rows,
            eff_row_names,
            areas_slice,
            false,
            false
        );
        const re_opt = resolveExplicitLineWithNames(
            c_row_pl.end,
            explicit_rows,
            eff_row_names,
            areas_slice,
            false,
            true
        );
        item.row_span = resolvePlacementSpan(c_row_pl);
        if (item.subgrid_rows && c_row_pl.start.kind == .Auto && c_row_pl.end.kind == .Auto) {
            const c_norm_sp = normalizeGridStyleForPhysicalAxes(store, cid);
            const auto_sp = subgridAutoSpanFromLineNames(
                c_norm_sp.style.grid_subgrid_row_line_names_raw,
                c_norm_sp.style.grid_template_row_names
            );
            item.row_span = if (sg_has_rows && auto_sp > explicit_rows) explicit_rows else auto_sp;
        }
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
            } else if (c_row_pl.end.isNamedSpan()) {
                item.row_end = resolveNamedSpanForward(
                    rs,
                    c_row_pl.end,
                    eff_row_names,
                    areas_slice,
                    false
                );
            } else {
                item.row_end = rs + item.row_span;
            }
            if (sg_has_rows) {
                if (item.row_start >= explicit_rows) item.row_start = explicit_rows - 1;
                if (item.row_end > explicit_rows) item.row_end = explicit_rows;
                if (item.row_end <= item.row_start) item.row_end = item.row_start + 1;
            }
            item.row_span = item.row_end - item.row_start;
            item.has_row = true;
            if (!sg_has_rows && item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (re := re_opt) {
            const span = if (sg_has_rows && item.row_span > explicit_rows) explicit_rows else item.row_span;
            item.row_start = if (re >= span) (re - span) else 0;
            item.row_end = item.row_start + span;
            if (sg_has_rows && item.row_end > explicit_rows) {
                item.row_end = explicit_rows;
                item.row_start = if (explicit_rows >= span) (explicit_rows - span) else 0;
            }
            item.row_span = item.row_end - item.row_start;
            item.has_row = true;
            if (!sg_has_rows && item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (area := row_area_opt) {
            item.row_start = (area.row_start - 1) as usize;
            item.row_end = (area.row_end - 1) as usize;
            if (item.row_end <= item.row_start) {
                item.row_end = item.row_start + 1;
            }
            if (sg_has_rows) {
                if (item.row_start >= explicit_rows) item.row_start = explicit_rows - 1;
                if (item.row_end > explicit_rows) item.row_end = explicit_rows;
                if (item.row_end <= item.row_start) item.row_end = item.row_start + 1;
            }
            item.row_span = item.row_end - item.row_start;
            item.has_row = true;
            if (!sg_has_rows && item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else {
            if (sg_has_rows && item.row_span > explicit_rows) {
                item.row_span = explicit_rows;
            } else if (!sg_has_rows && item.row_span > num_rows) {
                num_rows = item.row_span;
            }
        }

        oz_placements_vec.push(ItemOzPlacement{
            horizontal: Line<OriginZeroPlacement>{
                start: placementToOriginZero(c_col_pl.start, explicit_cols, eff_col_names, areas_slice, true, false),
                end: placementToOriginZero(c_col_pl.end, explicit_cols, eff_col_names, areas_slice, true, true),
            },
            vertical: Line<OriginZeroPlacement>{
                start: placementToOriginZero(c_row_pl.start, explicit_rows, eff_row_names, areas_slice, false, false),
                end: placementToOriginZero(c_row_pl.end, explicit_rows, eff_row_names, areas_slice, false, true),
            },
        }) catch return LayoutOutput.fromSize(inset_w, inset_h);
        items_vec.push(item) catch return LayoutOutput.fromSize(inset_w, inset_h);
        ci += 1;
    }

    const direct_item_count = items_vec.items.len;
    const size_estimate = computeGridSizeEstimate(
        explicit_cols as u16,
        explicit_rows as u16,
        oz_placements_vec.items
    );
    if (!sg_has_cols) {
        const est_cols = size_estimate.columns.totalTracks();
        if (est_cols > num_cols) {
            num_cols = est_cols;
        }
    }
    if (!sg_has_rows) {
        const est_rows = size_estimate.rows.totalTracks();
        if (est_rows > num_rows) {
            num_rows = est_rows;
        }
    }

    // Estimate upper bound for implicit rows/cols during auto-placement
    // type CustomIdent<'a> = <<Tree as LayoutPartialTree>::CoreContainerStyle<'_> as CoreStyle>::CustomIdent;
    // `items` is in document order from here on (placement only fills in each item's grid area). The track
    // sizing and baseline passes sort references to the items rather than the items themselves.
    // Emit out-of-flow children as candidates for the out-of-flow positioning pass
    // (`compute_oof_layout`), which lays out those for which this grid is the containing
    // block after this algorithm has run (resolving their grid areas from the detailed grid
    // info recorded below).
    // 3. Determine the number of columns in the implicit grid
    // By the time we get to this point in the execution, this is actually already accounted for:
    //
    // 3.1 Start with the columns from the explicit grid
    //        => Handled by grid size estimate which is used to pre-size the GridOccupancyMatrix
    //
    // 3.2 Among all the items with a definite column position (explicitly positioned items, items positioned in the previous step,
    //     and items not yet positioned but with a definite column) add columns to the beginning and end of the implicit grid as necessary
    //     to accommodate those items.
    //        => Handled by expand_to_fit_range which expands the GridOccupancyMatrix as necessary
    //            -> Called by mark_area_as
    //            -> Called by record_grid_placement
    //
    // 3.3 If the largest column span among all the items without a definite column position is larger than the width of
    //     the implicit grid, add columns to the end of the implicit grid to accommodate that column span.
    //        => Handled by grid size estimate which is used to pre-size the GridOccupancyMatrix
    // 4. Position the remaining grid items
    // (which either have definite position only in the secondary axis or indefinite positions in both axis)
    const is_col_flow = style.grid_auto_flow.isColumn();
    const is_dense = style.grid_auto_flow.isDense();
    let max_cols = num_cols;
    let max_rows = num_rows;
    {
        let sum_cspan: usize = 0;
        let sum_rspan: usize = 0;
        let k: usize = 0;
        while (k < direct_item_count) {
            sum_cspan += items_vec.items[k].col_span;
            sum_rspan += items_vec.items[k].row_span;
            k += 1;
        }
        if (is_col_flow && !sg_has_cols) {
            max_cols = num_cols + sum_cspan;
        } else if (!is_col_flow && !sg_has_rows) {
            max_rows = num_rows + sum_rspan;
        }
    }

    // 2. Occupancy-based Grid Placement (Pass 2a: definite both, Pass 2b: definite one, Pass 2c: sparse/dense auto)
    let occ_vec = ManagedVec<bool>.init(store.allocator);
    defer occ_vec.deinit();
    const occ_total = max_cols * max_rows;
    {
        let oi: usize = 0;
        while (oi < occ_total) : (oi += 1) {
            occ_vec.push(false) catch return LayoutOutput.fromSize(inset_w, inset_h);
        }
    }
    let occ = occ_vec.items;

    // Pass 2a: Definite both axes
    let k: usize = 0;
    while (k < direct_item_count) {
        if (items_vec.items[k].has_col && items_vec.items[k].has_row) {
            markRegion(occ, max_cols, items_vec.items[k].col_start, items_vec.items[k].row_start, items_vec.items[k].col_span, items_vec.items[k].row_span);
        }
        k += 1;
    }

    // Pass 2b: CSS Grid §8.5 Step 2 — place items locked to a given primary-axis track only
    k = 0;
    while (k < direct_item_count) {
        if (!is_col_flow && items_vec.items[k].has_row && !items_vec.items[k].has_col) {
            let placed = false;
            let c: usize = 0;
            while (c + items_vec.items[k].col_span <= max_cols) {
                if (isRegionFree(occ, max_cols, max_rows, c, items_vec.items[k].row_start, items_vec.items[k].col_span, items_vec.items[k].row_span)) {
                    items_vec.items[k].col_start = c;
                    items_vec.items[k].col_end = c + items_vec.items[k].col_span;
                    items_vec.items[k].has_col = true;
                    markRegion(occ, max_cols, items_vec.items[k].col_start, items_vec.items[k].row_start, items_vec.items[k].col_span, items_vec.items[k].row_span);
                    if (!sg_has_cols && items_vec.items[k].col_end > num_cols) {
                        num_cols = items_vec.items[k].col_end;
                    }
                    placed = true;
                    break;
                }
                c += 1;
            }
            if (!placed) {
                const cs = if (max_cols >= items_vec.items[k].col_span) (max_cols - items_vec.items[k].col_span) else 0;
                items_vec.items[k].col_start = cs;
                items_vec.items[k].col_end = cs + items_vec.items[k].col_span;
                items_vec.items[k].has_col = true;
            }
        } else if (is_col_flow && items_vec.items[k].has_col && !items_vec.items[k].has_row) {
            let placed = false;
            let r: usize = 0;
            while (r + items_vec.items[k].row_span <= max_rows) {
                if (isRegionFree(occ, max_cols, max_rows, items_vec.items[k].col_start, r, items_vec.items[k].col_span, items_vec.items[k].row_span)) {
                    items_vec.items[k].row_start = r;
                    items_vec.items[k].row_end = r + items_vec.items[k].row_span;
                    items_vec.items[k].has_row = true;
                    markRegion(occ, max_cols, items_vec.items[k].col_start, items_vec.items[k].row_start, items_vec.items[k].col_span, items_vec.items[k].row_span);
                    if (!sg_has_rows && items_vec.items[k].row_end > num_rows) {
                        num_rows = items_vec.items[k].row_end;
                    }
                    placed = true;
                    break;
                }
                r += 1;
            }
            if (!placed) {
                const rs = if (max_rows >= items_vec.items[k].row_span) (max_rows - items_vec.items[k].row_span) else 0;
                items_vec.items[k].row_start = rs;
                items_vec.items[k].row_end = rs + items_vec.items[k].row_span;
                items_vec.items[k].has_row = true;
            }
        }
        k += 1;
    }

    // Pass 2c: CSS Grid §8.5 Step 4 — place secondary-axis-locked and fully-auto items in DOM order
    // (sparse cursor vs dense hole-filling, clamped on subgridded axes)
    let cur_c: usize = 0;
    let cur_r: usize = 0;
    k = 0;
    while (k < direct_item_count) {
        if (!is_col_flow && items_vec.items[k].has_col && !items_vec.items[k].has_row) {
            const target_c = items_vec.items[k].col_start;
            let r: usize = if (is_dense) 0 else (if (target_c < cur_c) (cur_r + 1) else cur_r);
            let placed = false;
            while (r + items_vec.items[k].row_span <= max_rows) {
                if (isRegionFree(occ, max_cols, max_rows, target_c, r, items_vec.items[k].col_span, items_vec.items[k].row_span)) {
                    items_vec.items[k].row_start = r;
                    items_vec.items[k].row_end = r + items_vec.items[k].row_span;
                    items_vec.items[k].has_row = true;
                    markRegion(occ, max_cols, target_c, r, items_vec.items[k].col_span, items_vec.items[k].row_span);
                    if (!sg_has_rows && items_vec.items[k].row_end > num_rows) {
                        num_rows = items_vec.items[k].row_end;
                    }
                    if (!is_dense) {
                        cur_r = r;
                        cur_c = target_c;
                    }
                    placed = true;
                    break;
                }
                r += 1;
            }
            if (!placed) {
                const rs = if (max_rows >= items_vec.items[k].row_span) (max_rows - items_vec.items[k].row_span) else 0;
                items_vec.items[k].row_start = rs;
                items_vec.items[k].row_end = rs + items_vec.items[k].row_span;
                items_vec.items[k].has_row = true;
                markRegion(occ, max_cols, target_c, rs, items_vec.items[k].col_span, items_vec.items[k].row_span);
                if (!sg_has_rows && items_vec.items[k].row_end > num_rows) {
                    num_rows = items_vec.items[k].row_end;
                }
            }
        } else if (is_col_flow && items_vec.items[k].has_row && !items_vec.items[k].has_col) {
            const target_r = items_vec.items[k].row_start;
            let c: usize = if (is_dense) 0 else (if (target_r < cur_r) (cur_c + 1) else cur_c);
            let placed = false;
            while (c + items_vec.items[k].col_span <= max_cols) {
                if (isRegionFree(occ, max_cols, max_rows, c, target_r, items_vec.items[k].col_span, items_vec.items[k].row_span)) {
                    items_vec.items[k].col_start = c;
                    items_vec.items[k].col_end = c + items_vec.items[k].col_span;
                    items_vec.items[k].has_col = true;
                    markRegion(occ, max_cols, c, target_r, items_vec.items[k].col_span, items_vec.items[k].row_span);
                    if (!sg_has_cols && items_vec.items[k].col_end > num_cols) {
                        num_cols = items_vec.items[k].col_end;
                    }
                    if (!is_dense) {
                        cur_c = c;
                        cur_r = target_r;
                    }
                    placed = true;
                    break;
                }
                c += 1;
            }
            if (!placed) {
                const cs = if (max_cols >= items_vec.items[k].col_span) (max_cols - items_vec.items[k].col_span) else 0;
                items_vec.items[k].col_start = cs;
                items_vec.items[k].col_end = cs + items_vec.items[k].col_span;
                items_vec.items[k].has_col = true;
                markRegion(occ, max_cols, cs, target_r, items_vec.items[k].col_span, items_vec.items[k].row_span);
                if (!sg_has_cols && items_vec.items[k].col_end > num_cols) {
                    num_cols = items_vec.items[k].col_end;
                }
            }
        } else if (!items_vec.items[k].has_col && !items_vec.items[k].has_row) {
            if (is_dense) {
                cur_c = 0;
                cur_r = 0;
            }
            let placed = false;
            if (!is_col_flow) {
                let r = cur_r;
                while (r + items_vec.items[k].row_span <= max_rows && !placed) {
                    let c: usize = if (r == cur_r) cur_c else 0;
                    while (c + items_vec.items[k].col_span <= num_cols) {
                        if (isRegionFree(occ, max_cols, max_rows, c, r, items_vec.items[k].col_span, items_vec.items[k].row_span)) {
                            items_vec.items[k].col_start = c;
                            items_vec.items[k].col_end = c + items_vec.items[k].col_span;
                            items_vec.items[k].row_start = r;
                            items_vec.items[k].row_end = r + items_vec.items[k].row_span;
                            items_vec.items[k].has_col = true;
                            items_vec.items[k].has_row = true;
                            markRegion(occ, max_cols, c, r, items_vec.items[k].col_span, items_vec.items[k].row_span);
                            if (!sg_has_rows && items_vec.items[k].row_end > num_rows) {
                                num_rows = items_vec.items[k].row_end;
                            }
                            cur_r = r;
                            cur_c = items_vec.items[k].col_end;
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
                while (c + items_vec.items[k].col_span <= max_cols && !placed) {
                    let r: usize = if (c == cur_c) cur_r else 0;
                    while (r + items_vec.items[k].row_span <= num_rows) {
                        if (isRegionFree(occ, max_cols, max_rows, c, r, items_vec.items[k].col_span, items_vec.items[k].row_span)) {
                            items_vec.items[k].col_start = c;
                            items_vec.items[k].col_end = c + items_vec.items[k].col_span;
                            items_vec.items[k].row_start = r;
                            items_vec.items[k].row_end = r + items_vec.items[k].row_span;
                            items_vec.items[k].has_col = true;
                            items_vec.items[k].has_row = true;
                            markRegion(occ, max_cols, c, r, items_vec.items[k].col_span, items_vec.items[k].row_span);
                            if (!sg_has_cols && items_vec.items[k].col_end > num_cols) {
                                num_cols = items_vec.items[k].col_end;
                            }
                            cur_c = c;
                            cur_r = items_vec.items[k].row_end;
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
            if (!placed) {
                const cs = if (num_cols >= items_vec.items[k].col_span) (num_cols - items_vec.items[k].col_span) else 0;
                const rs = if (num_rows >= items_vec.items[k].row_span) (num_rows - items_vec.items[k].row_span) else 0;
                items_vec.items[k].col_start = cs;
                items_vec.items[k].col_end = cs + items_vec.items[k].col_span;
                items_vec.items[k].row_start = rs;
                items_vec.items[k].row_end = rs + items_vec.items[k].row_span;
                items_vec.items[k].has_col = true;
                items_vec.items[k].has_row = true;
            }
        }
        k += 1;
    }

    // 3. Build final column and row track lists (inherited subgrid tracks, or explicit expanded + implicit auto tracks)
    const is_rtl = style.direction == .Rtl;
    const self_y_rtl = (norm_self.transposed && norm_self.orig_dir_rtl)
        || (!norm_self.transposed && style.writing_mode == .VerticalLr && style.direction == .Rtl);
    let col_tracks_vec = ManagedVec<GridTrack>.init(store.allocator);
    defer col_tracks_vec.deinit();
    let row_tracks_vec = ManagedVec<GridTrack>.init(store.allocator);
    defer row_tracks_vec.deinit();
    {
        let ci_t: usize = 0;
        while (ci_t < num_cols) : (ci_t += 1) {
            if (sg_has_cols) {
                col_tracks_vec.push(subgrid_ctx_opt.?.cols.tracks[ci_t]) catch return LayoutOutput.fromSize(inset_w, inset_h);
            } else if (ci_t < exp_col_tracks.tracks.items.len) {
                col_tracks_vec.push(exp_col_tracks.tracks.items[ci_t]) catch return LayoutOutput.fromSize(inset_w, inset_h);
            } else {
                const imp_c = if (ci_t >= exp_col_tracks.tracks.items.len) ci_t - exp_col_tracks.tracks.items.len else 0;
                const ac_fn = if (style.grid_auto_columns_list.len > 0) style.grid_auto_columns_list[imp_c % style.grid_auto_columns_list.len] else style.grid_auto_columns;
                col_tracks_vec.push(initGridTrack(ac_fn, inner_w, false)) catch return LayoutOutput.fromSize(inset_w, inset_h);
            }
        }
        let ri_t: usize = 0;
        while (ri_t < num_rows) : (ri_t += 1) {
            if (sg_has_rows) {
                row_tracks_vec.push(subgrid_ctx_opt.?.rows.tracks[ri_t]) catch return LayoutOutput.fromSize(inset_w, inset_h);
            } else if (ri_t < exp_row_tracks.tracks.items.len) {
                row_tracks_vec.push(exp_row_tracks.tracks.items[ri_t]) catch return LayoutOutput.fromSize(inset_w, inset_h);
            } else {
                const imp_r = if (ri_t >= exp_row_tracks.tracks.items.len) ri_t - exp_row_tracks.tracks.items.len else 0;
                const ar_fn = if (style.grid_auto_rows_list.len > 0) style.grid_auto_rows_list[imp_r % style.grid_auto_rows_list.len] else style.grid_auto_rows;
                row_tracks_vec.push(initGridTrack(ar_fn, inner_h, false)) catch return LayoutOutput.fromSize(inset_w, inset_h);
            }
        }
    }
    let col_tracks = col_tracks_vec.items;
    let row_tracks = row_tracks_vec.items;

    // 3b. Flatten subgrid children into virtual sizing contributions for non-inherited parent axes (CSS Grid L2 §2.5)
    if (has_any_subgrid_child) {
        let sk: usize = 0;
        while (sk < direct_item_count) : (sk += 1) {
            const sc = items_vec.items[sk].subgrid_cols && !sg_has_cols;
            const sr = items_vec.items[sk].subgrid_rows && !sg_has_rows;
            if (sc || sr) {
                const span_w_opt = definiteTrackSpanSize(col_tracks, items_vec.items[sk].col_start, items_vec.items[sk].col_end, col_gap, inner_w, sg_has_cols);
                const span_h_opt = definiteTrackSpanSize(row_tracks, items_vec.items[sk].row_start, items_vec.items[sk].row_end, row_gap, inner_h, sg_has_rows);
                collectSubgridContributions(
                    store,
                    items_vec.items[sk].node,
                    sk,
                    items_vec.items[sk].col_start,
                    items_vec.items[sk].col_end,
                    items_vec.items[sk].row_start,
                    items_vec.items[sk].row_end,
                    items_vec.items[sk].col_start,
                    items_vec.items[sk].row_start,
                    sc,
                    sr,
                    is_rtl,
                    self_y_rtl,
                    is_rtl,
                    self_y_rtl,
                    col_gap,
                    row_gap,
                    inner_w,
                    inner_h,
                    span_w_opt,
                    span_h_opt,
                    eff_col_names,
                    eff_row_names,
                    areas_slice,
                    Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 },
                    0.0,
                    0.0,
                    &items_vec,
                    0
                );
            }
        }
    }
    let items = items_vec.items;
    const item_count = items_vec.items.len;

    // 3c. For column-subgrids (`subgrid_cols`), resolve standalone row track heights before Step 3.5 / Step 4
    // so orthogonal (`vertical-lr`/`vertical-rl`) virtual items measure width at their exact standalone row height.
    if (has_any_subgrid_child && !sg_has_cols) {
        let sk: usize = 0;
        while (sk < direct_item_count) : (sk += 1) {
            if (items[sk].subgrid_cols) {
                const p_rh_opt = definiteTrackSpanSize(row_tracks, items[sk].row_start, items[sk].row_end, row_gap, inner_h, sg_has_rows);
                resolveColSubgridStandaloneRowHeights(
                    store,
                    items[sk].node,
                    sk,
                    p_rh_opt,
                    items,
                    direct_item_count,
                    0
                );
            }
        }
    }

    // Collapse empty repeat(auto-fit) tracks (tracks with no items placed in them; skipped on subgridded axes)
    if (!sg_has_cols || !sg_has_rows) {
        let col_used = ManagedVec<bool>.init(store.allocator);
        defer col_used.deinit();
        let row_used = ManagedVec<bool>.init(store.allocator);
        defer row_used.deinit();
        let t: usize = 0;
        while (t < num_cols) : (t += 1) {
            col_used.push(false) catch return LayoutOutput.fromSize(inset_w, inset_h);
        }
        t = 0;
        while (t < num_rows) : (t += 1) {
            row_used.push(false) catch return LayoutOutput.fromSize(inset_w, inset_h);
        }
        k = 0;
        while (k < direct_item_count) : (k += 1) {
            let c = items[k].col_start;
            while (c < items[k].col_end && c < num_cols) : (c += 1) {
                col_used.items[c] = true;
            }
            let r = items[k].row_start;
            while (r < items[k].row_end && r < num_rows) : (r += 1) {
                row_used.items[r] = true;
            }
        }
        if (!sg_has_cols) {
            t = 0;
            while (t < num_cols) : (t += 1) {
                if (col_tracks[t].is_auto_fit && !col_used.items[t]) {
                    col_tracks[t].is_collapsed = true;
                    col_tracks[t].base_size = 0.0;
                    col_tracks[t].growth_limit = 0.0;
                }
            }
        }
        if (!sg_has_rows) {
            t = 0;
            while (t < num_rows) : (t += 1) {
                if (row_tracks[t].is_auto_fit && !row_used.items[t]) {
                    row_tracks[t].is_collapsed = true;
                    row_tracks[t].base_size = 0.0;
                    row_tracks[t].growth_limit = 0.0;
                }
            }
        }
    }

    // 4. Size intrinsic column tracks via ItemBatcher (CSS Grid §11.5: ascending non-flex batches, then flex batch)
    // 11.5 Resolve Intrinsic Track Sizes
    // 6. Track Sizing
    // Convert grid placements in origin-zero coordinates to indexes into the GridTrack (rows and columns) vectors
    // This computation is relatively trivial, but it requires the final number of negative (implicit) tracks in
    // each axis, and doing it up-front here means we don't have to keep repeating that calculation
    // For each item, and in each axis, determine whether the item crosses any flexible (fr) tracks
    // Record this as a boolean (per-axis) on each item for later use in the track-sizing algorithm
    // Note: every item must be visited (no short-circuiting) as the closure updates each item's caches
    // Clear intrinsic width caches
    // The column widths may have changed, so the items' intrinsic height contributions need to be recomputed
    // (unless row sizing is being re-run anyway, in which case the caches have already been cleared).
    // Note: every item must be visited (no short-circuiting) as the closure updates each item's caches
    // Whether it is a minimum or maximum size's space being distributed
    // This controls behaviour of the space distribution algorithm when distributing beyond limits
    // See "distributing space beyond limits" at https://www.w3.org/TR/css-grid-1/#extra-space
    // Compute the baselines of all items in the row participating in baseline alignment
    // 1. For intrinsic minimums:
    // First increase the base size of tracks with an intrinsic min track sizing function
    // Whether the item crosses a flexible row
    // Whether the item crosses a flexible column
    determineIfItemCrossesFlexibleOrIntrinsicTracks(items, item_count, col_tracks, row_tracks);
    // 3.5. Compute per-column baseline sharing groups (CSS Box Alignment §9 + CSS Grid §11.5.1)
    // Supports justify-self: baseline / last baseline, vertical-lr/vertical-rl, orthogonal synthesis,
    // and multi-span items grouped by their alignment-side track (leftmost or rightmost).
    // Note: in col_bl_groups, first_* stores left-aligned group and last_* stores right-aligned group.
    let col_bl_groups = ManagedVec<TrackBaselineGroup>.init(store.allocator);
    defer col_bl_groups.deinit();
    {
        let ci_bl: usize = 0;
        while (ci_bl < num_cols) {
            if (sg_has_cols && ci_bl < subgrid_ctx_opt.?.cols.bl_groups.len) {
                col_bl_groups.push(subgrid_ctx_opt.?.cols.bl_groups[ci_bl]) catch return LayoutOutput.fromSize(inset_w, inset_h);
            } else {
                col_bl_groups.push(TrackBaselineGroup{}) catch return LayoutOutput.fromSize(inset_w, inset_h);
            }
            ci_bl += 1;
        }
    }
    let sorted_indices_vec = ManagedVec<usize>.init(store.allocator);
    defer sorted_indices_vec.deinit();
    {
        let si_n = if (item_count > 0) item_count else 1;
        let si_i: usize = 0;
        while (si_i < si_n) : (si_i += 1) {
            sorted_indices_vec.push(0) catch return LayoutOutput.fromSize(inset_w, inset_h);
        }
    }
    let sorted_indices = sorted_indices_vec.items;
    let row_bl_groups = ManagedVec<TrackBaselineGroup>.init(store.allocator);
    defer row_bl_groups.deinit();
    let total_cols_w: f32 = 0.0;
    let total_rows_h: f32 = 0.0;
    let col_pass: u8 = 0;
    while (col_pass < 2) {
    k = 0;
    while (k < item_count) {
        const self_col_bl = (items[k].justify_self == .Baseline || items[k].justify_self == .LastBaseline)
            && !items[k].margin_left_auto
            && !items[k].margin_right_auto;
        const content_col_bl = !self_col_bl
            && items[k].is_block_container
            && !items[k].is_replaced
            && items[k].writing_mode.isVertical()
            && (items[k].align_content == .Baseline || items[k].align_content == .LastBaseline);
        if (!items[k].skip_col_sizing
            && !items[k].is_edge_strut
            && (self_col_bl || content_col_bl))
        {
            const is_last_x = if (self_col_bl) (items[k].justify_self == .LastBaseline) else (items[k].align_content == .LastBaseline);
            const align_right = gridItemXBaselineAlignsRight(items[k].writing_mode, style.writing_mode, style.direction, is_last_x);
            const margin_right = if (content_col_bl)
                gridXBaselineMarginIsRight(style.writing_mode, style.direction, is_last_x)
            else
                align_right;
            const c0 = items[k].col_start;
            const c1 = items[k].col_end;
            const c_track: usize = if (align_right)
                (if (is_rtl) c0 else (if (c1 > 0) c1 - 1 else 0))
            else
                (if (is_rtl) (if (c1 > 0) c1 - 1 else 0) else c0);

            const r0 = items[k].row_start;
            const r1 = items[k].row_end;
            const row_span_h = items[k].standalone_area_h orelse definiteTrackSpanSize(row_tracks, r0, r1, row_gap, inner_h, sg_has_rows);
            const eff_parent_h: f32? = row_span_h orelse inner_h;
            const cstyle_x = store.getStyle(items[k].node);
            const col_tracks_definite = spanHasDefiniteTracks(col_tracks, c0, c1, inner_w);
            const cyclic_pct_w = (cstyle_x.size.width.kind == .Percent) && !col_tracks_definite;
            const cyclic_pct_w_content = (cstyle_x.size.width.kind == .Percent
                || cstyle_x.min_size.width.kind == .Percent
                || cstyle_x.max_size.width.kind == .Percent) && !col_tracks_definite;
            const max_w_eff: f32? = if (cyclic_pct_w && cstyle_x.max_size.width.kind == .Percent) null else items[k].max_w;
            let known_child_w: f32? = if (cyclic_pct_w) null else items[k].exp_w;
            if (cw := known_child_w) {
                known_child_w = f32Max(items[k].pb_w, f32Clamp(cw, items[k].min_w, max_w_eff));
            }
            let known_child_h: f32? = items[k].exp_h;
            if (rsh := row_span_h) {
                const cexp_h = resolveNodeExplicitSize(cstyle_x, inner_w, rsh, items[k].pb_w, items[k].pb_h).height;
                const cmin_h = resolveNodeMinSize(cstyle_x, inner_w, rsh, items[k].pb_w, items[k].pb_h).height;
                const cmax_h = resolveNodeMaxSize(cstyle_x, inner_w, rsh, items[k].pb_w, items[k].pb_h).height;
                known_child_h = cexp_h;
                if (ch := known_child_h) {
                    known_child_h = f32Max(items[k].pb_h, f32Clamp(ch, cmin_h, cmax_h));
                }
            } else if (ch := known_child_h) {
                known_child_h = f32Max(items[k].pb_h, f32Clamp(ch, items[k].min_h, items[k].max_h));
            }
            const xb_avail_h = if (rsh := row_span_h)
                AvailableSpace.definite(f32Max(0.0, rsh - items[k].margin.top - items[k].margin.bottom))
            else if (ih := inner_h)
                AvailableSpace.definite(ih)
            else
                AvailableSpace.maxContent();
            const xb_input = LayoutInput{
                run_mode: .PerformLayout,
                known_width: known_child_w,
                known_height: known_child_h,
                parent_width: if (cyclic_pct_w) null else inner_w,
                parent_height: eff_parent_h,
                avail_width: AvailableSpace.maxContent(),
                avail_height: xb_avail_h,
            };
            const saved_xb_lay = if (input.run_mode == .ComputeSize) store.getLayout(items[k].node) else Layout.zero();
            const saved_xb_cache = store.nodes[items[k].node as usize].cache;
            const xbout = compute_child(store, items[k].node, xb_input);
            if (input.run_mode == .ComputeSize) {
                store.setLayout(items[k].node, saved_xb_lay);
                store.nodes[items[k].node as usize].cache = saved_xb_cache;
            }
            const mw = f32Max(items[k].pb_w, f32Clamp(xbout.size.width, items[k].min_w, max_w_eff));
            const has_real_x = gridChildHasRealBaselineX(
                xbout.first_baseline_x,
                xbout.last_baseline_x,
                items[k].overflow_x,
                items[k].writing_mode,
                items[k].is_replaced,
                items[k].suppresses_baseline,
                is_last_x
            );
            // CSS Align 3 §9.3 / CSS Grid §10.6: Items with cyclic percentage width in non-definite
            // columns do not participate in baseline alignment if their baseline depends on their
            // size (synthesized vertical baseline, or any content-baseline padding shim).
            if ((!content_col_bl || !cyclic_pct_w_content) && (!cyclic_pct_w || has_real_x)) {
                const bl_x = gridChildBaselineX(
                    xbout.first_baseline_x,
                    xbout.last_baseline_x,
                    mw,
                    items[k].overflow_x,
                    items[k].writing_mode,
                    items[k].is_replaced,
                    items[k].suppresses_baseline,
                    is_last_x
                );
                items[k].measured_w = mw;
                items[k].baseline_x = bl_x;
                items[k].has_col_baseline_measured = true;
                items[k].has_real_baseline_x = has_real_x;
                items[k].col_baseline_participates = true;
                items[k].col_baseline_is_last = is_last_x;
                items[k].col_baseline_is_content = content_col_bl;
                items[k].col_baseline_align_right = align_right;
                items[k].col_baseline_margin_right = margin_right;
                items[k].col_baseline_track = c_track;

                const bl_margin = if (margin_right) items[k].margin.right else items[k].margin.left;
                if (align_right) {
                    const metric = bl_margin + f32Max(0.0, mw - bl_x);
                    col_bl_groups.items[c_track].last_count += 1;
                    if (!col_bl_groups.items[c_track].last_has || metric > col_bl_groups.items[c_track].last_max) {
                        col_bl_groups.items[c_track].last_max = metric;
                        col_bl_groups.items[c_track].last_has = true;
                    }
                } else {
                    const metric = bl_margin + bl_x;
                    col_bl_groups.items[c_track].first_count += 1;
                    if (!col_bl_groups.items[c_track].first_has || metric > col_bl_groups.items[c_track].first_max) {
                        col_bl_groups.items[c_track].first_max = metric;
                        col_bl_groups.items[c_track].first_has = true;
                    }
                }
            }
        }
        k += 1;
    }
    {
        let ci_bl: usize = 0;
        while (ci_bl < num_cols) {
            if (!(sg_has_cols && ci_bl < subgrid_ctx_opt.?.cols.bl_groups.len)) {
                if (col_bl_groups.items[ci_bl].first_count <= 1) {
                    col_bl_groups.items[ci_bl].first_has = false;
                }
                if (col_bl_groups.items[ci_bl].last_count <= 1) {
                    col_bl_groups.items[ci_bl].last_has = false;
                }
            }
            ci_bl += 1;
        }
    }

    // It's a minimum size's space being distributed
    sortItemIndicesForBatching(sorted_indices, item_count, items, true);

    let col_batcher = ItemBatcher.init(true);
    let col_indef_flex_frac: f32 = 0.0;
    if (!sg_has_cols) while (batch := col_batcher.next(sorted_indices[0..item_count], items)) {
        if (!batch.is_flex) {
            if (batch.span == 1) {
                initSpan1PlannedLimits(col_tracks);
                let bi = batch.start;
                while (bi < batch.end) {
                    const idx = sorted_indices[bi];
                    if (items[idx].crosses_intrinsic_col && !items[idx].skip_col_sizing) {
                        const c0 = items[idx].col_start;
                        const col_shim = itemColBaselineShim(items[idx], col_bl_groups.items);
                        const m_h = items[idx].margin.left + items[idx].margin.right + col_shim;
                        const cyclic_pct_w = if (items[idx].is_edge_strut) false else (store.getStyle(items[idx].node).size.width.kind == .Percent);
                        const max_w_eff: f32? = if (cyclic_pct_w && !items[idx].is_edge_strut && store.getStyle(items[idx].node).max_size.width.kind == .Percent) null else items[idx].max_w;
                        let min_c_w: f32 = 0.0;
                        let max_c_w: f32 = 0.0;
                        if (items[idx].exp_w != null && !cyclic_pct_w) {
                            const ew = items[idx].exp_w.?;
                            const cw = f32Max(0.0, f32Max(items[idx].pb_w, f32Clamp(ew, items[idx].min_w, max_w_eff)) + m_h);
                            min_c_w = cw;
                            max_c_w = cw;
                        } else {
                            const row_span_h_col = items[idx].standalone_area_h orelse definiteTrackSpanSize(row_tracks, items[idx].row_start, items[idx].row_end, row_gap, inner_h, sg_has_rows);
                            const col_parent_h: f32? = row_span_h_col orelse inner_h;
                            const col_avail_h = if (rsh := row_span_h_col)
                                AvailableSpace.definite(f32Max(0.0, rsh - items[idx].margin.top - items[idx].margin.bottom))
                            else
                                AvailableSpace.maxContent();
                            const min_in = LayoutInput{
                                run_mode: .ComputeSize,
                                known_width: null,
                                known_height: items[idx].exp_h,
                                parent_width: if (cyclic_pct_w) null else inner_w,
                                parent_height: col_parent_h,
                                avail_width: AvailableSpace.minContent(),
                                avail_height: col_avail_h,
                            };
                            let min_out = LayoutOutput.zero();
                            let max_out = LayoutOutput.zero();
                            if (!items[idx].is_virtual_subgrid && !items[idx].subgrid_cols && items[idx].subgrid_rows) {
                                // Single-axis row-subgrid: pass row span count so `grid-auto-flow: column` wraps across rows,
                                // while respecting definite `exp_w` / `min_w` / `max_w_eff` so overflowing children do not leak!
                                const sg_known_w: f32? = if (!cyclic_pct_w)
                                    (if (ew := items[idx].exp_w) f32Max(items[idx].pb_w, f32Clamp(ew, items[idx].min_w, max_w_eff)) else null)
                                else
                                    null;
                                const rs_n = if (items[idx].row_end > items[idx].row_start) (items[idx].row_end - items[idx].row_start) else 1;
                                let ph_rows = ManagedVec<GridTrack>.init(store.allocator);
                                defer ph_rows.deinit();
                                let pr_i: usize = 0;
                                while (pr_i < rs_n) : (pr_i += 1) {
                                    const pr_idx = items[idx].row_start + pr_i;
                                    const rsz = if (pr_idx < row_tracks.len) row_tracks[pr_idx].base_size else 0.0;
                                    ph_rows.push(GridTrack{ func: TrackSizingFunction.length(rsz), base_size: rsz, growth_limit: rsz }) catch break;
                                }
                                const rs_ctx = SubgridContext{
                                    rows: SubgridAxisOverride{
                                        active: true,
                                        tracks: ph_rows.items,
                                        gap: row_gap,
                                    },
                                };
                                const sg_min_in = LayoutInput{
                                    run_mode: .ComputeSize,
                                    known_width: sg_known_w,
                                    known_height: items[idx].exp_h,
                                    parent_width: if (cyclic_pct_w) null else inner_w,
                                    parent_height: col_parent_h,
                                    avail_width: if (kw := sg_known_w) AvailableSpace.definite(kw) else AvailableSpace.minContent(),
                                    avail_height: col_avail_h,
                                };
                                min_out = computeGridLayoutInternal(store, items[idx].node, sg_min_in, &rs_ctx, compute_child);
                                min_c_w = f32Max(0.0, f32Max(items[idx].pb_w, f32Clamp(min_out.size.width, items[idx].min_w, max_w_eff)) + m_h);
                                if (items[idx].has_col_baseline_measured) {
                                    max_c_w = f32Max(min_c_w, f32Max(0.0, items[idx].measured_w + m_h));
                                } else {
                                    const sg_max_in = LayoutInput{
                                        run_mode: .ComputeSize,
                                        known_width: sg_known_w,
                                        known_height: items[idx].exp_h,
                                        parent_width: if (cyclic_pct_w) null else inner_w,
                                        parent_height: col_parent_h,
                                        avail_width: if (kw := sg_known_w) AvailableSpace.definite(kw) else AvailableSpace.maxContent(),
                                        avail_height: col_avail_h,
                                    };
                                    max_out = computeGridLayoutInternal(store, items[idx].node, sg_max_in, &rs_ctx, compute_child);
                                    max_c_w = f32Max(min_c_w, f32Max(0.0, f32Max(items[idx].pb_w, f32Clamp(max_out.size.width, items[idx].min_w, max_w_eff)) + m_h));
                                }
                            } else {
                                min_out = compute_child(store, items[idx].node, min_in);
                                min_c_w = f32Max(0.0, f32Max(items[idx].pb_w, f32Clamp(min_out.size.width, items[idx].min_w, max_w_eff)) + m_h);
                                if (items[idx].has_col_baseline_measured) {
                                    max_c_w = f32Max(min_c_w, f32Max(0.0, items[idx].measured_w + m_h));
                                } else {
                                    const max_in = LayoutInput{
                                        run_mode: .ComputeSize,
                                        known_width: null,
                                        known_height: items[idx].exp_h,
                                        parent_width: if (cyclic_pct_w) null else inner_w,
                                        parent_height: col_parent_h,
                                        avail_width: AvailableSpace.maxContent(),
                                        avail_height: col_avail_h,
                                    };
                                    max_out = compute_child(store, items[idx].node, max_in);
                                    max_c_w = f32Max(min_c_w, f32Max(0.0, f32Max(items[idx].pb_w, f32Clamp(max_out.size.width, items[idx].min_w, max_w_eff)) + m_h));
                                }
                            }
                        }

                        const is_scroll_x = items[idx].overflow_x.isScrollContainer();
                        const tr = col_tracks[c0];
                        const has_fixed_max_col = !tr.func.isFlexible() && tr.fit_content_limit == null && !isIntrinsicMaxTrack(tr.func, inner_w) && tr.growth_limit < INF_TRACK * 0.5;
                        let auto_min_w: f32 = if (mw := items[idx].min_w)
                            f32Max(0.0, f32Max(items[idx].pb_w, mw) + m_h)
                        else if (is_scroll_x)
                            f32Max(0.0, items[idx].pb_w + m_h)
                        else
                            min_c_w;
                        // CSS Grid §6.6: Automatic minimum size is clamped by the track's fixed max track sizing function.
                        if (items[idx].min_w == null && has_fixed_max_col) {
                            auto_min_w = f32Min(auto_min_w, tr.growth_limit);
                        }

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
                                const target_b = if (inner_w == null && input.avail_width.isMaxContent() && !is_scroll_x && !has_fixed_max_col) max_c_w else auto_min_w;
                                const d = target_b - tr.base_size;
                                if (d > col_tracks[c0].planned_base_increase) {
                                    col_tracks[c0].planned_base_increase = d;
                                }
                            }
                            if (isFitContentLikeTrack(tr)) {
                                const fc_lim = tr.fitContentLimitedGrowthLimit();
                                const fc_target = f32Min(max_c_w, fc_lim);
                                if (tr.fit_content_limit == null) {
                                    const d = f32Max(if (!is_scroll_x) auto_min_w else 0.0, fc_target) - tr.base_size;
                                    if (d > col_tracks[c0].planned_base_increase) {
                                        col_tracks[c0].planned_base_increase = d;
                                    }
                                }
                                if (tr.fit_content_limit != null) {
                                    if (fc_target > col_tracks[c0].planned_limit_increase) {
                                        col_tracks[c0].planned_limit_increase = fc_target;
                                    }
                                }
                            } else if (isMaxContentMaxTrack(tr.func, inner_w)) {
                                if (max_c_w > col_tracks[c0].planned_limit_increase) {
                                    col_tracks[c0].planned_limit_increase = max_c_w;
                                }
                            } else if (isIntrinsicMaxTrack(tr.func, inner_w)) {
                                if (min_c_w > col_tracks[c0].planned_limit_increase) {
                                    col_tracks[c0].planned_limit_increase = min_c_w;
                                }
                            }
                        }
                    }
                    bi += 1;
                }
                flushSpan1LimitIncreases(col_tracks);
                flushPlannedBaseIncreases(col_tracks);
            } else {
                // Multi-track span > 1 batched distribution (CSS Grid §11.5):
                // accumulate planned increases across ALL items in the batch per step before flushing.
                const b_len = batch.end - batch.start;
                let s_c0_vec = ManagedVec<usize>.init(store.allocator);
                s_c0_vec.reserve(b_len) catch return LayoutOutput.fromSize(inset_w, inset_h);
                s_c0_vec.len = b_len;
                s_c0_vec.items = s_c0_vec.buf[0..b_len];
                let s_c0 = s_c0_vec.items;
                let s_c1_vec = ManagedVec<usize>.init(store.allocator);
                s_c1_vec.reserve(b_len) catch return LayoutOutput.fromSize(inset_w, inset_h);
                s_c1_vec.len = b_len;
                s_c1_vec.items = s_c1_vec.buf[0..b_len];
                let s_c1 = s_c1_vec.items;
                let s_auto_vec = ManagedVec<f32>.init(store.allocator);
                s_auto_vec.reserve(b_len) catch return LayoutOutput.fromSize(inset_w, inset_h);
                s_auto_vec.len = b_len;
                s_auto_vec.items = s_auto_vec.buf[0..b_len];
                let s_auto = s_auto_vec.items;
                let s_min_vec = ManagedVec<f32>.init(store.allocator);
                s_min_vec.reserve(b_len) catch return LayoutOutput.fromSize(inset_w, inset_h);
                s_min_vec.len = b_len;
                s_min_vec.items = s_min_vec.buf[0..b_len];
                let s_min = s_min_vec.items;
                let s_max_vec = ManagedVec<f32>.init(store.allocator);
                s_max_vec.reserve(b_len) catch return LayoutOutput.fromSize(inset_w, inset_h);
                s_max_vec.len = b_len;
                s_max_vec.items = s_max_vec.buf[0..b_len];
                let s_max = s_max_vec.items;
                let s_scroll_vec = ManagedVec<bool>.init(store.allocator);
                s_scroll_vec.reserve(b_len) catch return LayoutOutput.fromSize(inset_w, inset_h);
                s_scroll_vec.len = b_len;
                s_scroll_vec.items = s_scroll_vec.buf[0..b_len];
                let s_scroll = s_scroll_vec.items;
                let sc: usize = 0;

                let bi = batch.start;
                while (bi < batch.end) {
                    const idx = sorted_indices[bi];
                    if (items[idx].crosses_intrinsic_col && !items[idx].skip_col_sizing) {
                        const c0 = items[idx].col_start;
                        const c1 = items[idx].col_end;
                        const col_shim = itemColBaselineShim(items[idx], col_bl_groups.items);
                        const m_h = items[idx].margin.left + items[idx].margin.right + col_shim;
                        const cyclic_pct_w_m = if (items[idx].is_edge_strut) false else (store.getStyle(items[idx].node).size.width.kind == .Percent);
                        const max_w_eff_m: f32? = if (cyclic_pct_w_m && !items[idx].is_edge_strut && store.getStyle(items[idx].node).max_size.width.kind == .Percent) null else items[idx].max_w;
                        let min_c_w: f32 = 0.0;
                        let max_c_w: f32 = 0.0;
                        if (items[idx].exp_w != null && !cyclic_pct_w_m) {
                            const ew = items[idx].exp_w.?;
                            const cw = f32Max(0.0, f32Max(items[idx].pb_w, f32Clamp(ew, items[idx].min_w, max_w_eff_m)) + m_h);
                            min_c_w = cw;
                            max_c_w = cw;
                        } else {
                            const row_span_h_col = items[idx].standalone_area_h orelse definiteTrackSpanSize(row_tracks, items[idx].row_start, items[idx].row_end, row_gap, inner_h, sg_has_rows);
                            const col_parent_h: f32? = row_span_h_col orelse inner_h;
                            const col_avail_h = if (rsh := row_span_h_col)
                                AvailableSpace.definite(f32Max(0.0, rsh - items[idx].margin.top - items[idx].margin.bottom))
                            else
                                AvailableSpace.maxContent();
                            const min_in = LayoutInput{
                                run_mode: .ComputeSize,
                                known_width: null,
                                known_height: items[idx].exp_h,
                                parent_width: if (cyclic_pct_w_m) null else inner_w,
                                parent_height: col_parent_h,
                                avail_width: AvailableSpace.minContent(),
                                avail_height: col_avail_h,
                            };
                            if (!items[idx].is_virtual_subgrid && !items[idx].subgrid_cols && items[idx].subgrid_rows) {
                                const sg_known_w_m: f32? = if (!cyclic_pct_w_m)
                                    (if (ew := items[idx].exp_w) f32Max(items[idx].pb_w, f32Clamp(ew, items[idx].min_w, max_w_eff_m)) else null)
                                else
                                    null;
                                const rs_n = if (items[idx].row_end > items[idx].row_start) (items[idx].row_end - items[idx].row_start) else 1;
                                let ph_rows = ManagedVec<GridTrack>.init(store.allocator);
                                defer ph_rows.deinit();
                                let pr_i: usize = 0;
                                while (pr_i < rs_n) : (pr_i += 1) {
                                    const pr_idx = items[idx].row_start + pr_i;
                                    const rsz = if (pr_idx < row_tracks.len) row_tracks[pr_idx].base_size else 0.0;
                                    ph_rows.push(GridTrack{ func: TrackSizingFunction.length(rsz), base_size: rsz, growth_limit: rsz }) catch break;
                                }
                                const rs_ctx = SubgridContext{
                                    rows: SubgridAxisOverride{
                                        active: true,
                                        tracks: ph_rows.items,
                                        gap: row_gap,
                                    },
                                };
                                const sg_min_in_m = LayoutInput{
                                    run_mode: .ComputeSize,
                                    known_width: sg_known_w_m,
                                    known_height: items[idx].exp_h,
                                    parent_width: if (cyclic_pct_w_m) null else inner_w,
                                    parent_height: col_parent_h,
                                    avail_width: if (kw := sg_known_w_m) AvailableSpace.definite(kw) else AvailableSpace.minContent(),
                                    avail_height: col_avail_h,
                                };
                                const min_out = computeGridLayoutInternal(store, items[idx].node, sg_min_in_m, &rs_ctx, compute_child);
                                min_c_w = f32Max(0.0, f32Max(items[idx].pb_w, f32Clamp(min_out.size.width, items[idx].min_w, max_w_eff_m)) + m_h);
                                if (items[idx].has_col_baseline_measured) {
                                    max_c_w = f32Max(min_c_w, f32Max(0.0, items[idx].measured_w + m_h));
                                } else {
                                    const sg_max_in_m = LayoutInput{
                                        run_mode: .ComputeSize,
                                        known_width: sg_known_w_m,
                                        known_height: items[idx].exp_h,
                                        parent_width: if (cyclic_pct_w_m) null else inner_w,
                                        parent_height: col_parent_h,
                                        avail_width: if (kw := sg_known_w_m) AvailableSpace.definite(kw) else AvailableSpace.maxContent(),
                                        avail_height: col_avail_h,
                                    };
                                    const max_out = computeGridLayoutInternal(store, items[idx].node, sg_max_in_m, &rs_ctx, compute_child);
                                    max_c_w = f32Max(min_c_w, f32Max(0.0, f32Max(items[idx].pb_w, f32Clamp(max_out.size.width, items[idx].min_w, max_w_eff_m)) + m_h));
                                }
                            } else {
                                const min_out = compute_child(store, items[idx].node, min_in);
                                min_c_w = f32Max(0.0, f32Max(items[idx].pb_w, f32Clamp(min_out.size.width, items[idx].min_w, items[idx].max_w)) + m_h);
                                if (items[idx].has_col_baseline_measured) {
                                    max_c_w = f32Max(min_c_w, f32Max(0.0, items[idx].measured_w + m_h));
                                } else {
                                    const max_in = LayoutInput{
                                        run_mode: .ComputeSize,
                                        known_width: null,
                                        known_height: items[idx].exp_h,
                                        parent_width: inner_w,
                                        parent_height: col_parent_h,
                                        avail_width: AvailableSpace.maxContent(),
                                        avail_height: col_avail_h,
                                    };
                                    const max_out = compute_child(store, items[idx].node, max_in);
                                    max_c_w = f32Max(min_c_w, f32Max(0.0, f32Max(items[idx].pb_w, f32Clamp(max_out.size.width, items[idx].min_w, items[idx].max_w)) + m_h));
                                }
                            }
                        }
                        const is_scroll_x = items[idx].overflow_x.isScrollContainer();
                        const auto_min_w: f32 = if (mw := items[idx].min_w)
                            f32Max(0.0, f32Max(items[idx].pb_w, mw) + m_h)
                        else if (is_scroll_x)
                            f32Max(0.0, items[idx].pb_w + m_h)
                        else
                            min_c_w;
                        s_c0[sc] = c0;
                        s_c1[sc] = c1;
                        s_auto[sc] = auto_min_w;
                        s_min[sc] = min_c_w;
                        s_max[sc] = max_c_w;
                        s_scroll[sc] = is_scroll_x;
                        sc += 1;
                    }
                    bi += 1;
                }
                let si: usize = 0;
                while (si < sc) : (si += 1) {
                    distributePlannedToBaseSize(col_tracks, s_c0[si], s_c1[si], s_auto[si], col_gap, .IntrinsicMin, inner_w, s_scroll[si]);
                }
                flushPlannedBaseIncreases(col_tracks);
                si = 0;
                while (si < sc) : (si += 1) {
                    distributePlannedToBaseSize(col_tracks, s_c0[si], s_c1[si], s_min[si], col_gap, .ContentBasedMin, inner_w, s_scroll[si]);
                }
                flushPlannedBaseIncreases(col_tracks);
                const max_filter: TrackDistFilter = if (inner_w == null && input.avail_width.isMaxContent()) .MaxContentOrAutoMin else .MaxContentMin;
                si = 0;
                while (si < sc) : (si += 1) {
                    distributePlannedToBaseSize(col_tracks, s_c0[si], s_c1[si], s_max[si], col_gap, max_filter, inner_w, s_scroll[si]);
                }
                flushPlannedBaseIncreases(col_tracks);
                si = 0;
                while (si < sc) : (si += 1) {
                    distributePlannedToGrowthLimit(col_tracks, s_c0[si], s_c1[si], s_auto[si], col_gap, .IntrinsicMax, inner_w);
                }
                flushPlannedLimitIncreases(col_tracks);
                si = 0;
                while (si < sc) : (si += 1) {
                    distributePlannedToGrowthLimit(col_tracks, s_c0[si], s_c1[si], s_min[si], col_gap, .IntrinsicMax, inner_w);
                }
                flushPlannedLimitIncreases(col_tracks);
                si = 0;
                while (si < sc) : (si += 1) {
                    distributePlannedToGrowthLimit(col_tracks, s_c0[si], s_c1[si], s_max[si], col_gap, .MaxContentMax, inner_w);
                }
                flushPlannedLimitIncreases(col_tracks);
            }
            let ti_col: usize = 0;
            while (ti_col < col_tracks.len) {
                col_tracks[ti_col].infinitely_growable = false;
                ti_col += 1;
            }
        } else {
            // 4b. Flex-spanning column items (all spans processed together per CSS Grid §11.5 step 4)
            let bi = batch.start;
            while (bi < batch.end) {
                const idx = sorted_indices[bi];
                if (items[idx].skip_col_sizing) {
                    bi += 1;
                    continue;
                }
                const c0 = items[idx].col_start;
                const c1 = items[idx].col_end;
                let has_flex_track = false;
                let sum_fr: f32 = 0.0;
                let inflexible_sum: f32 = countSpanGaps(col_tracks, c0, c1, col_gap);
                let t = c0;
                while (t < c1) {
                    if (!col_tracks[t].is_collapsed) {
                        if (col_tracks[t].func.isFlexible()) {
                            has_flex_track = true;
                            sum_fr += col_tracks[t].func.frValue();
                        } else {
                            inflexible_sum += col_tracks[t].base_size;
                        }
                    }
                    t += 1;
                }
                const col_shim = itemColBaselineShim(items[idx], col_bl_groups.items);
                const m_h = items[idx].margin.left + items[idx].margin.right + col_shim;
                const row_span_h_flex = items[idx].standalone_area_h orelse definiteTrackSpanSize(row_tracks, items[idx].row_start, items[idx].row_end, row_gap, inner_h, sg_has_rows);
                const flex_parent_h: f32? = row_span_h_flex orelse inner_h;
                const flex_avail_h = if (rsh := row_span_h_flex)
                    AvailableSpace.definite(f32Max(0.0, rsh - items[idx].margin.top - items[idx].margin.bottom))
                else
                    AvailableSpace.maxContent();
                let min_c_w: f32 = 0.0;
                if (ew := items[idx].exp_w) {
                    min_c_w = f32Max(items[idx].pb_w, f32Clamp(ew, items[idx].min_w, items[idx].max_w)) + m_h;
                } else {
                    const min_in = LayoutInput{
                        run_mode: .ComputeSize,
                        known_width: null,
                        known_height: items[idx].exp_h,
                        parent_width: inner_w,
                        parent_height: flex_parent_h,
                        avail_width: AvailableSpace.minContent(),
                        // QUIRK: The spec says that:
                        //
                        //   If the grid container is being sized under a min- or max-content constraint, use the items’ limited
                        //   min-content contributions in place of their minimum contributions here.
                        //
                        // However, in practice browsers only seem to apply this rule if the item is not a scroll container
                        // (note that overflow:hidden counts as a scroll container), giving the automatic minimum size of scroll
                        // containers (zero) precedence over the min-content contributions.
                        avail_height: flex_avail_h,
                    };
                    const min_out = compute_child(store, items[idx].node, min_in);
                    min_c_w = f32Max(items[idx].pb_w, f32Clamp(min_out.size.width, items[idx].min_w, items[idx].max_w)) + m_h;
                }
                // Whether the container's overflow makes it a scroll container
                const is_scroll_x = items[idx].overflow_x.isScrollContainer();
                const zero_auto_min = (items[idx].min_w == null) && (items[idx].exp_w == null) && !is_scroll_x && (c1 - c0 > 1) && has_flex_track;
                if (zero_auto_min) {
                    min_c_w = items[idx].pb_w + m_h;
                }
                const min_floor = if (mw := items[idx].min_w)
                    (f32Max(items[idx].pb_w, mw) + m_h)
                else if (is_scroll_x || zero_auto_min)
                    (items[idx].pb_w + m_h)
                else
                    min_c_w;
                const scale = f32Min(sum_fr, 1.0);
                const scaled_contrib = f32Max(min_floor, inflexible_sum + f32Max(0.0, min_c_w - inflexible_sum) * scale);
                // It's a maximum size's space being distributed
                distributePlannedToBaseSize(col_tracks, c0, c1, scaled_contrib, col_gap, .FlexibleOnly, inner_w, is_scroll_x);
                if (inner_w == null && !input.avail_width.isMinContent() && sum_fr > 0.0) {
                    let item_max_w: f32 = min_c_w;
                    if (items[idx].exp_w == null) {
                        const max_in = LayoutInput{
                            run_mode: .ComputeSize,
                            known_width: null,
                            known_height: items[idx].exp_h,
                            parent_width: inner_w,
                            parent_height: flex_parent_h,
                            avail_width: AvailableSpace.maxContent(),
                            avail_height: flex_avail_h,
                        };
                        const max_out = compute_child(store, items[idx].node, max_in);
                        item_max_w = f32Max(min_c_w, f32Max(items[idx].pb_w, f32Clamp(max_out.size.width, items[idx].min_w, items[idx].max_w)) + m_h);
                    }
                    const item_ff = f32Max(0.0, item_max_w - inflexible_sum) / f32Max(1.0, sum_fr);
                    if (item_ff > col_indef_flex_frac) {
                        col_indef_flex_frac = item_ff;
                    }
                }
                bi += 1;
            }
            flushPlannedBaseIncreases(col_tracks);
        }
    }

    // §11.6 Maximize tracks, §11.7 Expand flexible (fr) tracks, §11.8 Stretch auto tracks, & aligned offsets (with RTL mirroring)
    total_cols_w = 0.0;
    if (sg_has_cols) {
        if (num_cols > 0) {
            const cb_all = spanAreaBounds(col_tracks, 0, num_cols);
            total_cols_w = f32Max(0.0, cb_all.end - cb_all.start);
        }
    } else {
        const col_avail_for_sizing = if (iw := inner_w) AvailableSpace.definite(iw) else input.avail_width;
        const col_min_inner: f32? = if (mnw := min_s.width) f32Max(0.0, mnw - inset_w) else null;
        const col_content_align = justifyToAlignContent(style.justify_content);
        maximizeTracks(col_tracks, col_avail_for_sizing, col_gap);
        resolveFrTracks(col_tracks, inner_w, col_gap, col_indef_flex_frac);
        stretchAutoTracks(col_tracks, col_min_inner, inner_w, col_gap, col_content_align);
        total_cols_w = computeTrackOffsetsWithAlignment(col_tracks, col_gap, inner_w, col_content_align, is_rtl);
    }

    // 4c. For row-subgrids (including nested subgrids with mixed subgrid/standalone columns), now that
    // parent columns are finalized, recursively resolve standalone column widths for virtual row-sizing items.
    if (has_any_subgrid_child && !sg_has_rows) {
        let sk: usize = 0;
        while (sk < direct_item_count) : (sk += 1) {
            if (items[sk].subgrid_rows) {
                const sc_b = spanAreaBounds(col_tracks, items[sk].col_start, items[sk].col_end);
                resolveRowSubgridStandaloneColWidths(
                    store,
                    items[sk].node,
                    sk,
                    sc_b.end - sc_b.start,
                    items,
                    direct_item_count,
                    compute_child,
                    0
                );
            }
        }
    }
    if (col_pass == 1) {
        break;
    }

    // 5. Compute per-row first-baseline (top-aligned, grouped by row_start) and last-baseline
    // (bottom-aligned, grouped by row_end - 1) sharing groups (CSS Box Alignment §9 + CSS Grid §11.5.1).
    {
        let ri: usize = 0;
        while (ri < num_rows) {
            if (sg_has_rows && ri < subgrid_ctx_opt.?.rows.bl_groups.len) {
                row_bl_groups.push(subgrid_ctx_opt.?.rows.bl_groups[ri]) catch return LayoutOutput.fromSize(inset_w, inset_h);
            } else {
                row_bl_groups.push(TrackBaselineGroup{}) catch return LayoutOutput.fromSize(inset_w, inset_h);
            }
            ri += 1;
        }
    }

    k = 0;
    while (k < item_count) {
        const self_row_bl = (items[k].align_self == .Baseline || items[k].align_self == .LastBaseline)
            && !items[k].margin_top_auto
            && !items[k].margin_bottom_auto;
        const content_row_bl = !self_row_bl
            && items[k].is_block_container
            && !items[k].is_replaced
            && !items[k].writing_mode.isVertical()
            && (items[k].align_content == .Baseline || items[k].align_content == .LastBaseline);
        if (!items[k].skip_row_sizing
            && !items[k].is_edge_strut
            && (self_row_bl || content_row_bl))
        {
            const is_last_y = if (self_row_bl) (items[k].align_self == .LastBaseline) else (items[k].align_content == .LastBaseline);
            const c0 = items[k].col_start;
            const c1 = items[k].col_end;
            const r0 = items[k].row_start;
            const r1 = items[k].row_end;
            const r_track: usize = if (is_last_y) (if (r1 > 0) r1 - 1 else 0) else r0;
            const col_b = spanAreaBounds(col_tracks, c0, c1);
            const area_w = items[k].standalone_area_w orelse (col_b.end - col_b.start);
            let known_child_w: f32? = items[k].exp_w;
            if (known_child_w == null && items[k].justify_self == .Stretch && !items[k].margin_left_auto && !items[k].margin_right_auto) {
                const stretched_w = f32Max(items[k].pb_w, area_w - items[k].margin.left - items[k].margin.right);
                known_child_w = f32Max(items[k].pb_w, f32Clamp(stretched_w, items[k].min_w, items[k].max_w));
            } else if (cw := known_child_w) {
                known_child_w = f32Max(items[k].pb_w, f32Clamp(cw, items[k].min_w, items[k].max_w));
            }
            const cstyle_y = store.getStyle(items[k].node);
            const row_tracks_definite = spanHasDefiniteTracks(row_tracks, r0, r1, inner_h);
            const cyclic_pct_h = (cstyle_y.size.height.kind == .Percent) && !row_tracks_definite;
            const cyclic_pct_h_content = (cstyle_y.size.height.kind == .Percent
                || cstyle_y.min_size.height.kind == .Percent
                || cstyle_y.max_size.height.kind == .Percent) && !row_tracks_definite;
            const max_h_eff: f32? = if (cyclic_pct_h && cstyle_y.max_size.height.kind == .Percent) null else items[k].max_h;
            let known_child_h: f32? = if (cyclic_pct_h) null else items[k].exp_h;
            if (ch := known_child_h) {
                known_child_h = f32Max(items[k].pb_h, f32Clamp(ch, items[k].min_h, max_h_eff));
            }
            const binput = LayoutInput{
                run_mode: .PerformLayout,
                known_width: known_child_w,
                known_height: known_child_h,
                parent_width: area_w,
                parent_height: if (cyclic_pct_h) null else inner_h,
                avail_width: AvailableSpace.definite(f32Max(0.0, area_w - items[k].margin.left - items[k].margin.right)),
                avail_height: AvailableSpace.maxContent(),
            };
            const saved_b_lay = if (input.run_mode == .ComputeSize) store.getLayout(items[k].node) else Layout.zero();
            const saved_b_cache = store.nodes[items[k].node as usize].cache;
            const bout = compute_child(store, items[k].node, binput);
            if (input.run_mode == .ComputeSize) {
                store.setLayout(items[k].node, saved_b_lay);
                store.nodes[items[k].node as usize].cache = saved_b_cache;
            }
            const mh = f32Max(items[k].pb_h, f32Clamp(bout.size.height, items[k].min_h, max_h_eff));
            const has_real_y = gridChildHasRealBaselineY(
                bout.first_baseline_y,
                bout.last_baseline_y,
                items[k].overflow_y,
                items[k].writing_mode,
                items[k].is_replaced,
                items[k].suppresses_baseline,
                is_last_y
            );
            // CSS Align 3 §9.3 / CSS Grid §10.6: Items with cyclic percentage height in non-definite
            // rows do not participate in baseline alignment if their baseline depends on their size
            // (synthesized first baseline, any last baseline, or any content-baseline padding shim).
            if ((!content_row_bl || !cyclic_pct_h_content) && (!cyclic_pct_h || (!is_last_y && has_real_y))) {
                const first_bl = gridChildBaselineY(
                    bout.first_baseline_y,
                    bout.last_baseline_y,
                    mh,
                    items[k].overflow_y,
                    items[k].writing_mode,
                    items[k].is_replaced,
                    items[k].suppresses_baseline,
                    false
                );
                const last_bl = gridChildBaselineY(
                    bout.first_baseline_y,
                    bout.last_baseline_y,
                    mh,
                    items[k].overflow_y,
                    items[k].writing_mode,
                    items[k].is_replaced,
                    items[k].suppresses_baseline,
                    true
                );
                items[k].measured_h = mh;
                items[k].baseline = first_bl;
                items[k].last_baseline_y = last_bl;
                items[k].has_real_baseline_y = has_real_y;
                items[k].has_baseline_measured = true;
                items[k].row_baseline_participates = true;
                items[k].row_baseline_is_last = is_last_y;
                items[k].row_baseline_is_content = content_row_bl;
                items[k].row_baseline_track = r_track;

                if (is_last_y) {
                    const descent = items[k].margin.bottom + f32Max(0.0, mh - last_bl);
                    row_bl_groups.items[r_track].last_count += 1;
                    if (!row_bl_groups.items[r_track].last_has || descent > row_bl_groups.items[r_track].last_max) {
                        row_bl_groups.items[r_track].last_max = descent;
                        row_bl_groups.items[r_track].last_has = true;
                    }
                } else {
                    const ascent = items[k].margin.top + first_bl;
                    row_bl_groups.items[r_track].first_count += 1;
                    if (!row_bl_groups.items[r_track].first_has || ascent > row_bl_groups.items[r_track].first_max) {
                        row_bl_groups.items[r_track].first_max = ascent;
                        row_bl_groups.items[r_track].first_has = true;
                    }
                }
            }
        }
        k += 1;
    }
    {
        let ri: usize = 0;
        while (ri < num_rows) {
            if (!(sg_has_rows && ri < subgrid_ctx_opt.?.rows.bl_groups.len)) {
                if (row_bl_groups.items[ri].first_count <= 1) {
                    row_bl_groups.items[ri].first_has = false;
                }
                if (row_bl_groups.items[ri].last_count <= 1) {
                    row_bl_groups.items[ri].last_has = false;
                }
            }
            ri += 1;
        }
    }

    // 5b. Size intrinsic row tracks via ItemBatcher (CSS Grid §11.5: ascending non-flex batches, then flex batch)
    sortItemIndicesForBatching(sorted_indices, item_count, items, false);
    let row_batcher = ItemBatcher.init(false);
    let row_indef_flex_frac: f32 = 0.0;
    if (!sg_has_rows) while (batch := row_batcher.next(sorted_indices[0..item_count], items)) {
        if (!batch.is_flex) {
            if (batch.span == 1) {
                initSpan1PlannedLimits(row_tracks);
            }
            let batch_items = ManagedVec<RowSpanContrib>.init(store.allocator);
            defer batch_items.deinit();
            let bi = batch.start;
            while (bi < batch.end) {
                const idx = sorted_indices[bi];
                if (items[idx].crosses_intrinsic_row && !items[idx].skip_row_sizing) {
                    const r0 = items[idx].row_start;
                    const r1 = items[idx].row_end;
                    const c0 = items[idx].col_start;
                    const c1 = items[idx].col_end;
                    const col_b = spanAreaBounds(col_tracks, c0, c1);
                    const area_w = items[idx].standalone_area_w orelse (col_b.end - col_b.start);
                    let known_child_w: f32? = items[idx].exp_w;
                    if (known_child_w == null && items[idx].justify_self == .Stretch && !items[idx].margin_left_auto && !items[idx].margin_right_auto) {
                        const stretched_w = f32Max(items[idx].pb_w, area_w - items[idx].margin.left - items[idx].margin.right);
                        known_child_w = f32Max(items[idx].pb_w, f32Clamp(stretched_w, items[idx].min_w, items[idx].max_w));
                    }

                    const cyclic_pct_h = if (items[idx].is_edge_strut) false else (store.getStyle(items[idx].node).size.height.kind == .Percent);
                    const max_h_eff: f32? = if (cyclic_pct_h && !items[idx].is_edge_strut && store.getStyle(items[idx].node).max_size.height.kind == .Percent) null else items[idx].max_h;
                    let needs_min_row_probe = false;
                    let rt_chk = r0;
                    while (rt_chk < r1) : (rt_chk += 1) {
                        if (!row_tracks[rt_chk].is_collapsed) {
                            const rtf = row_tracks[rt_chk].func;
                            const r_mk = trackMinKind(rtf);
                            const r_xk = trackMaxKind(rtf);
                            if ((isFitContentLikeTrack(row_tracks[rt_chk]) && row_tracks[rt_chk].fit_content_limit != null)
                                || r_mk == .MinContent || r_xk == .MinContent
                                || (r_mk == .Auto && items[idx].writing_mode.isVertical() != style.writing_mode.isVertical())) {
                                needs_min_row_probe = true;
                                break;
                            }
                        }
                    }
                    let min_c_h: f32 = 0.0;
                    let max_c_h: f32 = 0.0;
                    if (items[idx].has_baseline_measured) {
                        min_c_h = items[idx].measured_h;
                        max_c_h = items[idx].measured_h;
                    } else if (items[idx].exp_h != null && !cyclic_pct_h) {
                        const eh = items[idx].exp_h.?;
                        const ch = f32Max(items[idx].pb_h, f32Clamp(eh, items[idx].min_h, max_h_eff));
                        min_c_h = ch;
                        max_c_h = ch;
                    } else {
                        const minput = LayoutInput{
                            run_mode: .ComputeSize,
                            known_width: known_child_w,
                            known_height: null,
                            parent_width: area_w,
                            parent_height: if (cyclic_pct_h) null else inner_h,
                            avail_width: AvailableSpace.definite(f32Max(0.0, area_w - items[idx].margin.left - items[idx].margin.right)),
                            avail_height: AvailableSpace.maxContent(),
                        };
                        let mout = LayoutOutput.zero();
                        if (items[idx].subgrid_cols && !items[idx].subgrid_rows) {
                            const cs_n = normalizeGridStyleForPhysicalAxes(store, items[idx].node);
                            const cs_st = cs_n.style;
                            const cs_pad = resolveRectLp(cs_st.padding, area_w);
                            const cs_bdr = resolveRectLp(cs_st.border, area_w);
                            const cs_sb = resolveScrollbarGutter(cs_st);
                            const cs_is_rtl = cs_st.direction == .Rtl;
                            const cs_mbp_l = items[idx].margin.left + cs_bdr.left + cs_pad.left + (if (cs_is_rtl) cs_sb.width else 0.0);
                            const cs_mbp_r = items[idx].margin.right + cs_bdr.right + cs_pad.right + (if (cs_is_rtl) 0.0 else cs_sb.width);
                            const cs_spanned_w = f32Max(0.0, area_w - cs_mbp_l - cs_mbp_r);
                            const cs_cgap_basis = if (cs_st.gap.width.kind == .Percent && cs_spanned_w > 0.0) cs_spanned_w else area_w;
                            const cs_cgap = if (cs_st.grid_subgrid_column_gap_inherit) col_gap else cs_st.gap.width.resolveOrZero(cs_cgap_basis);
                            let inh_c = buildInheritedSubgridTracks(store.allocator, col_tracks, c0, c1, col_gap, cs_cgap, cs_mbp_l, cs_mbp_r, is_rtl, items[idx].subgrid_flip_col);
                            defer inh_c.deinit();
                            let cs_own_a = parseGridTemplateAreasDetailed(store.allocator, cs_st.grid_template_areas);
                            defer cs_own_a.deinit();
                            const cs_own_as: []const GridTemplateArea = if (cs_own_a.len > 0) cs_own_a.areas[0..cs_own_a.len] else [];
                            let cs_ma = mergeSubgridAreas(store.allocator, cs_own_as, areas_slice, true, c0, c1 - c0, items[idx].subgrid_flip_col, false, r0, r1 - r0, false);
                            defer cs_ma.deinit();
                            let cs_mn = mergeSubgridNamedLines(store.allocator, eff_col_names, areas_slice, true, c0, c1 - c0, items[idx].subgrid_flip_col, cs_st.grid_template_column_names, cs_st.grid_subgrid_column_line_names_raw, cs_st.grid_subgrid_column_repeat_names, cs_st.grid_subgrid_column_repeat_period, cs_ma.items);
                            defer cs_mn.deinit();
                            const sg_probe_ctx = SubgridContext{
                                cols: SubgridAxisOverride{
                                    active: true,
                                    tracks: inh_c.items,
                                    gap: cs_cgap,
                                    names: cs_mn.items,
                                    areas: cs_ma.items,
                                    flip_axis: items[idx].subgrid_flip_col,
                                },
                            };
                            mout = computeGridLayoutInternal(store, items[idx].node, minput, &sg_probe_ctx, compute_child);
                        } else {
                            mout = compute_child(store, items[idx].node, minput);
                        }
                        max_c_h = f32Max(items[idx].pb_h, f32Clamp(mout.size.height, items[idx].min_h, max_h_eff));
                        if (needs_min_row_probe && !(items[idx].subgrid_cols && !items[idx].subgrid_rows)) {
                            const min_in_h = LayoutInput{
                                run_mode: .ComputeSize,
                                known_width: known_child_w,
                                known_height: null,
                                parent_width: area_w,
                                parent_height: if (cyclic_pct_h) null else inner_h,
                                avail_width: AvailableSpace.definite(f32Max(0.0, area_w - items[idx].margin.left - items[idx].margin.right)),
                                avail_height: AvailableSpace.minContent(),
                            };
                            const min_out_h = compute_child(store, items[idx].node, min_in_h);
                            min_c_h = f32Max(items[idx].pb_h, f32Clamp(min_out_h.size.height, items[idx].min_h, max_h_eff));
                            if (max_c_h < min_c_h) {
                                max_c_h = min_c_h;
                            }
                        } else {
                            min_c_h = max_c_h;
                        }
                    }
                    const row_shim = itemRowBaselineShim(items[idx], row_bl_groups.items);
                    const m_v = items[idx].margin.top + items[idx].margin.bottom + row_shim;
                    min_c_h = f32Max(0.0, min_c_h + m_v);
                    max_c_h = f32Max(0.0, max_c_h + m_v);

                    const is_scroll_y = items[idx].overflow_y.isScrollContainer();
                    let auto_min_h: f32 = if (mh := items[idx].min_h)
                        f32Max(0.0, f32Max(items[idx].pb_h, mh) + m_v)
                    else if (is_scroll_y)
                        f32Max(0.0, items[idx].pb_h + m_v)
                    else
                        min_c_h;

                    if (batch.span == 1) {
                        const tr = row_tracks[r0];
                        const has_fixed_max_row = !tr.func.isFlexible() && tr.fit_content_limit == null && !isIntrinsicMaxTrack(tr.func, inner_h) && tr.growth_limit < INF_TRACK * 0.5;
                        if (items[idx].min_h == null && has_fixed_max_row) {
                            auto_min_h = f32Min(auto_min_h, tr.growth_limit);
                        }
                        if (!tr.is_collapsed) {
                            const mk = trackMinKind(tr.func);
                            if (mk == .MinContent) {
                                const d = min_c_h - tr.base_size;
                                if (d > row_tracks[r0].planned_base_increase) {
                                    row_tracks[r0].planned_base_increase = d;
                                }
                            } else if (mk == .MaxContent) {
                                const d = max_c_h - tr.base_size;
                                if (d > row_tracks[r0].planned_base_increase) {
                                    row_tracks[r0].planned_base_increase = d;
                                }
                            } else if (isIntrinsicMinTrack(tr.func, inner_h)) {
                                const target_b = if (inner_h == null && (input.avail_height.isMaxContent() || input.avail_height.isMinContent()) && !is_scroll_y && !has_fixed_max_row)
                                    (if (fc_lim := tr.fit_content_limit) f32Max(auto_min_h, f32Min(min_c_h, fc_lim)) else min_c_h)
                                else
                                    auto_min_h;
                                const d = target_b - tr.base_size;
                                if (d > row_tracks[r0].planned_base_increase) {
                                    row_tracks[r0].planned_base_increase = d;
                                }
                            }
                            // For each track, if the track’s min track sizing function is:
                            // - A fixed sizing function
                            //     Resolve to an absolute length and use that size as the track’s initial base size.
                            //     Note: Indefinite lengths cannot occur, as they’re treated as auto.
                            // - An intrinsic sizing function
                            //     Use an initial base size of zero.
                            // For each track, if the track’s max track sizing function is:
                            // - A fixed sizing function
                            //     Resolve to an absolute length and use that size as the track’s initial growth limit.
                            // - An intrinsic sizing function
                            //     Use an initial growth limit of infinity.
                            // - A flexible sizing function
                            //     Use an initial growth limit of infinity.
                            // In all cases, if the growth limit is less than the base size, increase the growth limit to match the base size.
                            // Handle base sizes
                            // Do nothing as it's not an intrinsic track sizing function
                            // Handle growth limits
                            //
                            // Computing an item's contributions calls into the child, so they are only computed if they are used.
                            // The min-content contribution is computed for every item in an intrinsic track (even where only the
                            // max-content contribution determines the growth limit), as the check for whether track sizing needs
                            // to be re-run compares each such item's min-content contribution against the one cached here.
                            // Always increase the growth limit to at least the size of the *fit-content limited*
                            // max-content contribution
                            // 2. For content-based minimums:
                            // Next continue to increase the base size of tracks with a min track sizing function of min-content or max-content
                            // by distributing extra space as needed to account for these items' min-content contributions.
                            if (isFitContentLikeTrack(tr)) {
                                const fc_lim = tr.fitContentLimitedGrowthLimit();
                                const fc_target = f32Min(max_c_h, fc_lim);
                                if (tr.fit_content_limit == null) {
                                    const d = f32Max(if (!is_scroll_y) auto_min_h else 0.0, fc_target) - tr.base_size;
                                    if (d > row_tracks[r0].planned_base_increase) {
                                        row_tracks[r0].planned_base_increase = d;
                                    }
                                }
                                if (tr.fit_content_limit != null) {
                                    if (fc_target > row_tracks[r0].planned_limit_increase) {
                                        row_tracks[r0].planned_limit_increase = fc_target;
                                    }
                                }
                            } else if (isMaxContentMaxTrack(tr.func, inner_h)) {
                                if (max_c_h > row_tracks[r0].planned_limit_increase) {
                                    row_tracks[r0].planned_limit_increase = max_c_h;
                                }
                            } else if (isIntrinsicMaxTrack(tr.func, inner_h)) {
                                if (min_c_h > row_tracks[r0].planned_limit_increase) {
                                    row_tracks[r0].planned_limit_increase = min_c_h;
                                }
                            }
                        }
                    } else {
                        batch_items.push(RowSpanContrib{
                            r0: r0,
                            r1: r1,
                            auto_min: auto_min_h,
                            min_c: min_c_h,
                            max_c: max_c_h,
                            is_scroll: is_scroll_y,
                        }) catch {};
                    }
                }
                bi += 1;
            }
            if (batch.span == 1) {
                flushSpan1LimitIncreases(row_tracks);
                flushPlannedBaseIncreases(row_tracks);
            } else {
                // Multi-track span > 1 batched distribution (CSS Grid §11.5):
                // accumulate planned increases across ALL items in the batch per step before flushing.
                const sc = batch_items.items.len;
                let si: usize = 0;
                while (si < sc) : (si += 1) {
                    const it = batch_items.items[si];
                    distributePlannedToBaseSize(row_tracks, it.r0, it.r1, it.auto_min, row_gap, .IntrinsicMin, inner_h, it.is_scroll);
                }
                flushPlannedBaseIncreases(row_tracks);
                const min_row_filter: TrackDistFilter = if (inner_h == null && input.avail_height.isMinContent()) .IntrinsicMin else .ContentBasedMin;
                si = 0;
                while (si < sc) : (si += 1) {
                    const it = batch_items.items[si];
                    distributePlannedToBaseSize(row_tracks, it.r0, it.r1, it.min_c, row_gap, min_row_filter, inner_h, it.is_scroll);
                }
                flushPlannedBaseIncreases(row_tracks);
                const max_row_filter: TrackDistFilter = if (inner_h == null && input.avail_height.isMaxContent()) .MaxContentOrAutoMin else .MaxContentMin;
                si = 0;
                while (si < sc) : (si += 1) {
                    const it = batch_items.items[si];
                    distributePlannedToBaseSize(row_tracks, it.r0, it.r1, it.max_c, row_gap, max_row_filter, inner_h, it.is_scroll);
                }
                flushPlannedBaseIncreases(row_tracks);
                si = 0;
                while (si < sc) : (si += 1) {
                    const it = batch_items.items[si];
                    distributePlannedToGrowthLimit(row_tracks, it.r0, it.r1, it.auto_min, row_gap, .IntrinsicMax, inner_h);
                }
                flushPlannedLimitIncreases(row_tracks);
                si = 0;
                while (si < sc) : (si += 1) {
                    const it = batch_items.items[si];
                    distributePlannedToGrowthLimit(row_tracks, it.r0, it.r1, it.min_c, row_gap, .IntrinsicMax, inner_h);
                }
                flushPlannedLimitIncreases(row_tracks);
                si = 0;
                while (si < sc) : (si += 1) {
                    const it = batch_items.items[si];
                    distributePlannedToGrowthLimit(row_tracks, it.r0, it.r1, it.max_c, row_gap, .MaxContentMax, inner_h);
                }
                flushPlannedLimitIncreases(row_tracks);
            }
            let ti_row: usize = 0;
            while (ti_row < row_tracks.len) {
                row_tracks[ti_row].infinitely_growable = false;
                ti_row += 1;
            }
        } else {
            // 5c. Flex-spanning row items (all spans processed together per CSS Grid §11.5 step 4)
            let bi = batch.start;
            while (bi < batch.end) {
                const idx = sorted_indices[bi];
                if (items[idx].skip_row_sizing) {
                    bi += 1;
                    continue;
                }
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
                const area_w = items[idx].standalone_area_w orelse (col_b.end - col_b.start);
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
                        avail_width: AvailableSpace.definite(f32Max(0.0, area_w - items[idx].margin.left - items[idx].margin.right)),
                        // If the grid container is being sized under a max-content constraint, continue to increase the base size of tracks with
                        // a min track sizing function of auto or max-content by distributing extra space as needed to account for these items'
                        // limited max-content contributions.
                        // Define fit_content_limited_growth_limit function. This is passed to the distribute_space_up_to_limits
                        // helper function, and is used to compute the limit to distribute up to for each track.
                        // Wrapping the method on GridTrack is necessary in order to resolve percentage fit-content arguments.
                        avail_height: AvailableSpace.maxContent(),
                    };
                    const mout = compute_child(store, items[idx].node, minput);
                    need_h = f32Max(items[idx].pb_h, f32Clamp(mout.size.height, items[idx].min_h, items[idx].max_h));
                }
                const row_shim = itemRowBaselineShim(items[idx], row_bl_groups.items);
                const m_v = items[idx].margin.top + items[idx].margin.bottom + row_shim;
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
                if (inner_h == null && !input.avail_height.isMinContent() && sum_fr > 0.0) {
                    const item_ff = f32Max(0.0, need_h - inflexible_sum) / f32Max(1.0, sum_fr);
                    if (item_ff > row_indef_flex_frac) {
                        row_indef_flex_frac = item_ff;
                    }
                }
                bi += 1;
            }
            flushPlannedBaseIncreases(row_tracks);
        }
    }

    // §11.6 Maximize tracks, §11.7 Expand flexible (fr) tracks, §11.8 Stretch auto tracks, & aligned row offsets
    total_rows_h = 0.0;
    if (sg_has_rows) {
        if (num_rows > 0) {
            const rb_all = spanAreaBounds(row_tracks, 0, num_rows);
            total_rows_h = f32Max(0.0, rb_all.end - rb_all.start);
        }
    } else {
        const row_avail_for_sizing = if (ih := inner_h)
            AvailableSpace.definite(ih)
        else if (input.avail_height.isMinContent())
            AvailableSpace.maxContent()
        else
            input.avail_height;
        const row_min_inner: f32? = if (mnh := min_s.height) f32Max(0.0, mnh - inset_h) else null;
        const row_content_align = style.align_content orelse .Stretch;
        maximizeTracks(row_tracks, row_avail_for_sizing, row_gap);
        resolveFrTracks(row_tracks, inner_h, row_gap, row_indef_flex_frac);
        stretchAutoTracks(row_tracks, row_min_inner, inner_h, row_gap, row_content_align);
        total_rows_h = computeTrackOffsetsWithAlignment(row_tracks, row_gap, inner_h, row_content_align, self_y_rtl);
    }

    // CSS Grid §11.1 Step 3: Re-run Step 4 column track sizing once if any orthogonal item crosses
    // an intrinsic column track and spans a non-definite row track whose height is now finalized.
    let needs_ortho_col_rerun = false;
    if (!sg_has_cols) {
        let ok: usize = 0;
        while (ok < item_count) : (ok += 1) {
            if (!items[ok].skip_col_sizing
                && !items[ok].is_edge_strut
                && items[ok].crosses_intrinsic_col
                && items[ok].writing_mode.isVertical() != style.writing_mode.isVertical())
            {
                const or0 = items[ok].row_start;
                const or1 = items[ok].row_end;
                let spans_indef_row = false;
                if (!sg_has_rows && items[ok].standalone_area_h == null) {
                    if (definiteTrackSpanSize(row_tracks, or0, or1, row_gap, inner_h, false) == null) {
                        spans_indef_row = true;
                    } else {
                        let ort = or0;
                        while (ort < or1 && ort < row_tracks.len) : (ort += 1) {
                            if (!row_tracks[ort].is_collapsed) {
                                const init_r = initGridTrack(row_tracks[ort].func, inner_h, false);
                                if (init_r.growth_limit >= INF_TRACK * 0.5 || @abs(init_r.growth_limit - init_r.base_size) > 0.0001) {
                                    spans_indef_row = true;
                                    break;
                                }
                            }
                        }
                    }
                }
                if (spans_indef_row) {
                    const orb = spanAreaBounds(row_tracks, or0, or1);
                    items[ok].standalone_area_h = f32Max(0.0, orb.end - orb.start);
                    needs_ortho_col_rerun = true;
                }
            }
        }
    }
    if (!needs_ortho_col_rerun) {
        break;
    }
    // Reset col_tracks & col_bl_groups to initial state before the single Step 4 re-run
    {
        let rci: usize = 0;
        while (rci < col_tracks.len) : (rci += 1) {
            const was_collapsed = col_tracks[rci].is_collapsed;
            const was_auto_fit = col_tracks[rci].is_auto_fit;
            let reset_tr = initGridTrack(col_tracks[rci].func, inner_w, was_auto_fit);
            if (was_collapsed) {
                reset_tr.is_collapsed = true;
                reset_tr.base_size = 0.0;
                reset_tr.growth_limit = 0.0;
            }
            col_tracks[rci] = reset_tr;
        }
        let rbi: usize = 0;
        while (rbi < num_cols) : (rbi += 1) {
            col_bl_groups.items[rbi] = TrackBaselineGroup{};
        }
        let rki: usize = 0;
        while (rki < item_count) : (rki += 1) {
            items[rki].has_col_baseline_measured = false;
            items[rki].col_baseline_participates = false;
        }
    }
    col_pass += 1;
    }

    // 6. Final container size
    let final_w = known_w orelse (inset_w + total_cols_w);
    let final_h = known_h orelse (inset_h + total_rows_h);
    final_w = f32Max(inset_w, f32Clamp(final_w, min_s.width, max_s.width));
    final_h = f32Max(inset_h, f32Clamp(final_h, min_s.height, max_s.height));

    // 8. Track Alignment
    // The size of the item is floored by its padding and border
    const origin_x = border.left + padding.left + (if (is_rtl) scrollbar.width else 0.0);
    const origin_y = border.top + padding.top;

    // If only the container's size has been requested
    if (input.run_mode == .ComputeSize) {
        let est_fb_y: f32? = null;
        let est_lb_y: f32? = null;
        let est_fb_x: f32? = null;
        let est_lb_x: f32? = null;
        if (!style.contain.suppressesBaseline()) {
            if (num_rows > 0 && style.overflow.y == .Visible) {
                if (row_bl_groups.items[0].first_has) {
                    est_fb_y = origin_y + row_tracks[0].offset + row_bl_groups.items[0].first_max;
                } else if (direct_item_count > 0) {
                    let best_k: usize? = null;
                    let best_is_bl = false;
                    let ki: usize = 0;
                    while (ki < direct_item_count) {
                        if (items[ki].row_start == 0) {
                            const is_bl = items[ki].row_baseline_participates && !items[ki].row_baseline_is_last;
                            if (bk := best_k) {
                                if ((is_bl && !best_is_bl) || (is_bl == best_is_bl && items[ki].col_start < items[bk].col_start)) {
                                    best_k = ki;
                                    best_is_bl = is_bl;
                                }
                            } else {
                                best_k = ki;
                                best_is_bl = is_bl;
                            }
                        }
                        ki += 1;
                    }
                    if (bk := best_k) {
                        const col_b = spanAreaBounds(col_tracks, items[bk].col_start, items[bk].col_end);
                        const row_b = spanAreaBounds(row_tracks, items[bk].row_start, items[bk].row_end);
                        const area_w = col_b.end - col_b.start;
                        const area_h = row_b.end - row_b.start;
                        const cstyle = store.getStyle(items[bk].node);
                        const cexp = resolveNodeExplicitSize(cstyle, area_w, area_h, items[bk].pb_w, items[bk].pb_h);
                        const cmin = resolveNodeMinSize(cstyle, area_w, area_h, items[bk].pb_w, items[bk].pb_h);
                        const cmax = resolveNodeMaxSize(cstyle, area_w, area_h, items[bk].pb_w, items[bk].pb_h);

                        let child_known_w: f32? = if (items[bk].subgrid_cols) null else cexp.width;
                        if (cw := child_known_w) {
                            child_known_w = f32Max(items[bk].pb_w, f32Clamp(cw, cmin.width, cmax.width));
                        } else if ((items[bk].subgrid_cols || items[bk].justify_self == .Stretch) && !items[bk].margin_left_auto && !items[bk].margin_right_auto) {
                            const stretched = f32Max(items[bk].pb_w, area_w - items[bk].margin.left - items[bk].margin.right);
                            child_known_w = if (items[bk].subgrid_cols)
                                stretched
                            else
                                f32Max(items[bk].pb_w, f32Clamp(stretched, cmin.width, cmax.width));
                        }

                        let child_known_h: f32? = if (items[bk].subgrid_rows) null else cexp.height;
                        if (ch := child_known_h) {
                            child_known_h = f32Max(items[bk].pb_h, f32Clamp(ch, cmin.height, cmax.height));
                        } else if ((items[bk].subgrid_rows || items[bk].align_self == .Stretch) && !items[bk].margin_top_auto && !items[bk].margin_bottom_auto) {
                            const stretched = f32Max(items[bk].pb_h, area_h - items[bk].margin.top - items[bk].margin.bottom);
                            child_known_h = if (items[bk].subgrid_rows)
                                stretched
                            else
                                f32Max(items[bk].pb_h, f32Clamp(stretched, cmin.height, cmax.height));
                        }

                        const cinput = LayoutInput{
                            run_mode: .ComputeSize,
                            known_width: child_known_w,
                            known_height: null,
                            parent_width: area_w,
                            parent_height: area_h,
                            avail_width: AvailableSpace.definite(f32Max(0.0, area_w - items[bk].margin.left - items[bk].margin.right)),
                            avail_height: AvailableSpace.definite(f32Max(0.0, area_h - items[bk].margin.top - items[bk].margin.bottom)),
                        };
                        let bout = if (items[bk].subgrid_cols || items[bk].subgrid_rows)
                            computeSubgridChildWithContext(
                                store,
                                items[bk],
                                cinput,
                                area_w,
                                area_h,
                                col_tracks,
                                row_tracks,
                                col_gap,
                                row_gap,
                                eff_col_names,
                                eff_row_names,
                                areas_slice,
                                col_bl_groups.items,
                                row_bl_groups.items,
                                is_rtl,
                                self_y_rtl,
                                compute_child
                            )
                        else
                            compute_child(store, items[bk].node, cinput);
                        if (items[bk].subgrid_cols) {
                            if (cw := child_known_w) bout.size.width = cw;
                        }
                        if (ch := child_known_h) {
                            bout.size.height = ch;
                        }
                        const actual_bl = gridChildBaselineY(
                            bout.first_baseline_y,
                            bout.last_baseline_y,
                            bout.size.height,
                            items[bk].overflow_y,
                            items[bk].writing_mode,
                            items[bk].is_replaced,
                            items[bk].suppresses_baseline,
                            false
                        );
                        const pos = alignAndPositionItem(
                            items[bk],
                            origin_x + col_b.start,
                            origin_y + row_b.start,
                            area_w,
                            area_h,
                            bout.size.width,
                            bout.size.height,
                            actual_bl,
                            actual_bl,
                            false,
                            0.0,
                            false,
                            0.0,
                            0.0,
                            false,
                            0.0,
                            style.direction,
                            style.writing_mode
                        );
                        est_fb_y = pos.y_without_relative_offset + actual_bl;
                    }
                }
                const last_row_idx = num_rows - 1;
                if (row_bl_groups.items[last_row_idx].last_has || row_bl_groups.items[last_row_idx].last_count > 0) {
                    est_lb_y = origin_y + row_tracks[last_row_idx].offset + row_tracks[last_row_idx].base_size - row_bl_groups.items[last_row_idx].last_max;
                } else {
                    est_lb_y = est_fb_y;
                }
            }
            if (num_cols > 0 && style.overflow.x == .Visible && style.writing_mode.isVertical()) {
                if (style.writing_mode == .VerticalRl) {
                    const first_c = if (is_rtl) @as(usize, 0) else (num_cols - 1);
                    const last_c = if (is_rtl) (num_cols - 1) else @as(usize, 0);
                    if (col_bl_groups.items[first_c].last_has || col_bl_groups.items[first_c].last_count > 0) {
                        est_fb_x = origin_x + col_tracks[first_c].offset + col_tracks[first_c].base_size - col_bl_groups.items[first_c].last_max;
                    }
                    if (col_bl_groups.items[last_c].first_has || col_bl_groups.items[last_c].first_count > 0) {
                        est_lb_x = origin_x + col_tracks[last_c].offset + col_bl_groups.items[last_c].first_max;
                    } else {
                        est_lb_x = est_fb_x;
                    }
                } else {
                    const first_c = if (is_rtl) (num_cols - 1) else @as(usize, 0);
                    const last_c = if (is_rtl) @as(usize, 0) else (num_cols - 1);
                    if (col_bl_groups.items[first_c].first_has || col_bl_groups.items[first_c].first_count > 0) {
                        est_fb_x = origin_x + col_tracks[first_c].offset + col_bl_groups.items[first_c].first_max;
                    }
                    if (col_bl_groups.items[last_c].last_has || col_bl_groups.items[last_c].last_count > 0) {
                        est_lb_x = origin_x + col_tracks[last_c].offset + col_tracks[last_c].base_size - col_bl_groups.items[last_c].last_max;
                    } else {
                        est_lb_x = est_fb_x;
                    }
                }
            }
        }
        return LayoutOutput{
            size: Size<f32>{ width: final_w, height: final_h },
            content_size: Size<f32>{ width: final_w, height: final_h },
            first_baseline_x: est_fb_x,
            first_baseline_y: est_fb_y,
            last_baseline_x: est_lb_x,
            last_baseline_y: est_lb_y,
        };
    }

    // 7. Layout and position each grid item inside its resolved grid area + relative offset + scrollable overflow.
    // Pass 7a runs PerformLayout on every item and refreshes final per-track baseline-sharing group metrics
    // (zero extra child layouts); Pass 7b computes aligned positions, stores locations, and propagates container baselines.
    let first_baseline_y: f32? = null;
    let last_baseline_y: f32? = null;
    let first_baseline_x: f32? = null;
    let last_baseline_x: f32? = null;
    let found_explicit_first_bl_y = false;
    let found_explicit_last_bl_y = false;
    let found_explicit_first_bl_x = false;
    let found_explicit_last_bl_x = false;
    let max_overflow_x: f32 = final_w;
    let max_overflow_y: f32 = final_h;

    let item_finals = ManagedVec<GridItemFinalMetrics>.init(store.allocator);
    defer item_finals.deinit();
    {
        let fi_init: usize = 0;
        while (fi_init < direct_item_count) : (fi_init += 1) {
            item_finals.push(GridItemFinalMetrics{}) catch return LayoutOutput.fromSize(inset_w, inset_h);
        }
    }

    // Pass 7a-1: Lay out all non-subgrid direct items FIRST so their finalized baseline metrics
    // are committed to `row_bl_groups`/`col_bl_groups` before any subgrid child inherits them.
    // Pass 7a-2: Seed baseline groups from pre-pass (virtual subgrid contributions), then lay out subgrid children.
    let p7_phase: u8 = 0;
    while (p7_phase < 2) : (p7_phase += 1) {
        if (p7_phase == 1) {
            let ri_s: usize = 0;
            while (ri_s < num_rows) : (ri_s += 1) {
                if (!row_bl_groups.items[ri_s].fin_first_seen && row_bl_groups.items[ri_s].first_has) {
                    row_bl_groups.items[ri_s].fin_first_max = row_bl_groups.items[ri_s].first_max;
                } else if (row_bl_groups.items[ri_s].first_has && row_bl_groups.items[ri_s].first_max > row_bl_groups.items[ri_s].fin_first_max) {
                    row_bl_groups.items[ri_s].fin_first_max = row_bl_groups.items[ri_s].first_max;
                }
                if (!row_bl_groups.items[ri_s].fin_last_seen && row_bl_groups.items[ri_s].last_has) {
                    row_bl_groups.items[ri_s].fin_last_max = row_bl_groups.items[ri_s].last_max;
                } else if (row_bl_groups.items[ri_s].last_has && row_bl_groups.items[ri_s].last_max > row_bl_groups.items[ri_s].fin_last_max) {
                    row_bl_groups.items[ri_s].fin_last_max = row_bl_groups.items[ri_s].last_max;
                }
            }
            let ci_s: usize = 0;
            while (ci_s < num_cols) : (ci_s += 1) {
                if (!col_bl_groups.items[ci_s].fin_first_seen && col_bl_groups.items[ci_s].first_has) {
                    col_bl_groups.items[ci_s].fin_first_max = col_bl_groups.items[ci_s].first_max;
                } else if (col_bl_groups.items[ci_s].first_has && col_bl_groups.items[ci_s].first_max > col_bl_groups.items[ci_s].fin_first_max) {
                    col_bl_groups.items[ci_s].fin_first_max = col_bl_groups.items[ci_s].first_max;
                }
                if (!col_bl_groups.items[ci_s].fin_last_seen && col_bl_groups.items[ci_s].last_has) {
                    col_bl_groups.items[ci_s].fin_last_max = col_bl_groups.items[ci_s].last_max;
                } else if (col_bl_groups.items[ci_s].last_has && col_bl_groups.items[ci_s].last_max > col_bl_groups.items[ci_s].fin_last_max) {
                    col_bl_groups.items[ci_s].fin_last_max = col_bl_groups.items[ci_s].last_max;
                }
            }
            if (!has_any_subgrid_child) break;
        }
        k = 0;
        while (k < direct_item_count) : (k += 1) {
            const is_sg_item = items[k].subgrid_cols || items[k].subgrid_rows;
            if ((p7_phase == 0 && is_sg_item) || (p7_phase == 1 && !is_sg_item)) continue;

            const c0 = items[k].col_start;
            const c1 = items[k].col_end;
            const r0 = items[k].row_start;
            const r1 = items[k].row_end;

            const col_b = spanAreaBounds(col_tracks, c0, c1);
            const row_b = spanAreaBounds(row_tracks, r0, r1);
            const area_w = col_b.end - col_b.start;
            const area_h = row_b.end - row_b.start;

            const cstyle = store.getStyle(items[k].node);
            const cexp = resolveNodeExplicitSize(cstyle, area_w, area_h, items[k].pb_w, items[k].pb_h);
            const cmin = resolveNodeMinSize(cstyle, area_w, area_h, items[k].pb_w, items[k].pb_h);
            const cmax = resolveNodeMaxSize(cstyle, area_w, area_h, items[k].pb_w, items[k].pb_h);

            let child_known_w: f32? = if (items[k].subgrid_cols) null else cexp.width;
            if (cw := child_known_w) {
                child_known_w = f32Max(items[k].pb_w, f32Clamp(cw, cmin.width, cmax.width));
            } else if ((items[k].subgrid_cols || items[k].justify_self == .Stretch) && !items[k].margin_left_auto && !items[k].margin_right_auto) {
                const stretched = f32Max(items[k].pb_w, area_w - items[k].margin.left - items[k].margin.right);
                child_known_w = if (items[k].subgrid_cols)
                    stretched
                else
                    f32Max(items[k].pb_w, f32Clamp(stretched, cmin.width, cmax.width));
            }

            let child_known_h: f32? = if (items[k].subgrid_rows) null else cexp.height;
            if (ch := child_known_h) {
                child_known_h = f32Max(items[k].pb_h, f32Clamp(ch, cmin.height, cmax.height));
            } else if ((items[k].subgrid_rows || items[k].align_self == .Stretch) && !items[k].margin_top_auto && !items[k].margin_bottom_auto) {
                const stretched = f32Max(items[k].pb_h, area_h - items[k].margin.top - items[k].margin.bottom);
                child_known_h = if (items[k].subgrid_rows)
                    stretched
                else
                    f32Max(items[k].pb_h, f32Clamp(stretched, cmin.height, cmax.height));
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
            let cout = if (is_sg_item)
                computeSubgridChildWithContext(
                    store,
                    items[k],
                    cinput,
                    area_w,
                    area_h,
                    col_tracks,
                    row_tracks,
                    col_gap,
                    row_gap,
                    eff_col_names,
                    eff_row_names,
                    areas_slice,
                    col_bl_groups.items,
                    row_bl_groups.items,
                    is_rtl,
                    self_y_rtl,
                    compute_child
                )
            else
                compute_child(store, items[k].node, cinput);

            const actual_first_bl_y = gridChildBaselineY(
                cout.first_baseline_y,
                cout.last_baseline_y,
                cout.size.height,
                items[k].overflow_y,
                items[k].writing_mode,
                items[k].is_replaced,
                items[k].suppresses_baseline,
                false
            );
            const actual_last_bl_y = gridChildBaselineY(
                cout.first_baseline_y,
                cout.last_baseline_y,
                cout.size.height,
                items[k].overflow_y,
                items[k].writing_mode,
                items[k].is_replaced,
                items[k].suppresses_baseline,
                true
            );
            const actual_first_bl_x = gridChildBaselineX(
                cout.first_baseline_x,
                cout.last_baseline_x,
                cout.size.width,
                items[k].overflow_x,
                items[k].writing_mode,
                items[k].is_replaced,
                items[k].suppresses_baseline,
                false
            );
            const actual_last_bl_x = gridChildBaselineX(
                cout.first_baseline_x,
                cout.last_baseline_x,
                cout.size.width,
                items[k].overflow_x,
                items[k].writing_mode,
                items[k].is_replaced,
                items[k].suppresses_baseline,
                true
            );
            const is_last_x = items[k].col_baseline_is_last;
            const actual_bl_x = if (is_last_x) actual_last_bl_x else actual_first_bl_x;

            item_finals.items[k] = GridItemFinalMetrics{
                w: cout.size.width,
                h: cout.size.height,
                cw: cout.content_size.width,
                ch: cout.content_size.height,
                fb_y: actual_first_bl_y,
                lb_y: actual_last_bl_y,
                bl_x: actual_bl_x,
                fb_x: actual_first_bl_x,
                lb_x: actual_last_bl_x,
            };

            if (items[k].row_baseline_participates) {
                const rt = items[k].row_baseline_track;
                const use_unstretched_y = items[k].row_baseline_is_content
                    && items[k].align_self == .Stretch
                    && items[k].exp_h == null
                    && items[k].has_baseline_measured;
                const eff_h_y = if (use_unstretched_y) items[k].measured_h else cout.size.height;
                const eff_fb_y = if (use_unstretched_y) items[k].baseline else actual_first_bl_y;
                const eff_lb_y = if (use_unstretched_y) items[k].last_baseline_y else actual_last_bl_y;
                if (items[k].row_baseline_is_last) {
                    const descent = items[k].margin.bottom + f32Max(0.0, eff_h_y - eff_lb_y);
                    if (!row_bl_groups.items[rt].fin_last_seen || descent > row_bl_groups.items[rt].fin_last_max) {
                        row_bl_groups.items[rt].fin_last_max = descent;
                        row_bl_groups.items[rt].fin_last_seen = true;
                    }
                } else {
                    const ascent = items[k].margin.top + eff_fb_y;
                    if (!row_bl_groups.items[rt].fin_first_seen || ascent > row_bl_groups.items[rt].fin_first_max) {
                        row_bl_groups.items[rt].fin_first_max = ascent;
                        row_bl_groups.items[rt].fin_first_seen = true;
                    }
                }
            }
            if (items[k].col_baseline_participates) {
                const ct = items[k].col_baseline_track;
                const bl_margin = if (items[k].col_baseline_margin_right) items[k].margin.right else items[k].margin.left;
                const use_unstretched_x = items[k].col_baseline_is_content
                    && items[k].justify_self == .Stretch
                    && items[k].exp_w == null
                    && items[k].has_col_baseline_measured;
                const eff_w_x = if (use_unstretched_x) items[k].measured_w else cout.size.width;
                const eff_bl_x = if (use_unstretched_x) items[k].baseline_x else actual_bl_x;
                if (items[k].col_baseline_align_right) {
                    const metric = bl_margin + f32Max(0.0, eff_w_x - eff_bl_x);
                    if (!col_bl_groups.items[ct].fin_last_seen || metric > col_bl_groups.items[ct].fin_last_max) {
                        col_bl_groups.items[ct].fin_last_max = metric;
                        col_bl_groups.items[ct].fin_last_seen = true;
                    }
                } else {
                    const metric = bl_margin + eff_bl_x;
                    if (!col_bl_groups.items[ct].fin_first_seen || metric > col_bl_groups.items[ct].fin_first_max) {
                        col_bl_groups.items[ct].fin_first_max = metric;
                        col_bl_groups.items[ct].fin_first_seen = true;
                    }
                }
            }
        }
    }

    // Pass 7a-3: Apply content-baseline (align-content: baseline / last baseline) padding shims
    // by re-laying out participating block-container items with their temporary baseline padding.
    k = 0;
    while (k < direct_item_count) : (k += 1) {
        if (!items[k].row_baseline_is_content && !items[k].col_baseline_is_content) continue;
        let extra_pad_top: f32 = 0.0;
        let extra_pad_bottom: f32 = 0.0;
        let extra_pad_left: f32 = 0.0;
        let extra_pad_right: f32 = 0.0;

        const fm_cur = item_finals.items[k];
        if (items[k].row_baseline_is_content && items[k].row_baseline_participates) {
            const rt = items[k].row_baseline_track;
            const use_unstretched_y = items[k].align_self == .Stretch
                && items[k].exp_h == null
                && items[k].has_baseline_measured;
            const eff_h_y = if (use_unstretched_y) items[k].measured_h else fm_cur.h;
            const eff_fb_y = if (use_unstretched_y) items[k].baseline else fm_cur.fb_y;
            const eff_lb_y = if (use_unstretched_y) items[k].last_baseline_y else fm_cur.lb_y;
            if (items[k].row_baseline_is_last) {
                if (row_bl_groups.items[rt].last_has) {
                    const descent = items[k].margin.bottom + f32Max(0.0, eff_h_y - eff_lb_y);
                    extra_pad_bottom = f32Max(0.0, row_bl_groups.items[rt].fin_last_max - descent);
                }
            } else {
                if (row_bl_groups.items[rt].first_has) {
                    const ascent = items[k].margin.top + eff_fb_y;
                    extra_pad_top = f32Max(0.0, row_bl_groups.items[rt].fin_first_max - ascent);
                }
            }
        }
        if (items[k].col_baseline_is_content && items[k].col_baseline_participates) {
            const ct = items[k].col_baseline_track;
            const bl_margin = if (items[k].col_baseline_margin_right) items[k].margin.right else items[k].margin.left;
            const use_unstretched_x = items[k].justify_self == .Stretch
                && items[k].exp_w == null
                && items[k].has_col_baseline_measured;
            const eff_w_x = if (use_unstretched_x) items[k].measured_w else fm_cur.w;
            const eff_bl_x = if (use_unstretched_x) items[k].baseline_x else fm_cur.bl_x;
            if (items[k].col_baseline_align_right) {
                if (col_bl_groups.items[ct].last_has) {
                    const metric = bl_margin + f32Max(0.0, eff_w_x - eff_bl_x);
                    extra_pad_right = f32Max(0.0, col_bl_groups.items[ct].fin_last_max - metric);
                }
            } else {
                if (col_bl_groups.items[ct].first_has) {
                    const metric = bl_margin + eff_bl_x;
                    extra_pad_left = f32Max(0.0, col_bl_groups.items[ct].fin_first_max - metric);
                }
            }
        }

        if (extra_pad_top > 0.001 || extra_pad_bottom > 0.001 || extra_pad_left > 0.001 || extra_pad_right > 0.001) {
            const cid = items[k].node;
            const c0 = items[k].col_start;
            const c1 = items[k].col_end;
            const r0 = items[k].row_start;
            const r1 = items[k].row_end;
            const col_b = spanAreaBounds(col_tracks, c0, c1);
            const row_b = spanAreaBounds(row_tracks, r0, r1);
            const area_w = col_b.end - col_b.start;
            const area_h = row_b.end - row_b.start;

            const orig_pad = store.nodes[cid as usize].style.padding;
            const base_pad = resolveRectLp(orig_pad, area_w);
            if (extra_pad_top > 0.001) {
                store.nodes[cid as usize].style.padding.top = LengthPercentage.length(base_pad.top + extra_pad_top);
            }
            if (extra_pad_bottom > 0.001) {
                store.nodes[cid as usize].style.padding.bottom = LengthPercentage.length(base_pad.bottom + extra_pad_bottom);
            }
            if (extra_pad_left > 0.001) {
                store.nodes[cid as usize].style.padding.left = LengthPercentage.length(base_pad.left + extra_pad_left);
            }
            if (extra_pad_right > 0.001) {
                store.nodes[cid as usize].style.padding.right = LengthPercentage.length(base_pad.right + extra_pad_right);
            }
            store.nodes[cid as usize].cache.clear();

            const cstyle_cb = store.getStyle(cid);
            const pb_w_cb = items[k].pb_w + extra_pad_left + extra_pad_right;
            const pb_h_cb = items[k].pb_h + extra_pad_top + extra_pad_bottom;
            const cexp_cb = resolveNodeExplicitSize(cstyle_cb, area_w, area_h, pb_w_cb, pb_h_cb);
            const cmin_cb = resolveNodeMinSize(cstyle_cb, area_w, area_h, pb_w_cb, pb_h_cb);
            const cmax_cb = resolveNodeMaxSize(cstyle_cb, area_w, area_h, pb_w_cb, pb_h_cb);

            let child_known_w_cb: f32? = cexp_cb.width;
            if (cw := child_known_w_cb) {
                child_known_w_cb = f32Max(pb_w_cb, f32Clamp(cw, cmin_cb.width, cmax_cb.width));
            } else if (items[k].justify_self == .Stretch && !items[k].margin_left_auto && !items[k].margin_right_auto) {
                const stretched = f32Max(pb_w_cb, area_w - items[k].margin.left - items[k].margin.right);
                child_known_w_cb = f32Max(pb_w_cb, f32Clamp(stretched, cmin_cb.width, cmax_cb.width));
            }

            let child_known_h_cb: f32? = cexp_cb.height;
            if (ch := child_known_h_cb) {
                child_known_h_cb = f32Max(pb_h_cb, f32Clamp(ch, cmin_cb.height, cmax_cb.height));
            } else if (items[k].align_self == .Stretch && !items[k].margin_top_auto && !items[k].margin_bottom_auto) {
                const stretched = f32Max(pb_h_cb, area_h - items[k].margin.top - items[k].margin.bottom);
                child_known_h_cb = f32Max(pb_h_cb, f32Clamp(stretched, cmin_cb.height, cmax_cb.height));
            }

            const cinput_cb = LayoutInput{
                run_mode: .PerformLayout,
                known_width: child_known_w_cb,
                known_height: child_known_h_cb,
                parent_width: area_w,
                parent_height: area_h,
                avail_width: AvailableSpace.definite(area_w),
                avail_height: AvailableSpace.definite(area_h),
            };
            const cout_cb = compute_child(store, cid, cinput_cb);

            store.nodes[cid as usize].style.padding = orig_pad;
            store.nodes[cid as usize].cache.clear();

            const fb_y_cb = gridChildBaselineY(
                cout_cb.first_baseline_y,
                cout_cb.last_baseline_y,
                cout_cb.size.height,
                items[k].overflow_y,
                items[k].writing_mode,
                items[k].is_replaced,
                items[k].suppresses_baseline,
                false
            );
            const lb_y_cb = gridChildBaselineY(
                cout_cb.first_baseline_y,
                cout_cb.last_baseline_y,
                cout_cb.size.height,
                items[k].overflow_y,
                items[k].writing_mode,
                items[k].is_replaced,
                items[k].suppresses_baseline,
                true
            );
            const fb_x_cb = gridChildBaselineX(
                cout_cb.first_baseline_x,
                cout_cb.last_baseline_x,
                cout_cb.size.width,
                items[k].overflow_x,
                items[k].writing_mode,
                items[k].is_replaced,
                items[k].suppresses_baseline,
                false
            );
            const lb_x_cb = gridChildBaselineX(
                cout_cb.first_baseline_x,
                cout_cb.last_baseline_x,
                cout_cb.size.width,
                items[k].overflow_x,
                items[k].writing_mode,
                items[k].is_replaced,
                items[k].suppresses_baseline,
                true
            );
            const bl_x_cb = if (items[k].col_baseline_is_last) lb_x_cb else fb_x_cb;

            item_finals.items[k] = GridItemFinalMetrics{
                w: cout_cb.size.width,
                h: cout_cb.size.height,
                cw: cout_cb.content_size.width,
                ch: cout_cb.content_size.height,
                fb_y: fb_y_cb,
                lb_y: lb_y_cb,
                bl_x: bl_x_cb,
                fb_x: fb_x_cb,
                lb_x: lb_x_cb,
            };
        }
    }

    // Pass 7b: Align, position, record scrollable overflow, and propagate container baselines
    const container_suppresses_bl = style.contain.suppressesBaseline();
    k = 0;
    while (k < direct_item_count) {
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

        const fm = item_finals.items[k];
        const r_first_t = r0;
        const r_last_t = if (r1 > 0) (r1 - 1) else 0;
        const c_t = items[k].col_baseline_track;
        const item_col_has_bl = if (items[k].col_baseline_participates)
            (if (items[k].col_baseline_align_right) col_bl_groups.items[c_t].last_has else col_bl_groups.items[c_t].first_has)
        else
            false;
        const item_col_max = if (items[k].col_baseline_participates)
            (if (items[k].col_baseline_align_right) col_bl_groups.items[c_t].fin_last_max else col_bl_groups.items[c_t].fin_first_max)
        else
            0.0;

        const pos = alignAndPositionItem(
            items[k],
            area_x,
            area_y,
            area_w,
            area_h,
            fm.w,
            fm.h,
            fm.fb_y,
            fm.lb_y,
            row_bl_groups.items[r_first_t].first_has,
            row_bl_groups.items[r_first_t].fin_first_max,
            row_bl_groups.items[r_last_t].last_has,
            row_bl_groups.items[r_last_t].fin_last_max,
            fm.bl_x,
            item_col_has_bl,
            item_col_max,
            style.direction,
            style.writing_mode
        );
        const x = pos.x;
        const y = pos.y;

        store.setLocation(items[k].node, x, y);

        // Accumulate scrollable overflow contribution
        const child_ov_w = if (items[k].overflow_x == .Visible)
            f32Max(fm.w, fm.cw)
        else
            fm.w;
        const child_ov_h = if (items[k].overflow_y == .Visible)
            f32Max(fm.h, fm.ch)
        else
            fm.h;
        const right_edge = x + child_ov_w + (if (style.overflow.x.isScrollContainer()) padding.right else 0.0);
        const bottom_edge = y + child_ov_h + (if (style.overflow.y.isScrollContainer()) padding.bottom else 0.0);
        if (right_edge > max_overflow_x) {
            max_overflow_x = right_edge;
        }
        if (bottom_edge > max_overflow_y) {
            max_overflow_y = bottom_edge;
        }

        if (!container_suppresses_bl && style.overflow.y == .Visible) {
            if (r0 == 0) {
                if (items[k].row_baseline_participates && !items[k].row_baseline_is_last && !found_explicit_first_bl_y) {
                    first_baseline_y = pos.y_without_relative_offset + fm.fb_y;
                    found_explicit_first_bl_y = true;
                } else if (first_baseline_y == null) {
                    first_baseline_y = pos.y_without_relative_offset + fm.fb_y;
                }
            }
            if (r1 == num_rows) {
                if (items[k].row_baseline_participates && items[k].row_baseline_is_last) {
                    last_baseline_y = pos.y_without_relative_offset + fm.lb_y;
                    found_explicit_last_bl_y = true;
                } else if (!found_explicit_last_bl_y) {
                    last_baseline_y = pos.y_without_relative_offset + fm.lb_y;
                }
            }
        }
        if (!container_suppresses_bl && style.overflow.x == .Visible && style.writing_mode.isVertical()) {
            const is_first_col = if (style.writing_mode == .VerticalRl)
                (if (is_rtl) c0 == 0 else c1 == num_cols)
            else
                (if (is_rtl) c1 == num_cols else c0 == 0);
            const is_last_col = if (style.writing_mode == .VerticalRl)
                (if (is_rtl) c1 == num_cols else c0 == 0)
            else
                (if (is_rtl) c0 == 0 else c1 == num_cols);
            if (is_first_col) {
                if (items[k].col_baseline_participates && !items[k].col_baseline_is_last && !found_explicit_first_bl_x) {
                    first_baseline_x = pos.x_without_relative_offset + fm.fb_x;
                    found_explicit_first_bl_x = true;
                } else if (first_baseline_x == null) {
                    first_baseline_x = pos.x_without_relative_offset + fm.fb_x;
                }
            }
            if (is_last_col) {
                if (items[k].col_baseline_participates && items[k].col_baseline_is_last) {
                    last_baseline_x = pos.x_without_relative_offset + fm.lb_x;
                    found_explicit_last_bl_x = true;
                } else if (!found_explicit_last_bl_x) {
                    last_baseline_x = pos.x_without_relative_offset + fm.lb_x;
                }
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
        eff_col_names,
        eff_row_names,
        areas_slice,
        norm_self.transposed,
        sg_has_cols,
        sg_has_rows,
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
        first_baseline_x: first_baseline_x,
        first_baseline_y: first_baseline_y,
        last_baseline_x: last_baseline_x orelse first_baseline_x,
        last_baseline_y: last_baseline_y orelse first_baseline_y,
    };
}

// ============================================================================
// DetailedGridInfo / DetailedGridTracksInfo / DetailedGridItemsInfo
// 1:1 port of vendor/taffy/src/compute/grid/mod.rs:1102-1456
// ============================================================================

/// Contiguous range of collapsed auto-fit track indices [start, end).
// Intervals (or partial intervals) entirely before the painted range
// Intervals (or partial intervals) entirely after the painted range
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
// Whether this interval overlaps the given range
// Set the cells covered by `range` to `state`, overwriting the state of any already-occupied
// cells within the range (matching the overwrite semantics of a dense matrix of cells)
// Find the extent of the occupied interval which an auto-placement search along the track
// would collide with last: the end of the last overlapping interval. Returns the extremal
// occupied cell of that interval (which may lie outside `range`: every search position
// before the returned extent also collides with the interval), or `None` if the range is
// entirely unoccupied.
// Returns a range which can be used as an index into the GridTrackVec in the specified axis
// which will produce a sub-slice of covering all the tracks and lines that this item spans
// excluding the lines that bound it.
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
        // Iterate over grid rows
        return DetailedGridItemsInfo{
            row_start: (item.row_start as u16) + 1,
            row_end: (item.row_end as u16) + 1,
            column_start: (item.col_start as u16) + 1,
            column_end: (item.col_end as u16) + 1,
        };
    }
}

/// Format an f32 pixel size cleanly into `out` (trims trailing fractional zeros, e.g. `100px`, `33.5px`).
fn appendPxSize(out: *OwnedBytes, allocator: std.mem.Allocator, px_val: f32) {
    * = allocator;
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
        out.appendSlice(raw[0..end_idx]) catch return;
        out.appendSlice("px") catch return;
        return;
    }
    out.appendSlice(slice) catch return;
}

/// Append bracketed line names `[name1 name2]` for a 0-indexed full-grid line if any exist.
fn appendBracketedLineNames(
    out: *OwnedBytes,
    allocator: std.mem.Allocator,
    line_names: []const NamedGridLine,
    negative_implicit: u16,
    line_index: usize,
    needs_leading_space: bool
): bool {
    * = allocator;
    const neg_u = negative_implicit as usize;
    // The names of the grid line with the passed 0-indexed line index, where line `i` bounds
    // the start of track `i` of the full grid (including implicit tracks).
    // Returns an empty slice if the line has no names or the index is out of range.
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
                    out.appendByte(' ') catch return false;
                }
                out.appendByte('[') catch return false;
                found_any = true;
            } else {
                out.appendByte(' ') catch return false;
            }
            // Write a bracketed line name group (e.g. `[foo bar]`)
            out.appendSlice(line_names[i].name) catch return false;
        }
        i += 1;
    }
    if (found_any) {
        out.appendByte(']') catch return false;
    }
    return found_any;
}

type TrackPositionLine = Line<f32>;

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
    positions_vec: ManagedVec<TrackPositionLine> = ManagedVec<TrackPositionLine>.init(std.heap.page_allocator);
    // Sorted, disjoint ranges of collapsed `auto-fit` tracks (indices into `positions`), whose
    // adjacent gutters overlap when resolving absolute grid-area edges. Empty (and never
    // allocated) unless a track collapsed.
    collapsed_tracks: []TrackRange = [];
    collapsed_tracks_vec: ManagedVec<TrackRange> = ManagedVec<TrackRange>.init(std.heap.page_allocator);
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
        * = allocator;
        _.positions_vec.deinit();
        _.positions = [];
        _.collapsed_tracks_vec.deinit();
        _.collapsed_tracks = [];
    }

    static fn fromGridTracks(
        allocator: std.mem.Allocator,
        // Converts a grid line in OriginZero coordinates into the index of that same grid line in the GridTrackVec.
        counts: TrackCounts,
        tracks: []const GridTrack,
        origin: f32,
        // The names of each *explicit* grid line. Stored line `i` (0-indexed) bounds the start of
        // explicit track `i`; use [`DetailedGridTracksInfo::names_for_line`] or
        // [`DetailedGridTracksInfo::iter_line_names`] for indices relative to the full grid
        // (including implicit tracks). Empty if the grid has no named lines.
        // Iterate over the name group (`&[S]`) of each grid line of the full grid (including
        // implicit tracks) in line order, yielding empty groups for unnamed (implicit) lines.
        // Yields nothing if the grid has no named lines.
        line_names: []const NamedGridLine
    ): DetailedGridTracksInfo {
        let pos_list = ManagedVec<TrackPositionLine>.init(allocator);
        let col_list = ManagedVec<TrackRange>.init(allocator);
        let i: usize = 0;
        while (i < tracks.len) {
            const tr = tracks[i];
            if (tr.is_collapsed) {
                const idx = pos_list.items.len;
                if (col_list.items.len > 0 && col_list.items[col_list.items.len - 1].end == idx) {
                    col_list.items[col_list.items.len - 1].end += 1;
                } else {
                    // The range of cells covered by this interval (start line..end line in OriginZero coordinates)
                    col_list.push(TrackRange{ start: idx, end: idx + 1 }) catch {};
                }
            }
            pos_list.push(Line<f32>{
                start: origin + tr.offset,
                end: origin + tr.offset + tr.base_size,
            }) catch {};
            i += 1;
        }

        const positions = pos_list.items;
        const collapsed = col_list.items;
        // An axis with no tracks consists of a single gutter whose offset is where the axis'
        // single grid line was positioned by content alignment
        const empty_line: f32? = if (positions.len == 0) origin else null;

        return DetailedGridTracksInfo{
            negative_implicit_tracks: counts.negative_implicit,
            explicit_tracks: counts.explicit,
            positive_implicit_tracks: counts.positive_implicit,
            positions: positions,
            positions_vec: pos_list,
            collapsed_tracks: collapsed,
            collapsed_tracks_vec: col_list,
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

        // Collapsed gutters overlap: a start edge follows the shared gutter, while an end
        // edge precedes it.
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
        // The OriginZeroLine representing the end of the implicit grid
        const max_line = (_.explicit_tracks as i32) + (_.positive_implicit_tracks as i32);

        // Resolve the placement to a pair of (sorted) lines first, and only then treat lines
        // that fall outside the grid as `auto`. A placement whose lines end up swapped (e.g.
        // `grid-column: 3 / 1`, or a non-existent named line which resolves past the end of the
        // explicit grid) is normalized before the out-of-grid check, so e.g. `foo / 3` on a
        // 2-column grid resolves to the area between line 3 and the end padding edge.
        // The OriginZeroLine representing the start of the implicit grid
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

        // An area whose lines all fall within a collapsed run is zero-sized and anchored at its
        // logical start edge (as in Chrome; Gecko anchors it before the shared gutter instead).
        if (is_reversed) {
            return Line<f32>{ start: f32Min(start_pos, end_pos), end: start_pos };
        }
        return Line<f32>{ start: start_pos, end: f32Max(start_pos, end_pos) };
    }

    /// Serialize the used track sizes and line names in the resolved value format of
    /// `grid-template-rows` / `grid-template-columns` (CSS Grid §resolved-track-list, mod.rs:1370-1419).
    fn formatTrackList(allocator: std.mem.Allocator, zoom: f32): []u8 {
        // Whether the track contains any occupied cells
        let out = OwnedBytes.init(allocator);
        if (_.positions.len == 0) {
            out.appendSlice("none") catch return [];
            return out.toOwnedSlice() catch [];
        }

        const eff_zoom: f32 = if (zoom > 0.0001) zoom else 1.0;
        let needs_space = false;
        let i: usize = 0;
        while (i < _.positions.len) {
            const wrote_names = appendBracketedLineNames(
                *out,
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
                out.appendByte(' ') catch break;
            }
            const pos = _.positions[i];
            const sz = f32Max(0.0, pos.end - pos.start) / eff_zoom;
            appendPxSize(*out, allocator, sz);
            needs_space = true;
            i += 1;
        }
        * = appendBracketedLineNames(
            *out,
            allocator,
            _.line_names,
            _.negative_implicit_tracks,
            _.positions.len,
            needs_space
        );
        return out.toOwnedSlice() catch [];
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
    items_vec: ManagedVec<DetailedGridItemsInfo> = ManagedVec<DetailedGridItemsInfo>.init(std.heap.page_allocator);
    // Grid area edge lookup used to resolve the grid placements of absolutely positioned children
    areas: []GridTemplateArea = [];
    areas_vec: ManagedVec<GridTemplateArea> = ManagedVec<GridTemplateArea>.init(std.heap.page_allocator);

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.rows.deinit(allocator);
        _.columns.deinit(allocator);
        _.items_vec.deinit();
        _.items = [];
        _.areas_vec.deinit();
        _.areas = [];
    }

    // Serialize the used row track sizes and line names in the resolved value format of the
    // `grid-template-rows` property (see <https://www.w3.org/TR/css-grid-1/#resolved-track-list>)
    // Track sizes are divided by `zoom` (the container's effective CSS `zoom`, or `1.0`) to give unzoomed px.
    // Write the used track sizes and line names of this axis to the passed writer in the
    // resolved value format of the `grid-template-rows`/`grid-template-columns` properties
    // (see <https://www.w3.org/TR/css-grid-1/#resolved-track-list>)
    // Track sizes are divided by `zoom` (the container's effective CSS `zoom`, or `1.0`) to give unzoomed px.
    fn gridTemplateRows(allocator: std.mem.Allocator, zoom: f32): []u8 {
        // Write the used row track sizes and line names to the passed writer in the resolved value
        // format of the `grid-template-rows` property
        // (see <https://www.w3.org/TR/css-grid-1/#resolved-track-list>)
        // Track sizes are divided by `zoom` (the container's effective CSS `zoom`, or `1.0`) to give unzoomed px.
        return _.rows.formatTrackList(allocator, zoom);
    }

    // Serialize the used column track sizes and line names in the resolved value format of the
    // `grid-template-columns` property (see <https://www.w3.org/TR/css-grid-1/#resolved-track-list>)
    // Track sizes are divided by `zoom` (the container's effective CSS `zoom`, or `1.0`) to give unzoomed px.
    fn gridTemplateColumns(allocator: std.mem.Allocator, zoom: f32): []u8 {
        // Write the used column track sizes and line names to the passed writer in the resolved value
        // format of the `grid-template-columns` property
        // (see <https://www.w3.org/TR/css-grid-1/#resolved-track-list>)
        // Track sizes are divided by `zoom` (the container's effective CSS `zoom`, or `1.0`) to give unzoomed px.
        return _.columns.formatTrackList(allocator, zoom);
    }

    /// Resolve the physical grid area for an absolutely positioned child (mod.rs:1225-1249).
    // Resolve the physical grid area for an absolutely positioned box from its grid placement.
    // The padding box and returned area use coordinates relative to the grid container's border box.
    fn resolveAbsoluteGridArea(
        grid_row: Line<GridPlacement>,
        // The items definite column-start and column-end (same as `column` field, except in a different coordinate system)
        // (as indexes into the Vec<GridTrack> stored in a grid's AbstractAxisTracks)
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
        // Determines whether the specified column contains any items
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
    // Resolve the grid container's style against the layout inputs (step 1 of `compute_grid_layout`)
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): DetailedGridInfo {
    // The container's `contain` style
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
    // CSS resolves percentage padding and border against the inline size of the containing
    // block. For a grid item under intrinsic measurement, that inline-size basis is the grid
    // area's width when it is definite.
    // Spec:
    // https://www.w3.org/TR/css-grid-1/#item-margins
    // https://www.w3.org/TR/CSS22/box.html#padding-properties
    const col_gap = style.gap.width.resolveOrZero(inner_w);
    const row_gap = style.gap.height.resolveOrZero(inner_h);

    let exp_col_tracks = expandTemplateTracks(store.allocator, style.grid_template_columns, inner_w, auto_rep_w.size, col_gap, auto_rep_w.strategy);
    defer exp_col_tracks.deinit();
    let exp_row_tracks = expandTemplateTracks(store.allocator, style.grid_template_rows, inner_h, auto_rep_h.size, row_gap, auto_rep_h.strategy);
    defer exp_row_tracks.deinit();

    const parsed_areas = parseGridTemplateAreasDetailed(store.allocator, style.grid_template_areas);
    const areas_slice: []const GridTemplateArea = if (parsed_areas.len > 0) parsed_areas.areas[0..parsed_areas.len] else [];
    const explicit_cols = if (exp_col_tracks.len >= parsed_areas.col_count) exp_col_tracks.len else parsed_areas.col_count;
    const explicit_rows = if (exp_row_tracks.len >= parsed_areas.row_count) exp_row_tracks.len else parsed_areas.row_count;

    const child_count = store.nodes[node_id as usize].children_len;
    const item_alloc_len: usize = if (child_count > 0) child_count else 1;
    let items_vec = ManagedVec<GridItem>.init(store.allocator);
    items_vec.reserve(item_alloc_len) catch { return DetailedGridInfo{}; };
    items_vec.len = item_alloc_len;
    items_vec.items = items_vec.buf[0..item_alloc_len];
    let items = items_vec.items;
    let oz_placements_vec = ManagedVec<ItemOzPlacement>.init(store.allocator);
    oz_placements_vec.reserve(item_alloc_len) catch { return DetailedGridInfo{}; };
    oz_placements_vec.len = item_alloc_len;
    oz_placements_vec.items = oz_placements_vec.buf[0..item_alloc_len];
    let oz_placements = oz_placements_vec.items;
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
        // The container's `justify-items` style
        // `normal` behaves as `stretch` for grid containers
        item.justify_self = resolveAlignSelf(cstyle.justify_self, style.justify_items, .Stretch);
        item.align_self = resolveAlignSelf(cstyle.align_self, style.align_items, .Stretch);

        // Resolve the static-position rectangle (the grid area determined by the grid-placement
        // properties) for an out-of-flow child of a positioned grid container.
        //
        // Content alignment (align-content/justify-content) may distribute free space before, between,
        // or after tracks. Grid lines used by absolutely positioned items resolve to the edges of the
        // tracks adjacent to the line rather than to the raw gutter offset:
        //   - As a start edge, a line resolves to the start of the track that follows it
        //   - As an end edge, a line resolves to the end of the track that precedes it
        const col_area_opt = findNamedAreaForAxis(areas_slice, cstyle.grid_area, true);
        const row_area_opt = findNamedAreaForAxis(areas_slice, cstyle.grid_area, false);
        // Create a new item from its style. Its placement (`row`/`column`) is filled in by the placement algorithm.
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
        } else if (area := col_area_opt) {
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

        // The item's definite row-start and row-end (same as `row` field, except in a different coordinate system)
        // (as indexes into the Vec<GridTrack> stored in a grid's AbstractAxisTracks)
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
        } else if (area := row_area_opt) {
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
    // Indicates that a grid cell is occupied by an item that was placed by the auto placement algorithm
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
        const occ_len = max_cols * max_rows;
        let occ_vec = ManagedVec<bool>.init(store.allocator);
        occ_vec.reserve(occ_len) catch { return DetailedGridInfo{}; };
        occ_vec.len = occ_len;
        occ_vec.items = occ_vec.buf[0..occ_len];
        let occ = occ_vec.items;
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

    let col_tracks_vec = ManagedVec<GridTrack>.init(store.allocator);
    col_tracks_vec.reserve(num_cols) catch { return DetailedGridInfo{}; };
    col_tracks_vec.len = num_cols;
    col_tracks_vec.items = col_tracks_vec.buf[0..num_cols];
    let col_tracks = col_tracks_vec.items;
    let row_tracks_vec = ManagedVec<GridTrack>.init(store.allocator);
    row_tracks_vec.reserve(num_rows) catch { return DetailedGridInfo{}; };
    row_tracks_vec.len = num_rows;
    row_tracks_vec.items = row_tracks_vec.buf[0..num_rows];
    let row_tracks = row_tracks_vec.items;

    let t: usize = 0;
    while (t < num_cols) {
        if (t < exp_col_tracks.tracks.items.len) {
            col_tracks[t] = exp_col_tracks.tracks.items[t];
        } else {
            const imp_c = if (t >= exp_col_tracks.tracks.items.len) t - exp_col_tracks.tracks.items.len else 0;
            const ac_fn = if (style.grid_auto_columns_list.len > 0) style.grid_auto_columns_list[imp_c % style.grid_auto_columns_list.len] else style.grid_auto_columns;
            col_tracks[t] = initGridTrack(ac_fn, inner_w, false);
        }
        t += 1;
    }
    t = 0;
    while (t < num_rows) {
        if (t < exp_row_tracks.tracks.items.len) {
            row_tracks[t] = exp_row_tracks.tracks.items[t];
        } else {
            const imp_r = if (t >= exp_row_tracks.tracks.items.len) t - exp_row_tracks.tracks.items.len else 0;
            const ar_fn = if (style.grid_auto_rows_list.len > 0) style.grid_auto_rows_list[imp_r % style.grid_auto_rows_list.len] else style.grid_auto_rows;
            row_tracks[t] = initGridTrack(ar_fn, inner_h, false);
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
    const is_y_rtl = (style.writing_mode == .VerticalLr && is_rtl);
    const col_avail_s = if (iw := inner_w) AvailableSpace.definite(iw) else input.avail_width;
    const row_avail_s = if (ih := inner_h) AvailableSpace.definite(ih) else input.avail_height;
    // Padding, border and scrollbar gutter combined
    const col_min_in: f32? = if (mnw := min_s.width) f32Max(0.0, mnw - inset_w) else null;
    const row_min_in: f32? = if (mnh := min_s.height) f32Max(0.0, mnh - inset_h) else null;
    const col_ac = justifyToAlignContent(style.justify_content);
    const row_ac = style.align_content orelse .Stretch;

    maximizeTracks(col_tracks, col_avail_s, col_gap);
    resolveFrTracks(col_tracks, inner_w, col_gap, 0.0);
    stretchAutoTracks(col_tracks, col_min_in, inner_w, col_gap, col_ac);
    * = computeTrackOffsetsWithAlignment(col_tracks, col_gap, inner_w, col_ac, is_rtl);

    maximizeTracks(row_tracks, row_avail_s, row_gap);
    resolveFrTracks(row_tracks, inner_h, row_gap, 0.0);
    stretchAutoTracks(row_tracks, row_min_in, inner_h, row_gap, row_ac);
    * = computeTrackOffsetsWithAlignment(row_tracks, row_gap, inner_h, row_ac, is_y_rtl);

    const origin_x = border.left + padding.left + (if (is_rtl) scrollbar.width else 0.0);
    const origin_y = border.top + padding.top;

    const final_col_pos_imp: u16 = if (num_cols > explicit_cols) ((num_cols - explicit_cols) as u16) else 0;
    const final_row_pos_imp: u16 = if (num_rows > explicit_rows) ((num_rows - explicit_rows) as u16) else 0;
    // A dynamically sized matrix (2d grid) which tracks the occupancy of each grid cell during auto-placement.
    // It also keeps tabs on how many tracks there are and which tracks are implicit and which are explicit.
    //
    // Occupancy is stored sparsely as per-track interval lists (in both orientations), so memory usage
    // is proportional to the number of placed items rather than the total number of grid cells.
    // The counts of implicit and explicit columns
    // Create a CellOccupancyMatrix given a set of provisional track counts. The grid can expand as needed to fit more tracks,
    // the provisional track counts represent a best effort attempt to avoid the extra allocations this requires.
    // Converts a grid line in OriginZero coordinates into the index of that same grid line in the GridTrackVec.
    //
    // This fallible version is used for the placement of absolutely positioned grid items:
    //
    //    If a grid-placement property refers to a non-existent line either by explicitly specifying such a line or by
    //    spanning outside of the existing implicit grid, it is instead treated as specifying auto (instead of creating
    //    new implicit grid lines).
    //
    // The infallible version above if used when placing regular in-flow grid items.
    const final_col_counts = TrackCounts.fromRaw(est.columns.negative_implicit, explicit_cols as u16, final_col_pos_imp);
    // The counts of implicit and explicit rows
    // For each row track: the occupied intervals within that row (in column coordinates)
    // Add empty tracks to the front and/or back of the per-track interval lists.
    // Interval contents are stored in OriginZero coordinates, so they do not need to shift.
    // OriginZero grid line cannot be less than the number of negative grid lines
    const final_row_counts = TrackCounts.fromRaw(est.rows.negative_implicit, explicit_rows as u16, final_row_pos_imp);

    let detailed_items_vec = ManagedVec<DetailedGridItemsInfo>.init(store.allocator);
    if (item_count > 0) {
        detailed_items_vec.reserve(item_count) catch {};
        let idx: usize = 0;
        while (idx < item_count) {
            detailed_items_vec.push(DetailedGridItemsInfo.fromGridItem(items[idx])) catch break;
            idx += 1;
        }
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
            // Convert grid-col-{start/end} into Option's of indexes into the columns vector
            // The Option is None if the style property is Auto and an unresolvable Span
            final_col_counts,
            col_tracks,
            origin_x,
            style.grid_template_column_names
        ),
        items: detailed_items_vec.items,
        items_vec: detailed_items_vec,
        areas: parsed_areas.areas,
        areas_vec: parsed_areas.areas_vec,
    };
}
