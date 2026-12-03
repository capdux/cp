// Source: 1:1 port from vendor/taffy/src/{geometry.rs, style/*.rs, compute/grid/types/*.rs, util/debug.rs} | Synced: 2026-12-04
// Generic operator/conversion traits, 1:1 trait impl boilerplates across all Taffy modules,
// compile-time feature flag gates (@cfg), and conditional debug logging utilities.

import { Point, Size, Rect, Line, AvailableSpace, Layout } from "./geometry.cp";
import * as style_mod from "./style.cp";
import {
    Style,
    BoxGenerationMode,
    Dimension,
    DimensionKind,
    LengthPercentage,
    LengthPercentageKind,
    LengthPercentageAuto,
    LengthPercentageAutoKind,
    TrackSizingFunction,
    TrackSizingKind,
    GridPlacement,
    FloatDirection,
} from "./style.cp";
import { ParseError, CssParseError, RepetitionCount, parseRepetitionCount } from "./style_parse.cp";
import { NodeId, TaffyError } from "./store.cp";
import { LayoutInput, CacheKey, LayoutCache, SizingMode } from "./cache.cp";
import { AbsoluteAxis, RequestedAxis } from "./traits.cp";
import { FloatInsets, FloatContext } from "./float.cp";
import { BlockFormattingContext } from "./block.cp";
import { TaffyTree } from "./tree.cp";

// ============================================================================
// 1. Compile-Time Feature Flags (mirroring vendor/taffy/Cargo.toml features)
// ============================================================================

/// Enables CSS Flexbox layout algorithm and flex style properties.
pub const FEATURE_FLEXBOX: bool = true;
/// Enables CSS Grid layout algorithm, grid track sizing, and grid coordinate types.
pub const FEATURE_GRID: bool = true;
/// Enables CSS Block layout algorithm and BlockFormattingContext.
pub const FEATURE_BLOCK_LAYOUT: bool = true;
/// Enables CSS Float layout support (FloatInsets, FloatContext, clearance).
pub const FEATURE_FLOAT_LAYOUT: bool = true;
/// Enables content_size tracking in Layout and LayoutOutput.
pub const FEATURE_CONTENT_SIZE: bool = true;
/// Enables CSS calc() evaluation support in CompactLength.
pub const FEATURE_CALC: bool = true;
/// Enables CSS string parsing for style values and grid tracks.
pub const FEATURE_PARSE: bool = true;
/// Enables balanced flex-wrap line distribution.
pub const FEATURE_FLEXBOX_BALANCE: bool = true;
/// Enables the high-level TaffyTree arena API.
pub const FEATURE_TAFFY_TREE: bool = true;
/// Enables verbose recursive layout debug logging (default: false for zero overhead).
pub const FEATURE_DEBUG: bool = false;

// ============================================================================
// 2. Core Generic Operator & Conversion Traits
// ============================================================================

/// Value-to-value conversion while consuming the input value (mirrors `core::convert::From<T>`).
pub trait From<T> {
    /// Converts to this type from the input type.
    static fn from(val: T): Self;
}

/// Fallible value-to-value conversion returning `Self?` (mirrors `core::convert::TryFrom<T>`).
pub trait TryFrom<T> {
    /// Performs the conversion, returning `null` if the input cannot be represented.
    static fn tryFrom(val: T): Self?;
}

/// The addition operator `+` (mirrors `core::ops::Add<Rhs>`).
pub trait Add<Rhs> {
    /// Performs the `+` operation.
    fn add(rhs: Rhs): Self;
}

/// The subtraction operator `-` (mirrors `core::ops::Sub<Rhs>`).
pub trait Sub<Rhs> {
    /// Performs the `-` operation.
    fn sub(rhs: Rhs): Self;
}

/// The multiplication operator `*` (mirrors `core::ops::Mul<Rhs>`).
pub trait Mul<Rhs> {
    /// Performs the `*` operation.
    fn mul(rhs: Rhs): Self;
}

/// The division operator `/` (mirrors `core::ops::Div<Rhs>`).
pub trait Div<Rhs> {
    /// Performs the `/` operation.
    fn div(rhs: Rhs): Self;
}

/// The addition assignment operator `+=` (mirrors `core::ops::AddAssign<Rhs>`).
pub trait AddAssign<Rhs> {
    /// Performs the `+=` operation in place.
    fn addAssign(*_, rhs: Rhs);
}

/// A trait for giving a type a useful default value (mirrors `core::default::Default`).
pub trait Default {
    /// Returns the default value for this type.
    static fn default(): Self;
}

/// Format trait for human-readable display output (mirrors `core::fmt::Display`).
pub trait Display {
    /// Formats the value as a string slice.
    fn fmt(): []const u8;
}

/// Used for indexing operations (`container[index]`) in immutable contexts (mirrors `core::ops::Index<Idx>`).
pub trait Index<Idx> {
    /// Performs the indexing operation.
    fn index(idx: Idx): f32;
}

// ============================================================================
// 3. Concrete Type Aliases & Companion Wrapper Structs for 1:1 Trait Alignment
// ============================================================================

/// Alias for `style.Display` enum to avoid name collision with the `Display` formatting trait.
pub type StyleDisplay = style_mod.Display;

/// Concrete `Rect<f32>` alias for generic trait instantiation.
pub type RectF32 = Rect<f32>;

/// Concrete `Size<f32>` alias for generic trait instantiation.
pub type SizeF32 = Size<f32>;

/// Concrete `Point<f32>` alias for generic trait instantiation.
pub type PointF32 = Point<f32>;

/// Concrete `Point<bool>` alias for generic trait instantiation.
pub type PointBool = Point<bool>;

/// Concrete `Line<GridPlacement>` alias for generic trait instantiation.
@cfg(FEATURE_GRID)
pub type GridPlacementLine = Line<GridPlacement>;

