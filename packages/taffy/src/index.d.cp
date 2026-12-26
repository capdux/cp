// Type definitions for CP

export enum AbstractAxis {
    Inline,
    Block
}

export class MinMax {
    min: Min,
    max: Max,
    fn from(min: Min, max: Max): MinMax<Min, Max>;
}

export class FloatInsets {
    left: f32,
    right: f32,
    fn zero(): FloatInsets;
    fn new(left: f32, right: f32): FloatInsets;
    fn sum(): f32;
    fn max(other: FloatInsets): FloatInsets;
    fn add(rhs: FloatInsets): FloatInsets;
}

export class Point {
    x: T,
    y: T,
    fn from(x: T, y: T): Point<T>;
    fn add(rhs: Point<T>): Point<T>;
    fn sub(rhs: Point<T>): Point<T>;
    fn mul(rhs: Point<T>): Point<T>;
    fn div(rhs: Point<T>): Point<T>;
    fn scale(factor: T): Point<T>;
    fn transpose(): Point<T>;
    fn get(axis: AbstractAxis): T;
    fn set(_: auto, axis: AbstractAxis, value: T);
    fn getMain(is_row: bool): T;
    fn getCross(is_row: bool): T;
    fn withMain(is_row: bool, value: T): Point<T>;
    fn withCross(is_row: bool, value: T): Point<T>;
    fn toSize(): Size<T>;
}

export fn pointZero(): Point<f32>;
export fn pointNone(): Point<f32?>;
export class Size {
    width: T,
    height: T,
    fn from(width: T, height: T): Size<T>;
    fn add(rhs: Size<T>): Size<T>;
    fn sub(rhs: Size<T>): Size<T>;
    fn mul(rhs: Size<T>): Size<T>;
    fn div(rhs: Size<T>): Size<T>;
    fn scale(factor: T): Size<T>;
    fn transpose(): Size<T>;
    fn get(axis: AbstractAxis): T;
    fn set(_: auto, axis: AbstractAxis, value: T);
    fn withAxis(axis: AbstractAxis, value: T): Size<T>;
    fn getMain(is_row: bool): T;
    fn getCross(is_row: bool): T;
    fn setMain(_: auto, is_row: bool, value: T);
    fn setCross(_: auto, is_row: bool, value: T);
    fn withMain(is_row: bool, value: T): Size<T>;
    fn withCross(is_row: bool, value: T): Size<T>;
}

export fn sizeZero(): Size<f32>;
export fn sizeNone(): Size<f32?>;
export fn sizeF32Max(a: Size<f32>, b: Size<f32>): Size<f32>;
export fn sizeF32Min(a: Size<f32>, b: Size<f32>): Size<f32>;
export fn sizeHasNonZeroArea(s: Size<f32>): bool;
export fn sizeOptUnwrapOr(s: Size<f32?>, alt: Size<f32>): Size<f32>;
export fn sizeOptOr(a: Size<f32?>, b: Size<f32?>): Size<f32?>;
export fn sizeOptBothDefined(s: Size<f32?>): bool;
export fn sizeOptApplyAspectRatio(s: Size<f32?>, aspect_ratio: f32?): Size<f32?>;
export class Rect {
    left: T,
    right: T,
    top: T,
    bottom: T,
    fn all(v: T): Rect<T>;
    fn xy(horizontal: T, vertical: T): Rect<T>;
    fn from(left: T, right: T, top: T, bottom: T): Rect<T>;
    fn add(rhs: Rect<T>): Rect<T>;
    fn sub(rhs: Rect<T>): Rect<T>;
    fn mul(rhs: Rect<T>): Rect<T>;
    fn div(rhs: Rect<T>): Rect<T>;
    fn transpose(): Rect<T>;
    fn horizontalComponents(): Line<T>;
    fn verticalComponents(): Line<T>;
    fn horizontalAxisSum(): T;
    fn verticalAxisSum(): T;
    fn sumAxes(): Size<T>;
    fn mainAxisSum(is_row: bool): T;
    fn crossAxisSum(is_row: bool): T;
    fn mainStart(is_row: bool): T;
    fn mainEnd(is_row: bool): T;
    fn crossStart(is_row: bool): T;
    fn crossEnd(is_row: bool): T;
    fn getMain(is_row: bool): Line<T>;
    fn getCross(is_row: bool): Line<T>;
    fn withMain(is_row: bool, line: Line<T>): Rect<T>;
    fn withCross(is_row: bool, line: Line<T>): Rect<T>;
}

export fn rectZero(): Rect<f32>;
export fn rectNone(): Rect<f32?>;
export fn rectHorizontalSum(r: Rect<f32>): f32;
export fn rectVerticalSum(r: Rect<f32>): f32;
export fn rectUnion(a: Rect<f32>, b: Rect<f32>): Rect<f32>;
export class Line {
    start: T,
    end: T,
    fn from(start: T, end: T): Line<T>;
    fn add(rhs: Line<T>): Line<T>;
    fn sub(rhs: Line<T>): Line<T>;
    fn mul(rhs: Line<T>): Line<T>;
    fn div(rhs: Line<T>): Line<T>;
    fn sum(): T;
    fn transpose(): Line<T>;
}

export fn lineTrue(): Line<bool>;
export fn lineFalse(): Line<bool>;
export fn lineZero(): Line<f32>;
export enum AvailableSpaceKind {
    Definite,
    MinContent,
    MaxContent
}

export class AvailableSpace {
    kind: AvailableSpaceKind,
    value: f32,
    fn definite(v: f32): AvailableSpace;
    fn minContent(): AvailableSpace;
    fn maxContent(): AvailableSpace;
    fn isDefinite(): bool;
    fn isMinContent(): bool;
    fn isMaxContent(): bool;
    fn intoOption(): f32?;
    fn unwrapOr(fallback: f32): f32;
    fn maybeMin(rhs: f32): AvailableSpace;
    fn maybeMax(rhs: f32): AvailableSpace;
    fn maybeClamp(lo: f32, hi: f32): AvailableSpace;
    fn maybeAdd(rhs: f32): AvailableSpace;
    fn maybeSub(rhs: f32): AvailableSpace;
    fn maybeMinOpt(rhs: f32?): AvailableSpace;
    fn maybeMaxOpt(rhs: f32?): AvailableSpace;
    fn maybeClampOpt(lo: f32?, hi: f32?): AvailableSpace;
    fn maybeAddOpt(rhs: f32?): AvailableSpace;
    fn maybeSubOpt(rhs: f32?): AvailableSpace;
}

export class Layout {
    order: u32,
    location: Point<f32>,
    size: Size<f32>,
    content_size: Size<f32>,
    scrollbar_size: Size<f32>,
    border: Rect<f32>,
    padding: Rect<f32>,
    margin: Rect<f32>,
    fn zero(): Layout;
    fn withOrder(order: u32): Layout;
    fn contentBoxWidth(): f32;
    fn contentBoxHeight(): f32;
    fn contentBoxSize(): Size<f32>;
    fn contentBoxX(): f32;
    fn contentBoxY(): f32;
    fn scrollWidth(): f32;
    fn scrollHeight(): f32;
}

export fn f32Max(a: f32, b: f32): f32;
export fn f32Min(a: f32, b: f32): f32;
export fn f32Clamp(v: f32, lo: f32?, hi: f32?): f32;
export fn maybeMin(lhs: f32?, rhs: f32?): f32?;
export fn maybeMax(lhs: f32?, rhs: f32?): f32?;
export fn maybeClamp(lhs: f32?, lo: f32?, hi: f32?): f32?;
export fn maybeAdd(lhs: f32?, rhs: f32?): f32?;
export fn maybeSub(lhs: f32?, rhs: f32?): f32?;
export fn maybeMinF32(lhs: f32, rhs: f32?): f32;
export fn maybeMaxF32(lhs: f32, rhs: f32?): f32;
export fn maybeClampF32(lhs: f32, lo: f32?, hi: f32?): f32;
export fn maybeAddF32(lhs: f32, rhs: f32?): f32;
export fn maybeSubF32(lhs: f32, rhs: f32?): f32;
export fn maybeMinSize(lhs: Size<f32?>, rhs: Size<f32?>): Size<f32?>;
export fn maybeMaxSize(lhs: Size<f32?>, rhs: Size<f32?>): Size<f32?>;
export fn maybeClampSize(lhs: Size<f32?>, lo: Size<f32?>, hi: Size<f32?>): Size<f32?>;
export fn maybeAddSize(lhs: Size<f32?>, rhs: Size<f32?>): Size<f32?>;
export fn maybeSubSize(lhs: Size<f32?>, rhs: Size<f32?>): Size<f32?>;
export fn maybeMinAvailSize(lhs: Size<AvailableSpace>, rhs: Size<f32?>): Size<AvailableSpace>;
export fn maybeMaxAvailSize(lhs: Size<AvailableSpace>, rhs: Size<f32?>): Size<AvailableSpace>;
export fn maybeAddAvailSize(lhs: Size<AvailableSpace>, rhs: Size<f32?>): Size<AvailableSpace>;
export fn maybeSubAvailSize(lhs: Size<AvailableSpace>, rhs: Size<f32?>): Size<AvailableSpace>;
export fn resolveOrZero(val: f32?): f32;
export fn resolveOr(val: f32?, fallback: f32): f32;
export fn resolveSizeOrZero(val: Size<f32?>): Size<f32>;
export fn resolveRectOrZero(val: Rect<f32?>): Rect<f32>;
import { Point, Size, Rect, Line } from "./geometry.cp";
export enum Overflow {
    Visible,
    Clip,
    Hidden,
    Scroll
}

export enum TextAlign {
    Auto,
    LegacyLeft,
    LegacyRight,
    LegacyCenter
}

export enum Display {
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
    TableCaption
}

export enum Direction {
    Ltr,
    Rtl
}

export enum TableLayout {
    Auto,
    Fixed
}

export enum BorderCollapse {
    Separate,
    Collapse
}

export enum CaptionSide {
    Top,
    Bottom
}

export enum BoxSizing {
    BorderBox,
    ContentBox
}

export enum BoxGenerationMode {
    Normal,
    None
}

export enum Position {
    Static,
    Relative,
    Absolute,
    Fixed,
    Sticky
}

export class ContainingBlockClaims {
    for_absolute: bool,
    for_fixed: bool,
    fn none(): ContainingBlockClaims;
    fn all(): ContainingBlockClaims;
    fn forPosition(pos: Position): bool;
}

export class Contain {
    bits: u8,
    fn none(): Contain;
    fn fromBits(bits: u8): Contain;
    fn layout(): Contain;
    fn paint(): Contain;
    fn size(): Contain;
    fn inlineSize(): Contain;
    fn style(): Contain;
    fn content(): Contain;
    fn strict(): Contain;
    fn contains(other: Contain): bool;
    fn intersects(other: Contain): bool;
    fn unionWith(other: Contain): Contain;
    fn containsSize(): bool;
    fn containsLayout(): bool;
    fn containsPaint(): bool;
    fn establishesIndependentFormattingContext(): bool;
    fn suppressesBaseline(): bool;
    fn containsScrollableOverflow(): bool;
}

export enum FloatDirection {
    Left,
    Right
}

export enum Float {
    None,
    Left,
    Right
}

export enum Clear {
    None,
    Left,
    Right,
    Both
}

export enum FlexDirection {
    Row,
    Column,
    RowReverse,
    ColumnReverse
}

export enum FlexWrap {
    NoWrap,
    Wrap,
    WrapReverse,
    Balance,
    BalanceReverse
}

export enum JustifyContent {
    Start,
    End,
    FlexStart,
    FlexEnd,
    Center,
    Stretch,
    SpaceBetween,
    SpaceEvenly,
    SpaceAround
}

export enum AlignItems {
    Start,
    End,
    FlexStart,
    FlexEnd,
    Center,
    Baseline,
    LastBaseline,
    Stretch
}

export enum AlignSelf {
    Auto,
    Start,
    End,
    FlexStart,
    FlexEnd,
    Center,
    Baseline,
    LastBaseline,
    Stretch
}

export enum AlignContent {
    Start,
    End,
    FlexStart,
    FlexEnd,
    Center,
    Stretch,
    SpaceBetween,
    SpaceEvenly,
    SpaceAround,
    Baseline,
    LastBaseline
}

export enum GridAutoFlow {
    Row,
    Column,
    RowDense,
    ColumnDense
}

export enum DimensionKind {
    Auto,
    Length,
    Percent
}

export class Dimension {
    kind: DimensionKind,
    value: f32,
    fn auto(): Dimension;
    fn length(v: f32): Dimension;
    fn percent(v: f32): Dimension;
    fn zero(): Dimension;
    fn isAuto(): bool;
    fn isLength(): bool;
    fn isPercent(): bool;
    fn resolve(parent_size: f32?): f32?;
    fn resolveOr(parent_size: f32?, fallback: f32): f32;
}

export enum LengthPercentageKind {
    Length,
    Percent
}

export class LengthPercentage {
    kind: LengthPercentageKind,
    value: f32,
    fn length(v: f32): LengthPercentage;
    fn percent(v: f32): LengthPercentage;
    fn zero(): LengthPercentage;
    fn resolve(parent_size: f32?): f32?;
    fn resolveOrZero(parent_size: f32?): f32;
}

export enum LengthPercentageAutoKind {
    Auto,
    Length,
    Percent
}

export class LengthPercentageAuto {
    kind: LengthPercentageAutoKind,
    value: f32,
    fn auto(): LengthPercentageAuto;
    fn length(v: f32): LengthPercentageAuto;
    fn percent(v: f32): LengthPercentageAuto;
    fn zero(): LengthPercentageAuto;
    fn isAuto(): bool;
    fn resolve(parent_size: f32?): f32?;
    fn resolveOrZero(parent_size: f32?): f32;
}

export enum TrackSizingKind {
    Auto,
    Length,
    Percent,
    Fr,
    MinContent,
    MaxContent,
    MinMax,
    RepeatCount,
    RepeatAutoFill,
    RepeatAutoFit
}

