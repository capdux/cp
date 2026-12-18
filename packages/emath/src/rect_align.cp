// packages/emath/src/rect_align.cp — Relative alignment of a child Rect against a parent Rect (emath::RectAlign)
import { Vec2 } from "./vec2.cp";
import { Pos2 } from "./pos2.cp";
import { Rect } from "./rect.cp";
import { Align, Align2 } from "./align.cp";

/// Pair of pivot alignment and anchor position returned by `RectAlign.pivotPos`.
pub struct PivotPos {
    pub pivot: Align2,
    pub pos: Pos2,
}

/// Describes how a child `Rect` (e.g., a popup or tooltip) should be aligned relative to a parent `Rect`.
/// Matches `emath::RectAlign`.
pub struct RectAlign {
    /// Anchor point on the parent rectangle.
    pub parent: Align2 = Align2.LEFT_BOTTOM,
    /// Anchor point on the child rectangle that snaps to `parent`.
    pub child: Align2 = Align2.LEFT_TOP,

    pub const TOP_START: RectAlign = RectAlign{ .parent = Align2.LEFT_TOP, .child = Align2.LEFT_BOTTOM };
    pub const TOP: RectAlign = RectAlign{ .parent = Align2.CENTER_TOP, .child = Align2.CENTER_BOTTOM };
    pub const TOP_END: RectAlign = RectAlign{ .parent = Align2.RIGHT_TOP, .child = Align2.RIGHT_BOTTOM };

    pub const RIGHT_START: RectAlign = RectAlign{ .parent = Align2.RIGHT_TOP, .child = Align2.LEFT_TOP };
    pub const RIGHT: RectAlign = RectAlign{ .parent = Align2.RIGHT_CENTER, .child = Align2.LEFT_CENTER };
    pub const RIGHT_END: RectAlign = RectAlign{ .parent = Align2.RIGHT_BOTTOM, .child = Align2.LEFT_BOTTOM };

    pub const BOTTOM_START: RectAlign = RectAlign{ .parent = Align2.LEFT_BOTTOM, .child = Align2.LEFT_TOP };
    pub const BOTTOM: RectAlign = RectAlign{ .parent = Align2.CENTER_BOTTOM, .child = Align2.CENTER_TOP };
    pub const BOTTOM_END: RectAlign = RectAlign{ .parent = Align2.RIGHT_BOTTOM, .child = Align2.RIGHT_TOP };

    pub const LEFT_START: RectAlign = RectAlign{ .parent = Align2.LEFT_TOP, .child = Align2.RIGHT_TOP };
    pub const LEFT: RectAlign = RectAlign{ .parent = Align2.LEFT_CENTER, .child = Align2.RIGHT_CENTER };
    pub const LEFT_END: RectAlign = RectAlign{ .parent = Align2.LEFT_BOTTOM, .child = Align2.RIGHT_BOTTOM };

    pub static fn init(parent_a: Align2, child_a: Align2): RectAlign {
        return RectAlign{ .parent = parent_a, .child = child_a };
    }

    pub fn eq(other: RectAlign): bool {
        return _.parent.eq(other.parent) and _.child.eq(other.child);
    }

    /// Flip both parent and child anchors horizontally and vertically.
    pub fn flip(): RectAlign {
        return RectAlign{
            .parent = _.parent.flip(),
            .child = _.child.flip(),
        };
    }

    /// Flip horizontally.
    pub fn flipX(): RectAlign {
        return RectAlign{
            .parent = _.parent.flipX(),
            .child = _.child.flipX(),
        };
    }

    /// Flip vertically.
    pub fn flipY(): RectAlign {
        return RectAlign{
            .parent = _.parent.flipY(),
            .child = _.child.flipY(),
        };
    }

