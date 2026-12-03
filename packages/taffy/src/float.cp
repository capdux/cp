// Source: Absorbed from /data/dev/capsurf/vendor/taffy/src/compute/float.rs | Synced: 2026-12-03
// Pure CP CSS Float layout algorithm (CSS2 §9.5 / §9.5.1 / §9.5.2):
// BFC float placement, segment subdivision, clearance, content slots, BFC float-avoidance slots, and intrinsic float width.

import { Point, Size, AvailableSpace, f32Max, f32Min } from "./geometry.cp";
import { Clear, Direction, FloatDirection } from "./style.cp";

/// Tolerance used when checking whether a box fits in a horizontal space, to absorb f32
/// rounding errors (e.g. percentage widths and margins that sum to exactly 100%).
pub const FIT_TOLERANCE: f32 = 0.001;

/// Horizontal insets from the left and right edges of a Block Formatting Context.
pub struct FloatInsets {
    left: f32 = 0.0;
    right: f32 = 0.0;

    static fn zero(): FloatInsets {
        return FloatInsets{ left: 0.0, right: 0.0 };
    }

    static fn new(left: f32, right: f32): FloatInsets {
        return FloatInsets{ left: left, right: right };
    }

    fn add(other: FloatInsets): FloatInsets {
        return FloatInsets{
            left: _.left + other.left,
            right: _.right + other.right,
        };
    }

    fn max(other: FloatInsets): FloatInsets {
        return FloatInsets{
            left: f32Max(_.left, other.left),
            right: f32Max(_.right, other.right),
        };
    }

    fn get(direction: FloatDirection): f32 {
        if (direction == .Left) {
            return _.left;
        }
        return _.right;
    }

    fn set(*_, direction: FloatDirection, val: f32) {
        if (direction == .Left) {
            _.left = val;
        } else {
            _.right = val;
        }
    }

    fn addSide(*_, direction: FloatDirection, delta: f32) {
        if (direction == .Left) {
            _.left += delta;
        } else {
            _.right += delta;
        }
    }
}

/// Input descriptor for placing a floated box.
pub struct FloatBox {
    id: u64 = 0;
    width: f32 = 0.0;
    height: f32 = 0.0;

    static fn fromSize(id: u64, size: Size<f32>): FloatBox {
        return FloatBox{ id: id, width: size.width, height: size.height };
    }
}

/// An empty "slot" that avoids floats that is suitable for non-floated content
/// to be laid out into.
pub struct ContentSlot {
    /// The id of the segment that the slot starts in.
    segment_id: usize? = null;
    /// The x position of the start of the slot.
    x: f32 = 0.0;
    /// The y position of the start of the slot.
    y: f32 = 0.0;
    /// The width of the slot.
    width: f32 = 0.0;
    /// The height of the slot.
    height: f32 = 0.0;
}

/// An empty "slot" that avoids floats suitable for a box establishing an independent
/// formatting context (whose border box must not overlap floats).
pub struct BfcSlot {
    /// The id of the segment that the slot starts in.
    segment_id: usize? = null;
    /// The x position of the start of the slot (border box edge).
    x: f32 = 0.0;
    /// The y position of the start of the slot.
    y: f32 = 0.0;
    /// Available space for the box's border box.
    border_width: f32 = 0.0;
    /// Width that an auto width resolves to (before min/max constraints).
    stretch_width: f32 = 0.0;
    /// How far down from the slot's top its widths stay valid.
    height: f32 = 0.0;
}

/// A floated box that has been placed inside a FloatContext.
pub struct PlacedFloatedBox {
    /// The caller-defined id that the box was placed with.
    id: u64 = 0;
    /// The width of the box (margin box).
    width: f32 = 0.0;
    /// The height of the box (margin box).
    height: f32 = 0.0;
    /// Horizontal distance from the edge of the container that the box is floated towards
    /// (distance from the left for left floats, from the right for right floats).
    x_inset: f32 = 0.0;
    /// Vertical distance from top edge of the container.
    y: f32 = 0.0;
}