/// Expanded representation of `LengthPercentage` (mirrors `style::dimension::ExpandedLengthPercentage`).
pub struct ExpandedLengthPercentage {
    kind: LengthPercentageKind = .Length;
    value: f32 = 0.0;
}

/// Expanded representation of `LengthPercentageAuto` (mirrors `style::dimension::ExpandedLengthPercentageAuto`).
pub struct ExpandedLengthPercentageAuto {
    kind: LengthPercentageAutoKind = .Auto;
    value: f32 = 0.0;
}

/// Expanded representation of `Dimension` (mirrors `style::dimension::ExpandedDimension`).
pub struct ExpandedDimension {
    kind: DimensionKind = .Auto;
    value: f32 = 0.0;
}

/// Input pair `(Rect<f32>, Point<bool>)` used to construct `ScrollableOverflow`.
pub struct OverflowInit {
    rect: RectF32 = RectF32{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    reversed: PointBool = PointBool{ x: false, y: false };
}

/// Scrollable overflow region and axis reversal flags (mirrors `tree::layout::ScrollableOverflow`).
pub struct ScrollableOverflow {
    rect: RectF32 = RectF32{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    reversed: PointBool = PointBool{ x: false, y: false };

    /// Zero scrollable overflow on all sides.
    static fn zero(): ScrollableOverflow {
        return ScrollableOverflow{
            rect: RectF32{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 },
            reversed: PointBool{ x: false, y: false },
        };
    }

    /// Construct a `ScrollableOverflow` from its overflow rect and axis reversal flags.
    static fn new(rect: RectF32, reversed: PointBool): ScrollableOverflow {
        return ScrollableOverflow{
            rect: rect,
            reversed: reversed,
        };
    }
}

/// Packed layout cache mode bits (mirrors `tree::cache::CacheMode`).
pub struct CacheMode {
    bits: u8 = 0;

    /// Set if the sizing mode is `SizingMode.InherentSize`.
    static const INHERENT_SIZE_BIT: u8 = 1;
    /// Set if the node's top margin is collapsible.
    static const COLLAPSIBLE_START_MARGIN_BIT: u8 = 2;
    /// Set if the node's bottom margin is collapsible.
    static const COLLAPSIBLE_END_MARGIN_BIT: u8 = 4;

    /// Initial empty cache mode.
    static fn initial(): CacheMode {
        return CacheMode{ bits: 0 };
    }
}

/// Global configuration values for a `TaffyTree` instance (mirrors `tree::taffy_tree::TaffyConfig`).
@cfg(FEATURE_TAFFY_TREE)
pub struct TaffyConfig {
    /// Whether to round layout values to integer pixels.
    use_rounding: bool = true;
}

/// Slotmap-compatible key wrapper for `NodeId` conversions (mirrors `slotmap::DefaultKey`).
pub struct DefaultKey {
    raw: u64 = 0;

    /// Create a `DefaultKey` from raw bits.
    static fn fromRaw(raw: u64): DefaultKey {
        return DefaultKey{ raw: raw };
    }
}

/// Basic CSS parse error wrapper (mirrors `cssparser::BasicParseError`).
@cfg(FEATURE_PARSE)
pub struct BasicParseError {
    kind: CssParseError = CssParseError.UnexpectedToken;
    offset: usize = 0;
}

/// Minimum track sizing function wrapper (mirrors `style::grid::MinTrackSizingFunction`).
@cfg(FEATURE_GRID)
pub struct MinTrackSizingFunction {
    inner: TrackSizingFunction = TrackSizingFunction.auto();

    /// Construct a fixed length minimum track sizing function.
    static fn length(v: f32): MinTrackSizingFunction {
        return MinTrackSizingFunction{ inner: TrackSizingFunction.length(v) };
    }

    /// Construct a percentage minimum track sizing function.
    static fn percent(v: f32): MinTrackSizingFunction {
        return MinTrackSizingFunction{ inner: TrackSizingFunction.percent(v) };
    }

    /// Construct an `auto` minimum track sizing function.
    static fn auto(): MinTrackSizingFunction {
        return MinTrackSizingFunction{ inner: TrackSizingFunction.auto() };
    }
}

/// Maximum track sizing function wrapper (mirrors `style::grid::MaxTrackSizingFunction`).
@cfg(FEATURE_GRID)
pub struct MaxTrackSizingFunction {
    inner: TrackSizingFunction = TrackSizingFunction.auto();

    /// Construct a fixed length maximum track sizing function.
    static fn length(v: f32): MaxTrackSizingFunction {
        return MaxTrackSizingFunction{ inner: TrackSizingFunction.length(v) };
    }

    /// Construct a percentage maximum track sizing function.
    static fn percent(v: f32): MaxTrackSizingFunction {
        return MaxTrackSizingFunction{ inner: TrackSizingFunction.percent(v) };
    }