export class TrackSizingFunction {
    kind: TrackSizingKind,
    value: f32,
    min_kind: TrackSizingKind,
    min_value: f32,
    max_kind: TrackSizingKind,
    max_value: f32,
    repeat_count: u16,
    repeat_tracks: &[]TrackSizingFunction,
    fn auto(): TrackSizingFunction;
    fn length(v: f32): TrackSizingFunction;
    fn percent(v: f32): TrackSizingFunction;
    fn fr(v: f32): TrackSizingFunction;
    fn minContent(): TrackSizingFunction;
    fn maxContent(): TrackSizingFunction;
    fn minmax(min_fn: TrackSizingFunction, max_fn: TrackSizingFunction): TrackSizingFunction;
    fn repeatCount(count: u16, track: TrackSizingFunction): TrackSizingFunction;
    fn repeatAutoFill(track: TrackSizingFunction): TrackSizingFunction;
    fn repeatAutoFit(track: TrackSizingFunction): TrackSizingFunction;
    fn repeatTracks(count: u16, tracks: &[]TrackSizingFunction): TrackSizingFunction;
    fn repeatAutoFillTracks(tracks: &[]TrackSizingFunction): TrackSizingFunction;
    fn repeatAutoFitTracks(tracks: &[]TrackSizingFunction): TrackSizingFunction;
    fn isRepeat(): bool;
    fn inlineRepeatedTrack(): TrackSizingFunction;
    fn isFlexible(): bool;
    fn frValue(): f32;
}

export enum GridPlacementKind {
    Auto,
    Line,
    Span,
    NamedLine,
    NamedSpan
}

export class GridPlacement {
    kind: GridPlacementKind,
    value: i16,
    name: string,
    fn auto(): GridPlacement;
    fn line(index: i16): GridPlacement;
    fn span(count: u16): GridPlacement;
    fn namedLine(line_name: string, nth: i16): GridPlacement;
    fn namedSpan(line_name: string, count: u16): GridPlacement;
    fn isAuto(): bool;
    fn isLine(): bool;
    fn isSpan(): bool;
    fn isNamedLine(): bool;
    fn isNamedSpan(): bool;
}

export class GridTemplateArea {
    name: string,
    row_start: u16,
    row_end: u16,
    column_start: u16,
    column_end: u16,
}

export class NamedGridLine {
    name: string,
    line: u16,
}

export class Style {
    display: Display,
    box_sizing: BoxSizing,
    position: Position,
    overflow: Point<Overflow>,
    scrollbar_width: f32,
    size: Size<Dimension>,
    min_size: Size<Dimension>,
    max_size: Size<Dimension>,
    aspect_ratio: f32?,
    margin: Rect<LengthPercentageAuto>,
    padding: Rect<LengthPercentage>,
    border: Rect<LengthPercentage>,
    inset: Rect<LengthPercentageAuto>,
    text_align: TextAlign,
    float: Float,
    clear: Clear,
    flex_direction: FlexDirection,
    flex_wrap: FlexWrap,
    justify_content: JustifyContent?,
    align_items: AlignItems?,
    align_self: AlignSelf,
    align_content: AlignContent?,
    align_content_unsafe: bool,
    justify_items: AlignItems?,
    justify_self: AlignSelf,
    flex_grow: f32,
    flex_shrink: f32,
    flex_basis: Dimension,
    gap: Size<LengthPercentage>,
    grid_template_columns: &[]TrackSizingFunction,
    grid_template_rows: &[]TrackSizingFunction,
    grid_template_areas: &[]string,
    grid_template_column_names: &[]NamedGridLine,
    grid_template_row_names: &[]NamedGridLine,
    grid_auto_columns: TrackSizingFunction,
    grid_auto_rows: TrackSizingFunction,
    grid_auto_flow: GridAutoFlow,
    grid_area: string,
    grid_column: Line<GridPlacement>,
    grid_row: Line<GridPlacement>,
    direction: Direction,
    table_layout: TableLayout,
    border_collapse: BorderCollapse,
    caption_side: CaptionSide,
    border_spacing_h: f32,
    border_spacing_v: f32,
    colspan: u16,
    rowspan: u16,
    box_generation_mode: BoxGenerationMode,
    contain: Contain,
    is_replaced: bool,
    is_compressible_replaced: bool,
    is_block_container: bool,
    flex_line_count: u16,
    fn default(): Style;
    fn isReplaced(): bool;
    fn isCompressibleReplaced(): bool;
    fn containingBlockClaims(): ContainingBlockClaims;
}

export fn length(v: f32): Dimension;
export fn percent(v: f32): Dimension;
export fn auto(): Dimension;
export fn lpLength(v: f32): LengthPercentage;
export fn lpPercent(v: f32): LengthPercentage;
export fn lpZero(): LengthPercentage;
export fn lpaLength(v: f32): LengthPercentageAuto;
export fn lpaPercent(v: f32): LengthPercentageAuto;
export fn lpaAuto(): LengthPercentageAuto;
export fn lpaZero(): LengthPercentageAuto;
export fn fr(v: f32): TrackSizingFunction;
export fn trackLength(v: f32): TrackSizingFunction;
export fn trackPercent(v: f32): TrackSizingFunction;
export fn trackAuto(): TrackSizingFunction;
export fn trackMinContent(): TrackSizingFunction;
export fn trackMaxContent(): TrackSizingFunction;
export fn minmax(min_fn: TrackSizingFunction, max_fn: TrackSizingFunction): TrackSizingFunction;
export fn repeatCount(count: u16, track: TrackSizingFunction): TrackSizingFunction;
export fn repeatAutoFill(track: TrackSizingFunction): TrackSizingFunction;
export fn repeatAutoFit(track: TrackSizingFunction): TrackSizingFunction;
export fn repeatTracks(count: u16, tracks: &[]TrackSizingFunction): TrackSizingFunction;
export fn repeatAutoFillTracks(tracks: &[]TrackSizingFunction): TrackSizingFunction;
export fn repeatAutoFitTracks(tracks: &[]TrackSizingFunction): TrackSizingFunction;
export fn gridLine(index: i16): GridPlacement;
export fn gridSpan(count: u16): GridPlacement;
export fn gridAuto(): GridPlacement;
export fn gridNamedLine(line_name: string, nth: i16): GridPlacement;
export fn gridNamedSpan(line_name: string, count: u16): GridPlacement;
export fn namedGridLine(line_name: string, line_idx: u16): NamedGridLine;
export fn resolveAlignSelf(self_align: AlignSelf, parent_align: AlignItems?, default_align: AlignItems): AlignItems;
export fn resolveRectLp(r: Rect<LengthPercentage>, parent_width: f32?): Rect<f32>;
export fn resolveRectLpa(r: Rect<LengthPercentageAuto>, parent_width: f32?): Rect<f32>;
import { Dimension, LengthPercentage, LengthPercentageAuto } from "./style.cp";
export class CompactLength {
    data: u64,
    fn fromVal(val: f32, tag_bits: u64): CompactLength;
    fn fromTag(tag_bits: u64): CompactLength;
    fn fromPtr(ptr_addr: u64, tag_bits: u64): CompactLength;
    fn zero(): CompactLength;
    fn length(val: f32): CompactLength;
    fn percent(val: f32): CompactLength;
    fn auto(): CompactLength;
    fn minContent(): CompactLength;
    fn maxContent(): CompactLength;
    fn fitContentPx(limit: f32): CompactLength;
    fn fitContentPercent(limit: f32): CompactLength;
    fn fitContentKeyword(): CompactLength;
    fn fitContentCalc(ptr_addr: u64): CompactLength;
    fn fitContent(lp: LengthPercentage): CompactLength;
    fn stretch(): CompactLength;
    fn content(): CompactLength;
    fn fr(val: f32): CompactLength;
    fn calc(ptr_addr: u64): CompactLength;
    fn fromSerialized(bits: u64): CompactLength?;
    fn tag(): u64;
    fn calcTag(): u64;
    fn value(): f32;
    fn calcValue(): u64;
    fn serialized(): u64;
    fn eql(other: CompactLength): bool;
    fn isZero(): bool;
    fn isAuto(): bool;
    fn isLength(): bool;
    fn isPercent(): bool;
    fn isContent(): bool;
    fn isMinContent(): bool;
    fn isMaxContent(): bool;
    fn isFitContentPx(): bool;
    fn isFitContentPercent(): bool;
    fn isFitContentKeyword(): bool;
    fn isFitContentCalc(): bool;
    fn isFitContent(): bool;
    fn isStretch(): bool;
    fn isFr(): bool;
    fn isPlainCalc(): bool;
    fn hasCalc(): bool;
    fn isCalc(): bool;
    fn isLengthOrPercentage(): bool;
    fn isLengthPercentageOrCalc(): bool;
    fn isSizingKeyword(): bool;
    fn isMaxOrFitContent(): bool;
    fn isMaxContentAlike(): bool;
    fn isMinOrMaxContent(): bool;
    fn isIntrinsic(): bool;
    fn usesPercentage(): bool;
    fn resolvedPercentageSize(parent_size: f32, calc_resolver: CalcResolverFn?): f32?;
    fn toDimension(): Dimension;
    fn toLengthPercentage(): LengthPercentage;
    fn toLengthPercentageAuto(): LengthPercentageAuto;
    fn fromDimension(d: Dimension): CompactLength;
    fn fromLengthPercentage(lp: LengthPercentage): CompactLength;
    fn fromLengthPercentageAuto(lpa: LengthPercentageAuto): CompactLength;
}

import { Point, Size, Rect, Line } from "./geometry.cp";
import { Style, Display, Direction, BoxSizing, BoxGenerationMode, Position, Overflow, ContainingBlockClaims, Contain, TextAlign, Float, Clear, FlexDirection, FlexWrap, JustifyContent, AlignItems, AlignSelf, AlignContent, GridAutoFlow, Dimension, LengthPercentage, LengthPercentageAuto, TrackSizingFunction, GridPlacement, NamedGridLine } from "./style.cp";
export trait CoreStyle {
    fn boxGenerationMode(): BoxGenerationMode;
    fn isBlock(): bool;
    fn isReplaced(): bool;
    fn isCompressibleReplaced(): bool;
    fn boxSizing(): BoxSizing;
    fn direction(): Direction;
    fn overflow(): Point<Overflow>;
    fn scrollbarWidth(): f32;
    fn position(): Position;
    fn inset(): Rect<LengthPercentageAuto>;
    fn isContainingBlock(): ContainingBlockClaims;
    fn size(): Size<Dimension>;
    fn minSize(): Size<Dimension>;
    fn maxSize(): Size<Dimension>;
    fn aspectRatio(): f32?;
    fn margin(): Rect<LengthPercentageAuto>;
    fn padding(): Rect<LengthPercentage>;
    fn border(): Rect<LengthPercentage>;
    fn contain(): Contain;
}

export trait OofItemStyle {
    fn alignSelf(): AlignSelf;
    fn justifySelf(): AlignSelf;
    fn isTable(): bool;
    fn gridRow(): Line<GridPlacement>;
    fn gridColumn(): Line<GridPlacement>;
}

export trait BlockContainerStyle {
    fn textAlign(): TextAlign;
    fn alignContent(): AlignContent?;
    fn justifyItems(): AlignItems?;
}

export trait BlockItemStyle {
    fn isTable(): bool;
    fn float(): Float;
    fn clear(): Clear;
    fn alignSelf(): AlignSelf;
    fn justifySelf(): AlignSelf;
    fn alignContent(): AlignContent?;
}

export trait FlexboxContainerStyle {
    fn flexDirection(): FlexDirection;
    fn flexWrap(): FlexWrap;
    fn flexLineCount(): u16;
    fn gap(): Size<LengthPercentage>;
    fn alignContent(): AlignContent?;
    fn alignItems(): AlignItems?;
    fn justifyContent(): JustifyContent?;
}

export trait FlexboxItemStyle {
    fn flexBasis(): Dimension;
    fn flexGrow(): f32;
    fn flexShrink(): f32;
    fn alignSelf(): AlignSelf;
}

export trait GridContainerStyle {
    fn gridTemplateRows(): &[]TrackSizingFunction;
    fn gridTemplateColumns(): &[]TrackSizingFunction;
    fn gridAutoRows(): TrackSizingFunction;
    fn gridAutoColumns(): TrackSizingFunction;
    fn gridTemplateAreas(): &[]string;
    fn gridTemplateColumnNames(): &[]NamedGridLine;
    fn gridTemplateRowNames(): &[]NamedGridLine;
    fn gridAutoFlow(): GridAutoFlow;
    fn gap(): Size<LengthPercentage>;
    fn alignContent(): AlignContent?;
    fn justifyContent(): JustifyContent?;
    fn alignItems(): AlignItems?;
    fn justifyItems(): AlignItems?;
}

export trait GridItemStyle {
    fn gridRow(): Line<GridPlacement>;
    fn gridColumn(): Line<GridPlacement>;
    fn alignSelf(): AlignSelf;
    fn justifySelf(): AlignSelf;
}

export class StyleView {
    style: Style,
    fn from(s: Style): StyleView;
    fn default(): StyleView;
    fn boxGenerationMode(): BoxGenerationMode;
    fn isBlock(): bool;
    fn isReplaced(): bool;
    fn isCompressibleReplaced(): bool;
    fn boxSizing(): BoxSizing;
    fn direction(): Direction;
    fn overflow(): Point<Overflow>;
    fn scrollbarWidth(): f32;
    fn position(): Position;
    fn inset(): Rect<LengthPercentageAuto>;
    fn isContainingBlock(): ContainingBlockClaims;
    fn size(): Size<Dimension>;
    fn minSize(): Size<Dimension>;
    fn maxSize(): Size<Dimension>;
    fn aspectRatio(): f32?;
    fn margin(): Rect<LengthPercentageAuto>;
    fn padding(): Rect<LengthPercentage>;
    fn border(): Rect<LengthPercentage>;
    fn contain(): Contain;
    fn alignSelf(): AlignSelf;
    fn justifySelf(): AlignSelf;
    fn isTable(): bool;
    fn gridRow(): Line<GridPlacement>;
    fn gridColumn(): Line<GridPlacement>;
    fn textAlign(): TextAlign;
    fn float(): Float;
    fn clear(): Clear;
    fn flexDirection(): FlexDirection;
    fn flexWrap(): FlexWrap;
    fn flexLineCount(): u16;
    fn gap(): Size<LengthPercentage>;
    fn alignContent(): AlignContent?;
    fn alignItems(): AlignItems?;
    fn justifyContent(): JustifyContent?;
    fn justifyItems(): AlignItems?;
    fn flexBasis(): Dimension;
    fn flexGrow(): f32;
    fn flexShrink(): f32;
    fn gridTemplateRows(): &[]TrackSizingFunction;
    fn gridTemplateColumns(): &[]TrackSizingFunction;
    fn gridAutoRows(): TrackSizingFunction;
    fn gridAutoColumns(): TrackSizingFunction;
    fn gridTemplateAreas(): &[]string;
    fn gridTemplateColumnNames(): &[]NamedGridLine;
    fn gridTemplateRowNames(): &[]NamedGridLine;
    fn gridAutoFlow(): GridAutoFlow;
}