pub type PlacedFloat = PlacedFloatedBox;

/// Result of computing CSS `clear` clearance height.
pub struct ClearanceResult {
    y: f32 = 0.0;
    has_clearance: bool = false;
}

/// Available horizontal band at a given y interval, avoiding floats.
pub struct AvailableBand {
    segment_id: usize? = null;
    left: f32 = 0.0;
    right: f32 = 0.0;
    width: f32 = 0.0;
    y: f32 = 0.0;
    height: f32 = 0.0;
}

struct SegmentRange {
    start: usize = 0;
    end: usize = 0;
}

/// A non-overlapping horizontal segment of the Block Formatting Context container.
struct Segment {
    y_start: f32 = 0.0;
    y_end: f32 = 0.0;
    insets: FloatInsets = FloatInsets.zero();
    has_float_left: bool = false;
    has_float_right: bool = false;

    fn hasFloat(direction: FloatDirection): bool {
        if (direction == .Left) {
            return _.has_float_left;
        }
        return _.has_float_right;
    }

    fn setHasFloat(*_, direction: FloatDirection, val: bool) {
        if (direction == .Left) {
            _.has_float_left = val;
        } else {
            _.has_float_right = val;
        }
    }

    fn fitsFloatWidth(
        floated_box: Size<f32>,
        direction: FloatDirection,
        bfc_width: f32,
        cb_insets: FloatInsets
    ): bool {
        return floatFitsHorizontally(floated_box.width, direction, bfc_width, _.insets, cb_insets);
    }

    fn unionWith(*_, other: Segment) {
        _.insets = _.insets.max(other.insets);
        _.has_float_left = _.has_float_left || other.has_float_left;
        _.has_float_right = _.has_float_right || other.has_float_right;
    }

    fn isNarrowerThan(other: Segment): bool {
        return _.insets.left > other.insets.left
            || _.insets.right > other.insets.right
            || (_.has_float_left && !other.has_float_left)
            || (_.has_float_right && !other.has_float_right);
    }
}

/// Whether a floated box of the given width fits horizontally given the float insets
/// (`float_insets`) and containing block insets (`cb_insets`) that apply to it.
///
/// CSS2 §9.5.1 rules 1, 3, and 7:
/// - Does not overlap any float on the opposite ("trail") side.
/// - Does not extend past the containing block's trail edge if there is a float on its lead side.
pub fn floatFitsHorizontally(
    width: f32,
    direction: FloatDirection,
    bfc_width: f32,
    float_insets: FloatInsets,
    cb_insets: FloatInsets
): bool {
    const lead = direction;
    const trail = direction.opposite();
    const x_inset = f32Max(float_insets.get(lead), cb_insets.get(lead));
    const fits_opposite_floats =
        float_insets.get(trail) == 0.0 || x_inset + width <= bfc_width - float_insets.get(trail) + FIT_TOLERANCE;
    const fits_containing_block =
        float_insets.get(lead) == 0.0 || x_inset + width <= bfc_width - cb_insets.get(trail) + FIT_TOLERANCE;
    return fits_opposite_floats && fits_containing_block;
}

/// Helper type for placing a single floated box across a range of segments.
struct FloatFitter {
    bfc_width: f32;
    slot_height: f64;
    float_insets: FloatInsets;
    cb_insets: FloatInsets;

    static fn init(bfc_width: f32, slot_height: f32, cb_insets: FloatInsets): FloatFitter {
        return FloatFitter{
            bfc_width: bfc_width,
            slot_height: slot_height as f64,
            float_insets: FloatInsets.zero(),
            cb_insets: cb_insets,
        };
    }

    fn unionInsets(*_, insets: FloatInsets) {
        _.float_insets = _.float_insets.max(insets);
    }

    fn placedInset(direction: FloatDirection): f32 {
        return f32Max(_.float_insets.get(direction), _.cb_insets.get(direction));
    }

    fn fitsHorizontally(width: f32, direction: FloatDirection): bool {
        return floatFitsHorizontally(width, direction, _.bfc_width, _.float_insets, _.cb_insets);
    }

