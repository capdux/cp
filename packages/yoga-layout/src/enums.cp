const std = @import("std");

pub enum Align: u8 { Auto = 0, FlexStart = 1, Center = 2, FlexEnd = 3, Stretch = 4, Baseline = 5, SpaceBetween = 6, SpaceAround = 7, SpaceEvenly = 8 }
pub enum BoxSizing: u8 { BorderBox = 0, ContentBox = 1 }
pub enum Dimension: u8 { Width = 0, Height = 1 }
pub enum Direction: u8 { Inherit = 0, LTR = 1, RTL = 2 }
pub enum Display: u8 { Flex = 0, None = 1, Contents = 2 }
pub enum Edge: u8 { Left = 0, Top = 1, Right = 2, Bottom = 3, Start = 4, End = 5, Horizontal = 6, Vertical = 7, All = 8 }
pub enum Errata: u32 { None = 0, StretchFlexBasis = 1, AbsolutePositionWithoutInsetsExcludesPadding = 2, AbsolutePercentAgainstInnerSize = 4, All = 2147483647, Classic = 2147483646 }
pub enum ExperimentalFeature: u8 { WebFlexBasis = 0 }
pub enum FlexDirection: u8 { Column = 0, ColumnReverse = 1, Row = 2, RowReverse = 3 }
pub enum Gutter: u8 { Column = 0, Row = 1, All = 2 }
pub enum Justify: u8 { FlexStart = 0, Center = 1, FlexEnd = 2, SpaceBetween = 3, SpaceAround = 4, SpaceEvenly = 5 }
pub enum LogLevel: u8 { Error = 0, Warn = 1, Info = 2, Debug = 3, Verbose = 4, Fatal = 5 }
pub enum MeasureMode: u8 { Undefined = 0, Exactly = 1, AtMost = 2 }
pub enum NodeType: u8 { Default = 0, Text = 1 }
pub enum Overflow: u8 { Visible = 0, Hidden = 1, Scroll = 2 }
pub enum PositionType: u8 { Static = 0, Relative = 1, Absolute = 2 }
pub enum Unit: u8 { Undefined = 0, Point = 1, Percent = 2, Auto = 3 }
pub enum Wrap: u8 { NoWrap = 0, Wrap = 1, WrapReverse = 2 }

pub struct Value {
    pub unit: Unit = Unit.Undefined,
    pub value: f32 = std.math.nan(f32),

    pub static fn undef(): Value { return Value{ unit: Unit.Undefined, value: std.math.nan(f32) }; }
    pub static fn point(v: f32): Value { return if (std.math.isNan(v)) Value.undef() else Value{ unit: Unit.Point, value: v }; }
    pub static fn percent(v: f32): Value { return if (std.math.isNan(v)) Value.undef() else Value{ unit: Unit.Percent, value: v }; }
    pub static fn autoVal(): Value { return Value{ unit: Unit.Auto, value: std.math.nan(f32) }; }
    pub static fn parse(spec: []const u8): !Value {
        const trimmed = std.mem.trim(u8, spec, " \t\r\n");
        if (std.mem.eql(u8, trimmed, "auto")) return Value.autoVal();
        if (trimmed.len == 0) return Value.undef();
        if (trimmed[trimmed.len - 1] == '%') {
            return Value.percent(try std.fmt.parseFloat(f32, trimmed[0 .. trimmed.len - 1]));
        }
        return Value.point(try std.fmt.parseFloat(f32, trimmed));
    }
    pub fn resolve(owner_size: f32): f32? {
        return switch (_.unit) {
            Unit.Point => _.value,
            Unit.Percent => if (std.math.isNan(owner_size)) null else owner_size * _.value / 100.0,
            else => null,
        };
    }
}

pub struct Size { pub width: f32 = 0.0, pub height: f32 = 0.0 }

pub struct Layout {
    pub left: f32 = 0.0,
    pub right: f32 = 0.0,
    pub top: f32 = 0.0,
    pub bottom: f32 = 0.0,
    pub width: f32 = 0.0,
    pub height: f32 = 0.0,
}

pub struct Config {
    pub point_scale_factor: f32 = 1.0,
    pub errata: u32 = @intFromEnum(Errata.None),
    pub use_web_defaults: bool = false,
    pub web_flex_basis: bool = false,

    pub static fn create(allocator: std.mem.Allocator): !*Config {
        let cfg = try unsafe { allocator.create(Config) };
        cfg.* = Config{};
        return cfg;
    }
    pub static fn destroy(allocator: std.mem.Allocator, cfg: *Config) { unsafe { allocator.destroy(cfg); } }
    pub fn free(*_, allocator: std.mem.Allocator) { unsafe { allocator.destroy(_); } }
    pub fn isExperimentalFeatureEnabled(feature: ExperimentalFeature): bool {
        return switch (feature) { ExperimentalFeature.WebFlexBasis => _.web_flex_basis };
    }
    pub fn setExperimentalFeatureEnabled(*_, feature: ExperimentalFeature, enabled: bool) {
        switch (feature) { ExperimentalFeature.WebFlexBasis => _.web_flex_basis = enabled }
    }
    pub fn setPointScaleFactor(*_, factor: f32) { _.point_scale_factor = if (factor < 0.0 or std.math.isNan(factor)) 0.0 else factor; }
    pub fn getPointScaleFactor(): f32 { return _.point_scale_factor; }
    pub fn getErrata(): u32 { return _.errata; }
    pub fn setErrata(*_, errata: u32) { _.errata = errata; }
    pub fn useWebDefaults(): bool { return _.use_web_defaults; }
    pub fn setUseWebDefaults(*_, enabled: bool) { _.use_web_defaults = enabled; }
}