    /// Construct an `auto` maximum track sizing function.
    static fn auto(): MaxTrackSizingFunction {
        return MaxTrackSizingFunction{ inner: TrackSizingFunction.auto() };
    }
}

/// Expanded form of `MinTrackSizingFunction` (mirrors `style::grid::ExpandedMinTrackSizingFunction`).
@cfg(FEATURE_GRID)
pub struct ExpandedMinTrackSizingFunction {
    kind: TrackSizingKind = .Auto;
    value: f32 = 0.0;
}

/// Expanded form of `MaxTrackSizingFunction` (mirrors `style::grid::ExpandedMaxTrackSizingFunction`).
@cfg(FEATURE_GRID)
pub struct ExpandedMaxTrackSizingFunction {
    kind: TrackSizingKind = .Auto;
    value: f32 = 0.0;
}

/// Concrete `MinMax<MinTrackSizingFunction, MaxTrackSizingFunction>` pair.
@cfg(FEATURE_GRID)
pub struct TrackMinMax {
    min: MinTrackSizingFunction = MinTrackSizingFunction{};
    max: MaxTrackSizingFunction = MaxTrackSizingFunction{};
}

/// Single component in a CSS Grid template track list (mirrors `style::grid::GridTemplateComponent`).
@cfg(FEATURE_GRID)
pub struct GridTemplateComponent {
    track: TrackSizingFunction = TrackSizingFunction.auto();
}

/// Error returned when parsing an invalid `RepetitionCount` string (mirrors `style::grid::InvalidStringRepetitionValue`).
@cfg(FEATURE_GRID)
pub struct InvalidStringRepetitionValue {
    raw: string = "";
}

/// Grid template tracks container (mirrors `style::grid::GridTemplateTracks`).
@cfg(FEATURE_GRID)
pub struct GridTemplateTracks {
    tracks: []const TrackSizingFunction = [];
}

/// Maximum grid tracks in each direction from OriginZero line 0.
@cfg(FEATURE_GRID)
pub const MAX_GRID_TRACKS: u16 = 10000;

/// Lowest valid grid line in OriginZero coordinates.
@cfg(FEATURE_GRID)
pub const MIN_OZ_LINE: i16 = -10000;

/// Highest valid grid line in OriginZero coordinates.
@cfg(FEATURE_GRID)
pub const MAX_OZ_LINE: i16 = 10000;

/// Represents a grid line position in "CSS Grid Line" coordinates (mirrors `compute::grid::types::coordinates::GridLine`).
/// Line 1 is the start edge of the explicit grid; line -1 is the end edge; 0 is invalid.
@cfg(FEATURE_GRID)
pub struct GridLine {
    value: i16 = 0;

    /// Returns the underlying `i16` coordinate.
    fn asI16(): i16 {
        return _.value;
    }

    /// Convert into OriginZero coordinates using the specified explicit track count.
    fn intoOriginZeroLine(explicit_track_count: u16): OriginZeroLine {
        const explicit_line_count: i32 = (explicit_track_count as i32) + 1;
        let oz_line: i32 = 0;
        if (_.value > 0) {
            oz_line = (_.value as i32) - 1;
        } else if (_.value < 0) {
            oz_line = (_.value as i32) + explicit_line_count;
        }
        return OriginZeroLine.clamped(oz_line);
    }
}

/// Represents a grid line position in "OriginZero" coordinates (mirrors `compute::grid::types::coordinates::OriginZeroLine`).
/// Line 0 is the start edge of the explicit grid; positive lines go forward; negative lines go backward.
@cfg(FEATURE_GRID)
pub struct OriginZeroLine {
    value: i16 = 0;

    /// Create an `OriginZeroLine`, clamping into `[-MAX_GRID_TRACKS, MAX_GRID_TRACKS]`.
    static fn clamped(line: i32): OriginZeroLine {
        let clamped_val = line;
        if (clamped_val < (MIN_OZ_LINE as i32)) {
            clamped_val = MIN_OZ_LINE as i32;
        } else if (clamped_val > (MAX_OZ_LINE as i32)) {
            clamped_val = MAX_OZ_LINE as i32;
        }
        return OriginZeroLine{ value: clamped_val as i16 };
    }

