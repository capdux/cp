// Source: 1:1 port from vendor/taffy/src/style/{mod.rs, alignment.rs, available_space.rs, block.rs, dimension.rs, flex.rs, float.rs, grid.rs} | Synced: 2026-12-04
// Pure CP CSS Style, Display, Position, Contain, BoxGenerationMode, ContainingBlockClaims,
// Float/Clear, Alignment, Dimension, TrackSizing, and GridPlacement definitions for @cap/taffy.
//
// A typed representation of [CSS style properties](https://css-tricks.com/snippets/css/a-guide-to-flexbox/) in Rust. Used as input to layout computation.
// Style types for controlling alignment.
//
// The public alignment types ([`AlignItems`], [`AlignContent`], and their aliases) are
// structs with two orthogonal fields: a *position* keyword
// ([`AlignItemsKeyword`] / [`AlignContentKeyword`]) and an *overflow-position*
// modifier ([`AlignmentSafety`]). The pre-existing CSS spellings — `Start`, `End`,
// `FlexStart`, `FlexEnd`, `Center`, `Stretch`, `SpaceBetween`, …, `SafeStart`,
// `SafeEnd`, `SafeFlexStart`, `SafeFlexEnd`, `SafeCenter` — are exposed as associated
// constants on the structs, so call sites read identically to the previous enum form.
// Style types for Block layout
// Style types for representing lengths / sizes
// Style types for Flexbox layout
// Style types for CSS Grid layout

import { Point, Size, Rect, Line } from "./geometry.cp";

// How children overflowing their container should affect layout
//
// In CSS the primary effect of this property is to control whether contents of a parent container that overflow that container should
// be displayed anyway, be clipped, or trigger the container to become a scroll container. However it also has secondary effects on layout,
// the main ones being:
//
//   - The automatic minimum size Flexbox/CSS Grid items with non-`Visible` overflow is `0` rather than being content based
//   - `Overflow::Scroll` nodes have space in the layout reserved for a scrollbar (width controlled by the `scrollbar_width` property)
//
// In Taffy, we only implement the layout related secondary effects as we are not concerned with drawing/painting. The amount of space reserved for
// a scrollbar is controlled by the `scrollbar_width` property. If this is `0` then `Scroll` behaves identically to `Hidden`.
//
// <https://developer.mozilla.org/en-US/docs/Web/CSS/overflow>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Overflow {
    // The automatic minimum size of this node as a flexbox/grid item should be based on the size of its content.
    // Content that overflows this node *should* contribute to the scroll region of its parent.
    Visible,
    // The automatic minimum size of this node as a flexbox/grid item should be based on the size of its content.
    // Content that overflows this node should *not* contribute to the scroll region of its parent.
    Clip,
    // The automatic minimum size of this node as a flexbox/grid item should be `0`.
    // Content that overflows this node should *not* contribute to the scroll region of its parent.
    Hidden,
    // The automatic minimum size of this node as a flexbox/grid item should be `0`. Additionally, space should be reserved
    // for a scrollbar. The amount of space reserved is controlled by the `scrollbar_width` property.
    // Content that overflows this node should *not* contribute to the scroll region of its parent.
    Scroll,

    // Returns true for overflow modes that contain their contents (`Overflow::Hidden`, `Overflow::Scroll`, `Overflow::Auto`)
    // or else false for overflow modes that allow their contains to spill (`Overflow::Visible`).
    fn isScrollContainer(): bool {
        return _ == .Scroll || _ == .Hidden;
    }

    // Returns true for overflow modes that contain their contents (`Overflow::Hidden`, `Overflow::Scroll`, `Overflow::Auto`)
    // or else false for overflow modes that allow their contains to spill (`Overflow::Visible`).
    fn establishesBfc(): bool {
        return _ != .Visible;
    }
}

// Used by block layout to implement the legacy behaviour of `<center>` and `<div align="left | right | center">`
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TextAlign {
    // No special legacy text align behaviour.
    Auto,
    // Corresponds to `-webkit-left` or `-moz-left` in browsers
    LegacyLeft,
    // Corresponds to `-webkit-right` or `-moz-right` in browsers
    LegacyRight,
    // Corresponds to `-webkit-center` or `-moz-center` in browsers
    LegacyCenter,
}

// Sets the layout used for the children of this node
//
// The default values depends on on which feature flags are enabled. The order of precedence is: Flex, Grid, Block, None.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Display {
    // The children will follow the block layout algorithm
    Block,
    // The children will follow the flexbox layout algorithm
    Flex,
    // The children will follow the CSS Grid layout algorithm
    Grid,
    // The node is hidden, and it's children will also be hidden
    None,
    Table,
    TableRow,
    TableCell,
    TableRowGroup,
    TableHeaderGroup,
    TableFooterGroup,
    TableCaption,
}

// Sets the direction of text, table and grid columns, and horizontal overflow.
// <https://developer.mozilla.org/en-US/docs/Web/CSS/Reference/Properties/direction>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Direction {
    // Left-to-right
    Ltr,
    // Right-to-left
    Rtl,
}

// Sets the CSS `writing-mode` block flow and inline base direction for baseline alignment.
// <https://www.w3.org/TR/css-writing-modes-3/#writing-mode>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum WritingMode {
    // Horizontal lines stacked top-to-bottom (default).
    HorizontalTb,
    // Vertical lines stacked left-to-right.
    VerticalLr,
    // Vertical lines stacked right-to-left.
    VerticalRl,

    fn isVertical(): bool {
        return _ == .VerticalLr || _ == .VerticalRl;
    }

    fn isVerticalRl(): bool {
        return _ == .VerticalRl;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TableLayout {
    Auto,
    Fixed,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BorderCollapse {
    Separate,
    Collapse,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CaptionSide {
    Top,
    Bottom,
}

// Specifies whether size styles for this node are assigned to the node's "content box" or "border box"
//
// - The "content box" is the node's inner size excluding padding, border and margin
// - The "border box" is the node's outer size including padding and border (but still excluding margin)
//
// This property modifies the application of the following styles:
//
//   - `size`
//   - `min_size`
//   - `max_size`
//   - `flex_basis`
//
// See <https://developer.mozilla.org/en-US/docs/Web/CSS/box-sizing>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BoxSizing {
    // Size styles such size, min_size, max_size specify the box's "border box" (the size excluding margin but including padding/border)
    BorderBox,
    // Size styles such size, min_size, max_size specify the box's "content box" (the size excluding padding/border/margin)
    ContentBox,
}

// An abstracted version of the CSS `display` property where any value other than "none" is represented by "normal"
// See: <https://www.w3.org/TR/css-display-3/#box-generation>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BoxGenerationMode {
    // The node generates a box in the regular way
    Normal,
    // The node and it's descendants generate no boxes (they are hidden)
    None,
}

// The positioning strategy for this item.
//
// This controls both how the origin is determined for the [`Style::position`] field,
// and whether or not the item will be controlled by flexbox's layout algorithm.
//
// WARNING: this enum follows the behavior of [CSS's `position` property](https://developer.mozilla.org/en-US/docs/Web/CSS/position),
// which can be unintuitive.
//
// [`Position::Static`] is the default value, matching the default behavior in CSS.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Position {
    // The item is laid out in normal flow. `inset` has no effect on statically positioned items,
    // and they do not act as a containing block for absolutely positioned descendants.
    Static,
    // The item is laid out in normal flow, then the `inset` offset is applied as a correction factor.
    // Offsets do not affect the position of any other items.
    // Relatively positioned items act as a containing block for absolutely positioned descendants.
    Relative,
    // The item is taken out of normal flow and positioned relative to its closest positioned ancestor
    // (its containing block), if any. Otherwise, it is placed relative to the root.
    // No space is created for the item in the page layout, and its size will not be altered.
    //
    // WARNING: to opt-out of layouting entirely, you must use [`Display::None`] instead on your [`Style`] object.
    Absolute,
    // The item is taken out of normal flow and positioned relative to the root (viewport),
    // unless an ancestor overrides containing-block behavior (e.g. via transforms in a full CSS implementation).
    Fixed,
    // The item is laid out in normal flow exactly like a statically positioned item: `inset` is *not* applied
    // as an offset (in CSS, sticky insets are scroll thresholds, which Taffy has no knowledge of; applying the
    // sticky offset is the responsibility of the caller once it knows the scroll position).
    // Like `Relative`, a sticky item acts as a containing block for absolutely positioned descendants.
    Sticky,

    // Returns true if this position takes the item out of normal flow (`Absolute` or `Fixed`)
    fn isOutOfFlow(): bool {
        return _ == .Absolute || _ == .Fixed;
    }

    // Returns true if this position causes the item to act as a containing block
    // for absolutely positioned descendants (any value other than `Static`)
    fn isPositioned(): bool {
        return _ != .Static;
    }
}