    fn addHeight(*_, height: f32) {
        _.slot_height += height as f64;
    }

    fn fitsVertically(height: f32): bool {
        return _.slot_height >= (height as f64);
    }
}

/// A context for placing floated boxes within a Block Formatting Context.
pub struct FloatContext {
    allocator: std.mem.Allocator = std.heap.page_allocator;
    available_width: f32 = 0.0;
    has_floats: bool = false;
    left_floats: std.ArrayList(PlacedFloatedBox) = .empty;
    right_floats: std.ArrayList(PlacedFloatedBox) = .empty;
    segments: std.ArrayList(Segment) = .empty;
    last_placed_left: SegmentRange = SegmentRange{};
    last_placed_right: SegmentRange = SegmentRange{};
    clear_bottom_left: f32? = null;
    clear_bottom_right: f32? = null;
    float_ceiling: f32? = null;

    static fn init(): FloatContext {
        return FloatContext{
            allocator: std.heap.page_allocator,
        };
    }

    static fn initWithAllocator(allocator: std.mem.Allocator): FloatContext {
        return FloatContext{
            allocator: allocator,
        };
    }

    fn deinit(*_) {
        _.left_floats.deinit(_.allocator);
        _.right_floats.deinit(_.allocator);
        _.segments.deinit(_.allocator);
    }

    /// Whether the float context contains any floats.
    fn hasFloats(): bool {
        return _.has_floats;
    }

    /// Whether the float context contains any floats that extend to or below min_y.
    fn hasActiveFloats(min_y: f32): bool {
        if (!_.has_floats || _.segments.items.len == 0) {
            return false;
        }
        const last = _.segments.items[_.segments.items.len - 1];
        return last.y_end > min_y;
    }

    /// Set the width of the FloatContext.
    fn setWidth(*_, available_width: f32) {
        _.available_width = available_width;
    }

    /// Returns a slice of placed left floats.
    fn leftFloats(): []const PlacedFloatedBox {
        return _.left_floats.items;
    }

    /// Returns a slice of placed right floats.
    fn rightFloats(): []const PlacedFloatedBox {
        return _.right_floats.items;
    }

    /// Divide a segment into two segments so that a new float starts/ends at exact boundaries.
    fn subdivideSegment(*_, idx: usize, divide_at_y: f32) {
        const old_seg = _.segments.items[idx];
        const new_seg = Segment{
            y_start: divide_at_y,
            y_end: old_seg.y_end,
            insets: old_seg.insets,
            has_float_left: old_seg.has_float_left,
            has_float_right: old_seg.has_float_right,
        };
        _.segments.items[idx].y_end = divide_at_y;
        _.segments.insert(_.allocator, idx + 1, new_seg) catch {};
    }

    /// The (x, y) coordinates of a box previously placed in the context on the `direction` side.
    fn placedPosition(placed: PlacedFloatedBox, direction: FloatDirection): Point<f32> {
        if (direction == .Left) {
            return Point<f32>{ x: placed.x_inset, y: placed.y };
        }
        return Point<f32>{ x: _.available_width - placed.x_inset - placed.width, y: placed.y };
    }

    fn updateLastPlacedFloat(*_, direction: FloatDirection, start: usize, end: usize) {
        if (direction == .Left) {
            if (start > _.last_placed_left.start) {
                _.last_placed_left.start = start;
            }
            if (end > _.last_placed_left.end) {
                _.last_placed_left.end = end;
            }
        } else {
            if (start > _.last_placed_right.start) {
                _.last_placed_right.start = start;
            }
            if (end > _.last_placed_right.end) {
                _.last_placed_right.end = end;
            }
        }
    }

