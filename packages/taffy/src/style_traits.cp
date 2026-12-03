// Source: 1:1 port from vendor/taffy/src/style/{mod.rs, block.rs, flex.rs, grid.rs}
// Complete 8-trait CSS Style access contract (CoreStyle, OofItemStyle, BlockContainerStyle,
// BlockItemStyle, FlexboxContainerStyle, FlexboxItemStyle, GridContainerStyle, GridItemStyle)
// plus `StyleView` zero-overhead forwarding wrapper over `Style`.

import { Point, Size, Rect, Line } from "./geometry.cp";
import {
    Style,
    Display,
    Direction,
    BoxSizing,
    BoxGenerationMode,
    Position,
    Overflow,
    ContainingBlockClaims,
    Contain,
    TextAlign,
    Float,
    Clear,
    FlexDirection,
    FlexWrap,
    JustifyContent,
    AlignItems,
    AlignSelf,
    AlignContent,
    GridAutoFlow,
    Dimension,
    LengthPercentage,
    LengthPercentageAuto,
    TrackSizingFunction,
    GridPlacement,
    NamedGridLine,
} from "./style.cp";

// ============================================================================
// 1. CoreStyle & OofItemStyle (from vendor/taffy/src/style/mod.rs)
// ============================================================================

/// The core set of CSS style properties shared between all layout nodes.
// The core set of styles that are shared between all CSS layout nodes
//
// Note that all methods come with a default implementation which simply returns the default value for that style property
// but this is a just a convenience to save on boilerplate for styles that your implementation doesn't support. You will need
// to override the default implementation for each style property that your style type actually supports.
pub trait CoreStyle {
    /// Which box generation mode should be used (`Normal` or `None`).
    fn boxGenerationMode(): BoxGenerationMode {
        return .Normal;
    }

    /// Whether this box participates in its parent's block formatting context (`display: block`).
    // Is block layout?
    //
    // This should only return `true` for `display: block`, and NOT for `display: flow-root`.
    // Flow-root boxes establish a new block formatting context and must not be treated as
    // being part of their parent's block formatting context (which is what this method controls).
    fn isBlock(): bool {
        return false;
    }

    /// Whether this box is a replaced element (e.g. `img`, `video`, `canvas`).
    // Is it a replaced element (image, video, canvas, ...)? Unlike other compressible replaced
    // elements (form controls), an `auto`-sized replaced element is not stretched between its
    // insets under `normal` alignment.
    // <https://html.spec.whatwg.org/multipage/rendering.html#replaced-elements>
    fn isReplaced(): bool {
        return false;
    }

    /// Whether this box is a compressible replaced element (replaced or form control with intrinsic size).
    // Is it a compressible replaced element: a replaced element (image, video, canvas, ...) or a
    // form control with an intrinsic size (`input`, `select`, `textarea`, `meter`, ...)?
    // Such boxes resolve an `auto` width to their intrinsic size rather than being stretched by
    // block layout, and have a zero min-content contribution in grid layout.
    // <https://drafts.csswg.org/css-sizing-3/#compressible>
    fn isCompressibleReplaced(): bool {
        return false;
    }

    /// Which box (`BorderBox` vs `ContentBox`) size styles apply to.
    fn boxSizing(): BoxSizing {
        return .BorderBox;
    }

    /// Text/inline direction (`Ltr` or `Rtl`).
    fn direction(): Direction {
        return .Ltr;
    }

    /// How children overflowing their container affect layout on each axis.
    fn overflow(): Point<Overflow> {
        return Point<Overflow>{ x: .Visible, y: .Visible };
    }

    /// Space reserved for scrollbars of `Scroll`/`Hidden` containers.
    fn scrollbarWidth(): f32 {
        return 0.0;
    }

    /// CSS `position` positioning scheme.
    fn position(): Position {
        return .Relative;
    }

    /// CSS inset offsets (`left`, `right`, `top`, `bottom`).
    fn inset(): Rect<LengthPercentageAuto> {
        return Rect<LengthPercentageAuto>{
            left: LengthPercentageAuto.auto(),
            right: LengthPercentageAuto.auto(),
            top: LengthPercentageAuto.auto(),
            bottom: LengthPercentageAuto.auto(),
        };
    }