// Which out-of-flow positions a node establishes a containing block for.
//
// Returned by [`CoreStyle::is_containing_block`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ContainingBlockClaims {
    for_absolute: bool = false;
    for_fixed: bool = false;

    // Claims nothing
    static fn none(): ContainingBlockClaims {
        return ContainingBlockClaims{ for_absolute: false, for_fixed: false };
    }

    // Claims every out-of-flow box (the initial containing block)
    static fn all(): ContainingBlockClaims {
        return ContainingBlockClaims{ for_absolute: true, for_fixed: true };
    }

    // Whether the node is the containing block for a box with the given `position`
    fn forPosition(pos: Position): bool {
        switch (pos) {
            .Absolute => return _.for_absolute,
            .Fixed => return _.for_fixed,
            .Static, .Relative, .Sticky => return false,
        }
    }
}

// The layout-affecting parts of the CSS `contain` property.
//
// Containment limits the ways in which a box's contents can affect layout outside of the box
// (and vice versa). Taffy implements the layout-relevant containment types:
//
//   - [`Contain::LAYOUT`]: the box establishes an independent formatting context, and is treated
//     as having no baseline for baseline-alignment purposes (layout containment).
//   - [`Contain::PAINT`]: the box establishes an independent formatting context. Paint
//     containment's other effects (clipping, containing absolutely-positioned descendants,
//     stacking context) are outside of Taffy's scope.
//
// The `style` containment type has no effect on layout and is therefore not represented
// (it is accepted and ignored when parsing). Size and inline-size containment are not
// currently implemented.
//
// <https://developer.mozilla.org/en-US/docs/Web/CSS/contain>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Contain {
    bits: u8 = 0;

    // No containment (the default)
    static const NONE: u8 = 0;
    // Layout containment: the box establishes an independent formatting context and is treated
    // as having no baseline for baseline-alignment purposes.
    // <https://drafts.csswg.org/css-contain-2/#containment-layout>
    static const LAYOUT: u8 = 1;
    // Paint containment: the box establishes an independent formatting context. Its other
    // effects don't affect layout.
    // <https://drafts.csswg.org/css-contain-2/#containment-paint>
    static const PAINT: u8 = 2;
    static const SIZE: u8 = 4;
    static const INLINE_SIZE: u8 = 8;
    static const STYLE: u8 = 16;
    // The containment implied by `contain: content` (`layout paint`, ignoring style containment)
    static const CONTENT: u8 = 19;
    static const STRICT: u8 = 23;

    // No containment (the default)
    static fn none(): Contain {
        return Contain{ bits: 0 };
    }

    // Construct a `Contain` value from raw bitflags.
    static fn fromBits(bits: u8): Contain {
        return Contain{ bits: bits };
    }

    // Layout containment: the box establishes an independent formatting context and is treated
    // as having no baseline for baseline-alignment purposes.
    // <https://drafts.csswg.org/css-contain-2/#containment-layout>
    static fn layout(): Contain {
        return Contain{ bits: Contain.LAYOUT };
    }

    // Paint containment: the box establishes an independent formatting context. Its other
    // effects don't affect layout.
    // <https://drafts.csswg.org/css-contain-2/#containment-paint>
    static fn paint(): Contain {
        return Contain{ bits: Contain.PAINT };
    }

    // `contain: size` — size containment.
    static fn size(): Contain {
        return Contain{ bits: Contain.SIZE };
    }

    // `contain: inline-size` — inline-size containment.
    static fn inlineSize(): Contain {
        return Contain{ bits: Contain.INLINE_SIZE };
    }

    // `contain: style` — style containment (no layout effect in Taffy).
    static fn style(): Contain {
        return Contain{ bits: Contain.STYLE };
    }

    // The containment implied by `contain: content` (`layout paint`, ignoring style containment)
    static fn content(): Contain {
        return Contain{ bits: Contain.CONTENT };
    }

    // `contain: strict` — equivalent to `size layout style paint`.
    static fn strict(): Contain {
        return Contain{ bits: Contain.STRICT };
    }

    // Returns whether `self` contains all of the containment types in `other`
    fn contains(other: Contain): bool {
        return (_.bits & other.bits) == other.bits;
    }

    // Returns whether `self` contains any of the containment types in `other`
    fn intersects(other: Contain): bool {
        return (_.bits & other.bits) != 0;
    }

    // Combine two `Contain` flag sets via bitwise OR.
    fn unionWith(other: Contain): Contain {
        return Contain{ bits: _.bits | other.bits };
    }

    // Returns true if size containment is active.
    fn containsSize(): bool {
        return (_.bits & (Contain.SIZE | Contain.INLINE_SIZE)) != 0;
    }

    // Returns true if layout containment is active.
    fn containsLayout(): bool {
        return (_.bits & Contain.LAYOUT) != 0;
    }

    // Returns true if paint containment is active.
    fn containsPaint(): bool {
        return (_.bits & Contain.PAINT) != 0;
    }

    // Whether this containment causes the box to establish an independent formatting context
    // (both layout and paint containment do)
    fn establishesIndependentFormattingContext(): bool {
        return (_.bits & (Contain.LAYOUT | Contain.PAINT)) != 0;
    }

    // Returns true if containment prohibits CSS Grid Level 2 subgrid per CSS Grid L2 §2.1:
    // only containment establishing an independent formatting context (`layout` or `paint`)
    // prohibits subgrid; `contain: size` / `contain: inline-size` keep subgrid active.
    fn prohibitsSubgrid(): bool {
        return (_.bits & (Contain.LAYOUT | Contain.PAINT)) != 0;
    }

    // Whether this containment suppresses the box's baseline for baseline-alignment purposes
    // (layout containment does, paint containment does not)
    fn suppressesBaseline(): bool {
        return (_.bits & Contain.LAYOUT) != 0;
    }

    // Whether this containment prevents the box's overflowing content from contributing to an
    // ancestor's scrollable overflow region (layout containment treats such overflow as ink
    // overflow; paint containment clips it)
    fn containsScrollableOverflow(): bool {
        return (_.bits & (Contain.LAYOUT | Contain.PAINT)) != 0;
    }
}