import { Point, Size, Rect, Line } from "./geometry.cp";
import { Dimension, LengthPercentage, LengthPercentageAuto, TrackSizingFunction, GridPlacement } from "./style.cp";
import { CompactLength } from "./compact_length.cp";
export trait TaffyZero {
    fn taffyZero(): Self;
}

export trait TaffyAuto {
    fn taffyAuto(): Self;
}

export trait TaffyMinContent {
    fn taffyMinContent(): Self;
}

export trait TaffyMaxContent {
    fn taffyMaxContent(): Self;
}

export trait TaffyFitContent {
    fn taffyFitContent(argument: LengthPercentage): Self;
}

export trait TaffyGridLine {
    fn fromLineIndex(index: i16): Self;
}

export trait TaffyGridSpan {
    fn fromSpan(count: u16): Self;
}

export trait FromLength {
    fn fromLength(val: f32): Self;
}

export trait FromPercent {
    fn fromPercent(val: f32): Self;
}

export trait FromFr {
    fn fromFr(val: f32): Self;
}

export fn zero(comptime T: type): T;
export fn auto(comptime T: type): T;
export fn minContent(comptime T: type): T;
export fn maxContent(comptime T: type): T;
export fn fitContent(comptime T: type, argument: LengthPercentage): T;
export fn fromLength(comptime T: type, val: f32): T;
export fn fromPercent(comptime T: type, val: f32): T;
export fn fromFr(comptime T: type, val: f32): T;
export fn line(comptime T: type, index: i16): T;
export fn span(comptime T: type, count: u16): T;
export fn lengthPx(v: f32): Dimension;
export fn percentVal(v: f32): Dimension;
export fn autoDim(): Dimension;
export fn zeroDim(): Dimension;
export fn lpPx(v: f32): LengthPercentage;
export fn lpPercentVal(v: f32): LengthPercentage;
export fn lpZeroVal(): LengthPercentage;
export fn lpaPx(v: f32): LengthPercentageAuto;
export fn lpaPercentVal(v: f32): LengthPercentageAuto;
export fn lpaAutoVal(): LengthPercentageAuto;
export fn lpaZeroVal(): LengthPercentageAuto;
export fn frVal(v: f32): TrackSizingFunction;
export fn flexTrack(flex_fraction: f32): TrackSizingFunction;
export fn autoTrack(): TrackSizingFunction;
export fn lengthTrack(v: f32): TrackSizingFunction;
export fn percentTrack(v: f32): TrackSizingFunction;
export fn minContentTrack(): TrackSizingFunction;
export fn maxContentTrack(): TrackSizingFunction;
export fn fitContentPxTrack(limit: f32): TrackSizingFunction;
export fn fitContentPercentTrack(limit: f32): TrackSizingFunction;
export fn minmaxTrack(min_fn: TrackSizingFunction, max_fn: TrackSizingFunction): TrackSizingFunction;
export fn repeatTrack(count: u16, track: TrackSizingFunction): TrackSizingFunction;
export fn repeatTracks(count: u16, tracks: &[]TrackSizingFunction): TrackSizingFunction;
export fn repeatAutoFill(track: TrackSizingFunction): TrackSizingFunction;
export fn repeatAutoFit(track: TrackSizingFunction): TrackSizingFunction;
export fn repeatAutoFillTracks(tracks: &[]TrackSizingFunction): TrackSizingFunction;
export fn repeatAutoFitTracks(tracks: &[]TrackSizingFunction): TrackSizingFunction;
export fn evenlySizedTracks(count: u16): TrackSizingFunction;
export fn gridLine(index: i16): GridPlacement;
export fn gridSpan(count: u16): GridPlacement;
export fn gridAutoPlacement(): GridPlacement;
export fn gridNamedLinePlacement(line_name: string, nth: i16): GridPlacement;
export fn gridNamedSpanPlacement(line_name: string, count: u16): GridPlacement;
export fn pointVal(comptime T: type, x: T, y: T): Point<T>;
export fn pointAll(comptime T: type, v: T): Point<T>;
export fn pointZeroOf(comptime T: type): Point<T>;
export fn pointAutoOf(comptime T: type): Point<T>;
export fn pointLengthOf(comptime T: type, v: f32): Point<T>;
export fn pointPercentOf(comptime T: type, v: f32): Point<T>;
export fn lineVal(comptime T: type, start: T, end: T): Line<T>;
export fn lineAll(comptime T: type, v: T): Line<T>;
export fn lineZeroOf(comptime T: type): Line<T>;
export fn lineAutoOf(comptime T: type): Line<T>;
export fn lineLengthOf(comptime T: type, v: f32): Line<T>;
export fn linePercentOf(comptime T: type, v: f32): Line<T>;
export fn sizeVal(comptime T: type, width: T, height: T): Size<T>;
export fn sizeAll(comptime T: type, v: T): Size<T>;
export fn sizeZeroOf(comptime T: type): Size<T>;
export fn sizeAutoOf(comptime T: type): Size<T>;
export fn sizeLengthOf(comptime T: type, v: f32): Size<T>;
export fn sizePercentOf(comptime T: type, v: f32): Size<T>;
export fn rectAll(comptime T: type, v: T): Rect<T>;
export fn rectAxes(comptime T: type, horizontal: T, vertical: T): Rect<T>;
export fn rectSides(comptime T: type, left: T, right: T, top: T, bottom: T): Rect<T>;
export fn rectZeroOf(comptime T: type): Rect<T>;
export fn rectAutoOf(comptime T: type): Rect<T>;
export fn rectLengthOf(comptime T: type, v: f32): Rect<T>;
export fn rectPercentOf(comptime T: type, v: f32): Rect<T>;
import { AvailableSpace } from "./geometry.cp";
import { CompactLength } from "./compact_length.cp";
import { Display, Position, BoxSizing, Overflow, Direction, Contain, TextAlign, Float, Clear, BoxGenerationMode, Dimension, LengthPercentage, LengthPercentageAuto, FlexDirection, FlexWrap, AlignItems, AlignSelf, AlignContent, JustifyContent, GridAutoFlow, GridPlacement, TrackSizingFunction, TrackSizingKind, NamedGridLine } from "./style.cp";
export error CssParseError { UnexpectedToken, EndOfInput, ExpectedIdent, ExpectedNumber, ExpectedInteger, ExpectedDimension, ExpectedPercentage, ExpectedComma, ExpectedParenBlock, ExpectedBracketBlock, UnclosedBlock, TrailingTokens, InvalidValue, CapacityExceeded }

export class ParseError {
    kind: CssParseError,
    offset: usize,
    message: string,
    fn fromKind(kind: CssParseError, offset: usize): ParseError;
}

export fn cssParseErrorMessage(kind: CssParseError): string;
export class CssDimensionToken {
    value: f32,
    unit: string,
}

export class CssParserState {
    pos: usize,
}

export fn asciiEqIgnoreCase(a: string, b: string): bool;
export fn isCssWhitespace(ch: u8): bool;
export fn isAsciiDigit(ch: u8): bool;
export fn isIdentStartByte(ch: u8): bool;
export fn isIdentContinueByte(ch: u8): bool;
export class CssParser {
    input: string,
    pos: usize,
    fn init(input: string): CssParser;
    fn save(): CssParserState;
    fn restore(_: auto, state: CssParserState);
    fn remaining(): string;
    fn skipWhitespace(_: auto);
    fn isExhausted(_: auto): bool;
    fn expectExhausted(_: auto): void ! CssParseError;
    fn peekByte(_: auto): u8?;
    fn expectIdent(_: auto): string ! CssParseError;
    fn scanNumberEnd(_: auto): usize ! CssParseError;
    fn expectNumber(_: auto): f32 ! CssParseError;
    fn expectInteger(_: auto): i32 ! CssParseError;
    fn expectDimension(_: auto): CssDimensionToken ! CssParseError;
    fn expectPercentage(_: auto): f32 ! CssParseError;
    fn expectComma(_: auto): void ! CssParseError;
    fn expectParenBlock(_: auto): string ! CssParseError;
    fn expectSquareBracketBlock(_: auto): string ! CssParseError;
    fn expectFunction(_: auto, expected_name: string): string ! CssParseError;
}

export fn parseDisplayFromParser(parser: &mut CssParser): Display ! CssParseError;
export fn parseDisplay(input: string): Display ! CssParseError;
export fn parsePositionFromParser(parser: &mut CssParser): Position ! CssParseError;
export fn parsePosition(input: string): Position ! CssParseError;
export fn parseBoxSizingFromParser(parser: &mut CssParser): BoxSizing ! CssParseError;
export fn parseBoxSizing(input: string): BoxSizing ! CssParseError;
export fn parseOverflowFromParser(parser: &mut CssParser): Overflow ! CssParseError;
export fn parseOverflow(input: string): Overflow ! CssParseError;
export fn parseDirectionFromParser(parser: &mut CssParser): Direction ! CssParseError;
export fn parseDirection(input: string): Direction ! CssParseError;
export fn parseContainFromParser(parser: &mut CssParser): Contain ! CssParseError;
export fn parseContain(input: string): Contain ! CssParseError;
export fn parseTextAlignFromParser(parser: &mut CssParser): TextAlign ! CssParseError;
export fn parseTextAlign(input: string): TextAlign ! CssParseError;
export fn parseFloatFromParser(parser: &mut CssParser): Float ! CssParseError;
export fn parseFloat(input: string): Float ! CssParseError;
export fn parseClearFromParser(parser: &mut CssParser): Clear ! CssParseError;
export fn parseClear(input: string): Clear ! CssParseError;
export fn parseBoxGenerationModeFromParser(parser: &mut CssParser): BoxGenerationMode ! CssParseError;
export fn parseBoxGenerationMode(input: string): BoxGenerationMode ! CssParseError;
export fn parseLengthPercentageFromParser(parser: &mut CssParser): LengthPercentage ! CssParseError;
export fn parseLengthPercentage(input: string): LengthPercentage ! CssParseError;
export fn parseLengthPercentageAutoFromParser(parser: &mut CssParser): LengthPercentageAuto ! CssParseError;
export fn parseLengthPercentageAuto(input: string): LengthPercentageAuto ! CssParseError;
export fn parseDimensionCompactFromParser(parser: &mut CssParser): CompactLength ! CssParseError;
export fn parseDimensionCompact(input: string): CompactLength ! CssParseError;
export fn parseDimensionFromParser(parser: &mut CssParser): Dimension ! CssParseError;
export fn parseDimension(input: string): Dimension ! CssParseError;
export fn parseAvailableSpaceFromParser(parser: &mut CssParser): AvailableSpace ! CssParseError;
export fn parseAvailableSpace(input: string): AvailableSpace ! CssParseError;
export fn parseFlexDirectionFromParser(parser: &mut CssParser): FlexDirection ! CssParseError;
export fn parseFlexDirection(input: string): FlexDirection ! CssParseError;
export fn parseFlexWrapFromParser(parser: &mut CssParser): FlexWrap ! CssParseError;
export fn parseFlexWrap(input: string): FlexWrap ! CssParseError;
export enum ParseAlignmentSafety {
    Default,
    Safe,
    Unsafe
}

export class ParsedAlignItems {
    keyword: AlignItems,
    safety: ParseAlignmentSafety,
    is_normal: bool,
    is_self_start: bool,
    is_self_end: bool,
    fn isSafe(): bool;
}

export class ParsedAlignSelf {
    keyword: AlignSelf,
    safety: ParseAlignmentSafety,
    is_normal: bool,
    is_self_start: bool,
    is_self_end: bool,
    fn isSafe(): bool;
}

export class ParsedAlignContent {
    keyword: AlignContent,
    safety: ParseAlignmentSafety,
    is_normal: bool,
    fn isSafe(): bool;
}

export class ParsedJustifyContent {
    keyword: JustifyContent,
    safety: ParseAlignmentSafety,
    is_normal: bool,
    fn isSafe(): bool;
}

export fn parseSafeAlignItemsKeyword(pos: string, safety: ParseAlignmentSafety): ParsedAlignItems ! CssParseError;
export fn parseAlignItemsWithSafetyFromParser(parser: &mut CssParser): ParsedAlignItems ! CssParseError;
export fn parseAlignItemsWithSafety(input: string): ParsedAlignItems ! CssParseError;
export fn parseAlignItems(input: string): AlignItems ! CssParseError;
export fn alignItemsToSelf(item: AlignItems): AlignSelf;
export fn parseAlignSelfWithSafetyFromParser(parser: &mut CssParser): ParsedAlignSelf ! CssParseError;
export fn parseAlignSelfWithSafety(input: string): ParsedAlignSelf ! CssParseError;
export fn parseAlignSelf(input: string): AlignSelf ! CssParseError;
export fn parseJustifyItems(input: string): AlignItems ! CssParseError;
export fn parseJustifySelf(input: string): AlignSelf ! CssParseError;
export fn parseSafeAlignContentKeyword(pos: string, safety: ParseAlignmentSafety): ParsedAlignContent ! CssParseError;
export fn parseAlignContentWithSafetyFromParser(parser: &mut CssParser): ParsedAlignContent ! CssParseError;
export fn parseAlignContentWithSafety(input: string): ParsedAlignContent ! CssParseError;
export fn parseAlignContent(input: string): AlignContent ! CssParseError;
export fn alignContentToJustify(ac: AlignContent): JustifyContent;
export fn parseJustifyContentWithSafety(input: string): ParsedJustifyContent ! CssParseError;
export fn parseJustifyContent(input: string): JustifyContent ! CssParseError;
export fn saturatingI16(value: i32): i16;
export fn saturatingU16(value: i32): u16;
export fn parseGridAutoFlowFromParser(parser: &mut CssParser): GridAutoFlow ! CssParseError;
export fn parseGridAutoFlow(input: string): GridAutoFlow ! CssParseError;
export fn parseGridPlacementFromParser(parser: &mut CssParser): GridPlacement ! CssParseError;
export fn parseGridPlacement(input: string): GridPlacement ! CssParseError;
export fn parseMinTrackSizingFunctionFromParser(parser: &mut CssParser): TrackSizingFunction ! CssParseError;
export fn parseMinTrackSizingFunction(input: string): TrackSizingFunction ! CssParseError;
export fn parseMaxTrackSizingCompactFromParser(parser: &mut CssParser): CompactLength ! CssParseError;
export fn compactMaxToTrackSizing(compact: CompactLength): TrackSizingFunction;
export fn parseMaxTrackSizingFunctionFromParser(parser: &mut CssParser): TrackSizingFunction ! CssParseError;
export fn parseMaxTrackSizingFunction(input: string): TrackSizingFunction ! CssParseError;
export fn parseTrackSizingFunctionFromParser(parser: &mut CssParser): TrackSizingFunction ! CssParseError;
export fn parseTrackSizingFunction(input: string): TrackSizingFunction ! CssParseError;
export enum RepetitionCountKind {
    AutoFill,
    AutoFit,
    Count
}