    /// Which out-of-flow (`absolute` / `fixed`) descendants this node establishes a containing block for.
    // Which out-of-flow (`absolute`/`fixed`) descendants this node establishes the containing block for.
    //
    // This is the single policy point for containing-block establishment: it decides both which
    // out-of-flow boxes a node claims and lays out, and (for grid containers) whether the static
    // position of an out-of-flow child is derived from its grid area.
    //
    // The default matches plain CSS positioning: a node is the containing block for `absolute` boxes
    // when its own `position` is not `static`, and never for `fixed` boxes (which are claimed by the
    // root). Implementations may override this so that other style properties (such as `transform`,
    // `filter` or `will-change` in a full CSS implementation) establish a containing block.
    fn isContainingBlock(): ContainingBlockClaims {
        return ContainingBlockClaims.none();
    }

    /// Initial preferred size (`width`, `height`).
    fn size(): Size<Dimension> {
        return Size<Dimension>{ width: Dimension.auto(), height: Dimension.auto() };
    }

    /// Minimum size constraints (`min-width`, `min-height`).
    fn minSize(): Size<Dimension> {
        return Size<Dimension>{ width: Dimension.auto(), height: Dimension.auto() };
    }

    /// Maximum size constraints (`max-width`, `max-height`).
    fn maxSize(): Size<Dimension> {
        return Size<Dimension>{ width: Dimension.auto(), height: Dimension.auto() };
    }

    /// Preferred aspect ratio (`width / height`).
    // Sets the preferred aspect ratio for the item
    // The ratio is calculated as width divided by height.
    fn aspectRatio(): f32? {
        return null;
    }

    /// Outer margin on all four edges.
    fn margin(): Rect<LengthPercentageAuto> {
        return Rect<LengthPercentageAuto>{
            left: LengthPercentageAuto.zero(),
            right: LengthPercentageAuto.zero(),
            top: LengthPercentageAuto.zero(),
            bottom: LengthPercentageAuto.zero(),
        };
    }

    /// Inner padding on all four edges.
    fn padding(): Rect<LengthPercentage> {
        return Rect<LengthPercentage>{
            left: LengthPercentage.zero(),
            right: LengthPercentage.zero(),
            top: LengthPercentage.zero(),
            bottom: LengthPercentage.zero(),
        };
    }

    /// Border width on all four edges.
    fn border(): Rect<LengthPercentage> {
        return Rect<LengthPercentage>{
            left: LengthPercentage.zero(),
            right: LengthPercentage.zero(),
            top: LengthPercentage.zero(),
            bottom: LengthPercentage.zero(),
        };
    }

    /// Layout-affecting CSS `contain` flags.
    fn contain(): Contain {
        return Contain.none();
    }
}

/// Styles of an out-of-flow (`position: absolute` / `position: fixed`) box read by its containing block.
// The styles of an out-of-flow (`position: absolute` / `position: fixed`) box that are read by
// its containing block's out-of-flow positioning pass
pub trait OofItemStyle {
    /// Block-axis self alignment within the inset-modified containing block.
    // How the box is aligned in the block axis of its inset-modified containing block
    // (`align-self`). `None` corresponds to `normal`/`auto`.
    fn alignSelf(): AlignSelf {
        return .Auto;
    }

    /// Inline-axis self alignment within the inset-modified containing block.
    // How the box is aligned in the inline axis of its inset-modified containing block
    // (`justify-self`). `None` corresponds to `normal`/`auto`.
    fn justifySelf(): AlignSelf {
        return .Auto;
    }

    /// Whether this box is a table wrapper box.
    // Whether the box is a table wrapper box. A `normal` self-alignment does not stretch
    // tables to fill their inset-modified containing block.
    fn isTable(): bool {
        return false;
    }

    /// Grid row placement when the containing block is a CSS Grid container.
    // Defines which row in the grid the box should start and end at, when the box's containing
    // block is a grid container
    fn gridRow(): Line<GridPlacement> {
        return Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.auto() };
    }

    /// Grid column placement when the containing block is a CSS Grid container.
    // Defines which column in the grid the box should start and end at, when the box's
    // containing block is a grid container
    fn gridColumn(): Line<GridPlacement> {
        return Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.auto() };
    }
}