// Whether a box that is definitely floated is floated to the left
// of to the right.
//
// This type is only used in the low-level parts of the
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FloatDirection {
    // The box is floated to the left
    Left,
    // The box is floated to the right
    Right,

    // The opposite side: `Right` for `Left` and `Left` for `Right`
    fn opposite(): FloatDirection {
        if (_ == .Left) {
            return .Right;
        }
        return .Left;
    }

    fn slotIndex(): usize {
        if (_ == .Left) {
            return 0;
        }
        return 1;
    }
}

// Floats a box to the left or right.
// This property only applies to children of a block layout
//
// See <https://developer.mozilla.org/en-US/docs/Web/CSS/float>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Float {
    // The box is not floated
    None,
    // The box is floated to the left
    Left,
    // The box is floated to the right
    Right,

    // Whether the box is floated
    fn isFloated(): bool {
        return _ == .Left || _ == .Right;
    }

    // Converts [`Float`] into `Option<FloatDirection>`ca
    fn floatDirection(): FloatDirection? {
        if (_ == .Left) {
            return .Left;
        }
        if (_ == .Right) {
            return .Right;
        }
        return null;
    }
}

// Gives a box "clearance", which moves it below floated boxes which precede
// it in the tree.
//
// See <https://developer.mozilla.org/en-US/docs/Web/CSS/clear>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Clear {
    // The box does not clear floated boxes
    None,
    // The box clears left-floated boxes
    Left,
    // The box clears right-floated boxes
    Right,
    // The box clears boxes floated in either direction
    Both,
}

// The direction of the flexbox layout main axis.
//
// There are always two perpendicular layout axes: main (or primary) and cross (or secondary).
// Adding items will cause them to be positioned adjacent to each other along the main axis.
// By varying this value throughout your tree, you can create complex axis-aligned layouts.
//
// Items are always aligned relative to the cross axis, and justified relative to the main axis.
//
// The default behavior is [`FlexDirection::Row`].
//
// [Specification](https://www.w3.org/TR/css-flexbox-1/#flex-direction-property)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FlexDirection {
    // Defines +x as the main axis
    //
    // Items will be added from left to right in a row.
    Row,
    // Defines +y as the main axis
    //
    // Items will be added from top to bottom in a column.
    Column,
    // Defines -x as the main axis
    //
    // Items will be added from right to left in a row.
    RowReverse,
    // Defines -y as the main axis
    //
    // Items will be added from bottom to top in a column.
    ColumnReverse,

    // Is the direction [`FlexDirection::Row`] or [`FlexDirection::RowReverse`]?
    fn isRow(): bool {
        return _ == .Row || _ == .RowReverse;
    }

    // Is the direction [`FlexDirection::Column`] or [`FlexDirection::ColumnReverse`]?
    fn isColumn(): bool {
        return _ == .Column || _ == .ColumnReverse;
    }

    // Is the direction [`FlexDirection::RowReverse`] or [`FlexDirection::ColumnReverse`]?
    fn isReverse(): bool {
        return _ == .RowReverse || _ == .ColumnReverse;
    }
}

// Controls whether flex items are forced onto one line or can wrap onto multiple lines.
//
// Defaults to [`FlexWrap::NoWrap`]
//
// [Specification](https://www.w3.org/TR/css-flexbox-1/#flex-wrap-property)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FlexWrap {
    // Items will not wrap and stay on a single line
    NoWrap,
    // Items will wrap according to this item's [`FlexDirection`]
    Wrap,
    // Items will wrap in the opposite direction to this item's [`FlexDirection`]
    WrapReverse,
    // Items will wrap according to this item's [`FlexDirection`], and be balanced across
    // lines such that the largest line is as small as possible
    //
    // [Specification](https://drafts.csswg.org/css-flexbox-2/#balance-values)
    Balance,
    // Items will wrap in the opposite direction to this item's [`FlexDirection`], and be
    // balanced across lines such that the largest line is as small as possible
    //
    // [Specification](https://drafts.csswg.org/css-flexbox-2/#balance-values)
    BalanceReverse,

    // Is this a wrapping mode (any value other than [`FlexWrap::NoWrap`])?
    fn isMultiLine(): bool {
        return _ != .NoWrap;
    }

    // Do lines stack in the opposite direction to the cross axis?
    fn isReverse(): bool {
        return _ == .WrapReverse || _ == .BalanceReverse;
    }

    // Are items balanced across lines?
    fn isBalance(): bool {
        return _ == .Balance || _ == .BalanceReverse;
    }
}

// Sets the distribution of space between and around content items.
// For Flexbox it controls alignment in the main axis.
// For Grid it controls alignment in the inline axis.
//
// [MDN](https://developer.mozilla.org/en-US/docs/Web/CSS/justify-content)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum JustifyContent {
    Start,
    End,
    FlexStart,
    FlexEnd,
    Center,
    Stretch,
    SpaceBetween,
    SpaceEvenly,
    SpaceAround,
}

/// Overflow-position safety modifier from CSS Box Alignment (`safe` / `unsafe`).
/// <https://www.w3.org/TR/css-align-3/#overflow-values>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AlignmentSafety {
    Default,
    Safe,
    Unsafe,
}

// Used to control how child nodes are aligned.
// For Flexbox it controls alignment in the cross axis.
// For Grid it controls alignment in the block axis.
//
// [MDN](https://developer.mozilla.org/en-US/docs/Web/CSS/align-items)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AlignItems {
    // Items are packed toward the start of the axis.
    Start,
    // Items are packed toward the end of the axis.
    End,
    // Items are packed towards the flex-relative start of the axis.
    FlexStart,
    // Items are packed towards the flex-relative end of the axis.
    FlexEnd,
    // Items are packed along the center of the cross axis.
    Center,
    // Items are aligned such as their baselines align.
    Baseline,
    // Items are aligned such as their last baselines align.
    LastBaseline,
    // Stretch to fill the container.
    Stretch,
}

// Controls alignment of an individual node.
//
// Overrides the parent Node's `AlignItems` property.
// For Flexbox it controls alignment in the cross axis.
// For Grid it controls alignment in the block axis.
//
// [MDN](https://developer.mozilla.org/en-US/docs/Web/CSS/align-self)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AlignSelf {
    Auto,
    Start,
    End,
    FlexStart,
    FlexEnd,
    Center,
    Baseline,
    LastBaseline,
    Stretch,
}