    /// Compute the gap offset direction vector pointing away from the parent edge.
    pub fn gapDirection(): Vec2 {
        const px = _.parent.x_align.toSign();
        const py = _.parent.y_align.toSign();
        const cx = _.child.x_align.toSign();
        const cy = _.child.y_align.toSign();
        const dx: f32 = if (px != cx) (px - cx) * 0.5 else 0.0;
        const dy: f32 = if (py != cy) (py - cy) * 0.5 else 0.0;
        return Vec2{ .x = dx, .y = dy };
    }

    /// Position a child rectangle of `child_size` relative to `parent_rect` with spacing `gap`.
    pub fn alignRect(parent_rect: Rect, child_size: Vec2, gap: f32): Rect {
        const anchor_pt = _.parent.posInRect(parent_rect);
        const offset = _.gapDirection().scale(gap);
        const shifted = anchor_pt.addVec(offset);
        return _.child.anchorSize(shifted, child_size);
    }

    /// Compute a list of fallback alignments if the primary alignment overflows `bounds`,
    /// returning the first alignment that fits (or the primary alignment if none fits completely).
    pub fn findBestRect(
        parent_rect: Rect,
        child_size: Vec2,
        gap: f32,
        bounds: Rect,
    ): Rect {
        const candidates: [4]RectAlign = [
            _,
            _.flipY(),
            _.flipX(),
            _.flip(),
        ];
        let i: usize = 0;
        while (i < 4) {
            const rect = candidates[i].alignRect(parent_rect, child_size, gap);
            if (bounds.containsRect(rect)) {
                return rect;
            }
            i += 1;
        }
        // Fallback: clamp primary rect inside bounds
        const primary = _.alignRect(parent_rect, child_size, gap);
        let min_x = primary.min.x;
        let min_y = primary.min.y;
        if (min_x + child_size.x > bounds.max.x) min_x = bounds.max.x - child_size.x;
        if (min_y + child_size.y > bounds.max.y) min_y = bounds.max.y - child_size.y;
        if (min_x < bounds.min.x) min_x = bounds.min.x;
        if (min_y < bounds.min.y) min_y = bounds.min.y;
        return Rect.fromMinSize(Pos2{ .x = min_x, .y = min_y }, child_size);
    }

    /// True if child is placed symmetrically around `parent` (e.g. `TOP`, `BOTTOM`, `LEFT`, `RIGHT`).
    pub fn isCentered(): bool {
        return (_.parent.x_align == .Center and _.child.x_align == .Center) or
            (_.parent.y_align == .Center and _.child.y_align == .Center);
    }

    /// The 12 most common menu positions as an array, for use with `RectAlign.findBestAlign`.
    pub const MENU_ALIGNS: [12]RectAlign = [12]RectAlign{
        RectAlign.BOTTOM_START,
        RectAlign.BOTTOM_END,
        RectAlign.TOP_START,
        RectAlign.TOP_END,
        RectAlign.RIGHT_END,
        RectAlign.RIGHT_START,
        RectAlign.LEFT_END,
        RectAlign.LEFT_START,
        RectAlign.TOP,
        RectAlign.RIGHT,
        RectAlign.BOTTOM,
        RectAlign.LEFT,
    };

    /// Getter for parent alignment (`RectAlign::parent`).
    pub fn parentAlign(): Align2 {
        return _.parent;
    }

    /// Getter for child alignment (`RectAlign::child`).
    pub fn childAlign(): Align2 {
        return _.child;
    }

    /// Convert an `Align2` to a `RectAlign`, positioning the child rect inside the parent (`RectAlign::from_align2`).
    pub static fn fromAlign2(a: Align2): RectAlign {
        return RectAlign{ .parent = a, .child = a };
    }

    /// Center of the child rect aligned to a corner/edge of the parent rect (`RectAlign::over_corner`).
    pub static fn overCorner(a: Align2): RectAlign {
        return RectAlign{ .parent = a, .child = Align2.CENTER_CENTER };
    }

    /// Position the child rect outside the parent rect (`RectAlign::outside`).
    pub static fn outside(a: Align2): RectAlign {
        return RectAlign{ .parent = a, .child = a.flipped() };
    }