// ============================================================================
// 2. BlockContainerStyle & BlockItemStyle (from vendor/taffy/src/style/block.rs)
// ============================================================================

/// Styles required for a CSS Block layout container.
pub trait BlockContainerStyle {
    /// Legacy text alignment (`<center>` / `align="left|right|center"`).
    fn textAlign(): TextAlign {
        return .Auto;
    }

    /// Block-axis content alignment (`align-content`).
    fn alignContent(): AlignContent? {
        return null;
    }

    /// Default inline-axis alignment for children (`justify-items`).
    // The default inline-axis alignment of this block container's children (`justify-items`).
    // Out-of-flow children with `justify-self: auto` are aligned within their static-position
    // rectangle according to this value.
    fn justifyItems(): AlignItems? {
        return null;
    }
}

/// Styles required for a CSS Block layout item (child of a Block container).
pub trait BlockItemStyle {
    /// Whether the item is a table (`display: table`).
    fn isTable(): bool {
        return false;
    }

    /// CSS `float` placement (`None`, `Left`, `Right`).
    fn float(): Float {
        return .None;
    }

    /// CSS `clear` behavior (`None`, `Left`, `Right`, `Both`).
    fn clear(): Clear {
        return .None;
    }

    /// Block-axis alignment for out-of-flow children (`align-self`).
    // How an out-of-flow (absolutely positioned) child is aligned in the block axis of its
    // static-position rectangle (`align-self`). `None` corresponds to `normal`/`auto`.
    fn alignSelf(): AlignSelf {
        return .Auto;
    }

    /// Inline-axis alignment for out-of-flow children (`justify-self`).
    // How an out-of-flow (absolutely positioned) child is aligned in the inline axis of its
    // static-position rectangle (`justify-self`). `None` corresponds to `normal`/`auto`.
    fn justifySelf(): AlignSelf {
        return .Auto;
    }

    /// Block-axis content alignment (`align-content`), used for IFC/BFC checks.
    // The `align-content` of the item (if it is itself a block container). A non-`normal`
    // value makes the item establish an independent formatting context, so that it is laid
    // out next to (rather than underneath) floats and does not collapse margins with its
    // parent (<https://www.w3.org/TR/css-align-3/#distribution-block>).
    fn alignContent(): AlignContent? {
        return null;
    }
}

// ============================================================================
// 3. FlexboxContainerStyle & FlexboxItemStyle (from vendor/taffy/src/style/flex.rs)
// ============================================================================

/// Styles required for a CSS Flexbox container.
pub trait FlexboxContainerStyle {
    /// Direction of the flexbox main axis.
    fn flexDirection(): FlexDirection {
        return .Row;
    }

    /// Line wrapping mode (`NoWrap`, `Wrap`, `WrapReverse`, `Balance`, `BalanceReverse`).
    fn flexWrap(): FlexWrap {
        return .NoWrap;
    }

    /// Minimum requested flex line count for balanced wrapping.
    // The minimum number of flex lines requested for a multi-line container. When items are
    // balanced ([`FlexWrap::Balance`] or [`FlexWrap::BalanceReverse`]) they are balanced into
    // at least this many lines. For any multi-line container, definite cross-axis available
    // space for measuring items is divided between this many lines.
    fn flexLineCount(): u16 {
        return 1;
    }

    /// Gaps between flex items (`column-gap`, `row-gap`).
    fn gap(): Size<LengthPercentage> {
        return Size<LengthPercentage>{
            width: LengthPercentage.zero(),
            height: LengthPercentage.zero(),
        };
    }

    /// Cross-axis line distribution (`align-content`).
    fn alignContent(): AlignContent? {
        return null;
    }

    /// Default cross-axis item alignment (`align-items`).
    fn alignItems(): AlignItems? {
        return null;
    }

    /// Main-axis item distribution (`justify-content`).
    fn justifyContent(): JustifyContent? {
        return null;
    }
}

/// Styles required for a CSS Flexbox item (child of a Flexbox container).
pub trait FlexboxItemStyle {
    /// Initial main-axis size (`flex-basis`).
    fn flexBasis(): Dimension {
        return Dimension.auto();
    }

