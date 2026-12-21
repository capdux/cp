const std = @import("std");
import { Align, BoxSizing, Direction, Display, Edge, FlexDirection, Gutter, Justify, MeasureMode, NodeType, Overflow, PositionType, Unit, Wrap, Value, Size, Layout, Config } from "./enums.cp";
import { computeRootLayout } from "./layout.cp";

pub const MeasureFn = *const fn (f32, MeasureMode, f32, MeasureMode) Size;
pub const DirtiedFn = *const fn (*Node) void;

pub struct Style {
    pub direction: Direction = Direction.Inherit,
    pub flex_direction: FlexDirection = FlexDirection.Column,
    pub justify_content: Justify = Justify.FlexStart,
    pub align_content: Align = Align.FlexStart,
    pub align_items: Align = Align.Stretch,
    pub align_self: Align = Align.Auto,
    pub position_type: PositionType = PositionType.Relative,
    pub flex_wrap: Wrap = Wrap.NoWrap,
    pub overflow: Overflow = Overflow.Visible,
    pub display: Display = Display.Flex,
    pub box_sizing: BoxSizing = BoxSizing.BorderBox,
    pub flex_grow: f32 = 0.0,
    pub flex_shrink: f32 = 0.0,
    pub flex_basis: Value = Value.autoVal(),
    pub width: Value = Value.autoVal(),
    pub height: Value = Value.autoVal(),
    pub min_width: Value = Value.undef(),
    pub min_height: Value = Value.undef(),
    pub max_width: Value = Value.undef(),
    pub max_height: Value = Value.undef(),
    pub aspect_ratio: f32 = std.math.nan(f32),
    pub margin: [9]Value = [Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef()],
    pub padding: [9]Value = [Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef()],
    pub border: [9]f32 = [std.math.nan(f32), std.math.nan(f32), std.math.nan(f32), std.math.nan(f32), std.math.nan(f32), std.math.nan(f32), std.math.nan(f32), std.math.nan(f32), std.math.nan(f32)],
    pub position: [9]Value = [Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef(), Value.undef()],
    pub gap: [3]Value = [Value.undef(), Value.undef(), Value.undef()],
}

pub struct ComputedLayout {
    pub left: f32 = 0.0,
    pub top: f32 = 0.0,
    pub right: f32 = 0.0,
    pub bottom: f32 = 0.0,
    pub width: f32 = 0.0,
    pub height: f32 = 0.0,
    pub margin: [4]f32 = [0.0, 0.0, 0.0, 0.0],
    pub padding: [4]f32 = [0.0, 0.0, 0.0, 0.0],
    pub border: [4]f32 = [0.0, 0.0, 0.0, 0.0],
    pub direction: Direction = Direction.LTR,
}

pub struct Node {
    pub allocator: std.mem.Allocator,
    pub style: Style = Style{},
    pub layout: ComputedLayout = ComputedLayout{},
    pub parent: (*Node)? = null,
    pub children: std.ArrayListUnmanaged(*Node) = std.ArrayListUnmanaged(*Node).empty,
    pub config: (*Config)? = null,
    pub node_type: NodeType = NodeType.Default,
    pub dirty: bool = true,
    pub has_new_layout: bool = true,
    pub is_reference_baseline: bool = false,
    pub always_forms_containing_block: bool = false,
    pub measure_func: MeasureFn? = null,
    pub dirtied_func: DirtiedFn? = null,