// Sets the distribution of space between and around content items.
// For Flexbox it controls alignment in the cross axis.
// For Grid it controls alignment in the block axis.
//
// [MDN](https://developer.mozilla.org/en-US/docs/Web/CSS/align-content)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AlignContent {
    // Items are packed toward the start of the axis.
    Start,
    // Items are packed toward the end of the axis.
    End,
    // Items are packed towards the flex-relative start of the axis.
    FlexStart,
    // Items are packed towards the flex-relative end of the axis.
    FlexEnd,
    // Items are centered around the middle of the axis.
    Center,
    // Items are stretched to fill the container.
    Stretch,
    // The first and last items are aligned flush with the edges of the container.
    SpaceBetween,
    // The gap between the first and last items equals the gap between items.
    SpaceEvenly,
    // The gap between the first and last items is half the gap between items.
    SpaceAround,
    // Content is aligned such that its first baseline aligns with the baseline-sharing group.
    Baseline,
    // Content is aligned such that its last baseline aligns with the baseline-sharing group.
    LastBaseline,
}

// Controls whether grid items are placed row-wise or column-wise. And whether the sparse or dense packing algorithm is used.
//
// The "dense" packing algorithm attempts to fill in holes earlier in the grid, if smaller items come up later. This may cause items to appear out-of-order, when doing so would fill in holes left by larger items.
//
// Defaults to [`GridAutoFlow::Row`]
//
// [MDN](https://developer.mozilla.org/en-US/docs/Web/CSS/grid-auto-flow)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GridAutoFlow {
    // Items are placed by filling each row in turn, adding new rows as necessary
    Row,
    // Items are placed by filling each column in turn, adding new columns as necessary.
    Column,
    // Combines `Row` with the dense packing algorithm.
    RowDense,
    // Combines `Column` with the dense packing algorithm.
    ColumnDense,

    fn isColumn(): bool {
        return _ == .Column || _ == .ColumnDense;
    }

    // Whether grid auto placement uses the sparse placement algorithm or the dense placement algorithm
    // See: <https://developer.mozilla.org/en-US/docs/Web/CSS/grid-auto-flow#values>
    fn isDense(): bool {
        return _ == .RowDense || _ == .ColumnDense;
    }
}

// A unit of linear measurement
//
// This is commonly combined with [`Rect`], [`Point`](crate::geometry::Point) and [`Size<T>`](crate::geometry::Size).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DimensionKind {
    // The dimension should be automatically computed according to algorithm-specific rules
    // regarding the default size of boxes.
    Auto,
    // An absolute length in some abstract units. Users of Taffy may define what they correspond
    // to in their application (pixels, logical pixels, mm, etc) as they see fit.
    Length,
    // A percentage length relative to the size of the containing block.
    //
    // **NOTE: percentages are represented as a f32 value in the range [0.0, 1.0] NOT the range [0.0, 100.0]**
    Percent,
}

// A unit of linear measurement
//
// This is commonly combined with [`Rect`], [`Point`](crate::geometry::Point) and [`Size<T>`](crate::geometry::Size).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Dimension {
    kind: DimensionKind = .Auto;
    // Get the raw `CompactLength` value for non-calc variants that have a numeric parameter
    value: f32 = 0.0;

    // The dimension should be automatically computed according to algorithm-specific rules
    // regarding the default size of boxes.
    static fn auto(): Dimension {
        return Dimension{ kind: .Auto, value: 0.0 };
    }

    // An absolute length in some abstract units. Users of Taffy may define what they correspond
    // to in their application (pixels, logical pixels, mm, etc) as they see fit.
    static fn length(v: f32): Dimension {
        return Dimension{ kind: .Length, value: v };
    }

    // A percentage length relative to the size of the containing block.
    //
    // **NOTE: percentages are represented as a f32 value in the range [0.0, 1.0] NOT the range [0.0, 100.0]**
    static fn percent(v: f32): Dimension {
        return Dimension{ kind: .Percent, value: v };
    }

    static fn zero(): Dimension {
        return Dimension{ kind: .Length, value: 0.0 };
    }

    // Returns true if value is Auto
    fn isAuto(): bool {
        return _.kind == .Auto;
    }

    fn isLength(): bool {
        return _.kind == .Length;
    }

    fn isPercent(): bool {
        return _.kind == .Percent;
    }

    // Converts the given [`Dimension`] into an absolute length
    //
    // Can return `None`
    fn resolve(parent_size: f32?): f32? {
        if (_.kind == .Length) {
            return _.value;
        }
        if (_.kind == .Percent) {
            if (p := parent_size) {
                return p * _.value;
            }
            return null;
        }
        return null;
    }

    // Converts the given [`Dimension`] into an absolute length
    //
    // Can return `None`
    fn resolveOr(parent_size: f32?, fallback: f32): f32 {
        if (v := _.resolve(parent_size)) {
            return v;
        }
        return fallback;
    }
}

// A unit of linear measurement
//
// This is commonly combined with [`Rect`], [`Point`](crate::geometry::Point) and [`Size<T>`](crate::geometry::Size).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LengthPercentageKind {
    // An absolute length in some abstract units. Users of Taffy may define what they correspond
    // to in their application (pixels, logical pixels, mm, etc) as they see fit.
    Length,
    // A percentage length relative to the size of the containing block.
    //
    // **NOTE: percentages are represented as a f32 value in the range [0.0, 1.0] NOT the range [0.0, 100.0]**
    Percent,
}

// A unit of linear measurement
//
// This is commonly combined with [`Rect`], [`Point`](crate::geometry::Point) and [`Size<T>`](crate::geometry::Size).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LengthPercentage {
    kind: LengthPercentageKind = .Length;
    value: f32 = 0.0;

    // An absolute length in some abstract units. Users of Taffy may define what they correspond
    // to in their application (pixels, logical pixels, mm, etc) as they see fit.
    static fn length(v: f32): LengthPercentage {
        return LengthPercentage{ kind: .Length, value: v };
    }

    // A percentage length relative to the size of the containing block.
    //
    // **NOTE: percentages are represented as a f32 value in the range [0.0, 1.0] NOT the range [0.0, 100.0]**
    static fn percent(v: f32): LengthPercentage {
        return LengthPercentage{ kind: .Percent, value: v };
    }

    static fn zero(): LengthPercentage {
        return LengthPercentage{ kind: .Length, value: 0.0 };
    }

    // Converts the given [`LengthPercentage`] into an absolute length
    // Can return `None`
    fn resolve(parent_size: f32?): f32? {
        if (_.kind == .Length) {
            return _.value;
        }
        if (p := parent_size) {
            return p * _.value;
        }
        return null;
    }

    // Will return a default value of result is evaluated to `None`
    fn resolveOrZero(parent_size: f32?): f32 {
        if (v := _.resolve(parent_size)) {
            return v;
        }
        return 0.0;
    }
}

// A unit of linear measurement
//
// This is commonly combined with [`Rect`], [`Point`](crate::geometry::Point) and [`Size<T>`](crate::geometry::Size).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LengthPercentageAutoKind {
    // The dimension should be automatically computed according to algorithm-specific rules
    // regarding the default size of boxes.
    Auto,
    // An absolute length in some abstract units. Users of Taffy may define what they correspond
    // to in their application (pixels, logical pixels, mm, etc) as they see fit.
    Length,
    // A percentage length relative to the size of the containing block.
    //
    // **NOTE: percentages are represented as a f32 value in the range [0.0, 1.0] NOT the range [0.0, 100.0]**
    Percent,
}