    /// Position a floated box within the context, returning its (x, y) coordinates.
    fn placeFloatedBox(
        *_,
        id: u64,
        floated_box: Size<f32>,
        min_y: f32,
        containing_block_insets: FloatInsets,
        direction: FloatDirection,
        clear: Clear
    ): Point<f32> {
        _.has_floats = true;

        const placed = _.placeFloatedBoxInner(id, floated_box, min_y, containing_block_insets, direction, clear);

        const bottom = placed.y + placed.height;
        if (direction == .Left) {
            if (prev := _.clear_bottom_left) {
                _.clear_bottom_left = f32Max(prev, bottom);
            } else {
                _.clear_bottom_left = bottom;
            }
        } else {
            if (prev := _.clear_bottom_right) {
                _.clear_bottom_right = f32Max(prev, bottom);
            } else {
                _.clear_bottom_right = bottom;
            }
        }

        if (ceil := _.float_ceiling) {
            _.float_ceiling = f32Max(ceil, placed.y);
        } else {
            _.float_ceiling = placed.y;
        }

        const pos = _.placedPosition(placed, direction);
        if (direction == .Left) {
            _.left_floats.append(_.allocator, placed) catch {};
        } else {
            _.right_floats.append(_.allocator, placed) catch {};
        }
        return pos;
    }

    /// Convenience wrapper to place a left-floated box.
    fn placeLeftFloat(
        *_,
        box: FloatBox,
        min_y: f32,
        containing_block_insets: FloatInsets,
        clear: Clear
    ): Point<f32> {
        return _.placeFloatedBox(
            box.id,
            Size<f32>{ width: box.width, height: box.height },
            min_y,
            containing_block_insets,
            .Left,
            clear
        );
    }

    /// Convenience wrapper to place a right-floated box.
    fn placeRightFloat(
        *_,
        box: FloatBox,
        min_y: f32,
        containing_block_insets: FloatInsets,
        clear: Clear
    ): Point<f32> {
        return _.placeFloatedBox(
            box.id,
            Size<f32>{ width: box.width, height: box.height },
            min_y,
            containing_block_insets,
            .Right,
            clear
        );
    }