    /// Flex grow factor (`flex-grow`).
    fn flexGrow(): f32 {
        return 0.0;
    }

    /// Flex shrink factor (`flex-shrink`).
    fn flexShrink(): f32 {
        return 1.0;
    }

    /// Cross-axis self alignment (`align-self`).
    // How this node should be aligned in the cross/block axis
    // Falls back to the parents [`AlignItems`] if not set
    fn alignSelf(): AlignSelf {
        return .Auto;
    }
}

// ============================================================================
// 4. GridContainerStyle & GridItemStyle (from vendor/taffy/src/style/grid.rs)
// ============================================================================

/// Styles required for a CSS Grid container.
pub trait GridContainerStyle {
    /// Explicit grid row track sizing definitions (`grid-template-rows`).
    fn gridTemplateRows(): []const TrackSizingFunction {
        return [];
    }

    /// Explicit grid column track sizing definitions (`grid-template-columns`).
    fn gridTemplateColumns(): []const TrackSizingFunction {
        return [];
    }

    /// Implicit grid row track sizing definition (`grid-auto-rows`).
    fn gridAutoRows(): TrackSizingFunction {
        return TrackSizingFunction.auto();
    }

    /// Implicit grid column track sizing definition (`grid-auto-columns`).
    fn gridAutoColumns(): TrackSizingFunction {
        return TrackSizingFunction.auto();
    }

    /// Named grid template area rows (`grid-template-areas`).
    fn gridTemplateAreas(): []const string {
        return [];
    }

    /// Named column grid lines.
    fn gridTemplateColumnNames(): []const NamedGridLine {
        return [];
    }

    /// Named row grid lines.
    fn gridTemplateRowNames(): []const NamedGridLine {
        return [];
    }

    /// Auto-placement flow algorithm (`Row`, `Column`, `RowDense`, `ColumnDense`).
    fn gridAutoFlow(): GridAutoFlow {
        return .Row;
    }

    /// Gaps between grid tracks (`column-gap`, `row-gap`).
    fn gap(): Size<LengthPercentage> {
        return Size<LengthPercentage>{
            width: LengthPercentage.zero(),
            height: LengthPercentage.zero(),
        };
    }

    /// Block-axis track distribution (`align-content`).
    fn alignContent(): AlignContent? {
        return null;
    }

    /// Inline-axis track distribution (`justify-content`).
    fn justifyContent(): JustifyContent? {
        return null;
    }

    /// Default block-axis item alignment (`align-items`).
    fn alignItems(): AlignItems? {
        return null;
    }

    /// Default inline-axis item alignment (`justify-items`).
    fn justifyItems(): AlignItems? {
        return null;
    }
}

/// Styles required for a CSS Grid item (child of a CSS Grid container).
pub trait GridItemStyle {
    /// Row start/end placement (`grid-row`).
    fn gridRow(): Line<GridPlacement> {
        return Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.auto() };
    }

    /// Column start/end placement (`grid-column`).
    fn gridColumn(): Line<GridPlacement> {
        return Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.auto() };
    }

    /// Block-axis self alignment (`align-self`).
    // How this node should be aligned in the cross/block axis
    // Falls back to the parents [`AlignItems`] if not set
    fn alignSelf(): AlignSelf {
        return .Auto;
    }

    /// Inline-axis self alignment (`justify-self`).
    // How this node should be aligned in the inline axis
    // Falls back to the parents [`super::JustifyItems`] if not set
    fn justifySelf(): AlignSelf {
        return .Auto;
    }
}

// ============================================================================
// 5. StyleView — Forwarding Wrapper Implementing All 8 Style Trait Contracts
// ============================================================================