// A unit of linear measurement
//
// This is commonly combined with [`Rect`], [`Point`](crate::geometry::Point) and [`Size<T>`](crate::geometry::Size).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LengthPercentageAuto {
    kind: LengthPercentageAutoKind = .Auto;
    value: f32 = 0.0;

    // The dimension should be automatically computed according to algorithm-specific rules
    // regarding the default size of boxes.
    static fn auto(): LengthPercentageAuto {
        return LengthPercentageAuto{ kind: .Auto, value: 0.0 };
    }

    // An absolute length in some abstract units. Users of Taffy may define what they correspond
    // to in their application (pixels, logical pixels, mm, etc) as they see fit.
    static fn length(v: f32): LengthPercentageAuto {
        return LengthPercentageAuto{ kind: .Length, value: v };
    }

    // A percentage length relative to the size of the containing block.
    //
    // **NOTE: percentages are represented as a f32 value in the range [0.0, 1.0] NOT the range [0.0, 100.0]**
    static fn percent(v: f32): LengthPercentageAuto {
        return LengthPercentageAuto{ kind: .Percent, value: v };
    }

    static fn zero(): LengthPercentageAuto {
        return LengthPercentageAuto{ kind: .Length, value: 0.0 };
    }

    // Returns true if value is LengthPercentageAuto::Auto
    fn isAuto(): bool {
        return _.kind == .Auto;
    }

    // Converts the given [`LengthPercentageAuto`] into an absolute length
    // Can return `None`
    fn resolve(parent_size: f32?): f32? {
        if (_.kind == .Length) {
            return _.value;
        }
        if (_.kind == .Percent) {
            if (p := parent_size) {
                return p * _.value;
            }
            return null;
        }
        return null;
    }

    // Will return a default value of result is evaluated to `None`
    fn resolveOrZero(parent_size: f32?): f32 {
        if (v := _.resolve(parent_size)) {
            return v;
        }
        return 0.0;
    }
}

// The sizing function for a grid track (row/column)
//
// May either be a MinMax variant which specifies separate values for the min-/max- track sizing functions
// or a scalar value which applies to both track sizing functions.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TrackSizingKind {
    Auto,
    Length,
    Percent,
    Fr,
    MinContent,
    MaxContent,
    FitContentPx,
    FitContentPercent,
    MinMax,
    RepeatCount,
    RepeatAutoFill,
    RepeatAutoFit,
}

// The sizing function for a grid track (row/column)
//
// May either be a MinMax variant which specifies separate values for the min-/max- track sizing functions
// or a scalar value which applies to both track sizing functions.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TrackSizingFunction {
    kind: TrackSizingKind = .Auto;
    value: f32 = 0.0;
    min_kind: TrackSizingKind = .Auto;
    min_value: f32 = 0.0;
    max_kind: TrackSizingKind = .Auto;
    max_value: f32 = 0.0;
    repeat_count: u16 = 1;
    repeat_tracks: []const TrackSizingFunction = [];

    // The dimension should be automatically computed according to algorithm-specific rules
    // regarding the default size of boxes.
    static fn auto(): TrackSizingFunction {
        return TrackSizingFunction{ kind: .Auto };
    }

    // An absolute length in some abstract units. Users of Taffy may define what they correspond
    // to in their application (pixels, logical pixels, mm, etc) as they see fit.
    static fn length(v: f32): TrackSizingFunction {
        return TrackSizingFunction{ kind: .Length, value: v };
    }

    // A percentage length relative to the size of the containing block.
    //
    // **NOTE: percentages are represented as a f32 value in the range [0.0, 1.0] NOT the range [0.0, 100.0]**
    static fn percent(v: f32): TrackSizingFunction {
        return TrackSizingFunction{ kind: .Percent, value: v };
    }

    // The dimension as a fraction of the total available grid space (`fr` units in CSS)
    // Specified value is the numerator of the fraction. Denominator is the sum of all fraction specified in that grid dimension
    // Spec: <https://www.w3.org/TR/css3-grid-layout/#fr-unit>
    static fn fr(v: f32): TrackSizingFunction {
        return TrackSizingFunction{ kind: .Fr, value: v };
    }

    // The size should be the "min-content" size.
    // This is the smallest size that can fit the item's contents with ALL soft line-wrapping opportunities taken
    static fn minContent(): TrackSizingFunction {
        return TrackSizingFunction{ kind: .MinContent };
    }

    // The size should be the "max-content" size.
    // This is the smallest size that can fit the item's contents with NO soft line-wrapping opportunities taken
    static fn maxContent(): TrackSizingFunction {
        return TrackSizingFunction{ kind: .MaxContent };
    }

    // CSS Grid `fit-content(<length>)`: behaves as `minmax(auto, max-content)` with growth limit clamped to `v`.
    static fn fitContentPx(v: f32): TrackSizingFunction {
        return TrackSizingFunction{ kind: .FitContentPx, value: v };
    }

    // CSS Grid `fit-content(<percentage>)`: behaves as `minmax(auto, max-content)` with growth limit clamped to `v * container_inner`.
    static fn fitContentPercent(v: f32): TrackSizingFunction {
        return TrackSizingFunction{ kind: .FitContentPercent, value: v };
    }

    static fn minmax(min_fn: TrackSizingFunction, max_fn: TrackSizingFunction): TrackSizingFunction {
        return TrackSizingFunction{
            kind: .MinMax,
            value: 0.0,
            min_kind: min_fn.kind,
            min_value: min_fn.value,
            max_kind: max_fn.kind,
            max_value: max_fn.value,
        };
    }

    // Single-track repeat(count, track) — inline encoding (supports Length/Percent/Fr/Auto/MinContent/MaxContent/MinMax)
    static fn repeatCount(count: u16, track: TrackSizingFunction): TrackSizingFunction {
        let out = TrackSizingFunction{
            kind: .RepeatCount,
            value: track.value,
            min_kind: if (track.kind == .MinMax) track.min_kind else track.kind,
            min_value: if (track.kind == .MinMax) track.min_value else track.value,
            max_kind: if (track.kind == .MinMax) track.max_kind else track.kind,
            max_value: if (track.kind == .MinMax) track.max_value else track.value,
            repeat_count: if (count > 0) count else 1,
            repeat_tracks: [],
        };
        return out;
    }

    static fn repeatAutoFill(track: TrackSizingFunction): TrackSizingFunction {
        return TrackSizingFunction{
            kind: .RepeatAutoFill,
            value: track.value,
            min_kind: if (track.kind == .MinMax) track.min_kind else track.kind,
            min_value: if (track.kind == .MinMax) track.min_value else track.value,
            max_kind: if (track.kind == .MinMax) track.max_kind else track.kind,
            max_value: if (track.kind == .MinMax) track.max_value else track.value,
            repeat_count: 1,
            repeat_tracks: [],
        };
    }

    static fn repeatAutoFit(track: TrackSizingFunction): TrackSizingFunction {
        return TrackSizingFunction{
            kind: .RepeatAutoFit,
            value: track.value,
            min_kind: if (track.kind == .MinMax) track.min_kind else track.kind,
            min_value: if (track.kind == .MinMax) track.min_value else track.value,
            max_kind: if (track.kind == .MinMax) track.max_kind else track.kind,
            max_value: if (track.kind == .MinMax) track.max_value else track.value,
            repeat_count: 1,
            repeat_tracks: [],
        };
    }

    // Multi-track repeat(count / auto-fill / auto-fit, tracks)
    static fn repeatTracks(count: u16, tracks: []const TrackSizingFunction): TrackSizingFunction {
        return TrackSizingFunction{
            kind: .RepeatCount,
            repeat_count: if (count > 0) count else 1,
            repeat_tracks: tracks,
        };
    }

    static fn repeatAutoFillTracks(tracks: []const TrackSizingFunction): TrackSizingFunction {
        return TrackSizingFunction{
            kind: .RepeatAutoFill,
            repeat_count: 1,
            repeat_tracks: tracks,
        };
    }

    static fn repeatAutoFitTracks(tracks: []const TrackSizingFunction): TrackSizingFunction {
        return TrackSizingFunction{
            kind: .RepeatAutoFit,
            repeat_count: 1,
            repeat_tracks: tracks,
        };
    }

    fn isRepeat(): bool {
        return _.kind == .RepeatCount || _.kind == .RepeatAutoFill || _.kind == .RepeatAutoFit;
    }

    fn inlineRepeatedTrack(): TrackSizingFunction {
        if (_.min_kind == _.max_kind && _.min_value == _.max_value) {
            return TrackSizingFunction{
                kind: _.min_kind,
                value: _.min_value,
            };
        }
        return TrackSizingFunction{
            kind: .MinMax,
            value: 0.0,
            min_kind: _.min_kind,
            min_value: _.min_value,
            max_kind: _.max_kind,
            max_value: _.max_value,
        };
    }

    fn isFlexible(): bool {
        if (_.kind == .Fr) {
            return true;
        }
        if (_.kind == .MinMax && _.max_kind == .Fr) {
            return true;
        }
        return false;
    }

    fn frValue(): f32 {
        if (_.kind == .Fr) {
            return _.value;
        }
        if (_.kind == .MinMax && _.max_kind == .Fr) {
            return _.max_value;
        }
        return 0.0;
    }
}