export class RepetitionCount {
    kind: RepetitionCountKind,
    count: u16,
    fn exact(n: u16): RepetitionCount;
    fn autoFill(): RepetitionCount;
    fn autoFit(): RepetitionCount;
}

export fn parseRepetitionCountFromParser(parser: &mut CssParser): RepetitionCount ! CssParseError;
export fn parseRepetitionCount(input: string): RepetitionCount ! CssParseError;
export class GridTemplateTrackList {
    tracks: [64]TrackSizingFunction,
    track_len: usize,
    line_names: [64]NamedGridLine,
    line_name_len: usize,
    fn isEmpty(): bool;
    fn len(): usize;
    fn lineNameCount(): usize;
    fn getTrack(idx: usize): TrackSizingFunction?;
    fn getLineName(idx: usize): NamedGridLine?;
    fn pushTrack(_: auto, track: TrackSizingFunction): void ! CssParseError;
    fn pushLineName(_: auto, line_name: string, line_idx: u16): void ! CssParseError;
}

export class GridAutoTrackList {
    tracks: [64]TrackSizingFunction,
    track_len: usize,
    fn isEmpty(): bool;
    fn len(): usize;
    fn getTrack(idx: usize): TrackSizingFunction?;
    fn pushTrack(_: auto, track: TrackSizingFunction): void ! CssParseError;
}

export fn tryParseLineNamesInto(parser: &mut CssParser, out: &mut GridTemplateTrackList, line_idx: u16): void ! CssParseError;
export fn parseGridTemplateComponentInto(parser: &mut CssParser, out: &mut GridTemplateTrackList): void ! CssParseError;
export fn parseGridTemplateComponent(input: string): TrackSizingFunction ! CssParseError;
export fn parseGridTemplateTracksFromParser(parser: &mut CssParser): GridTemplateTrackList ! CssParseError;
export fn parseGridTemplateTracks(input: string): GridTemplateTrackList ! CssParseError;
export fn parseGridAutoTracksFromParser(parser: &mut CssParser): GridAutoTrackList ! CssParseError;
export fn parseGridAutoTracks(input: string): GridAutoTrackList ! CssParseError;
import { Size, AvailableSpace, AvailableSpaceKind, f32Max, f32Min } from "./geometry.cp";
export enum RunMode {
    PerformLayout,
    ComputeSize
}

export enum SizingMode {
    InherentSize,
    ContentSize
}

export class CollapsibleMarginSet {
    positive: f32,
    negative: f32,
    fn zero(): CollapsibleMarginSet;
    fn fromMargin(margin: f32): CollapsibleMarginSet;
    fn collapseWithMargin(margin: f32): CollapsibleMarginSet;
    fn collapseWithSet(other: CollapsibleMarginSet): CollapsibleMarginSet;
    fn resolve(): f32;
}

export class LayoutInput {
    run_mode: RunMode,
    sizing_mode: SizingMode,
    known_width: f32?,
    known_height: f32?,
    parent_width: f32?,
    parent_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    vertical_margins_collapsible_start: bool,
    vertical_margins_collapsible_end: bool,
}

export class LayoutOutput {
    size: Size<f32>,
    content_size: Size<f32>,
    first_baseline_x: f32?,
    first_baseline_y: f32?,
    top_margin: CollapsibleMarginSet,
    bottom_margin: CollapsibleMarginSet,
    margins_can_collapse_through: bool,
    fn fromSize(w: f32, h: f32): LayoutOutput;
    fn zero(): LayoutOutput;
}

export class CacheKey {
    known_width: f32?,
    known_height: f32?,
    avail_width: AvailableSpace,
    avail_height: AvailableSpace,
    parent_width: f32?,
    parent_height: f32?,
    sizing_mode: SizingMode,
    collapsible_start: bool,
    collapsible_end: bool,
    fn fromInput(input: LayoutInput): CacheKey;
}

export fn optF32Eq(a: f32?, b: f32?): bool;
export fn availEq(a: AvailableSpace, b: AvailableSpace): bool;
export fn cacheKeyEq(a: CacheKey, b: CacheKey): bool;
export class LayoutCache {
    has_final: bool,
    final_key: CacheKey,
    final_output: LayoutOutput,
    measure_valid: [9]bool,
    measure_keys: [9]CacheKey,
    measure_outputs: [9]LayoutOutput,
    recently_used_mask: u16,
    next_measure_slot: usize,
    is_empty: bool,
    fn init(): LayoutCache;
    fn clear(_: auto);
    fn get(_: auto, input: LayoutInput): LayoutOutput?;
    fn store(_: auto, input: LayoutInput, output: LayoutOutput);
}

import { Point, Size, Rect, AvailableSpace, Layout, f32Max, f32Min, f32Clamp, rectHorizontalSum, rectVerticalSum } from "./geometry.cp";
import { Overflow, Display, BoxSizing, Position, Dimension, TrackSizingFunction, NamedGridLine, Style, resolveRectLp, resolveRectLpa } from "./style.cp";
import { CACHE_SIZE, RunMode, SizingMode, CollapsibleMarginSet, LayoutInput, LayoutOutput, CacheKey, LayoutCache } from "./cache.cp";
export { CACHE_SIZE, RunMode, SizingMode, CollapsibleMarginSet, LayoutInput, LayoutOutput, CacheKey, LayoutCache };
export error TaffyError { InvalidNode, ChildIndexOutOfBounds, OutOfMemory }

export class MeasureContext {
    user_data: usize,
    tag: u32,
    flags: u32,
    fn fromId(id: usize): MeasureContext;
    fn withTag(id: usize, tag: u32): MeasureContext;
}

export class NodeData {
    style: Style,
    layout: Layout,
    unrounded_layout: Layout,
    parent: NodeId?,
    parent_id: NodeId?,
    children: []NodeId,
    children_len: usize,
    hoisted_children: std.ArrayList(NodeId),
    owned_cols: []TrackSizingFunction,
    owned_rows: []TrackSizingFunction,
    owned_col_subtracks: []TrackSizingFunction,
    owned_row_subtracks: []TrackSizingFunction,
    owned_areas: []string,
    owned_col_names: []NamedGridLine,
    owned_row_names: []NamedGridLine,
    cache: LayoutCache,
    node_context: MeasureContext?,
    dirty: bool,
    removed: bool,
}

export class ClonedTrackSlices {
    main: []TrackSizingFunction,
    sub: []TrackSizingFunction,
}

export class TaffyStore {
    allocator: std.mem.Allocator,
    nodes: []NodeData,
    nodes_len: usize,
    live_nodes: usize,
    active_measure_fn: MeasureFn?,
    active_measure_ctx: MeasureContext?,
    cache_hits: u64,
    cache_misses: u64,
    fn init(): TaffyStore;
    fn initWithAllocator(allocator: std.mem.Allocator): TaffyStore;
    fn freeNodeResources(_: auto, idx: usize);
    fn deinit(_: auto);
    fn clear(_: auto);
    fn isValid(id: NodeId): bool;
    fn ensureNodeCapacity(_: auto, needed: usize): bool;
    fn cloneTrackList(_: auto, src: &[]TrackSizingFunction): ClonedTrackSlices;
    fn cloneStringList(_: auto, src: &[]string): []string;
    fn cloneNamedLineList(_: auto, src: &[]NamedGridLine): []NamedGridLine;
    fn cloneStyleTracks(_: auto, node_idx: usize, style: Style);
    fn markDirty(_: auto, id: NodeId);
    fn isDirty(id: NodeId): bool;
    fn allocNode(_: auto, style: Style): NodeId ! TaffyError;
    fn remove(_: auto, node: NodeId): NodeId ! TaffyError;
    fn setNodeStyle(_: auto, id: NodeId, style: Style): void ! TaffyError;
    fn setNodeContext(_: auto, id: NodeId, ctx: MeasureContext?): void ! TaffyError;
    fn getNodeContext(id: NodeId): MeasureContext?;
    fn setNodeChildren(_: auto, parent: NodeId, children: &[]NodeId): void ! TaffyError;
    fn appendNodeChild(_: auto, parent: NodeId, child: NodeId): void ! TaffyError;
    fn insertChildAtIndex(_: auto, parent: NodeId, child_index: usize, child: NodeId): void ! TaffyError;
    fn removeChildAtIndex(_: auto, parent: NodeId, child_index: usize): NodeId ! TaffyError;
    fn removeChild(_: auto, parent: NodeId, child: NodeId): NodeId ! TaffyError;
    fn replaceChildAtIndex(_: auto, parent: NodeId, child_index: usize, new_child: NodeId): NodeId ! TaffyError;
    fn getParent(child: NodeId): NodeId?;
    fn getHoistedChildren(node: NodeId): &[]NodeId;
    fn setHoistedChildren(_: auto, node: NodeId, hoisted: &[]NodeId);
    fn addHoistedChildren(_: auto, node: NodeId, hoisted: &[]NodeId);
    fn clearHoistedChildren(_: auto, node: NodeId);
    fn getChildren(id: NodeId): &[]NodeId;
    fn getStyle(id: NodeId): Style;
    fn getLayout(id: NodeId): Layout;
    fn getUnroundedLayout(id: NodeId): Layout;
    fn setUnroundedLayout(_: auto, id: NodeId, layout: Layout);
    fn setFinalLayout(_: auto, id: NodeId, layout: Layout);
    fn setLayout(_: auto, id: NodeId, layout: Layout);
    fn setLocation(_: auto, id: NodeId, x: f32, y: f32);
}

export fn resolveScrollbarGutter(style: Style): Size<f32>;
export fn resolveDimBorderBox(dim: Dimension, parent_size: f32?, pb_sum: f32, box_sizing: BoxSizing): f32?;
export fn applyAspectRatioToSize(size: Size<f32?>, aspect_ratio: f32?, pb_w: f32, pb_h: f32, box_sizing: BoxSizing): Size<f32?>;
export fn resolveNodeExplicitSize(style: Style, parent_w: f32?, parent_h: f32?, pb_w: f32, pb_h: f32): Size<f32?>;
export fn resolveNodeMinSize(style: Style, parent_w: f32?, parent_h: f32?, pb_w: f32, pb_h: f32): Size<f32?>;
export fn resolveNodeMaxSize(style: Style, parent_w: f32?, parent_h: f32?, pb_w: f32, pb_h: f32): Size<f32?>;
export fn markHiddenSubtree(store: &mut TaffyStore, node_id: NodeId);
export fn computeLeafLayout(store: &mut TaffyStore, node_id: NodeId, input: LayoutInput): LayoutOutput;
export fn layoutAbsoluteChildren(store: &mut TaffyStore, parent_id: NodeId, container_size: Size<f32>, border: Rect<f32>, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput);
import { Size, Rect, AvailableSpace, f32Max, resolveOrZero } from "./geometry.cp";
import { NodeId, SizingMode } from "./store.cp";
import { AbsoluteAxis, measureChildSize, measureChildSizeBoth } from "./traits.cp";
export enum SizingKeywordKind {
    None,
    MinContent,
    MaxContent,
    FitContent,
    FitContentPx,
    FitContentPercent,
    Stretch
}

export class SizingKeyword {
    kind: SizingKeywordKind,
    value: f32,
    fn none(): SizingKeyword;
    fn minContent(): SizingKeyword;
    fn maxContent(): SizingKeyword;
    fn fitContent(): SizingKeyword;
    fn fitContentPx(px: f32): SizingKeyword;
    fn fitContentPercent(pct: f32): SizingKeyword;
    fn stretch(): SizingKeyword;
    fn isKeyword(): bool;
}

export enum SizingKeywordResolutionKind {
    Measure,
    Exact
}

export class SizingKeywordResolution {
    kind: SizingKeywordResolutionKind,
    available_space: AvailableSpace,
    exact_value: f32,
    fn measure(avail: AvailableSpace): SizingKeywordResolution;
    fn exact(val: f32): SizingKeywordResolution;
    fn isMeasure(): bool;
    fn isExact(): bool;
}

export fn resolveSizingKeyword(keyword: SizingKeyword, stretch_size: f32?, percent_resolution_basis: f32?): SizingKeywordResolution?;
export fn resolveAbsoluteSizingKeywords(comptime Tree: type, tree: &mut Tree, node: NodeId, known_dimensions: &mut Size<f32?>, keyword_size: Size<SizingKeyword>, area_size: Size<f32>, inset: Rect<f32?>, margin: Rect<f32?>, sizing_mode: SizingMode);
import { Point, Size, AvailableSpace, FloatInsets, f32Max, f32Min } from "./geometry.cp";
import { Clear, Direction, FloatDirection } from "./style.cp";
export fn insetGet(insets: FloatInsets, direction: FloatDirection): f32;
export fn insetSet(insets: &mut FloatInsets, direction: FloatDirection, val: f32);
export fn insetAddSide(insets: &mut FloatInsets, direction: FloatDirection, delta: f32);
export class FloatBox {
    id: u64,
    width: f32,
    height: f32,
    fn fromSize(id: u64, size: Size<f32>): FloatBox;
}

