// Type definitions for CP

export enum Align {
    Auto = 0,
    FlexStart = 1,
    Center = 2,
    FlexEnd = 3,
    Stretch = 4,
    Baseline = 5,
    SpaceBetween = 6,
    SpaceAround = 7,
    SpaceEvenly = 8
}

export enum BoxSizing {
    BorderBox = 0,
    ContentBox = 1
}

export enum Dimension {
    Width = 0,
    Height = 1
}

export enum Direction {
    Inherit = 0,
    LTR = 1,
    RTL = 2
}

export enum Display {
    Flex = 0,
    None = 1,
    Contents = 2
}

export enum Edge {
    Left = 0,
    Top = 1,
    Right = 2,
    Bottom = 3,
    Start = 4,
    End = 5,
    Horizontal = 6,
    Vertical = 7,
    All = 8
}

export enum Errata {
    None = 0,
    StretchFlexBasis = 1,
    AbsolutePositionWithoutInsetsExcludesPadding = 2,
    AbsolutePercentAgainstInnerSize = 4,
    All = 2147483647,
    Classic = 2147483646
}

export enum ExperimentalFeature {
    WebFlexBasis = 0
}

export enum FlexDirection {
    Column = 0,
    ColumnReverse = 1,
    Row = 2,
    RowReverse = 3
}

export enum Gutter {
    Column = 0,
    Row = 1,
    All = 2
}

export enum Justify {
    FlexStart = 0,
    Center = 1,
    FlexEnd = 2,
    SpaceBetween = 3,
    SpaceAround = 4,
    SpaceEvenly = 5
}

export enum LogLevel {
    Error = 0,
    Warn = 1,
    Info = 2,
    Debug = 3,
    Verbose = 4,
    Fatal = 5
}

export enum MeasureMode {
    Undefined = 0,
    Exactly = 1,
    AtMost = 2
}

export enum NodeType {
    Default = 0,
    Text = 1
}

export enum Overflow {
    Visible = 0,
    Hidden = 1,
    Scroll = 2
}

export enum PositionType {
    Static = 0,
    Relative = 1,
    Absolute = 2
}

export enum Unit {
    Undefined = 0,
    Point = 1,
    Percent = 2,
    Auto = 3
}

export enum Wrap {
    NoWrap = 0,
    Wrap = 1,
    WrapReverse = 2
}

export class Value {
    unit: Unit,
    value: f32,
    fn undef(): Value;
    fn point(v: f32): Value;
    fn percent(v: f32): Value;
    fn autoVal(): Value;
    fn parse(spec: &[]u8): !Value;
    fn resolve(owner_size: f32): f32?;
}

export class Size {
    width: f32,
    height: f32,
}

export class Layout {
    left: f32,
    right: f32,
    top: f32,
    bottom: f32,
    width: f32,
    height: f32,
}

export class Config {
    point_scale_factor: f32,
    errata: u32,
    use_web_defaults: bool,
    web_flex_basis: bool,
    fn create(allocator: std.mem.Allocator): !&mut Config;
    fn destroy(allocator: std.mem.Allocator, cfg: &mut Config);
    fn free(_: auto, allocator: std.mem.Allocator);
    fn isExperimentalFeatureEnabled(feature: ExperimentalFeature): bool;
    fn setExperimentalFeatureEnabled(_: auto, feature: ExperimentalFeature, enabled: bool);
    fn setPointScaleFactor(_: auto, factor: f32);
    fn getPointScaleFactor(): f32;
    fn getErrata(): u32;
    fn setErrata(_: auto, errata: u32);
    fn useWebDefaults(): bool;
    fn setUseWebDefaults(_: auto, enabled: bool);
}

export class Style {
    direction: Direction,
    flex_direction: FlexDirection,
    justify_content: Justify,
    align_content: Align,
    align_items: Align,
    align_self: Align,
    position_type: PositionType,
    flex_wrap: Wrap,
    overflow: Overflow,
    display: Display,
    box_sizing: BoxSizing,
    flex_grow: f32,
    flex_shrink: f32,
    flex_basis: Value,
    width: Value,
    height: Value,
    min_width: Value,
    min_height: Value,
    max_width: Value,
    max_height: Value,
    aspect_ratio: f32,
    margin: [9]Value,
    padding: [9]Value,
    border: [9]f32,
    position: [9]Value,
    gap: [3]Value,
}

export class ComputedLayout {
    left: f32,
    top: f32,
    right: f32,
    bottom: f32,
    width: f32,
    height: f32,
    margin: [4]f32,
    padding: [4]f32,
    border: [4]f32,
    direction: Direction,
}