/// Zero-overhead wrapper around `Style` directly implementing all 8 Taffy Style
/// trait contracts (`CoreStyle`, `OofItemStyle`, `BlockContainerStyle`,
/// `BlockItemStyle`, `FlexboxContainerStyle`, `FlexboxItemStyle`,
/// `GridContainerStyle`, `GridItemStyle`) without cross-file `impl` issues.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StyleView {
    style: Style = Style.default();

    static fn from(s: Style): StyleView {
        return StyleView{ style: s };
    }

    // The [`Default`] layout, in a form that can be used in const functions
    static fn default(): StyleView {
        return StyleView{ style: Style.default() };
    }

    // --- CoreStyle ---
    fn boxGenerationMode(): BoxGenerationMode {
        return _.style.box_generation_mode;
    }

    // Is block layout?
    //
    // This should only return `true` for `display: block`, and NOT for `display: flow-root`.
    // Flow-root boxes establish a new block formatting context and must not be treated as
    // being part of their parent's block formatting context (which is what this method controls).
    fn isBlock(): bool {
        return _.style.display == .Block;
    }

    // Is it a replaced element (image, video, canvas, ...)? Unlike other compressible replaced
    // elements (form controls), an `auto`-sized replaced element is not stretched between its
    // insets under `normal` alignment.
    // <https://html.spec.whatwg.org/multipage/rendering.html#replaced-elements>
    fn isReplaced(): bool {
        return _.style.isReplaced();
    }

    // Is it a compressible replaced element: a replaced element (image, video, canvas, ...) or a
    // form control with an intrinsic size (`input`, `select`, `textarea`, `meter`, ...)?
    // Such boxes resolve an `auto` width to their intrinsic size rather than being stretched by
    // block layout, and have a zero min-content contribution in grid layout.
    // <https://drafts.csswg.org/css-sizing-3/#compressible>
    fn isCompressibleReplaced(): bool {
        return _.style.isCompressibleReplaced();
    }

    // Which box do size styles apply to
    fn boxSizing(): BoxSizing {
        return _.style.box_sizing;
    }

    // The direction of text, table and grid columns, and horizontal overflow.
    fn direction(): Direction {
        return _.style.direction;
    }

    // How children overflowing their container should affect layout
    fn overflow(): Point<Overflow> {
        return _.style.overflow;
    }

    // How much space (in points) should be reserved for the scrollbars of `Overflow::Scroll` and `Overflow::Auto` nodes.
    fn scrollbarWidth(): f32 {
        return _.style.scrollbar_width;
    }

    // What should the `position` value of this struct use as a base offset?
    fn position(): Position {
        return _.style.position;
    }

    // How should the position of this element be tweaked relative to the layout defined?
    fn inset(): Rect<LengthPercentageAuto> {
        return _.style.inset;
    }

    // Which out-of-flow (`absolute`/`fixed`) descendants this node establishes the containing block for.
    //
    // This is the single policy point for containing-block establishment: it decides both which
    // out-of-flow boxes a node claims and lays out, and (for grid containers) whether the static
    // position of an out-of-flow child is derived from its grid area.
    //
    // The default matches plain CSS positioning: a node is the containing block for `absolute` boxes
    // when its own `position` is not `static`, and never for `fixed` boxes (which are claimed by the
    // root). Implementations may override this so that other style properties (such as `transform`,
    // `filter` or `will-change` in a full CSS implementation) establish a containing block.
    fn isContainingBlock(): ContainingBlockClaims {
        return _.style.containingBlockClaims();
    }

    // Sets the initial size of the item
    fn size(): Size<Dimension> {
        return _.style.size;
    }

    // Controls the minimum size of the item
    fn minSize(): Size<Dimension> {
        return _.style.min_size;
    }

    // Controls the maximum size of the item
    fn maxSize(): Size<Dimension> {
        return _.style.max_size;
    }

    // Sets the preferred aspect ratio for the item
    // The ratio is calculated as width divided by height.
    fn aspectRatio(): f32? {
        return _.style.aspect_ratio;
    }

    // How large should the margin be on each side?
    fn margin(): Rect<LengthPercentageAuto> {
        return _.style.margin;
    }

    // How large should the padding be on each side?
    fn padding(): Rect<LengthPercentage> {
        return _.style.padding;
    }

    // How large should the border be on each side?
    fn border(): Rect<LengthPercentage> {
        return _.style.border;
    }

    // The layout-affecting parts of the CSS `contain` property that apply to this node
    fn contain(): Contain {
        return _.style.contain;
    }

    // --- OofItemStyle / BlockItemStyle / FlexboxItemStyle / GridItemStyle ---
    fn alignSelf(): AlignSelf {
        return _.style.align_self;
    }

    // How the box is aligned in the inline axis of its inset-modified containing block
    // (`justify-self`). `None` corresponds to `normal`/`auto`.
    fn justifySelf(): AlignSelf {
        return _.style.justify_self;
    }

    // Whether the box is a table wrapper box. A `normal` self-alignment does not stretch
    // tables to fill their inset-modified containing block.
    fn isTable(): bool {
        return _.style.display == .Table;
    }

    // Defines which row in the grid the box should start and end at, when the box's containing
    // block is a grid container
    fn gridRow(): Line<GridPlacement> {
        return _.style.grid_row;
    }

    // Defines which column in the grid the box should start and end at, when the box's
    // containing block is a grid container
    fn gridColumn(): Line<GridPlacement> {
        return _.style.grid_column;
    }

    // --- BlockContainerStyle & BlockItemStyle ---
    fn textAlign(): TextAlign {
        return _.style.text_align;
    }

    // Whether the item is a floated
    fn float(): Float {
        return _.style.float;
    }

    // Whether the item is a floated
    fn clear(): Clear {
        return _.style.clear;
    }

    // --- FlexboxContainerStyle & FlexboxItemStyle ---
    fn flexDirection(): FlexDirection {
        return _.style.flex_direction;
    }

    // Should elements wrap, or stay in a single line?
    fn flexWrap(): FlexWrap {
        return _.style.flex_wrap;
    }

    // The minimum number of flex lines requested for a multi-line container. When items are
    // balanced ([`FlexWrap::Balance`] or [`FlexWrap::BalanceReverse`]) they are balanced into
    // at least this many lines. For any multi-line container, definite cross-axis available
    // space for measuring items is divided between this many lines.
    fn flexLineCount(): u16 {
        return _.style.flex_line_count;
    }

    // How large should the gaps between items in a grid or flex container be?
    fn gap(): Size<LengthPercentage> {
        return _.style.gap;
    }

    // How children of this block container are aligned in the block (cross) axis
    fn alignContent(): AlignContent? {
        return _.style.align_content;
    }

    // How this node's children aligned in the cross/block axis?
    fn alignItems(): AlignItems? {
        return _.style.align_items;
    }

    // How this node's children should be aligned in the inline axis
    fn justifyContent(): JustifyContent? {
        return _.style.justify_content;
    }

    // The default inline-axis alignment of this block container's children (`justify-items`).
    // Out-of-flow children with `justify-self: auto` are aligned within their static-position
    // rectangle according to this value.
    fn justifyItems(): AlignItems? {
        return _.style.justify_items;
    }

    // Sets the initial main axis size of the item
    fn flexBasis(): Dimension {
        return _.style.flex_basis;
    }

    // The relative rate at which this item grows when it is expanding to fill space
    fn flexGrow(): f32 {
        return _.style.flex_grow;
    }

    // The relative rate at which this item shrinks when it is contracting to fit into space
    fn flexShrink(): f32 {
        return _.style.flex_shrink;
    }

    // --- GridContainerStyle ---
    fn gridTemplateRows(): []const TrackSizingFunction {
        return _.style.grid_template_rows;
    }

    // Defines the track sizing functions (widths) of the grid columns
    fn gridTemplateColumns(): []const TrackSizingFunction {
        return _.style.grid_template_columns;
    }

    // Defines the size of implicitly created rows
    fn gridAutoRows(): TrackSizingFunction {
        return _.style.grid_auto_rows;
    }

    // Defined the size of implicitly created columns
    fn gridAutoColumns(): TrackSizingFunction {
        return _.style.grid_auto_columns;
    }

    // The type of custom identifiers used to identify named grid lines and areas
    fn gridTemplateAreas(): []const string {
        return _.style.grid_template_areas;
    }

    // Defines the line names for row lines
    fn gridTemplateColumnNames(): []const NamedGridLine {
        return _.style.grid_template_column_names;
    }

    // Defines the size of implicitly created rows
    fn gridTemplateRowNames(): []const NamedGridLine {
        return _.style.grid_template_row_names;
    }

    // Controls how items get placed into the grid for auto-placed items
    fn gridAutoFlow(): GridAutoFlow {
        return _.style.grid_auto_flow;
    }
}