    /// Sign vector `(-1, 0, +1)` used as a gap offset keeping edges aligned (`RectAlign::gap_vector`).
    pub fn gapVector(): Vec2 {
        let gap = _.child.toSign().neg();
        if (_.eq(RectAlign.TOP_START) or _.eq(RectAlign.TOP_END) or
            _.eq(RectAlign.BOTTOM_START) or _.eq(RectAlign.BOTTOM_END))
        {
            gap.x = 0.0;
        } else if (_.eq(RectAlign.LEFT_START) or _.eq(RectAlign.LEFT_END) or
            _.eq(RectAlign.RIGHT_START) or _.eq(RectAlign.RIGHT_END))
        {
            gap.y = 0.0;
        }
        return gap;
    }

    /// Calculate the anchor point for the child rect given `parent_rect` and `gap` (`RectAlign::anchor`).
    pub fn anchor(parent_rect: Rect, gap: f32): Pos2 {
        const pos = _.parent.posInRect(parent_rect);
        const offset = _.gapVector().scale(gap);
        return pos.addVec(offset);
    }

    /// Return `(child_pivot, anchor_pos)` for positioning a popup/area (`RectAlign::pivot_pos`).
    pub fn pivotPos(parent_rect: Rect, gap: f32): PivotPos {
        return PivotPos{
            .pivot = _.child,
            .pos = _.anchor(parent_rect, gap),
        };
    }

    /// Upstream alias for `flipX()`.
    pub fn flippedX(): RectAlign {
        return _.flipX();
    }

    /// Upstream alias for `flipY()`.
    pub fn flippedY(): RectAlign {
        return _.flipY();
    }

    /// Upstream alias for `flip()`.
    pub fn flipped(): RectAlign {
        return _.flip();
    }

    /// The 3 alternative `RectAlign`s flipped across X, Y, and both axes (`RectAlign::symmetries`).
    pub fn symmetries(): [3]RectAlign {
        return [_.flippedX(), _.flippedY(), _.flipped()];
    }

    /// Look for the first `RectAlign` in `values_to_try` that fits inside `content_rect`.
    /// Returns the first element if none fits, or `null` if `values_to_try` is empty
    /// (`RectAlign::find_best_align`).
    pub static fn findBestAlign(
        values_to_try: []const RectAlign,
        content_rect: Rect,
        parent_rect: Rect,
        gap: f32,
        expected_size: Vec2,
    ): RectAlign? {
        if (values_to_try.len == 0) return null;
        let i: usize = 0;
        while (i < values_to_try.len) {
            const cand = values_to_try[i];
            const suggested = cand.alignRect(parent_rect, expected_size, gap);
            if (content_rect.containsRect(suggested)) {
                return cand;
            }
            i += 1;
        }
        return values_to_try[0];
    }

    /// Return the human-readable name for the 12 standard menu alignments, or `"CUSTOM"`.
    pub fn name(): []const u8 {
        if (_.eq(RectAlign.TOP_START)) return "TOP_START";
        if (_.eq(RectAlign.TOP)) return "TOP";
        if (_.eq(RectAlign.TOP_END)) return "TOP_END";
        if (_.eq(RectAlign.RIGHT_START)) return "RIGHT_START";
        if (_.eq(RectAlign.RIGHT)) return "RIGHT";
        if (_.eq(RectAlign.RIGHT_END)) return "RIGHT_END";
        if (_.eq(RectAlign.BOTTOM_START)) return "BOTTOM_START";
        if (_.eq(RectAlign.BOTTOM)) return "BOTTOM";
        if (_.eq(RectAlign.BOTTOM_END)) return "BOTTOM_END";
        if (_.eq(RectAlign.LEFT_START)) return "LEFT_START";
        if (_.eq(RectAlign.LEFT)) return "LEFT";
        if (_.eq(RectAlign.LEFT_END)) return "LEFT_END";
        return "CUSTOM";
    }
}