    fn placeFloatedBoxInner(
        *_,
        id: u64,
        floated_box: Size<f32>,
        in_min_y: f32,
        containing_block_insets: FloatInsets,
        direction: FloatDirection,
        clear: Clear
    ): PlacedFloatedBox {
        const neg_inf = -std.math.inf(f32);
        let min_y = in_min_y;
        if (ceil := _.float_ceiling) {
            min_y = f32Max(min_y, ceil);
        }
        if (ct := _.clearedThreshold(clear)) {
            min_y = f32Max(min_y, ct);
        }

        const float_start: usize = if (_.last_placed_left.start >= _.last_placed_right.start)
            _.last_placed_left.start
        else
            _.last_placed_right.start;

        let hwm: usize = float_start;
        switch (clear) {
            .Left => {
                const candidate = _.last_placed_left.end + 1;
                hwm = if (candidate > float_start) candidate else float_start;
            }
            .Right => {
                const candidate = _.last_placed_right.end + 1;
                hwm = if (candidate > float_start) candidate else float_start;
            }
            .Both => {
                const max_end = if (_.last_placed_left.end >= _.last_placed_right.end)
                    _.last_placed_left.end
                else
                    _.last_placed_right.end;
                hwm = max_end + 1;
            }
            .None => {
                hwm = float_start;
            }
        }

        // Find first segment at or after hwm with y_end > min_y
        let start_idx: usize = _.segments.items.len;
        if (hwm < _.segments.items.len) {
            let si: usize = hwm;
            while (si < _.segments.items.len) {
                if (_.segments.items[si].y_end > min_y) {
                    start_idx = si;
                    break;
                }
                si += 1;
            }
        }

        let start_y: f32 = min_y;
        let end_idx: usize = start_idx;

        let found_start: usize? = null;
        let found_end: usize? = null;
        let placed_inset: f32 = containing_block_insets.get(direction);

        outer: while (true) {
            if (start_idx >= _.segments.items.len) {
                found_start = null;
                found_end = null;
                placed_inset = containing_block_insets.get(direction);
                break :outer;
            }

            const start_segment = _.segments.items[start_idx];
            if (!start_segment.fitsFloatWidth(floated_box, direction, _.available_width, containing_block_insets)) {
                start_idx += 1;
                if (start_idx > end_idx) {
                    end_idx = start_idx;
                }
                continue :outer;
            }

            start_y = f32Max(start_y, start_segment.y_start);
            const available_height = start_segment.y_end - start_y;
            let fitter = FloatFitter.init(_.available_width, available_height, containing_block_insets);
            fitter.unionInsets(start_segment.insets);

            while (true) {
                if (end_idx >= _.segments.items.len) {
                    found_start = start_idx;
                    found_end = null;
                    placed_inset = fitter.placedInset(direction);
                    break :outer;
                }

                const end_segment = _.segments.items[end_idx];
                fitter.unionInsets(end_segment.insets);
                if (!fitter.fitsHorizontally(floated_box.width, direction)) {
                    start_idx += 1;
                    if (start_idx > end_idx) {
                        end_idx = start_idx;
                    }
                    continue :outer;
                }

                if (end_idx != start_idx) {
                    fitter.addHeight(end_segment.y_end - end_segment.y_start);
                }
                if (!fitter.fitsVertically(floated_box.height)) {
                    end_idx += 1;
                    continue;
                }

                found_start = start_idx;
                found_end = end_idx;
                placed_inset = fitter.placedInset(direction);
                break :outer;
            }
        }

        // Case 1: floated box is placed after all existing segments
        if (found_start == null) {
            let last_y_end: f32 = neg_inf;
            if (_.segments.items.len > 0) {
                last_y_end = _.segments.items[_.segments.items.len - 1].y_end;
            }
            if (start_y > last_y_end) {
                _.segments.append(_.allocator, Segment{
                    y_start: last_y_end,
                    y_end: start_y,
                    insets: FloatInsets.zero(),
                    has_float_left: false,
                    has_float_right: false,
                }) catch {};
            }

            const final_start_y = f32Max(last_y_end, start_y);
            let seg_insets = FloatInsets{
                left: containing_block_insets.left,
                right: containing_block_insets.right,
            };
            seg_insets.addSide(direction, floated_box.width);
            let new_seg = Segment{
                y_start: final_start_y,
                y_end: final_start_y + floated_box.height,
                insets: seg_insets,
                has_float_left: false,
                has_float_right: false,
            };
            new_seg.setHasFloat(direction, true);
            _.segments.append(_.allocator, new_seg) catch {};

            const placed_start_idx = _.segments.items.len - 1;
            _.updateLastPlacedFloat(direction, placed_start_idx, placed_start_idx + 1);

            return PlacedFloatedBox{
                id: id,
                width: floated_box.width,
                height: floated_box.height,
                x_inset: containing_block_insets.get(direction),
                y: final_start_y,
            };
        }

        // Case 2: placed inside existing segments
        let s_idx = found_start.?;
        let e_opt = found_end;

        if (start_y != _.segments.items[s_idx].y_start) {
            _.subdivideSegment(s_idx, start_y);
            s_idx += 1;
            if (ev := e_opt) {
                e_opt = ev + 1;
            }
        }

        // Zero-height float gets its own zero-height segment so it narrows crossing content
        if (floated_box.height == 0.0) {
            const cur_seg = _.segments.items[s_idx];
            const zero_seg = Segment{
                y_start: start_y,
                y_end: start_y,
                insets: cur_seg.insets,
                has_float_left: cur_seg.has_float_left,
                has_float_right: cur_seg.has_float_right,
            };
            _.segments.insert(_.allocator, s_idx, zero_seg) catch {};
            e_opt = s_idx;
        }

        let final_end_idx: usize = s_idx;
        if (ev := e_opt) {
            let cur_end = ev;
            const end_y = start_y + floated_box.height;
            // Walk back if floating point imprecision put end_y at/before cur_end.y_start
            while (cur_end > s_idx && end_y <= _.segments.items[cur_end].y_start) {
                cur_end -= 1;
            }
            if (_.segments.items[cur_end].y_start < end_y && end_y < _.segments.items[cur_end].y_end) {
                _.subdivideSegment(cur_end, end_y);
            }
            final_end_idx = cur_end;
        } else {
            const last_y_end = _.segments.items[_.segments.items.len - 1].y_end;
            const end_y = start_y + floated_box.height;
            if (end_y > last_y_end) {
                _.segments.append(_.allocator, Segment{
                    y_start: last_y_end,
                    y_end: end_y,
                    insets: containing_block_insets,
                    has_float_left: false,
                    has_float_right: false,
                }) catch {};
            }
            final_end_idx = _.segments.items.len - 1;
        }

        // Update inset & has_float for segments [s_idx..=final_end_idx]
        const placed_inset_plus_width = placed_inset + floated_box.width;
        let ui: usize = s_idx;
        while (ui <= final_end_idx) {
            _.segments.items[ui].insets.set(direction, placed_inset_plus_width);
            _.segments.items[ui].setHasFloat(direction, true);
            ui += 1;
        }

        _.updateLastPlacedFloat(direction, s_idx, final_end_idx + 1);

        return PlacedFloatedBox{
            id: id,
            width: floated_box.width,
            height: floated_box.height,
            x_inset: placed_inset,
            y: start_y,
        };
    }