// A grid line placement specification. Used for grid-[row/column]-[start/end]. Named tracks are not implemented.
//
// Defaults to `GridPlacement::Auto`
//
// [Specification](https://www.w3.org/TR/css3-grid-layout/#typedef-grid-row-start-grid-line)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GridPlacementKind {
    // Place item according to the auto-placement algorithm, and the parent's grid_auto_flow property
    Auto,
    // Place item at specified line (column or row) index
    Line,
    // Item should span specified number of tracks (columns or rows)
    Span,
    // Place item at specified named line (column or row)
    NamedLine,
    // Item should span until the nth line named `<name>`.
    //
    // If there are less than n lines named `<name>` in the specified direction then
    // all implicit lines will be counted.
    NamedSpan,
}

// A grid line placement specification. Used for grid-[row/column]-[start/end]. Named tracks are not implemented.
//
// Defaults to `GridPlacement::Auto`
//
// [Specification](https://www.w3.org/TR/css3-grid-layout/#typedef-grid-row-start-grid-line)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GridPlacement {
    kind: GridPlacementKind = .Auto;
    value: i16 = 0;
    name: string = "";

    // Place item according to the auto-placement algorithm, and the parent's grid_auto_flow property
    static fn auto(): GridPlacement {
        return GridPlacement{ kind: .Auto, value: 0, name: "" };
    }

    // Place item at specified line (column or row) index
    static fn line(index: i16): GridPlacement {
        return GridPlacement{ kind: .Line, value: index, name: "" };
    }

    // Item should span specified number of tracks (columns or rows)
    static fn span(count: u16): GridPlacement {
        let c: i16 = count as i16;
        if (c < 1) {
            c = 1;
        }
        return GridPlacement{ kind: .Span, value: c, name: "" };
    }

    // Place item at specified named line (column or row)
    static fn namedLine(line_name: string, nth: i16): GridPlacement {
        let idx: i16 = if (nth == 0) 1 else nth;
        return GridPlacement{ kind: .NamedLine, value: idx, name: line_name };
    }

    // Item should span until the nth line named `<name>`.
    //
    // If there are less than n lines named `<name>` in the specified direction then
    // all implicit lines will be counted.
    static fn namedSpan(line_name: string, count: u16): GridPlacement {
        let c: i16 = count as i16;
        if (c < 1) {
            c = 1;
        }
        return GridPlacement{ kind: .NamedSpan, value: c, name: line_name };
    }

    fn isAuto(): bool {
        return _.kind == .Auto;
    }

    fn isLine(): bool {
        return _.kind == .Line;
    }

    fn isSpan(): bool {
        return _.kind == .Span;
    }

    fn isNamedLine(): bool {
        return _.kind == .NamedLine;
    }

    fn isNamedSpan(): bool {
        return _.kind == .NamedSpan;
    }
}

// Defines a grid area
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GridTemplateArea {
    // The name of the grid area which
    name: string = "";
    // The index of the row at which the grid area starts in grid coordinates.
    row_start: u16 = 1;
    // The index of the row at which the grid area ends in grid coordinates.
    row_end: u16 = 2;
    // The index of the column at which the grid area starts in grid coordinates.
    column_start: u16 = 1;
    // The index of the column at which the grid area end in grid coordinates.
    column_end: u16 = 2;
}

// Defines a named grid line
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NamedGridLine {
    // The name of the grid area which
    name: string = "";
    line: u16 = 1;
}

