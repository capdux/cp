// Source: 1:1 port from vendor/taffy/src/style/{mod.rs, alignment.rs, available_space.rs, block.rs, dimension.rs, flex.rs, float.rs, grid.rs} | Synced: 2026-12-04
// Pure CP CSS Style, Display, Position, Contain, BoxGenerationMode, ContainingBlockClaims,
// Float/Clear, Alignment, Dimension, TrackSizing, and GridPlacement definitions for @cap/taffy.

import { Point, Size, Rect, Line } from "./geometry.cp";

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Overflow {
    Visible,
    Clip,
    Hidden,
    Scroll,

    fn isScrollContainer(): bool {
        return _ == .Scroll || _ == .Hidden;
    }

    fn establishesBfc(): bool {
        return _ != .Visible;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TextAlign {
    Auto,
    LegacyLeft,
    LegacyRight,
    LegacyCenter,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Display {
    Block,
    Flex,
    Grid,
    None,
    Table,
    TableRow,
    TableCell,
    TableRowGroup,
    TableHeaderGroup,
    TableFooterGroup,
    TableCaption,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Direction {
    Ltr,
    Rtl,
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
pub enum BoxSizing {
    BorderBox,
    ContentBox,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BoxGenerationMode {
    Normal,
    None,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Position {
    Static,
    Relative,
    Absolute,
    Fixed,
    Sticky,

    fn isOutOfFlow(): bool {
        return _ == .Absolute || _ == .Fixed;
    }

    fn isPositioned(): bool {
        return _ != .Static;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ContainingBlockClaims {
    for_absolute: bool = false;
    for_fixed: bool = false;

    static fn none(): ContainingBlockClaims {
        return ContainingBlockClaims{ for_absolute: false, for_fixed: false };
    }

    static fn all(): ContainingBlockClaims {
        return ContainingBlockClaims{ for_absolute: true, for_fixed: true };
    }

    fn forPosition(pos: Position): bool {
        switch (pos) {
            .Absolute => return _.for_absolute,
            .Fixed => return _.for_fixed,
            .Static, .Relative, .Sticky => return false,
        }
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Contain {
    bits: u8 = 0;

    static const NONE: u8 = 0;
    static const LAYOUT: u8 = 1;
    static const PAINT: u8 = 2;
    static const SIZE: u8 = 4;
    static const INLINE_SIZE: u8 = 8;
    static const STYLE: u8 = 16;
    static const CONTENT: u8 = 19;
    static const STRICT: u8 = 23;

    static fn none(): Contain {
        return Contain{ bits: 0 };
    }

    static fn fromBits(bits: u8): Contain {
        return Contain{ bits: bits };
    }

    static fn layout(): Contain {
        return Contain{ bits: Contain.LAYOUT };
    }

    static fn paint(): Contain {
        return Contain{ bits: Contain.PAINT };
    }

    static fn size(): Contain {
        return Contain{ bits: Contain.SIZE };
    }

    static fn inlineSize(): Contain {
        return Contain{ bits: Contain.INLINE_SIZE };
    }

    static fn style(): Contain {
        return Contain{ bits: Contain.STYLE };
    }

    static fn content(): Contain {
        return Contain{ bits: Contain.CONTENT };
    }

    static fn strict(): Contain {
        return Contain{ bits: Contain.STRICT };
    }

    fn contains(other: Contain): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn intersects(other: Contain): bool {
        return (_.bits & other.bits) != 0;
    }

    fn unionWith(other: Contain): Contain {
        return Contain{ bits: _.bits | other.bits };
    }

    fn containsSize(): bool {
        return (_.bits & (Contain.SIZE | Contain.INLINE_SIZE)) != 0;
    }

    fn containsLayout(): bool {
        return (_.bits & Contain.LAYOUT) != 0;
    }

    fn containsPaint(): bool {
        return (_.bits & Contain.PAINT) != 0;
    }

    fn establishesIndependentFormattingContext(): bool {
        return (_.bits & (Contain.LAYOUT | Contain.PAINT)) != 0;
    }

    fn suppressesBaseline(): bool {
        return (_.bits & Contain.LAYOUT) != 0;
    }

    fn containsScrollableOverflow(): bool {
        return (_.bits & (Contain.LAYOUT | Contain.PAINT)) != 0;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FloatDirection {
    Left,
    Right,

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

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Float {
    None,
    Left,
    Right,

    fn isFloated(): bool {
        return _ == .Left || _ == .Right;
    }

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

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Clear {
    None,
    Left,
    Right,
    Both,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FlexDirection {
    Row,
    Column,
    RowReverse,
    ColumnReverse,

    fn isRow(): bool {
        return _ == .Row || _ == .RowReverse;
    }

    fn isColumn(): bool {
        return _ == .Column || _ == .ColumnReverse;
    }

    fn isReverse(): bool {
        return _ == .RowReverse || _ == .ColumnReverse;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FlexWrap {
    NoWrap,
    Wrap,
    WrapReverse,
    Balance,
    BalanceReverse,

    fn isMultiLine(): bool {
        return _ != .NoWrap;
    }

    fn isReverse(): bool {
        return _ == .WrapReverse || _ == .BalanceReverse;
    }

    fn isBalance(): bool {
        return _ == .Balance || _ == .BalanceReverse;
    }
}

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

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AlignItems {
    Start,
    End,
    FlexStart,
    FlexEnd,
    Center,
    Baseline,
    Stretch,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AlignSelf {
    Auto,
    Start,
    End,
    FlexStart,
    FlexEnd,
    Center,
    Baseline,
    Stretch,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AlignContent {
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

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GridAutoFlow {
    Row,
    Column,
    RowDense,
    ColumnDense,

    fn isColumn(): bool {
        return _ == .Column || _ == .ColumnDense;
    }

    fn isDense(): bool {
        return _ == .RowDense || _ == .ColumnDense;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DimensionKind {
    Auto,
    Length,
    Percent,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Dimension {
    kind: DimensionKind = .Auto;
    value: f32 = 0.0;

    static fn auto(): Dimension {
        return Dimension{ kind: .Auto, value: 0.0 };
    }

    static fn length(v: f32): Dimension {
        return Dimension{ kind: .Length, value: v };
    }

    static fn percent(v: f32): Dimension {
        return Dimension{ kind: .Percent, value: v };
    }

    static fn zero(): Dimension {
        return Dimension{ kind: .Length, value: 0.0 };
    }

    fn isAuto(): bool {
        return _.kind == .Auto;
    }

    fn isLength(): bool {
        return _.kind == .Length;
    }

    fn isPercent(): bool {
        return _.kind == .Percent;
    }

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

    fn resolveOr(parent_size: f32?, fallback: f32): f32 {
        if (v := _.resolve(parent_size)) {
            return v;
        }
        return fallback;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LengthPercentageKind {
    Length,
    Percent,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LengthPercentage {
    kind: LengthPercentageKind = .Length;
    value: f32 = 0.0;

    static fn length(v: f32): LengthPercentage {
        return LengthPercentage{ kind: .Length, value: v };
    }

    static fn percent(v: f32): LengthPercentage {
        return LengthPercentage{ kind: .Percent, value: v };
    }

    static fn zero(): LengthPercentage {
        return LengthPercentage{ kind: .Length, value: 0.0 };
    }

    fn resolve(parent_size: f32?): f32? {
        if (_.kind == .Length) {
            return _.value;
        }
        if (p := parent_size) {
            return p * _.value;
        }
        return null;
    }

    fn resolveOrZero(parent_size: f32?): f32 {
        if (v := _.resolve(parent_size)) {
            return v;
        }
        return 0.0;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LengthPercentageAutoKind {
    Auto,
    Length,
    Percent,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LengthPercentageAuto {
    kind: LengthPercentageAutoKind = .Auto;
    value: f32 = 0.0;

    static fn auto(): LengthPercentageAuto {
        return LengthPercentageAuto{ kind: .Auto, value: 0.0 };
    }

    static fn length(v: f32): LengthPercentageAuto {
        return LengthPercentageAuto{ kind: .Length, value: v };
    }

    static fn percent(v: f32): LengthPercentageAuto {
        return LengthPercentageAuto{ kind: .Percent, value: v };
    }

    static fn zero(): LengthPercentageAuto {
        return LengthPercentageAuto{ kind: .Length, value: 0.0 };
    }

    fn isAuto(): bool {
        return _.kind == .Auto;
    }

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

    fn resolveOrZero(parent_size: f32?): f32 {
        if (v := _.resolve(parent_size)) {
            return v;
        }
        return 0.0;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TrackSizingKind {
    Auto,
    Length,
    Percent,
    Fr,
    MinContent,
    MaxContent,
    MinMax,
    RepeatCount,
    RepeatAutoFill,
    RepeatAutoFit,
}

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

    static fn auto(): TrackSizingFunction {
        return TrackSizingFunction{ kind: .Auto };
    }

    static fn length(v: f32): TrackSizingFunction {
        return TrackSizingFunction{ kind: .Length, value: v };
    }

    static fn percent(v: f32): TrackSizingFunction {
        return TrackSizingFunction{ kind: .Percent, value: v };
    }

    static fn fr(v: f32): TrackSizingFunction {
        return TrackSizingFunction{ kind: .Fr, value: v };
    }

    static fn minContent(): TrackSizingFunction {
        return TrackSizingFunction{ kind: .MinContent };
    }

    static fn maxContent(): TrackSizingFunction {
        return TrackSizingFunction{ kind: .MaxContent };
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

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum GridPlacementKind {
    Auto,
    Line,
    Span,
    NamedLine,
    NamedSpan,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GridPlacement {
    kind: GridPlacementKind = .Auto;
    value: i16 = 0;
    name: string = "";

    static fn auto(): GridPlacement {
        return GridPlacement{ kind: .Auto, value: 0, name: "" };
    }

    static fn line(index: i16): GridPlacement {
        return GridPlacement{ kind: .Line, value: index, name: "" };
    }

    static fn span(count: u16): GridPlacement {
        let c: i16 = count as i16;
        if (c < 1) {
            c = 1;
        }
        return GridPlacement{ kind: .Span, value: c, name: "" };
    }

    static fn namedLine(line_name: string, nth: i16): GridPlacement {
        let idx: i16 = if (nth == 0) 1 else nth;
        return GridPlacement{ kind: .NamedLine, value: idx, name: line_name };
    }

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

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GridTemplateArea {
    name: string = "";
    row_start: u16 = 1;
    row_end: u16 = 2;
    column_start: u16 = 1;
    column_end: u16 = 2;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NamedGridLine {
    name: string = "";
    line: u16 = 1;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Style {
    display: Display = .Block;
    box_sizing: BoxSizing = .BorderBox;
    position: Position = .Relative;
    overflow: Point<Overflow> = Point<Overflow>{ x: .Visible, y: .Visible };
    scrollbar_width: f32 = 0.0;

    size: Size<Dimension> = Size<Dimension>{ width: Dimension.auto(), height: Dimension.auto() };
    min_size: Size<Dimension> = Size<Dimension>{ width: Dimension.auto(), height: Dimension.auto() };
    max_size: Size<Dimension> = Size<Dimension>{ width: Dimension.auto(), height: Dimension.auto() };
    aspect_ratio: f32? = null;

    margin: Rect<LengthPercentageAuto> = Rect<LengthPercentageAuto>{
        left: LengthPercentageAuto.zero(),
        right: LengthPercentageAuto.zero(),
        top: LengthPercentageAuto.zero(),
        bottom: LengthPercentageAuto.zero(),
    };
    padding: Rect<LengthPercentage> = Rect<LengthPercentage>{
        left: LengthPercentage.zero(),
        right: LengthPercentage.zero(),
        top: LengthPercentage.zero(),
        bottom: LengthPercentage.zero(),
    };
    border: Rect<LengthPercentage> = Rect<LengthPercentage>{
        left: LengthPercentage.zero(),
        right: LengthPercentage.zero(),
        top: LengthPercentage.zero(),
        bottom: LengthPercentage.zero(),
    };
    inset: Rect<LengthPercentageAuto> = Rect<LengthPercentageAuto>{
        left: LengthPercentageAuto.auto(),
        right: LengthPercentageAuto.auto(),
        top: LengthPercentageAuto.auto(),
        bottom: LengthPercentageAuto.auto(),
    };

    // Block properties
    text_align: TextAlign = .Auto;
    float: Float = .None;
    clear: Clear = .None;

    // Flexbox properties
    flex_direction: FlexDirection = .Row;
    flex_wrap: FlexWrap = .NoWrap;
    justify_content: JustifyContent? = null;
    align_items: AlignItems? = null;
    align_self: AlignSelf = .Auto;
    align_content: AlignContent? = null;
    justify_items: AlignItems? = null;
    justify_self: AlignSelf = .Auto;
    flex_grow: f32 = 0.0;
    flex_shrink: f32 = 1.0;
    flex_basis: Dimension = Dimension.auto();
    gap: Size<LengthPercentage> = Size<LengthPercentage>{
        width: LengthPercentage.zero(),
        height: LengthPercentage.zero(),
    };

    // CSS Grid properties
    grid_template_columns: []const TrackSizingFunction = [];
    grid_template_rows: []const TrackSizingFunction = [];
    grid_template_areas: []const string = [];
    grid_template_column_names: []const NamedGridLine = [];
    grid_template_row_names: []const NamedGridLine = [];
    grid_auto_columns: TrackSizingFunction = TrackSizingFunction.auto();
    grid_auto_rows: TrackSizingFunction = TrackSizingFunction.auto();
    grid_auto_flow: GridAutoFlow = .Row;
    grid_area: string = "";
    grid_column: Line<GridPlacement> = Line<GridPlacement>{
        start: GridPlacement.auto(),
        end: GridPlacement.auto(),
    };
    grid_row: Line<GridPlacement> = Line<GridPlacement>{
        start: GridPlacement.auto(),
        end: GridPlacement.auto(),
    };

    // Direction & CSS Table properties
    direction: Direction = .Ltr;
    table_layout: TableLayout = .Auto;
    border_collapse: BorderCollapse = .Separate;
    border_spacing_h: f32 = 0.0;
    border_spacing_v: f32 = 0.0;
    colspan: u16 = 1;
    rowspan: u16 = 1;

    // Box generation, containment, replaced-element & flexbox-2 properties
    box_generation_mode: BoxGenerationMode = .Normal;
    contain: Contain = Contain.none();
    is_replaced: bool = false;
    is_compressible_replaced: bool = false;
    flex_line_count: u16 = 1;

    static fn default(): Style {
        return Style{};
    }

    fn isReplaced(): bool {
        return _.is_replaced;
    }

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

pub fn percent(v: f32): Dimension {
    return Dimension.percent(v);
}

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