export class ContentSlot {
    segment_id: usize?,
    x: f32,
    y: f32,
    width: f32,
    height: f32,
}

export class BfcSlot {
    segment_id: usize?,
    x: f32,
    y: f32,
    border_width: f32,
    stretch_width: f32,
    height: f32,
}

export class PlacedFloatedBox {
    id: u64,
    width: f32,
    height: f32,
    x_inset: f32,
    y: f32,
}

export class ClearanceResult {
    y: f32,
    has_clearance: bool,
}

export class AvailableBand {
    segment_id: usize?,
    left: f32,
    right: f32,
    width: f32,
    y: f32,
    height: f32,
}

export class SegmentRange {
    start: usize,
    end: usize,
}

export class Segment {
    y_start: f32,
    y_end: f32,
    insets: FloatInsets,
    has_float_left: bool,
    has_float_right: bool,
    fn hasFloat(direction: FloatDirection): bool;
    fn setHasFloat(_: auto, direction: FloatDirection, val: bool);
    fn fitsFloatWidth(floated_box: Size<f32>, direction: FloatDirection, bfc_width: f32, cb_insets: FloatInsets): bool;
    fn unionWith(_: auto, other: Segment);
    fn isNarrowerThan(other: Segment): bool;
}

export fn floatFitsHorizontally(width: f32, direction: FloatDirection, bfc_width: f32, float_insets: FloatInsets, cb_insets: FloatInsets): bool;
export class FloatFitter {
    bfc_width: f32,
    slot_height: f64,
    float_insets: FloatInsets,
    cb_insets: FloatInsets,
    fn init(bfc_width: f32, slot_height: f32, cb_insets: FloatInsets): FloatFitter;
    fn unionInsets(_: auto, insets: FloatInsets);
    fn placedInset(direction: FloatDirection): f32;
    fn fitsHorizontally(width: f32, direction: FloatDirection): bool;
    fn addHeight(_: auto, height: f32);
    fn fitsVertically(height: f32): bool;
}

export class FloatContext {
    allocator: std.mem.Allocator,
    available_width: f32,
    has_floats: bool,
    left_floats: std.ArrayList(PlacedFloatedBox),
    right_floats: std.ArrayList(PlacedFloatedBox),
    segments: std.ArrayList(Segment),
    last_placed_left: SegmentRange,
    last_placed_right: SegmentRange,
    clear_bottom_left: f32?,
    clear_bottom_right: f32?,
    float_ceiling: f32?,
    fn init(): FloatContext;
    fn initWithAllocator(allocator: std.mem.Allocator): FloatContext;
    fn deinit(_: auto);
    fn hasFloats(): bool;
    fn hasActiveFloats(min_y: f32): bool;
    fn setWidth(_: auto, available_width: f32);
    fn leftFloats(): &[]PlacedFloatedBox;
    fn rightFloats(): &[]PlacedFloatedBox;
    fn subdivideSegment(_: auto, idx: usize, divide_at_y: f32);
    fn placedPosition(placed: PlacedFloatedBox, direction: FloatDirection): Point<f32>;
    fn updateLastPlacedFloat(_: auto, direction: FloatDirection, start: usize, end: usize);
    fn placeFloatedBox(_: auto, id: u64, floated_box: Size<f32>, min_y: f32, containing_block_insets: FloatInsets, direction: FloatDirection, clear: Clear): Point<f32>;
    fn placeLeftFloat(_: auto, box: FloatBox, min_y: f32, containing_block_insets: FloatInsets, clear: Clear): Point<f32>;
    fn placeRightFloat(_: auto, box: FloatBox, min_y: f32, containing_block_insets: FloatInsets, clear: Clear): Point<f32>;
    fn placeFloatedBoxInner(_: auto, id: u64, floated_box: Size<f32>, in_min_y: f32, containing_block_insets: FloatInsets, direction: FloatDirection, clear: Clear): PlacedFloatedBox;
    fn firstSegmentAfter(hwm: usize, min_y: f32): usize?;
    fn clearedSegment(clear: Clear): usize?;
    fn clearedThreshold(clear: Clear): f32?;
    fn computeClearance(clear: Clear, min_y: f32): ClearanceResult;
    fn maxFloatBottom(): f32;
    fn findContentSlot(in_min_y: f32, height: f32, containing_block_insets: FloatInsets, clear: Clear, after: usize?): ContentSlot;
    fn availableBandAt(min_y: f32, height: f32, containing_block_insets: FloatInsets, clear: Clear, after: usize?): AvailableBand;
    fn findBfcSlot(in_min_y: f32, min_height: f32, containing_block_insets: FloatInsets, margins: FloatInsets, direction: Direction, clear: Clear, after: usize?): BfcSlot;
}

export class FloatIntrinsicWidthCalculator {
    available_width: AvailableSpace,
    side_sum_left: f32,
    side_sum_right: f32,
    contribution: f32,
    widest: f32,
    fn init(available_width: AvailableSpace): FloatIntrinsicWidthCalculator;
    fn addFloat(_: auto, width: f32, direction: FloatDirection, clear: Clear);
    fn result(): f32;
}

export fn intrinsicFloatWidth(available_width: AvailableSpace, floats: &[]FloatBox, directions: &[]FloatDirection, clears: &[]Clear): f32;
import { Point, Size, Rect, Line, AvailableSpace, Layout, f32Max, f32Min, f32Clamp, rectHorizontalSum, rectVerticalSum } from "./geometry.cp";
import { Display, Position, Direction, Overflow, BoxSizing, AlignItems, AlignSelf, Style, resolveRectLp } from "./style.cp";
import { NodeId, RunMode, SizingMode, LayoutInput, LayoutOutput, TaffyStore, ComputeChildFn, resolveScrollbarGutter, resolveDimBorderBox, applyAspectRatioToSize, resolveNodeExplicitSize, resolveNodeMinSize, resolveNodeMaxSize } from "./store.cp";
export enum AxisStaticEdge {
    Start,
    End,
    Center
}

export enum AlignmentSafety {
    Default,
    Safe,
    Unsafe
}

export class AxisStaticAlign {
    keyword: AxisStaticEdge,
    safety: AlignmentSafety,
    fallback: AxisStaticEdge,
}

export class AxisStaticPosition {
    area: Line<f32>,
    align_info: AxisStaticAlign,
    fn fromEdge(pos: f32, edge: AxisStaticEdge): AxisStaticPosition;
    fn fromAlignment(self_align: AlignSelf, fallback_items: AlignItems?, area: Line<f32>, reversed: bool): AxisStaticPosition;
}

export class OofCandidate {
    node: NodeId,
    order: u32,
    position: Position,
    static_position: Point<AxisStaticPosition>,
}

export class OofPositioningArea {
    size: Size<f32>,
    offset: Point<f32>,
}

export class OofBoxLayout {
    layout: Layout,
    overflow: Point<Overflow>,
}

export fn alignInLine(container: Line<f32>, size: f32, edge: AxisStaticEdge): f32;
export fn resolveStaticOffsetAxis(sp: AxisStaticPosition, size: f32, margin: Line<f32>): f32;
export fn resolveStaticOffset(static_position: Point<AxisStaticPosition>, final_size: Size<f32>, resolved_margin: Rect<f32>): Point<f32>;
export enum OofAlignment {
    Normal,
    Stretch,
    Start,
    Center,
    End
}

export fn absF32(v: f32): f32;
export class OofAxis {
    cb_size: f32,
    inset: Line<f32?>,
    margin: Line<f32?>,
    static_position: AxisStaticPosition,
    alignment: OofAlignment,
    safety: AlignmentSafety,
    is_inline: bool,
    reversed: bool,
    is_scroll_axis: bool,
    fn startEdge(): AxisStaticEdge;
    fn endEdge(): AxisStaticEdge;
    fn insetModifiedContainingBlock(): Line<f32>;
    fn insetModifiedContainingBlockSize(): f32;
    fn stretchFitSize(): f32;
    fn isStretchSized(is_replaced: bool, is_table: bool): bool;
    fn resolveMargins(size: f32): Line<f32>;
    fn position(size: f32, margin: Line<f32>): f32;
}

export fn clampOpt(val: f32?, min_v: f32?, max_v: f32?): f32?;
export fn computeAbsoluteChild(store: &mut TaffyStore, candidate: OofCandidate, area_size: Size<f32>, area_offset: Point<f32>, direction: Direction, container_overflow: Point<Overflow>, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): OofBoxLayout;
export fn layoutOofChildren(store: &mut TaffyStore, candidates: &[]OofCandidate, area: OofPositioningArea, direction: Direction, container_overflow: Point<Overflow>, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): Size<f32>;
import { Point, Size, Rect, Line, AvailableSpace, Layout, f32Max, f32Min, f32Clamp, rectHorizontalSum, rectVerticalSum } from "./geometry.cp";
import { Display, Position, Direction, Overflow, BoxSizing, TextAlign, AlignItems, AlignSelf, AlignContent, Float, FloatDirection, Clear, Style, resolveRectLp, resolveRectLpa } from "./style.cp";
import { NodeId, RunMode, SizingMode, CollapsibleMarginSet, LayoutInput, LayoutOutput, TaffyStore, ComputeChildFn, resolveScrollbarGutter, applyAspectRatioToSize, resolveNodeExplicitSize, resolveNodeMinSize, resolveNodeMaxSize, markHiddenSubtree } from "./store.cp";
import { FIT_TOLERANCE, FloatInsets, ContentSlot, BfcSlot, FloatContext, FloatIntrinsicWidthCalculator } from "./float.cp";
import { AxisStaticEdge, AxisStaticPosition, OofCandidate, OofPositioningArea, layoutOofChildren } from "./oof.cp";
export fn computeBlockAlignContentOffset(align_content: AlignContent, free_space: f32): f32;
export class FloatMark {
    left: usize,
    right: usize,
}

export class BlockFormattingContext {
    float_context: FloatContext,
    fn init(allocator: std.mem.Allocator): BlockFormattingContext;
    fn deinit(_: auto);
    fn rootBlockContext(): BlockContext;
}

export class AdjoiningFloats {
    left: bool,
    right: bool,
}

export class BlockContext {
    y_offset: f32,
    insets: FloatInsets,
    content_box_insets: FloatInsets,
    float_content_contribution: f32,
    is_root: bool,
    adjoining_float_left: bool,
    adjoining_float_right: bool,
    has_top_adjoining_floats: bool,
    top_adjoining_left: bool,
    top_adjoining_right: bool,
    fn subContext(additional_y_offset: f32, child_insets: FloatInsets): BlockContext;
    fn isBfcRoot(): bool;
    fn setWidth(bfc: &mut BlockFormattingContext, available_width: f32);
    fn applyContentBoxInset(_: auto, content_box_x_insets: FloatInsets);
    fn hasFloats(bfc: &mut BlockFormattingContext): bool;
    fn hasActiveFloats(bfc: &mut BlockFormattingContext, min_y: f32): bool;
    fn placeFloatedBox(_: auto, bfc: &mut BlockFormattingContext, id: u64, floated_box: Size<f32>, min_y: f32, direction: FloatDirection, clear: Clear, adjoins_unresolved_strut: bool): Point<f32>;
    fn floatMark(bfc: &mut BlockFormattingContext): FloatMark;
    fn findContentSlot(bfc: &mut BlockFormattingContext, min_y: f32, height: f32, clear: Clear, after: usize?): ContentSlot;
    fn findBfcSlot(bfc: &mut BlockFormattingContext, min_y: f32, min_height: f32, margins: FloatInsets, direction: Direction, clear: Clear, after: usize?): BfcSlot;
    fn clearedThreshold(bfc: &mut BlockFormattingContext, clear: Clear): f32?;
    fn hasAdjoiningFloat(clear: Clear): bool;
    fn mergeAdjoiningFloats(_: auto, flags: AdjoiningFloats);
    fn commitStrut(_: auto);
    fn topAdjoiningFloats(): AdjoiningFloats;
    fn addChildFloatedContentHeightContribution(_: auto, child_contribution: f32);
    fn floatedContentHeightContribution(): f32;
}

export class BlockItem {
    node_id: NodeId,
    order: u32,
    is_table: bool,
    is_in_same_bfc: bool,
    float: Float,
    clear: Clear,
    size: Size<f32?>,
    min_size: Size<f32?>,
    max_size: Size<f32?>,
    overflow: Point<Overflow>,
    scrollbar_width: f32,
    position: Position,
    direction: Direction,
    align_self: AlignSelf,
    justify_self: AlignSelf,
    padding: Rect<f32>,
    border: Rect<f32>,
    padding_border_sum: Size<f32>,
    computed_size: Size<f32>,
    static_position: Point<f32>,
    can_be_collapsed_through: bool,
    has_final_layout: bool,
    final_layout: Layout,
}

export class OverflowRect {
    left: f32,
    right: f32,
    top: f32,
    bottom: f32,
    fn zero(): OverflowRect;
    fn unionRect(other: OverflowRect): OverflowRect;
    fn unionBox(x: f32, y: f32, w: f32, h: f32): OverflowRect;
}

export class InFlowLayoutResult {
    overflow_rect: OverflowRect,
    content_height: f32,
    max_child_outer_width: f32,
    first_child_top_margin: CollapsibleMarginSet,
    last_child_bottom_margin: CollapsibleMarginSet,
    first_baseline: f32?,
}