// A typed representation of the CSS style information for a single node.
//
// The most important idea in flexbox is the notion of a "main" and "cross" axis, which are always perpendicular to each other.
// The orientation of these axes are controlled via the [`FlexDirection`] field of this struct.
//
// This struct follows the [CSS equivalent](https://developer.mozilla.org/en-US/docs/Web/CSS/CSS_Flexible_Box_Layout/Basic_Concepts_of_Flexbox) directly;
// information about the behavior on the web should transfer directly.
//
// Detailed information about the exact behavior of each of these fields
// can be found on [MDN](https://developer.mozilla.org/en-US/docs/Web/CSS) by searching for the field name.
// The distinction between margin, padding and border is explained well in
// this [introduction to the box model](https://developer.mozilla.org/en-US/docs/Web/CSS/CSS_Box_Model/Introduction_to_the_CSS_box_model).
//
// If the behavior does not match the flexbox layout algorithm on the web, please file a bug!
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Style {
    // What layout strategy should be used?
    display: Display = .Block;
    // Should size styles apply to the content box or the border box of the node
    box_sizing: BoxSizing = .BorderBox;
    // What should the `position` value of this struct use as a base offset?
    position: Position = .Relative;
    // How children overflowing their container should affect layout
    overflow: Point<Overflow> = Point<Overflow>{ x: .Visible, y: .Visible };
    // How much space (in points) should be reserved for the scrollbars of `Overflow::Scroll` and `Overflow::Auto` nodes.
    scrollbar_width: f32 = 0.0;

    // Sets the initial size of the item
    size: Size<Dimension> = Size<Dimension>{ width: Dimension.auto(), height: Dimension.auto() };
    // Controls the minimum size of the item
    min_size: Size<Dimension> = Size<Dimension>{ width: Dimension.auto(), height: Dimension.auto() };
    // Controls the maximum size of the item
    max_size: Size<Dimension> = Size<Dimension>{ width: Dimension.auto(), height: Dimension.auto() };
    // Sets the preferred aspect ratio for the item
    //
    // The ratio is calculated as width divided by height.
    aspect_ratio: f32? = null;

    // How large should the margin be on each side?
    margin: Rect<LengthPercentageAuto> = Rect<LengthPercentageAuto>{
        left: LengthPercentageAuto.zero(),
        right: LengthPercentageAuto.zero(),
        top: LengthPercentageAuto.zero(),
        bottom: LengthPercentageAuto.zero(),
    };
    // How large should the padding be on each side?
    padding: Rect<LengthPercentage> = Rect<LengthPercentage>{
        left: LengthPercentage.zero(),
        right: LengthPercentage.zero(),
        top: LengthPercentage.zero(),
        bottom: LengthPercentage.zero(),
    };
    // How large should the border be on each side?
    border: Rect<LengthPercentage> = Rect<LengthPercentage>{
        left: LengthPercentage.zero(),
        right: LengthPercentage.zero(),
        top: LengthPercentage.zero(),
        bottom: LengthPercentage.zero(),
    };
    // How should the position of this element be tweaked relative to the layout defined?
    inset: Rect<LengthPercentageAuto> = Rect<LengthPercentageAuto>{
        left: LengthPercentageAuto.auto(),
        right: LengthPercentageAuto.auto(),
        top: LengthPercentageAuto.auto(),
        bottom: LengthPercentageAuto.auto(),
    };

    // Block properties
    text_align: TextAlign = .Auto;
    // Should the box be floated
    float: Float = .None;
    // Should the box clear floats
    clear: Clear = .None;

    // Flexbox properties
    flex_direction: FlexDirection = .Row;
    // Should elements wrap, or stay in a single line?
    flex_wrap: FlexWrap = .NoWrap;
    // How should content contained within this item be aligned in the main/inline axis
    justify_content: JustifyContent? = null;
    // How this node's children aligned in the cross/block axis?
    align_items: AlignItems? = null;
    align_items_safety: AlignmentSafety = .Default;
    // How this node should be aligned in the cross/block axis
    // Falls back to the parents [`AlignItems`] if not set
    align_self: AlignSelf = .Auto;
    align_self_safety: AlignmentSafety = .Default;
    // How should content contained within this item be aligned in the cross/block axis
    align_content: AlignContent? = null;
    align_content_unsafe: bool = false;
    // How this node's children should be aligned in the inline axis
    justify_items: AlignItems? = null;
    justify_items_safety: AlignmentSafety = .Default;
    // How this node should be aligned in the inline axis
    // Falls back to the parents [`JustifyItems`] if not set
    justify_self: AlignSelf = .Auto;
    justify_self_safety: AlignmentSafety = .Default;
    // The relative rate at which this item grows when it is expanding to fill space
    //
    // 0.0 is the default value, and this value must be positive.
    flex_grow: f32 = 0.0;
    // The relative rate at which this item shrinks when it is contracting to fit into space
    //
    // 1.0 is the default value, and this value must be positive.
    flex_shrink: f32 = 1.0;
    // Sets the initial main axis size of the item
    flex_basis: Dimension = Dimension.auto();
    // How large should the gaps between items in a grid or flex container be?
    gap: Size<LengthPercentage> = Size<LengthPercentage>{
        width: LengthPercentage.zero(),
        height: LengthPercentage.zero(),
    };

    // CSS Grid properties
    grid_template_columns: []const TrackSizingFunction = [];
    // Defines the track sizing functions (heights) of the grid rows
    grid_template_rows: []const TrackSizingFunction = [];
    // Defines the rectangular grid areas
    grid_template_areas: []const string = [];
    // The named lines between the columns
    grid_template_column_names: []const NamedGridLine = [];
    // The named lines between the rows
    grid_template_row_names: []const NamedGridLine = [];
    // Defined the size of implicitly created columns
    grid_auto_columns: TrackSizingFunction = TrackSizingFunction.auto();
    // Optional list of sizing functions for implicitly created columns (cycles modulo len)
    grid_auto_columns_list: []const TrackSizingFunction = [];
    // Defines the size of implicitly created rows
    grid_auto_rows: TrackSizingFunction = TrackSizingFunction.auto();
    // Optional list of sizing functions for implicitly created rows (cycles modulo len)
    grid_auto_rows_list: []const TrackSizingFunction = [];
    // Controls how items get placed into the grid for auto-placed items
    grid_auto_flow: GridAutoFlow = .Row;
    grid_area: string = "";
    // Defines which column in the grid the item should start and end at
    grid_column: Line<GridPlacement> = Line<GridPlacement>{
        start: GridPlacement.auto(),
        end: GridPlacement.auto(),
    };
    // Defines which row in the grid the item should start and end at
    grid_row: Line<GridPlacement> = Line<GridPlacement>{
        start: GridPlacement.auto(),
        end: GridPlacement.auto(),
    };
    // CSS Grid Level 2 Subgrid properties:
    // When true on an in-flow Grid child of a Grid container, that axis shares its parent's tracks.
    grid_subgrid_columns: bool = false;
    grid_subgrid_rows: bool = false;
    // When true on a vertical writing-mode Grid/Subgrid, automatically transposes logical CSS
    // columns/rows/placements/gaps onto Taffy's physical X/Y axes (false = caller passes physical X/Y).
    grid_subgrid_logical_axes: bool = false;
    // When true (CSS `gap: normal` default), the subgrid inherits its parent's gutter on that axis.
    // Set to false when the subgrid declares an explicit gutter overriding the parent's gutter.
    grid_subgrid_column_gap_inherit: bool = true;
    grid_subgrid_row_gap_inherit: bool = true;
    // Optional raw CSS `<line-name-list>` after `subgrid` (supports `[a b]`, `repeat(N, ...)`, `repeat(auto-fill, ...)`).
    grid_subgrid_column_line_names_raw: string = "";
    grid_subgrid_row_line_names_raw: string = "";
    // Optional structured `repeat(auto-fill, <line-names>)` pattern for subgrid axes:
    // `NamedGridLine.line` holds the 1-based slot index within one repetition (1..=period).
    grid_subgrid_column_repeat_names: []const NamedGridLine = [];
    grid_subgrid_column_repeat_period: u16 = 0;
    grid_subgrid_row_repeat_names: []const NamedGridLine = [];
    grid_subgrid_row_repeat_period: u16 = 0;

    // Direction, Writing Mode & CSS Table properties
    direction: Direction = .Ltr;
    writing_mode: WritingMode = .HorizontalTb;
    table_layout: TableLayout = .Auto;
    border_collapse: BorderCollapse = .Separate;
    caption_side: CaptionSide = .Top;
    border_spacing_h: f32 = 0.0;
    border_spacing_v: f32 = 0.0;
    colspan: u16 = 1;
    rowspan: u16 = 1;

    // Box generation, containment, replaced-element & flexbox-2 properties
    box_generation_mode: BoxGenerationMode = .Normal;
    // The layout-affecting parts of the CSS `contain` property
    contain: Contain = Contain.none();
    // Is it a replaced element (image, video, canvas, ...)? Unlike other compressible replaced
    // elements (form controls), an `auto`-sized replaced element is not stretched between its
    // insets under `normal` alignment.
    // <https://html.spec.whatwg.org/multipage/rendering.html#replaced-elements>
    is_replaced: bool = false;
    // Is it a compressible replaced element: a replaced element (image, video, canvas, ...) or a
    // form control with an intrinsic size (`input`, `select`, `textarea`, `meter`, ...)?
    // Such boxes resolve an `auto` width to their intrinsic size rather than being stretched by
    // block layout, and have a zero min-content contribution in grid layout.
    // <https://drafts.csswg.org/css-sizing-3/#compressible>
    is_compressible_replaced: bool = false;
    // When true, marks a container lowered to another Taffy display mode (e.g. `.Flex` for an
    // IFC-establishing CSS block/inline-block) as a CSS block container for grid content-baseline
    // (`align-content: baseline` / `last baseline`) participation.
    is_block_container: bool = false;
    // The minimum number of flex lines requested for a multi-line container. When items are
    // balanced ([`FlexWrap::Balance`] or [`FlexWrap::BalanceReverse`]) they are balanced into
    // at least this many lines. For any multi-line container, definite cross-axis available
    // space for measuring items is divided between this many lines.
    //
    // 1 is the default value, and this value must be at least 1.
    flex_line_count: u16 = 1;

    // The [`Default`] layout, in a form that can be used in const functions
    static fn default(): Style {
        return Style{};
    }

    // Is it a replaced element (image, video, canvas, ...)? Unlike other compressible replaced
    // elements (form controls), an `auto`-sized replaced element is not stretched between its
    // insets under `normal` alignment.
    // <https://html.spec.whatwg.org/multipage/rendering.html#replaced-elements>
    fn isReplaced(): bool {
        return _.is_replaced;
    }

    // Is it a compressible replaced element: a replaced element (image, video, canvas, ...) or a
    // form control with an intrinsic size (`input`, `select`, `textarea`, `meter`, ...)?
    // Such boxes resolve an `auto` width to their intrinsic size rather than being stretched by
    // block layout, and have a zero min-content contribution in grid layout.
    // <https://drafts.csswg.org/css-sizing-3/#compressible>
    fn isCompressibleReplaced(): bool {
        return _.is_replaced || _.is_compressible_replaced;
    }

    fn containingBlockClaims(): ContainingBlockClaims {
        const has_layout_or_paint = _.contain.containsLayout() || _.contain.containsPaint();
        return ContainingBlockClaims{
            for_absolute: _.position.isPositioned() || has_layout_or_paint,
            for_fixed: has_layout_or_paint,
        };
    }
}

