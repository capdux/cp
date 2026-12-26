// Source: Absorbed from /data/dev/capsurf/vendor/taffy/src/compute/block.rs | Synced: 2026-12-03
// Pure CP CSS Block layout algorithm (1:1 port of upstream Taffy block.rs):
// - Full CollapsibleMarginSet (positive/negative, parent-child top/bottom, empty-block self-collapse, BFC blocking, min-height blocking)
// - Full BlockFormattingContext / BlockContext & FloatContext integration (left/right floats, clearance, BFC slot avoidance, adjoining-strut forced clearance, float containment)
// - Full TextAlign (Auto/LegacyLeft/LegacyRight/LegacyCenter in LTR & RTL), justify-self, align-content, and relative inset
// - Full scrollable overflow tracking and OOF absolute children delegation via oof.cp
// Computes the CSS block layout algorithm in the case that the block container being laid out contains only block-level boxes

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
    Position,
    Direction,
    Overflow,
    BoxSizing,
    TextAlign,
    AlignItems,
    AlignSelf,
    AlignContent,
    Float,
    FloatDirection,
    Clear,
    WritingMode,
    Style,
    resolveRectLp,
    resolveRectLpa,
} from "./style.cp";
import {
    NodeId,
    RunMode,
    SizingMode,
    CollapsibleMarginSet,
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
    FIT_TOLERANCE,
    FloatInsets,
    ContentSlot,
    BfcSlot,
    FloatContext,
    FloatIntrinsicWidthCalculator,
} from "./float.cp";
import {
    AxisStaticEdge,
    AxisStaticPosition,
    OofCandidate,
    OofPositioningArea,
    layoutOofChildren,
} from "./oof.cp";

/// Compute the block-axis offset that `align-content` applies to the in-flow content of a block
/// container, given the free space between the container's content box and its content.
/// The entire stack of in-flow content is treated as a single alignment subject.
// Compute the block-axis offset that `align-content` applies to the in-flow content of a block
// container, given the free space between the container's content box and its content.
//
// The entire stack of in-flow content is treated as a single alignment subject, so the
// distribution keywords (`space-*`, `stretch`) invoke their single-subject fallbacks. This is
// used both by block layout and by inline formatting contexts (line boxes) which are laid out
// externally to Taffy.
pub fn computeBlockAlignContentOffset(align_content: AlignContent, free_space: f32): f32 {
    switch (align_content) {
        .Start, .FlexStart, .Stretch, .SpaceBetween, .Baseline => return 0.0,
        .Center, .SpaceAround, .SpaceEvenly => return free_space * 0.5,
        .End, .FlexEnd, .LastBaseline => return free_space,
    }
}

/// A mark of how many floats a Block Formatting Context held when it was taken.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FloatMark {
    // The number of left floats
    left: usize = 0;
    // The number of right floats
    right: usize = 0;
}

/// Context for positioning Block and Float boxes within a Block Formatting Context.
pub struct BlockFormattingContext {
    // The float positioning context that handles positioning floats within this Block Formatting Context
    float_context: FloatContext;

    // Create a new `BlockFormattingContext` with the specified width constraint
    static fn init(allocator: std.mem.Allocator): BlockFormattingContext {
        return BlockFormattingContext{
            float_context: FloatContext.initWithAllocator(allocator),
        };
    }

    fn deinit(*_) {
        _.float_context.deinit();
    }

    /// Create an initial root BlockContext for this BlockFormattingContext.
    // Create an initial `BlockContext` for this `BlockFormattingContext`
    fn rootBlockContext(): BlockContext {
        return BlockContext{
            y_offset: 0.0,
            insets: FloatInsets.zero(),
            content_box_insets: FloatInsets.zero(),
            float_content_contribution: -std.math.inf(f32),
            is_root: true,
            adjoining_float_left: false,
            adjoining_float_right: false,
            has_top_adjoining_floats: false,
            top_adjoining_left: false,
            top_adjoining_right: false,
        };
    }
}

/// Adjoining float flags pair (left, right).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
// Whether a float has been placed (on each side) whose position adjoins the current
// margin-collapse strut of this block (i.e. whose final position can still be moved by
// margins that collapse into that strut). Such floats force clearance on cleared elements
// whose margins adjoin the same strut.
pub struct AdjoiningFloats {
    left: bool = false;
    right: bool = false;
}

/// Context for each individual Block within a Block Formatting Context.
// Context for each individual Block within a Block Formatting Context
//
// Contains a mutable reference to the BlockFormattingContext + block-specific data
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BlockContext {
    // The y-offset of the border-top of the block node, relative to the to the border-top of the
    // root node of the Block Formatting Context it belongs to.
    y_offset: f32 = 0.0;
    // The x-inset of the border-box in from each side of the block node, relative to the root node of the Block Formatting Context it belongs to.
    insets: FloatInsets = FloatInsets.zero();
    // The x-insets of the content box
    content_box_insets: FloatInsets = FloatInsets.zero();
    // The height that floats take up in the element (`f32::NEG_INFINITY` if the element's
    // subtree does not contain any floats)
    // Returns the height that descendent floats consume (always 0.0 when the float feature is disabled)
    float_content_contribution: f32 = 0.0;
    // Whether the node is the root of the Block Formatting Context is belongs to.
    is_root: bool = false;
    adjoining_float_left: bool = false;
    adjoining_float_right: bool = false;
    has_top_adjoining_floats: bool = false;
    // The value of `adjoining_floats` frozen at the first point at which in-flow content was
    // committed within this block (resolving the position of the block's top margin strut).
    // `None` if no in-flow content has been committed yet.
    top_adjoining_left: bool = false;
    top_adjoining_right: bool = false;

    /// Create a sub-BlockContext for a child block node in the same BFC.
    // Create a sub-`BlockContext` for a child block node
    fn subContext(additional_y_offset: f32, child_insets: FloatInsets): BlockContext {
        const combined = _.insets.add(child_insets);
        return BlockContext{
            y_offset: _.y_offset + additional_y_offset,
            insets: combined,
            content_box_insets: combined,
            float_content_contribution: -std.math.inf(f32),
            is_root: false,
            // Floats adjoining the parent's current strut also adjoin this block's top strut
            // (if this block's top margin collapses with its first child's, which is checked separately)
            adjoining_float_left: _.adjoining_float_left,
            adjoining_float_right: _.adjoining_float_right,
            has_top_adjoining_floats: false,
            top_adjoining_left: false,
            top_adjoining_right: false,
        };
    }

    // Returns whether this block is the root block of it's Block Formatting Context
    fn isBfcRoot(): bool {
        return _.is_root;
    }

    // Set the width of the overall Block Formatting Context. This is used to resolve positions
    // that are relative to the right of the context such as right-floated boxes.
    //
    // Sub-blocks within a Block Formatting Context should use the `Self::sub_context` method to create
    // a sub-`BlockContext` with `insets` instead.
    fn setWidth(bfc: *BlockFormattingContext, available_width: f32) {
        bfc.float_context.setWidth(available_width);
    }

    // Set the x-axis content-box insets of the `BlockContext`. These are the difference between the border-box
    // and the content-box of the box (padding + border + scrollbar_gutter).
    fn applyContentBoxInset(*_, content_box_x_insets: FloatInsets) {
        _.content_box_insets = _.insets.add(content_box_x_insets);
    }

    // Whether the float context contains any floats
    fn hasFloats(bfc: *BlockFormattingContext): bool {
        return bfc.float_context.hasFloats();
    }

    // Whether the float context contains any floats that extend to or below min_y
    fn hasActiveFloats(bfc: *BlockFormattingContext, min_y: f32): bool {
        return bfc.float_context.hasActiveFloats(min_y + _.y_offset);
    }

    // Position a floated box with the context. `id` identifies the box in [`Self::floats_placed_since`].
    fn placeFloatedBox(
        *_,
        // A mutable reference to the root BlockFormatttingContext that this BlockContext belongs to
        bfc: *BlockFormattingContext,
        id: u64,
        floated_box: Size<f32>,
        min_y: f32,
        direction: FloatDirection,
        clear: Clear,
        adjoins_unresolved_strut: bool
    ): Point<f32> {
        if (adjoins_unresolved_strut) {
            if (direction == .Left) {
                _.adjoining_float_left = true;
            } else {
                _.adjoining_float_right = true;
            }
        }
        let pos = bfc.float_context.placeFloatedBox(
            id,
            floated_box,
            min_y + _.y_offset,
            _.content_box_insets,
            direction,
            clear
        );
        pos.y -= _.y_offset;
        pos.x -= _.insets.left;
        _.float_content_contribution = f32Max(_.float_content_contribution, pos.y + floated_box.height);
        return pos;
    }

    // A mark of the floats placed in the Block Formatting Context so far, for [`Self::floats_placed_since`]
    fn floatMark(bfc: *BlockFormattingContext): FloatMark {
        // The id and position of each floated box placed since `mark` was taken: left floats in the
        // order they were placed, then right floats. Positions are relative to this block, as
        // returned by [`Self::place_floated_box`].
        return FloatMark{
            left: bfc.float_context.leftFloats().len,
            right: bfc.float_context.rightFloats().len,
        };
    }

    // Search a space suitable for laying out non-floated content of the given height into
    fn findContentSlot(
        // A mutable reference to the root BlockFormatttingContext that this BlockContext belongs to
        bfc: *BlockFormattingContext,
        min_y: f32,
        height: f32,
        clear: Clear,
        after: usize?
    ): ContentSlot {
        let slot = bfc.float_context.findContentSlot(
            min_y + _.y_offset,
            height,
            _.content_box_insets,
            clear,
            after
        );
        slot.y -= _.y_offset;
        slot.x -= _.insets.left;
        return slot;
    }

    // Search for a space suitable for laying out a box that establishes an independent
    // formatting context (whose border box must not overlap floats)
    fn findBfcSlot(
        // A mutable reference to the root BlockFormatttingContext that this BlockContext belongs to
        bfc: *BlockFormattingContext,
        min_y: f32,
        min_height: f32,
        margins: FloatInsets,
        direction: Direction,
        clear: Clear,
        after: usize?
    ): BfcSlot {
        let slot = bfc.float_context.findBfcSlot(
            min_y + _.y_offset,
            min_height,
            _.content_box_insets,
            margins,
            direction,
            clear,
            after
        );
        slot.y -= _.y_offset;
        slot.x -= _.insets.left;
        return slot;
    }

    // Get the bottom of lowest relevant float for the specific clear property
    fn clearedThreshold(bfc: *BlockFormattingContext, clear: Clear): f32? {
        if (ct := bfc.float_context.clearedThreshold(clear)) {
            return ct - _.y_offset;
        }
        return null;
    }

    // Whether a float that is adjoining the current margin-collapse strut has been placed
    // on the side(s) relevant to the passed clear property
    fn hasAdjoiningFloat(clear: Clear): bool {
        switch (clear) {
            .Left => return _.adjoining_float_left,
            .Right => return _.adjoining_float_right,
            .Both => return _.adjoining_float_left || _.adjoining_float_right,
            .None => return false,
        }
    }

    // Merge adjoining float flags propagated from a child block into this block's flags
    fn mergeAdjoiningFloats(*_, flags: AdjoiningFloats) {
        _.adjoining_float_left = _.adjoining_float_left || flags.left;
        _.adjoining_float_right = _.adjoining_float_right || flags.right;
    }

    // Record that in-flow content has been committed within this block, resolving the position of
    // the current margin-collapse strut. Floats placed before this point no longer adjoin the
    // current strut. The flags for the block's top strut are frozen at the first commit.
    fn commitStrut(*_) {
        if (!_.has_top_adjoining_floats) {
            _.has_top_adjoining_floats = true;
            _.top_adjoining_left = _.adjoining_float_left;
            _.top_adjoining_right = _.adjoining_float_right;
        }
        _.adjoining_float_left = false;
        _.adjoining_float_right = false;
    }

    // The adjoining float flags for this block's top margin strut: floats placed while the
    // position of the block's top strut was still unresolved
    fn topAdjoiningFloats(): AdjoiningFloats {
        if (_.has_top_adjoining_floats) {
            return AdjoiningFloats{ left: _.top_adjoining_left, right: _.top_adjoining_right };
        }
        return AdjoiningFloats{ left: _.adjoining_float_left, right: _.adjoining_float_right };
    }

    // Update the height that descendent floats consume with the height that floats consume
    // within a particular child (`child_contribution` is relative to this block's border-top)
    fn addChildFloatedContentHeightContribution(*_, child_contribution: f32) {
        _.float_content_contribution = f32Max(_.float_content_contribution, child_contribution);
    }

    // Returns the height that descendent floats consume
    fn floatedContentHeightContribution(): f32 {
        return _.float_content_contribution;
    }
}

/// Per-child data accumulated and modified over the course of block layout.
// Per-child data that is accumulated and modified over the course of the layout algorithm
struct BlockItem {
    // The identifier for the associated node
    node_id: NodeId = 0;
    // The "source order" of the item. This is the index of the item within the children iterator,
    // and controls the order in which the nodes are placed
    order: u32 = 0;
    // Items that are tables don't have stretch sizing applied to them
    is_table: bool = false;
    // Whether the child is a non-independent block or inline node
    is_in_same_bfc: bool = false;
    // The `float` style of the node
    float: Float = .None;
    // The `clear` style of the node
    clear: Clear = .None;