    /// Get the end segment of the last float on side(s) specified by clear (if any).
    fn clearedSegment(clear: Clear): usize? {
        const left_end = _.last_placed_left.end;
        const right_end = _.last_placed_right.end;
        switch (clear) {
            .Left => {
                if (left_end > 0) {
                    return left_end;
                }
                return null;
            }
            .Right => {
                if (right_end > 0) {
                    return right_end;
                }
                return null;
            }
            .Both => {
                if (left_end > 0 || right_end > 0) {
                    return if (left_end >= right_end) left_end else right_end;
                }
                return null;
            }
            .None => return null,
        }
    }

    /// Get the bottom of the lowest relevant float for the specific clear property.
    fn clearedThreshold(clear: Clear): f32? {
        switch (clear) {
            .Left => return _.clear_bottom_left,
            .Right => return _.clear_bottom_right,
            .Both => {
                if (l := _.clear_bottom_left) {
                    if (r := _.clear_bottom_right) {
                        return f32Max(l, r);
                    }
                    return l;
                }
                return _.clear_bottom_right;
            }
            .None => return null,
        }
    }

    /// Compute clearance height for a box at `min_y` with the given `clear` property.
    fn computeClearance(clear: Clear, min_y: f32): ClearanceResult {
        if (ct := _.clearedThreshold(clear)) {
            if (ct > min_y) {
                return ClearanceResult{ y: ct, has_clearance: true };
            }
        }
        return ClearanceResult{ y: min_y, has_clearance: false };
    }

    /// Maximum bottom edge across all placed floats (or 0.0 if no floats).
    fn maxFloatBottom(): f32 {
        if (ct := _.clearedThreshold(.Both)) {
            return f32Max(0.0, ct);
        }
        return 0.0;
    }