    pub static fn createDefault(allocator: std.mem.Allocator): !*Node { return Node.create(allocator, null); }
    pub static fn createWithConfig(allocator: std.mem.Allocator, config: *Config): !*Node { return Node.create(allocator, config); }
    pub static fn create(allocator: std.mem.Allocator, config: (*Config)?): !*Node {
        let node = try unsafe { allocator.create(Node) };
        node.* = Node{ allocator: allocator, config: config };
        if (cfg := config) {
            if (cfg.use_web_defaults) {
                node.style.flex_direction = FlexDirection.Row;
                node.style.align_content = Align.Stretch;
                node.style.flex_shrink = 1.0;
            }
        }
        return node;
    }
    pub static fn destroy(node: *Node) { node.free(); }
    pub fn free(*_) {
        if (p := _.parent) p.removeChild(_);
        for (ch of _.children.items) ch.parent = null;
        _.children.deinit(_.allocator);
        unsafe { _.allocator.destroy(_); }
    }
    pub fn freeRecursive(*_) {
        while (_.children.items.len > 0) _.children.items[0].freeRecursive();
        _.free();
    }
    pub fn reset(*_) {
        _.style = Style{};
        _.layout = ComputedLayout{};
        _.dirty = true;
        _.has_new_layout = true;
        _.is_reference_baseline = false;
        _.always_forms_containing_block = false;
        _.measure_func = null;
        _.dirtied_func = null;
    }
    pub fn copyStyle(*_, other: *const Node) { _.style = other.style; _.markDirty(); }
    pub fn insertChild(*_, child: *Node, index: usize): !void {
        if (child.parent != null) return error.ChildAlreadyHasParent;
        try _.children.insert(_.allocator, @min(index, _.children.items.len), child);
        child.parent = _;
        _.markDirty();
    }
    pub fn removeChild(*_, child: *Node) {
        let i: usize = 0;
        while (i < _.children.items.len) {
            if (_.children.items[i] == child) {
                * = _.children.orderedRemove(i);
                child.parent = null;
                _.markDirty();
                return;
            }
            i += 1;
        }
    }
    pub fn getChild(index: usize): *Node { return _.children.items[index]; }
    pub fn getChildCount(): usize { return _.children.items.len; }
    pub fn getParent(): (*Node)? { return _.parent; }
    pub fn markDirty(*_) {
        if (_.dirty) return;
        _.dirty = true;
        if (cb := _.dirtied_func) cb(_);
        if (p := _.parent) p.markDirty();
    }
    pub fn isDirty(): bool { return _.dirty; }
    pub fn hasNewLayout(): bool { return _.has_new_layout; }
    pub fn markLayoutSeen(*_) { _.has_new_layout = false; }
    pub fn isReferenceBaseline(): bool { return _.is_reference_baseline; }
    pub fn setIsReferenceBaseline(*_, v: bool) { _.is_reference_baseline = v; _.markDirty(); }
    pub fn setAlwaysFormsContainingBlock(*_, v: bool) { _.always_forms_containing_block = v; _.markDirty(); }
    pub fn setMeasureFunc(*_, f: MeasureFn?) { _.measure_func = f; _.markDirty(); }
    pub fn unsetMeasureFunc(*_) { _.measure_func = null; _.markDirty(); }
    pub fn setDirtiedFunc(*_, f: DirtiedFn?) { _.dirtied_func = f; }
    pub fn unsetDirtiedFunc(*_) { _.dirtied_func = null; }
    pub fn setDirection(*_, v: Direction) { _.style.direction = v; _.markDirty(); }
    pub fn getDirection(): Direction { return _.style.direction; }
    pub fn setFlexDirection(*_, v: FlexDirection) { _.style.flex_direction = v; _.markDirty(); }
    pub fn getFlexDirection(): FlexDirection { return _.style.flex_direction; }
    pub fn setJustifyContent(*_, v: Justify) { _.style.justify_content = v; _.markDirty(); }
    pub fn getJustifyContent(): Justify { return _.style.justify_content; }
    pub fn setAlignContent(*_, v: Align) { _.style.align_content = v; _.markDirty(); }
    pub fn getAlignContent(): Align { return _.style.align_content; }
    pub fn setAlignItems(*_, v: Align) { _.style.align_items = v; _.markDirty(); }
    pub fn getAlignItems(): Align { return _.style.align_items; }
    pub fn setAlignSelf(*_, v: Align) { _.style.align_self = v; _.markDirty(); }
    pub fn getAlignSelf(): Align { return _.style.align_self; }
    pub fn setPositionType(*_, v: PositionType) { _.style.position_type = v; _.markDirty(); }
    pub fn getPositionType(): PositionType { return _.style.position_type; }
    pub fn setFlexWrap(*_, v: Wrap) { _.style.flex_wrap = v; _.markDirty(); }
    pub fn getFlexWrap(): Wrap { return _.style.flex_wrap; }
    pub fn setOverflow(*_, v: Overflow) { _.style.overflow = v; _.markDirty(); }
    pub fn getOverflow(): Overflow { return _.style.overflow; }
    pub fn setDisplay(*_, v: Display) { _.style.display = v; _.markDirty(); }
    pub fn getDisplay(): Display { return _.style.display; }
    pub fn setBoxSizing(*_, v: BoxSizing) { _.style.box_sizing = v; _.markDirty(); }
    pub fn getBoxSizing(): BoxSizing { return _.style.box_sizing; }
    pub fn setFlex(*_, flex: f32) {
        if (std.math.isNan(flex)) { _.style.flex_grow = 0.0; _.style.flex_shrink = 0.0; _.style.flex_basis = Value.autoVal(); }
        else if (flex > 0.0) { _.style.flex_grow = flex; _.style.flex_shrink = 1.0; _.style.flex_basis = Value.point(0.0); }
        else if (flex < 0.0) { _.style.flex_grow = 0.0; _.style.flex_shrink = -flex; _.style.flex_basis = Value.autoVal(); }
        else { _.style.flex_grow = 0.0; _.style.flex_shrink = 0.0; _.style.flex_basis = Value.point(0.0); }
        _.markDirty();
    }
    pub fn setFlexGrow(*_, v: f32) { _.style.flex_grow = if (std.math.isNan(v)) 0.0 else v; _.markDirty(); }
    pub fn getFlexGrow(): f32 { return _.style.flex_grow; }
    pub fn setFlexShrink(*_, v: f32) { _.style.flex_shrink = if (std.math.isNan(v)) 0.0 else v; _.markDirty(); }
    pub fn getFlexShrink(): f32 { return _.style.flex_shrink; }
    pub fn setFlexBasis(*_, v: f32) { _.style.flex_basis = Value.point(v); _.markDirty(); }
    pub fn setFlexBasisPercent(*_, v: f32) { _.style.flex_basis = Value.percent(v); _.markDirty(); }
    pub fn setFlexBasisAuto(*_) { _.style.flex_basis = Value.autoVal(); _.markDirty(); }
    pub fn getFlexBasis(): Value { return _.style.flex_basis; }
    pub fn setWidth(*_, v: f32) { _.style.width = Value.point(v); _.markDirty(); }
    pub fn setWidthPercent(*_, v: f32) { _.style.width = Value.percent(v); _.markDirty(); }
    pub fn setWidthAuto(*_) { _.style.width = Value.autoVal(); _.markDirty(); }
    pub fn setWidthStr(*_, s: []const u8): !void { _.style.width = try Value.parse(s); _.markDirty(); }
    pub fn getWidth(): Value { return _.style.width; }
    pub fn setHeight(*_, v: f32) { _.style.height = Value.point(v); _.markDirty(); }
    pub fn setHeightPercent(*_, v: f32) { _.style.height = Value.percent(v); _.markDirty(); }
    pub fn setHeightAuto(*_) { _.style.height = Value.autoVal(); _.markDirty(); }
    pub fn setHeightStr(*_, s: []const u8): !void { _.style.height = try Value.parse(s); _.markDirty(); }
    pub fn getHeight(): Value { return _.style.height; }
    pub fn setMinWidth(*_, v: f32) { _.style.min_width = Value.point(v); _.markDirty(); }
    pub fn setMinWidthPercent(*_, v: f32) { _.style.min_width = Value.percent(v); _.markDirty(); }
    pub fn getMinWidth(): Value { return _.style.min_width; }
    pub fn setMinHeight(*_, v: f32) { _.style.min_height = Value.point(v); _.markDirty(); }
    pub fn setMinHeightPercent(*_, v: f32) { _.style.min_height = Value.percent(v); _.markDirty(); }
    pub fn getMinHeight(): Value { return _.style.min_height; }
    pub fn setMaxWidth(*_, v: f32) { _.style.max_width = Value.point(v); _.markDirty(); }
    pub fn setMaxWidthPercent(*_, v: f32) { _.style.max_width = Value.percent(v); _.markDirty(); }
    pub fn getMaxWidth(): Value { return _.style.max_width; }
    pub fn setMaxHeight(*_, v: f32) { _.style.max_height = Value.point(v); _.markDirty(); }
    pub fn setMaxHeightPercent(*_, v: f32) { _.style.max_height = Value.percent(v); _.markDirty(); }
    pub fn getMaxHeight(): Value { return _.style.max_height; }
    pub fn setAspectRatio(*_, v: f32) { _.style.aspect_ratio = v; _.markDirty(); }
    pub fn getAspectRatio(): f32 { return _.style.aspect_ratio; }
    pub fn setMargin(*_, edge: Edge, v: f32) { _.style.margin[@intFromEnum(edge)] = Value.point(v); _.markDirty(); }
    pub fn setMarginPercent(*_, edge: Edge, v: f32) { _.style.margin[@intFromEnum(edge)] = Value.percent(v); _.markDirty(); }
    pub fn setMarginAuto(*_, edge: Edge) { _.style.margin[@intFromEnum(edge)] = Value.autoVal(); _.markDirty(); }
    pub fn getMargin(edge: Edge): Value { return _.style.margin[@intFromEnum(edge)]; }
    pub fn setPadding(*_, edge: Edge, v: f32) { _.style.padding[@intFromEnum(edge)] = Value.point(v); _.markDirty(); }
    pub fn setPaddingPercent(*_, edge: Edge, v: f32) { _.style.padding[@intFromEnum(edge)] = Value.percent(v); _.markDirty(); }
    pub fn getPadding(edge: Edge): Value { return _.style.padding[@intFromEnum(edge)]; }
    pub fn setBorder(*_, edge: Edge, v: f32) { _.style.border[@intFromEnum(edge)] = v; _.markDirty(); }
    pub fn getBorder(edge: Edge): f32 { return _.style.border[@intFromEnum(edge)]; }
    pub fn setPosition(*_, edge: Edge, v: f32) { _.style.position[@intFromEnum(edge)] = Value.point(v); _.markDirty(); }
    pub fn setPositionPercent(*_, edge: Edge, v: f32) { _.style.position[@intFromEnum(edge)] = Value.percent(v); _.markDirty(); }
    pub fn setPositionAuto(*_, edge: Edge) { _.style.position[@intFromEnum(edge)] = Value.autoVal(); _.markDirty(); }
    pub fn getPosition(edge: Edge): Value { return _.style.position[@intFromEnum(edge)]; }
    pub fn setGap(*_, gutter: Gutter, v: f32) { _.style.gap[@intFromEnum(gutter)] = Value.point(v); _.markDirty(); }
    pub fn setGapPercent(*_, gutter: Gutter, v: f32) { _.style.gap[@intFromEnum(gutter)] = Value.percent(v); _.markDirty(); }
    pub fn getGap(gutter: Gutter): Value { return _.style.gap[@intFromEnum(gutter)]; }
    pub fn calculateLayout(*_, avail_width: f32?, avail_height: f32?, dir: Direction) { computeRootLayout(_, avail_width, avail_height, dir); }
    pub fn getComputedLeft(): f32 { return _.layout.left; }
    pub fn getComputedTop(): f32 { return _.layout.top; }
    pub fn getComputedRight(): f32 { return _.layout.right; }
    pub fn getComputedBottom(): f32 { return _.layout.bottom; }
    pub fn getComputedWidth(): f32 { return _.layout.width; }
    pub fn getComputedHeight(): f32 { return _.layout.height; }
    pub fn getComputedLayout(): Layout { return Layout{ left: _.layout.left, right: _.layout.right, top: _.layout.top, bottom: _.layout.bottom, width: _.layout.width, height: _.layout.height }; }
    pub fn getComputedMargin(edge: Edge): f32 { return _.layout.margin[physicalEdge(edge, _.layout.direction)]; }
    pub fn getComputedPadding(edge: Edge): f32 { return _.layout.padding[physicalEdge(edge, _.layout.direction)]; }
    pub fn getComputedBorder(edge: Edge): f32 { return _.layout.border[physicalEdge(edge, _.layout.direction)]; }
}

pub fn physicalEdge(edge: Edge, dir: Direction): usize {
    return switch (edge) {
        Edge.Left => 0,
        Edge.Top => 1,
        Edge.Right => 2,
        Edge.Bottom => 3,
        Edge.Start => if (dir == Direction.RTL) 2 else 0,
        Edge.End => if (dir == Direction.RTL) 0 else 2,
        else => 0,
    };
}