export fn clampOptVal(val: f32?, lo: f32?, hi: f32?): f32?;
export fn styleEstablishesBfc(style: Style): bool;
export fn resolveRelativeOffset(style: Style, parent_w: f32?, parent_h: f32?, direction: Direction): Point<f32>;
export fn generateItemList(store: &mut TaffyStore, node_id: NodeId, inner_w: f32?, inner_h: f32?): std.ArrayList(BlockItem);
export fn determineContentBasedContainerWidth(store: &mut TaffyStore, items: &[]BlockItem, available_width: AvailableSpace, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): f32;
export fn resolveItemKnownDimensions(item: BlockItem, stretch_width: f32, is_stretch: bool): Size<f32?>;
export fn performFinalLayoutOnInFlowChildren(store: &mut TaffyStore, run_mode: RunMode, items_list: &mut std.ArrayList(BlockItem), container_outer_width: f32, container_percentage_resolution_height: f32?, content_box_inset: Rect<f32>, resolved_content_box_inset: Rect<f32>, resolved_border: Rect<f32>, resolved_padding: Rect<f32>, text_align: TextAlign, justify_items: AlignItems?, direction: Direction, own_margins_collapse_start: bool, own_margins_collapse_end: bool, bfc: &mut BlockFormattingContext, block_ctx: &mut BlockContext, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): InFlowLayoutResult;
export fn computeBlockLayoutWithCtx(store: &mut TaffyStore, node_id: NodeId, input: LayoutInput, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput, bfc: &mut BlockFormattingContext, block_ctx: &mut BlockContext): LayoutOutput;
export fn computeBlockLayout(store: &mut TaffyStore, node_id: NodeId, input: LayoutInput, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): LayoutOutput;
import { Point, Size, Rect, Line, AvailableSpace, Layout, f32Max, f32Min, f32Clamp, rectHorizontalSum, rectVerticalSum } from "./geometry.cp";
import { Display, Direction, Overflow, BoxSizing, BoxGenerationMode, Position, Contain, FlexDirection, FlexWrap, JustifyContent, AlignItems, AlignSelf, AlignContent, Style, resolveAlignSelf, resolveRectLp, resolveRectLpa } from "./style.cp";
import { NodeId, RunMode, SizingMode, LayoutInput, LayoutOutput, TaffyStore, ComputeChildFn, resolveScrollbarGutter, applyAspectRatioToSize, resolveDimBorderBox, resolveNodeExplicitSize, resolveNodeMinSize, resolveNodeMaxSize, markHiddenSubtree } from "./store.cp";
import { AxisStaticEdge, AlignmentSafety, AxisStaticAlign, AxisStaticPosition, OofCandidate, OofPositioningArea, layoutOofChildren } from "./oof.cp";
export class FlexItem {
    node: NodeId,
    position: Position,
    relative_inset_x: f32,
    relative_inset_y: f32,
    margin_main_start: f32,
    margin_main_end: f32,
    margin_cross_start: f32,
    margin_cross_end: f32,
    margin_main_start_auto: bool,
    margin_main_end_auto: bool,
    margin_cross_start_auto: bool,
    margin_cross_end_auto: bool,
    pb_main: f32,
    pb_cross: f32,
    box_sizing: BoxSizing,
    overflow_main: Overflow,
    overflow_cross: Overflow,
    overflow_x: Overflow,
    overflow_y: Overflow,
    contain: Contain,
    is_replaced: bool,
    is_compressible_replaced: bool,
    aspect_ratio: f32?,
    flex_grow: f32,
    flex_shrink: f32,
    flex_basis_is_definite: bool,
    size_cross_is_auto: bool,
    flex_base_size: f32,
    inner_flex_base_size: f32,
    resolved_min_main: f32,
    hypothetical_main_size: f32,
    target_main_size: f32,
    target_cross_size: f32,
    content_flex_fraction: f32,
    baseline: f32,
    has_intrinsic_baseline: bool,
    offset_main: f32,
    offset_cross: f32,
    min_main: f32?,
    max_main: f32?,
    min_cross: f32?,
    max_cross: f32?,
    explicit_main: f32?,
    explicit_cross: f32?,
    align_self: AlignItems,
    frozen: bool,
    violation: f32,
}

export class FlexLine {
    start_idx: usize,
    end_idx: usize,
    cross_size: f32,
    cross_offset: f32,
    max_baseline: f32,
    max_baseline_to_bottom: f32,
    has_baseline: bool,
    baseline_item_count: usize,
    max_last_baseline: f32,
    max_last_baseline_to_bottom: f32,
    has_last_baseline: bool,
    last_baseline_item_count: usize,
}

export class FlexAlgoConstants {
    is_row: bool,
    is_rtl: bool,
    is_main_rtl: bool,
    is_cross_rtl: bool,
    is_reverse: bool,
    is_wrap: bool,
    is_wrap_reverse: bool,
    is_balance: bool,
    min_line_count: usize,
    known_main_size_is_definite: bool,
    has_definite_main_size: bool,
    has_definite_cross_size: bool,
    cross_axis_available_space_is_definite: bool,
    inset_w: f32,
    inset_h: f32,
    inset_main: f32,
    inset_cross: f32,
    scrollbar_main: f32,
    scrollbar_cross: f32,
    main_gap: f32,
    cross_gap: f32,
    min_main: f32?,
    max_main: f32?,
    min_cross: f32?,
    max_cross: f32?,
    node_outer_main: f32?,
    node_inner_main: f32?,
    node_inner_cross: f32?,
    inner_w: f32?,
    inner_h: f32?,
    avail_inner_w: f32?,
    avail_inner_h: f32?,
}

export class BalanceSumEntry {
    prefix_sum: f64,
    is_zero: bool,
}

export class BalanceLineSizes {
    sums: []BalanceSumEntry,
    gap_between_items: f64,
    limit: f64,
    fn itemCount(): usize;
    fn isZeroItem(index: usize): bool;
    fn lineSize(start: usize, end: usize): f64;
    fn lineCost(start: usize, end: usize): f64;
}

export class BalanceRow {
    sizes: BalanceLineSizes,
    fit_ends: &[]u32,
    prev: &[]f64,
    nonzero_ends: &[]u32,
    max_end: usize,
}

export fn sumAxisGaps(gap: f32, item_count: usize): f32;
export fn balanceToSize(val: f32): f64;
export fn balancePartitionPointLt(arr: &[]u32, lo_in: usize, hi_in: usize, target: usize): usize;
export fn balancePartitionPointLe(arr: &[]u32, len: usize, target: usize): usize;
export fn balanceFillRow(row: BalanceRow, cur: []f64, opts: []u32, start_lo: usize, start_hi: usize, col_lo: usize, col_hi: usize);
export fn balancedLineItemCounts(allocator: std.mem.Allocator, item_sizes: &[]f32, line_limit: f32, gap_between_items: f32, min_line_count: usize, out_counts: []usize): usize;
export fn collectBalancedFlexLines(allocator: std.mem.Allocator, consts: FlexAlgoConstants, avail_main_space: AvailableSpace, items: &[]FlexItem, lines: []FlexLine): usize;
export fn collectGreedyFlexLines(is_wrap: bool, avail_main: f32?, main_gap: f32, items: &[]FlexItem, lines: []FlexLine): usize;
export fn itemKnownDimensionDefiniteness(consts: FlexAlgoConstants, item: FlexItem): Size<bool>;
export fn resolveRelativeInset(style: Style, inner_w: f32?, inner_h: f32?, is_rtl: bool): Point<f32>;
export fn computeEmptyContainerLayout(store: &mut TaffyStore, node_id: NodeId, style: Style, input: LayoutInput, known_w: f32?, known_h: f32?, min_s: Size<f32?>, max_s: Size<f32?>, aspect_ratio: f32?, padding: Rect<f32>, border: Rect<f32>, margin: Rect<f32>, scrollbar: Size<f32>, pb_w: f32, pb_h: f32, inset_w: f32, inset_h: f32, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): LayoutOutput;
export fn determineContainerMainSize(store: &mut TaffyStore, consts: FlexAlgoConstants, avail_main_space: AvailableSpace, avail_cross_space: AvailableSpace, items: &mut []FlexItem, lines: &[]FlexLine, line_count: usize, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): f32;
export fn alignFlexItemAlongCrossAxis(item: &mut FlexItem, line: FlexLine, free_space: f32, consts: FlexAlgoConstants): f32;
export fn resolveCrossAxisAutoMargins(item: &mut FlexItem, line: FlexLine, actual_cross: f32, consts: FlexAlgoConstants): f32;
export fn deriveCrossFromMainRatio(main_val: f32, is_row: bool, aspect_ratio: f32, pb_main: f32, pb_cross: f32, box_sizing: BoxSizing): f32;
export fn deriveMainFromCrossRatio(cross_val: f32, is_row: bool, aspect_ratio: f32, pb_main: f32, pb_cross: f32, box_sizing: BoxSizing): f32;
export fn flexChildFirstBaseline(measured_bl: f32?, height: f32, overflow_y: Overflow): f32;
export fn flexOofMainEdge(jc: JustifyContent, main_is_rtl: bool, main_axis_flex_start_reversed: bool): AxisStaticEdge;
export fn flexOofCrossEdge(align_val: AlignItems, cross_is_rtl: bool, cross_axis_flex_start_reversed: bool): AxisStaticEdge;
export fn layoutFlexAbsoluteChildren(store: &mut TaffyStore, node_id: NodeId, style: Style, final_w: f32, final_h: f32, border: Rect<f32>, padding: Rect<f32>, scrollbar: Size<f32>, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): Size<f32>;
export fn computeFlexboxLayout(store: &mut TaffyStore, node_id: NodeId, input: LayoutInput, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): LayoutOutput;
import { Line } from "./geometry.cp";
export enum GridAreaAxis {
    Row = 0,
    Column = 1
}

export enum GridAreaEnd {
    Start = 0,
    End = 1
}

export class GridAreaDef {
    name: &[]u8,
    row_start: u16,
    row_end: u16,
    column_start: u16,
    column_end: u16,
}

export class AreaLines {
    row_start: u32,
    row_end: u32,
    column_start: u32,
    column_end: u32,
    fn line(axis: GridAreaAxis, end: GridAreaEnd): u32?;
    fn setLine(_: auto, axis: GridAreaAxis, end: GridAreaEnd, val: u32);
    fn getLineRaw(axis: GridAreaAxis, end: GridAreaEnd): u32;
}

export enum NamedGridPlacementKind {
    Auto = 0,
    Line = 1,
    NamedLine = 2,
    Span = 3,
    NamedSpan = 4
}

export class NamedGridPlacement {
    kind: NamedGridPlacementKind,
    line_num: i16,
    span_count: u16,
    name: &[]u8,
    fn auto(): NamedGridPlacement;
    fn line(n: i16): NamedGridPlacement;
    fn namedLine(ident: &[]u8, idx: i16): NamedGridPlacement;
    fn span(n: u16): NamedGridPlacement;
    fn namedSpan(ident: &[]u8, n: u16): NamedGridPlacement;
}

export enum ResolvedGridPlacementKind {
    Auto = 0,
    Line = 1,
    Span = 2
}

export class ResolvedGridPlacement {
    kind: ResolvedGridPlacementKind,
    line_num: i16,
    span_count: u16,
    fn auto(): ResolvedGridPlacement;
    fn line(n: i16): ResolvedGridPlacement;
    fn span(n: u16): ResolvedGridPlacement;
}

export class ResolvedLinePair {
    start: ResolvedGridPlacement,
    end: ResolvedGridPlacement,
}

export class NamedLinePair {
    start: NamedGridPlacement,
    end: NamedGridPlacement,
}

export class SplitAreaEdge {
    area_name: &[]u8,
    end: GridAreaEnd,
}