    /// Search for a space suitable for laying out non-floated content into.
    fn findContentSlot(
        in_min_y: f32,
        height: f32,
        containing_block_insets: FloatInsets,
        clear: Clear,
        after: usize?
    ): ContentSlot {
        const pos_inf = std.math.inf(f32);
        if (!_.hasActiveFloats(in_min_y)) {
            return ContentSlot{
                segment_id: null,
                x: containing_block_insets.left,
                y: in_min_y,
                width: _.available_width - containing_block_insets.left - containing_block_insets.right,
                height: pos_inf,
            };
        }

        let min_y = in_min_y;
        if (ct := _.clearedThreshold(clear)) {
            min_y = f32Max(min_y, ct);
        }

        let at_least: usize = 0;
        if (a := after) {
            at_least = a + 1;
        }
        let cleared_hwm: usize = 0;
        if (cs := _.clearedSegment(clear)) {
            cleared_hwm = cs + 1;
        }
        const hwm: usize = if (at_least >= cleared_hwm) at_least else cleared_hwm;

        let start_idx: usize = _.segments.items.len;
        if (hwm < _.segments.items.len) {
            let si: usize = hwm;
            while (si < _.segments.items.len) {
                if (_.segments.items[si].y_end > min_y) {
                    start_idx = si;
                    break;
                }
                si += 1;
            }
        }

        if (start_idx < _.segments.items.len) {
            const segment = _.segments.items[start_idx];
            const y = f32Max(segment.y_start, min_y);
            const end_y = y + height;

            let insets = containing_block_insets.max(segment.insets);
            let slot_height: f32 = pos_inf;
            let ni: usize = start_idx + 1;
            while (ni < _.segments.items.len) {
                const next_seg = _.segments.items[ni];
                if (next_seg.y_start < end_y) {
                    insets = insets.max(next_seg.insets);
                } else if (next_seg.insets.left > insets.left || next_seg.insets.right > insets.right) {
                    slot_height = next_seg.y_start - y;
                    break;
                }
                ni += 1;
            }

            return ContentSlot{
                segment_id: start_idx,
                x: insets.left,
                y: y,
                width: _.available_width - insets.left - insets.right,
                height: slot_height,
            };
        }

        return ContentSlot{
            segment_id: null,
            x: containing_block_insets.left,
            y: min_y,
            width: _.available_width - containing_block_insets.left - containing_block_insets.right,
            height: pos_inf,
        };
    }

    /// Query the available horizontal band at a given y interval.
    fn availableBandAt(
        min_y: f32,
        height: f32,
        containing_block_insets: FloatInsets,
        clear: Clear,
        after: usize?
    ): AvailableBand {
        const slot = _.findContentSlot(min_y, height, containing_block_insets, clear, after);
        return AvailableBand{
            segment_id: slot.segment_id,
            left: slot.x,
            right: slot.x + slot.width,
            width: slot.width,
            y: slot.y,
            height: slot.height,
        };
    }

    /// Search for a space suitable for laying out a box that establishes an independent
    /// formatting context (whose border box must not overlap floats).
    fn findBfcSlot(
        in_min_y: f32,
        min_height: f32,
        containing_block_insets: FloatInsets,
        margins: FloatInsets,
        direction: Direction,
        clear: Clear,
        after: usize?
    ): BfcSlot {
        const pos_inf = std.math.inf(f32);
        const margin_insets = containing_block_insets.add(margins);
        const no_float_width = _.available_width - margin_insets.left - margin_insets.right;
        const no_float_slot = BfcSlot{
            segment_id: null,
            x: margin_insets.left,
            y: in_min_y,
            border_width: no_float_width,
            stretch_width: no_float_width,
            height: pos_inf,
        };

        if (!_.hasActiveFloats(in_min_y)) {
            return no_float_slot;
        }

        let min_y = in_min_y;
        if (ct := _.clearedThreshold(clear)) {
            min_y = f32Max(min_y, ct);
        }

        let at_least: usize = 0;
        if (a := after) {
            at_least = a + 1;
        }
        let cleared_hwm: usize = 0;
        if (cs := _.clearedSegment(clear)) {
            cleared_hwm = cs + 1;
        }
        const hwm: usize = if (at_least >= cleared_hwm) at_least else cleared_hwm;

        let start_idx: usize = _.segments.items.len;
        if (hwm < _.segments.items.len) {
            let si: usize = hwm;
            while (si < _.segments.items.len) {
                if (_.segments.items[si].y_end > min_y) {
                    start_idx = si;
                    break;
                }
                si += 1;
            }
        }

        if (start_idx < _.segments.items.len) {
            const segment = _.segments.items[start_idx];
            const y = f32Max(segment.y_start, min_y);

            let combined = segment;
            let ni: usize = start_idx + 1;
            while (ni < _.segments.items.len && _.segments.items[ni].y_start < y + min_height) {
                combined.unionWith(_.segments.items[ni]);
                ni += 1;
            }

            let slot_height: f32 = pos_inf;
            while (ni < _.segments.items.len) {
                if (_.segments.items[ni].isNarrowerThan(combined)) {
                    slot_height = _.segments.items[ni].y_start - y;
                    break;
                }
                ni += 1;
            }

            const lead: FloatDirection = if (direction == .Ltr) .Left else .Right;
            const trail = lead.opposite();
            const has_lead_float = combined.hasFloat(lead);
            const has_trail_float = combined.hasFloat(trail);

            let fit_insets = FloatInsets.zero();
            let stretch_insets = FloatInsets.zero();

            const lead_val = if (has_lead_float)
                f32Max(combined.insets.get(lead), margin_insets.get(lead))
            else
                margin_insets.get(lead);
            fit_insets.set(lead, lead_val);
            stretch_insets.set(lead, lead_val);

            const trail_fit_val = if (has_trail_float)
                f32Max(combined.insets.get(trail), containing_block_insets.get(trail))
            else
                f32Min(margin_insets.get(trail), containing_block_insets.get(trail));
            fit_insets.set(trail, trail_fit_val);

            const trail_stretch_val = if (has_trail_float)
                f32Max(combined.insets.get(trail), margin_insets.get(trail))
            else
                margin_insets.get(trail);
            stretch_insets.set(trail, trail_stretch_val);

            return BfcSlot{
                segment_id: start_idx,
                x: fit_insets.left,
                y: y,
                border_width: _.available_width - fit_insets.left - fit_insets.right,
                stretch_width: _.available_width - stretch_insets.left - stretch_insets.right,
                height: slot_height,
            };
        }

        // Below all floats
        let below_y = min_y;
        if (_.segments.items.len > 0) {
            below_y = f32Max(_.segments.items[_.segments.items.len - 1].y_end, min_y);
        }
        return BfcSlot{
            segment_id: null,
            x: margin_insets.left,
            y: below_y,
            border_width: no_float_width,
            stretch_width: no_float_width,
            height: pos_inf,
        };
    }
}