    // The base size of this item
    size: Size<f32?> = Size<f32?>{ width: null, height: null };
    // The minimum allowable size of this item
    min_size: Size<f32?> = Size<f32?>{ width: null, height: null };
    // The maximum allowable size of this item
    max_size: Size<f32?> = Size<f32?>{ width: null, height: null };

    // The overflow style of the item
    overflow: Point<Overflow> = Point<Overflow>{ x: .Visible, y: .Visible };
    // The width of the item's scrollbars (if it has scrollbars)
    scrollbar_width: f32 = 0.0;

    // The position style of the item
    position: Position = .Relative;
    // The `direction` style of the item (used to resolve `self-start`/`self-end`)
    direction: Direction = .Ltr;
    // The `align-self` style of the item (used to derive the static position of out-of-flow items)
    align_self: AlignSelf = .Auto;
    // The `justify-self` style of the item (used to align in-flow items and to derive the static position of
    // out-of-flow items)
    justify_self: AlignSelf = .Auto;
    // The margin of this item
    padding: Rect<f32> = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    // The margin of this item
    border: Rect<f32> = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    // The sum of padding and border for this item
    padding_border_sum: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };

    // The computed border box size of this item
    computed_size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    // The computed "static position" of this item. The static position is the position
    // taking into account padding, border, margins, and scrollbar_gutters but not inset
    static_position: Point<f32> = Point<f32>{ x: 0.0, y: 0.0 };
    // Whether margins can be collapsed through this item
    can_be_collapsed_through: bool = false;
    has_final_layout: bool = false;
    // Pending layout for in-flow non-floated items. Held back from `set_unrounded_layout` so the
    // post-loop `align-content` pass in `compute_inner` can shift `location.y` before commit.
    final_layout: Layout = Layout.zero();
}

/// Scrollable overflow bounding rectangle in container coordinates.
struct OverflowRect {
    left: f32 = 0.0;
    right: f32 = 0.0;
    top: f32 = 0.0;
    bottom: f32 = 0.0;

