// Source: Absorbed from /data/dev/capsurf/vendor/taffy/src/compute/block.rs | Synced: 2026-12-03
// Pure CP CSS Block layout algorithm (1:1 port of upstream Taffy block.rs):
// - Full CollapsibleMarginSet (positive/negative, parent-child top/bottom, empty-block self-collapse, BFC blocking, min-height blocking)
// - Full BlockFormattingContext / BlockContext & FloatContext integration (left/right floats, clearance, BFC slot avoidance, adjoining-strut forced clearance, float containment)
// - Full TextAlign (Auto/LegacyLeft/LegacyRight/LegacyCenter in LTR & RTL), justify-self, align-content, and relative inset
// - Full scrollable overflow tracking and OOF absolute children delegation via oof.cp
// Computes the CSS block layout algorithm in the case that the block container being laid out contains only block-level boxes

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
        .Start, .FlexStart, .Stretch, .SpaceBetween => return 0.0,
        .Center, .SpaceAround, .SpaceEvenly => return free_space * 0.5,
        .End, .FlexEnd => return free_space,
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
    fn subContext(additional_y_offset: f32, child_insets: FloatInsets): BlockContext {
        const combined = _.insets.add(child_insets);
        return BlockContext{
            y_offset: _.y_offset + additional_y_offset,
            insets: combined,
            content_box_insets: combined,
            float_content_contribution: -std.math.inf(f32),
            is_root: false,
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
            scrollbar_width: cstyle.scrollbar_width,
            position: cstyle.position,
            direction: cstyle.direction,
            align_self: cstyle.align_self,
            justify_self: cstyle.justify_self,
            padding: cpad,
            border: cborder,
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
                avail_width: item_avail_w,
                avail_height: AvailableSpace.minContent(),
                vertical_margins_collapsible_start: item.is_in_same_bfc,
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
    if (item.is_table && !is_stretch) {
        return Size<f32?>{ width: null, height: null };
    }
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
    const container_inner_width = f32Max(0.0, container_outer_width - rectHorizontalSum(resolved_content_box_inset));
    let inner_pct_h: f32? = null;
    if (cph := container_percentage_resolution_height) {
        inner_pct_h = f32Max(0.0, cph - rectVerticalSum(resolved_content_box_inset));
    }

    if (block_ctx.isBfcRoot()) {
        block_ctx.setWidth(bfc, container_outer_width);
        block_ctx.applyContentBoxInset(FloatInsets.new(
            resolved_content_box_inset.left,
            resolved_content_box_inset.right
        ));
    }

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
        if (float_dir := items[i].float.floatDirection()) {
            has_active_floats = true;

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
            max_child_outer_width = f32Max(max_child_outer_width, margin_box.width);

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
            || (items[i].justify_self == .Auto && justify_items != null && justify_items.? == .Stretch);

        let y_margin_offset: f32 = 0.0;
        let item_avoids_floats = false;
        let item_pushed_below_float = false;
        let stretch_width: f32 = f32Max(0.0, container_inner_width - non_auto_x_margin_sum);
        let float_avoiding_pos = Point<f32>{ x: 0.0, y: 0.0 };
        let float_avoiding_width: f32 = 0.0;

        if (!items[i].is_in_same_bfc) {
            if (!is_collapsing_with_first || !own_margins_collapse_start) {
                y_margin_offset = active_margin_set.collapseWithMargin(non_auto_margin.top).resolve();
            }
            const min_y = committed_y_offset + y_margin_offset;

            if (has_active_floats || block_ctx.hasActiveFloats(bfc, min_y)) {
                const x_margins = FloatInsets.new(non_auto_margin.left, non_auto_margin.right);
                const min_auto_width = -non_auto_x_margin_sum;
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

        const item_known = resolveItemKnownDimensions(items[i], stretch_width, is_stretch);
        const cinput = LayoutInput{
            run_mode: run_mode,
            sizing_mode: .InherentSize,
            known_width: item_known.width,
            known_height: item_known.height,
            parent_width: container_inner_width,
            parent_height: inner_pct_h,
            avail_width: AvailableSpace.definite(stretch_width),
            avail_height: AvailableSpace.maxContent(),
            vertical_margins_collapsible_start: items[i].is_in_same_bfc,
            vertical_margins_collapsible_end: items[i].is_in_same_bfc,
        };

        const clear_threshold = block_ctx.clearedThreshold(bfc, items[i].clear);
        const clear_pos = clear_threshold orelse -std.math.inf(f32);
        let child_float_contribution: f32 = -std.math.inf(f32);

        let item_out = LayoutOutput.zero();
        if (items[i].is_in_same_bfc) {
            const est_w = f32Max(item_known.width orelse stretch_width, items[i].padding_border_sum.width);
            const inset_l = non_auto_margin.left + content_box_inset.left;
            const inset_r = container_outer_width - est_w - inset_l;
            const sub_insets = FloatInsets.new(inset_l, inset_r);

            const est_y = committed_y_offset + active_margin_set.collapseWithMargin(non_auto_margin.top).resolve();
            let child_ctx = block_ctx.subContext(f32Max(est_y, clear_pos), sub_insets);

            if (store.nodes[cid as usize].children_len > 0) {
                item_out = computeBlockLayoutWithCtx(store, cid, cinput, compute_child, bfc, *child_ctx);
            } else {
                item_out = compute_child(store, cid, cinput);
            }

            child_float_contribution = child_ctx.floatedContentHeightContribution();
            block_ctx.mergeAdjoiningFloats(child_ctx.topAdjoiningFloats());
        } else {
            item_out = compute_child(store, cid, cinput);
        }

        const final_size = item_out.size;
        const top_margin_set = item_out.top_margin.collapseWithMargin(non_auto_margin.top);
        const bottom_margin_set = item_out.bottom_margin.collapseWithMargin(non_auto_margin.bottom);

        // Expand horizontal auto margins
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

        const inset_offset = resolveRelativeOffset(cstyle, container_inner_width, inner_pct_h, direction);

        if (items[i].is_in_same_bfc && (!is_collapsing_with_first || !own_margins_collapse_start)) {
            y_margin_offset = active_margin_set.collapseWithSet(top_margin_set).resolve();
        }

        // Compute CSS2.2 §9.5.2 clearance for same-BFC items
        let has_clearance = false;
        if (items[i].is_in_same_bfc) {
            if (threshold := clear_threshold) {
                const hypothetical_y = committed_y_offset + active_margin_set.collapseWithSet(top_margin_set).resolve();
                const forced_clearance = block_ctx.hasAdjoiningFloat(items[i].clear);
                if (forced_clearance || hypothetical_y < threshold) {
                    has_clearance = true;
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
            items[i].static_position = Point<f32>{
                x: if (direction == .Rtl)
                    (float_avoiding_pos.x + float_avoiding_width - final_size.width)
                else
                    float_avoiding_pos.x,
                y: float_avoiding_pos.y,
            };
            const extra_ml = if (item_avoids_floats) (resolved_margin.left - non_auto_margin.left) else resolved_margin.left;
            const extra_mr = if (item_avoids_floats) (resolved_margin.right - non_auto_margin.right) else resolved_margin.right;
            loc_x = if (direction == .Rtl)
                (float_avoiding_pos.x + float_avoiding_width - final_size.width - extra_mr + inset_offset.x)
            else
                (float_avoiding_pos.x + extra_ml + inset_offset.x);
            loc_y = float_avoiding_pos.y + inset_offset.y;
        }

        if (items[i].is_in_same_bfc) {
            block_ctx.addChildFloatedContentHeightContribution(loc_y - inset_offset.y + child_float_contribution);
        }

        // Apply horizontal alignment (justify-self takes precedence over legacy text-align; auto margins override both)
        const has_auto_x_margin = m_left_opt == null || m_right_opt == null;
        const item_outer_w = final_size.width + resolved_margin.left + resolved_margin.right;
        const eff_justify = items[i].justify_self;
        const has_non_stretch_justify = (eff_justify != .Auto && eff_justify != .Stretch)
            || (eff_justify == .Auto && justify_items != null && justify_items.? != .Stretch);

        if (has_non_stretch_justify && !has_auto_x_margin) {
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

        // First baseline propagation (excludes relative offset; scroll containers use border-box bottom)
        if (first_baseline == null) {
            let child_bl: f32 = final_size.height;
            if (!items[i].overflow.y.isScrollContainer()) {
                if (fb := item_out.first_baseline_y) {
                    child_bl = fb;
                }
            }
            first_baseline = (loc_y - inset_offset.y) + child_bl;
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
        if (items[i].can_be_collapsed_through) {
            active_margin_set = active_margin_set
                .collapseWithSet(top_margin_set)
                .collapseWithSet(bottom_margin_set);
            y_offset_for_absolute = committed_y_offset + final_size.height + y_margin_offset;
        } else {
            committed_y_offset = (loc_y - inset_offset.y) + final_size.height;
            if (has_clearance && item_out.margins_can_collapse_through) {
                committed_y_offset -= top_margin_set.resolve();
                active_margin_set = top_margin_set.collapseWithSet(bottom_margin_set);
                active_margin_set_has_clearance = true;
            } else {
                active_margin_set = bottom_margin_set;
                active_margin_set_has_clearance = false;
            }
            y_offset_for_absolute = committed_y_offset + active_margin_set.resolve();
            block_ctx.commitStrut();
        }

        i += 1;
    }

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
        first_baseline: first_baseline,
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
    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    const scrollbar = resolveScrollbarGutter(style);
    const direction = style.direction;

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

    block_ctx.applyContentBoxInset(FloatInsets.new(content_box_inset.left, content_box_inset.right));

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
        const intrinsic_w = determineContentBasedContainerWidth(store, items.items, child_avail_w, compute_child) + inset_w;
        container_outer_width = f32Max(pb_w, f32Clamp(intrinsic_w, min_s.width, max_s.width));
    }

    if (input.run_mode == .ComputeSize) {
        if (kh := known_h) {
            return LayoutOutput.fromSize(container_outer_width, kh);
        }
    }

    let container_pct_res_h: f32? = known_h;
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
    let inflow_overflow = inflow.overflow_rect;

    // Root BFCs and new BFCs contain floats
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
    let height_constrained_by_min_h = false;
    if (mh := min_s.height) {
        if (mh > 0.0 && mh >= container_outer_height) {
            height_constrained_by_min_h = true;
        }
    }
    const own_bottom_margin_collapses = own_margins_collapse_end && !height_constrained_by_min_h;

    // Apply align-content vertical shift on deferred in-flow & OOF items
    if (ac := style.align_content) {
        const container_inner_h = container_outer_height - rectVerticalSum(resolved_content_box_inset);
        const inflow_content_h = intrinsic_outer_height - rectVerticalSum(resolved_content_box_inset);
        const free_y = container_inner_h - inflow_content_h;
        const group_offset = computeBlockAlignContentOffset(ac, free_y);
        if (fb := first_baseline) {
            first_baseline = fb + group_offset;
        }
        let ai: usize = 0;
        while (ai < items.items.len) {
            if (items.items[ai].has_final_layout) {
                items.items[ai].final_layout.location.y += group_offset;
            }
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

    if (input.run_mode == .ComputeSize) {
        return LayoutOutput{
            size: Size<f32>{ width: container_outer_width, height: container_outer_height },
            content_size: Size<f32>{ width: content_w, height: content_h },
            first_baseline_y: first_baseline,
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
        first_baseline_y: first_baseline,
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
    let bfc = BlockFormattingContext.init(store.allocator);
    defer bfc.deinit();
    let root_ctx = bfc.rootBlockContext();
    return computeBlockLayoutWithCtx(store, node_id, input, compute_child, *bfc, *root_ctx);
}