export fn splitAreaEdgeName(name: &[]u8): SplitAreaEdge?;
export fn ozLine(line_1based: u32): i32;
export fn clampI16(v: i32): i16;
export fn gridLineToOriginZero(grid_line: i16, explicit_track_count: u16): i16;
export fn originZeroToGridLine(oz: i16, explicit_track_count: u16): i16;
export class NamedLineEntry {
    name: &[]u8,
    positions: std.ArrayList(u32),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class NamedAreaEntry {
    name: &[]u8,
    lines: AreaLines,
}

export class LineNamePairRecord {
    line: u32,
    name: &[]u8,
}

export fn sortAndDedupU32(list: &mut std.ArrayList(u32));
export class NamedLineResolver {
    alloc: std.mem.Allocator,
    row_lines: std.ArrayList(NamedLineEntry),
    column_lines: std.ArrayList(NamedLineEntry),
    areas: std.ArrayList(NamedAreaEntry),
    column_line_name_pairs: std.ArrayList(LineNamePairRecord),
    row_line_name_pairs: std.ArrayList(LineNamePairRecord),
    area_column_count: u16,
    area_row_count: u16,
    explicit_column_count: u16,
    explicit_row_count: u16,
    fn init(alloc: std.mem.Allocator): NamedLineResolver;
    fn deinit(_: auto);
    fn setExplicitTrackCounts(_: auto, explicit_cols: u16, explicit_rows: u16);
    fn areaColumnCount(): u16;
    fn areaRowCount(): u16;
    fn findAreaIndex(name: &[]u8): usize?;
    fn findLineEntryIndex(axis: GridAreaAxis, name: &[]u8): usize?;
    fn addArea(_: auto, area: GridAreaDef): !void;
    fn addTemplateAreaRows(_: auto, rows: &[]&[]u8): !void;
    fn addNamedLine(_: auto, axis: GridAreaAxis, line_name: &[]u8, line_1based: u32): !void;
    fn addRepeatedLineNames(_: auto, axis: GridAreaAxis, start_line_1based: u32, repeat_count: u16, track_count: u16, line_name_sets: &[]&[]&[]u8): !u32;
    fn finalize(_: auto);
    fn areaLine(axis: GridAreaAxis, area_name: &[]u8, end: GridAreaEnd): u32?;
    fn explicitTrackCount(axis: GridAreaAxis): u16;
    fn findLinesNamed(axis: GridAreaAxis, name: &[]u8, fallback_buf: &mut [1]u32): &[]u32;
    fn nthLineForwards(axis: GridAreaAxis, lines: &[]u32, first_line_oz: i16, n: i32): i16;
    fn nthLineBackwards(axis: GridAreaAxis, lines: &[]u32, last_line_oz: i16, n: i32): i16;
    fn findNamedLine(axis: GridAreaAxis, name: &[]u8, idx: i16, end: GridAreaEnd): i16;
    fn resolveLineNames(axis: GridAreaAxis, pair: NamedLinePair): ResolvedLinePair;
    fn resolveRowNames(pair: NamedLinePair): ResolvedLinePair;
    fn resolveColumnNames(pair: NamedLinePair): ResolvedLinePair;
}

import { Point, Size, Rect, Line, AvailableSpace, Layout, f32Max, f32Min, f32Clamp, rectHorizontalSum, rectVerticalSum } from "./geometry.cp";
import { Display, Direction, Overflow, Position, JustifyContent, AlignItems, AlignContent, TrackSizingKind, TrackSizingFunction, GridPlacement, GridTemplateArea, NamedGridLine, GridAutoFlow, LengthPercentageAuto, Style, resolveAlignSelf, resolveRectLp, resolveRectLpa } from "./style.cp";
import { NodeId, RunMode, SizingMode, LayoutInput, LayoutOutput, TaffyStore, ComputeChildFn, resolveScrollbarGutter, applyAspectRatioToSize, resolveNodeExplicitSize, resolveNodeMinSize, resolveNodeMaxSize, markHiddenSubtree } from "./store.cp";
import { AxisStaticPosition, OofCandidate, computeAbsoluteChild } from "./oof.cp";
export enum AutoRepeatStrategy {
    MaxRepetitionsThatDoNotOverflow,
    MinRepetitionsThatDoOverflow,
    Exact
}

export class AutoRepeatResolution {
    size: f32?,
    strategy: AutoRepeatStrategy,
}

export class GridItem {
    node: NodeId,
    col_start: usize,
    col_end: usize,
    row_start: usize,
    row_end: usize,
    has_col: bool,
    has_row: bool,
    col_span: usize,
    row_span: usize,
    position: Position,
    inset: Rect<LengthPercentageAuto>,
    margin: Rect<f32>,
    margin_left_auto: bool,
    margin_right_auto: bool,
    margin_top_auto: bool,
    margin_bottom_auto: bool,
    overflow_x: Overflow,
    overflow_y: Overflow,
    pb_w: f32,
    pb_h: f32,
    exp_w: f32?,
    exp_h: f32?,
    min_w: f32?,
    max_w: f32?,
    min_h: f32?,
    max_h: f32?,
    justify_self: AlignItems,
    align_self: AlignItems,
    baseline: f32,
    measured_h: f32,
    has_baseline_measured: bool,
    crosses_flex_col: bool,
    crosses_intrinsic_col: bool,
    crosses_flex_row: bool,
    crosses_intrinsic_row: bool,
}

export class GridTrack {
    func: TrackSizingFunction,
    base_size: f32,
    growth_limit: f32,
    planned_base_increase: f32,
    planned_limit_increase: f32,
    item_incurred_increase: f32,
    fit_content_limit: f32?,
    offset: f32,
    is_auto_fit: bool,
    is_collapsed: bool,
    frozen: bool,
    fn fitContentLimitedGrowthLimit(): f32;
}

export class ExpandedTracks {
    tracks: []GridTrack,
    len: usize,
}

export fn resolveDefiniteTrackSize(kind: TrackSizingKind, val: f32, container_inner: f32?): f32?;
export fn autoRepeatTrackMinContribution(tf: TrackSizingFunction, container_inner: f32?): f32;
export fn initGridTrack(tf: TrackSizingFunction, container_inner: f32?, is_auto_fit: bool): GridTrack;
export fn trackHasFixedComponent(tf: TrackSizingFunction): bool;
export fn autoRepeatTrackDefiniteValue(tf: TrackSizingFunction, container_inner: f32?): f32;
export fn resolveAutoRepeatConstraint(inner_size: f32?, min_size: f32?, max_size: f32?, avail_size: f32?, inset: f32): AutoRepeatResolution;
export fn computeAutoRepeatCount(template: &[]TrackSizingFunction, auto_idx: usize, avail_inner: f32?, gap: f32, strategy: AutoRepeatStrategy): usize;
export fn expandTemplateTracks(allocator: std.mem.Allocator, template: &[]TrackSizingFunction, container_inner: f32?, avail_for_repeat: f32?, gap: f32, strategy: AutoRepeatStrategy): ExpandedTracks;
export fn strEq(a: string, b: string): bool;
export fn strMatchesWithSuffix(full: string, base: string, suffix: string): bool;
export fn isDotCell(tok: string): bool;
export fn isSpaceByte(b: u8): bool;
export class ParsedTemplateAreas {
    areas: []GridTemplateArea,
    len: usize,
    row_count: usize,
    col_count: usize,
}

export fn parseAreaRowInto(row_str: string, row_idx: usize, areas_buf: &mut []GridTemplateArea, areas_len: &mut usize, max_cols: &mut usize);
export fn parseGridTemplateAreas(allocator: std.mem.Allocator, area_rows: &[]string): []GridTemplateArea;
export fn parseGridTemplateAreasDetailed(allocator: std.mem.Allocator, area_rows: &[]string): ParsedTemplateAreas;
export fn findNamedArea(areas: &[]GridTemplateArea, area_name: string): GridTemplateArea?;
export fn collectMatchingLineIndex(name: string, nth: i16, named_lines: &[]NamedGridLine, areas: &[]GridTemplateArea, is_col: bool, is_end: bool): usize?;
export fn resolveExplicitLineWithNames(p: GridPlacement, explicit_count: usize, named_lines: &[]NamedGridLine, areas: &[]GridTemplateArea, is_col: bool, is_end: bool): usize?;
export fn resolveNamedSpanForward(start_line: usize, p: GridPlacement, named_lines: &[]NamedGridLine, areas: &[]GridTemplateArea, is_col: bool): usize;
export fn resolvePlacementSpan(line: Line<GridPlacement>): usize;
export class TrackCounts {
    negative_implicit: u16,
    explicit: u16,
    positive_implicit: u16,
    fn fromRaw(neg: u16, exp: u16, pos: u16): TrackCounts;
    fn totalTracks(): usize;
    fn ozLineToTrackIndex(oz_line: i16): usize?;
}

export enum OzPlacementKind {
    Auto,
    Line,
    Span
}

export class OriginZeroPlacement {
    kind: OzPlacementKind,
    value: i16,
    fn auto(): OriginZeroPlacement;
    fn line(idx: i16): OriginZeroPlacement;
    fn span(count: u16): OriginZeroPlacement;
    fn isDefinite(): bool;
}

export class ItemOzPlacement {
    horizontal: Line<OriginZeroPlacement>,
    vertical: Line<OriginZeroPlacement>,
}

export class ChildLineEstimate {
    min_line: i16,
    max_line: i16,
    span: u16,
}

export class GridSizeEstimate {
    columns: TrackCounts,
    rows: TrackCounts,
}

export fn advanceGridCursor(position: i16): i16;
export fn resolveIndefiniteGridSpan(position: i16, span: u16): Line<i16>;
export fn clampOzLine(v: i32): i16;
export fn impliedNegativeImplicitTracks(min_line: i16): u16;
export fn impliedPositiveImplicitTracks(max_line: i16, explicit_count: u16): u16;
export fn placementToOriginZero(p: GridPlacement, explicit_count: usize, names: &[]NamedGridLine, areas: &[]GridTemplateArea, is_col: bool, is_end: bool): OriginZeroPlacement;
export fn childMinLineMaxLineSpan(oz_line: Line<OriginZeroPlacement>): ChildLineEstimate;
export fn computeGridSizeEstimate(explicit_col_count: u16, explicit_row_count: u16, placements: &[]ItemOzPlacement): GridSizeEstimate;
export fn isRegionFree(occ: &[]bool, cols: usize, rows: usize, c0: usize, r0: usize, cspan: usize, rspan: usize): bool;
export fn markRegion(occ: &mut []bool, cols: usize, c0: usize, r0: usize, cspan: usize, rspan: usize);
export fn trackMinKind(func: TrackSizingFunction): TrackSizingKind;
export fn trackMaxKind(func: TrackSizingFunction): TrackSizingKind;
export fn isIntrinsicMinTrack(func: TrackSizingFunction, container_inner: f32?): bool;
export fn isContentBasedMinTrack(func: TrackSizingFunction): bool;
export fn isMaxContentMinTrack(func: TrackSizingFunction): bool;
export fn isIntrinsicMaxTrack(func: TrackSizingFunction, container_inner: f32?): bool;
export fn isMaxContentMaxTrack(func: TrackSizingFunction, container_inner: f32?): bool;
export fn isFitContentLikeTrack(track: GridTrack): bool;
export fn isIntrinsicTrack(func: TrackSizingFunction): bool;
export fn gridChildFirstBaseline(measured_bl: f32?, height: f32, overflow_y: Overflow): f32;
export fn spanAreaBounds(tracks: &[]GridTrack, start_t: usize, end_t: usize): Line<f32>;
export fn flushPlannedBaseIncreases(tracks: &mut []GridTrack);
export fn flushPlannedLimitIncreases(tracks: &mut []GridTrack);
export fn countSpanGaps(tracks: &[]GridTrack, start_t: usize, end_t: usize, gap: f32): f32;
export enum TrackDistFilter {
    IntrinsicMin,
    ContentBasedMin,
    MaxContentMin,
    MaxContentOrAutoMin,
    IntrinsicMax,
    MaxContentMax,
    FlexibleOnly
}

export fn trackMatchesFilter(track: GridTrack, filter: TrackDistFilter, container_inner: f32?): bool;
export fn distributePlannedToBaseSize(tracks: &mut []GridTrack, start_t: usize, end_t: usize, contribution: f32, gap: f32, filter: TrackDistFilter, container_inner: f32?, respect_fit_content: bool);
export fn distributePlannedToGrowthLimit(tracks: &mut []GridTrack, start_t: usize, end_t: usize, contribution: f32, gap: f32, filter: TrackDistFilter, container_inner: f32?);
export class ItemBatchSlice {
    start: usize,
    end: usize,
    is_flex: bool,
    span: u16,
}

export class ItemBatcher {
    is_col_axis: bool,
    index_offset: usize,
    current_span: u16,
    current_is_flex: bool,
    fn init(is_col_axis: bool): ItemBatcher;
    fn next(_: auto, sorted_indices: &[]usize, items: &[]GridItem): ItemBatchSlice?;
}

export fn determineIfItemCrossesFlexibleOrIntrinsicTracks(items: &mut []GridItem, item_count: usize, col_tracks: &[]GridTrack, row_tracks: &[]GridTrack);
export fn sortItemIndicesForBatching(indices: &mut []usize, count: usize, items: &[]GridItem, is_col_axis: bool);
export fn distributeSpaceUpToLimits(space_in: f32, tracks: &mut []GridTrack): f32;
export fn maximizeTracks(tracks: &mut []GridTrack, axis_avail: AvailableSpace, gap: f32);
export fn stretchAutoTracks(tracks: &mut []GridTrack, axis_min_size: f32?, axis_inner_size: f32?, gap: f32, content_alignment: AlignContent);
export fn resolveFrTracks(tracks: &mut []GridTrack, container_inner: f32?, gap: f32);
export fn mirrorColumnTracksRtl(tracks: &mut []GridTrack, container_inner_w: f32?, total_used: f32);
export fn computeTrackOffsetsWithAlignment(tracks: &mut []GridTrack, gap: f32, container_inner: f32?, align_mode: AlignContent, is_rtl: bool): f32;
export fn ltrLineAsStartEdge(tracks: &[]GridTrack, index: usize, origin: f32): f32;
export fn ltrLineAsEndEdge(tracks: &[]GridTrack, index: usize, origin: f32): f32;
export fn rtlLineAsStartEdge(tracks: &[]GridTrack, index: usize, origin_x: f32): f32;
export fn rtlLineAsEndEdge(tracks: &[]GridTrack, index: usize, origin_x: f32): f32;
export fn relativeOffset(position: Position, inset: Line<f32?>, direction: Direction): f32;
export class AlignedItemPosition {
    x: f32,
    y: f32,
    y_without_relative_offset: f32,
}

export fn alignAndPositionItem(item: GridItem, area_x: f32, area_y: f32, area_w: f32, area_h: f32, child_w: f32, child_h: f32, actual_bl: f32, row_has_bl: bool, row_max_asc: f32, direction: Direction): AlignedItemPosition;
export fn resolveAbsoluteGridTrackLine(placement: GridPlacement, explicit_count: usize, names: &[]NamedGridLine, areas: &[]GridTemplateArea, is_col: bool, is_end: bool, tracks: &[]GridTrack, origin: f32, is_rtl: bool): f32?;
export fn layoutGridAbsoluteChildren(store: &mut TaffyStore, node_id: NodeId, style: Style, final_w: f32, final_h: f32, border: Rect<f32>, padding: Rect<f32>, scrollbar: Size<f32>, col_tracks: &[]GridTrack, row_tracks: &[]GridTrack, explicit_cols: usize, explicit_rows: usize, areas_slice: &[]GridTemplateArea, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): Size<f32>;
export fn justifyToAlignContent(jc: JustifyContent?): AlignContent;
export fn computeGridLayout(store: &mut TaffyStore, node_id: NodeId, input: LayoutInput, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): LayoutOutput;
export class TrackRange {
    start: usize,
    end: usize,
    fn contains(idx: usize): bool;
}

export class GridAreaBox {
    location: Point<f32>,
    size: Size<f32>,
}

export class DetailedGridItemsInfo {
    row_start: u16,
    row_end: u16,
    column_start: u16,
    column_end: u16,
    fn fromGridItem(item: GridItem): DetailedGridItemsInfo;
}

export fn appendPxSize(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, px_val: f32);
export fn appendBracketedLineNames(out: &mut std.ArrayList(u8), allocator: std.mem.Allocator, line_names: &[]NamedGridLine, negative_implicit: u16, line_index: usize, needs_leading_space: bool): bool;
export class DetailedGridTracksInfo {
    negative_implicit_tracks: u16,
    explicit_tracks: u16,
    positive_implicit_tracks: u16,
    positions: []Line<f32>,
    collapsed_tracks: []TrackRange,
    empty_axis_line: f32?,
    line_names: &[]NamedGridLine,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn fromGridTracks(allocator: std.mem.Allocator, counts: TrackCounts, tracks: &[]GridTrack, origin: f32, line_names: &[]NamedGridLine): DetailedGridTracksInfo;
    fn absoluteTrackEdge(index: usize, is_start: bool, is_reversed: bool): f32;
    fn resolveAbsoluteGridAxis(placement: Line<GridPlacement>, areas: &[]GridTemplateArea, is_col: bool, padding_start: f32, padding_end: f32, is_reversed: bool): Line<f32>;
    fn formatTrackList(allocator: std.mem.Allocator, zoom: f32): []u8;
}

export class DetailedGridInfo {
    rows: DetailedGridTracksInfo,
    columns: DetailedGridTracksInfo,
    items: []DetailedGridItemsInfo,
    areas: []GridTemplateArea,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn gridTemplateRows(allocator: std.mem.Allocator, zoom: f32): []u8;
    fn gridTemplateColumns(allocator: std.mem.Allocator, zoom: f32): []u8;
    fn resolveAbsoluteGridArea(grid_row: Line<GridPlacement>, grid_column: Line<GridPlacement>, direction: Direction, padding_box: Rect<f32>): Rect<f32>;
    fn itemGridArea(item_index: usize): GridAreaBox?;
}

export fn computeDetailedGridInfo(store: &mut TaffyStore, node_id: NodeId, input: LayoutInput, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): DetailedGridInfo;
import { Point, Size, Rect, AvailableSpace, Layout, rectZero, f32Max, f32Min, f32Clamp, rectHorizontalSum, rectVerticalSum } from "./geometry.cp";
import { Display, Direction, TableLayout, BorderCollapse, Position, Style, resolveRectLp, resolveRectLpa } from "./style.cp";
import { NodeId, RunMode, SizingMode, LayoutInput, LayoutOutput, TaffyStore, ComputeChildFn, resolveScrollbarGutter, applyAspectRatioToSize, resolveDimBorderBox, resolveNodeExplicitSize, resolveNodeMinSize, resolveNodeMaxSize, markHiddenSubtree, layoutAbsoluteChildren } from "./store.cp";
export class TableOrderedItem {
    node_id: NodeId,
    group_id: NodeId?,
}

export class TableRowEntry {
    node_id: NodeId?,
    group_id: NodeId?,
}

export class TableCellEntry {
    node_id: NodeId,
    row: usize,
    col: usize,
    rowspan: usize,
    colspan: usize,
    min_w: f32,
    max_w: f32,
    explicit_w: f32?,
    measured_h: f32,
}

export class TableGroupBounds {
    group_id: NodeId,
    min_y: f32,
    max_y: f32,
    has_rows: bool,
}

export fn tblIsRowGroup(d: Display): bool;
export fn tblOptNodeEq(a: NodeId?, b: NodeId?): bool;
export fn tblUsizeToF32(v: usize): f32;
export fn tblClampSpan(raw: u16): usize;
export fn tblFindGroupIndex(groups: &[]TableGroupBounds, group_len: usize, gid: NodeId): usize?;
export fn computeTableLayout(store: &mut TaffyStore, node_id: NodeId, input: LayoutInput, compute_child: (&mut TaffyStore, NodeId, LayoutInput) => LayoutOutput): LayoutOutput;
import { Point, Size, Rect, AvailableSpace, Layout, f32Max, f32Clamp, rectHorizontalSum, rectVerticalSum } from "./geometry.cp";
import { Display, BoxSizing, Position, Style, resolveRectLp, resolveRectLpa } from "./style.cp";
import { NodeId, TaffyError, RunMode, SizingMode, LayoutInput, LayoutOutput, MeasureContext, MeasureFn, TaffyStore, computeLeafLayout, markHiddenSubtree, resolveScrollbarGutter, resolveNodeExplicitSize, resolveNodeMinSize, resolveNodeMaxSize } from "./store.cp";
import { computeBlockLayout, BlockContext } from "./block.cp";
import { computeFlexboxLayout } from "./flexbox.cp";
import { computeGridLayout, DetailedGridInfo } from "./grid.cp";
import { computeTableLayout } from "./table.cp";
import { DetailedLayoutInfo, roundLayoutTree } from "./traits.cp";
export fn dispatchComputeNode(store: &mut TaffyStore, node_id: NodeId, input: LayoutInput): LayoutOutput;
export class TaffyTree {
    store: TaffyStore,
    use_rounding: bool,
    fn init(): TaffyTree;
    fn initWithAllocator(allocator: std.mem.Allocator): TaffyTree;
    fn deinit(_: auto);
    fn enableRounding(_: auto);
    fn disableRounding(_: auto);
    fn clear(_: auto);
    fn remove(_: auto, node: NodeId): NodeId ! TaffyError;
    fn nodeCount(): usize;
    fn newLeaf(_: auto, node_style: Style): NodeId ! TaffyError;
    fn newLeafWithContext(_: auto, node_style: Style, ctx: MeasureContext?): NodeId ! TaffyError;
    fn newWithChildren(_: auto, node_style: Style, child_ids: &[]NodeId): NodeId ! TaffyError;
    fn setStyle(_: auto, node: NodeId, node_style: Style): void ! TaffyError;
    fn style(node: NodeId): Style ! TaffyError;
    fn setNodeContext(_: auto, node: NodeId, ctx: MeasureContext?): void ! TaffyError;
    fn nodeContext(node: NodeId): MeasureContext?;
    fn setChildren(_: auto, parent_id: NodeId, child_ids: &[]NodeId): void ! TaffyError;
    fn addChild(_: auto, parent_id: NodeId, child: NodeId): void ! TaffyError;
    fn insertChildAtIndex(_: auto, parent_id: NodeId, child_index: usize, child: NodeId): void ! TaffyError;
    fn removeChild(_: auto, parent_id: NodeId, child: NodeId): NodeId ! TaffyError;
    fn removeChildAtIndex(_: auto, parent_id: NodeId, child_index: usize): NodeId ! TaffyError;
    fn replaceChildAtIndex(_: auto, parent_id: NodeId, child_index: usize, new_child: NodeId): NodeId ! TaffyError;
    fn parent(child: NodeId): NodeId?;
    fn hoistedChildren(node: NodeId): &[]NodeId;
    fn children(parent_id: NodeId): &[]NodeId;
    fn childCount(parent_id: NodeId): usize;
    fn markDirty(_: auto, node: NodeId): void ! TaffyError;
    fn isDirty(node: NodeId): bool;
    fn cacheHits(): u64;
    fn cacheMisses(): u64;
    fn resetCacheStats(_: auto);
    fn computeLayout(_: auto, root: NodeId, available_space: Size<AvailableSpace>): void ! TaffyError;
    fn computeLayoutWithMeasure(_: auto, root: NodeId, available_space: Size<AvailableSpace>, measure_fn: MeasureFn, ctx: MeasureContext?): void ! TaffyError;
    fn layout(node: NodeId): Layout ! TaffyError;
    fn unroundedLayout(node: NodeId): Layout ! TaffyError;
    fn childIds(parent_node_id: NodeId): &[]NodeId;
    fn getChildId(parent_node_id: NodeId, child_index: usize): NodeId;
    fn getCoreContainerStyle(node_id: NodeId): Style;
    fn resolveCalcValue(val: usize, basis: f32): f32;
    fn setUnroundedLayout(_: auto, node_id: NodeId, lay: Layout);
    fn computeChildLayout(_: auto, node_id: NodeId, inputs: LayoutInput): LayoutOutput;
    fn getOofItemStyle(node_id: NodeId): Style;
    fn clearHoistedChildren(_: auto, node_id: NodeId);
    fn addHoistedChildren(_: auto, node_id: NodeId, hoisted: &[]NodeId);
    fn getDetailedLayoutInfo(node_id: NodeId): DetailedLayoutInfo;
    fn cacheGet(node_id: NodeId, input: LayoutInput): LayoutOutput?;
    fn cacheStore(_: auto, node_id: NodeId, input: LayoutInput, layout_output: LayoutOutput);
    fn cacheClear(_: auto, node_id: NodeId);
    fn getUnroundedLayout(node_id: NodeId): Layout;
    fn setFinalLayout(_: auto, node_id: NodeId, lay: Layout);
    fn isOutOfFlow(node_id: NodeId): bool;
    fn hoistedChildCount(node_id: NodeId): usize;
    fn getHoistedChildId(node_id: NodeId, index: usize): NodeId;
    fn getDebugLabel(node_id: NodeId): &[]u8;
    fn getFinalLayout(node_id: NodeId): Layout;
    fn getFlexboxContainerStyle(node_id: NodeId): Style;
    fn getFlexboxChildStyle(child_node_id: NodeId): Style;
    fn getGridContainerStyle(node_id: NodeId): Style;
    fn getGridChildStyle(child_node_id: NodeId): Style;
    fn setDetailedGridInfo(_: auto, node_id: NodeId, detailed_grid_info: DetailedGridInfo);
    fn getBlockContainerStyle(node_id: NodeId): Style;
    fn getBlockChildStyle(child_node_id: NodeId): Style;
    fn computeBlockChildLayout(_: auto, node_id: NodeId, inputs: LayoutInput, block_ctx: (&mut BlockContext)?): LayoutOutput;
}

export fn computeCachedLayout(comptime Tree: type, tree: &mut Tree, node: NodeId, inputs: LayoutInput, compute_uncached: (&mut Tree, NodeId, LayoutInput) => LayoutOutput): LayoutOutput;
export fn computeHiddenLayout(comptime Tree: type, tree: &mut Tree, node: NodeId): LayoutOutput;
export fn computeRootLayout(comptime Tree: type, tree: &mut Tree, root: NodeId, available_space: Size<AvailableSpace>);
import { Point, Size, Line, AvailableSpace, Layout } from "./geometry.cp";
import { Style, Display } from "./style.cp";
import { NodeId, RunMode, SizingMode, LayoutInput, LayoutOutput, TaffyStore } from "./store.cp";
import { BlockContext } from "./block.cp";
import { DetailedGridInfo } from "./grid.cp";
export enum AbsoluteAxis {
    Horizontal = 0,
    Vertical = 1
}

export enum RequestedAxis {
    Horizontal = 0,
    Vertical = 1,
    Both = 2
}

export enum DetailedLayoutInfoKind {
    None = 0,
    Grid = 1
}

export class DetailedLayoutInfo {
    kind: DetailedLayoutInfoKind,
    grid_info: DetailedGridInfo?,
    fn none(): DetailedLayoutInfo;
    fn grid(info: DetailedGridInfo): DetailedLayoutInfo;
    fn isGrid(): bool;
}

export trait TraversePartialTree {
    fn childIds(parent_node_id: NodeId): &[]NodeId;
    fn childCount(parent_node_id: NodeId): usize;
    fn getChildId(parent_node_id: NodeId, child_index: usize): NodeId;
}

export trait TraverseTree {
    fn childIds(parent_node_id: NodeId): &[]NodeId;
    fn childCount(parent_node_id: NodeId): usize;
    fn getChildId(parent_node_id: NodeId, child_index: usize): NodeId;
}

export trait LayoutPartialTree {
    fn getCoreContainerStyle(node_id: NodeId): Style;
    fn resolveCalcValue(val: usize, basis: f32): f32;
    fn setUnroundedLayout(_: auto, node_id: NodeId, layout: Layout);
    fn computeChildLayout(_: auto, node_id: NodeId, inputs: LayoutInput): LayoutOutput;
}

export trait LayoutContainingBlock {
    fn getOofItemStyle(node_id: NodeId): Style;
    fn clearHoistedChildren(_: auto, node_id: NodeId);
    fn addHoistedChildren(_: auto, node_id: NodeId, hoisted: &[]NodeId);
    fn getDetailedLayoutInfo(node_id: NodeId): DetailedLayoutInfo;
}

export trait CacheTree {
    fn cacheGet(node_id: NodeId, input: LayoutInput): LayoutOutput?;
    fn cacheStore(_: auto, node_id: NodeId, input: LayoutInput, layout_output: LayoutOutput);
    fn cacheClear(_: auto, node_id: NodeId);
}

export trait RoundTree {
    fn getUnroundedLayout(node_id: NodeId): Layout;
    fn setFinalLayout(_: auto, node_id: NodeId, layout: Layout);
    fn isOutOfFlow(node_id: NodeId): bool;
    fn hoistedChildCount(node_id: NodeId): usize;
    fn getHoistedChildId(node_id: NodeId, index: usize): NodeId;
}

export trait PrintTree {
    fn getDebugLabel(node_id: NodeId): &[]u8;
    fn getFinalLayout(node_id: NodeId): Layout;
}

export trait LayoutFlexboxContainer {
    fn getFlexboxContainerStyle(node_id: NodeId): Style;
    fn getFlexboxChildStyle(child_node_id: NodeId): Style;
}

export trait LayoutGridContainer {
    fn getGridContainerStyle(node_id: NodeId): Style;
    fn getGridChildStyle(child_node_id: NodeId): Style;
    fn setDetailedGridInfo(_: auto, node_id: NodeId, detailed_grid_info: DetailedGridInfo);
}

export trait LayoutBlockContainer {
    fn getBlockContainerStyle(node_id: NodeId): Style;
    fn getBlockChildStyle(child_node_id: NodeId): Style;
    fn computeBlockChildLayout(_: auto, node_id: NodeId, inputs: LayoutInput, block_ctx: (&mut BlockContext)?): LayoutOutput;
}

export fn measureChildSize(comptime Tree: type, tree: &mut Tree, node_id: NodeId, known_width: f32?, known_height: f32?, parent_width: f32?, parent_height: f32?, avail_width: AvailableSpace, avail_height: AvailableSpace, sizing_mode: SizingMode, axis: AbsoluteAxis): f32;
export fn measureChildSizeBoth(comptime Tree: type, tree: &mut Tree, node_id: NodeId, known_width: f32?, known_height: f32?, parent_width: f32?, parent_height: f32?, avail_width: AvailableSpace, avail_height: AvailableSpace, sizing_mode: SizingMode): Size<f32>;
export fn performChildLayout(comptime Tree: type, tree: &mut Tree, node_id: NodeId, known_width: f32?, known_height: f32?, parent_width: f32?, parent_height: f32?, avail_width: AvailableSpace, avail_height: AvailableSpace, sizing_mode: SizingMode): LayoutOutput;
export fn roundCoord(v: f32): f32;
export fn roundLayoutRecursive(comptime Tree: type, tree: &mut Tree, node_id: NodeId, cumulative_x: f32, cumulative_y: f32);
export fn roundLayoutTree(comptime Tree: type, tree: &mut Tree, root_node_id: NodeId);
export fn formatNodeLine(comptime Tree: type, tree: &Tree, alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), node_id: NodeId, depth: usize): !void;
export fn formatLayoutTree(comptime Tree: type, tree: &Tree, alloc: std.mem.Allocator, root_node_id: NodeId): ![]u8;
import {  } from "./ops.cp";