    static fn zero(): OverflowRect {
        return OverflowRect{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    }

    fn unionRect(other: OverflowRect): OverflowRect {
        return OverflowRect{
            left: f32Min(_.left, other.left),
            right: f32Max(_.right, other.right),
            top: f32Min(_.top, other.top),
            bottom: f32Max(_.bottom, other.bottom),
        };
    }

    fn unionBox(x: f32, y: f32, w: f32, h: f32): OverflowRect {
        return OverflowRect{
            left: f32Min(_.left, x),
            right: f32Max(_.right, x + w),
            top: f32Min(_.top, y),
            bottom: f32Max(_.bottom, y + h),
        };
    }
}

struct InFlowLayoutResult {
    overflow_rect: OverflowRect;
    content_height: f32;
    max_child_outer_width: f32;
    first_child_top_margin: CollapsibleMarginSet;
    last_child_bottom_margin: CollapsibleMarginSet;
    first_baseline: f32?;
    last_baseline: f32?;
    first_baseline_x: f32?;
    last_baseline_x: f32?;
}

fn clampOptVal(val: f32?, lo: f32?, hi: f32?): f32? {
    if (v := val) {
        return f32Clamp(v, lo, hi);
    }
    return null;
}

fn styleEstablishesBfc(style: Style): bool {
    return style.overflow.x.establishesBfc()
        || style.overflow.y.establishesBfc()
        || style.align_content != null
        || style.position == .Absolute;
}

// Compute the offset applied to a box by its `inset` if it is `position: relative` (CSS2.2 9.4.3).
//
// Percentages resolve against the containing block's content box (`parent_size`); a percentage
// that cannot be resolved behaves as `auto`. If both insets in an axis are non-auto, `top` wins
// over `bottom`, and `left` wins over `right` in LTR (`right` over `left` in RTL).
fn resolveRelativeOffset(
    style: Style,
    parent_w: f32?,
    parent_h: f32?,
    direction: Direction
): Point<f32> {
    if (style.position != .Relative) {
        return Point<f32>{ x: 0.0, y: 0.0 };
    }
    const ins_l = style.inset.left.resolve(parent_w);
    const ins_r = style.inset.right.resolve(parent_w);
    const ins_t = style.inset.top.resolve(parent_h);
    const ins_b = style.inset.bottom.resolve(parent_h);

    let dx: f32 = 0.0;
    if (direction == .Rtl) {
        if (ir := ins_r) {
            dx = -ir;
        } else if (il := ins_l) {
            dx = il;
        }
    } else {
        if (il := ins_l) {
            dx = il;
        } else if (ir := ins_r) {
            dx = -ir;
        }
    }

    let dy: f32 = 0.0;
    if (it := ins_t) {
        dy = it;
    } else if (ib := ins_b) {
        dy = -ib;
    }

    return Point<f32>{ x: dx, y: dy };
}

// Create a `Vec` of `BlockItem` structs where each item in the `Vec` represents a child of the current node
fn generateItemList(
    store: *TaffyStore,
    node_id: NodeId,
    inner_w: f32?,
    inner_h: f32?
): std.ArrayList(BlockItem) {
    let items: std.ArrayList(BlockItem) = .empty;
    const child_count = store.nodes[node_id as usize].children_len;
    let i: usize = 0;
    let order_idx: u32 = 0;
    while (i < child_count) {
        const cid = store.nodes[node_id as usize].children[i];
        const cstyle = store.getStyle(cid);
        if (cstyle.display == .None) {
            i += 1;
            continue;
        }

        const cpad = resolveRectLp(cstyle.padding, inner_w);
        const cborder = resolveRectLp(cstyle.border, inner_w);
        const cpb_w = rectHorizontalSum(cpad) + rectHorizontalSum(cborder);
        const cpb_h = rectVerticalSum(cpad) + rectVerticalSum(cborder);

        const cexp = resolveNodeExplicitSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmin = resolveNodeMinSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const raw_cmax = resolveNodeMaxSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmax = applyAspectRatioToSize(raw_cmax, cstyle.aspect_ratio, cpb_w, cpb_h, cstyle.box_sizing);

        const is_block = cstyle.display == .Block;
        const is_table = cstyle.display == .Table;
        const is_not_floated = cstyle.float == .None;
        const is_in_same_bfc = is_block
            && !is_table
            && cstyle.position != .Absolute
            && is_not_floated
            && !cstyle.overflow.x.establishesBfc()
            && !cstyle.overflow.y.establishesBfc()
            && cstyle.align_content == null;

        items.append(store.allocator, BlockItem{
            node_id: cid,
            order: order_idx,
            is_table: is_table,
            is_in_same_bfc: is_in_same_bfc,
            float: cstyle.float,
            clear: cstyle.clear,
            size: cexp,
            min_size: cmin,
            max_size: cmax,
            overflow: cstyle.overflow,
            // The contain style of the item
            scrollbar_width: cstyle.scrollbar_width,
            position: cstyle.position,
            direction: cstyle.direction,
            align_self: cstyle.align_self,
            justify_self: cstyle.justify_self,
            padding: cpad,
            border: cborder,
            // Fields to be computed later (for now we initialise with dummy values)
            padding_border_sum: Size<f32>{ width: cpb_w, height: cpb_h },
        }) catch {};

        order_idx += 1;
        i += 1;
    }
    return items;
}

/// Compute content-based container width when width is unknown (integrates FloatIntrinsicWidthCalculator).
// Compute the content-based width in the case that the width of the container is not known
fn determineContentBasedContainerWidth(
    store: *TaffyStore,
    items: []const BlockItem,
    available_width: AvailableSpace,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): f32 {
    let max_child_width: f32 = 0.0;
    let float_calc = FloatIntrinsicWidthCalculator.init(available_width);
    const avail_w_opt = available_width.intoOption();

    let i: usize = 0;
    while (i < items.len) {
        const item = items[i];
        if (item.position == .Absolute) {
            i += 1;
            continue;
        }
        const cstyle = store.getStyle(item.node_id);
        const known_w = clampOptVal(item.size.width, item.min_size.width, item.max_size.width);
        const known_h = clampOptVal(item.size.height, item.min_size.height, item.max_size.height);
        const cmargin = resolveRectLpa(cstyle.margin, avail_w_opt);
        const x_margin_sum = cmargin.left + cmargin.right;

        let width: f32 = 0.0;
        if (kw := known_w) {
            width = kw;
        } else {
            let item_avail_w = available_width;
            if (aw := avail_w_opt) {
                item_avail_w = AvailableSpace.definite(f32Max(0.0, aw - x_margin_sum));
            }
            const minput = LayoutInput{
                run_mode: .ComputeSize,
                sizing_mode: .InherentSize,
                known_width: null,
                known_height: known_h,
                parent_width: null,
                parent_height: null,
                // For compressible replaced items, the cap on their min-content contribution from a
                // percentage `width` or `max-width` resolved against zero
                // <https://drafts.csswg.org/css-sizing-3/#replaced-percentage-min-contribution>
                avail_width: item_avail_w,
                // The cap is the item's min-content contribution, so its fit-content contribution is
                // min(max-content, max(cap, available))
                avail_height: AvailableSpace.minContent(),
                vertical_margins_collapsible_start: item.is_in_same_bfc,
                // Must match the value passed when laying the item out (see `Cache`)
                vertical_margins_collapsible_end: item.is_in_same_bfc,
            };
            const mout = compute_child(store, item.node_id, minput);
            width = mout.size.width;
        }

        const outer_w = f32Max(width, item.padding_border_sum.width) + x_margin_sum;
        if (fdir := item.float.floatDirection()) {
            float_calc.addFloat(outer_w, fdir, item.clear);
            i += 1;
            continue;
        }
        max_child_width = f32Max(max_child_width, outer_w);
        i += 1;
    }

    return f32Max(max_child_width, float_calc.result());
}

// Resolve the known dimensions an in-flow block-level item is laid out with
fn resolveItemKnownDimensions(
    item: BlockItem,
    stretch_width: f32,
    is_stretch: bool
): Size<f32?> {
    // Unless stretched, tables and compressible replaced elements resolve their own width
    // <https://www.w3.org/TR/CSS22/visudet.html#block-replaced-width>
    if (item.is_table && !is_stretch) {
        // Compressible replaced items resolve an auto width to their intrinsic size rather than
        // being stretch-sized <https://www.w3.org/TR/CSS22/visudet.html#block-replaced-width>
        return Size<f32?>{ width: null, height: null };
    }
    // The automatic width of a block-level box whose `justify-self` is neither `normal` nor `stretch`
    // is equivalent to `fit-content` rather than `stretch`
    // Items with a sizing keyword width (min-content, max-content, fit-content,
    // fit-content(...), stretch) resolve their width either directly or by measuring
    // the item under the corresponding available space constraint
    // Must match the value passed when laying the item out (see `Cache`)
    const base_w = item.size.width orelse stretch_width;
    const clamped_w = f32Max(item.padding_border_sum.width, f32Clamp(base_w, item.min_size.width, item.max_size.width));
    const clamped_h = clampOptVal(item.size.height, item.min_size.height, item.max_size.height);
    return Size<f32?>{ width: clamped_w, height: clamped_h };
}

// Compute each child's final size and position
fn performFinalLayoutOnInFlowChildren(
    store: *TaffyStore,
    run_mode: RunMode,
    items_list: *std.ArrayList(BlockItem),
    container_outer_width: f32,
    container_percentage_resolution_height: f32?,
    content_box_inset: Rect<f32>,
    resolved_content_box_inset: Rect<f32>,
    resolved_border: Rect<f32>,
    resolved_padding: Rect<f32>,
    text_align: TextAlign,
    justify_items: AlignItems?,
    direction: Direction,
    own_margins_collapse_start: bool,
    own_margins_collapse_end: bool,
    bfc: *BlockFormattingContext,
    block_ctx: *BlockContext,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): InFlowLayoutResult {
    let items = items_list.items;
    // Resolve container_inner_width for sizing child nodes using initial content_box_inset
    const container_inner_width = f32Max(0.0, container_outer_width - rectHorizontalSum(resolved_content_box_inset));
    let inner_pct_h: f32? = null;
    if (cph := container_percentage_resolution_height) {
        inner_pct_h = f32Max(0.0, cph - rectVerticalSum(resolved_content_box_inset));
    }

    // TODO: handle nested blocks with different widths
    if (block_ctx.isBfcRoot()) {
        block_ctx.setWidth(bfc, container_outer_width);
        block_ctx.applyContentBoxInset(FloatInsets.new(
            resolved_content_box_inset.left,
            resolved_content_box_inset.right
        ));
    }

    // If this block's top margin does not collapse with its children's then the position of its
    // top margin strut is resolved relative to it, and floats adjoining ancestor struts do not
    // adjoin this block's strut.
    if (!own_margins_collapse_start) {
        block_ctx.commitStrut();
    }

    let inflow_overflow = OverflowRect.zero();
    let committed_y_offset: f32 = resolved_content_box_inset.top;
    let y_offset_for_absolute: f32 = resolved_content_box_inset.top;
    let first_child_top_margin = CollapsibleMarginSet.zero();
    let active_margin_set = CollapsibleMarginSet.zero();
    let is_collapsing_with_first = true;
    let first_baseline: f32? = null;
    let last_baseline: f32? = null;
    let first_fallback_baseline: f32? = null;
    let last_fallback_baseline: f32? = null;
    let first_baseline_x: f32? = null;
    let last_baseline_x: f32? = null;
    // Whether the active margin set contains the margins of a self-collapsing element with
    // clearance. Such margins collapse with the margins of following siblings but the resulting
    // margin does not collapse with the bottom margin of the parent block.
    let active_margin_set_has_clearance = false;
    let max_child_outer_width: f32 = 0.0;
    let has_active_floats = block_ctx.hasActiveFloats(bfc, committed_y_offset);

    let i: usize = 0;
    while (i < items.len) {
        if (items[i].position == .Absolute) {
            const abs_x = if (direction == .Rtl)
                (container_outer_width - resolved_content_box_inset.right)
            else
                resolved_content_box_inset.left;
            items[i].static_position = Point<f32>{ x: abs_x, y: y_offset_for_absolute };
            i += 1;
            continue;
        }

        const cid = items[i].node_id;
        const cstyle = store.getStyle(cid);

        const m_left_opt = cstyle.margin.left.resolve(container_inner_width);
        const m_right_opt = cstyle.margin.right.resolve(container_inner_width);
        const m_top_opt = cstyle.margin.top.resolve(container_inner_width);
        const m_bottom_opt = cstyle.margin.bottom.resolve(container_inner_width);

        const non_auto_margin = Rect<f32>{
            left: m_left_opt orelse 0.0,
            right: m_right_opt orelse 0.0,
            top: m_top_opt orelse 0.0,
            bottom: m_bottom_opt orelse 0.0,
        };
        const non_auto_x_margin_sum = non_auto_margin.left + non_auto_margin.right;
        const scrollbar_size = resolveScrollbarGutter(cstyle);

        // --- Branch A: Floated child ---
        // CSS2 §9.5 Floats: size floated child shrink-to-fit (if auto width) within the containing
        // block width, place it via FloatContext.placeFloatedBox respecting clearance and margins,
        // and record adjoining floats for CSS2 §9.5.2 clearance propagation.
        // Handle floated boxes
        if (float_dir := items[i].float.floatDirection()) {
            has_active_floats = true;

            // A float with `width: auto` is shrink-to-fit (fit-content) sized: the available
            // space clamped between its min-content and max-content sizes.
            const float_avail_w = f32Max(0.0, container_inner_width - non_auto_x_margin_sum);
            const finput = LayoutInput{
                run_mode: run_mode,
                sizing_mode: .InherentSize,
                known_width: clampOptVal(items[i].size.width, items[i].min_size.width, items[i].max_size.width),
                known_height: clampOptVal(items[i].size.height, items[i].min_size.height, items[i].max_size.height),
                parent_width: container_inner_width,
                parent_height: inner_pct_h,
                avail_width: AvailableSpace.definite(float_avail_w),
                avail_height: AvailableSpace.maxContent(),
                vertical_margins_collapsible_start: false,
                vertical_margins_collapsible_end: false,
            };
            const flayout = compute_child(store, cid, finput);
            const margin_box = Size<f32>{
                width: flayout.size.width + non_auto_x_margin_sum,
                height: flayout.size.height + non_auto_margin.top + non_auto_margin.bottom,
            };
            // The margins of a float never collapse
            max_child_outer_width = f32Max(max_child_outer_width, margin_box.width);

            // Floats that occur between collapsing margins are positioned as if they had an otherwise
            // empty anonymous block parent taking part in the flow, so the pending collapsible margins
            // contribute to the float's minimum y position (unless those margins collapse with the
            // container's own top margin, in which case they are applied outside the container).
            //
            // In the latter case the position of the float is not fully resolved: margins contributed
            // by later siblings can still collapse into the strut and move the container (and float).
            // Such floats force clearance on cleared elements whose margins adjoin the same strut.
            const adjoins_unresolved_strut = is_collapsing_with_first && own_margins_collapse_start;
            const y_for_float = if (adjoins_unresolved_strut)
                committed_y_offset
            else
                (committed_y_offset + active_margin_set.resolve());

            let floc = block_ctx.placeFloatedBox(
                bfc,
                cid as u64,
                margin_box,
                y_for_float,
                float_dir,
                items[i].clear,
                adjoins_unresolved_strut
            );
            // Ensure that content that appears after a float does not get positioned before/above the float
            //
            // FIXME: this isn't quite right, because a second float at the same location
            // shouldn't cause content to push down to it's level
            // committed_y_offset = committed_y_offset.max(location.y);
            // y_offset_for_absolute = y_offset_for_absolute.max(location.y);
            floc.x += non_auto_margin.left;
            floc.y += non_auto_margin.top;

            const f_rel = resolveRelativeOffset(cstyle, container_inner_width, inner_pct_h, direction);
            floc.x += f_rel.x;
            floc.y += f_rel.y;

            items[i].computed_size = flayout.size;
            items[i].can_be_collapsed_through = true;
            items[i].has_final_layout = true;
            items[i].final_layout = Layout{
                order: items[i].order,
                location: floc,
                size: flayout.size,
                content_size: flayout.content_size,
                scrollbar_size: scrollbar_size,
                border: items[i].border,
                padding: items[i].padding,
                margin: non_auto_margin,
            };

            const contrib_x = floc.x - resolved_content_box_inset.left + resolved_padding.left;
            const contrib_y = floc.y - resolved_border.top;
            inflow_overflow = inflow_overflow.unionBox(
                contrib_x,
                contrib_y,
                f32Max(flayout.size.width, flayout.content_size.width),
                f32Max(flayout.size.height, flayout.content_size.height)
            );

            i += 1;
            continue;
        }

        // --- Branch B: Non-floated in-flow child ---
        // CSS2 §9.4.1 / §8.3.1 Normal flow block formatting: resolve clearance, find BFC float-
        // avoidance slot if child establishes a new BFC, lay out child, collapse top/bottom
        // margins, apply horizontal alignment (auto margins / justify-self / text-align), and
        // apply relative positioning offset.
        const is_stretch = items[i].justify_self == .Stretch
            // Handle non-floated boxes
            // `justify-self` on an in-flow block-level box (css-align-3 §6.1.1). `None` takes the
            // container's `justify-items`, and `normal` lays the box out according to the default
            // block layout rules. `stretch` does too: the default rules already stretch an
            // auto-width box, so it only differs from `normal` for tables and replaced boxes, which
            // would otherwise resolve their own width.
            // The (resolved) `justify-self` if it is neither `normal` nor `stretch`
            || (items[i].justify_self == .Auto && justify_items != null && justify_items.? == .Stretch);

        let y_margin_offset: f32 = 0.0;
        let item_avoids_floats = false;
        let item_pushed_below_float = false;
        let stretch_width: f32 = f32Max(0.0, container_inner_width - non_auto_x_margin_sum);
        let float_avoiding_pos = Point<f32>{ x: 0.0, y: 0.0 };
        let float_avoiding_width: f32 = 0.0;

        if (!items[i].is_in_same_bfc) {
            // Set y_margin_offset (different bfc child)
            if (!is_collapsing_with_first || !own_margins_collapse_start) {
                y_margin_offset = active_margin_set.collapseWithMargin(non_auto_margin.top).resolve();
            }
            const min_y = committed_y_offset + y_margin_offset;

            // In addition to the running flag, check the float context directly:
            // floats placed by the subtree of a preceding in-flow sibling (in the same
            // BFC) are not reflected in the flag
            if (has_active_floats || block_ctx.hasActiveFloats(bfc, min_y)) {
                const x_margins = FloatInsets.new(non_auto_margin.left, non_auto_margin.right);
                // An auto width resolves to at least the negation of the margin sum
                // (so that the margin box width is non-negative, per CSS2 §10.3.3)
                const min_auto_width = -non_auto_x_margin_sum;
                // Find the highest slot (at or below `min_y`) with enough horizontal space
                // for the item's border box, which must not overlap any float
                // The item's height isn't known until it is laid out, so only its styled
                // (minimum) height is checked against floats below its top edge
                let item_min_h: f32 = items[i].padding_border_sum.height;
                if (sh := clampOptVal(items[i].size.height, items[i].min_size.height, items[i].max_size.height)) {
                    item_min_h = f32Max(item_min_h, sh);
                } else if (mh := items[i].min_size.height) {
                    item_min_h = f32Max(item_min_h, mh);
                }

                let slot_seg: usize? = null;
                let chosen_slot = BfcSlot{};
                while (true) {
                    const slot = block_ctx.findBfcSlot(
                        bfc,
                        min_y,
                        item_min_h,
                        x_margins,
                        direction,
                        items[i].clear,
                        slot_seg
                    );
                    if (seg_id := slot.segment_id) {
                        const auto_w = f32Max(f32Max(slot.stretch_width, min_auto_width), 0.0);
                        const cand_w = f32Clamp(items[i].size.width orelse auto_w, items[i].min_size.width, items[i].max_size.width);
                        if (cand_w <= slot.border_width + FIT_TOLERANCE) {
                            chosen_slot = slot;
                            break;
                        }
                        slot_seg = seg_id;
                    } else {
                        chosen_slot = slot;
                        break;
                    }
                }

                // If the item had to move down to avoid floats then it "separates from the
                // float": similarly to clearance, its top margin no longer collapses with
                // the parent's margins.
                if (chosen_slot.y > min_y) {
                    item_pushed_below_float = true;
                }
                has_active_floats = chosen_slot.segment_id != null;
                item_avoids_floats = true;
                stretch_width = f32Max(f32Max(chosen_slot.stretch_width, min_auto_width), 0.0);
                float_avoiding_pos = Point<f32>{ x: chosen_slot.x, y: chosen_slot.y };
                float_avoiding_width = chosen_slot.border_width;
            } else {
                stretch_width = f32Max(0.0, container_inner_width - non_auto_x_margin_sum);
                float_avoiding_pos = Point<f32>{ x: resolved_content_box_inset.left, y: min_y };
                float_avoiding_width = container_inner_width;
            }
        }

        // The inputs to lay the item out with, given the stretch width available to it
        const item_known = resolveItemKnownDimensions(items[i], stretch_width, is_stretch);
        const cinput = LayoutInput{
            run_mode: run_mode,
            sizing_mode: .InherentSize,
            known_width: item_known.width,
            known_height: item_known.height,
            parent_width: container_inner_width,
            parent_height: inner_pct_h,
            // Vertical available space in block flow is indefinite, NOT a min-content
            // constraint: MaxContent is taffy's representation of "indefinite".
            // Passing MinContent here made every descendant grid believe it was being
            // sized under a min-content constraint, in which the maximize-tracks step
            // has zero free space — so auto rows containing only scroll-container
            // items (overflow != visible, automatic minimum size = 0) collapsed to
            // zero height. Browsers size such rows to the item's content.
            avail_width: AvailableSpace.definite(stretch_width),
            avail_height: AvailableSpace.maxContent(),
            vertical_margins_collapsible_start: items[i].is_in_same_bfc,
            vertical_margins_collapsible_end: items[i].is_in_same_bfc,
        };

        const clear_threshold = block_ctx.clearedThreshold(bfc, items[i].clear);
        const clear_pos = clear_threshold orelse -std.math.inf(f32);
        // The height consumed by floats within a same-BFC child, relative to the child's
        // border-top. Added to the parent's contribution once the child's position is known.
        let child_float_contribution: f32 = -std.math.inf(f32);

        let item_out = LayoutOutput.zero();
        if (items[i].is_in_same_bfc) {
            // Replaced elements may not have a known width (they are sized by their
            // measure function rather than stretch-sized)
            const est_w = f32Max(item_known.width orelse stretch_width, items[i].padding_border_sum.width);
            // TODO: account for auto margins
            const inset_l = non_auto_margin.left + content_box_inset.left;
            const inset_r = container_outer_width - est_w - inset_l;
            const sub_insets = FloatInsets.new(inset_l, inset_r);

            // Compute child layout. The child's position is estimated from its top margin collapsed with
            // the preceding margins (the child's own collapsed-through margins are not yet known).
            const est_y = committed_y_offset + active_margin_set.collapseWithMargin(non_auto_margin.top).resolve();
            // A float establishes a new block formatting context: its margins do not
            // collapse with the margins of its children
            let child_ctx = block_ctx.subContext(f32Max(est_y, clear_pos), sub_insets);

            if (store.nodes[cid as usize].children_len > 0) {
                item_out = computeBlockLayoutWithCtx(store, cid, cinput, compute_child, bfc, *child_ctx);
            } else {
                item_out = compute_child(store, cid, cinput);
            }

            // Extract float contribution from child block context
            child_float_contribution = child_ctx.floatedContentHeightContribution();
            // Floats placed while the position of the child's top margin strut was unresolved
            // also adjoin this block's current strut
            block_ctx.mergeAdjoiningFloats(child_ctx.topAdjoiningFloats());
        } else {
            item_out = compute_child(store, cid, cinput);
        }

        const final_size = item_out.size;
        const top_margin_set = item_out.top_margin.collapseWithMargin(non_auto_margin.top);
        const bottom_margin_set = item_out.bottom_margin.collapseWithMargin(non_auto_margin.bottom);

        // Expand horizontal auto margins
        // Expand auto margins to fill available space
        // Note: Vertical auto-margins for relatively positioned block items simply resolve to 0.
        // See: https://www.w3.org/TR/CSS21/visudet.html#abs-non-replaced-width
        const free_x_for_margin = f32Max(0.0, stretch_width - final_size.width);
        let auto_margin_count: f32 = 0.0;
        if (m_left_opt == null) {
            auto_margin_count += 1.0;
        }
        if (m_right_opt == null) {
            auto_margin_count += 1.0;
        }
        const auto_margin_size: f32 = if (auto_margin_count > 0.0) (free_x_for_margin / auto_margin_count) else 0.0;

        let resolved_margin = Rect<f32>{
            left: m_left_opt orelse auto_margin_size,
            right: m_right_opt orelse auto_margin_size,
            top: non_auto_margin.top,
            bottom: non_auto_margin.bottom,
        };
        max_child_outer_width = f32Max(max_child_outer_width, final_size.width + non_auto_x_margin_sum);

        // A relatively positioned float is placed as a float first, then offset by its
        // inset. The offset does not affect the placement of other content (CSS 2.2 9.4.3).
        // Resolve item inset
        const inset_offset = resolveRelativeOffset(cstyle, container_inner_width, inner_pct_h, direction);

        // Set y_margin_offset (same bfc child)
        if (items[i].is_in_same_bfc && (!is_collapsing_with_first || !own_margins_collapse_start)) {
            y_margin_offset = active_margin_set.collapseWithSet(top_margin_set).resolve();
        }

        // Compute CSS2.2 §9.5.2 clearance for same-BFC items
        // Compute clearance (CSS2.2 9.5.2). Clearance is introduced if the hypothetical position of the
        // item's top border edge (the position it would have with normal margin collapsing) is not past
        // the bottom of the relevant floats. When clearance is introduced the item's border edge is
        // placed at `max(float bottom, hypothetical position)`.
        let has_clearance = false;
        if (items[i].is_in_same_bfc) {
            if (threshold := clear_threshold) {
                // The hypothetical position always includes the item's collapsed top margin set, even
                // when those margins collapse with the container's own top margin (and are thus applied
                // outside the container): in that case they still move the container (and hence the item)
                // relative to the floats.
                const hypothetical_y = committed_y_offset + active_margin_set.collapseWithSet(top_margin_set).resolve();
                // Clearance is forced (regardless of the hypothetical position) if a relevant float is
                // adjoining the margin-collapse strut that the item's top margin would collapse into:
                // if the margins were allowed to collapse they would pull the float down with the item,
                // so clearance is inserted to separate the two, placing the item just below the float.
                const forced_clearance = block_ctx.hasAdjoiningFloat(items[i].clear);
                if (forced_clearance || hypothetical_y < threshold) {
                    has_clearance = true;
                    // Clearance stops the item's top margin collapsing with preceding margins. If those
                    // preceding margins collapse with the container's own top margin they are applied
                    // outside the container (moving it down), so the item's cleared position within the
                    // container must be reduced by that amount to keep its absolute position correct.
                    const escaped_margin: f32 = if (is_collapsing_with_first && own_margins_collapse_start)
                        active_margin_set.resolve()
                    else
                        0.0;
                    y_margin_offset = threshold - committed_y_offset - escaped_margin;
                }
            }
        }

        items[i].computed_size = final_size;
        items[i].can_be_collapsed_through = item_out.margins_can_collapse_through && !has_clearance;

        let loc_x: f32 = 0.0;
        let loc_y: f32 = 0.0;
        if (items[i].is_in_same_bfc) {
            const uncleared_y = committed_y_offset + active_margin_set.resolve();
            items[i].static_position = Point<f32>{
                x: if (direction == .Rtl)
                    (container_outer_width - resolved_content_box_inset.right - final_size.width)
                else
                    resolved_content_box_inset.left,
                y: f32Max(uncleared_y, clear_pos),
            };
            loc_x = if (direction == .Rtl)
                (container_outer_width - resolved_content_box_inset.right - final_size.width - resolved_margin.right + inset_offset.x)
            else
                (resolved_content_box_inset.left + inset_offset.x + resolved_margin.left);
            loc_y = committed_y_offset + y_margin_offset + inset_offset.y;
        } else {
            // TODO: handle inset and margins
            items[i].static_position = Point<f32>{
                x: if (direction == .Rtl)
                    (float_avoiding_pos.x + float_avoiding_width - final_size.width)
                else
                    float_avoiding_pos.x,
                y: float_avoiding_pos.y,
            };
            // The final offset of this item
            // Convert the margin-box location returned by float placement into a border-box location
            // for the output Layout
            // When the item avoids floats, its non-auto margins are already accounted for in the
            // slot's border-box position/width (margins may overlap floats), so only the auto
            // portion of the resolved margin is added here.
            // Used auto margins include float-avoidance offsets, unlike the alignment margins above.
            const extra_ml = if (item_avoids_floats) (resolved_margin.left - non_auto_margin.left) else resolved_margin.left;
            // TODO: handle inset and margins
            const extra_mr = if (item_avoids_floats) (resolved_margin.right - non_auto_margin.right) else resolved_margin.right;
            loc_x = if (direction == .Rtl)
                (float_avoiding_pos.x + float_avoiding_width - final_size.width - extra_mr + inset_offset.x)
            else
                (float_avoiding_pos.x + extra_ml + inset_offset.x);
            loc_y = float_avoiding_pos.y + inset_offset.y;
        }

        // Floats within the child are positioned relative to the child's border-top, so the
        // child's (margin-collapsed) position, rather than its relative offset, is added.
        if (items[i].is_in_same_bfc) {
            block_ctx.addChildFloatedContentHeightContribution(loc_y - inset_offset.y + child_float_contribution);
        }

        // Apply horizontal alignment (justify-self takes precedence over legacy text-align; auto margins override both)
        // Apply alignment. `justify-self` aligns the item's margin box within its alignment
        // container and takes precedence over legacy `text-align`, but auto margins (which have
        // already absorbed the free space) take precedence over `justify-self`.
        const has_auto_x_margin = m_left_opt == null || m_right_opt == null;
        const item_outer_w = final_size.width + resolved_margin.left + resolved_margin.right;
        const eff_justify = items[i].justify_self;
        const has_non_stretch_justify = (eff_justify != .Auto && eff_justify != .Stretch)
            || (eff_justify == .Auto && justify_items != null && justify_items.? != .Stretch);

        if (has_non_stretch_justify && !has_auto_x_margin) {
            // The alignment container is the containing block, except that a BFC-establishing
            // box placed next to a float aligns within the space left over by the float (in
            // which case the slot is already inset by the item's margins).
            const container_start = if (item_avoids_floats)
                (float_avoiding_pos.x - resolved_margin.left)
            else
                resolved_content_box_inset.left;
            const align_free_x = if (item_avoids_floats)
                (float_avoiding_width - final_size.width)
            else
                (container_inner_width - item_outer_w);

            let is_center = false;
            let is_end = false;
            if (eff_justify == .Center || (eff_justify == .Auto && justify_items != null && justify_items.? == .Center)) {
                is_center = true;
            } else if (eff_justify == .End || eff_justify == .FlexEnd
                || (eff_justify == .Auto && justify_items != null && (justify_items.? == .End || justify_items.? == .FlexEnd))) {
                is_end = true;
            }

            let align_off: f32 = 0.0;
            if (is_center) {
                align_off = align_free_x * 0.5;
            } else if (is_end != (direction == .Rtl)) {
                align_off = align_free_x;
            }
            loc_x = container_start + resolved_margin.left + inset_offset.x + align_off;
        } else if (!has_non_stretch_justify && !has_auto_x_margin && item_outer_w < container_inner_width) {
            const free_x = container_inner_width - item_outer_w;
            // Do nothing
            // Do nothing. Left aligned by default.
            // Do nothing. Right aligned by default.
            switch (text_align) {
                .Auto => {}
                .LegacyLeft => {
                    if (direction == .Rtl) {
                        loc_x -= free_x;
                    }
                }
                .LegacyRight => {
                    if (direction == .Ltr) {
                        loc_x += free_x;
                    }
                }
                .LegacyCenter => {
                    if (direction == .Ltr) {
                        loc_x += free_x * 0.5;
                    } else {
                        loc_x -= free_x * 0.5;
                    }
                }
            }
        }

        // First & last baseline propagation (CSS Box Alignment §9.3 / CSS 2.1 §10.8.1):
        // Prefer in-flow children with a real baseline (skipping empty blocks with null baseline);
        // only fall back to synthesized child bottom edges when no child provides a real baseline.
        {
            const child_y = loc_y - inset_offset.y;
            if (!items[i].overflow.y.isScrollContainer() && item_out.first_baseline_y != null) {
                const fb = item_out.first_baseline_y.?;
                const lb = item_out.last_baseline_y orelse fb;
                if (first_baseline == null) {
                    first_baseline = child_y + fb;
                }
                last_baseline = child_y + lb;
            } else {
                const synth_bl = child_y + final_size.height;
                if (first_fallback_baseline == null) {
                    first_fallback_baseline = synth_bl;
                }
                last_fallback_baseline = synth_bl;
            }

            if (!items[i].overflow.x.isScrollContainer()) {
                if (fbx := item_out.first_baseline_x) {
                    const bx_pos = (loc_x - inset_offset.x) + fbx;
                    if (first_baseline_x == null) {
                        first_baseline_x = bx_pos;
                    }
                    const lbx_pos = (loc_x - inset_offset.x) + (item_out.last_baseline_x orelse fbx);
                    last_baseline_x = lbx_pos;
                }
            }
        }

        // Used auto margins include float-avoidance offsets
        if (item_avoids_floats) {
            if (m_left_opt == null) {
                resolved_margin.left += float_avoiding_pos.x - resolved_content_box_inset.left;
            }
            if (m_right_opt == null) {
                resolved_margin.right += container_outer_width
                    - resolved_content_box_inset.right
                    - float_avoiding_pos.x
                    - float_avoiding_width;
            }
        }

        items[i].has_final_layout = true;
        // println!("BLOCK FLOATED BOX ({:?}) {:?}", item.node_id, float_direction);
        // println!("w:{} h:{} x:{}, y:{}", margin_box.width, margin_box.height, location.x, location.y);
        // Deferred to the post-loop pass in `compute_inner` (like in-flow items) so that
        // `align-content` can shift `location.y` before the layout is committed.
        // Defer `set_unrounded_layout` to the post-loop pass in `compute_inner` so that
        // `align-content` can shift `location.y` before the layout is committed to the tree.
        items[i].final_layout = Layout{
            order: items[i].order,
            location: Point<f32>{ x: loc_x, y: loc_y },
            size: final_size,
            content_size: item_out.content_size,
            scrollbar_size: scrollbar_size,
            border: items[i].border,
            padding: items[i].padding,
            margin: resolved_margin,
        };

        // Accumulate scrollable overflow contribution
        // TODO: Should the overflow of floated boxes count as "inflow_overflow_rect"
        // or should it be counted separately?
        const contrib_x = loc_x - resolved_content_box_inset.left + resolved_padding.left;
        const contrib_y = loc_y - resolved_border.top;
        inflow_overflow = inflow_overflow.unionBox(
            contrib_x,
            contrib_y,
            f32Max(final_size.width, item_out.content_size.width),
            f32Max(final_size.height, item_out.content_size.height)
        );

        // Update first_child_top_margin
        if (is_collapsing_with_first && item_pushed_below_float) {
            // The item's top margin "separated from the float" and must not
            // propagate to the parent
            is_collapsing_with_first = false;
        }
        if (is_collapsing_with_first && has_clearance) {
            is_collapsing_with_first = false;
        } else if (is_collapsing_with_first) {
            if (items[i].can_be_collapsed_through) {
                first_child_top_margin = first_child_top_margin
                    .collapseWithSet(top_margin_set)
                    .collapseWithSet(bottom_margin_set);
            } else {
                first_child_top_margin = first_child_top_margin.collapseWithSet(top_margin_set);
                is_collapsing_with_first = false;
            }
        }

        // Update active_margin_set & committed_y_offset
        // Update active_collapsible_margin_set
        if (items[i].can_be_collapsed_through) {
            active_margin_set = active_margin_set
                .collapseWithSet(top_margin_set)
                .collapseWithSet(bottom_margin_set);
            y_offset_for_absolute = committed_y_offset + final_size.height + y_margin_offset;
        } else {
            committed_y_offset = (loc_y - inset_offset.y) + final_size.height;
            // A self-collapsing item with clearance is not collapsed through (its margins do not collapse
            // with margins of preceding siblings), but its top and bottom margins still collapse with each
            // other and with the margins of following siblings.
            if (has_clearance && item_out.margins_can_collapse_through) {
                // The element's border edge stays at the cleared position, but its collapsed margin
                // extends below it: the border edge sits `top margin` inside the collapsed margin, so
                // following content is offset by `collapsed margin - top margin` from the border edge.
                committed_y_offset -= top_margin_set.resolve();
                active_margin_set = top_margin_set.collapseWithSet(bottom_margin_set);
                active_margin_set_has_clearance = true;
            } else {
                active_margin_set = bottom_margin_set;
                active_margin_set_has_clearance = false;
            }
            y_offset_for_absolute = committed_y_offset + active_margin_set.resolve();
            // Committing in-flow content resolves the position of the current margin-collapse strut,
            // so floats placed before this point no longer force clearance
            block_ctx.commitStrut();
        }

        i += 1;
    }

    // The margins of a self-collapsing element with clearance do not collapse with the bottom
    // margin of the parent block: they extend the parent's content height instead of escaping it
    const last_child_bottom_margin = if (active_margin_set_has_clearance)
        CollapsibleMarginSet.zero()
    else
        active_margin_set;

    let bottom_y_margin_offset: f32 = 0.0;
    if (active_margin_set_has_clearance) {
        bottom_y_margin_offset = active_margin_set.resolve();
    } else if (own_margins_collapse_end || (is_collapsing_with_first && own_margins_collapse_start)) {
        bottom_y_margin_offset = 0.0;
    } else {
        bottom_y_margin_offset = last_child_bottom_margin.resolve();
    }

    committed_y_offset += resolved_content_box_inset.bottom + bottom_y_margin_offset;
    const content_height = f32Max(0.0, committed_y_offset);

    return InFlowLayoutResult{
        overflow_rect: inflow_overflow,
        content_height: content_height,
        max_child_outer_width: max_child_outer_width,
        first_child_top_margin: first_child_top_margin,
        last_child_bottom_margin: last_child_bottom_margin,
        first_baseline: first_baseline orelse first_fallback_baseline,
        last_baseline: last_baseline orelse last_fallback_baseline,
        first_baseline_x: first_baseline_x,
        last_baseline_x: last_baseline_x,
    };
}

struct VerticalPlacedRecord {
    item_idx: usize = 0;
    is_float: bool = false;
    inline_pos: f32 = 0.0;
    block_pos: f32 = 0.0;
    size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    content_size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    scrollbar_size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    margin: Rect<f32> = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    rel_offset: Point<f32> = Point<f32>{ x: 0.0, y: 0.0 };
    first_baseline_x: f32? = null;
    last_baseline_x: f32? = null;
    first_baseline_y: f32? = null;
    last_baseline_y: f32? = null;
}

/// Compute content-based inline size (physical height) for a vertical writing-mode block container
/// when its height is auto (mirrors `determineContentBasedContainerWidth` along the physical Y axis).
fn determineVerticalContentBasedHeight(
    store: *TaffyStore,
    items: []const BlockItem,
    available_height: AvailableSpace,
    known_inner_w: f32?,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): f32 {
    let max_child_height: f32 = 0.0;
    let float_calc = FloatIntrinsicWidthCalculator.init(available_height);
    const avail_h_opt = available_height.intoOption();
    const margin_basis = known_inner_w orelse avail_h_opt;

    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        const item = items[i];
        if (item.position == .Absolute) {
            continue;
        }
        const cstyle = store.getStyle(item.node_id);
        const known_w = clampOptVal(item.size.width, item.min_size.width, item.max_size.width);
        const known_h = clampOptVal(item.size.height, item.min_size.height, item.max_size.height);
        const cmargin = resolveRectLpa(cstyle.margin, margin_basis);
        const y_margin_sum = cmargin.top + cmargin.bottom;

        let height: f32 = 0.0;
        if (kh := known_h) {
            height = kh;
        } else {
            let item_avail_h = available_height;
            if (ah := avail_h_opt) {
                item_avail_h = AvailableSpace.definite(f32Max(0.0, ah - y_margin_sum));
            }
            const item_avail_w = if (kw := known_inner_w) AvailableSpace.definite(kw) else AvailableSpace.maxContent();
            const minput = LayoutInput{
                run_mode: .ComputeSize,
                sizing_mode: .InherentSize,
                known_width: known_w,
                known_height: null,
                parent_width: known_inner_w,
                parent_height: avail_h_opt,
                avail_width: item_avail_w,
                avail_height: item_avail_h,
                vertical_margins_collapsible_start: false,
                vertical_margins_collapsible_end: false,
            };
            const mout = compute_child(store, item.node_id, minput);
            height = mout.size.height;
        }

        const outer_h = f32Max(height, item.padding_border_sum.height) + y_margin_sum;
        if (fdir := item.float.floatDirection()) {
            float_calc.addFloat(outer_h, fdir, item.clear);
            continue;
        }
        max_child_height = f32Max(max_child_height, outer_h);
    }