export class Node {
    allocator: std.mem.Allocator,
    style: Style,
    layout: ComputedLayout,
    parent: (&mut Node)?,
    children: std.ArrayListUnmanaged(*Node),
    config: (&mut Config)?,
    node_type: NodeType,
    dirty: bool,
    has_new_layout: bool,
    is_reference_baseline: bool,
    always_forms_containing_block: bool,
    measure_func: MeasureFn?,
    dirtied_func: DirtiedFn?,
    fn createDefault(allocator: std.mem.Allocator): !&mut Node;
    fn createWithConfig(allocator: std.mem.Allocator, config: &mut Config): !&mut Node;
    fn create(allocator: std.mem.Allocator, config: (&mut Config)?): !&mut Node;
    fn destroy(node: &mut Node);
    fn free(_: auto);
    fn freeRecursive(_: auto);
    fn reset(_: auto);
    fn copyStyle(_: auto, other: &Node);
    fn insertChild(_: auto, child: &mut Node, index: usize): !void;
    fn removeChild(_: auto, child: &mut Node);
    fn getChild(index: usize): &mut Node;
    fn getChildCount(): usize;
    fn getParent(): (&mut Node)?;
    fn markDirty(_: auto);
    fn isDirty(): bool;
    fn hasNewLayout(): bool;
    fn markLayoutSeen(_: auto);
    fn isReferenceBaseline(): bool;
    fn setIsReferenceBaseline(_: auto, v: bool);
    fn setAlwaysFormsContainingBlock(_: auto, v: bool);
    fn setMeasureFunc(_: auto, f: MeasureFn?);
    fn unsetMeasureFunc(_: auto);
    fn setDirtiedFunc(_: auto, f: DirtiedFn?);
    fn unsetDirtiedFunc(_: auto);
    fn setDirection(_: auto, v: Direction);
    fn getDirection(): Direction;
    fn setFlexDirection(_: auto, v: FlexDirection);
    fn getFlexDirection(): FlexDirection;
    fn setJustifyContent(_: auto, v: Justify);
    fn getJustifyContent(): Justify;
    fn setAlignContent(_: auto, v: Align);
    fn getAlignContent(): Align;
    fn setAlignItems(_: auto, v: Align);
    fn getAlignItems(): Align;
    fn setAlignSelf(_: auto, v: Align);
    fn getAlignSelf(): Align;
    fn setPositionType(_: auto, v: PositionType);
    fn getPositionType(): PositionType;
    fn setFlexWrap(_: auto, v: Wrap);
    fn getFlexWrap(): Wrap;
    fn setOverflow(_: auto, v: Overflow);
    fn getOverflow(): Overflow;
    fn setDisplay(_: auto, v: Display);
    fn getDisplay(): Display;
    fn setBoxSizing(_: auto, v: BoxSizing);
    fn getBoxSizing(): BoxSizing;
    fn setFlex(_: auto, flex: f32);
    fn setFlexGrow(_: auto, v: f32);
    fn getFlexGrow(): f32;
    fn setFlexShrink(_: auto, v: f32);
    fn getFlexShrink(): f32;
    fn setFlexBasis(_: auto, v: f32);
    fn setFlexBasisPercent(_: auto, v: f32);
    fn setFlexBasisAuto(_: auto);
    fn getFlexBasis(): Value;
    fn setWidth(_: auto, v: f32);
    fn setWidthPercent(_: auto, v: f32);
    fn setWidthAuto(_: auto);
    fn setWidthStr(_: auto, s: &[]u8): !void;
    fn getWidth(): Value;
    fn setHeight(_: auto, v: f32);
    fn setHeightPercent(_: auto, v: f32);
    fn setHeightAuto(_: auto);
    fn setHeightStr(_: auto, s: &[]u8): !void;
    fn getHeight(): Value;
    fn setMinWidth(_: auto, v: f32);
    fn setMinWidthPercent(_: auto, v: f32);
    fn getMinWidth(): Value;
    fn setMinHeight(_: auto, v: f32);
    fn setMinHeightPercent(_: auto, v: f32);
    fn getMinHeight(): Value;
    fn setMaxWidth(_: auto, v: f32);
    fn setMaxWidthPercent(_: auto, v: f32);
    fn getMaxWidth(): Value;
    fn setMaxHeight(_: auto, v: f32);
    fn setMaxHeightPercent(_: auto, v: f32);
    fn getMaxHeight(): Value;
    fn setAspectRatio(_: auto, v: f32);
    fn getAspectRatio(): f32;
    fn setMargin(_: auto, edge: Edge, v: f32);
    fn setMarginPercent(_: auto, edge: Edge, v: f32);
    fn setMarginAuto(_: auto, edge: Edge);
    fn getMargin(edge: Edge): Value;
    fn setPadding(_: auto, edge: Edge, v: f32);
    fn setPaddingPercent(_: auto, edge: Edge, v: f32);
    fn getPadding(edge: Edge): Value;
    fn setBorder(_: auto, edge: Edge, v: f32);
    fn getBorder(edge: Edge): f32;
    fn setPosition(_: auto, edge: Edge, v: f32);
    fn setPositionPercent(_: auto, edge: Edge, v: f32);
    fn setPositionAuto(_: auto, edge: Edge);
    fn getPosition(edge: Edge): Value;
    fn setGap(_: auto, gutter: Gutter, v: f32);
    fn setGapPercent(_: auto, gutter: Gutter, v: f32);
    fn getGap(gutter: Gutter): Value;
    fn calculateLayout(_: auto, avail_width: f32?, avail_height: f32?, dir: Direction);
    fn getComputedLeft(): f32;
    fn getComputedTop(): f32;
    fn getComputedRight(): f32;
    fn getComputedBottom(): f32;
    fn getComputedWidth(): f32;
    fn getComputedHeight(): f32;
    fn getComputedLayout(): Layout;
    fn getComputedMargin(edge: Edge): f32;
    fn getComputedPadding(edge: Edge): f32;
    fn getComputedBorder(edge: Edge): f32;
}

export fn physicalEdge(edge: Edge, dir: Direction): usize;
export fn computeRootLayout(root: &mut Node, avail_w: f32?, avail_h: f32?, root_dir: Direction);
