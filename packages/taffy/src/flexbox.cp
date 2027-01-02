// Source: Absorbed from /data/dev/capsurf/vendor/taffy/src/compute/flexbox.rs | Synced: 2026-12-03
// Pure CP CSS Flexbox layout algorithm: aspect_ratio transfer, automatic minimum size (overflow == Visible),
// box_sizing, two-phase intrinsic sizing, CSS §9.7 iterative grow/shrink freezing,
// multi-line wrap/wrap-reverse + all align_content modes, full baseline alignment & wrap-reverse fallback,
// scrollable_overflow content_size computation, and OOF static-position alignment via oof.cp.
// Computes the [flexbox](https://css-tricks.com/snippets/css/a-guide-to-flexbox/) layout algorithm on [`TaffyTree`](crate::TaffyTree) according to the [spec](https://www.w3.org/TR/css-flexbox-1/)

import { ManagedVec } from "cap:col";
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
    BoxSizing,
    BoxGenerationMode,
    Position,
    Contain,
    FlexDirection,
    FlexWrap,
    JustifyContent,
    AlignItems,
    AlignSelf,
    AlignContent,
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
    resolveDimBorderBox,
    resolveNodeExplicitSize,
    resolveNodeMinSize,
    resolveNodeMaxSize,
    markHiddenSubtree,
} from "./store.cp";
import {
    AxisStaticEdge,
    AlignmentSafety,
    AxisStaticAlign,
    AxisStaticPosition,
    OofCandidate,
    OofPositioningArea,
    layoutOofChildren,
} from "./oof.cp";

// The intermediate results of a flexbox calculation for a single item
struct FlexItem {
    // The identifier for the associated node
    node: NodeId = 0;
    position: Position = .Relative;
    relative_inset_x: f32 = 0.0;
    relative_inset_y: f32 = 0.0;
    margin_main_start: f32 = 0.0;
    margin_main_end: f32 = 0.0;
    margin_cross_start: f32 = 0.0;
    margin_cross_end: f32 = 0.0;
    margin_main_start_auto: bool = false;
    margin_main_end_auto: bool = false;
    margin_cross_start_auto: bool = false;
    margin_cross_end_auto: bool = false;
    pb_main: f32 = 0.0;
    pb_cross: f32 = 0.0;
    box_sizing: BoxSizing = .BorderBox;
    overflow_main: Overflow = .Visible;
    overflow_cross: Overflow = .Visible;
    overflow_x: Overflow = .Visible;
    overflow_y: Overflow = .Visible;
    // The contain style of the item
    contain: Contain = Contain.none();
    is_replaced: bool = false;
    is_compressible_replaced: bool = false;
    // The aspect ratio of this item
    aspect_ratio: f32? = null;
    // The flex grow style of the item
    flex_grow: f32 = 0.0;
    // The flex shrink style of the item
    flex_shrink: f32 = 1.0;
    // Whether the item's used flex basis is definite (rather than derived from the item's content)
    flex_basis_is_definite: bool = false;
    size_cross_is_auto: bool = true;
    flex_base_size: f32 = 0.0;
    // The proposed inner size of this item
    inner_flex_base_size: f32 = 0.0;
    resolved_min_main: f32 = 0.0;
    hypothetical_main_size: f32 = 0.0;
    target_main_size: f32 = 0.0;
    target_cross_size: f32 = 0.0;
    // Either the max- or min- content flex fraction
    // See https://www.w3.org/TR/css-flexbox-1/#intrinsic-main-sizes
    content_flex_fraction: f32 = 0.0;
    // The position of the bottom edge of this item
    baseline: f32 = 0.0;
    // Whether `baseline` came from an intrinsic child baseline (vs synthesized from pre-stretch cross size)
    has_intrinsic_baseline: bool = false;
    last_baseline_y: f32 = 0.0;
    has_intrinsic_last_baseline: bool = false;
    first_baseline_x: f32? = null;
    last_baseline_x: f32? = null;
    // A temporary value for the main offset
    //
    // Offset is the relative position from the item's natural flow position based on
    // relative position values, alignment, and justification. Does not include margin/padding/border.
    offset_main: f32 = 0.0;
    // A temporary value for the cross offset
    //
    // Offset is the relative position from the item's natural flow position based on
    // relative position values, alignment, and justification. Does not include margin/padding/border.
    offset_cross: f32 = 0.0;
    min_main: f32? = null;
    max_main: f32? = null;
    min_cross: f32? = null;
    max_cross: f32? = null;
    explicit_main: f32? = null;
    explicit_cross: f32? = null;
    // The cross-alignment of this item
    align_self: AlignItems = .Stretch;
    // Is the size of this item locked
    frozen: bool = false;
    // The amount by which this item has deviated from its target size
    violation: f32 = 0.0;
}

// A line of [`FlexItem`] used for intermediate computation
struct FlexLine {
    start_idx: usize = 0;
    end_idx: usize = 0;
    // The dimensions of the cross-axis
    cross_size: f32 = 0.0;
    cross_offset: f32 = 0.0;
    max_baseline: f32 = 0.0;
    max_baseline_to_bottom: f32 = 0.0;
    has_baseline: bool = false;
    baseline_item_count: usize = 0;
    max_last_baseline: f32 = 0.0;
    max_last_baseline_to_bottom: f32 = 0.0;
    has_last_baseline: bool = false;
    last_baseline_item_count: usize = 0;
}

// Values that can be cached during the flexbox algorithm
struct FlexAlgoConstants {
    // Is this segment a row
    is_row: bool = true;
    is_rtl: bool = false;
    is_main_rtl: bool = false;
    is_cross_rtl: bool = false;
    is_reverse: bool = false;
    // Is wrapping enabled (in either direction)
    is_wrap: bool = false;
    // Is the wrap direction inverted
    is_wrap_reverse: bool = false;
    // Are items balanced across lines (`flex-wrap: balance`)?
    is_balance: bool = false;
    min_line_count: usize = 1;
    // Whether the known main size of the node (if any) is definite. This is `false` when a parent
    // imposes a main size on this node that is derived from the node's own content, in which case
    // it is indefinite for the purposes of resolving percentage sizes of items and collecting items
    // into flex lines. See <https://www.w3.org/TR/css-flexbox-1/#definite-sizes>.
    known_main_size_is_definite: bool = false;
    // Whether the node has a known main size which is definite (as of the start of layout,
    // before the main size is determined from the node's contents)
    has_definite_main_size: bool = false;
    // Whether the node has a known cross size which is definite
    has_definite_cross_size: bool = false;
    // Whether the cross-axis space that non-stretched items are fit-content sized into is
    // definite (either the node's cross size is definite, or the cross-axis available space is).
    // A size resolved by fit-content sizing against definite available space is itself definite
    // (see <https://www.w3.org/TR/css-sizing-3/#definite>).
    cross_axis_available_space_is_definite: bool = false;
    inset_w: f32 = 0.0;
    inset_h: f32 = 0.0;
    inset_main: f32 = 0.0;
    inset_cross: f32 = 0.0;
    scrollbar_main: f32 = 0.0;
    scrollbar_cross: f32 = 0.0;
    main_gap: f32 = 0.0;
    cross_gap: f32 = 0.0;
    min_main: f32? = null;
    max_main: f32? = null;
    min_cross: f32? = null;
    max_cross: f32? = null;
    node_outer_main: f32? = null;
    node_inner_main: f32? = null;
    node_inner_cross: f32? = null;
    inner_w: f32? = null;
    inner_h: f32? = null;
    avail_inner_w: f32? = null;
    avail_inner_h: f32? = null;
}

struct BalanceSumEntry {
    prefix_sum: f64 = 0.0;
    is_zero: bool = false;
}

// Line sizing shared by the scoring and readback phases
struct BalanceLineSizes {
    // Per item, the prefix sum of the item sizes through it (each item also contributes
    // one trailing gap, so the size of the line holding items `start..=end` is
    // `sums[end].0 - sums[start - 1].0 - gap_between_items`), paired with whether the
    // item's (floored) size is zero
    sums: []BalanceSumEntry = [];
    // The size of the gap between adjacent items on a line
    gap_between_items: f64 = 0.0;
    // The container's inner main size, which lines may not exceed (unless they hold a
    // single item)
    limit: f64 = 0.0;

    // The total number of items
    fn itemCount(): usize {
        return _.sums.len;
    }

    // Whether the item at `index` has a (floored) size of zero
    fn isZeroItem(index: usize): bool {
        return _.sums[index].is_zero;
    }

    // The size of the line holding items `start..=end`
    fn lineSize(start: usize, end: usize): f64 {
        const start_sum: f64 = if (start == 0) 0.0 else _.sums[start - 1].prefix_sum;
        return _.sums[end].prefix_sum - start_sum - _.gap_between_items;
    }

    // The squared size of the line holding items `start..=end`, or [`INFEASIBLE`] for a
    // line of more than one item exceeding the limit
    fn lineCost(start: usize, end: usize): f64 {
        const sz = _.lineSize(start, end);
        if (end > start && sz > _.limit) {
            return std.math.inf(f64);
        }
        return sz * sz;
    }
}

// One row of the balancing dynamic program: divisions of item suffixes into exactly
// `lines` lines
struct BalanceRow {
    // The line sizing for the items being divided
    sizes: BalanceLineSizes;
    // See [`LineSizes::fit_ends`]
    fit_ends: []const u32;
    // The previous row: `prev[start]` is the minimum score of any valid division of items
    // `start..` into exactly `lines - 1` lines ([`INFEASIBLE`] if there is none)
    prev: []const f64;
    // The line ends that precede a non-zero item, in ascending order and capped to
    // `max_end`. Line ends preceding a *zero* item are constrained by the
    // zero-sized-item rule and handled separately: for a first line starting at `start`,
    // the only end preceding a zero item that can be part of a valid division is
    // `min(fit_ends[start], max_end)` — the line extended as far as the limit and the
    // remaining lines' one-item-each budget allow. Ending earlier is forbidden by the
    // rule (the zero item could be glued: the extended line fits and, per
    // [`LineSizes::suffix_greedy_line_counts`], what remains after even the longest glued
    // line divides validly into the remaining lines whenever what remains after the
    // shorter line does, which it must for the division to be feasible at all), and
    // ending later exceeds the limit on a line of more than one item.
    nonzero_ends: []const u32;
    // The largest possible end of the first line: the remaining `lines - 1` lines need
    // one item each
    max_end: usize;
}

// Computes the total space taken up by gaps in an axis given:
//   - The size of each gap
//   - The number of items (children or flex-lines) between which there are gaps
fn sumAxisGaps(gap: f32, item_count: usize): f32 {
    // Gaps only exist between items, so...
    if (item_count <= 1) {
        // ...if there are less than 2 items then there are no gaps
        return 0.0;
    }
    const gaps_n: usize = item_count - 1;
    // ...otherwise there are (num_items - 1) gaps
    return gap * (gaps_n as f32);
}

// Convert an item size in pixels to an `f64`, flooring negative sizes at zero. (An
// infinite size is clamped to the largest finite `f32` so that sums stay meaningful.)
fn balanceToSize(val: f32): f64 {
    const v64: f64 = val as f64;
    const max_f32: f64 = std.math.floatMax(f32) as f64;
    if (v64 <= 0.0) {
        return 0.0;
    }
    if (v64 > max_f32) {
        return max_f32;
    }
    return v64;
}