// Style helper functions matching Taffy ergonomics
pub fn length(v: f32): Dimension {
    return Dimension.length(v);
}

// A percentage length relative to the size of the containing block.
//
// **NOTE: percentages are represented as a f32 value in the range [0.0, 1.0] NOT the range [0.0, 100.0]**
pub fn percent(v: f32): Dimension {
    return Dimension.percent(v);
}

// The dimension should be automatically computed according to algorithm-specific rules
// regarding the default size of boxes.
pub fn auto(): Dimension {
    return Dimension.auto();
}

pub fn lpLength(v: f32): LengthPercentage {
    return LengthPercentage.length(v);
}

pub fn lpPercent(v: f32): LengthPercentage {
    return LengthPercentage.percent(v);
}

pub fn lpZero(): LengthPercentage {
    return LengthPercentage.zero();
}

pub fn lpaLength(v: f32): LengthPercentageAuto {
    return LengthPercentageAuto.length(v);
}

pub fn lpaPercent(v: f32): LengthPercentageAuto {
    return LengthPercentageAuto.percent(v);
}

pub fn lpaAuto(): LengthPercentageAuto {
    return LengthPercentageAuto.auto();
}

pub fn lpaZero(): LengthPercentageAuto {
    return LengthPercentageAuto.zero();
}

// The dimension as a fraction of the total available grid space (`fr` units in CSS)
// Specified value is the numerator of the fraction. Denominator is the sum of all fraction specified in that grid dimension
// Spec: <https://www.w3.org/TR/css3-grid-layout/#fr-unit>
pub fn fr(v: f32): TrackSizingFunction {
    return TrackSizingFunction.fr(v);
}

pub fn trackLength(v: f32): TrackSizingFunction {
    return TrackSizingFunction.length(v);
}

pub fn trackPercent(v: f32): TrackSizingFunction {
    return TrackSizingFunction.percent(v);
}

pub fn trackAuto(): TrackSizingFunction {
    return TrackSizingFunction.auto();
}

pub fn trackMinContent(): TrackSizingFunction {
    return TrackSizingFunction.minContent();
}

pub fn trackMaxContent(): TrackSizingFunction {
    return TrackSizingFunction.maxContent();
}

pub fn minmax(min_fn: TrackSizingFunction, max_fn: TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.minmax(min_fn, max_fn);
}

pub fn repeatCount(count: u16, track: TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.repeatCount(count, track);
}

pub fn repeatAutoFill(track: TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.repeatAutoFill(track);
}

pub fn repeatAutoFit(track: TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.repeatAutoFit(track);
}

pub fn repeatTracks(count: u16, tracks: []const TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.repeatTracks(count, tracks);
}

pub fn repeatAutoFillTracks(tracks: []const TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.repeatAutoFillTracks(tracks);
}

pub fn repeatAutoFitTracks(tracks: []const TrackSizingFunction): TrackSizingFunction {
    return TrackSizingFunction.repeatAutoFitTracks(tracks);
}

pub fn gridLine(index: i16): GridPlacement {
    return GridPlacement.line(index);
}

pub fn gridSpan(count: u16): GridPlacement {
    return GridPlacement.span(count);
}

pub fn gridAuto(): GridPlacement {
    return GridPlacement.auto();
}

pub fn gridNamedLine(line_name: string, nth: i16): GridPlacement {
    return GridPlacement.namedLine(line_name, nth);
}

pub fn gridNamedSpan(line_name: string, count: u16): GridPlacement {
    return GridPlacement.namedSpan(line_name, count);
}

// Defines a named grid line
pub fn namedGridLine(line_name: string, line_idx: u16): NamedGridLine {
    return NamedGridLine{ name: line_name, line: line_idx };
}

pub fn resolveAlignSelf(self_align: AlignSelf, parent_align: AlignItems?, default_align: AlignItems): AlignItems {
    switch (self_align) {
        .Auto => {
            if (pa := parent_align) {
                return pa;
            }
            return default_align;
        }
        .Start => return .Start,
        .End => return .End,
        .FlexStart => return .FlexStart,
        .FlexEnd => return .FlexEnd,
        .Center => return .Center,
        .Baseline => return .Baseline,
        .LastBaseline => return .LastBaseline,
        .Stretch => return .Stretch,
    }
}

pub fn resolveRectLp(r: Rect<LengthPercentage>, parent_width: f32?): Rect<f32> {
    return Rect<f32>{
        left: r.left.resolveOrZero(parent_width),
        right: r.right.resolveOrZero(parent_width),
        top: r.top.resolveOrZero(parent_width),
        bottom: r.bottom.resolveOrZero(parent_width),
    };
}

pub fn resolveRectLpa(r: Rect<LengthPercentageAuto>, parent_width: f32?): Rect<f32> {
    return Rect<f32>{
        left: r.left.resolveOrZero(parent_width),
        right: r.right.resolveOrZero(parent_width),
        top: r.top.resolveOrZero(parent_width),
        bottom: r.bottom.resolveOrZero(parent_width),
    };
}