    return f32Max(max_child_height, float_calc.result());
}

/// CSS Writing Modes 3 §7.5 & CSS 2.2 §9.5 vertical writing-mode (`vertical-lr` / `vertical-rl`)
/// block layout with full vertical float placement, clearance, BFC slot avoidance, and baseline propagation.
///
/// Axis mapping:
/// - Inline axis = physical Y (`float: left` -> top/line-left, `float: right` -> bottom/line-right)
/// - Block progression axis = physical X (`vertical-lr`: left-to-right; `vertical-rl`: right-to-left)
fn computeVerticalBlockLayout(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    const style = store.getStyle(node_id);
    const is_vrl = style.writing_mode == .VerticalRl;
    const direction = style.direction;
    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    const scrollbar = resolveScrollbarGutter(style);
    const scrollbar_gutter = if (direction == .Rtl)
        Rect<f32>{ left: scrollbar.width, right: 0.0, top: 0.0, bottom: scrollbar.height }
    else
        Rect<f32>{ left: 0.0, right: scrollbar.width, top: 0.0, bottom: scrollbar.height };

    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);
    const content_box_inset = Rect<f32>{
        left: padding.left + border.left + scrollbar_gutter.left,
        right: padding.right + border.right + scrollbar_gutter.right,
        top: padding.top + border.top + scrollbar_gutter.top,
        bottom: padding.bottom + border.bottom + scrollbar_gutter.bottom,
    };
    const inset_w = rectHorizontalSum(content_box_inset);
    const inset_h = rectVerticalSum(content_box_inset);

    let exp_s = Size<f32?>{ width: null, height: null };
    let min_s = Size<f32?>{ width: null, height: null };
    let max_s = Size<f32?>{ width: null, height: null };
    let aspect_ratio: f32? = null;
    if (input.sizing_mode == .InherentSize) {
        aspect_ratio = style.aspect_ratio;
        exp_s = resolveNodeExplicitSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        min_s = resolveNodeMinSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        const raw_max = resolveNodeMaxSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        max_s = applyAspectRatioToSize(raw_max, aspect_ratio, pb_w, pb_h, style.box_sizing);
    }

    let min_max_def_w: f32? = null;
    if (mn := min_s.width) {
        if (mx := max_s.width) {
            if (mx <= mn) min_max_def_w = mn;
        }
    }
    let min_max_def_h: f32? = null;
    if (mn := min_s.height) {
        if (mx := max_s.height) {
            if (mx <= mn) min_max_def_h = mn;
        }
    }

    const clamped_exp_w = clampOptVal(exp_s.width, min_s.width, max_s.width);
    const clamped_exp_h = clampOptVal(exp_s.height, min_s.height, max_s.height);
    let known_w: f32? = input.known_width orelse (min_max_def_w orelse clamped_exp_w);
    let known_h: f32? = input.known_height orelse (min_max_def_h orelse clamped_exp_h);

    const derived_ar = applyAspectRatioToSize(
        Size<f32?>{ width: known_w, height: known_h },
        aspect_ratio,
        pb_w,
        pb_h,
        style.box_sizing
    );
    if (known_w == null) known_w = clampOptVal(derived_ar.width, min_s.width, max_s.width);
    if (known_h == null) known_h = clampOptVal(derived_ar.height, min_s.height, max_s.height);
    if (kw := known_w) known_w = f32Max(pb_w, kw);
    if (kh := known_h) known_h = f32Max(pb_h, kh);

    if (input.run_mode == .ComputeSize) {
        if (kw := known_w) {
            if (kh := known_h) {
                return LayoutOutput.fromSize(kw, kh);
            }
        }
    }

    let container_content_w: f32? = null;
    if (kw := known_w) {
        container_content_w = f32Max(0.0, kw - inset_w);
    }
    let container_content_h: f32? = null;
    if (kh := known_h) {
        container_content_h = f32Max(0.0, kh - inset_h);
    }

    let items = generateItemList(store, node_id, container_content_w, container_content_h);
    defer items.deinit(store.allocator);

    // Determine container outer height (inline axis size in vertical writing mode)
    let container_outer_height: f32 = 0.0;
    if (kh := known_h) {
        container_outer_height = kh;
    } else {
        let child_avail_h = input.avail_height;
        if (ah := input.avail_height.intoOption()) {
            child_avail_h = AvailableSpace.definite(f32Max(0.0, ah - inset_h));
        }
        const intrinsic_h = determineVerticalContentBasedHeight(
            store,
            items.items,
            child_avail_h,
            container_content_w,
            compute_child
        ) + inset_h;
        container_outer_height = f32Max(pb_h, f32Clamp(intrinsic_h, min_s.height, max_s.height));
    }

    const container_inner_h = f32Max(0.0, container_outer_height - inset_h);
    const pct_res_w = input.parent_width orelse (known_w orelse 0.0);
    const resolved_padding = resolveRectLp(style.padding, pct_res_w);
    const resolved_border = resolveRectLp(style.border, pct_res_w);
    const resolved_content_box_inset = Rect<f32>{
        left: resolved_padding.left + resolved_border.left + scrollbar_gutter.left,
        right: resolved_padding.right + resolved_border.right + scrollbar_gutter.right,
        top: resolved_padding.top + resolved_border.top + scrollbar_gutter.top,
        bottom: resolved_padding.bottom + resolved_border.bottom + scrollbar_gutter.bottom,
    };

    // Local vertical FloatContext: FloatContext.x = inline (physical Y), FloatContext.y = block (physical X progression)
    let vfc = FloatContext.initWithAllocator(store.allocator);
    defer vfc.deinit();
    vfc.setWidth(container_inner_h);

    let records = ManagedVec<VerticalPlacedRecord>.init(store.allocator);
    defer records.deinit();

    let committed_block_offset: f32 = 0.0;
    let max_block_extent: f32 = 0.0;
    let max_inline_extent: f32 = container_inner_h;

    let i: usize = 0;
    while (i < items.items.len) : (i += 1) {
        if (items.items[i].position == .Absolute) {
            items.items[i].static_position = Point<f32>{
                x: committed_block_offset,
                y: resolved_content_box_inset.top,
            };
            continue;
        }

        const cid = items.items[i].node_id;
        const cstyle = store.getStyle(cid);
        const margin_basis = container_content_w orelse container_inner_h;

        const m_left_opt = cstyle.margin.left.resolve(margin_basis);
        const m_right_opt = cstyle.margin.right.resolve(margin_basis);
        const m_top_opt = cstyle.margin.top.resolve(margin_basis);
        const m_bottom_opt = cstyle.margin.bottom.resolve(margin_basis);

        const non_auto_margin = Rect<f32>{
            left: m_left_opt orelse 0.0,
            right: m_right_opt orelse 0.0,
            top: m_top_opt orelse 0.0,
            bottom: m_bottom_opt orelse 0.0,
        };
        const non_auto_x_margin_sum = non_auto_margin.left + non_auto_margin.right;
        const non_auto_y_margin_sum = non_auto_margin.top + non_auto_margin.bottom;
        const scrollbar_size = resolveScrollbarGutter(cstyle);
        const rel_off = resolveRelativeOffset(cstyle, container_content_w, container_inner_h, direction);

        // --- Branch A: Floated child along vertical inline axis (physical Y) ---
        if (float_dir := items.items[i].float.floatDirection()) {
            const float_avail_h = f32Max(0.0, container_inner_h - non_auto_y_margin_sum);
            const float_avail_w = if (cw := container_content_w)
                AvailableSpace.definite(f32Max(0.0, cw - non_auto_x_margin_sum))
            else
                AvailableSpace.maxContent();
            const finput = LayoutInput{
                run_mode: input.run_mode,
                sizing_mode: .InherentSize,
                known_width: clampOptVal(items.items[i].size.width, items.items[i].min_size.width, items.items[i].max_size.width),
                known_height: clampOptVal(items.items[i].size.height, items.items[i].min_size.height, items.items[i].max_size.height),
                parent_width: container_content_w,
                parent_height: container_inner_h,
                avail_width: float_avail_w,
                avail_height: AvailableSpace.definite(float_avail_h),
                vertical_margins_collapsible_start: false,
                vertical_margins_collapsible_end: false,
            };
            const flayout = compute_child(store, cid, finput);
            const margin_box_w = flayout.size.width + non_auto_x_margin_sum;
            const margin_box_h = flayout.size.height + non_auto_y_margin_sum;
            // Transposed into FloatContext: inline size (height) -> width, block size (width) -> height
            const logical_box = Size<f32>{ width: margin_box_h, height: margin_box_w };

            const floc = vfc.placeFloatedBox(
                cid as u64,
                logical_box,
                committed_block_offset,
                FloatInsets.zero(),
                float_dir,
                items.items[i].clear
            );

            max_block_extent = f32Max(max_block_extent, floc.y + margin_box_w);
            max_inline_extent = f32Max(max_inline_extent, floc.x + margin_box_h);

            records.push(VerticalPlacedRecord{
                item_idx: i,
                is_float: true,
                inline_pos: floc.x,
                block_pos: floc.y,
                size: flayout.size,
                content_size: flayout.content_size,
                scrollbar_size: scrollbar_size,
                margin: non_auto_margin,
                rel_offset: rel_off,
                first_baseline_x: flayout.first_baseline_x,
                last_baseline_x: flayout.last_baseline_x,
                first_baseline_y: flayout.first_baseline_y,
                last_baseline_y: flayout.last_baseline_y,
            }) catch {};
            continue;
        }

        // --- Branch B: Non-floated in-flow child advancing along physical X ---
        const block_m_start = if (is_vrl) non_auto_margin.right else non_auto_margin.left;
        const block_m_end = if (is_vrl) non_auto_margin.left else non_auto_margin.right;

        let item_block_start = committed_block_offset;
        if (items.items[i].clear != .None) {
            if (ct := vfc.clearedThreshold(items.items[i].clear)) {
                if (ct > item_block_start + block_m_start) {
                    item_block_start = ct - block_m_start;
                }
            }
        }
        const min_block = item_block_start + block_m_start;

        let inline_slot_start: f32 = 0.0;
        let inline_stretch_h: f32 = f32Max(0.0, container_inner_h - non_auto_y_margin_sum);
        let item_avoids_floats = false;
        let final_block_pos = item_block_start;

        if (!items.items[i].is_in_same_bfc && vfc.hasActiveFloats(min_block)) {
            const y_margins = FloatInsets.new(non_auto_margin.top, non_auto_margin.bottom);
            const min_auto_h = -non_auto_y_margin_sum;
            let item_min_block_w: f32 = items.items[i].padding_border_sum.width;
            if (sw := clampOptVal(items.items[i].size.width, items.items[i].min_size.width, items.items[i].max_size.width)) {
                item_min_block_w = f32Max(item_min_block_w, sw);
            } else if (mw := items.items[i].min_size.width) {
                item_min_block_w = f32Max(item_min_block_w, mw);
            }

            let slot_seg: usize? = null;
            let chosen_slot = BfcSlot{};
            while (true) {
                const slot = vfc.findBfcSlot(
                    min_block,
                    item_min_block_w,
                    FloatInsets.zero(),
                    y_margins,
                    .Ltr,
                    items.items[i].clear,
                    slot_seg
                );
                if (seg_id := slot.segment_id) {
                    const auto_h = f32Max(f32Max(slot.stretch_width, min_auto_h), 0.0);
                    const cand_h = f32Clamp(items.items[i].size.height orelse auto_h, items.items[i].min_size.height, items.items[i].max_size.height);
                    if (cand_h <= slot.border_width + FIT_TOLERANCE) {
                        chosen_slot = slot;
                        break;
                    }
                    slot_seg = seg_id;
                } else {
                    chosen_slot = slot;
                    break;
                }
            }
            item_avoids_floats = true;
            inline_slot_start = chosen_slot.x;
            inline_stretch_h = f32Max(f32Max(chosen_slot.stretch_width, min_auto_h), 0.0);
            final_block_pos = f32Max(item_block_start, chosen_slot.y - block_m_start);
        }

        const base_h = items.items[i].size.height orelse inline_stretch_h;
        const known_item_h: f32? = if (items.items[i].is_table)
            clampOptVal(items.items[i].size.height, items.items[i].min_size.height, items.items[i].max_size.height)
        else
            f32Max(items.items[i].padding_border_sum.height, f32Clamp(base_h, items.items[i].min_size.height, items.items[i].max_size.height));
        const known_item_w = clampOptVal(items.items[i].size.width, items.items[i].min_size.width, items.items[i].max_size.width);

        const cinput = LayoutInput{
            run_mode: input.run_mode,
            sizing_mode: .InherentSize,
            known_width: known_item_w,
            known_height: known_item_h,
            parent_width: container_content_w,
            parent_height: container_inner_h,
            avail_width: if (cw := container_content_w) AvailableSpace.definite(cw) else AvailableSpace.maxContent(),
            avail_height: AvailableSpace.definite(inline_stretch_h),
            vertical_margins_collapsible_start: false,
            vertical_margins_collapsible_end: false,
        };
        const item_out = compute_child(store, cid, cinput);
        const final_size = item_out.size;

        // Inline auto margins along physical Y
        const free_y_for_margin = f32Max(0.0, inline_stretch_h - final_size.height);
        let auto_y_cnt: f32 = 0.0;
        if (m_top_opt == null) auto_y_cnt += 1.0;
        if (m_bottom_opt == null) auto_y_cnt += 1.0;
        const auto_y_val: f32 = if (auto_y_cnt > 0.0) (free_y_for_margin / auto_y_cnt) else 0.0;
        const resolved_margin = Rect<f32>{
            left: non_auto_margin.left,
            right: non_auto_margin.right,
            top: m_top_opt orelse auto_y_val,
            bottom: m_bottom_opt orelse auto_y_val,
        };
        const eff_inline_pos = if (item_avoids_floats)
            (inline_slot_start + (resolved_margin.top - non_auto_margin.top) - resolved_margin.top)
        else
            0.0;

        committed_block_offset = final_block_pos + block_m_start + final_size.width + block_m_end;
        max_block_extent = f32Max(max_block_extent, committed_block_offset);
        max_inline_extent = f32Max(max_inline_extent, eff_inline_pos + resolved_margin.top + final_size.height + resolved_margin.bottom);

        records.push(VerticalPlacedRecord{
            item_idx: i,
            is_float: false,
            inline_pos: eff_inline_pos,
            block_pos: final_block_pos,
            size: final_size,
            content_size: item_out.content_size,
            scrollbar_size: scrollbar_size,
            margin: resolved_margin,
            rel_offset: rel_off,
            first_baseline_x: item_out.first_baseline_x,
            last_baseline_x: item_out.last_baseline_x,
            first_baseline_y: item_out.first_baseline_y,
            last_baseline_y: item_out.last_baseline_y,
        }) catch {};
    }

    // Include float block extent in BFC auto width
    if (ct_both := vfc.clearedThreshold(.Both)) {
        max_block_extent = f32Max(max_block_extent, ct_both);
    }

    // Finalize container outer width (block axis size in vertical writing mode)
    let container_outer_width: f32 = max_block_extent + rectHorizontalSum(resolved_content_box_inset);
    if (kw := known_w) {
        container_outer_width = kw;
    } else {
        if (ar := aspect_ratio) {
            if (ar > 0.0) {
                const ar_w = if (style.box_sizing == .ContentBox)
                    (f32Max(0.0, container_outer_height - pb_h) * ar + pb_w)
                else
                    (container_outer_height * ar);
                container_outer_width = f32Max(container_outer_width, ar_w);
            }
        }
        container_outer_width = f32Clamp(container_outer_width, min_s.width, max_s.width);
    }
    container_outer_width = f32Max(pb_w, container_outer_width);

    // Back-project logical (inline_pos, block_pos) into physical (x, y)
    const content_left = resolved_content_box_inset.left;
    const content_right = container_outer_width - resolved_content_box_inset.right;
    const content_top = resolved_content_box_inset.top;

    let align_block_offset: f32 = 0.0;
    if (ac := style.align_content) {
        const container_inner_w = container_outer_width - rectHorizontalSum(resolved_content_box_inset);
        const raw_free_x = container_inner_w - max_block_extent;
        const free_x = if (style.align_content_unsafe) raw_free_x else @max(raw_free_x, @as(f32, 0.0));
        align_block_offset = computeBlockAlignContentOffset(ac, free_x);
    }

    let inflow_overflow = OverflowRect.zero();
    let first_baseline_y: f32? = null;
    let last_baseline_y: f32? = null;
    let first_fallback_y: f32? = null;
    let last_fallback_y: f32? = null;
    let first_baseline_x: f32? = null;
    let last_baseline_x: f32? = null;

    let ri: usize = 0;
    while (ri < records.items.len) : (ri += 1) {
        const rec = records.items[ri];
        const idx = rec.item_idx;
        const phys_x = if (is_vrl)
            (content_right - (rec.block_pos + align_block_offset) - rec.margin.right - rec.size.width + rec.rel_offset.x)
        else
            (content_left + (rec.block_pos + align_block_offset) + rec.margin.left + rec.rel_offset.x);
        const phys_y = content_top + rec.inline_pos + rec.margin.top + rec.rel_offset.y;

        items.items[idx].has_final_layout = true;
        items.items[idx].final_layout = Layout{
            order: items.items[idx].order,
            location: Point<f32>{ x: phys_x, y: phys_y },
            size: rec.size,
            content_size: rec.content_size,
            scrollbar_size: rec.scrollbar_size,
            border: items.items[idx].border,
            padding: items.items[idx].padding,
            margin: rec.margin,
        };

        const contrib_x = phys_x - resolved_content_box_inset.left + resolved_padding.left;
        const contrib_y = phys_y - resolved_border.top;
        inflow_overflow = inflow_overflow.unionBox(
            contrib_x,
            contrib_y,
            f32Max(rec.size.width, rec.content_size.width),
            f32Max(rec.size.height, rec.content_size.height)
        );

        if (!rec.is_float) {
            const child_y = phys_y - rec.rel_offset.y;
            if (!items.items[idx].overflow.y.isScrollContainer() && rec.first_baseline_y != null) {
                const fb = rec.first_baseline_y.?;
                const lb = rec.last_baseline_y orelse fb;
                if (first_baseline_y == null) first_baseline_y = child_y + fb;
                last_baseline_y = child_y + lb;
            } else {
                const synth_bl = child_y + rec.size.height;
                if (first_fallback_y == null) first_fallback_y = synth_bl;
                last_fallback_y = synth_bl;
            }
            if (!items.items[idx].overflow.x.isScrollContainer()) {
                if (fbx := rec.first_baseline_x) {
                    const bx_pos = (phys_x - rec.rel_offset.x) + fbx;
                    if (first_baseline_x == null) first_baseline_x = bx_pos;
                    last_baseline_x = (phys_x - rec.rel_offset.x) + (rec.last_baseline_x orelse fbx);
                }
            }
        }
    }
    first_baseline_y = first_baseline_y orelse first_fallback_y;
    last_baseline_y = last_baseline_y orelse last_fallback_y;

    const margin = resolveRectLpa(style.margin, input.parent_width);
    const out_top_margin = CollapsibleMarginSet.fromMargin(margin.top);
    const out_bottom_margin = CollapsibleMarginSet.fromMargin(margin.bottom);
    let content_w = f32Max(container_outer_width, inflow_overflow.right + resolved_border.left + resolved_border.right);
    let content_h = f32Max(container_outer_height, f32Max(max_inline_extent + inset_h, inflow_overflow.bottom + resolved_border.top + resolved_border.bottom));

    if (input.run_mode == .ComputeSize) {
        return LayoutOutput{
            size: Size<f32>{ width: container_outer_width, height: container_outer_height },
            content_size: Size<f32>{ width: content_w, height: content_h },
            first_baseline_x: first_baseline_x,
            first_baseline_y: first_baseline_y,
            last_baseline_x: last_baseline_x,
            last_baseline_y: last_baseline_y,
            top_margin: out_top_margin,
            bottom_margin: out_bottom_margin,
            margins_can_collapse_through: false,
        };
    }

    // Commit deferred child layouts
    let ki: usize = 0;
    while (ki < items.items.len) : (ki += 1) {
        if (items.items[ki].has_final_layout) {
            store.setLayout(items.items[ki].node_id, items.items[ki].final_layout);
        }
    }

    // Out-of-flow (position: absolute) children
    let oof_candidates = ManagedVec<OofCandidate>.init(store.allocator);
    defer oof_candidates.deinit();
    const inline_area_y = Line<f32>{
        start: resolved_content_box_inset.top,
        end: container_outer_height - resolved_content_box_inset.bottom,
    };
    let oi: usize = 0;
    while (oi < items.items.len) : (oi += 1) {
        if (items.items[oi].position == .Absolute) {
            const sp_x_pos = if (is_vrl)
                (content_right - items.items[oi].static_position.x - align_block_offset)
            else
                (content_left + items.items[oi].static_position.x + align_block_offset);
            const block_area_x = Line<f32>{ start: sp_x_pos, end: sp_x_pos };
            const sp_x = AxisStaticPosition.fromAlignment(items.items[oi].justify_self, style.justify_items, block_area_x, is_vrl);
            const sp_y = AxisStaticPosition.fromAlignment(items.items[oi].align_self, null, inline_area_y, false);
            oof_candidates.push(OofCandidate{
                node: items.items[oi].node_id,
                order: items.items[oi].order,
                position: items.items[oi].position,
                static_position: Point<AxisStaticPosition>{ x: sp_x, y: sp_y },
            }) catch {};
        }
    }
    if (oof_candidates.items.len > 0) {
        const abs_inset_l = resolved_border.left + scrollbar_gutter.left;
        const abs_inset_r = resolved_border.right + scrollbar_gutter.right;
        const abs_inset_t = resolved_border.top + scrollbar_gutter.top;
        const abs_inset_b = resolved_border.bottom + scrollbar_gutter.bottom;
        const abs_area = OofPositioningArea{
            size: Size<f32>{
                width: f32Max(0.0, container_outer_width - abs_inset_l - abs_inset_r),
                height: f32Max(0.0, container_outer_height - abs_inset_t - abs_inset_b),
            },
            offset: Point<f32>{ x: abs_inset_l, y: abs_inset_t },
        };
        const oof_overflow = layoutOofChildren(store, oof_candidates.items, abs_area, direction, style.overflow, compute_child);
        content_w = f32Max(content_w, oof_overflow.width + abs_inset_l + abs_inset_r);
        content_h = f32Max(content_h, oof_overflow.height + abs_inset_t + abs_inset_b);
    }

    // Mark hidden children
    const total_children = store.nodes[node_id as usize].children_len;
    let hi: usize = 0;
    while (hi < total_children) : (hi += 1) {
        const cid = store.nodes[node_id as usize].children[hi];
        if (store.getStyle(cid).display == .None) {
            markHiddenSubtree(store, cid);
        }
    }

    let lay = Layout.zero();
    lay.size = Size<f32>{ width: container_outer_width, height: container_outer_height };
    lay.content_size = Size<f32>{ width: content_w, height: content_h };
    lay.scrollbar_size = scrollbar;
    lay.padding = resolved_padding;
    lay.border = resolved_border;
    lay.margin = margin;
    store.setLayout(node_id, lay);

    return LayoutOutput{
        size: Size<f32>{ width: container_outer_width, height: container_outer_height },
        content_size: Size<f32>{ width: content_w, height: content_h },
        first_baseline_x: first_baseline_x,
        first_baseline_y: first_baseline_y,
        last_baseline_x: last_baseline_x,
        last_baseline_y: last_baseline_y,
        top_margin: out_top_margin,
        bottom_margin: out_bottom_margin,
        margins_can_collapse_through: false,
    };
}