/// Context for computing the intrinsic width contribution of a set of floats.
pub struct FloatIntrinsicWidthCalculator {
    available_width: AvailableSpace;
    side_sum_left: f32 = 0.0;
    side_sum_right: f32 = 0.0;
    contribution: f32 = 0.0;
    widest: f32 = 0.0;

    static fn init(available_width: AvailableSpace): FloatIntrinsicWidthCalculator {
        return FloatIntrinsicWidthCalculator{
            available_width: available_width,
            side_sum_left: 0.0,
            side_sum_right: 0.0,
            contribution: 0.0,
            widest: 0.0,
        };
    }

    /// Add a float to the intrinsic width computation.
    fn addFloat(*_, width: f32, direction: FloatDirection, clear: Clear) {
        if (_.available_width.isMinContent()) {
            _.contribution = f32Max(_.contribution, width);
        } else {
            if (clear == .Left || clear == .Both) {
                _.side_sum_left = 0.0;
            }
            if (clear == .Right || clear == .Both) {
                _.side_sum_right = 0.0;
            }
            if (direction == .Left) {
                _.side_sum_left += width;
            } else {
                _.side_sum_right += width;
            }
            _.contribution = f32Max(_.contribution, _.side_sum_left + _.side_sum_right);
        }
        _.widest = f32Max(_.widest, width);
    }

    /// Get the computed float contribution to intrinsic width.
    fn result(): f32 {
        if (aw := _.available_width.intoOption()) {
            return f32Max(f32Min(_.contribution, aw), _.widest);
        }
        return _.contribution;
    }
}

/// Convenience helper computing intrinsic float width contribution for a slice of floats.
pub fn intrinsicFloatWidth(
    available_width: AvailableSpace,
    floats: []const FloatBox,
    directions: []const FloatDirection,
    clears: []const Clear
): f32 {
    let calc = FloatIntrinsicWidthCalculator.init(available_width);
    let i: usize = 0;
    while (i < floats.len && i < directions.len && i < clears.len) {
        calc.addFloat(floats[i].width, directions[i], clears[i]);
        i += 1;
    }
    return calc.result();
}