    /// Convert back into "CSS Grid Line" coordinates using the specified explicit track count.
    fn intoGridLine(explicit_track_count: u16): GridLine {
        const explicit_line_count: i16 = (explicit_track_count + 1) as i16;
        if (_.value >= 0) {
            return GridLine{ value: _.value + 1 };
        }
        return GridLine{ value: _.value - explicit_line_count };
    }
}

// ============================================================================
// 4. Geometry Operator & Conversion Impls (vendor/taffy/src/geometry.rs) [6]
// ============================================================================

/// Generic `Add` impl for `Rect<f32> + Rect<f32>` (from `geometry.rs:135`).
impl Add<RectF32> for RectF32 {
    fn add(rhs: RectF32): RectF32 {
        return RectF32{
            left: _.left + rhs.left,
            right: _.right + rhs.right,
            top: _.top + rhs.top,
            bottom: _.bottom + rhs.bottom,
        };
    }
}

/// Component-wise addition of two `FloatInsets` (from `geometry.rs:405`).
@cfg(FEATURE_FLOAT_LAYOUT)
impl Add<FloatInsets> for FloatInsets {
    fn add(rhs: FloatInsets): FloatInsets {
        return FloatInsets{
            left: _.left + rhs.left,
            right: _.right + rhs.right,
        };
    }
}

/// Generic `Add` impl for `Size<f32> + Size<f32>` (from `geometry.rs:425`).
impl Add<SizeF32> for SizeF32 {
    fn add(rhs: SizeF32): SizeF32 {
        return SizeF32{
            width: _.width + rhs.width,
            height: _.height + rhs.height,
        };
    }
}

/// Generic `Sub` impl for `Size<f32> - Size<f32>` (from `geometry.rs:434`).
impl Sub<SizeF32> for SizeF32 {
    fn sub(rhs: SizeF32): SizeF32 {
        return SizeF32{
            width: _.width - rhs.width,
            height: _.height - rhs.height,
        };
    }
}

/// Generic `Add` impl for `Point<f32> + Point<f32>` (from `geometry.rs:734`).
impl Add<PointF32> for PointF32 {
    fn add(rhs: PointF32): PointF32 {
        return PointF32{
            x: _.x + rhs.x,
            y: _.y + rhs.y,
        };
    }
}

/// Convert a `Point<f32>` into a `Size<f32>` (`x -> width`, `y -> height`) (from `geometry.rs:803`).
impl From<PointF32> for SizeF32 {
    static fn from(val: PointF32): SizeF32 {
        return SizeF32{
            width: val.x,
            height: val.y,
        };
    }
}

// ============================================================================
// 5. CSS Parse Error Impls (vendor/taffy/src/util/parse.rs) [3]
// ============================================================================

/// Format `ParseError` as a diagnostic string (from `util/parse.rs:17`).
@cfg(FEATURE_PARSE)
impl Display for ParseError {
    fn fmt(): []const u8 {
        return _.message;
    }
}

/// Convert a `CssParseError` kind into a `ParseError` (from `util/parse.rs:22`).
@cfg(FEATURE_PARSE)
impl From<CssParseError> for ParseError {
    static fn from(val: CssParseError): ParseError {
        return ParseError.fromKind(val, 0);
    }
}

/// Convert a `BasicParseError` into a `ParseError` (from `util/parse.rs:27`).
@cfg(FEATURE_PARSE)
impl From<BasicParseError> for ParseError {
    static fn from(val: BasicParseError): ParseError {
        return ParseError.fromKind(val.kind, val.offset);
    }
}

// ============================================================================
// 6. AvailableSpace Conversion Impls (vendor/taffy/src/style/available_space.rs) [2]
// ============================================================================

/// Convert a definite `f32` pixel constraint into `AvailableSpace.Definite` (from `style/available_space.rs:137`).
impl From<f32> for AvailableSpace {
    static fn from(val: f32): AvailableSpace {
        return AvailableSpace.definite(val);
    }
}

/// Convert an optional `f32?` into `AvailableSpace` (`v -> Definite(v)`, `null -> MaxContent`) (from `style/available_space.rs:143`).
impl From<f32?> for AvailableSpace {
    static fn from(val: f32?): AvailableSpace {
        if (v := val) {
            return AvailableSpace.definite(v);
        }
        return AvailableSpace.maxContent();
    }
}

// ============================================================================
// 7. Dimension & LengthPercentage Impls (vendor/taffy/src/style/dimension.rs) [9]
// ============================================================================

/// Expand `LengthPercentage` into `ExpandedLengthPercentage` (from `style/dimension.rs:112`).
impl From<LengthPercentage> for ExpandedLengthPercentage {
    static fn from(val: LengthPercentage): ExpandedLengthPercentage {
        return ExpandedLengthPercentage{
            kind: val.kind,
            value: val.value,
        };
    }
}

/// Compact `ExpandedLengthPercentage` back into `LengthPercentage` (from `style/dimension.rs:118`).
impl From<ExpandedLengthPercentage> for LengthPercentage {
    static fn from(val: ExpandedLengthPercentage): LengthPercentage {
        return LengthPercentage{
            kind: val.kind,
            value: val.value,
        };
    }
}

/// Widen `LengthPercentage` into `LengthPercentageAuto` (from `style/dimension.rs:167`).
impl From<LengthPercentage> for LengthPercentageAuto {
    static fn from(val: LengthPercentage): LengthPercentageAuto {
        if (val.kind == .Length) {
            return LengthPercentageAuto.length(val.value);
        }
        return LengthPercentageAuto.percent(val.value);
    }
}

/// Expand `LengthPercentageAuto` into `ExpandedLengthPercentageAuto` (from `style/dimension.rs:290`).
impl From<LengthPercentageAuto> for ExpandedLengthPercentageAuto {
    static fn from(val: LengthPercentageAuto): ExpandedLengthPercentageAuto {
        return ExpandedLengthPercentageAuto{
            kind: val.kind,
            value: val.value,
        };
    }
}

/// Compact `ExpandedLengthPercentageAuto` back into `LengthPercentageAuto` (from `style/dimension.rs:296`).
impl From<ExpandedLengthPercentageAuto> for LengthPercentageAuto {
    static fn from(val: ExpandedLengthPercentageAuto): LengthPercentageAuto {
        return LengthPercentageAuto{
            kind: val.kind,
            value: val.value,
        };
    }
}

/// Widen `LengthPercentage` into `Dimension` (from `style/dimension.rs:346`).
impl From<LengthPercentage> for Dimension {
    static fn from(val: LengthPercentage): Dimension {
        if (val.kind == .Length) {
            return Dimension.length(val.value);
        }
        return Dimension.percent(val.value);
    }
}

/// Widen `LengthPercentageAuto` into `Dimension` (from `style/dimension.rs:351`).
impl From<LengthPercentageAuto> for Dimension {
    static fn from(val: LengthPercentageAuto): Dimension {
        if (val.kind == .Length) {
            return Dimension.length(val.value);
        }
        if (val.kind == .Percent) {
            return Dimension.percent(val.value);
        }
        return Dimension.auto();
    }
}

/// Expand `Dimension` into `ExpandedDimension` (from `style/dimension.rs:615`).
impl From<Dimension> for ExpandedDimension {
    static fn from(val: Dimension): ExpandedDimension {
        return ExpandedDimension{
            kind: val.kind,
            value: val.value,
        };
    }
}

/// Compact `ExpandedDimension` back into `Dimension` (from `style/dimension.rs:621`).
impl From<ExpandedDimension> for Dimension {
    static fn from(val: ExpandedDimension): Dimension {
        return Dimension{
            kind: val.kind,
            value: val.value,
        };
    }
}

// ============================================================================
// 8. Core Style Impls (vendor/taffy/src/style/mod.rs) [4]
// ============================================================================

/// Default `Display` mode respecting feature precedence: Flex -> Grid -> Block -> None (from `style/mod.rs:286`).
impl Default for StyleDisplay {
    static fn default(): StyleDisplay {
        if (FEATURE_FLEXBOX) {
            return StyleDisplay.Flex;
        }
        if (FEATURE_GRID) {
            return StyleDisplay.Grid;
        }
        if (FEATURE_BLOCK_LAYOUT) {
            return StyleDisplay.Block;
        }
        return StyleDisplay.None;
    }
}

/// Format `Display` as an uppercase CSS layout mode label (from `style/mod.rs:305`).
impl Display for StyleDisplay {
    fn fmt(): []const u8 {
        return switch (_) {
            .None => "NONE",
            .Block => "BLOCK",
            .Flex => "FLEX",
            .Grid => "GRID",
            .Table => "TABLE",
            .TableRow => "TABLE-ROW",
            .TableCell => "TABLE-CELL",
            .TableRowGroup => "TABLE-ROW-GROUP",
            .TableHeaderGroup => "TABLE-HEADER-GROUP",
            .TableFooterGroup => "TABLE-FOOTER-GROUP",
            .TableCaption => "TABLE-CAPTION",
        };
    }
}

/// Default `BoxGenerationMode` (`Normal`) (from `style/mod.rs:337`).
impl Default for BoxGenerationMode {
    static fn default(): BoxGenerationMode {
        return BoxGenerationMode.Normal;
    }
}

/// Default `Style` instance (from `style/mod.rs:953`).
impl Default for Style {
    static fn default(): Style {
        return Style{};
    }
}

// ============================================================================
// 9. TaffyTree Impls (vendor/taffy/src/tree/taffy_tree.rs) [3]
// ============================================================================

/// Format `TaffyError` as a human-readable diagnostic string (from `tree/taffy_tree.rs:61`).
@cfg(FEATURE_TAFFY_TREE)
impl Display for TaffyError {
    fn fmt(): []const u8 {
        if (_ == TaffyError.InvalidNode) {
            return "Supplied Node is not in the TaffyTree instance";
        }
        if (_ == TaffyError.ChildIndexOutOfBounds) {
            return "Child index is out of bounds for parent node";
        }
        return "Out of memory in TaffyTree";
    }
}

/// Default `TaffyConfig` (`use_rounding: true`) (from `tree/taffy_tree.rs:86`).
@cfg(FEATURE_TAFFY_TREE)
impl Default for TaffyConfig {
    static fn default(): TaffyConfig {
        return TaffyConfig{ use_rounding: true };
    }
}

/// Default empty `TaffyTree` (from `tree/taffy_tree.rs:172`).
@cfg(FEATURE_TAFFY_TREE)
impl Default for TaffyTree {
    static fn default(): TaffyTree {
        return TaffyTree.init();
    }
}

// ============================================================================
// 10. Layout & Axis Impls (vendor/taffy/src/tree/layout.rs) [5]
// ============================================================================

/// Construct `ScrollableOverflow` from `(Rect<f32>, Point<bool>)` (from `tree/layout.rs:83`).
impl From<OverflowInit> for ScrollableOverflow {
    static fn from(val: OverflowInit): ScrollableOverflow {
        return ScrollableOverflow.new(val.rect, val.reversed);
    }
}

/// Default zero `ScrollableOverflow` (from `tree/layout.rs:90`).
impl Default for ScrollableOverflow {
    static fn default(): ScrollableOverflow {
        return ScrollableOverflow.zero();
    }
}

/// Widen `AbsoluteAxis` into `RequestedAxis` (from `tree/layout.rs:212`).
impl From<AbsoluteAxis> for RequestedAxis {
    static fn from(val: AbsoluteAxis): RequestedAxis {
        return switch (val) {
            .Horizontal => .Horizontal,
            .Vertical => .Vertical,
        };
    }
}

/// Fallibly narrow `RequestedAxis` into `AbsoluteAxis` (`Both -> null`) (from `tree/layout.rs:220`).
impl TryFrom<RequestedAxis> for AbsoluteAxis {
    static fn tryFrom(val: RequestedAxis): AbsoluteAxis? {
        return switch (val) {
            .Horizontal => .Horizontal,
            .Vertical => .Vertical,
            .Both => null,
        };
    }
}

/// Default zero `Layout` (from `tree/layout.rs:720`).
impl Default for Layout {
    static fn default(): Layout {
        return Layout.zero();
    }
}

// ============================================================================
// 11. NodeId Conversion Impls (vendor/taffy/src/tree/node.rs) [6]
// ============================================================================

/// Convert `u64` raw handle into `NodeId` (from `tree/node.rs:21`).
impl From<u64> for NodeId {
    static fn from(val: u64): NodeId {
        return val as u32;
    }
}

/// Convert `NodeId` into `u64` raw handle (from `tree/node.rs:27`).
impl From<NodeId> for u64 {
    static fn from(val: NodeId): u64 {
        return val as u64;
    }
}

/// Convert `usize` index into `NodeId` (from `tree/node.rs:33`).
impl From<usize> for NodeId {
    static fn from(val: usize): NodeId {
        return val as u32;
    }
}

/// Convert `NodeId` into `usize` index (from `tree/node.rs:39`).
impl From<NodeId> for usize {
    static fn from(val: NodeId): usize {
        return val as usize;
    }
}

/// Convert `DefaultKey` into `NodeId` (from `tree/node.rs:47`).
impl From<DefaultKey> for NodeId {
    static fn from(val: DefaultKey): NodeId {
        return val.raw as u32;
    }
}

/// Convert `NodeId` into `DefaultKey` (from `tree/node.rs:55`).
impl From<NodeId> for DefaultKey {
    static fn from(val: NodeId): DefaultKey {
        return DefaultKey.fromRaw(val as u64);
    }
}

// ============================================================================
// 12. Grid Style & Track Sizing Impls (vendor/taffy/src/style/grid.rs) [21]
// ============================================================================

/// Default `Line<GridPlacement>` with `Auto` start and end (from `style/grid.rs:716`).
@cfg(FEATURE_GRID)
impl Default for GridPlacementLine {
    static fn default(): GridPlacementLine {
        return GridPlacementLine{
            start: GridPlacement.auto(),
            end: GridPlacement.auto(),
        };
    }
}

/// Convert `LengthPercentage` into `MaxTrackSizingFunction` (from `style/grid.rs:762`).
@cfg(FEATURE_GRID)
impl From<LengthPercentage> for MaxTrackSizingFunction {
    static fn from(val: LengthPercentage): MaxTrackSizingFunction {
        if (val.kind == .Length) {
            return MaxTrackSizingFunction.length(val.value);
        }
        return MaxTrackSizingFunction.percent(val.value);
    }
}

/// Convert `LengthPercentageAuto` into `MaxTrackSizingFunction` (from `style/grid.rs:767`).
@cfg(FEATURE_GRID)
impl From<LengthPercentageAuto> for MaxTrackSizingFunction {
    static fn from(val: LengthPercentageAuto): MaxTrackSizingFunction {
        if (val.kind == .Length) {
            return MaxTrackSizingFunction.length(val.value);
        }
        if (val.kind == .Percent) {
            return MaxTrackSizingFunction.percent(val.value);
        }
        return MaxTrackSizingFunction.auto();
    }
}

/// Convert `Dimension` into `MaxTrackSizingFunction` (from `style/grid.rs:772`).
@cfg(FEATURE_GRID)
impl From<Dimension> for MaxTrackSizingFunction {
    static fn from(val: Dimension): MaxTrackSizingFunction {
        if (val.kind == .Length) {
            return MaxTrackSizingFunction.length(val.value);
        }
        if (val.kind == .Percent) {
            return MaxTrackSizingFunction.percent(val.value);
        }
        return MaxTrackSizingFunction.auto();
    }
}

/// Convert `MinTrackSizingFunction` into `MaxTrackSizingFunction` (from `style/grid.rs:784`).
@cfg(FEATURE_GRID)
impl From<MinTrackSizingFunction> for MaxTrackSizingFunction {
    static fn from(val: MinTrackSizingFunction): MaxTrackSizingFunction {
        return MaxTrackSizingFunction{ inner: val.inner };
    }
}

/// Expand `MaxTrackSizingFunction` into `ExpandedMaxTrackSizingFunction` (from `style/grid.rs:1146`).
@cfg(FEATURE_GRID)
impl From<MaxTrackSizingFunction> for ExpandedMaxTrackSizingFunction {
    static fn from(val: MaxTrackSizingFunction): ExpandedMaxTrackSizingFunction {
        return ExpandedMaxTrackSizingFunction{
            kind: val.inner.kind,
            value: val.inner.value,
        };
    }
}

/// Compact `ExpandedMaxTrackSizingFunction` into `MaxTrackSizingFunction` (from `style/grid.rs:1152`).
@cfg(FEATURE_GRID)
impl From<ExpandedMaxTrackSizingFunction> for MaxTrackSizingFunction {
    static fn from(val: ExpandedMaxTrackSizingFunction): MaxTrackSizingFunction {
        return MaxTrackSizingFunction{
            inner: TrackSizingFunction{
                kind: val.kind,
                value: val.value,
            },
        };
    }
}

/// Convert `LengthPercentage` into `MinTrackSizingFunction` (from `style/grid.rs:1201`).
@cfg(FEATURE_GRID)
impl From<LengthPercentage> for MinTrackSizingFunction {
    static fn from(val: LengthPercentage): MinTrackSizingFunction {
        if (val.kind == .Length) {
            return MinTrackSizingFunction.length(val.value);
        }
        return MinTrackSizingFunction.percent(val.value);
    }
}

/// Convert `LengthPercentageAuto` into `MinTrackSizingFunction` (from `style/grid.rs:1206`).
@cfg(FEATURE_GRID)
impl From<LengthPercentageAuto> for MinTrackSizingFunction {
    static fn from(val: LengthPercentageAuto): MinTrackSizingFunction {
        if (val.kind == .Length) {
            return MinTrackSizingFunction.length(val.value);
        }
        if (val.kind == .Percent) {
            return MinTrackSizingFunction.percent(val.value);
        }
        return MinTrackSizingFunction.auto();
    }
}

/// Convert `Dimension` into `MinTrackSizingFunction` (from `style/grid.rs:1211`).
@cfg(FEATURE_GRID)
impl From<Dimension> for MinTrackSizingFunction {
    static fn from(val: Dimension): MinTrackSizingFunction {
        if (val.kind == .Length) {
            return MinTrackSizingFunction.length(val.value);
        }
        if (val.kind == .Percent) {
            return MinTrackSizingFunction.percent(val.value);
        }
        return MinTrackSizingFunction.auto();
    }
}

/// Convert `MaxTrackSizingFunction` into `MinTrackSizingFunction` (from `style/grid.rs:1227`).
@cfg(FEATURE_GRID)
impl From<MaxTrackSizingFunction> for MinTrackSizingFunction {
    static fn from(val: MaxTrackSizingFunction): MinTrackSizingFunction {
        if (val.inner.kind == .Fr) {
            return MinTrackSizingFunction.auto();
        }
        return MinTrackSizingFunction{ inner: val.inner };
    }
}

/// Expand `MinTrackSizingFunction` into `ExpandedMinTrackSizingFunction` (from `style/grid.rs:1460`).
@cfg(FEATURE_GRID)
impl From<MinTrackSizingFunction> for ExpandedMinTrackSizingFunction {
    static fn from(val: MinTrackSizingFunction): ExpandedMinTrackSizingFunction {
        return ExpandedMinTrackSizingFunction{
            kind: val.inner.kind,
            value: val.inner.value,
        };
    }
}

/// Compact `ExpandedMinTrackSizingFunction` into `MinTrackSizingFunction` (from `style/grid.rs:1466`).
@cfg(FEATURE_GRID)
impl From<ExpandedMinTrackSizingFunction> for MinTrackSizingFunction {
    static fn from(val: ExpandedMinTrackSizingFunction): MinTrackSizingFunction {
        return MinTrackSizingFunction{
            inner: TrackSizingFunction{
                kind: val.kind,
                value: val.value,
            },
        };
    }
}

/// Convert `LengthPercentage` into `TrackSizingFunction` (from `style/grid.rs:1537`).
@cfg(FEATURE_GRID)
impl From<LengthPercentage> for TrackSizingFunction {
    static fn from(val: LengthPercentage): TrackSizingFunction {
        if (val.kind == .Length) {
            return TrackSizingFunction.length(val.value);
        }
        return TrackSizingFunction.percent(val.value);
    }
}

/// Convert `LengthPercentageAuto` into `TrackSizingFunction` (from `style/grid.rs:1542`).
@cfg(FEATURE_GRID)
impl From<LengthPercentageAuto> for TrackSizingFunction {
    static fn from(val: LengthPercentageAuto): TrackSizingFunction {
        if (val.kind == .Length) {
            return TrackSizingFunction.length(val.value);
        }
        if (val.kind == .Percent) {
            return TrackSizingFunction.percent(val.value);
        }
        return TrackSizingFunction.auto();
    }
}

/// Convert `Dimension` into `TrackSizingFunction` (from `style/grid.rs:1547`).
@cfg(FEATURE_GRID)
impl From<Dimension> for TrackSizingFunction {
    static fn from(val: Dimension): TrackSizingFunction {
        if (val.kind == .Length) {
            return TrackSizingFunction.length(val.value);
        }
        if (val.kind == .Percent) {
            return TrackSizingFunction.percent(val.value);
        }
        return TrackSizingFunction.auto();
    }
}

/// Convert positive integer `u16` into `RepetitionCount.Count` (from `style/grid.rs:1596`).
@cfg(FEATURE_GRID)
impl From<u16> for RepetitionCount {
    static fn from(val: u16): RepetitionCount {
        return RepetitionCount.exact(val);
    }
}

/// Format `InvalidStringRepetitionValue` error message (from `style/grid.rs:1608`).
@cfg(FEATURE_GRID)
impl Display for InvalidStringRepetitionValue {
    fn fmt(): []const u8 {
        return "Invalid repetition value: expected 'auto-fit', 'auto-fill', or a positive integer";
    }
}

/// Parse a string slice into `RepetitionCount` (`"auto-fit"`, `"auto-fill"`, or positive integer) (from `style/grid.rs:1613`).
@cfg(all(FEATURE_GRID, FEATURE_PARSE))
impl TryFrom<string> for RepetitionCount {
    static fn tryFrom(val: string): RepetitionCount? {
        const parsed = parseRepetitionCount(val) catch null;
        return parsed;
    }
}

/// Convert `TrackMinMax` (`MinMax<MinTrackSizingFunction, MaxTrackSizingFunction>`) into `GridTemplateComponent` (from `style/grid.rs:1744`).
@cfg(FEATURE_GRID)
impl From<TrackMinMax> for GridTemplateComponent {
    static fn from(val: TrackMinMax): GridTemplateComponent {
        return GridTemplateComponent{
            track: TrackSizingFunction.minmax(val.min.inner, val.max.inner),
        };
    }
}

/// Default empty `GridTemplateTracks` (from `style/grid.rs:1790`).
@cfg(FEATURE_GRID)
impl Default for GridTemplateTracks {
    static fn default(): GridTemplateTracks {
        return GridTemplateTracks{ tracks: [] };
    }
}

// ============================================================================
// 13. Layout Cache Impls (vendor/taffy/src/tree/cache.rs) [3]
// ============================================================================

/// Construct `CacheKey` from `LayoutInput` (from `tree/cache.rs:120`).
impl From<LayoutInput> for CacheKey {
    static fn from(val: LayoutInput): CacheKey {
        return CacheKey.fromInput(val);
    }
}

/// Pack `SizingMode` and margin collapsibility flags from `LayoutInput` into `CacheMode` (from `tree/cache.rs:161`).
impl From<LayoutInput> for CacheMode {
    static fn from(val: LayoutInput): CacheMode {
        let bits: u8 = 0;
        if (val.sizing_mode == .InherentSize) {
            bits |= CacheMode.INHERENT_SIZE_BIT;
        }
        if (val.vertical_margins_collapsible_start) {
            bits |= CacheMode.COLLAPSIBLE_START_MARGIN_BIT;
        }
        if (val.vertical_margins_collapsible_end) {
            bits |= CacheMode.COLLAPSIBLE_END_MARGIN_BIT;
        }
        return CacheMode{ bits: bits };
    }
}

/// Default empty 9-slot `LayoutCache` (from `tree/cache.rs:249`).
impl Default for LayoutCache {
    static fn default(): LayoutCache {
        return LayoutCache.init();
    }
}

// ============================================================================
// 14. Float & Block Formatting Context Impls (vendor/taffy/src/compute/{float.rs, block.rs}) [3]
// ============================================================================

/// Index `FloatInsets` by `FloatDirection` (`Left -> left`, `Right -> right`) (from `compute/float.rs:170`).
@cfg(FEATURE_FLOAT_LAYOUT)
impl Index<FloatDirection> for FloatInsets {
    fn index(idx: FloatDirection): f32 {
        return _.get(idx);
    }
}

/// Default empty `FloatContext` (from `compute/float.rs:279`).
@cfg(FEATURE_FLOAT_LAYOUT)
impl Default for FloatContext {
    static fn default(): FloatContext {
        return FloatContext.init();
    }
}

/// Default empty `BlockFormattingContext` (from `compute/block.rs:47`).
@cfg(FEATURE_BLOCK_LAYOUT)
impl Default for BlockFormattingContext {
    static fn default(): BlockFormattingContext {
        return BlockFormattingContext.init(std.heap.page_allocator);
    }
}

// ============================================================================
// 15. Grid Coordinate Operator Impls (vendor/taffy/src/compute/grid/types/coordinates.rs) [6]
// ============================================================================

/// Convert `i16` into CSS `GridLine` coordinate (from `compute/grid/types/coordinates.rs:34`).
@cfg(FEATURE_GRID)
impl From<i16> for GridLine {
    static fn from(val: i16): GridLine {
        return GridLine{ value: val };
    }
}

/// Add two `OriginZeroLine` coordinates (from `compute/grid/types/coordinates.rs:71`).
@cfg(FEATURE_GRID)
impl Add<OriginZeroLine> for OriginZeroLine {
    fn add(rhs: OriginZeroLine): OriginZeroLine {
        return OriginZeroLine{ value: _.value + rhs.value };
    }
}

/// Subtract two `OriginZeroLine` coordinates (from `compute/grid/types/coordinates.rs:77`).
@cfg(FEATURE_GRID)
impl Sub<OriginZeroLine> for OriginZeroLine {
    fn sub(rhs: OriginZeroLine): OriginZeroLine {
        return OriginZeroLine{ value: _.value - rhs.value };
    }
}

/// Add a `u16` track offset to an `OriginZeroLine` (from `compute/grid/types/coordinates.rs:85`).
@cfg(FEATURE_GRID)
impl Add<u16> for OriginZeroLine {
    fn add(rhs: u16): OriginZeroLine {
        return OriginZeroLine{ value: _.value + (rhs as i16) };
    }
}

/// Add-assign a `u16` track offset into an `OriginZeroLine` in place (from `compute/grid/types/coordinates.rs:91`).
@cfg(FEATURE_GRID)
impl AddAssign<u16> for OriginZeroLine {
    fn addAssign(*_, rhs: u16) {
        _.value += rhs as i16;
    }
}

/// Subtract a `u16` track offset from an `OriginZeroLine` (from `compute/grid/types/coordinates.rs:96`).
@cfg(FEATURE_GRID)
impl Sub<u16> for OriginZeroLine {
    fn sub(rhs: u16): OriginZeroLine {
        return OriginZeroLine{ value: _.value - (rhs as i16) };
    }
}

// ============================================================================
// 16. Conditional Debug Logging Utilities (vendor/taffy/src/util/debug.rs)
// ============================================================================

@cfg(FEATURE_DEBUG)
let debug_node_stack: [64]NodeId = [@as(NodeId, 0); 64];

@cfg(FEATURE_DEBUG)
let debug_node_depth: usize = 0;

/// Push a node onto the debug layout logger stack (active when `FEATURE_DEBUG == true`).
@cfg(FEATURE_DEBUG)
pub fn debugPushNode(node_id: NodeId) {
    if (debug_node_depth < 64) {
        debug_node_stack[debug_node_depth] = node_id;
    }
    debug_node_depth += 1;
    std.debug.print("\n", .{});
}

/// Pop the top node from the debug layout logger stack (active when `FEATURE_DEBUG == true`).
@cfg(FEATURE_DEBUG)
pub fn debugPopNode() {
    if (debug_node_depth > 0) {
        debug_node_depth -= 1;
    }
}

/// Log a message prefixed with the current node stack indentation and node ID.
@cfg(FEATURE_DEBUG)
pub fn debugLog(message: string) {
    let i: usize = 0;
    while (i < debug_node_depth) : (i += 1) {
        std.debug.print("    ", .{});
    }
    if (debug_node_depth > 0 && debug_node_depth <= 64) {
        const key = debug_node_stack[debug_node_depth - 1];
        std.debug.print("{d}: {s}\n", .{ key, message });
    } else {
        std.debug.print(": {s}\n", .{message});
    }
}

/// Log a labelled message prefixed with the current node stack indentation and node ID.
@cfg(FEATURE_DEBUG)
pub fn debugLogLabelled(label: string, message: string) {
    let i: usize = 0;
    while (i < debug_node_depth) : (i += 1) {
        std.debug.print("    ", .{});
    }
    if (debug_node_depth > 0 && debug_node_depth <= 64) {
        const key = debug_node_stack[debug_node_depth - 1];
        std.debug.print("{d}: {s} {s}\n", .{ key, label, message });
    } else {
        std.debug.print(": {s} {s}\n", .{ label, message });
    }
}

/// Log the key fields of a `LayoutInput` for the currently active node.
@cfg(FEATURE_DEBUG)
pub fn debugLogNode(inputs: LayoutInput) {
    let i: usize = 0;
    while (i < debug_node_depth) : (i += 1) {
        std.debug.print("    ", .{});
    }
    std.debug.print(
        "run_mode={any} sizing_mode={any} known=({any},{any}) parent=({any},{any}) avail=({any},{any})\n",
        .{
            inputs.run_mode,
            inputs.sizing_mode,
            inputs.known_width,
            inputs.known_height,
            inputs.parent_width,
            inputs.parent_height,
            inputs.avail_width.kind,
            inputs.avail_height.kind,
        },
    );
}

/// Zero-overhead no-op `debugPushNode` when `FEATURE_DEBUG == false`.
@cfg(not(FEATURE_DEBUG))
pub fn debugPushNode(node_id: NodeId) {
    * = node_id;
}

/// Zero-overhead no-op `debugPopNode` when `FEATURE_DEBUG == false`.
@cfg(not(FEATURE_DEBUG))
pub fn debugPopNode() {}

/// Zero-overhead no-op `debugLog` when `FEATURE_DEBUG == false`.
@cfg(not(FEATURE_DEBUG))
pub fn debugLog(message: string) {
    * = message;
}

/// Zero-overhead no-op `debugLogLabelled` when `FEATURE_DEBUG == false`.
@cfg(not(FEATURE_DEBUG))
pub fn debugLogLabelled(label: string, message: string) {
    * = label;
    * = message;
}

/// Zero-overhead no-op `debugLogNode` when `FEATURE_DEBUG == false`.
@cfg(not(FEATURE_DEBUG))
pub fn debugLogNode(inputs: LayoutInput) {
    * = inputs;
}
