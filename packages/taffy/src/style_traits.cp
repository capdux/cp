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
pub trait CoreStyle {
    /// Which box generation mode should be used (`Normal` or `None`).
    fn boxGenerationMode(): BoxGenerationMode {
        return .Normal;
    }

    /// Whether this box participates in its parent's block formatting context (`display: block`).
    fn isBlock(): bool {
        return false;
    }

    /// Whether this box is a replaced element (e.g. `img`, `video`, `canvas`).
    fn isReplaced(): bool {
        return false;
    }

    /// Whether this box is a compressible replaced element (replaced or form control with intrinsic size).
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
pub trait OofItemStyle {
    /// Block-axis self alignment within the inset-modified containing block.
    fn alignSelf(): AlignSelf {
        return .Auto;
    }

    /// Inline-axis self alignment within the inset-modified containing block.
    fn justifySelf(): AlignSelf {
        return .Auto;
    }

    /// Whether this box is a table wrapper box.
    fn isTable(): bool {
        return false;
    }

    /// Grid row placement when the containing block is a CSS Grid container.
    fn gridRow(): Line<GridPlacement> {
        return Line<GridPlacement>{ start: GridPlacement.auto(), end: GridPlacement.auto() };
    }

    /// Grid column placement when the containing block is a CSS Grid container.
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
    fn alignSelf(): AlignSelf {
        return .Auto;
    }

    /// Inline-axis alignment for out-of-flow children (`justify-self`).
    fn justifySelf(): AlignSelf {
        return .Auto;
    }

    /// Block-axis content alignment (`align-content`), used for IFC/BFC checks.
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
    fn alignSelf(): AlignSelf {
        return .Auto;
    }

    /// Inline-axis self alignment (`justify-self`).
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
pub struct StyleView {
    style: Style = Style.default();

    static fn from(s: Style): StyleView {
        return StyleView{ style: s };
    }

    static fn default(): StyleView {
        return StyleView{ style: Style.default() };
    }

    // --- CoreStyle ---
    fn boxGenerationMode(): BoxGenerationMode {
        return _.style.box_generation_mode;
    }

    fn isBlock(): bool {
        return _.style.display == .Block;
    }

    fn isReplaced(): bool {
        return _.style.isReplaced();
    }

    fn isCompressibleReplaced(): bool {
        return _.style.isCompressibleReplaced();
    }

    fn boxSizing(): BoxSizing {
        return _.style.box_sizing;
    }

    fn direction(): Direction {
        return _.style.direction;
    }

    fn overflow(): Point<Overflow> {
        return _.style.overflow;
    }

    fn scrollbarWidth(): f32 {
        return _.style.scrollbar_width;
    }

    fn position(): Position {
        return _.style.position;
    }

    fn inset(): Rect<LengthPercentageAuto> {
        return _.style.inset;
    }

    fn isContainingBlock(): ContainingBlockClaims {
        return _.style.containingBlockClaims();
    }

    fn size(): Size<Dimension> {
        return _.style.size;
    }

    fn minSize(): Size<Dimension> {
        return _.style.min_size;
    }

    fn maxSize(): Size<Dimension> {
        return _.style.max_size;
    }

    fn aspectRatio(): f32? {
        return _.style.aspect_ratio;
    }

    fn margin(): Rect<LengthPercentageAuto> {
        return _.style.margin;
    }

    fn padding(): Rect<LengthPercentage> {
        return _.style.padding;
    }

    fn border(): Rect<LengthPercentage> {
        return _.style.border;
    }

    fn contain(): Contain {
        return _.style.contain;
    }

    // --- OofItemStyle / BlockItemStyle / FlexboxItemStyle / GridItemStyle ---
    fn alignSelf(): AlignSelf {
        return _.style.align_self;
    }

    fn justifySelf(): AlignSelf {
        return _.style.justify_self;
    }

    fn isTable(): bool {
        return _.style.display == .Table;
    }

    fn gridRow(): Line<GridPlacement> {
        return _.style.grid_row;
    }

    fn gridColumn(): Line<GridPlacement> {
        return _.style.grid_column;
    }

    // --- BlockContainerStyle & BlockItemStyle ---
    fn textAlign(): TextAlign {
        return _.style.text_align;
    }

    fn float(): Float {
        return _.style.float;
    }

    fn clear(): Clear {
        return _.style.clear;
    }

    // --- FlexboxContainerStyle & FlexboxItemStyle ---
    fn flexDirection(): FlexDirection {
        return _.style.flex_direction;
    }

    fn flexWrap(): FlexWrap {
        return _.style.flex_wrap;
    }

    fn flexLineCount(): u16 {
        return _.style.flex_line_count;
    }

    fn gap(): Size<LengthPercentage> {
        return _.style.gap;
    }

    fn alignContent(): AlignContent? {
        return _.style.align_content;
    }

    fn alignItems(): AlignItems? {
        return _.style.align_items;
    }

    fn justifyContent(): JustifyContent? {
        return _.style.justify_content;
    }

    fn justifyItems(): AlignItems? {
        return _.style.justify_items;
    }

    fn flexBasis(): Dimension {
        return _.style.flex_basis;
    }

    fn flexGrow(): f32 {
        return _.style.flex_grow;
    }

    fn flexShrink(): f32 {
        return _.style.flex_shrink;
    }

    // --- GridContainerStyle ---
    fn gridTemplateRows(): []const TrackSizingFunction {
        return _.style.grid_template_rows;
    }

    fn gridTemplateColumns(): []const TrackSizingFunction {
        return _.style.grid_template_columns;
    }

    fn gridAutoRows(): TrackSizingFunction {
        return _.style.grid_auto_rows;
    }

    fn gridAutoColumns(): TrackSizingFunction {
        return _.style.grid_auto_columns;
    }

    fn gridTemplateAreas(): []const string {
        return _.style.grid_template_areas;
    }

    fn gridTemplateColumnNames(): []const NamedGridLine {
        return _.style.grid_template_column_names;
    }

    fn gridTemplateRowNames(): []const NamedGridLine {
        return _.style.grid_template_row_names;
    }

    fn gridAutoFlow(): GridAutoFlow {
        return _.style.grid_auto_flow;
    }
}