fn balancePartitionPointLt(arr: []const u32, lo_in: usize, hi_in: usize, target: usize): usize {
    let lo = lo_in;
    let hi = hi_in;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if ((arr[mid] as usize) < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

fn balancePartitionPointLe(arr: []const u32, len: usize, target: usize): usize {
    let lo: usize = 0;
    let hi: usize = len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if ((arr[mid] as usize) <= target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

/// Divide-and-conquer dynamic programming row solver for CSS Flexbox Level 2 `flex-wrap: balance`.
/// Ported 1:1 from `vendor/taffy/src/compute/flexbox.rs::balance::fill_row`.
// Compute `cur[start]` and `opts[start]` for `start` in `start_lo..=start_hi`, where
// `cur[start]` is the minimum over valid ends `end` of
// `row.sizes.line_cost(start, end) + row.prev[end + 1]` and `opts[start]` is the largest
// `end` achieving that minimum. Ends preceding a non-zero item are minimized over
// `row.nonzero_ends[col_lo..col_hi]`; the (at most one) end preceding a zero item allowed
// by the zero-sized-item rule is merged in afterwards.
//
// Uses the divide-and-conquer dynamic programming optimization: over the ends preceding
// non-zero items, the cost function satisfies the concave quadrangle inequality (it is
// the square of a quantity that increases in `end` and decreases in `start`, plus a term
// depending on `end` alone, with infeasibility monotone in line length), so the largest
// minimizing end is non-decreasing in `start`. Solving the middle `start` therefore
// splits the end range in two, and each recursion level scans each candidate end a
// bounded number of times. (The ends constrained by the zero-sized-item rule are *not*
// monotone this way, which is why they are excluded from the scan and merged in
// separately.)
fn balanceFillRow(
    row: BalanceRow,
    cur: []f64,
    opts: []u32,
    start_lo: usize,
    start_hi: usize,
    col_lo: usize,
    col_hi: usize
) {
    if (start_lo > start_hi) {
        return;
    }
    const infeasible = std.math.inf(f64);
    const start = start_lo + (start_hi - start_lo) / 2;

    // Minimize over the in-range ends preceding a non-zero item, starting from `start`
    // (the line must hold at least one item)
    const first_col = balancePartitionPointLt(row.nonzero_ends, col_lo, col_hi, start);
    let min_cost: f64 = infeasible;
    let min_col: usize? = null;
    let col = first_col;
    while (col < col_hi) {
        const end_idx = row.nonzero_ends[col] as usize;
        const lcost = row.sizes.lineCost(start, end_idx);
        if (std.math.isInf(lcost)) {
            break;
        }
        const cost = lcost + row.prev[end_idx + 1];
        // `<=` keeps the largest minimizing end (tie-break: assign most items to earlier lines)
        // `<=` keeps the *largest* minimizing end, assigning the most items to the
        // earliest lines as the tie-break requires
        if (cost <= min_cost) {
            min_cost = cost;
            min_col = col;
        }
        col += 1;
    }

    let min_end: usize? = null;
    if (mc := min_col) {
        min_end = row.nonzero_ends[mc] as usize;
    }

    // Merge the single end preceding a zero-sized item allowed by the zero-sized-item rule
    // Merge the single end preceding a zero item that the zero-sized-item rule allows
    const fit_end_s = row.fit_ends[start] as usize;
    // Every longer line also exceeds the limit
    const zero_end = if (fit_end_s < row.max_end) fit_end_s else row.max_end;
    if (zero_end + 1 < row.sizes.itemCount() && row.sizes.isZeroItem(zero_end + 1)) {
        const zcost = row.sizes.lineCost(start, zero_end) + row.prev[zero_end + 1];
        let take_zero = false;
        if (zcost < min_cost) {
            take_zero = true;
        } else if (zcost == min_cost) {
            if (me := min_end) {
                if (me < zero_end) {
                    take_zero = true;
                }
            } else {
                take_zero = true;
            }
        }
        if (take_zero) {
            min_cost = zcost;
            min_end = zero_end;
        }
    }

    // Infeasible states are excluded from the range by the caller, and every feasible
    // state has a valid transition (see [`LineSizes::suffix_greedy_line_counts`])
    cur[start] = min_cost;
    const chosen_end = min_end orelse start;
    opts[start] = chosen_end as u32;

    if (start > start_lo) {
        let left_col_hi = col_hi;
        if (mc := min_col) {
            left_col_hi = mc + 1;
        }
        // The zero-rule end is excluded from the narrowing: only the non-zero ends' minima
        // are monotone
        balanceFillRow(row, cur, opts, start_lo, start - 1, col_lo, left_col_hi);
    }
    if (start < start_hi) {
        const right_col_lo = min_col orelse first_col;
        balanceFillRow(row, cur, opts, start + 1, start_hi, right_col_lo, col_hi);
    }
}

/// Compute balanced line item counts minimizing sum of squared line sizes (`flex-wrap: balance`).
/// Ported 1:1 from `vendor/taffy/src/compute/flexbox.rs::balance::balanced_line_item_counts`.
/// Writes line counts into `out_counts` (must have length >= item_sizes.len) and returns number of lines.
// Determine the number of items on each line that balances items across lines, such that
// the largest line is as small as possible, with a minimum of `min_line_count` lines
// (or one line per item if there are fewer items).
//
// `item_sizes` must be non-empty. The returned line item counts are all non-zero and sum to
// the number of items.
//
// Runs in `O(line_count * item_count * log(item_count))` time using
// `O(line_count * item_count)` transient memory.
fn balancedLineItemCounts(
    allocator: std.mem.Allocator,
    item_sizes: []const f32,
    line_limit: f32,
    gap_between_items: f32,
    min_line_count: usize,
    out_counts: []usize
): usize {
    const item_count = item_sizes.len;
    if (item_count == 0) {
        return 0;
    }
    if (item_count == 1) {
        out_counts[0] = 1;
        return 1;
    }

    const gap_f64 = balanceToSize(gap_between_items);
    const limit_f64: f64 = if (std.math.isInf(line_limit)) std.math.inf(f64) else (line_limit as f64);

    let sums_vec = ManagedVec<BalanceSumEntry>.init(allocator);
    sums_vec.reserve(item_count) catch {
        out_counts[0] = item_count;
        return 1;
    };
    sums_vec.len = item_count;
    sums_vec.items = sums_vec.buf[0..item_count];
    let sums = sums_vec.items;

    let running_sum: f64 = 0.0;
    let i: usize = 0;
    while (i < item_count) {
        const sz = balanceToSize(item_sizes[i]);
        running_sum += sz + gap_f64;
        sums[i] = BalanceSumEntry{ prefix_sum: running_sum, is_zero: sz == 0.0 };
        i += 1;
    }

    const sizes = BalanceLineSizes{
        sums: sums,
        gap_between_items: gap_f64,
        limit: limit_f64,
    };

    // Compute suffix greedy line counts (fewest lines any suffix `start..` can validly divide into)
    let suffix_greedy_vec = ManagedVec<u32>.init(allocator);
    suffix_greedy_vec.reserve(item_count + 1) catch {
        out_counts[0] = item_count;
        return 1;
    };
    suffix_greedy_vec.len = item_count + 1;
    suffix_greedy_vec.items = suffix_greedy_vec.buf[0..item_count + 1];
    let suffix_greedy = suffix_greedy_vec.items;
    suffix_greedy[item_count] = 0;

    let greedy_end: usize = item_count;
    let rev_i: usize = item_count;
    while (rev_i > 0) {
        rev_i -= 1;
        while (greedy_end > rev_i + 1 && sizes.lineSize(rev_i, greedy_end - 1) > sizes.limit) {
            greedy_end -= 1;
        }
        // `suffix_greedy[start]` is the number of lines greedy line breaking produces for items
        // `start..`, which is also the *fewest* lines the suffix can validly be divided into
        suffix_greedy[rev_i] = 1 + suffix_greedy[greedy_end];
    }

    let clamped_min_lines = min_line_count;
    if (clamped_min_lines < 1) {
        clamped_min_lines = 1;
    }
    if (clamped_min_lines > item_count) {
        clamped_min_lines = item_count;
    }
    const greedy_total = suffix_greedy[0] as usize;
    // For every suffix of the items, the number of lines that greedy line breaking
    // produces for it: each line collects consecutive items until the next item no longer
    // fits, and if even the first item of a line doesn't fit, that line takes just the one
    // (overflowing) item. (The entry for the empty suffix is zero.)
    //
    // This is also the *fewest* lines each suffix can validly be divided into, and a
    // suffix can validly be divided into any number of lines from that count up to its
    // item count: dividing at greedy line ends never violates the zero-sized-item rule
    // (a line that can hold no more of the following items can never glue them), and
    // from any in-range line count the same holds with line ends capped to leave one
    // item per remaining line.
    const line_count = if (greedy_total > clamped_min_lines) greedy_total else clamped_min_lines;

    if (line_count <= 1) {
        out_counts[0] = item_count;
        return 1;
    }
    if (line_count >= item_count) {
        i = 0;
        while (i < item_count) {
            out_counts[i] = 1;
            i += 1;
        }
        return item_count;
    }

    // Compute fit_ends[start]: largest end such that lineSize(start, end) <= limit
    // For every `start`, the largest `end` such that the line holding items `start..=end`
    // does not exceed the limit (or `start` itself if even that one item overflows)
    let fit_ends_vec = ManagedVec<u32>.init(allocator);
    fit_ends_vec.reserve(item_count) catch {
        out_counts[0] = item_count;
        return 1;
    };
    fit_ends_vec.len = item_count;
    fit_ends_vec.items = fit_ends_vec.buf[0..item_count];
    let fit_ends = fit_ends_vec.items;

    let fit_end: usize = 0;
    i = 0;
    while (i < item_count) {
        if (fit_end < i) {
            // Lines starting later are smaller, so the fit end only moves up
            fit_end = i;
        }
        // The (exclusive) end of the greedy first line of the suffix, which only moves
        // down as the suffix grows leftwards since lines starting earlier are larger
        while (fit_end + 1 < item_count && sizes.lineSize(i, fit_end + 1) <= sizes.limit) {
            fit_end += 1;
        }
        fit_ends[i] = fit_end as u32;
        i += 1;
    }

    // Collect ends that precede a non-zero item
    let nonzero_ends_vec = ManagedVec<u32>.init(allocator);
    nonzero_ends_vec.reserve(item_count - 1) catch {
        out_counts[0] = item_count;
        return 1;
    };
    nonzero_ends_vec.len = item_count - 1;
    nonzero_ends_vec.items = nonzero_ends_vec.buf[0..item_count - 1];
    let nonzero_ends = nonzero_ends_vec.items;
    let nonzero_len: usize = 0;
    i = 0;
    while (i + 1 < item_count) {
        if (!sizes.isZeroItem(i + 1)) {
            nonzero_ends[nonzero_len] = i as u32;
            nonzero_len += 1;
        }
        i += 1;
    }

    const infeasible = std.math.inf(f64);
    let prev_vec = ManagedVec<f64>.init(allocator);
    prev_vec.reserve(item_count) catch {
        out_counts[0] = item_count;
        return 1;
    };
    prev_vec.len = item_count;
    prev_vec.items = prev_vec.buf[0..item_count];
    let prev = prev_vec.items;
    let cur_vec = ManagedVec<f64>.init(allocator);
    cur_vec.reserve(item_count) catch {
        out_counts[0] = item_count;
        return 1;
    };
    cur_vec.len = item_count;
    cur_vec.items = cur_vec.buf[0..item_count];
    let cur = cur_vec.items;
    const opts_len = (line_count - 1) * item_count;
    let opts_vec = ManagedVec<u32>.init(allocator);
    opts_vec.reserve(opts_len) catch {
        // One item per line is the only division (this covers `flex-line-count` of at least
        // the item count as well as every item overflowing a line of its own)
        out_counts[0] = item_count;
        return 1;
    };
    opts_vec.len = opts_len;
    opts_vec.items = opts_vec.buf[0..opts_len];
    let opts = opts_vec.items;

    i = 0;
    while (i < item_count) {
        // `prev[start]` is the minimum total score of any valid division of items `start..`
        // into exactly `lines - 1` lines ([`INFEASIBLE`] if there is none), and `cur` is the
        // row being computed for `lines` lines: a division into `lines` lines is a first line
        // `start..=end` plus a division of `end + 1..` into `lines - 1` lines.
        // `opts[(lines - 2) * item_count + start]` records the largest `end` achieving
        // `cur[start]`, from which the chosen division is read back.
        prev[i] = sizes.lineCost(i, item_count - 1);
        cur[i] = infeasible;
        i += 1;
    }
    i = 0;
    while (i < (line_count - 1) * item_count) {
        opts[i] = 0;
        i += 1;
    }

    let num_lines: usize = 2;
    while (num_lines <= line_count) {
        // The remaining `lines - 1` lines need one item each, bounding this line's end
        const max_end = item_count - num_lines;
        // Starts whose suffix doesn't fit in `lines` lines even with greedy breaking are
        // infeasible; they form a prefix (a longer suffix never needs fewer lines), and
        // excluding them keeps every state `fill_row` solves feasible
        let first_start: usize = 0;
        while (first_start < max_end && (suffix_greedy[first_start] as usize) > num_lines) {
            cur[first_start] = infeasible;
            first_start += 1;
        }
        const col_hi = balancePartitionPointLe(nonzero_ends, nonzero_len, max_end);
        const row = BalanceRow{
            sizes: sizes,
            fit_ends: fit_ends,
            prev: prev,
            nonzero_ends: nonzero_ends[0..nonzero_len],
            max_end: max_end,
        };
        const row_offset = (num_lines - 2) * item_count;
        const opts_row = opts[row_offset..(row_offset + item_count)];
        balanceFillRow(row, cur, opts_row, first_start, max_end, 0, col_hi);

        // Copy cur into prev for next DP layer
        i = 0;
        while (i < item_count) {
            prev[i] = cur[i];
            cur[i] = infeasible;
            i += 1;
        }
        num_lines += 1;
    }

    // Read division back out front to back
    let out_idx: usize = 0;
    let start_pos: usize = 0;
    let rem_lines: usize = line_count;
    while (rem_lines >= 2) {
        const end_pos = opts[(rem_lines - 2) * item_count + start_pos] as usize;
        out_counts[out_idx] = end_pos - start_pos + 1;
        out_idx += 1;
        start_pos = end_pos + 1;
        rem_lines -= 1;
    }
    out_counts[out_idx] = item_count - start_pos;
    out_idx += 1;
    return out_idx;
}

/// Collect flex items into balanced flex lines (`flex-wrap: balance` / `balance-reverse`).
/// Ported 1:1 from `vendor/taffy/src/compute/flexbox.rs::collect_balanced_flex_lines`.
// Collect flex items into balanced flex lines (`flex-wrap: balance`), such that the largest
// line is as small as possible.
//
// See <https://drafts.csswg.org/css-flexbox-2/#balance-values>
fn collectBalancedFlexLines(
    allocator: std.mem.Allocator,
    consts: FlexAlgoConstants,
    avail_main_space: AvailableSpace,
    items: []const FlexItem,
    lines: []FlexLine
): usize {
    const item_count = items.len;
    if (item_count == 0) {
        return 0;
    }

    // Determine effective main-axis available space for balanced wrapping
    let eff_avail = AvailableSpace.maxContent();
    // If the container's known main size is derived from its own content (and is thus indefinite)
    // then items are balanced without a size limit, matching how the container was sized under a
    // min/max-content constraint.
    if (consts.known_main_size_is_definite) {
        if (max_m := consts.max_main) {
            const avail_opt = avail_main_space.intoOption() orelse max_m;
            // If the container's main size is not definite then it is at most the max main size,
            // so the max size (and not the available space) is the limit that items wrap against.
            let capped = if (consts.has_definite_main_size) avail_opt else f32Min(avail_opt, max_m);
            if (min_m := consts.min_main) {
                // A column container's automatic main size is content-based, so definite available space
                // handed down by an ancestor does not constrain where its lines wrap. Automatic widths
                // resolve against available space, so rows do wrap against it.
                capped = f32Max(capped, min_m);
            }
            eff_avail = AvailableSpace.definite(f32Max(0.0, capped - consts.inset_main));
        } else if (!consts.is_row && !consts.has_definite_main_size && avail_main_space.isDefinite()) {
            // If we're sizing under a min-content constraint then we take every possible wrapping
            // opportunity and place each item in its own line, the same as greedy wrapping (the
            // min-content main size of a multi-line container is the size of its largest item)
            eff_avail = AvailableSpace.maxContent();
        } else {
            eff_avail = avail_main_space;
        }
    }

    // Under MinContent constraint, place each item on its own line
    if (eff_avail.isMinContent()) {
        let i: usize = 0;
        while (i < item_count) {
            lines[i] = FlexLine{ start_idx: i, end_idx: i + 1 };
            i += 1;
        }
        return item_count;
    }

    // The base size of this item
    const line_break_size: f32 = eff_avail.intoOption() orelse std.math.inf(f32);
    let item_sizes_vec = ManagedVec<f32>.init(allocator);
    item_sizes_vec.reserve(item_count) catch {
        lines[0] = FlexLine{ start_idx: 0, end_idx: item_count };
        return 1;
    };
    item_sizes_vec.len = item_count;
    item_sizes_vec.items = item_sizes_vec.buf[0..item_count];
    let item_sizes = item_sizes_vec.items;

    let i: usize = 0;
    while (i < item_count) {
        item_sizes[i] = items[i].hypothetical_main_size + items[i].margin_main_start + items[i].margin_main_end;
        i += 1;
    }

    let counts_vec = ManagedVec<usize>.init(allocator);
    counts_vec.reserve(item_count) catch {
        lines[0] = FlexLine{ start_idx: 0, end_idx: item_count };
        return 1;
    };
    counts_vec.len = item_count;
    counts_vec.items = counts_vec.buf[0..item_count];
    let counts = counts_vec.items;

    const num_lines = balancedLineItemCounts(
        allocator,
        item_sizes,
        line_break_size,
        consts.main_gap,
        consts.min_line_count,
        counts
    );

    let cursor: usize = 0;
    let li: usize = 0;
    while (li < num_lines) {
        const cnt = counts[li];
        lines[li] = FlexLine{ start_idx: cursor, end_idx: cursor + cnt };
        cursor += cnt;
        li += 1;
    }
    return num_lines;
}

/// Standard greedy flex line breaking (`flex-wrap: wrap` / `wrap-reverse`).
// Collect flex items into flex lines.
//
// # [9.3. Main Size Determination](https://www.w3.org/TR/css-flexbox-1/#main-sizing)
//
// - [**Collect flex items into flex lines**](https://www.w3.org/TR/css-flexbox-1/#algo-line-break):
//
//     - If the flex container is single-line, collect all the flex items into a single flex line.
//
//     - Otherwise, starting from the first uncollected item, collect consecutive items one by one until the first time that the next collected item would not fit into the flex container’s inner main size
//       (or until a forced break is encountered, see [§10 Fragmenting Flex Layout](https://www.w3.org/TR/css-flexbox-1/#pagination)).
//       If the very first uncollected item wouldn't fit, collect just it into the line.
//
//       For this step, the size of a flex item is its outer hypothetical main size. (**Note: This can be negative**.)
//
//       Repeat until all flex items have been collected into flex lines.
//
//       **Note that the "collect as many" line will collect zero-sized flex items onto the end of the previous line even if the last non-zero item exactly "filled up" the line**.
fn collectGreedyFlexLines(
    is_wrap: bool,
    avail_main: f32?,
    main_gap: f32,
    items: []const FlexItem,
    lines: []FlexLine
): usize {
    const item_count = items.len;
    if (item_count == 0) {
        return 0;
    }
    if (!is_wrap || avail_main == null) {
        lines[0] = FlexLine{ start_idx: 0, end_idx: item_count };
        return 1;
    }
    const limit = avail_main orelse 0.0;
    let line_count: usize = 0;
    let line_start: usize = 0;
    // Find index of the first item in the next line
    // (or the last item if all remaining items are in the current line)
    let line_main: f32 = 0.0;
    let idx: usize = 0;
    while (idx < item_count) {
        // The proposed outer size of this item
        // Wrapping into multiple lines requires a definite main size. If the container's known main size
        // is derived from its own content (and is thus indefinite) then all items are collected into a
        // single flex line, matching how the container was sized under a min/max-content constraint.
        // If the container's main size is not definite then it is at most the max main size,
        // so the max size (and not the available space) is the limit that items wrap against.
        // A column container's automatic main size is content-based, so definite available space
        // handed down by an ancestor does not constrain where its lines wrap. Automatic widths
        // resolve against available space, so rows do wrap against it.
        // If we're sizing under a max-content constraint then the flex items will never wrap
        // (at least for now - future extensions to the CSS spec may add provisions for forced wrap points)
        // If flex-wrap is Wrap and we're sizing under a min-content constraint, then we take every possible wrapping opportunity
        // and place each item in it's own line
        const outer_main = items[idx].hypothetical_main_size + items[idx].margin_main_start + items[idx].margin_main_end;
        // Gaps only occur between items (not before the first one or after the last one)
        // So first item in the line does not contribute a gap to the line length
        const gap_add: f32 = if (idx > line_start) main_gap else 0.0;
        if (idx > line_start && line_main + gap_add + outer_main > limit + 0.001) {
            lines[line_count] = FlexLine{ start_idx: line_start, end_idx: idx };
            line_count += 1;
            line_start = idx;
            line_main = outer_main;
        } else {
            line_main += gap_add + outer_main;
        }
        idx += 1;
    }
    lines[line_count] = FlexLine{ start_idx: line_start, end_idx: item_count };
    line_count += 1;
    return line_count;
}

/// Compute whether each of an item's known dimensions should be treated as definite when performing
/// layout on the item (CSS Flexbox §9.8 Definite and Indefinite Sizes).
/// Ported 1:1 from `vendor/taffy/src/compute/flexbox.rs::item_known_dimension_definiteness`.
fn itemKnownDimensionDefiniteness(consts: FlexAlgoConstants, item: FlexItem): Size<bool> {
    // The minimum size of the item. This differs from min_size above because it also
    // takes into account content based automatic minimum sizes
    const main_is_definite = consts.has_definite_main_size || item.flex_basis_is_definite;
    // An item's cross size is definite if it is stretched (it stretches to the flex line, whose
    // size is known by the time the item's final layout is performed), or if its cross size style
    // resolved to a definite size. Additionally, a non-stretched item's cross *width* is fit-content
    // sized, and a size resolved by fit-content sizing against definite available space is itself
    // definite (<https://www.w3.org/TR/css-sizing-3/#definite>). The same does not apply to cross
    // heights, which are content-based and therefore indefinite when not stretched.
    const has_cross_auto_margins = item.margin_cross_start_auto || item.margin_cross_end_auto;
    const is_stretched = !has_cross_auto_margins
        && item.align_self == .Stretch
        && item.size_cross_is_auto
        && !item.is_replaced;
    const cross_is_definite = is_stretched
        || item.explicit_cross != null
        || (!consts.is_row && consts.cross_axis_available_space_is_definite);

    if (consts.is_row) {
        return Size<bool>{ width: main_is_definite, height: cross_is_definite };
    }
    return Size<bool>{ width: cross_is_definite, height: main_is_definite };
}

/// Resolve a `position: relative` flex item's `inset` into physical `(dx, dy)` pixel offsets,
/// respecting RTL horizontal priority (`right` takes precedence over `left` in RTL) and
/// vertical priority (`top` takes precedence over `bottom`).
/// Ported 1:1 from `vendor/taffy/src/compute/flexbox.rs::resolve_relative_inset`.
// Resolve a `position: relative` item's inset to a single offset in the container's flex axes,
// accounting for flex direction and writing direction.
fn resolveRelativeInset(
    style: Style,
    inner_w: f32?,
    inner_h: f32?,
    is_rtl: bool
): Point<f32> {
    if (style.position != .Relative) {
        return Point<f32>{ x: 0.0, y: 0.0 };
    }
    const left_opt = style.inset.left.resolve(inner_w);
    const right_opt = style.inset.right.resolve(inner_w);
    const top_opt = style.inset.top.resolve(inner_h);
    const bottom_opt = style.inset.bottom.resolve(inner_h);

    let dx: f32 = 0.0;
    if (is_rtl) {
        if (rv := right_opt) {
            dx = 0.0 - rv;
        } else if (lv := left_opt) {
            dx = lv;
        }
    } else {
        if (lv := left_opt) {
            dx = lv;
        } else if (rv := right_opt) {
            dx = 0.0 - rv;
        }
    }

    let dy: f32 = 0.0;
    if (tv := top_opt) {
        dy = tv;
    } else if (bv := bottom_opt) {
        dy = 0.0 - bv;
    }

    return Point<f32>{ x: dx, y: dy };
}

/// Compute the layout of an empty flex container (zero children or only out-of-flow/hidden children),
/// preserving aspect-ratio transfer, min/max clamping, scrollbar gutter, and OOF static positioning.
/// Ported 1:1 from `vendor/taffy/src/compute/flexbox.rs::compute_empty_container_layout`.
// Compute the layout of a flex container with no children. Equivalent to running the remainder of
// [`compute_preliminary`] with zero flex items, without generating items or lines.
fn computeEmptyContainerLayout(
    store: *TaffyStore,
    node_id: NodeId,
    style: Style,
    input: LayoutInput,
    known_w: f32?,
    known_h: f32?,
    min_s: Size<f32?>,
    // The maximum allowable size of this item
    max_s: Size<f32?>,
    aspect_ratio: f32?,
    padding: Rect<f32>,
    border: Rect<f32>,
    margin: Rect<f32>,
    scrollbar: Size<f32>,
    pb_w: f32,
    pb_h: f32,
    inset_w: f32,
    inset_h: f32,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    const ar_pair = applyAspectRatioToSize(
        Size<f32?>{ width: known_w, height: known_h },
        aspect_ratio,
        pb_w,
        pb_h,
        style.box_sizing
    );
    const min_floor_w = f32Max(0.0, inset_w - scrollbar.width);
    const min_floor_h = f32Max(0.0, inset_h - scrollbar.height);
    const raw_w = ar_pair.width orelse inset_w;
    const raw_h = ar_pair.height orelse inset_h;
    const fw = f32Max(f32Max(inset_w, min_floor_w), f32Clamp(raw_w, min_s.width, max_s.width));
    const fh = f32Max(f32Max(inset_h, min_floor_h), f32Clamp(raw_h, min_s.height, max_s.height));

    if (input.run_mode == .ComputeSize) {
        // With no children there are no out-of-flow candidates, so the positioning area's value is
        // never read. It still has to be `Some`: that is what makes `compute_oof_layout` clear a
        // stale hoisted-children list from a run in which the container still had descendants.
        return LayoutOutput.fromSize(fw, fh);
    }

    let lay = Layout.zero();
    lay.size = Size<f32>{ width: fw, height: fh };
    lay.content_size = Size<f32>{ width: fw, height: fh };
    lay.scrollbar_size = scrollbar;
    lay.padding = padding;
    lay.border = border;
    lay.margin = margin;
    store.setLayout(node_id, lay);

    const oof_ov = layoutFlexAbsoluteChildren(
        store,
        node_id,
        style,
        fw,
        fh,
        border,
        padding,
        scrollbar,
        compute_child
    );

    const rtl_right_pad: f32 = if (style.direction == .Rtl)
        f32Max(0.0, fw - rectHorizontalSum(border) - scrollbar.width)
    else
        0.0;
    const content_w = f32Max(f32Max(fw, oof_ov.width), rtl_right_pad);
    const content_h = f32Max(fh, oof_ov.height);
    lay.content_size = Size<f32>{ width: content_w, height: content_h };
    store.setLayout(node_id, lay);

    return LayoutOutput{
        size: lay.size,
        content_size: lay.content_size,
        first_baseline_y: null,
    };
}

/// Determine the flex container's outer main size (CSS Flexbox §9.9.1 intrinsic sizing).
/// Ported 1:1 from `vendor/taffy/src/compute/flexbox.rs::determine_container_main_size`.
/// Handles Definite, MinContent (wrap & non-wrap), MaxContent, flex_grow/flex_shrink fraction
/// inversion, and balanced multi-line fit-content sizing.
// Determine the container's main size (if not already known)
fn determineContainerMainSize(
    store: *TaffyStore,
    consts: FlexAlgoConstants,
    avail_main_space: AvailableSpace,
    avail_cross_space: AvailableSpace,
    items: *[]FlexItem,
    lines: []const FlexLine,
    line_count: usize,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): f32 {
    const main_inset = consts.inset_main;
    let outer_main: f32 = 0.0;

    if (known_outer := consts.node_outer_main) {
        outer_main = known_outer;
    } else if (avail_main_space.isDefinite()) {
        const avail_val = avail_main_space.intoOption() orelse 0.0;
        let longest_line: f32 = 0.0;
        let li: usize = 0;
        while (li < line_count) {
            const s = lines[li].start_idx;
            const e = lines[li].end_idx;
            let line_sum = sumAxisGaps(consts.main_gap, e - s);
            let k = s;
            while (k < e) {
                let item_base = items[k].flex_base_size;
                if (mm := items[k].min_main) {
                    item_base = f32Max(item_base, mm);
                }
                const outer_len = f32Max(
                    items[k].pb_main,
                    item_base + items[k].margin_main_start + items[k].margin_main_end
                );
                line_sum += outer_len;
                k += 1;
            }
            if (line_sum > longest_line) {
                longest_line = line_sum;
            }
            li += 1;
        }
        const sz = longest_line + main_inset;

        // A balanced container can produce multiple lines that all fit within the
        // available space (via `flex-line-count`), in which case fit-content sizing
        // uses its max-content size: the longest line when items are balanced across
        // the minimum line count without a size limit.
        if (consts.is_balance && items.len > 0) {
            let item_lengths_vec = ManagedVec<f32>.init(store.allocator);
            item_lengths_vec.reserve(items.len) catch {
                outer_main = if (line_count > 1) f32Max(sz, avail_val) else sz;
                return f32Max(
                    f32Max(0.0, main_inset - consts.scrollbar_main),
                    f32Clamp(outer_main, consts.min_main, consts.max_main)
                );
            };
            item_lengths_vec.len = items.len;
            item_lengths_vec.items = item_lengths_vec.buf[0..items.len];
            let item_lengths = item_lengths_vec.items;
            let flat_idx: usize = 0;
            li = 0;
            while (li < line_count) {
                let k = lines[li].start_idx;
                while (k < lines[li].end_idx) {
                    let item_base = items[k].flex_base_size;
                    if (mm := items[k].min_main) {
                        item_base = f32Max(item_base, mm);
                    }
                    item_lengths[flat_idx] = f32Max(
                        items[k].pb_main,
                        item_base + items[k].margin_main_start + items[k].margin_main_end
                    );
                    flat_idx += 1;
                    k += 1;
                }
                li += 1;
            }
            let bal_counts_vec = ManagedVec<usize>.init(store.allocator);
            bal_counts_vec.reserve(flat_idx) catch {
                outer_main = if (line_count > 1) f32Max(sz, avail_val) else sz;
                return f32Max(
                    f32Max(0.0, main_inset - consts.scrollbar_main),
                    f32Clamp(outer_main, consts.min_main, consts.max_main)
                );
            };
            bal_counts_vec.len = flat_idx;
            bal_counts_vec.items = bal_counts_vec.buf[0..flat_idx];
            let bal_counts = bal_counts_vec.items;

            const bal_lines = balancedLineItemCounts(
                store.allocator,
                item_lengths[0..flat_idx],
                std.math.inf(f32),
                consts.main_gap,
                consts.min_line_count,
                bal_counts
            );
            let widest_bal: f32 = 0.0;
            let pos: usize = 0;
            let bi: usize = 0;
            while (bi < bal_lines) {
                const cnt = bal_counts[bi];
                let blen = sumAxisGaps(consts.main_gap, cnt);
                let j: usize = 0;
                while (j < cnt) {
                    blen += item_lengths[pos + j];
                    j += 1;
                }
                if (blen > widest_bal) {
                    widest_bal = blen;
                }
                pos += cnt;
                bi += 1;
            }
            const max_content_sz = widest_bal + main_inset;
            outer_main = f32Max(sz, f32Min(max_content_sz, avail_val));
        } else if (line_count > 1) {
            outer_main = f32Max(sz, avail_val);
        } else {
            outer_main = sz;
        }
    } else if (avail_main_space.isMinContent() && consts.is_wrap) {
        let longest_line: f32 = 0.0;
        let li: usize = 0;
        while (li < line_count) {
            const s = lines[li].start_idx;
            const e = lines[li].end_idx;
            let line_sum = sumAxisGaps(consts.main_gap, e - s);
            let k = s;
            while (k < e) {
                let item_base = items[k].flex_base_size;
                if (mm := items[k].min_main) {
                    item_base = f32Max(item_base, mm);
                }
                const outer_len = f32Max(
                    items[k].pb_main,
                    item_base + items[k].margin_main_start + items[k].margin_main_end
                );
                line_sum += outer_len;
                k += 1;
            }
            if (line_sum > longest_line) {
                longest_line = line_sum;
            }
            li += 1;
        }
        outer_main = longest_line + main_inset;
    } else {
        // CSS Flexbox §9.9.1: MinContent (nowrap) or MaxContent intrinsic main size inversion
        // Define a base main_size variable. This is mutated once for iteration over the outer
        // loop over the flex lines as:
        //   "The flex container’s max-content size is the largest sum of the afore-calculated sizes of all items within a single line."
        let main_size: f32 = 0.0;
        let li: usize = 0;
        while (li < line_count) {
            const s = lines[li].start_idx;
            const e = lines[li].end_idx;
            let k = s;
            while (k < e) {
                const style_min = items[k].min_main;
                const style_max = items[k].max_main;
                const style_pref = items[k].explicit_main;
                const margin_sum = items[k].margin_main_start + items[k].margin_main_end;

                // The spec seems a bit unclear on this point (my initial reading was that the `.maybe_max(style_preferred)` should
                // not be included here), however for row containers this matches both Chrome and Firefox as of 9th March 2023.
                // For column containers the flex base size alone is the clamping basis (as the spec says): a column item's
                // `height` must not inflate the container's max-content size beyond the item's flex-basis.
                //
                // Spec: https://www.w3.org/TR/css-flexbox-1/#intrinsic-item-contributions
                // Spec modification: https://www.w3.org/TR/css-flexbox-1/#change-2016-max-contribution
                // Issue: https://github.com/w3c/csswg-drafts/issues/1435
                // Gentest: padding_border_overrides_size_flex_basis_0.html
                // Gentest: blockflex_min_content_ignores_own_height_as_percentage_basis.html
                let clamping_basis = items[k].flex_base_size;
                if (consts.is_row) {
                    if (pref := style_pref) {
                        clamping_basis = f32Max(clamping_basis, pref);
                    }
                }
                const flex_basis_min: f32? = if (items[k].flex_shrink == 0.0) clamping_basis else null;
                const flex_basis_max: f32? = if (items[k].flex_grow == 0.0) clamping_basis else null;

                let min_main_sz = items[k].resolved_min_main;
                if (sm := style_min) {
                    min_main_sz = f32Max(min_main_sz, sm);
                }
                if (fbm := flex_basis_min) {
                    min_main_sz = f32Max(min_main_sz, fbm);
                }

                let max_main_sz = std.math.inf(f32);
                if (sx := style_max) {
                    max_main_sz = f32Min(max_main_sz, sx);
                }
                if (fbx := flex_basis_max) {
                    max_main_sz = f32Min(max_main_sz, fbx);
                }

                let content_contribution: f32 = 0.0;
                let handled = false;
                if (pref := style_pref) {
                    if (max_main_sz <= min_main_sz || max_main_sz <= pref) {
                        // If the clamping values are such that max <= min, then we can avoid the expensive step of computing the content size
                        // as we know that the clamping values will override it anyway
                        content_contribution = f32Max(min_main_sz, f32Min(pref, max_main_sz)) + margin_sum;
                        handled = true;
                    }
                } else if (max_main_sz <= min_main_sz) {
                    content_contribution = min_main_sz + margin_sum;
                    handled = true;
                }

                if (!handled) {
                    // Else compute the min- or -max content size and apply the full formula for computing the
                    // min- or max- content contribution
                    if (items[k].overflow_main.isScrollContainer()) {
                        content_contribution = items[k].flex_base_size + margin_sum;
                    } else if (pref := style_pref) {
                        // If the item has a definite preferred main size then that is its content
                        // contribution (an inherent-size measure of the item would return it), floored
                        // by the item's main-axis padding+border, so measuring the item can be skipped.
                        // Min/max clamping is applied in the same way as for measured contributions.
                        const inner_m = f32Max(items[k].pb_main, pref);
                        // This is somewhat bizarre in that it's asymmetrical depending whether the flex container is a column or a row.
                        //
                        // I *think* this might relate to https://drafts.csswg.org/css-flexbox-1/#algo-main-container:
                        //
                        //    "The automatic block size of a block-level flex container is its max-content size."
                        //
                        // Which could suggest that flex-basis defining a vertical size does not shrink because it is in the block axis, and the automatic size
                        // in the block axis is a MAX content size. Whereas a flex-basis defining a horizontal size does shrink because the automatic size in
                        // inline axis is MIN content size (although I don't have a reference for that).
                        //
                        // Ultimately, this was not found by reading the spec, but by trial and error fixing tests to align with Webkit/Firefox output.
                        // (see the `flex_basis_unconstraint_row` and `flex_basis_uncontraint_column` generated tests which demonstrate this)
                        if (consts.is_row) {
                            content_contribution = f32Clamp(inner_m + margin_sum, style_min, style_max);
                        } else {
                            content_contribution = f32Clamp(f32Max(inner_m, items[k].flex_base_size) + margin_sum, style_min, style_max);
                        }
                    } else {
                        let cross_avail_for_child = avail_cross_space;
                        if (cv := avail_cross_space.intoOption()) {
                            // Parent size for child sizing
                            const base_cross = consts.node_inner_cross orelse cv;
                            const reduced = f32Max(0.0, base_cross - items[k].margin_cross_start - items[k].margin_cross_end);
                            // Available space for child sizing (excluding the child's margins)
                            const clamped_cross = f32Clamp(reduced, items[k].min_cross, items[k].max_cross);
                            cross_avail_for_child = AvailableSpace.definite(clamped_cross);
                        }
                        let ckd_cross = items[k].explicit_cross;
                        if (cc := ckd_cross) {
                            ckd_cross = f32Clamp(cc, items[k].min_cross, items[k].max_cross);
                        }
                        if (items[k].align_self == .Stretch && ckd_cross == null && !items[k].is_replaced) {
                            ckd_cross = cross_avail_for_child.intoOption();
                        }

                        const m_in = LayoutInput{
                            run_mode: .ComputeSize,
                            sizing_mode: .ContentSize,
                            known_width: if (consts.is_row) null else ckd_cross,
                            // Known dimensions for child sizing
                            known_height: if (consts.is_row) ckd_cross else null,
                            parent_width: consts.inner_w,
                            parent_height: consts.inner_h,
                            avail_width: if (consts.is_row) avail_main_space else cross_avail_for_child,
                            avail_height: if (consts.is_row) cross_avail_for_child else avail_main_space,
                        };
                        // Clamp the definite cross size by the cross min/max sizes, as
                        // `determine_flex_base_size` does: an item measured wider than its
                        // max-width wraps onto fewer lines and under-reports its height.
                        const m_out = compute_child(store, items[k].node, m_in);
                        let inner_m = if (consts.is_row) m_out.size.width else m_out.size.height;

                        if (ar := items[k].aspect_ratio) {
                            if (ar > 0.0) {
                                if (cc := ckd_cross) {
                                    const transferred = deriveMainFromCrossRatio(
                                        cc,
                                        consts.is_row,
                                        ar,
                                        items[k].pb_main,
                                        items[k].pb_cross,
                                        items[k].box_sizing
                                    );
                                    inner_m = f32Max(inner_m, transferred);
                                }
                            }
                        }

                        if (items[k].is_compressible_replaced && avail_main_space.isMinContent()) {
                            inner_m = f32Min(inner_m, items[k].pb_main);
                        }

                        if (consts.is_row) {
                            content_contribution = f32Clamp(inner_m + margin_sum, style_min, style_max);
                        } else {
                            content_contribution = f32Clamp(f32Max(inner_m, items[k].flex_base_size) + margin_sum, style_min, style_max);
                        }
                    }
                }

                const diff = content_contribution - margin_sum - items[k].flex_base_size;
                if (diff > 0.0) {
                    // let flex_fraction = line_flex_fraction;
                    items[k].content_flex_fraction = diff / f32Max(1.0, items[k].flex_grow);
                } else if (diff < 0.0) {
                    const scaled_shrink = f32Max(1.0, items[k].flex_shrink) * items[k].inner_flex_base_size;
                    // We are assuming that diff is 0.0 here and that we haven't accidentally introduced a NaN
                    if (scaled_shrink > 0.0) {
                        items[k].content_flex_fraction = diff / scaled_shrink;
                    } else {
                        items[k].content_flex_fraction = 0.0;
                    }
                } else {
                    items[k].content_flex_fraction = 0.0;
                }
                k += 1;
            }

            // Add each item’s flex base size to the product of:
            //   - its flex grow factor (or scaled flex shrink factor,if the chosen max-content flex fraction was negative)
            //   - the chosen max-content flex fraction
            // then clamp that result by the max main size floored by the min main size.
            //
            // The flex container’s max-content size is the largest sum of the afore-calculated sizes of all items within a single line.
            // A wrapping row container is at least as large as its largest item (which matters when another item
            // has a negative margin). This matches Chrome. Firefox does not apply this floor.
            const floor_by_largest_item = consts.is_wrap && consts.is_row;
            let largest_item_size: f32 = 0.0;
            // TODO Spec says to scale everything by the line's max flex fraction. But neither Chrome nor firefox implement this
            // so we don't either. But if we did want to, we'd need this computation here (and to use it below):
            //
            // Within each line, find the largest max-content flex fraction among all the flex items.
            // let line_flex_fraction = line
            //     .items
            //     .iter()
            //     .map(|item| item.content_flex_fraction)
            //     .max_by(|a, b| a.total_cmp(b))
            //     .unwrap_or(0.0); // Unwrap case never gets hit because there is always at least one item a line
            let item_main_sum: f32 = 0.0;
            k = s;
            while (k < e) {
                const ff = items[k].content_flex_fraction;
                let flex_contrib: f32 = 0.0;
                if (ff > 0.0) {
                    flex_contrib = f32Max(1.0, items[k].flex_grow) * ff;
                } else if (ff < 0.0) {
                    const scaled_shrink = f32Max(1.0, items[k].flex_shrink) * items[k].inner_flex_base_size;
                    if (scaled_shrink > 0.0) {
                        flex_contrib = scaled_shrink * ff;
                    }
                }
                // Either the min- or max- content size depending on which constraint we are sizing under.
                // TODO: Optimise by using already computed values where available
                // A known cross size is transferred through the item's aspect-ratio
                // and floors the measured content size
                const item_total = items[k].flex_base_size + flex_contrib + items[k].margin_main_start + items[k].margin_main_end;
                if (floor_by_largest_item && item_total > largest_item_size) {
                    largest_item_size = item_total;
                }
                item_main_sum += item_total;
                k += 1;
            }
            const gap_sum = sumAxisGaps(consts.main_gap, e - s);
            main_size = f32Max(main_size, f32Max(largest_item_size, item_main_sum + gap_sum));
            li += 1;
        }
        outer_main = main_size + main_inset;
    }

    // let outer_main_size = inner_main_size + constants.padding_border.main_axis_sum(constants.dir);
    const min_floor = f32Max(0.0, main_inset - consts.scrollbar_main);
    return f32Max(min_floor, f32Clamp(outer_main, consts.min_main, consts.max_main));
}

/// Align a single flex item along the cross axis when neither cross margin is `auto`.
/// Ported 1:1 from `vendor/taffy/src/compute/flexbox.rs::align_flex_items_along_cross_axis`.
// Align all flex items along the cross-axis.
//
// # [9.6. Cross-Axis Alignment](https://www.w3.org/TR/css-flexbox-1/#cross-alignment)
//
// - [**Align all flex items along the cross-axis**](https://www.w3.org/TR/css-flexbox-1/#algo-cross-align) per `align-self`,
//   if neither of the item's cross-axis margins are `auto`.
fn alignFlexItemAlongCrossAxis(
    item: *FlexItem,
    line: FlexLine,
    free_space: f32,
    consts: FlexAlgoConstants
): f32 {
    const cross_flex_reversed = consts.is_wrap_reverse != consts.is_cross_rtl;
    // If align-self uses a "safe" overflow-position keyword and the item would overflow its
    // line cross size, fall back to logical Start to avoid data loss. See CSS Box Alignment 3
    // §4.3 <https://www.w3.org/TR/css-align-3/#overflow-values>. Otherwise, drop the safety
    // field so the match below operates on a bare keyword and stays exhaustive.
    switch (item.align_self) {
        .Start => {
            return if (consts.is_cross_rtl) free_space else 0.0;
        }
        // Normal is resolved to Stretch, and SelfStart/SelfEnd are resolved to Start/End
        // against the item's own direction when flex items are generated.
        .End => {
            return if (consts.is_cross_rtl) 0.0 else free_space;
        }
        .FlexStart, .Stretch => {
            return if (cross_flex_reversed) free_space else 0.0;
        }
        .FlexEnd => {
            return if (cross_flex_reversed) 0.0 else free_space;
        }
        .Center => {
            return free_space * 0.5;
        }
        .Baseline => {
            if (consts.is_row) {
                const item_bl = item.baseline;
                if (consts.is_wrap_reverse) {
                    // In a wrap-reverse container the cross axis is flipped, so the baseline-aligned
                    // group of items is aligned to the cross-start edge, which is the bottom of the line.
                    return line.cross_size - line.max_baseline_to_bottom - item_bl - item.margin_cross_start;
                }
                return (line.max_baseline - item_bl) - item.margin_cross_start;
            }
            // Until we support vertical writing modes, baseline alignment only makes sense if
            // the constants.direction is row, so we treat it as flex-start alignment in columns.
            const bl_col_rev = consts.is_cross_rtl && !consts.is_wrap;
            if (consts.is_wrap_reverse != bl_col_rev) {
                return free_space;
            }
            return 0.0;
        }
        .LastBaseline => {
            if (consts.is_row) {
                const item_bl = item.baseline;
                if (consts.is_wrap_reverse) {
                    // In a wrap-reverse container cross-end is the top of the line.
                    return (line.max_last_baseline - item_bl) - item.margin_cross_start;
                }
                // In normal flow the last-baseline sharing group aligns toward the cross-end (bottom) edge.
                return line.cross_size - line.max_last_baseline_to_bottom - item_bl - item.margin_cross_start;
            }
            const lbl_col_rev = consts.is_cross_rtl && !consts.is_wrap;
            if (consts.is_wrap_reverse != lbl_col_rev) {
                return 0.0;
            }
            return free_space;
        }
    }
}

/// Resolve cross-axis `auto` margins and cross-axis alignment for a single flex item within its line.
/// Ported 1:1 from `vendor/taffy/src/compute/flexbox.rs::resolve_cross_axis_auto_margins` (CSS Flexbox §9.6):
/// - Positive free space: split equally across both auto margins, or assign to the single auto margin.
/// - Negative free space: if cross-start margin is auto, set it to 0 and assign free space to cross-end
///   so overflow happens toward the cross-end edge (respecting wrap-reverse / cross-RTL logical start).
/// - Non-auto margins: delegate to `alignFlexItemAlongCrossAxis`.
// Resolve cross-axis `auto` margins.
//
// # [9.6. Cross-Axis Alignment](https://www.w3.org/TR/css-flexbox-1/#cross-alignment)
//
// - [**Resolve cross-axis `auto` margins**](https://www.w3.org/TR/css-flexbox-1/#algo-cross-margins).
//   If a flex item has auto cross-axis margins:
//
//   - If its outer cross size (treating those auto margins as zero) is less than the cross size of its flex line,
//     distribute the difference in those sizes equally to the auto margins.
//
//   - Otherwise, if the block-start or inline-start margin (whichever is in the cross axis) is auto, set it to zero.
//     Set the opposite margin so that the outer cross size of the item equals the cross size of its flex line.
fn resolveCrossAxisAutoMargins(
    item: *FlexItem,
    line: FlexLine,
    actual_cross: f32,
    consts: FlexAlgoConstants
): f32 {
    const base_start_margin = if (item.margin_cross_start_auto) 0.0 else item.margin_cross_start;
    const base_end_margin = if (item.margin_cross_end_auto) 0.0 else item.margin_cross_end;
    const free_space = line.cross_size - actual_cross - base_start_margin - base_end_margin;

    if (item.margin_cross_start_auto && item.margin_cross_end_auto) {
        if (free_space >= 0.0) {
            const half = free_space * 0.5;
            item.margin_cross_start = half;
            item.margin_cross_end = half;
        } else {
            // CSS Flexbox §9.6: when overflowing, cross-start auto margin becomes 0 and opposite absorbs overflow
            const cross_flex_reversed = consts.is_wrap_reverse != consts.is_cross_rtl;
            if (cross_flex_reversed) {
                item.margin_cross_start = free_space;
                item.margin_cross_end = 0.0;
            } else {
                item.margin_cross_start = 0.0;
                item.margin_cross_end = free_space;
            }
        }
        item.offset_cross = 0.0;
        return item.margin_cross_start;
    }

    if (item.margin_cross_start_auto) {
        if (free_space >= 0.0) {
            item.margin_cross_start = free_space;
        } else {
            // Negative free space with cross-start auto: clamp start to 0 unless cross-reversed
            const cross_flex_reversed = consts.is_wrap_reverse != consts.is_cross_rtl;
            item.margin_cross_start = if (cross_flex_reversed) free_space else 0.0;
        }
        item.offset_cross = 0.0;
        return item.margin_cross_start;
    }

    if (item.margin_cross_end_auto) {
        item.margin_cross_end = free_space;
        item.offset_cross = 0.0;
        return item.margin_cross_start;
    }

    // 14. Align all flex items along the cross-axis.
    const align_off = alignFlexItemAlongCrossAxis(item, line, free_space, consts);
    item.offset_cross = align_off;
    return item.margin_cross_start + align_off;
}

fn deriveCrossFromMainRatio(
    main_val: f32,
    is_row: bool,
    aspect_ratio: f32,
    pb_main: f32,
    pb_cross: f32,
    box_sizing: BoxSizing
): f32 {
    if (box_sizing == .ContentBox) {
        const content_main = f32Max(0.0, main_val - pb_main);
        const content_cross = if (is_row) (content_main / aspect_ratio) else (content_main * aspect_ratio);
        return content_cross + pb_cross;
    }
    return if (is_row) (main_val / aspect_ratio) else (main_val * aspect_ratio);
}

fn deriveMainFromCrossRatio(
    cross_val: f32,
    is_row: bool,
    aspect_ratio: f32,
    pb_main: f32,
    pb_cross: f32,
    box_sizing: BoxSizing
): f32 {
    if (box_sizing == .ContentBox) {
        const content_cross = f32Max(0.0, cross_val - pb_cross);
        const content_main = if (is_row) (content_cross * aspect_ratio) else (content_cross / aspect_ratio);
        return content_main + pb_main;
    }
    return if (is_row) (cross_val * aspect_ratio) else (cross_val / aspect_ratio);
}

fn flexChildFirstBaseline(measured_bl: f32?, height: f32, overflow_y: Overflow): f32 {
    // Scroll containers (overflow != visible) synthesize their baseline at the bottom margin edge.
    if (overflow_y != .Visible) {
        return height;
    }
    return measured_bl orelse height;
}

fn flexChildLastBaseline(first_bl: f32?, last_bl: f32?, height: f32, overflow_y: Overflow): f32 {
    // Scroll containers (overflow != visible) synthesize their baseline at the bottom margin edge.
    if (overflow_y != .Visible) {
        return height;
    }
    if (lb := last_bl) {
        return lb;
    }
    return first_bl orelse height;
}

fn flexOofMainEdge(jc: JustifyContent, main_is_rtl: bool, main_axis_flex_start_reversed: bool): AxisStaticEdge {
    switch (jc) {
        .Start, .Stretch => return if (main_is_rtl) .End else .Start,
        .End => return if (main_is_rtl) .Start else .End,
        .FlexStart, .SpaceBetween => return if (main_axis_flex_start_reversed) .End else .Start,
        .FlexEnd => return if (main_axis_flex_start_reversed) .Start else .End,
        .Center, .SpaceAround, .SpaceEvenly => return .Center,
    }
}

fn flexOofCrossEdge(align_val: AlignItems, cross_is_rtl: bool, cross_axis_flex_start_reversed: bool): AxisStaticEdge {
    switch (align_val) {
        .Start, .Baseline => return if (cross_is_rtl) .End else .Start,
        .End, .LastBaseline => return if (cross_is_rtl) .Start else .End,
        .Stretch, .FlexStart => return if (cross_axis_flex_start_reversed) .End else .Start,
        .FlexEnd => return if (cross_axis_flex_start_reversed) .Start else .End,
        .Center => return .Center,
    }
}

// Collect out-of-flow candidates in document order: direct out-of-flow children (computing their
// static positions per the flexbox alignment rules) interleaved with the candidates bubbled out
// of each in-flow item's subtree. Final sizing and positioning happens in the shared
// out-of-flow positioning pass at the containing block.
fn layoutFlexAbsoluteChildren(
    store: *TaffyStore,
    node_id: NodeId,
    style: Style,
    final_w: f32,
    final_h: f32,
    border: Rect<f32>,
    padding: Rect<f32>,
    scrollbar: Size<f32>,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): Size<f32> {
    const child_count = store.nodes[node_id as usize].children_len;
    if (child_count == 0) {
        return Size<f32>{ width: 0.0, height: 0.0 };
    }

    // Out-of-flow candidates bubbled out of this item's subtree. Anchors are relative to the
    // container's border box (translated when the item's final layout is computed).
    let candidates = ManagedVec<OofCandidate>.init(store.allocator);

    const is_row = style.flex_direction.isRow();
    const is_wrap_reverse = style.flex_wrap.isReverse();
    const is_rtl = style.direction == .Rtl;
    const main_is_rtl = is_row && is_rtl;
    const cross_is_rtl = (!is_row) && is_rtl;
    const main_axis_flex_start_reversed = style.flex_direction.isReverse() != main_is_rtl;
    const cross_axis_flex_start_reversed = is_wrap_reverse != cross_is_rtl;

    const cb_x_start = border.left + padding.left;
    const cb_x_end = f32Max(cb_x_start, final_w - border.right - padding.right - scrollbar.width);
    const cb_y_start = border.top + padding.top;
    const cb_y_end = f32Max(cb_y_start, final_h - border.bottom - padding.bottom - scrollbar.height);

    const main_area = if (is_row)
        Line<f32>{ start: cb_x_start, end: cb_x_end }
    else
        Line<f32>{ start: cb_y_start, end: cb_y_end };
    const cross_area = if (is_row)
        Line<f32>{ start: cb_y_start, end: cb_y_end }
    else
        Line<f32>{ start: cb_x_start, end: cb_x_end };

    // Main-axis static position (justify-content).
    //
    // Stretch is an invalid value for justify_content in the flexbox algorithm, so we
    // treat it as if it wasn't set (and thus we default to FlexStart behaviour).
    // Normal has already been resolved to FlexStart.
    //
    // The `safe` overflow-position keyword is intentionally NOT applied here, even when
    // the abs-positioned item would overflow the main axis: Chrome does not apply safe
    // fallback to `justify-content` on absolutely-positioned flex items (only the
    // cross-axis `align-self` does so). Matching the layout authority over a strict
    // spec read keeps gentest fixtures green; reconsider if Chromium changes behavior.
    //
    // `start`/`end` are writing-mode relative (they flip for RTL but not for
    // reversed flex-directions), whereas `flex-start`/`flex-end` and the
    // distributed keywords' fallbacks are flex-relative.
    const jc: JustifyContent = style.justify_content orelse .FlexStart;
    const main_edge = flexOofMainEdge(jc, main_is_rtl, main_axis_flex_start_reversed);
    const main_sp = AxisStaticPosition{
        // The static-position area in each axis is the container's content box
        area: main_area,
        align_info: AxisStaticAlign{
            keyword: main_edge,
            safety: .Default,
            fallback: main_edge,
        },
    };

    let ci: usize = 0;
    while (ci < child_count) {
        const cid = store.nodes[node_id as usize].children[ci];
        const cstyle = store.getStyle(cid);
        // In-flow item: merge the candidates bubbled out of its subtree
        if (cstyle.display == .None || cstyle.box_generation_mode == .None || !cstyle.position.isOutOfFlow()) {
            ci += 1;
            continue;
        }
        // Lines are contiguous slices of the items in document order (reversal is applied to
        // positions, not storage), so walking the lines yields items sorted by `order`
        // Normal is resolved to Stretch, and SelfStart/SelfEnd are resolved to Start/End
        // against the item's own direction where `align_self` is read above.
        const resolved_align = resolveAlignSelf(cstyle.align_self, style.align_items, .Stretch);
        // Cross-axis static position (align-self).
        //
        // `start`/`end` (and `baseline`, whose static-position fallback is `start`) are
        // writing-mode relative: they flip for RTL but not for `wrap-reverse`.
        // `flex-start`/`flex-end` and the `stretch` fallback are flex-relative.
        const cross_edge = flexOofCrossEdge(resolved_align, cross_is_rtl, cross_axis_flex_start_reversed);
        // Stretch alignment does not apply to absolutely positioned items
        // See "Example 3" at https://www.w3.org/TR/css-flexbox-1/#abspos-items
        // Note: Stretch should be FlexStart not Start when we support both
        const cross_fallback: AxisStaticEdge = if (cross_axis_flex_start_reversed) .End else .Start;
        const cross_sp = AxisStaticPosition{
            area: cross_area,
            align_info: AxisStaticAlign{
                keyword: cross_edge,
                safety: .Default,
                fallback: cross_fallback,
            },
        };

        const sp = if (is_row)
            Point<AxisStaticPosition>{ x: main_sp, y: cross_sp }
        else
            Point<AxisStaticPosition>{ x: cross_sp, y: main_sp };

        candidates.push(OofCandidate{
            node: cid,
            // The order of the node relative to it's siblings
            order: ci as u32,
            position: cstyle.position,
            static_position: sp,
        }) catch {};
        ci += 1;
    }

    if (candidates.items.len == 0) {
        return Size<f32>{ width: 0.0, height: 0.0 };
    }

    const area_w = f32Max(0.0, final_w - border.left - border.right - scrollbar.width);
    const area_h = f32Max(0.0, final_h - border.top - border.bottom - scrollbar.height);
    const oof_area = OofPositioningArea{
        size: Size<f32>{ width: area_w, height: area_h },
        offset: Point<f32>{ x: border.left, y: border.top },
    };

    const oof_overflow = layoutOofChildren(
        store,
        candidates.items,
        oof_area,
        style.direction,
        style.overflow,
        compute_child
    );
    return Size<f32>{
        width: oof_area.offset.x + oof_overflow.width,
        height: oof_area.offset.y + oof_overflow.height,
    };
}

// Computes the layout of a box according to the flexbox algorithm
pub fn computeFlexboxLayout(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    // Re-resolve percentage gaps
    const style = store.getStyle(node_id);
    // Whether the used cross size of the item is the cross size of its flex line: it has a cross size of
    // `stretch`, or of `auto` with `align-self: stretch`, and neither of its cross-axis margins is `auto`.
    // The direction of the current segment being laid out
    const is_row = style.flex_direction.isRow();
    // The layout direction of the current segment being laid out
    const is_rtl = style.direction == .Rtl;
    const is_main_rtl = is_row && is_rtl;
    // Is this segment a column
    const is_cross_rtl = (!is_row) && is_rtl;
    const is_reverse = if (is_main_rtl) (!style.flex_direction.isReverse()) else style.flex_direction.isReverse();
    const is_wrap = style.flex_wrap.isMultiLine();
    const is_wrap_reverse = style.flex_wrap.isReverse();
    const is_balance = style.flex_wrap.isBalance();
    // If the flex container is single-line, then clamp the line’s cross-size to be within the container’s computed min and max cross sizes.
    // Note that if CSS 2.1’s definition of min/max-width/height applied more generally, this behavior would fall out automatically.
    const min_line_count: usize = if (is_wrap && style.flex_line_count > 1) (style.flex_line_count as usize) else 1;

    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    // The margin of this item
    // Whether each margin is an auto margin or not
    const margin = resolveRectLpa(style.margin, input.parent_width);
    // The padding of this item
    // The border of this section
    // The space between the content box and the border box.
    // This consists of padding + border + scrollbar_gutter.
    // The border and scrollbar gutters surrounding the padding box.
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    // The resolved padding used for scrollable overflow contributions.
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);
    // The size reserved for scrollbar gutters in each axis
    const scrollbar = resolveScrollbarGutter(style);
    const inset_w = pb_w + scrollbar.width;
    const inset_h = pb_h + scrollbar.height;
    const inset_main = if (is_row) inset_w else inset_h;
    const inset_cross = if (is_row) inset_h else inset_w;

    let exp_s = Size<f32?>{ width: null, height: null };
    // The minimum allowable size of this item
    let min_s = Size<f32?>{ width: null, height: null };
    let max_s = Size<f32?>{ width: null, height: null };
    let aspect_ratio: f32? = null;
    // For some reason this particular usage of max_width is an exception to the rule that max_width's transfer
    // using the aspect_ratio (if set). Both Chrome and Firefox agree on this. And reading the spec, it seems like
    // a reasonable interpretation. Although it seems to me that the spec *should* apply aspect_ratio here.
    // Percentage padding and border resolve against the container's inline size
    // (its width) on all four sides, not against its height for the top/bottom sides
    if (input.sizing_mode == .InherentSize) {
        // Available space for child sizing (excluding the child's margins)
        // Min/max sizes transferred through the aspect ratio are taken into account here
        // https://github.com/w3c/csswg-drafts/issues/10997
        aspect_ratio = style.aspect_ratio;
        // The raw size style of this item. Used to detect and resolve sizing
        // keywords (`min-content`, `max-content`, `fit-content`, `fit-content(...)`, and `stretch`)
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

    let avail_inner_w: f32? = inner_w;
    if (avail_inner_w == null) {
        if (aw := input.avail_width.intoOption()) {
            const cw = f32Max(inset_w, f32Clamp(aw, min_s.width, max_s.width));
            avail_inner_w = f32Max(0.0, cw - inset_w);
        }
    }
    let avail_inner_h: f32? = inner_h;
    if (avail_inner_h == null) {
        if (ah := input.avail_height.intoOption()) {
            const ch = f32Max(inset_h, f32Clamp(ah, min_s.height, max_s.height));
            avail_inner_h = f32Max(0.0, ch - inset_h);
        }
    }

    const inner_main: f32? = if (is_row) inner_w else inner_h;
    const inner_cross: f32? = if (is_row) inner_h else inner_w;
    const avail_main: f32? = if (is_row) avail_inner_w else avail_inner_h;
    const avail_main_space = if (is_row) input.avail_width else input.avail_height;
    const avail_cross_space = if (is_row) input.avail_height else input.avail_width;
    const known_main_outer: f32? = if (is_row) known_w else known_h;
    const known_cross_outer: f32? = if (is_row) known_h else known_w;

    const gap_w = style.gap.width.resolveOrZero(inner_w);
    const gap_h = style.gap.height.resolveOrZero(inner_h);
    // Only compute baselines for flex rows because we only support baseline alignment in the cross axis
    // where that axis is also the inline axis
    // TODO: this may need revisiting if/when we support vertical writing modes
    const main_gap = if (is_row) gap_w else gap_h;
    const cross_gap = if (is_row) gap_h else gap_w;

    const consts = FlexAlgoConstants{
        is_row: is_row,
        is_rtl: is_rtl,
        is_main_rtl: is_main_rtl,
        is_cross_rtl: is_cross_rtl,
        is_reverse: is_reverse,
        is_wrap: is_wrap,
        is_wrap_reverse: is_wrap_reverse,
        is_balance: is_balance,
        // The requested minimum number of lines (`flex-line-count`). `Some` for every
        // multi-line container, `None` for `nowrap`.
        min_line_count: min_line_count,
        // The border-box size of the node being laid out (if known)
        // Normalize the definiteness flags: they only apply to dimensions which were passed in as known
        // by the parent. Dimensions resolved from the node's own style are always definite.
        // Percentage sizes of items resolve against the container's inner size, but only if that size
        // is definite. A known main size which is derived from the container's own content is treated
        // as indefinite here.
        known_main_size_is_definite: known_main_outer != null || avail_main_space.isDefinite(),
        has_definite_main_size: known_main_outer != null,
        // 9.4. Cross Size Determination
        // 7. Determine the hypothetical cross size of each item.
        // The cross size of a stretched item is definite if the container has a definite
        // cross size (https://www.w3.org/TR/css-flexbox-1/#definite-sizes)
        // D. Otherwise, if the used flex basis is content or depends on its
        //    available space, the available main size is infinite, and the flex item’s
        //    inline axis is parallel to the main axis, lay the item out using the rules
        //    for a box in an orthogonal flow [CSS3-WRITING-MODES]. The flex base size
        //    is the item’s max-content main size.
        has_definite_cross_size: known_cross_outer != null,
        cross_axis_available_space_is_definite: known_cross_outer != null || avail_cross_space.isDefinite(),
        inset_w: inset_w,
        inset_h: inset_h,
        inset_main: inset_main,
        inset_cross: inset_cross,
        scrollbar_main: if (is_row) scrollbar.width else scrollbar.height,
        scrollbar_cross: if (is_row) scrollbar.height else scrollbar.width,
        main_gap: main_gap,
        cross_gap: cross_gap,
        min_main: if (is_row) min_s.width else min_s.height,
        max_main: if (is_row) max_s.width else max_s.height,
        min_cross: if (is_row) min_s.height else min_s.width,
        max_cross: if (is_row) max_s.height else max_s.width,
        node_outer_main: known_main_outer,
        node_inner_main: inner_main,
        node_inner_cross: inner_cross,
        inner_w: inner_w,
        inner_h: inner_h,
        avail_inner_w: avail_inner_w,
        avail_inner_h: avail_inner_h,
    };

    // A container with no children has no flex items or lines, so its size follows directly
    // from its own style and the available space.
    // Allocate once, for the child count, when the first item is generated (some children may not generate one)
    // Calculate the base lines of the children.
    const child_count = store.nodes[node_id as usize].children_len;
    if (child_count == 0) {
        // Define some general constants we will need for the remainder of the algorithm.
        return computeEmptyContainerLayout(
            store,
            node_id,
            style,
            input,
            known_w,
            known_h,
            min_s,
            max_s,
            aspect_ratio,
            padding,
            border,
            margin,
            scrollbar,
            pb_w,
            pb_h,
            inset_w,
            inset_h,
            compute_child
        );
    }

    // 1. Collect in-flow flex items and compute flex base, automatic min size & hypothetical main sizes
    // Determine the flex base size and hypothetical main size of each item.
    //
    // # [9.2. Line Length Determination](https://www.w3.org/TR/css-flexbox-1/#line-sizing)
    //
    // - [**Determine the flex base size and hypothetical main size of each item:**](https://www.w3.org/TR/css-flexbox-1/#algo-main-item)
    //
    //     - A. If the item has a definite used flex basis, that’s the flex base size.
    //
    //     - B. If the flex item has ...
    //
    //         - an intrinsic aspect ratio,
    //         - a used flex basis of content, and
    //         - a definite cross size,
    //
    //       then the flex base size is calculated from its inner cross size and the flex item’s intrinsic aspect ratio.
    //
    //     - C. If the used flex basis is content or depends on its available space, and the flex container is being sized under a min-content
    //       or max-content constraint (e.g. when performing automatic table layout \[CSS21\]), size the item under that constraint.
    //       The flex base size is the item’s resulting main size.
    //
    //     - E. Otherwise, size the item into the available space using its used flex basis in place of its main size, treating a value of content as max-content.
    //       If a cross size is needed to determine the main size (e.g. when the flex item’s main size is in its block axis) and the flex item’s cross size is auto and not definite,
    //       in this calculation use fit-content as the flex item’s cross size. The flex base size is the item’s resulting main size.
    //
    //   When determining the flex base size, the item’s min and max main sizes are ignored (no clamping occurs).
    //   Furthermore, the sizing calculations that floor the content box size at zero when applying box-sizing are also ignored.
    //   (For example, an item with a specified size of zero, positive padding, and box-sizing: border-box will have an outer flex base size of zero—and hence a negative inner flex base size.)
    // Also performs 9.2 Line Length Determination (generate_anonymous_flex_items + determine_available_space).
    // 9. Flex Layout Algorithm
    // 9.2. Line Length Determination
    // Calculates the layout for a flex-item
    let items_vec = ManagedVec<FlexItem>.init(store.allocator);
    items_vec.reserve(child_count) catch return LayoutOutput.fromSize(inset_w, inset_h);
    items_vec.len = child_count;
    items_vec.items = items_vec.buf[0..child_count];
    let items = items_vec.items;
    let item_count: usize = 0;

    let ci: usize = 0;
    while (ci < child_count) {
        const cid = store.nodes[node_id as usize].children[ci];
        const cstyle = store.getStyle(cid);
        if (cstyle.display == .None || cstyle.box_generation_mode == .None) {
            if (input.run_mode == .PerformLayout) {
                markHiddenSubtree(store, cid);
            }
            ci += 1;
            continue;
        }
        if (cstyle.position.isOutOfFlow()) {
            ci += 1;
            continue;
        }

        const cpad = resolveRectLp(cstyle.padding, inner_w);
        const cborder = resolveRectLp(cstyle.border, inner_w);
        const cmargin = resolveRectLpa(cstyle.margin, inner_w);
        const cpb_w = rectHorizontalSum(cpad) + rectHorizontalSum(cborder);
        const cpb_h = rectVerticalSum(cpad) + rectVerticalSum(cborder);

        const cexp = resolveNodeExplicitSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        // The item's min_size style
        // The content-box size of the node being laid out (if known)
        const cmin = resolveNodeMinSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmax = resolveNodeMaxSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);

        let item = FlexItem{};
        item.node = cid;
        item.position = cstyle.position;
        const rel_inset = resolveRelativeInset(cstyle, inner_w, inner_h, is_rtl);
        item.relative_inset_x = rel_inset.x;
        item.relative_inset_y = rel_inset.y;
        item.box_sizing = cstyle.box_sizing;
        item.overflow_x = cstyle.overflow.x;
        item.overflow_y = cstyle.overflow.y;
        item.overflow_main = if (is_row) cstyle.overflow.x else cstyle.overflow.y;
        item.overflow_cross = if (is_row) cstyle.overflow.y else cstyle.overflow.x;
        item.contain = cstyle.contain;
        item.is_replaced = cstyle.isReplaced();
        item.is_compressible_replaced = cstyle.isCompressibleReplaced();
        // The width of the scrollbars (if it has any)
        // TODO if/when vertical writing modes are supported
        // If the item has an aspect ratio and a definite cross size then the flex base size
        // is calculated by transferring that cross size through the aspect ratio (case B
        // above), and is therefore definite.
        item.size_cross_is_auto = if (is_row) cstyle.size.height.isAuto() else cstyle.size.width.isAuto();
        item.aspect_ratio = cstyle.aspect_ratio;
        item.flex_grow = f32Max(0.0, cstyle.flex_grow);
        item.flex_shrink = f32Max(0.0, cstyle.flex_shrink);
        // The align_items property of this node
        // Resolve the `normal` alignment keyword, which behaves as `stretch` for flex items.
        // <https://www.w3.org/TR/css-align-3/#align-flex>
        // `normal` behaves as `stretch` for flex items. This is resolved once here so that
        // items with an `align_self` of `None`, which defer to this value, are also resolved.
        item.align_self = resolveAlignSelf(cstyle.align_self, style.align_items, .Stretch);

        if (is_row) {
            item.margin_main_start = cmargin.left;
            item.margin_main_end = cmargin.right;
            item.margin_cross_start = cmargin.top;
            item.margin_cross_end = cmargin.bottom;
            item.margin_main_start_auto = cstyle.margin.left.isAuto();
            item.margin_main_end_auto = cstyle.margin.right.isAuto();
            item.margin_cross_start_auto = cstyle.margin.top.isAuto();
            item.margin_cross_end_auto = cstyle.margin.bottom.isAuto();
            item.pb_main = cpb_w;
            item.pb_cross = cpb_h;
            item.min_main = cmin.width;
            item.max_main = cmax.width;
            item.min_cross = cmin.height;
            item.max_cross = cmax.height;
            item.explicit_main = cexp.width;
            item.explicit_cross = cexp.height;
        } else {
            item.margin_main_start = cmargin.top;
            item.margin_main_end = cmargin.bottom;
            item.margin_cross_start = cmargin.left;
            item.margin_cross_end = cmargin.right;
            item.margin_main_start_auto = cstyle.margin.top.isAuto();
            item.margin_main_end_auto = cstyle.margin.bottom.isAuto();
            item.margin_cross_start_auto = cstyle.margin.left.isAuto();
            item.margin_cross_end_auto = cstyle.margin.right.isAuto();
            item.pb_main = cpb_h;
            item.pb_cross = cpb_w;
            item.min_main = cmin.height;
            item.max_main = cmax.height;
            item.min_cross = cmin.width;
            item.max_cross = cmax.width;
            item.explicit_main = cexp.height;
            item.explicit_cross = cexp.width;
        }

        // Compute transferred min/max sizes through aspect_ratio (CSS Flexbox §9.2 & CSSWG #10997)
        let transferred_min_main: f32? = item.min_main;
        let transferred_max_main: f32? = item.max_main;
        if (ar := item.aspect_ratio) {
            if (ar > 0.0) {
                if (mc := item.min_cross) {
                    const t_min = deriveMainFromCrossRatio(mc, is_row, ar, item.pb_main, item.pb_cross, item.box_sizing);
                    if (cur_min := transferred_min_main) {
                        transferred_min_main = f32Max(cur_min, t_min);
                    } else {
                        transferred_min_main = t_min;
                    }
                }
                if (xc := item.max_cross) {
                    const t_max = deriveMainFromCrossRatio(xc, is_row, ar, item.pb_main, item.pb_cross, item.box_sizing);
                    if (cur_max := transferred_max_main) {
                        transferred_max_main = f32Min(cur_max, t_max);
                    } else {
                        transferred_max_main = t_max;
                    }
                }
                // Also transfer main-axis min/max onto cross-axis when cross is auto
                if (item.explicit_cross == null) {
                    if (mm := item.min_main) {
                        const tc_min = deriveCrossFromMainRatio(mm, is_row, ar, item.pb_main, item.pb_cross, item.box_sizing);
                        if (cur_cmin := item.min_cross) {
                            item.min_cross = f32Max(cur_cmin, tc_min);
                        } else {
                            item.min_cross = tc_min;
                        }
                    }
                    if (xm := item.max_main) {
                        const tc_max = deriveCrossFromMainRatio(xm, is_row, ar, item.pb_main, item.pb_cross, item.box_sizing);
                        if (cur_cmax := item.max_cross) {
                            item.max_cross = f32Min(cur_cmax, tc_max);
                        } else {
                            item.max_cross = tc_max;
                        }
                    }
                }
            }
        }

        // Determine flex base size: flex_basis -> main-axis size -> aspect_ratio from definite cross -> intrinsic measurement
        // The border of this item
        // The default size of this item
        // The default size of this item, minus padding and border
        // The size that the item's size styles exclude: padding + border for `box-sizing: content-box`, otherwise zero
        // A flex basis of `content` indicates an automatic size based on the item's
        // content: the item is measured (ignoring its main size property) under the
        // default constraint below
        // A main size that is a sizing keyword either resolves to an exact size or
        // determines the available space constraint the item is measured under
        // Floor flex-basis by the padding_border_sum (floors inner_flex_basis at zero)
        // This seems to be in violation of the spec which explicitly states that the content box should not be floored at zero
        // (like it usually is) when calculating the flex-basis. But including this matches both Chrome and Firefox's behaviour.
        //
        // TODO: resolve spec violation
        // Spec: https://www.w3.org/TR/css-flexbox-1/#intrinsic-item-contributions
        // Spec: https://www.w3.org/TR/css-flexbox-1/#change-2016-max-contribution
        // The hypothetical main size is the item’s flex base size clamped according to its
        // used min and max main sizes (and flooring the content box size at zero).
        let base_opt = resolveDimBorderBox(cstyle.flex_basis, inner_main, item.pb_main, cstyle.box_sizing);
        if (base_opt == null) {
            base_opt = item.explicit_main;
        }
        if (base_opt == null) {
            if (ar := item.aspect_ratio) {
                if (ar > 0.0) {
                    let definite_cross = item.explicit_cross;
                    // Single-line stretch with definite container cross size gives definite cross for aspect-ratio
                    // If the flex container is single-line and has a definite cross size,
                    // the cross size of the flex line is the flex container’s inner cross size.
                    if (definite_cross == null && !is_wrap && item.align_self == .Stretch
                        && !item.margin_cross_start_auto && !item.margin_cross_end_auto)
                    {
                        if (ic := inner_cross) {
                            definite_cross = f32Max(item.pb_cross, ic - item.margin_cross_start - item.margin_cross_end);
                        }
                    }
                    if (ec := definite_cross) {
                        const clamped_ec = f32Max(item.pb_cross, f32Clamp(ec, item.min_cross, item.max_cross));
                        base_opt = deriveMainFromCrossRatio(clamped_ec, is_row, ar, item.pb_main, item.pb_cross, item.box_sizing);
                    }
                }
            }
        }

        let cross_avail_space = AvailableSpace.maxContent();
        if (is_row) {
            if (ah := avail_inner_h) {
                // The available space passed to the child excludes the child's margins
                cross_avail_space = AvailableSpace.definite(f32Max(0.0, ah - item.margin_cross_start - item.margin_cross_end));
            }
        } else {
            if (aw := avail_inner_w) {
                cross_avail_space = AvailableSpace.definite(f32Max(0.0, aw - item.margin_cross_start - item.margin_cross_end));
            }
        }

        if (bv := base_opt) {
            item.flex_base_size = f32Max(item.pb_main, bv);
            // A flex basis that is a sizing keyword (min-content, max-content, fit-content,
            // fit-content(...), stretch) is used in place of the main size property: `stretch`
            // resolves to an exact (definite) size while the other keywords determine the
            // available space constraint the item is measured under. A keyword that cannot be
            // resolved in the current context behaves as `content`.
            // C. If the used flex basis is content or depends on its available space,
            //    and the flex container is being sized under a min-content or max-content
            //    constraint (e.g. when performing automatic table layout [CSS21]),
            //    size the item under that constraint. The flex base size is the item’s
            //    resulting main size.
            item.flex_basis_is_definite = true;
        } else {
            const main_avail_for_base = if (is_row)
                (if (input.avail_width.isMinContent()) AvailableSpace.minContent() else AvailableSpace.maxContent())
            else
                (if (input.avail_height.isMinContent()) AvailableSpace.minContent() else AvailableSpace.maxContent());
            // Compute a preliminary size for an item
            const minput = LayoutInput{
                // Short-circuit layout if the container's size is fully determined by the container's size and the run mode
                // is ComputeSize (and thus the container's size is all that we're interested in)
                // Short-circuit layout if the container's size is fully determined by the container's size and the run mode
                // is ComputeSize (and thus the container's size is all that we're interested in)
                run_mode: .ComputeSize,
                sizing_mode: .ContentSize,
                known_width: if (is_row) null else item.explicit_cross,
                known_height: if (is_row) item.explicit_cross else null,
                parent_width: inner_w,
                parent_height: inner_h,
                avail_width: if (is_row) main_avail_for_base else cross_avail_space,
                // Calculate child baselines. This function is internally smart and only computes child baselines
                // if they are necessary.
                avail_height: if (is_row) cross_avail_space else main_avail_for_base,
            };
            const mout = compute_child(store, cid, minput);
            item.flex_base_size = f32Max(item.pb_main, if (is_row) mout.size.width else mout.size.height);
        }
        item.inner_flex_base_size = f32Max(0.0, item.flex_base_size - item.pb_main);

        // CSS Flexbox §4.5: Automatic Minimum Size of Flex Items (when min-size is auto & overflow == Visible)
        // 4.5. Automatic Minimum Size of Flex Items
        // https://www.w3.org/TR/css-flexbox-1/#min-size-auto
        if (explicit_min := item.min_main) {
            item.resolved_min_main = f32Max(item.pb_main, explicit_min);
        } else if (item.overflow_main != .Visible || item.is_compressible_replaced) {
            // Scroll containers (overflow != visible) and compressible replaced elements have automatic min size of 0
            item.resolved_min_main = item.pb_main;
        } else {
            // Measure min-content size along main axis and clamp by specified size and transferred max size
            let min_content_main: f32 = item.pb_main;
            const has_children = store.nodes[cid as usize].children_len > 0;
            const has_measure = store.active_measure_fn != null && store.getNodeContext(cid) != null;
            if (has_children || has_measure) {
                const mc_input = LayoutInput{
                    run_mode: .ComputeSize,
                    sizing_mode: .ContentSize,
                    known_width: if (is_row) null else item.explicit_cross,
                    known_height: if (is_row) item.explicit_cross else null,
                    parent_width: if (is_row) null else inner_w,
                    parent_height: if (is_row) inner_h else null,
                    avail_width: if (is_row) AvailableSpace.minContent() else cross_avail_space,
                    // This is covered by the implementation of E below, which passes the available_space constraint
                    // through to the child size computation. It may need a separate implementation if/when D is implemented.
                    // Map AvailableSpace::Definite to AvailableSpace::MaxContent
                    avail_height: if (is_row) cross_avail_space else AvailableSpace.minContent(),
                };
                const mc_out = compute_child(store, cid, mc_input);
                // Note that it is important that the `parent_size` parameter in the main axis is not set for this
                // function call as it used for resolving percentages, and percentage size in an axis should not contribute
                // to a min-content contribution in that same axis. However the `parent_size` and `available_space` *should*
                // be set to their usual values in the cross axis so that wrapping content can wrap correctly.
                //
                // See https://drafts.csswg.org/css-sizing-3/#min-percentage-contribution
                min_content_main = if (is_row) mc_out.size.width else mc_out.size.height;
            }
            let auto_min = min_content_main;
            if (em := item.explicit_main) {
                auto_min = f32Min(auto_min, em);
            }
            if (tmax := transferred_max_main) {
                auto_min = f32Min(auto_min, tmax);
            }
            // Sizes transferred through the aspect ratio clamp the hypothetical cross size
            // https://github.com/w3c/csswg-drafts/issues/10997
            if (ar := item.aspect_ratio) {
                if (ar > 0.0 && item.explicit_main == null) {
                    // Clamp the definite cross size by the cross min/max sizes so that sizes
                    // transferred through an intrinsic aspect ratio (e.g. for replaced elements)
                    // are based on the used cross size.
                    if (ec := item.explicit_cross) {
                        const clamped_ec = f32Max(item.pb_cross, f32Clamp(ec, item.min_cross, item.max_cross));
                        const transferred_spec = deriveMainFromCrossRatio(clamped_ec, is_row, ar, item.pb_main, item.pb_cross, item.box_sizing);
                        auto_min = f32Min(auto_min, transferred_spec);
                    }
                }
            }
            item.resolved_min_main = f32Max(item.pb_main, auto_min);
        }

        // Hypothetical main size uses resolved_min_main combined with transferred min/max (CSSWG #10997)
        let hyp_min = item.resolved_min_main;
        if (tmin := transferred_min_main) {
            hyp_min = f32Max(hyp_min, tmin);
        }
        // 3. Determine the flex base size and hypothetical main size of each item.
        // Sizes transferred through the aspect ratio clamp the hypothetical main size,
        // but do not participate in resolving flexible lengths or clamping the final size.
        // https://github.com/w3c/csswg-drafts/issues/10997
        item.hypothetical_main_size = f32Max(item.pb_main, f32Clamp(item.flex_base_size, hyp_min, transferred_max_main));
        item.target_main_size = item.hypothetical_main_size;
        items[item_count] = item;
        item_count += 1;
        ci += 1;
    }

    if (item_count == 0) {
        // Compute constants that can be reused during the flexbox algorithm.
        return computeEmptyContainerLayout(
            store,
            node_id,
            style,
            input,
            known_w,
            known_h,
            min_s,
            max_s,
            aspect_ratio,
            padding,
            border,
            margin,
            scrollbar,
            pb_w,
            pb_h,
            inset_w,
            inset_h,
            compute_child
        );
    }

    // 2. Collect flex items into flex lines (balanced DP for FlexWrap.Balance, greedy otherwise)
    // Collect flex items into flex lines.
    //
    // # [9.3. Main Size Determination](https://www.w3.org/TR/css-flexbox-1/#main-sizing)
    //
    // - [**Collect flex items into flex lines**](https://www.w3.org/TR/css-flexbox-1/#algo-line-break):
    //
    //     - If the flex container is single-line, collect all the flex items into a single flex line.
    //
    //     - Otherwise, starting from the first uncollected item, collect consecutive items one by one until the first time that the next collected item would not fit into the flex container’s inner main size
    //       (or until a forced break is encountered, see [§10 Fragmenting Flex Layout](https://www.w3.org/TR/css-flexbox-1/#pagination)).
    //       If the very first uncollected item wouldn't fit, collect just it into the line.
    //
    //       For this step, the size of a flex item is its outer hypothetical main size. (**Note: This can be negative**.)
    //
    //       Repeat until all flex items have been collected into flex lines.
    //
    //       **Note that the "collect as many" line will collect zero-sized flex items onto the end of the previous line even if the last non-zero item exactly "filled up" the line**.
    // Calculate the cross size of each flex line.
    //
    // # [9.4. Cross Size Determination](https://www.w3.org/TR/css-flexbox-1/#cross-sizing)
    //
    // - [**Calculate the cross size of each flex line**](https://www.w3.org/TR/css-flexbox-1/#algo-cross-line).
    // Keep out-of-flow candidates from the item's subtree, translating anchors from
    // item-relative to container-relative coordinates
    // Calculates the layout line
    // Do a final layout pass and collect the resulting layouts.
    let lines_vec = ManagedVec<FlexLine>.init(store.allocator);
    lines_vec.reserve(item_count) catch return LayoutOutput.fromSize(inset_w, inset_h);
    lines_vec.len = item_count;
    lines_vec.items = lines_vec.buf[0..item_count];
    let lines = lines_vec.items;
    let line_count: usize = 0;

    if (consts.is_balance) {
        // 4. Determine the main size of the flex container
        // This has already been done as part of compute_constants. The inner size is exposed as constants.node_inner_size.
        // 9.3. Main Size Determination
        // 5. Collect flex items into flex lines.
        line_count = collectBalancedFlexLines(
            store.allocator,
            consts,
            avail_main_space,
            items[0..item_count],
            lines[0..item_count]
        );
    } else {
        const greedy_avail: f32? = if (is_wrap && avail_main_space.isMinContent()) 0.0 else avail_main;
        line_count = collectGreedyFlexLines(
            is_wrap,
            greedy_avail,
            main_gap,
            items[0..item_count],
            lines[0..item_count]
        );
    }

    // 2b. Determine container main size via CSS Flexbox §9.9.1 intrinsic sizing when main size is indefinite
    // 9.1. Initial Setup
    // Generate anonymous flex items.
    //
    // # [9.1. Initial Setup](https://www.w3.org/TR/css-flexbox-1/#box-manip)
    //
    // - [**Generate anonymous flex items**](https://www.w3.org/TR/css-flexbox-1/#algo-anon-box) as described in [§4 Flex Items](https://www.w3.org/TR/css-flexbox-1/#flex-items).
    let determined_outer_main: f32? = null;
    // Balanced line breaking for `flex-wrap: balance`.
    //
    // Implements the balancing algorithm from the CSS Flexbox Level 2 draft
    // (<https://drafts.csswg.org/css-flexbox-2/#balancing>). Items are divided into exactly
    // `line_count` contiguous sequences (lines), where `line_count` is the number of lines that
    // greedy line breaking would produce (with item sizes floored at zero), raised to the minimum
    // flex line count (`flex-line-count`, clamped to the number of items), such that:
    //
    // - every line holds at least one item;
    // - no line's size exceeds the container's inner main size, unless the line holds a single
    //   (overflowing) item;
    // - a zero-sized item is assigned to the end of the preceding line rather than the beginning
    //   of a line, unless no valid division can glue it there: because extending the preceding
    //   line through the item would make it exceed the container's inner main size (which covers
    //   a preceding single overflowing item), or because gluing leaves the remaining lines
    //   without a valid division of the remaining items;
    // - calling the difference between a line's size and the container's inner main size the
    //   line's *error*, the sum of the squared errors of all lines is minimized;
    // - ties are broken by assigning the most items to the first line, then the most items to the
    //   second line, and so on.
    //
    // Because every division has the same line count, total item size, and total gap size,
    // minimizing the sum of squared errors is equivalent to minimizing the sum of squared *line
    // sizes*, which is what is actually computed: it needs no target size, so an indefinite
    // (infinite) container size needs no special handling — no line overflows, and the
    // minimization equalizes the line sizes. All arithmetic uses `f64`: finite `f32` sizes
    // convert exactly, and the squares and sums involved are far from `f64`'s limits, so
    // equally-balanced divisions compare equal and are resolved by the tie-break rather than by
    // rounding noise.
    //
    // The minimization is a dynamic program over (line count, first item of suffix) accelerated
    // with the divide-and-conquer optimization, running in `O(line_count * item_count *
    // log(item_count))` time; the naive `O(line_count * item_count²)` dynamic program is kept as
    // a test oracle.
    if (inner_main == null && (avail_main_space.isMinContent() || avail_main_space.isMaxContent() || consts.is_balance)) {
        // The slice of items to iterate over during computation of this line
        // 1. Generate anonymous flex items as described in §4 Flex Items.
        let items_slice: []FlexItem = items[0..item_count];
        // If container size is undefined, determine the container's main size
        // and then re-resolve gaps based on newly determined size
        // Sets constants.container_size and constants.outer_container_size
        determined_outer_main = determineContainerMainSize(
            store,
            consts,
            avail_main_space,
            // When a multi-line container requests a minimum number of lines (`flex-line-count`),
            // definite cross-axis available space for measuring items is divided between the requested
            // number of lines (after subtracting the cross-axis gaps between them).
            // See <https://github.com/w3c/csswg-drafts/issues/13414>
            avail_cross_space,
            items_slice,
            lines[0..line_count],
            line_count,
            compute_child
        );
    }
    let effective_inner_main_for_flex: f32? = inner_main;
    if (effective_inner_main_for_flex == null) {
        if (dom := determined_outer_main) {
            effective_inner_main_for_flex = f32Max(0.0, dom - inset_main);
        }
    }

    // 3. Resolve flexible lengths (CSS Flexbox §9.7 iterative freezing loop + container min/max backtracking) per line
    // Resolve the flexible lengths of the items within a flex line.
    // Sets the `main` component of each item's `target_size` and `outer_target_size`
    //
    // # [9.7. Resolving Flexible Lengths](https://www.w3.org/TR/css-flexbox-1/#resolve-flexible-lengths)
    const container_min_main: f32? = if (is_row) min_s.width else min_s.height;
    const container_max_main: f32? = if (is_row) max_s.width else max_s.height;
    let max_line_main: f32 = 0.0;
    let li: usize = 0;
    while (li < line_count) {
        const start_i = lines[li].start_idx;
        const end_i = lines[li].end_idx;
        const count_in_line = end_i - start_i;
        const line_gap_n: usize = if (count_in_line > 1) count_in_line - 1 else 0;
        const total_gaps: f32 = main_gap * (line_gap_n as f32);

        let sum_hyp: f32 = total_gaps;
        let k: usize = start_i;
        while (k < end_i) {
            sum_hyp += items[k].hypothetical_main_size + items[k].margin_main_start + items[k].margin_main_end;
            items[k].frozen = false;
            items[k].violation = 0.0;
            items[k].target_main_size = items[k].flex_base_size;
            k += 1;
        }

        // Determine effective container main size (including container min/max backtracking when inner_main is auto)
        let effective_container_main: f32? = effective_inner_main_for_flex;
        if (effective_container_main == null) {
            const raw_outer = sum_hyp + inset_main;
            const clamped_outer = f32Max(inset_main, f32Clamp(raw_outer, container_min_main, container_max_main));
            const clamped_inner = f32Max(0.0, clamped_outer - inset_main);
            const diff = clamped_inner - sum_hyp;
            const abs_diff = if (diff >= 0.0) diff else -diff;
            if (abs_diff > 0.0001) {
                effective_container_main = clamped_inner;
            }
        }

        if (container_main := effective_container_main) {
            const growing = sum_hyp < container_main;
            const shrinking = sum_hyp > container_main;
            const exactly_sized = (!growing) && (!shrinking);

            // Freeze inflexible items initially and compute initial free space
            let initial_used: f32 = total_gaps;
            k = start_i;
            while (k < end_i) {
                initial_used += items[k].margin_main_start + items[k].margin_main_end;
                if (exactly_sized) {
                    items[k].frozen = true;
                    items[k].target_main_size = items[k].hypothetical_main_size;
                    initial_used += items[k].target_main_size;
                } else if (growing) {
                    // 1. Determine the used flex factor. Sum the outer hypothetical main sizes of all
                    //    items on the line. If the sum is less than the flex container’s inner main size,
                    //    use the flex grow factor for the rest of this algorithm; otherwise, use the
                    //    flex shrink factor.
                    // 4. Loop
                    if (items[k].flex_grow <= 0.0 || items[k].flex_base_size > items[k].hypothetical_main_size) {
                        items[k].frozen = true;
                        items[k].target_main_size = items[k].hypothetical_main_size;
                        initial_used += items[k].target_main_size;
                    } else {
                        initial_used += items[k].flex_base_size;
                    }
                } else {
                    if (items[k].flex_shrink <= 0.0 || items[k].flex_base_size < items[k].hypothetical_main_size) {
                        items[k].frozen = true;
                        items[k].target_main_size = items[k].hypothetical_main_size;
                        initial_used += items[k].target_main_size;
                    } else {
                        initial_used += items[k].flex_base_size;
                    }
                }
                k += 1;
            }
            const initial_free_space = container_main - initial_used;

            if (!exactly_sized) {
                let iter: usize = 0;
                while (iter < count_in_line + 2) {
                    let unfrozen_count: usize = 0;
                    let used_main: f32 = total_gaps;
                    let sum_flex_factors: f32 = 0.0;
                    let sum_scaled_shrink: f32 = 0.0;
                    k = start_i;
                    while (k < end_i) {
                        used_main += items[k].margin_main_start + items[k].margin_main_end;
                        if (items[k].frozen) {
                            used_main += items[k].target_main_size;
                        } else {
                            used_main += items[k].flex_base_size;
                            unfrozen_count += 1;
                            if (growing) {
                                sum_flex_factors += items[k].flex_grow;
                            } else {
                                sum_flex_factors += items[k].flex_shrink;
                                // CSS Flexbox §9.7: scaled flex shrink factor uses inner flex base size
                                sum_scaled_shrink += items[k].flex_shrink * items[k].inner_flex_base_size;
                            }
                        }
                        k += 1;
                    }
                    if (unfrozen_count == 0) {
                        break;
                    }

                    // 9.5. Main-Axis Alignment
                    // b. Calculate the remaining free space as for initial free space, above.
                    //    If the sum of the unfrozen flex items’ flex factors is less than one,
                    //    multiply the initial free space by this sum. If the magnitude of this
                    //    value is less than the magnitude of the remaining free space, use this
                    //    as the remaining free space.
                    let remaining_free = container_main - used_main;
                    if (sum_flex_factors < 1.0) {
                        // 12. Distribute any remaining free space.
                        const scaled_init = initial_free_space * sum_flex_factors;
                        if (growing && scaled_init < remaining_free) {
                            remaining_free = scaled_init;
                        } else if (!growing && scaled_init > remaining_free) {
                            remaining_free = scaled_init;
                        }
                    }

                    let total_violation: f32 = 0.0;
                    k = start_i;
                    while (k < end_i) {
                        // a. Check for flexible items. If all the flex items on the line are frozen,
                        //    free space has been distributed; exit this loop.
                        //    The space used by the items and the sums of the unfrozen items' flex factors
                        //    (both needed for step b) are computed in the same pass.
                        if (!items[k].frozen) {
                            let raw_target = items[k].flex_base_size;
                            // c. Distribute free space proportional to the flex factors.
                            //    - If the remaining free space is zero
                            //        Do Nothing
                            //    - If using the flex grow factor
                            //        Find the ratio of the item’s flex grow factor to the sum of the
                            //        flex grow factors of all unfrozen items on the line. Set the item’s
                            //        target main size to its flex base size plus a fraction of the remaining
                            //        free space proportional to the ratio.
                            //    - If using the flex shrink factor
                            //        For every unfrozen item on the line, multiply its flex shrink factor by
                            //        its inner flex base size, and note this as its scaled flex shrink factor.
                            //        Find the ratio of the item’s scaled flex shrink factor to the sum of the
                            //        scaled flex shrink factors of all unfrozen items on the line. Set the item’s
                            //        target main size to its flex base size minus a fraction of the absolute value
                            //        of the remaining free space proportional to the ratio. Note this may result
                            //        in a negative inner main size; it will be corrected in the next step.
                            //    - Otherwise
                            //        Do Nothing
                            if (growing && remaining_free > 0.0 && sum_flex_factors > 0.0) {
                                raw_target = items[k].flex_base_size + remaining_free * (items[k].flex_grow / sum_flex_factors);
                            } else if (!growing && remaining_free < 0.0 && sum_scaled_shrink > 0.0) {
                                const scaled = items[k].flex_shrink * items[k].inner_flex_base_size;
                                raw_target = items[k].flex_base_size + remaining_free * (scaled / sum_scaled_shrink);
                            }
                            const clamped = f32Max(
                                items[k].pb_main,
                                // d. Fix min/max violations. Clamp each non-frozen item’s target main size by its
                                //    used min and max main sizes and floor its content-box size at zero. If the
                                //    item’s target main size was made smaller by this, it’s a max violation.
                                //    If the item’s target main size was made larger by this, it’s a min violation.
                                f32Clamp(raw_target, items[k].resolved_min_main, items[k].max_main)
                            );
                            items[k].target_main_size = clamped;
                            items[k].violation = clamped - raw_target;
                            total_violation += items[k].violation;
                        }
                        k += 1;
                    }

                    // Freeze according to sign of total_violation (CSS Flexbox §9.7 step 4e)
                    const abs_viol = if (total_violation >= 0.0) total_violation else -total_violation;
                    if (abs_viol < 0.0001) {
                        k = start_i;
                        while (k < end_i) {
                            items[k].frozen = true;
                            k += 1;
                        }
                        break;
                    }
                    let froze_any = false;
                    k = start_i;
                    while (k < end_i) {
                        // e. Freeze over-flexed items. The total violation is the sum of the adjustments
                        //    from the previous step ∑(clamped size - unclamped size). If the total violation is:
                        //    - Zero
                        //        Freeze all items.
                        //    - Positive
                        //        Freeze all the items with min violations.
                        //    - Negative
                        //        Freeze all the items with max violations.
                        if (!items[k].frozen) {
                            if ((total_violation > 0.0 && items[k].violation > 0.0) || (total_violation < 0.0 && items[k].violation < 0.0)) {
                                items[k].frozen = true;
                                froze_any = true;
                            }
                        }
                        k += 1;
                    }
                    if (!froze_any) {
                        break;
                    }
                    iter += 1;
                }
            }
        } else {
            k = start_i;
            while (k < end_i) {
                items[k].target_main_size = items[k].hypothetical_main_size;
                k += 1;
            }
        }

        // Compute final line main size
        // 3. Calculate initial free space. Sum the outer sizes of all items on the line,
        //    and subtract this from the flex container’s inner main size. For frozen items,
        //    use their outer target main size; for other items, use their outer flex base size.
        let line_used: f32 = total_gaps;
        k = start_i;
        while (k < end_i) {
            line_used += items[k].target_main_size + items[k].margin_main_start + items[k].margin_main_end;
            k += 1;
        }
        if (line_used > max_line_main) {
            max_line_main = line_used;
        }
        li += 1;
    }

    // 4. Determine hypothetical cross size, full first-baseline collection, and line cross size
    // Determine the hypothetical cross size of each item.
    //
    // # [9.4. Cross Size Determination](https://www.w3.org/TR/css-flexbox-1/#cross-sizing)
    //
    // - [**Determine the hypothetical cross size of each item**](https://www.w3.org/TR/css-flexbox-1/#algo-cross-item)
    //   by performing layout with the used main size and the available space, treating auto as fit-content.
    const cross_gap_n: usize = if (line_count > 1) line_count - 1 else 0;
    let total_lines_cross: f32 = cross_gap * (cross_gap_n as f32);
    li = 0;
    while (li < line_count) {
        const start_i = lines[li].start_idx;
        const end_i = lines[li].end_idx;
        let line_cross: f32 = 0.0;
        let max_ascent: f32 = 0.0;
        let max_descent: f32 = 0.0;
        let baseline_count: usize = 0;
        let max_last_ascent: f32 = 0.0;
        let max_last_descent: f32 = 0.0;
        let last_baseline_count: usize = 0;

        let k: usize = start_i;
        while (k < end_i) {
            let cross_sz: f32 = 0.0;
            let measured_first_bl_y: f32? = null;
            let measured_last_bl_y: f32? = null;
            let measured_fb_x: f32? = null;
            let measured_lb_x: f32? = null;
            // Returns true if the item participates in first- or last-baseline alignment:
            // it has `align-self: baseline` or `align-self: last baseline` and neither of its
            // cross-axis margins are `auto`. First-baseline and last-baseline form two SEPARATE
            // baseline sharing groups (CSS Box Alignment 3 §9.1 / Flexbox §9.4).
            const no_auto_cross_margins = !items[k].margin_cross_start_auto && !items[k].margin_cross_end_auto;
            const participates_baseline = is_row && items[k].align_self == .Baseline && no_auto_cross_margins;
            const participates_last_baseline = is_row && items[k].align_self == .LastBaseline && no_auto_cross_margins;
            const is_boundary_item = (li == 0 || li == line_count - 1) && (k == start_i || k == end_i - 1);
            const has_children_or_vertical = store.nodes[items[k].node as usize].children_len > 0 || style.writing_mode.isVertical();
            // Only calculate baselines for children participating in baseline alignment or container boundary baselines
            const needs_baseline_probe = participates_baseline
                || participates_last_baseline
                || (is_boundary_item && has_children_or_vertical);
            if (ec := items[k].explicit_cross) {
                cross_sz = f32Max(items[k].pb_cross, f32Clamp(ec, items[k].min_cross, items[k].max_cross));
                if (needs_baseline_probe && (items[k].overflow_y == .Visible || items[k].overflow_x == .Visible)) {
                    const b_w = if (is_row) items[k].target_main_size else cross_sz;
                    const b_h = if (is_row) cross_sz else items[k].target_main_size;
                    const binput = LayoutInput{
                        run_mode: .ComputeSize,
                        known_width: b_w,
                        known_height: null,
                        parent_width: inner_w,
                        parent_height: inner_h,
                        avail_width: AvailableSpace.definite(b_w),
                        avail_height: AvailableSpace.definite(b_h),
                    };
                    const bout = compute_child(store, items[k].node, binput);
                    measured_first_bl_y = bout.first_baseline_y;
                    measured_last_bl_y = bout.last_baseline_y;
                    if (items[k].overflow_x == .Visible) {
                        measured_fb_x = bout.first_baseline_x;
                        measured_lb_x = bout.last_baseline_x orelse bout.first_baseline_x;
                    }
                }
            } else if (ar := items[k].aspect_ratio) {
                if (ar > 0.0) {
                    const derived = deriveCrossFromMainRatio(
                        items[k].target_main_size,
                        is_row,
                        ar,
                        items[k].pb_main,
                        items[k].pb_cross,
                        items[k].box_sizing
                    );
                    cross_sz = f32Max(items[k].pb_cross, f32Clamp(derived, items[k].min_cross, items[k].max_cross));
                    if (needs_baseline_probe && (items[k].overflow_y == .Visible || items[k].overflow_x == .Visible)) {
                        const b_w = if (is_row) items[k].target_main_size else cross_sz;
                        const b_h = if (is_row) cross_sz else items[k].target_main_size;
                        const binput = LayoutInput{
                            run_mode: .ComputeSize,
                            known_width: b_w,
                            known_height: null,
                            parent_width: inner_w,
                            parent_height: inner_h,
                            avail_width: AvailableSpace.definite(b_w),
                            avail_height: AvailableSpace.definite(b_h),
                        };
                        const bout = compute_child(store, items[k].node, binput);
                        measured_first_bl_y = bout.first_baseline_y;
                        measured_last_bl_y = bout.last_baseline_y;
                        if (items[k].overflow_x == .Visible) {
                            measured_fb_x = bout.first_baseline_x;
                            measured_lb_x = bout.last_baseline_x orelse bout.first_baseline_x;
                        }
                    }
                }
            } else {
                // E. Otherwise, size the item into the available space using its used flex basis
                //    in place of its main size, treating a value of content as max-content.
                //    If a cross size is needed to determine the main size (e.g. when the
                //    flex item’s main size is in its block axis) and the flex item’s cross size
                //    is auto and not definite, in this calculation use fit-content as the
                //    flex item’s cross size. The flex base size is the item’s resulting main size.
                let c_aw = AvailableSpace.maxContent();
                if (is_row) {
                    // 2. Determine the available main and cross space for the flex items
                    // The available space passed to the child excludes the child's margins
                    c_aw = AvailableSpace.definite(items[k].target_main_size);
                } else if (aw := avail_inner_w) {
                    c_aw = AvailableSpace.definite(f32Max(0.0, aw - items[k].margin_cross_start - items[k].margin_cross_end));
                }
                // Determine the available main and cross space for the flex items.
                //
                // # [9.2. Line Length Determination](https://www.w3.org/TR/css-flexbox-1/#line-sizing)
                //
                // - [**Determine the available main and cross space for the flex items**](https://www.w3.org/TR/css-flexbox-1/#algo-available).
                //
                // For each dimension, if that dimension of the flex container’s content box is a definite size, use that;
                // if that dimension of the flex container is being sized under a min or max-content constraint, the available space in that dimension is that constraint;
                // otherwise, subtract the flex container’s margin, border, and padding from the space available to the flex container in that dimension and use that value.
                // **This might result in an infinite value**.
                //
                // Note: the flex container's margins have already been subtracted from `outer_available_space` by its parent.
                let c_ah = AvailableSpace.maxContent();
                if (!is_row) {
                    c_ah = AvailableSpace.definite(items[k].target_main_size);
                } else if (ah := avail_inner_h) {
                    // If both min and max in a given axis are set and max <= min then this determines the size in that axis
                    // The size of the container should be floored by the padding and border
                    // Note: min/max/preferred size styles have already been applied to known_dimensions in the `compute` function above
                    // Clamp available space by min- and max- size
                    c_ah = AvailableSpace.definite(f32Max(0.0, ah - items[k].margin_cross_start - items[k].margin_cross_end));
                }
                const cinput = LayoutInput{
                    // If only the container's main size has been requested then we are done, as nothing below changes it. This
                    // avoids measuring the cross size of every item.
                    run_mode: .ComputeSize,
                    known_width: if (is_row) items[k].target_main_size else null,
                    known_height: if (is_row) null else items[k].target_main_size,
                    parent_width: inner_w,
                    parent_height: inner_h,
                    avail_width: c_aw,
                    avail_height: c_ah,
                };
                const cout = compute_child(store, items[k].node, cinput);
                const measured = if (is_row) cout.size.height else cout.size.width;
                cross_sz = f32Max(items[k].pb_cross, f32Clamp(measured, items[k].min_cross, items[k].max_cross));
                measured_first_bl_y = cout.first_baseline_y;
                measured_last_bl_y = cout.last_baseline_y;
                if (items[k].overflow_x == .Visible) {
                    measured_fb_x = cout.first_baseline_x;
                    measured_lb_x = cout.last_baseline_x orelse cout.first_baseline_x;
                }
                if (!is_row && needs_baseline_probe && measured_first_bl_y == null && items[k].overflow_y == .Visible) {
                    const bl_input = LayoutInput{
                        run_mode: .ComputeSize,
                        known_width: cross_sz,
                        known_height: null,
                        parent_width: inner_w,
                        parent_height: inner_h,
                        avail_width: AvailableSpace.definite(cross_sz),
                        avail_height: c_ah,
                    };
                    const bl_out = compute_child(store, items[k].node, bl_input);
                    measured_first_bl_y = bl_out.first_baseline_y;
                    measured_last_bl_y = bl_out.last_baseline_y;
                    if (items[k].overflow_x == .Visible && measured_fb_x == null) {
                        measured_fb_x = bl_out.first_baseline_x;
                        measured_lb_x = bl_out.last_baseline_x orelse bl_out.first_baseline_x;
                    }
                }
            }
            items[k].target_cross_size = cross_sz;
            // The size that this item wants to be
            // The size that this item wants to be, plus any padding and border
            const item_h_for_bl = if (is_row) cross_sz else items[k].target_main_size;
            items[k].has_intrinsic_baseline = (measured_first_bl_y != null && items[k].overflow_y == .Visible);
            items[k].has_intrinsic_last_baseline = ((measured_last_bl_y != null || measured_first_bl_y != null) && items[k].overflow_y == .Visible);
            const item_first_bl = flexChildFirstBaseline(measured_first_bl_y, item_h_for_bl, items[k].overflow_y);
            const item_last_bl = flexChildLastBaseline(measured_first_bl_y, measured_last_bl_y, item_h_for_bl, items[k].overflow_y);
            items[k].baseline = if (participates_last_baseline) item_last_bl else item_first_bl;
            items[k].last_baseline_y = item_last_bl;
            items[k].first_baseline_x = measured_fb_x;
            items[k].last_baseline_x = measured_lb_x;

            const outer_cross = cross_sz + items[k].margin_cross_start + items[k].margin_cross_end;
            if (participates_baseline) {
                baseline_count += 1;
                const ascent = items[k].margin_cross_start + item_first_bl;
                const descent = outer_cross - ascent;
                if (ascent > max_ascent) {
                    max_ascent = ascent;
                }
                if (descent > max_descent) {
                    max_descent = descent;
                }
            } else if (participates_last_baseline) {
                last_baseline_count += 1;
                const last_ascent = items[k].margin_cross_start + item_last_bl;
                const last_descent = outer_cross - last_ascent;
                if (last_ascent > max_last_ascent) {
                    max_last_ascent = last_ascent;
                }
                if (last_descent > max_last_descent) {
                    max_last_descent = last_descent;
                }
            } else if (outer_cross > line_cross) {
                line_cross = outer_cross;
            }
            k += 1;
        }

        lines[li].baseline_item_count = baseline_count;
        if (baseline_count > 0) {
            lines[li].has_baseline = true;
            lines[li].max_baseline = max_ascent;
            lines[li].max_baseline_to_bottom = max_descent;
            const baseline_line_h = max_ascent + max_descent;
            if (baseline_line_h > line_cross) {
                line_cross = baseline_line_h;
            }
        }
        lines[li].last_baseline_item_count = last_baseline_count;
        if (last_baseline_count > 0) {
            lines[li].has_last_baseline = true;
            lines[li].max_last_baseline = max_last_ascent;
            lines[li].max_last_baseline_to_bottom = max_last_descent;
            const last_baseline_line_h = max_last_ascent + max_last_descent;
            if (last_baseline_line_h > line_cross) {
                line_cross = last_baseline_line_h;
            }
        }

        if (!is_wrap && line_count == 1) {
            if (ic := inner_cross) {
                line_cross = ic;
            }
        }
        lines[li].cross_size = line_cross;
        total_lines_cross += line_cross;
        li += 1;
    }

    // 5. Final container border-box size
    // Determine the flex container’s used cross size.
    //
    // # [9.6. Cross-Axis Alignment](https://www.w3.org/TR/css-flexbox-1/#cross-alignment)
    //
    // - [**Determine the flex container’s used cross size**](https://www.w3.org/TR/css-flexbox-1/#algo-cross-container):
    //
    //     - If the cross size property is a definite size, use that, clamped by the used min and max cross sizes of the flex container.
    //
    //     - Otherwise, use the sum of the flex lines' cross sizes, clamped by the used min and max cross sizes of the flex container.
    let final_main = max_line_main + inset_main;
    if (im := inner_main) {
        final_main = im + inset_main;
    } else if (dom := determined_outer_main) {
        final_main = dom;
    }
    let final_cross = total_lines_cross + inset_cross;
    if (ic := inner_cross) {
        final_cross = ic + inset_cross;
    }

    let final_w = if (is_row) final_main else final_cross;
    let final_h = if (is_row) final_cross else final_main;
    final_w = f32Max(inset_w, f32Clamp(final_w, min_s.width, max_s.width));
    final_h = f32Max(inset_h, f32Clamp(final_h, min_s.height, max_s.height));

    const container_inner_w = f32Max(0.0, final_w - inset_w);
    const container_inner_h = f32Max(0.0, final_h - inset_h);
    // The size of the internal container
    const container_inner_main = if (is_row) container_inner_w else container_inner_h;
    // 15. Determine the flex container’s used cross size.
    const container_inner_cross = if (is_row) container_inner_h else container_inner_w;

    // We have the container size.
    // If our caller does not care about performing layout we are done now.
    if (input.run_mode == .ComputeSize) {
        // Propagate all 4 baselines (first/last Y and first/last X) even during ComputeSize
        // so outer flex/grid baseline alignment works accurately (CSS Flexbox §9.4).
        let est_bl: f32? = null;
        let est_last_bl_y: f32? = null;
        let est_fb_x: f32? = null;
        let est_lb_x: f32? = null;
        const container_suppresses_bl_est = style.contain.suppressesBaseline() || style.overflow.y != .Visible;
        const container_suppresses_bl_x_est = style.contain.suppressesBaseline() || style.overflow.x != .Visible;
        const ac_est: AlignContent = style.align_content orelse .Stretch;
        const free_cross_est = container_inner_cross - total_lines_cross;
        const extra_cross_per_line: f32 = if (ac_est == .Stretch && free_cross_est > 0.0 && line_count > 0)
            (free_cross_est / (line_count as f32))
        else
            0.0;
        const cross_flex_rev_est = is_wrap_reverse != is_cross_rtl;

        if (item_count > 0 && line_count > 0 && !container_suppresses_bl_est) {
            if (is_row) {
                const first_line_idx: usize = if (is_wrap_reverse) (line_count - 1) else 0;
                const last_line_idx: usize = if (is_wrap_reverse) 0 else (line_count - 1);
                if (lines[first_line_idx].has_baseline) {
                    est_bl = border.top + padding.top + lines[first_line_idx].max_baseline;
                } else {
                    const fi = lines[first_line_idx].start_idx;
                    if (!items[fi].contain.suppressesBaseline()) {
                        const first_line_cross = lines[first_line_idx].cross_size + extra_cross_per_line;
                        let item_cross = items[fi].target_cross_size;
                        if (items[fi].align_self == .Stretch
                            && items[fi].explicit_cross == null
                            && items[fi].aspect_ratio == null
                            && !items[fi].is_replaced
                            && !items[fi].margin_cross_start_auto
                            && !items[fi].margin_cross_end_auto)
                        {
                            const stretched = f32Max(
                                items[fi].pb_cross,
                                first_line_cross - items[fi].margin_cross_start - items[fi].margin_cross_end
                            );
                            item_cross = f32Max(items[fi].pb_cross, f32Clamp(stretched, items[fi].min_cross, items[fi].max_cross));
                        }
                        const eff_bl = if (items[fi].has_intrinsic_baseline) items[fi].baseline else item_cross;
                        const free_item_cross = first_line_cross - item_cross - items[fi].margin_cross_start - items[fi].margin_cross_end;
                        let align_off: f32 = 0.0;
                        if (items[fi].margin_cross_start_auto && items[fi].margin_cross_end_auto) {
                            align_off = f32Max(0.0, free_item_cross) * 0.5;
                        } else if (items[fi].margin_cross_start_auto) {
                            align_off = f32Max(0.0, free_item_cross);
                        } else if (!items[fi].margin_cross_end_auto) {
                            align_off = switch (items[fi].align_self) {
                                .Center => free_item_cross * 0.5,
                                .FlexEnd, .End => free_item_cross,
                                else => 0.0,
                            };
                        }
                        est_bl = border.top + padding.top + align_off + items[fi].margin_cross_start + eff_bl;
                    }
                }

                // Estimate last_baseline_y from visually bottommost line
                const eff_total_cross_y = if (ac_est == .Stretch && free_cross_est > 0.0)
                    container_inner_cross
                else
                    total_lines_cross;
                const last_line_cross = lines[last_line_idx].cross_size + extra_cross_per_line;
                const last_line_top = border.top + padding.top + f32Max(0.0, eff_total_cross_y - last_line_cross);
                if (lines[last_line_idx].has_last_baseline) {
                    est_last_bl_y = if (is_wrap_reverse)
                        (last_line_top + lines[last_line_idx].max_last_baseline)
                    else
                        (last_line_top + last_line_cross - lines[last_line_idx].max_last_baseline_to_bottom);
                } else {
                    const li_last = if (is_reverse) lines[last_line_idx].start_idx else (lines[last_line_idx].end_idx - 1);
                    if (!items[li_last].contain.suppressesBaseline()) {
                        let item_cross = items[li_last].target_cross_size;
                        if (items[li_last].align_self == .Stretch
                            && items[li_last].explicit_cross == null
                            && items[li_last].aspect_ratio == null
                            && !items[li_last].is_replaced
                            && !items[li_last].margin_cross_start_auto
                            && !items[li_last].margin_cross_end_auto)
                        {
                            const stretched = f32Max(
                                items[li_last].pb_cross,
                                last_line_cross - items[li_last].margin_cross_start - items[li_last].margin_cross_end
                            );
                            item_cross = f32Max(items[li_last].pb_cross, f32Clamp(stretched, items[li_last].min_cross, items[li_last].max_cross));
                        }
                        const eff_lbl = if (items[li_last].has_intrinsic_last_baseline) items[li_last].last_baseline_y else item_cross;
                        const free_item_cross = last_line_cross - item_cross - items[li_last].margin_cross_start - items[li_last].margin_cross_end;
                        let align_off: f32 = 0.0;
                        if (items[li_last].margin_cross_start_auto && items[li_last].margin_cross_end_auto) {
                            align_off = f32Max(0.0, free_item_cross) * 0.5;
                        } else if (items[li_last].margin_cross_start_auto) {
                            align_off = f32Max(0.0, free_item_cross);
                        } else if (!items[li_last].margin_cross_end_auto) {
                            align_off = switch (items[li_last].align_self) {
                                .Center => free_item_cross * 0.5,
                                .FlexEnd, .End => free_item_cross,
                                else => 0.0,
                            };
                        }
                        est_last_bl_y = last_line_top + align_off + items[li_last].margin_cross_start + eff_lbl;
                    }
                }
            } else {
                const first_col_li: usize = if (cross_flex_rev_est) (line_count - 1) else 0;
                const last_col_li: usize = if (cross_flex_rev_est) 0 else (line_count - 1);
                const top_idx = if (is_reverse) (lines[first_col_li].end_idx - 1) else lines[first_col_li].start_idx;
                if (!items[top_idx].contain.suppressesBaseline()) {
                    est_bl = border.top + padding.top + items[top_idx].margin_main_start + items[top_idx].baseline;
                }
                let y_acc: f32 = border.top + padding.top;
                const col_n: usize = lines[last_col_li].end_idx - lines[last_col_li].start_idx;
                let s_i: usize = 0;
                while (s_i < col_n) : (s_i += 1) {
                    const idx_c = if (is_reverse) (lines[last_col_li].end_idx - 1 - s_i) else (lines[last_col_li].start_idx + s_i);
                    const y_top = y_acc + items[idx_c].margin_main_start;
                    if (!items[idx_c].contain.suppressesBaseline()) {
                        est_last_bl_y = y_top + items[idx_c].last_baseline_y;
                    }
                    y_acc += items[idx_c].margin_main_start + items[idx_c].target_main_size + items[idx_c].margin_main_end + main_gap;
                }
            }
        }

        if (item_count > 0 && line_count > 0 && !container_suppresses_bl_x_est) {
            const x_first_is_right_est = style.writing_mode == .VerticalRl;
            if (!is_row) {
                let x_cur: f32 = border.left + padding.left;
                let lx_i: usize = 0;
                while (lx_i < line_count) : (lx_i += 1) {
                    const target_li = if (cross_flex_rev_est) (line_count - 1 - lx_i) else lx_i;
                    const line_w_est = lines[target_li].cross_size + extra_cross_per_line;
                    const is_first_x_li = if (x_first_is_right_est) (lx_i == line_count - 1) else (lx_i == 0);
                    const is_last_x_li = if (x_first_is_right_est) (lx_i == 0) else (lx_i == line_count - 1);
                    const ln_n: usize = lines[target_li].end_idx - lines[target_li].start_idx;
                    let s_i: usize = 0;
                    while (s_i < ln_n) : (s_i += 1) {
                        const idx_c = if (is_reverse) (lines[target_li].end_idx - 1 - s_i) else (lines[target_li].start_idx + s_i);
                        if (!items[idx_c].contain.suppressesBaseline() && items[idx_c].overflow_x == .Visible) {
                            if (fbx := items[idx_c].first_baseline_x) {
                                const free_x = line_w_est - items[idx_c].target_cross_size - items[idx_c].margin_cross_start - items[idx_c].margin_cross_end;
                                let align_x: f32 = 0.0;
                                if (items[idx_c].margin_cross_start_auto && items[idx_c].margin_cross_end_auto) {
                                    align_x = f32Max(0.0, free_x) * 0.5;
                                } else if (items[idx_c].margin_cross_start_auto) {
                                    align_x = f32Max(0.0, free_x);
                                } else if (!items[idx_c].margin_cross_end_auto) {
                                    align_x = switch (items[idx_c].align_self) {
                                        .Center => free_x * 0.5,
                                        .FlexEnd, .End => free_x,
                                        else => 0.0,
                                    };
                                }
                                const item_x = x_cur + align_x + items[idx_c].margin_cross_start;
                                if (is_first_x_li && est_fb_x == null) {
                                    est_fb_x = item_x + fbx;
                                }
                                if (is_last_x_li) {
                                    est_lb_x = item_x + (items[idx_c].last_baseline_x orelse fbx);
                                }
                            }
                        }
                    }
                    x_cur += line_w_est + cross_gap;
                }
            } else {
                const first_y_li: usize = if (is_wrap_reverse) (line_count - 1) else 0;
                const last_y_li: usize = if (is_wrap_reverse) 0 else (line_count - 1);
                let lx_i: usize = 0;
                while (lx_i < line_count) : (lx_i += 1) {
                    if (lx_i != first_y_li && lx_i != last_y_li) {
                        continue;
                    }
                    let x_cur: f32 = border.left + padding.left;
                    const ln_n: usize = lines[lx_i].end_idx - lines[lx_i].start_idx;
                    let s_i: usize = 0;
                    while (s_i < ln_n) : (s_i += 1) {
                        const idx_c = if (is_reverse) (lines[lx_i].end_idx - 1 - s_i) else (lines[lx_i].start_idx + s_i);
                        const item_x = x_cur + items[idx_c].margin_main_start;
                        if (!items[idx_c].contain.suppressesBaseline() && items[idx_c].overflow_x == .Visible) {
                            if (fbx := items[idx_c].first_baseline_x) {
                                const lbx = items[idx_c].last_baseline_x orelse fbx;
                                if (x_first_is_right_est) {
                                    if (lx_i == first_y_li) {
                                        est_fb_x = item_x + fbx;
                                    }
                                    if (lx_i == last_y_li && est_lb_x == null) {
                                        est_lb_x = item_x + lbx;
                                    }
                                } else {
                                    if (lx_i == first_y_li && est_fb_x == null) {
                                        est_fb_x = item_x + fbx;
                                    }
                                    if (lx_i == last_y_li) {
                                        est_lb_x = item_x + lbx;
                                    }
                                }
                            }
                        }
                        x_cur += items[idx_c].margin_main_start + items[idx_c].target_main_size + items[idx_c].margin_main_end + main_gap;
                    }
                }
            }
        }
        return LayoutOutput{
            size: Size<f32>{ width: final_w, height: final_h },
            content_size: Size<f32>{ width: final_w, height: final_h },
            first_baseline_x: est_fb_x,
            first_baseline_y: est_bl,
            last_baseline_x: est_lb_x,
            last_baseline_y: est_last_bl_y,
        };
    }

    // 6. Align flex lines along cross axis (align-content: all modes + WrapReverse + cross RTL)
    // Align all flex lines per `align-content`.
    //
    // # [9.6. Cross-Axis Alignment](https://www.w3.org/TR/css-flexbox-1/#cross-alignment)
    //
    // - [**Align all flex lines**](https://www.w3.org/TR/css-flexbox-1/#algo-line-align) per `align-content`.
    // The align_content property of this node
    // 9. Handle 'align-content: stretch'.
    // `normal` behaves as `stretch` for flex containers. In the main axis `stretch` behaves as
    // `flex-start`, so a `normal` justify-content is resolved straight to `flex-start`.
    // <https://www.w3.org/TR/css-align-3/#distribution-flex>
    // Handle 'align-content: stretch'.
    //
    // # [9.4. Cross Size Determination](https://www.w3.org/TR/css-flexbox-1/#cross-sizing)
    //
    // - [**Handle 'align-content: stretch'**](https://www.w3.org/TR/css-flexbox-1/#algo-line-stretch). If the flex container has a definite cross size, align-content is stretch,
    //   and the sum of the flex lines' cross sizes is less than the flex container’s inner cross size,
    //   increase the cross size of each flex line by equal amounts such that the sum of their cross sizes exactly equals the flex container’s inner cross size.
    const ac: AlignContent = style.align_content orelse .Stretch;
    const free_cross_lines = container_inner_cross - total_lines_cross;
    if (ac == .Stretch && free_cross_lines > 0.0 && line_count > 0) {
        const extra_per_line = free_cross_lines / (line_count as f32);
        li = 0;
        while (li < line_count) {
            lines[li].cross_size += extra_per_line;
            li += 1;
        }
    }

    const cross_flex_reversed = is_wrap_reverse != is_cross_rtl;
    let cross_cursor: f32 = 0.0;
    let extra_line_gap: f32 = 0.0;
    if (ac != .Stretch) {
        if (free_cross_lines > 0.0) {
            switch (ac) {
                .Start, .Stretch, .Baseline => cross_cursor = if (is_cross_rtl) free_cross_lines else 0.0,
                .End, .LastBaseline => cross_cursor = if (is_cross_rtl) 0.0 else free_cross_lines,
                .FlexStart => cross_cursor = if (cross_flex_reversed) free_cross_lines else 0.0,
                .FlexEnd => cross_cursor = if (cross_flex_reversed) 0.0 else free_cross_lines,
                .Center => cross_cursor = free_cross_lines * 0.5,
                .SpaceBetween => {
                    if (line_count > 1) {
                        const sb_n: usize = line_count - 1;
                        extra_line_gap = free_cross_lines / (sb_n as f32);
                    } else {
                        cross_cursor = if (cross_flex_reversed) free_cross_lines else 0.0;
                    }
                }
                .SpaceAround => {
                    if (line_count > 1) {
                        const step = free_cross_lines / (line_count as f32);
                        cross_cursor = step * 0.5;
                        extra_line_gap = step;
                    } else {
                        cross_cursor = free_cross_lines * 0.5;
                    }
                }
                .SpaceEvenly => {
                    if (line_count > 1) {
                        const se_n: usize = line_count + 1;
                        const step = free_cross_lines / (se_n as f32);
                        cross_cursor = step;
                        extra_line_gap = step;
                    } else {
                        cross_cursor = free_cross_lines * 0.5;
                    }
                }
            }
        } else if (free_cross_lines < 0.0) {
            switch (ac) {
                .Start, .Stretch, .Baseline => cross_cursor = if (is_cross_rtl) free_cross_lines else 0.0,
                .End, .LastBaseline => cross_cursor = if (is_cross_rtl) 0.0 else free_cross_lines,
                // The auto margins have absorbed all of the free space, leaving none for `justify-content`
                .FlexStart, .SpaceBetween => cross_cursor = if (cross_flex_reversed) free_cross_lines else 0.0,
                .FlexEnd => cross_cursor = if (cross_flex_reversed) 0.0 else free_cross_lines,
                .Center, .SpaceAround, .SpaceEvenly => cross_cursor = free_cross_lines * 0.5,
            }
        }
    }

    li = 0;
    while (li < line_count) {
        //    3. The used cross-size of the flex line is the largest of the numbers found in the
        //       previous two steps and zero.
        const target_li = if (cross_flex_reversed) (line_count - 1 - li) else li;
        lines[target_li].cross_offset = cross_cursor;
        // The gap of this section
        // 8. Calculate the cross size of each flex line.
        // 10. Collapse visibility:collapse items. If any flex items have visibility: collapse,
        //     note the cross size of the line they’re in as the item’s strut size, and restart
        //     layout from the beginning.
        //
        //     In this second layout round, when collecting items into lines, treat the collapsed
        //     items as having zero main size. For the rest of the algorithm following that step,
        //     ignore the collapsed items entirely (as if they were display:none) except that after
        //     calculating the cross size of the lines, if any line’s cross size is less than the
        //     largest strut size among all the collapsed items in the line, set its cross size to
        //     that strut size.
        //
        //     Skip this step in the second layout round.
        // TODO implement once (if ever) we support visibility:collapse
        cross_cursor += lines[target_li].cross_size + cross_gap + extra_line_gap;
        li += 1;
    }

    // 7. Stretch items & perform final child layout + positioning + baseline + scrollable overflow
    // Determine the used cross size of each flex item.
    //
    // # [9.4. Cross Size Determination](https://www.w3.org/TR/css-flexbox-1/#cross-sizing)
    //
    // - [**Determine the used cross size of each flex item**](https://www.w3.org/TR/css-flexbox-1/#algo-stretch). If a flex item has align-self: stretch, its computed cross size property is auto,
    //   and neither of its cross-axis margins are auto, the used outer cross size is the used cross size of its flex line, clamped according to the item’s used min and max cross sizes.
    //   Otherwise, the used cross size is the item’s hypothetical cross size.
    //
    //   If the flex item has align-self: stretch, redo layout for its contents, treating this used size as its definite cross size so that percentage-sized children can be resolved.
    //
    //   **Note that this step does not affect the main size of the flex item, even if it has an intrinsic aspect ratio**.
    const main_start_pad = if (is_row) (border.left + padding.left) else (border.top + padding.top);
    const cross_start_pad = if (is_row) (border.top + padding.top) else (border.left + padding.left);
    // The justify_content property of this node
    const jc: JustifyContent = style.justify_content orelse .FlexStart;
    let first_baseline_y: f32? = null;
    let last_baseline_y: f32? = null;
    let first_baseline_x: f32? = null;
    let last_baseline_x: f32? = null;
    let found_explicit_baseline = false;
    let found_explicit_last_baseline = false;
    const x_first_is_right = style.writing_mode == .VerticalRl;
    const container_suppresses_bl_y = style.contain.suppressesBaseline() || style.overflow.y != .Visible;
    const container_suppresses_bl_x = style.contain.suppressesBaseline() || style.overflow.x != .Visible;
    let max_overflow_x: f32 = final_w;
    let max_overflow_y: f32 = final_h;

    li = 0;
    while (li < line_count) {
        const start_i = lines[li].start_idx;
        const end_i = lines[li].end_idx;
        const n: usize = end_i - start_i;
        const line_cross = lines[li].cross_size;
        // The relative offset of the cross-axis
        const line_cross_off = lines[li].cross_offset;

        const n_gap_cnt: usize = if (n > 1) n - 1 else 0;
        let used_main: f32 = main_gap * (n_gap_cnt as f32);
        let auto_main_margin_count: usize = 0;
        let k: usize = start_i;
        while (k < end_i) {
            used_main += items[k].target_main_size + items[k].margin_main_start + items[k].margin_main_end;
            if (items[k].margin_main_start_auto) {
                auto_main_margin_count += 1;
            }
            if (items[k].margin_main_end_auto) {
                auto_main_margin_count += 1;
            }
            k += 1;
        }

        const free_main = container_inner_main - used_main;
        const auto_margin_each: f32 = if (free_main > 0.0 && auto_main_margin_count > 0) (free_main / (auto_main_margin_count as f32)) else 0.0;
        let main_cursor: f32 = 0.0;
        let extra_main_gap: f32 = 0.0;

        if (auto_main_margin_count == 0) {
            if (!is_main_rtl) {
                if (free_main > 0.0) {
                    switch (jc) {
                        .Start, .Stretch => main_cursor = 0.0,
                        .End => main_cursor = free_main,
                        .FlexStart => main_cursor = if (is_reverse) free_main else 0.0,
                        .FlexEnd => main_cursor = if (is_reverse) 0.0 else free_main,
                        .Center => main_cursor = free_main * 0.5,
                        .SpaceBetween => {
                            if (n > 1) {
                                const n_sb: usize = n - 1;
                                extra_main_gap = free_main / (n_sb as f32);
                            } else {
                                main_cursor = if (is_reverse) free_main else 0.0;
                            }
                        }
                        .SpaceAround => {
                            if (n > 1) {
                                const step = free_main / (n as f32);
                                main_cursor = step * 0.5;
                                extra_main_gap = step;
                            } else {
                                main_cursor = free_main * 0.5;
                            }
                        }
                        .SpaceEvenly => {
                            if (n > 1) {
                                const n_se: usize = n + 1;
                                const step = free_main / (n_se as f32);
                                main_cursor = step;
                                extra_main_gap = step;
                            } else {
                                main_cursor = free_main * 0.5;
                            }
                        }
                    }
                } else if (free_main < 0.0) {
                    switch (jc) {
                        .End => main_cursor = free_main,
                        .FlexStart, .SpaceBetween => main_cursor = if (is_reverse) free_main else 0.0,
                        .FlexEnd => main_cursor = if (is_reverse) 0.0 else free_main,
                        .Center, .SpaceAround, .SpaceEvenly => main_cursor = free_main * 0.5,
                        else => {}
                    }
                }
            } else {
                if (free_main > 0.0) {
                    switch (jc) {
                        .Start, .Stretch => main_cursor = free_main,
                        .End => main_cursor = 0.0,
                        .FlexStart => main_cursor = if (is_reverse) free_main else 0.0,
                        .FlexEnd => main_cursor = if (is_reverse) 0.0 else free_main,
                        .Center => main_cursor = free_main * 0.5,
                        .SpaceBetween => {
                            if (n > 1) {
                                const n_sb: usize = n - 1;
                                extra_main_gap = free_main / (n_sb as f32);
                            } else {
                                main_cursor = if (is_reverse) free_main else 0.0;
                            }
                        }
                        .SpaceAround => {
                            if (n > 1) {
                                const step = free_main / (n as f32);
                                main_cursor = step * 0.5;
                                extra_main_gap = step;
                            } else {
                                main_cursor = free_main * 0.5;
                            }
                        }
                        .SpaceEvenly => {
                            if (n > 1) {
                                const n_se: usize = n + 1;
                                const step = free_main / (n_se as f32);
                                main_cursor = step;
                                extra_main_gap = step;
                            } else {
                                main_cursor = free_main * 0.5;
                            }
                        }
                    }
                } else if (free_main < 0.0) {
                    switch (jc) {
                        .Start, .Stretch => main_cursor = free_main,
                        .End => main_cursor = 0.0,
                        .FlexStart, .SpaceBetween => main_cursor = if (is_reverse) free_main else 0.0,
                        .FlexEnd => main_cursor = if (is_reverse) 0.0 else free_main,
                        .Center, .SpaceAround, .SpaceEvenly => main_cursor = free_main * 0.5,
                    }
                }
            }
        }

        let step_idx: usize = 0;
        while (step_idx < n) {
            const item_idx = if (is_reverse) (end_i - 1 - step_idx) else (start_i + step_idx);
            // A cross size that is a sizing keyword (min-content, max-content, fit-content,
            // fit-content(...)) determines the available space constraint the item is measured under.
            // The `stretch` keyword is not resolved here: it stretches to the flex line, which is
            // handled in `determine_used_cross_size`
            let item_cross = items[item_idx].target_cross_size;
            if (items[item_idx].align_self == .Stretch
                && items[item_idx].explicit_cross == null
                && items[item_idx].aspect_ratio == null
                && !items[item_idx].is_replaced
                && !items[item_idx].margin_cross_start_auto
                && !items[item_idx].margin_cross_end_auto)
            {
                const stretched = f32Max(
                    items[item_idx].pb_cross,
                    line_cross - items[item_idx].margin_cross_start - items[item_idx].margin_cross_end
                );
                item_cross = f32Max(items[item_idx].pb_cross, f32Clamp(stretched, items[item_idx].min_cross, items[item_idx].max_cross));
            }

            // Known dimensions for child sizing
            const final_w_child = if (is_row) items[item_idx].target_main_size else item_cross;
            // The size of the virtual container containing the flex items.
            // Parent size for child sizing
            // Percentage flex basis values resolve against the container's inner main size, but only
            // if that size is definite. A known main size which is derived from the container's own
            // content is treated as indefinite here.
            // A. If the item has a definite used flex basis, that’s the flex base size.
            // B. If the flex item has an intrinsic aspect ratio,
            //    a used flex basis of content, and a definite cross size,
            //    then the flex base size is calculated from its inner
            //    cross size and the flex item’s intrinsic aspect ratio.
            // 2. Size inflexible items. Freeze, setting its target main size to its hypothetical main size
            //    - Any item that has a flex factor of zero
            //    - If using the flex grow factor: any item that has a flex base size
            //      greater than its hypothetical main size
            //    - If using the flex shrink factor: any item that has a flex base size
            //      smaller than its hypothetical main size
            // An item that will be stretched to a line whose cross size is already known is not measured: its
            // hypothetical cross size would be used neither for the line nor for the item
            // (see `calculate_cross_size` and `determine_used_cross_size`)
            // A cross size of `stretch` stretches to the flex line like align-self: stretch
            // (but regardless of the alignment style)
            const final_h_child = if (is_row) item_cross else items[item_idx].target_main_size;
            const item_def = itemKnownDimensionDefiniteness(consts, items[item_idx]);
            const child_parent_w: f32? = if (item_def.width) container_inner_w else inner_w;
            const child_parent_h: f32? = if (item_def.height) container_inner_h else inner_h;

            const cinput = LayoutInput{
                run_mode: .PerformLayout,
                known_width: final_w_child,
                known_height: final_h_child,
                parent_width: child_parent_w,
                parent_height: child_parent_h,
                avail_width: AvailableSpace.definite(final_w_child),
                // The available space passed to the child excludes the child's margins
                avail_height: AvailableSpace.definite(final_h_child),
            };
            // If the flex container is single-line and has a definite cross size then that is the cross size of the
            // line, whatever the hypothetical cross sizes of the items are
            const cout = compute_child(store, items[item_idx].node, cinput);
            const actual_main = if (is_row) cout.size.width else cout.size.height;
            // 11. Determine the used cross size of each flex item.
            const actual_cross = if (is_row) cout.size.height else cout.size.width;
            const actual_bl = flexChildFirstBaseline(cout.first_baseline_y, cout.size.height, items[item_idx].overflow_y);
            const actual_last_bl = flexChildLastBaseline(cout.first_baseline_y, cout.last_baseline_y, cout.size.height, items[item_idx].overflow_y);

            // Cross-axis auto margins & alignment within line (CSS Flexbox §9.6)
            // Distribute any remaining free space.
            //
            // # [9.5. Main-Axis Alignment](https://www.w3.org/TR/css-flexbox-1/#main-alignment)
            //
            // - [**Distribute any remaining free space**](https://www.w3.org/TR/css-flexbox-1/#algo-main-align). For each flex line:
            //
            //   1. If the remaining free space is positive and at least one main-axis margin on this line is `auto`, distribute the free space equally among these margins.
            //      Otherwise, set all `auto` margins to zero.
            //
            //   2. Align the items along the main-axis per `justify-content`.
            // 6. Resolve the flexible lengths of all the flex items to find their used main size.
            // 9.6. Cross-Axis Alignment
            // 13. Resolve cross-axis auto margins (also includes 14).
            const cross_offset_in_line = resolveCrossAxisAutoMargins(
                *items[item_idx],
                lines[li],
                actual_cross,
                consts
            );
            const cross_pos = cross_start_pad + line_cross_off + cross_offset_in_line;

            const m_start_eff = items[item_idx].margin_main_start + (if (items[item_idx].margin_main_start_auto) auto_margin_each else 0.0);
            const m_end_eff = items[item_idx].margin_main_end + (if (items[item_idx].margin_main_end_auto) auto_margin_each else 0.0);
            const main_pos = main_start_pad + main_cursor + m_start_eff;

            const base_x = if (is_row) main_pos else cross_pos;
            const base_y = if (is_row) cross_pos else main_pos;
            // The `position: relative` offset of this item, resolved to (width, height) in the
            // container's coordinate space (zero for non-relative items)
            const final_x = base_x + items[item_idx].relative_inset_x;
            const final_y = base_y + items[item_idx].relative_inset_y;
            store.setLocation(items[item_idx].node, final_x, final_y);

            // Accumulate scrollable overflow contribution (CSS Overflow 3 §2.2 & CSS Contain 2)
            // The overflow style of the item
            const child_contains_ov = items[item_idx].contain.containsScrollableOverflow();
            const child_ov_w = if (items[item_idx].overflow_x == .Visible && !child_contains_ov)
                f32Max(cout.size.width, cout.content_size.width)
            else
                cout.size.width;
            const child_ov_h = if (items[item_idx].overflow_y == .Visible && !child_contains_ov)
                // The item's max_size style
                f32Max(cout.size.height, cout.content_size.height)
            else
                cout.size.height;
            // Returns true if the item is a <https://www.w3.org/TR/css-overflow-3/#scroll-container>
            const child_right_edge = final_x + child_ov_w + (if (style.overflow.x.isScrollContainer()) padding.right else 0.0);
            // Whether the node being laid out is a scroll container
            // Scrollbar gutters are reserved when the `overflow` property is set to `Overflow::Scroll`.
            // However, the axis are switched (transposed) because a node that scrolls vertically needs
            // *horizontal* space to be reserved for a scrollbar
            const child_bottom_edge = final_y + child_ov_h + (if (style.overflow.y.isScrollContainer()) padding.bottom else 0.0);
            if (child_right_edge > max_overflow_x) {
                max_overflow_x = child_right_edge;
            }
            if (child_bottom_edge > max_overflow_y) {
                max_overflow_y = child_bottom_edge;
            }

            // Propagate container baselines (CSS Flexbox §9.4):
            // - first_baseline_y / last_baseline_y (physical Y from border-box top)
            // - first_baseline_x / last_baseline_x (physical X from border-box left; vertical writing modes & real X baselines)
            const is_first_visual_line = if (is_row)
                (if (is_wrap_reverse) (li == line_count - 1) else (li == 0))
            else
                (if (cross_flex_reversed) (li == line_count - 1) else (li == 0));
            const is_last_visual_line = if (is_row)
                (if (is_wrap_reverse) (li == 0) else (li == line_count - 1))
            else
                (if (cross_flex_reversed) (li == 0) else (li == line_count - 1));
            if (!items[item_idx].contain.suppressesBaseline()) {
                if (!container_suppresses_bl_y) {
                    if (is_first_visual_line) {
                        if (is_row && items[item_idx].align_self == .Baseline && !items[item_idx].margin_cross_start_auto && !items[item_idx].margin_cross_end_auto && !found_explicit_baseline) {
                            first_baseline_y = base_y + actual_bl;
                            found_explicit_baseline = true;
                        } else if (first_baseline_y == null) {
                            first_baseline_y = base_y + actual_bl;
                        }
                    }
                    if (is_last_visual_line) {
                        if (is_row && items[item_idx].align_self == .LastBaseline && !items[item_idx].margin_cross_start_auto && !items[item_idx].margin_cross_end_auto) {
                            if (!found_explicit_last_baseline) {
                                last_baseline_y = base_y + actual_last_bl;
                                found_explicit_last_baseline = true;
                            }
                        } else if (!found_explicit_last_baseline) {
                            last_baseline_y = base_y + actual_last_bl;
                        }
                    }
                }
                if (!container_suppresses_bl_x && items[item_idx].overflow_x == .Visible) {
                    if (fbx := cout.first_baseline_x) {
                        const cand_fb_x = base_x + fbx;
                        const cand_lb_x = base_x + (cout.last_baseline_x orelse fbx);
                        if (!is_row) {
                            // Column flex: lines stack along physical X (left-to-right unless cross_flex_reversed).
                            const is_first_x_line = if (x_first_is_right) is_last_visual_line else is_first_visual_line;
                            const is_last_x_line = if (x_first_is_right) is_first_visual_line else is_last_visual_line;
                            if (is_first_x_line && first_baseline_x == null) {
                                first_baseline_x = cand_fb_x;
                            }
                            if (is_last_x_line) {
                                last_baseline_x = cand_lb_x;
                            }
                        } else {
                            // Row flex: items within each line advance left-to-right along physical X.
                            if (x_first_is_right) {
                                if (is_first_visual_line) {
                                    first_baseline_x = cand_fb_x;
                                }
                                if (is_last_visual_line && last_baseline_x == null) {
                                    last_baseline_x = cand_lb_x;
                                }
                            } else {
                                if (is_first_visual_line && first_baseline_x == null) {
                                    first_baseline_x = cand_fb_x;
                                }
                                if (is_last_visual_line) {
                                    last_baseline_x = cand_lb_x;
                                }
                            }
                        }
                    }
                }
            }

            main_cursor += m_start_eff + actual_main + m_end_eff + main_gap + extra_main_gap;
            step_idx += 1;
        }
        li += 1;
    }

    // 8. Lay out absolute children via oof.cp using flexbox static-position rules & merge scrollable overflow
    // Collect out-of-flow candidates in document order (direct out-of-flow children interleaved
    // with candidates bubbled from in-flow children's subtrees). These are laid out by the
    // out-of-flow positioning pass (`compute_oof_layout`), which runs after this algorithm.
    const oof_overflow = layoutFlexAbsoluteChildren(
        store,
        node_id,
        style,
        final_w,
        final_h,
        border,
        padding,
        scrollbar,
        compute_child
    );
    if (oof_overflow.width > max_overflow_x) {
        max_overflow_x = oof_overflow.width;
    }
    if (oof_overflow.height > max_overflow_y) {
        max_overflow_y = oof_overflow.height;
    }

    const fallback_content_w = if (is_row) f32Max(final_w, inset_w + max_line_main) else f32Max(final_w, inset_w + total_lines_cross);
    // Do a final layout pass and gather the resulting layouts
    const fallback_content_h = if (is_row) f32Max(final_h, inset_h + total_lines_cross) else f32Max(final_h, inset_h + max_line_main);
    const content_w = f32Max(fallback_content_w, max_overflow_x);
    const content_h = f32Max(fallback_content_h, max_overflow_y);

    let lay = Layout.zero();
    lay.size = Size<f32>{ width: final_w, height: final_h };
    lay.content_size = Size<f32>{ width: content_w, height: content_h };
    lay.scrollbar_size = scrollbar;
    lay.padding = padding;
    lay.border = border;
    lay.margin = margin;
    store.setLayout(node_id, lay);

    // We can also short-circuit if the width is known and only the width has been requested.
    return LayoutOutput{
        size: Size<f32>{ width: final_w, height: final_h },
        content_size: Size<f32>{ width: content_w, height: content_h },
        first_baseline_x: first_baseline_x,
        first_baseline_y: first_baseline_y,
        last_baseline_x: last_baseline_x,
        last_baseline_y: last_baseline_y,
    };
}