/// Internal block layout entry point that participates in an existing BlockFormattingContext.
// Computes the layout of [`LayoutBlockContainer`] according to the block layout algorithm
pub fn computeBlockLayoutWithCtx(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput,
    bfc: *BlockFormattingContext,
    block_ctx: *BlockContext
): LayoutOutput {
    const style = store.getStyle(node_id);
    if (style.writing_mode.isVertical()) {
        return computeVerticalBlockLayout(store, node_id, input, compute_child);
    }
    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    const scrollbar = resolveScrollbarGutter(style);
    const direction = style.direction;

    // Scrollbar gutters are reserved when the `overflow` property is set to `Overflow::Scroll`.
    // However, the axis are switched (transposed) because a node that scrolls vertically needs
    // *horizontal* space to be reserved for a scrollbar
    const scrollbar_gutter = if (direction == .Rtl)
        Rect<f32>{ left: scrollbar.width, right: 0.0, top: 0.0, bottom: scrollbar.height }
    else
        Rect<f32>{ left: 0.0, right: scrollbar.width, top: 0.0, bottom: scrollbar.height };

    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);
    const content_box_inset = Rect<f32>{
        left: padding.left + border.left + scrollbar_gutter.left,
        right: padding.right + border.right + scrollbar_gutter.right,
        top: padding.top + border.top + scrollbar_gutter.top,
        bottom: padding.bottom + border.bottom + scrollbar_gutter.bottom,
    };
    const inset_w = rectHorizontalSum(content_box_inset);
    const inset_h = rectVerticalSum(content_box_inset);

    // Apply content box inset
    block_ctx.applyContentBoxInset(FloatInsets.new(content_box_inset.left, content_box_inset.right));

    let exp_s = Size<f32?>{ width: null, height: null };
    let min_s = Size<f32?>{ width: null, height: null };
    let max_s = Size<f32?>{ width: null, height: null };
    let aspect_ratio: f32? = null;
    if (input.sizing_mode == .InherentSize) {
        aspect_ratio = style.aspect_ratio;
        // The size style of this item. Used to detect and resolve sizing keywords
        // (`min-content`, `max-content`, `fit-content`, `fit-content(...)`, and `stretch`).
        // In the height (block) axis only `stretch` requires resolution: the intrinsic sizing
        // keywords are all equal to the content size, which is what an auto height already
        // resolves to.
        // Resolve the `stretch` sizing keyword for an item's height style. In the block axis the
        // intrinsic sizing keywords (`min-content`, `max-content`, `fit-content`, `fit-content(...)`)
        // are all equal to the content size, which is what an auto height already resolves to, so
        // only `stretch` requires explicit resolution.
        //
        // Each of the item's block-axis margins is subtracted from the stretch size unless it is
        // flagged in `margins_treated_as_zero`: when stretching a block-level box, a margin that
        // could collapse through the corresponding edge of the containing block (which has neither
        // border nor padding on that side and does not establish a new BFC) is treated as zero.
        // <https://github.com/w3c/csswg-drafts/issues/11044#issuecomment-2599101601>
        // <https://github.com/w3c/csswg-drafts/issues/13260>
        exp_s = resolveNodeExplicitSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        min_s = resolveNodeMinSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        const raw_max = resolveNodeMaxSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        max_s = applyAspectRatioToSize(raw_max, aspect_ratio, pb_w, pb_h, style.box_sizing);
    }

    // If both min and max are set and max <= min, size is determined by min
    let min_max_def_w: f32? = null;
    if (mn := min_s.width) {
        if (mx := max_s.width) {
            if (mx <= mn) {
                min_max_def_w = mn;
            }
        }
    }
    let min_max_def_h: f32? = null;
    if (mn := min_s.height) {
        if (mx := max_s.height) {
            if (mx <= mn) {
                min_max_def_h = mn;
            }
        }
    }

    const clamped_exp_w = clampOptVal(exp_s.width, min_s.width, max_s.width);
    const clamped_exp_h = clampOptVal(exp_s.height, min_s.height, max_s.height);

    // css-sizing-4: a definite size in one axis transfers through `aspect-ratio`
    // to make the other definite. Deriving it from `known_dimensions` self-gates
    // the transfer — a block parent fills an axis only when it's a real
    // constraint (e.g. the stretched width at final layout) and leaves it None
    // while probing intrinsic sizes, so measure passes stay content-based. Only a
    // newly-filled axis is adopted (and clamped); an incoming known size is left
    // as the parent resolved it (re-clamping would undo padding/border overrides).
    let known_w: f32? = input.known_width orelse (min_max_def_w orelse clamped_exp_w);
    let known_h: f32? = input.known_height orelse (min_max_def_h orelse clamped_exp_h);

    const derived_ar = applyAspectRatioToSize(
        Size<f32?>{ width: known_w, height: known_h },
        aspect_ratio,
        pb_w,
        pb_h,
        style.box_sizing
    );
    if (known_w == null) {
        known_w = clampOptVal(derived_ar.width, min_s.width, max_s.width);
    }
    if (known_h == null) {
        known_h = clampOptVal(derived_ar.height, min_s.height, max_s.height);
    }
    if (kw := known_w) {
        known_w = f32Max(pb_w, kw);
    }
    if (kh := known_h) {
        known_h = f32Max(pb_h, kh);
    }

    // Short-circuit ComputeSize if both dimensions are already known
    if (input.run_mode == .ComputeSize) {
        if (kw := known_w) {
            if (kh := known_h) {
                return LayoutOutput.fromSize(kw, kh);
            }
        }
    }

    let container_content_w: f32? = null;
    if (kw := known_w) {
        container_content_w = f32Max(0.0, kw - inset_w);
    }
    let container_content_h: f32? = null;
    if (kh := known_h) {
        container_content_h = f32Max(0.0, kh - inset_h);
    }

    const is_scroll_container = style.overflow.x.isScrollContainer() || style.overflow.y.isScrollContainer();
    const establishes_new_bfc = styleEstablishesBfc(style);

    // Determine margin collapsing behaviour
    //
    // Whether a child's margins could collapse through each of this box's block-axis edges: the
    // box does not establish a new BFC and has neither border nor padding on that side.
    const children_margins_adjoin_start = input.vertical_margins_collapsible_start
        && !establishes_new_bfc
        && style.position != .Absolute
        && padding.top == 0.0
        && border.top == 0.0;
    const children_margins_adjoin_end = input.vertical_margins_collapsible_end
        && !establishes_new_bfc
        && style.position != .Absolute
        && padding.bottom == 0.0
        && border.bottom == 0.0;
    const own_margins_collapse_start = children_margins_adjoin_start;
    const own_margins_collapse_end = children_margins_adjoin_end && exp_s.height == null;

    const has_styles_preventing_collapse_through = style.display != .Block
        || block_ctx.isBfcRoot()
        || establishes_new_bfc
        || style.position == .Absolute
        || padding.top > 0.0
        || padding.bottom > 0.0
        || border.top > 0.0
        || border.bottom > 0.0;

    // 1. Generate BlockItem list
    // Collect in-flow children (filtering out Display.None and out-of-flow absolute/fixed),
    // resolving margins, padding, border, box_sizing, float/clear, and BFC establishment.
    // 1. Generate items
    let items = generateItemList(store, node_id, container_content_w, container_content_h);
    defer items.deinit(store.allocator);

    // 2. Compute container outer width
    // Determine the container's outer width from known_dimensions, style.size, min/max
    // constraints, or content-based intrinsic sizing (determineContentBasedContainerWidth).
    let container_outer_width: f32 = 0.0;
    if (kw := known_w) {
        container_outer_width = kw;
    } else {
        let child_avail_w = input.avail_width;
        if (aw := input.avail_width.intoOption()) {
            child_avail_w = AvailableSpace.definite(f32Max(0.0, aw - inset_w));
        }
        // 2. Compute container width
        const intrinsic_w = determineContentBasedContainerWidth(store, items.items, child_avail_w, compute_child) + inset_w;
        container_outer_width = f32Max(pb_w, f32Clamp(intrinsic_w, min_s.width, max_s.width));
    }

    if (input.run_mode == .ComputeSize) {
        if (kh := known_h) {
            return LayoutOutput.fromSize(container_outer_width, kh);
        }
    }

    let container_pct_res_h: f32? = known_h;
    // Under `SizingMode::ContentSize` the container's own `height`/`min-height` are ignored,
    // so they cannot serve as the percentage basis for children either
    // (https://drafts.csswg.org/css-flexbox/#min-size-auto: the content size suggestion
    // must not be influenced by the item's specified height).
    if (container_pct_res_h == null && input.sizing_mode == .InherentSize) {
        if (eh := exp_s.height) {
            if (mh := min_s.height) {
                container_pct_res_h = f32Max(eh, mh);
            } else {
                container_pct_res_h = eh;
            }
        } else {
            container_pct_res_h = min_s.height;
        }
    }

    // 3. Perform final layout on in-flow children
    // Lay out in-flow children sequentially down the block axis, collapsing adjoining vertical
    // margins (CollapsibleMarginSet), placing floats & computing clearance in the active BFC,
    // and deferring child final positions until vertical align-content shift is resolved.
    // 3. Perform final item layout and return content height
    //
    // Percentage padding and borders resolve against the *containing block's* width
    // (`parent_size`), not the box's own width. These only differ when the box has a
    // non-stretch width. Fall back to the box's own width when the parent size is
    // unknown (e.g. at the root of the layout tree).
    const pct_res_w = input.parent_width orelse container_outer_width;
    const resolved_padding = resolveRectLp(style.padding, pct_res_w);
    const resolved_border = resolveRectLp(style.border, pct_res_w);
    const resolved_content_box_inset = Rect<f32>{
        left: resolved_padding.left + resolved_border.left + scrollbar_gutter.left,
        right: resolved_padding.right + resolved_border.right + scrollbar_gutter.right,
        top: resolved_padding.top + resolved_border.top + scrollbar_gutter.top,
        bottom: resolved_padding.bottom + resolved_border.bottom + scrollbar_gutter.bottom,
    };

    const inflow = performFinalLayoutOnInFlowChildren(
        store,
        input.run_mode,
        *items,
        container_outer_width,
        container_pct_res_h,
        content_box_inset,
        resolved_content_box_inset,
        resolved_border,
        resolved_padding,
        style.text_align,
        style.justify_items,
        direction,
        own_margins_collapse_start,
        own_margins_collapse_end,
        bfc,
        block_ctx,
        compute_child
    );

    let intrinsic_outer_height = inflow.content_height;
    let first_baseline = inflow.first_baseline;
    let last_baseline = inflow.last_baseline;
    const first_baseline_x = inflow.first_baseline_x;
    const last_baseline_x = inflow.last_baseline_x;
    let inflow_overflow = inflow.overflow_rect;

    // Root BFCs and new BFCs contain floats
    // Root BFCs contain floats: the content height extends to the bottom margin edge of any
    // floated descendant, and the container's bottom padding and border sit below that
    if (block_ctx.isBfcRoot() || establishes_new_bfc) {
        const float_h = block_ctx.floatedContentHeightContribution();
        if (float_h > -std.math.inf(f32)) {
            intrinsic_outer_height = f32Max(intrinsic_outer_height, float_h + resolved_content_box_inset.bottom);
        }
    }

    // Finalize container outer height
    let container_outer_height: f32 = intrinsic_outer_height;
    if (kh := known_h) {
        container_outer_height = kh;
    } else {
        if (ar := aspect_ratio) {
            if (ar > 0.0) {
                const ar_h = if (style.box_sizing == .ContentBox)
                    (f32Max(0.0, container_outer_width - pb_w) / ar + pb_h)
                else
                    (container_outer_width / ar);
                container_outer_height = f32Max(container_outer_height, ar_h);
            }
        }
        container_outer_height = f32Clamp(container_outer_height, min_s.height, max_s.height);
    }
    container_outer_height = f32Max(pb_h, container_outer_height);

    // CSS2 §8.3.1: min-height blocking bottom margin collapse
    // CSS2 §8.3.1: the bottom margin of a block with `height: auto` collapses with its last
    // in-flow child's bottom margin only if the box's `min-height` is less than the box's
    // used height. When `min-height` determines the used height, the last child's bottom
    // margin no longer adjoins the box's bottom edge, so it stays inside the box instead of
    // collapsing with the box's own bottom margin. (`max-height` has no such effect.)
    let height_constrained_by_min_h = false;
    if (mh := min_s.height) {
        if (mh > 0.0 && mh >= container_outer_height) {
            height_constrained_by_min_h = true;
        }
    }
    const own_bottom_margin_collapses = own_margins_collapse_end && !height_constrained_by_min_h;

    // Apply align-content vertical shift on deferred in-flow & OOF items
    // Apply `align-content` to in-flow non-floated items if requested. The per-item layouts were
    // held back in `item.final_layout` so that this step can shift `location.y` before tree commit.
    //
    // For block layout the entire stack of in-flow children is treated as a single alignment
    // subject. That means distribution keywords (`space-between`, `space-around`,
    // `space-evenly`, `stretch`) must invoke the single-subject fallback unconditionally —
    // which is what passing `num_items = 1` to `apply_alignment_fallback` does. The whole
    // group then shifts by one offset, with zero inter-item gap.
    if (ac := style.align_content) {
        const container_inner_h = container_outer_height - rectVerticalSum(resolved_content_box_inset);
        const inflow_content_h = intrinsic_outer_height - rectVerticalSum(resolved_content_box_inset);
        const raw_free_y = container_inner_h - inflow_content_h;
        const free_y = if (style.align_content_unsafe) raw_free_y else @max(raw_free_y, @as(f32, 0.0));
        const group_offset = computeBlockAlignContentOffset(ac, free_y);
        if (fb := first_baseline) {
            first_baseline = fb + group_offset;
        }
        if (lb := last_baseline) {
            last_baseline = lb + group_offset;
        }
        let ai: usize = 0;
        while (ai < items.items.len) {
            if (items.items[ai].has_final_layout) {
                // Translate anchors from item-relative to container-relative coordinates
                items.items[ai].final_layout.location.y += group_offset;
            }
            // The static positions of out-of-flow children move with the in-flow content
            if (items.items[ai].position == .Absolute) {
                items.items[ai].static_position.y += group_offset;
            }
            ai += 1;
        }
        if (group_offset != 0.0) {
            inflow_overflow = OverflowRect.zero();
            let oi: usize = 0;
            while (oi < items.items.len) {
                if (items.items[oi].has_final_layout) {
                    const fl = items.items[oi].final_layout;
                    const cx = fl.location.x - resolved_border.left - scrollbar_gutter.left;
                    const cy = fl.location.y - resolved_border.top;
                    inflow_overflow = inflow_overflow.unionBox(
                        cx,
                        cy,
                        f32Max(fl.size.width, fl.content_size.width),
                        f32Max(fl.size.height, fl.content_size.height)
                    );
                }
                oi += 1;
            }
        }
    }

    // Determine whether this node can be collapsed through
    let all_children_collapse_through = true;
    let ci: usize = 0;
    while (ci < items.items.len) {
        if (items.items[ci].position != .Absolute && !items.items[ci].float.isFloated() && !items.items[ci].can_be_collapsed_through) {
            all_children_collapse_through = false;
            break;
        }
        ci += 1;
    }
    // CSS2 §8.3.1: a box's top and bottom margins collapse through it only if its *used* height
    // is zero, so `height`/`min-height`/`max-height` are judged by the height they resolve to
    // (e.g. `height: 1px; max-height: 0` collapses, `min-height: 1%` under an auto-height
    // parent collapses) rather than by their computed values.
    const can_be_collapsed_through = !has_styles_preventing_collapse_through
        && container_outer_height == 0.0
        && all_children_collapse_through;

    const margin = resolveRectLpa(style.margin, input.parent_width);
    const out_top_margin = if (own_margins_collapse_start)
        inflow.first_child_top_margin
    else
        CollapsibleMarginSet.fromMargin(margin.top);
    const out_bottom_margin = if (own_bottom_margin_collapses)
        inflow.last_child_bottom_margin
    else
        CollapsibleMarginSet.fromMargin(margin.bottom);

    let content_w = f32Max(container_outer_width, f32Max(inset_w + inflow.max_child_outer_width, inflow_overflow.right + resolved_border.left + resolved_border.right));
    let content_h = f32Max(container_outer_height, f32Max(intrinsic_outer_height, inflow_overflow.bottom + resolved_border.top + resolved_border.bottom));

    // Short-circuit if computing size and both dimensions known
    // We can also short-circuit if the width is known and only the width has been requested.
    // Short-circuit if computing size.
    //
    // Note: it is important that we return the margin-collapsing related outputs here as Parent block containers
    // rely on the `top_margin`/`bottom_margin` of their children to compute their own intrinsic height.
    if (input.run_mode == .ComputeSize) {
        return LayoutOutput{
            size: Size<f32>{ width: container_outer_width, height: container_outer_height },
            content_size: Size<f32>{ width: content_w, height: content_h },
            first_baseline_x: first_baseline_x,
            first_baseline_y: first_baseline,
            last_baseline_x: last_baseline_x,
            last_baseline_y: last_baseline,
            top_margin: out_top_margin,
            bottom_margin: out_bottom_margin,
            margins_can_collapse_through: can_be_collapsed_through,
        };
    }

    // Commit deferred child layouts to the store
    let ki: usize = 0;
    while (ki < items.items.len) {
        if (items.items[ki].has_final_layout) {
            store.setLayout(items.items[ki].node_id, items.items[ki].final_layout);
        }
        ki += 1;
    }

    // 4. Collect and lay out out-of-flow (position: absolute) children via oof.cp
    // Lay out all out-of-flow candidates claimed by this containing block against its
    // padding box via oof.layoutOofChildren and merge their scrollable overflow.
    let oof_candidates: std.ArrayList(OofCandidate) = .empty;
    defer oof_candidates.deinit(store.allocator);

    // The static-position rectangle of an out-of-flow child of a block container spans
    // the container's content box in the inline axis, and is a zero-height line at the
    // child's hypothetical position in the block axis. The child's self-alignment
    // properties determine how it is aligned within that rectangle.
    // <https://www.w3.org/TR/css-position-3/#staticpos-rect>
    const inline_area = Line<f32>{
        start: resolved_content_box_inset.left,
        end: container_outer_width - resolved_content_box_inset.right,
    };
    const is_rtl = direction == .Rtl;

    let oi: usize = 0;
    while (oi < items.items.len) {
        if (items.items[oi].position == .Absolute) {
            const block_area = Line<f32>{
                start: items.items[oi].static_position.y,
                // A `justify_self` of `None` takes the container's `justify-items`. Block containers have
                // no `align-items`, so an `align_self` of `None` behaves as `normal`.
                end: items.items[oi].static_position.y,
            };
            const sp_x = AxisStaticPosition.fromAlignment(
                items.items[oi].justify_self,
                style.justify_items,
                inline_area,
                is_rtl
            );
            const sp_y = AxisStaticPosition.fromAlignment(
                items.items[oi].align_self,
                null,
                block_area,
                false
            );
            // 4. Collect out-of-flow candidates in document order (direct out-of-flow children plus
            // candidates bubbled from in-flow children's subtrees). These are laid out by the
            // out-of-flow positioning pass (`compute_oof_layout`), which runs after this algorithm.
            oof_candidates.append(store.allocator, OofCandidate{
                node: items.items[oi].node_id,
                order: items.items[oi].order,
                position: items.items[oi].position,
                static_position: Point<AxisStaticPosition>{ x: sp_x, y: sp_y },
            }) catch {};
        }
        oi += 1;
    }

    if (oof_candidates.items.len > 0) {
        const abs_inset_l = resolved_border.left + scrollbar_gutter.left;
        const abs_inset_r = resolved_border.right + scrollbar_gutter.right;
        const abs_inset_t = resolved_border.top + scrollbar_gutter.top;
        const abs_inset_b = resolved_border.bottom + scrollbar_gutter.bottom;
        const abs_area = OofPositioningArea{
            size: Size<f32>{
                width: f32Max(0.0, container_outer_width - abs_inset_l - abs_inset_r),
                height: f32Max(0.0, container_outer_height - abs_inset_t - abs_inset_b),
            },
            offset: Point<f32>{ x: abs_inset_l, y: abs_inset_t },
        };
        const oof_overflow = layoutOofChildren(
            store,
            // Out-of-flow candidates bubbled out of this (in-flow) item's subtree. Anchors are relative
            // to the item's border box until they are translated at merge time.
            oof_candidates.items,
            abs_area,
            direction,
            style.overflow,
            compute_child
        );
        content_w = f32Max(content_w, oof_overflow.width + abs_inset_l + abs_inset_r);
        content_h = f32Max(content_h, oof_overflow.height + abs_inset_t + abs_inset_b);
    }

    if (is_scroll_container) {
        content_w = f32Max(content_w, inflow_overflow.right + resolved_padding.right);
        content_h = f32Max(content_h, inflow_overflow.bottom + resolved_padding.bottom);
    }

    // 5. Mark hidden children
    // 5. Perform hidden layout on hidden children
    const total_children = store.nodes[node_id as usize].children_len;
    let hi: usize = 0;
    while (hi < total_children) {
        const cid = store.nodes[node_id as usize].children[hi];
        if (store.getStyle(cid).display == .None) {
            markHiddenSubtree(store, cid);
        }
        hi += 1;
    }

    let lay = Layout.zero();
    lay.size = Size<f32>{ width: container_outer_width, height: container_outer_height };
    lay.content_size = Size<f32>{ width: content_w, height: content_h };
    lay.scrollbar_size = scrollbar;
    lay.padding = resolved_padding;
    lay.border = resolved_border;
    lay.margin = margin;
    store.setLayout(node_id, lay);

    return LayoutOutput{
        size: Size<f32>{ width: container_outer_width, height: container_outer_height },
        content_size: Size<f32>{ width: content_w, height: content_h },
        first_baseline_x: first_baseline_x,
        first_baseline_y: first_baseline,
        last_baseline_x: last_baseline_x,
        last_baseline_y: last_baseline,
        top_margin: out_top_margin,
        bottom_margin: out_bottom_margin,
        margins_can_collapse_through: can_be_collapsed_through,
    };
}

/// Public entry point for CSS Block layout (100% backwards-compatible signature).
// Computes the layout of [`LayoutPartialTree`] according to the block layout algorithm
pub fn computeBlockLayout(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    // css-align-3 §5.1.1: a non-`normal` `align-content` makes a block container establish an
    // independent formatting context. <https://drafts.csswg.org/css-align-3/#distribution-block>
    // Layout and paint containment also establish an independent formatting context.
    // <https://drafts.csswg.org/css-contain-2/#containment-layout>
    // We can also short-circuit if the width is known and only the width has been requested.
    // Unwrap the block formatting context if one was passed, or else create a new one
    let bfc = BlockFormattingContext.init(store.allocator);
    defer bfc.deinit();
    let root_ctx = bfc.rootBlockContext();
    // Short-circuit layout if the container's size is fully determined by the container's size and the run mode
    // is ComputeSize (and thus the container's size is all that we're interested in)
    return computeBlockLayoutWithCtx(store, node_id, input, compute_child, *bfc, *root_ctx);
}
