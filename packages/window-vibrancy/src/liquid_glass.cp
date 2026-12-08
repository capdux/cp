// macOS 26.0+ Liquid Glass subview hierarchy & AppKit layout helpers
// (mirrors upstream `src/macos/liquid_glass.rs`, `ns_glass_effect_view_tagged.rs`, and `ns_visual_effect_view_tagged.rs`).

const std = @import("std");
import * as macos from "./macos.cp";

/// AppKit `NSViewAutoresizingMask` bitflags used to pin vibrancy/glass subviews to their parent window content view.
pub const NS_VIEW_NOT_SIZABLE: u64 = 0;
pub const NS_VIEW_MIN_X_MARGIN: u64 = 1;
pub const NS_VIEW_WIDTH_SIZABLE: u64 = 2;
pub const NS_VIEW_MAX_X_MARGIN: u64 = 4;
pub const NS_VIEW_MIN_Y_MARGIN: u64 = 8;
pub const NS_VIEW_HEIGHT_SIZABLE: u64 = 16;
pub const NS_VIEW_MAX_Y_MARGIN: u64 = 32;

/// Combined autoresizing mask (`NSViewWidthSizable | NSViewHeightSizable`) keeping the backdrop full-bleed on resize.
pub const FULL_BLEED_AUTORESIZING_MASK: u64 = NS_VIEW_WIDTH_SIZABLE | NS_VIEW_HEIGHT_SIZABLE;

/// AppKit `NSWindowOrderingMode` for inserting backdrop subviews behind window content (`NSWindowBelow = -1`).
pub const NS_WINDOW_BELOW: i64 = -1;
pub const NS_WINDOW_ABOVE: i64 = 1;

/// AppKit `NSVisualEffectBlendingMode` values.
pub enum BlendingMode: u64 {
    BehindWindow = 0,
    WithinWindow = 1,

    pub fn rawValue(): u64 {
        return @intFromEnum(_);
    }
}

/// 2D rectangle matching CoreGraphics `CGRect` / AppKit `NSRect`.
pub struct Rect {
    pub x: f64,
    pub y: f64,
    pub width: f64,
    pub height: f64,

    pub static fn init(x: f64, y: f64, width: f64, height: f64): Rect {
        return Rect{ .x = x, .y = y, .width = width, .height = height };
    }

    pub fn area(): f64 {
        return _.width * _.height;
    }

    pub fn eql(other: Rect): bool {
        return _.x == other.x and _.y == other.y and _.width == other.width and _.height == other.height;
    }
}

/// Subview descriptor modeling an AppKit `NSView` node in a window's contentView hierarchy.
pub struct SubviewDescriptor {
    pub tag_id: u64,
    pub class_name: []const u8,
    pub frame: Rect,
    pub autoresizing_mask: u64,
    pub blending_mode: BlendingMode,
    pub wants_layer: bool,
    pub masks_to_bounds: bool,
    pub corner_radius: f64,
    pub z_order: i64,

    pub static fn forVisualEffect(frame: Rect, radius: f64?): SubviewDescriptor {
        const r = radius orelse 0.0;
        return SubviewDescriptor{
            .tag_id = macos.VIBRANCY_VIEW_TAG,
            .class_name = "NSVisualEffectViewTagged",
            .frame = frame,
            .autoresizing_mask = FULL_BLEED_AUTORESIZING_MASK,
            .blending_mode = BlendingMode.BehindWindow,
            .wants_layer = r > 0.0,
            .masks_to_bounds = r > 0.0,
            .corner_radius = r,
            .z_order = NS_WINDOW_BELOW,
        };
    }

    pub static fn forLiquidGlass(frame: Rect, opts: macos.LiquidGlassOptions): SubviewDescriptor {
        const r = opts.corner_radius orelse 0.0;
        return SubviewDescriptor{
            .tag_id = macos.LIQUID_GLASS_VIEW_TAG,
            .class_name = "NSGlassEffectViewTagged",
            .frame = frame,
            .autoresizing_mask = FULL_BLEED_AUTORESIZING_MASK,
            .blending_mode = BlendingMode.BehindWindow,
            .wants_layer = true,
            .masks_to_bounds = r > 0.0,
            .corner_radius = r,
            .z_order = NS_WINDOW_BELOW,
        };
    }

    pub fn isFullBleed(): bool {
        return (_.autoresizing_mask & FULL_BLEED_AUTORESIZING_MASK) == FULL_BLEED_AUTORESIZING_MASK;
    }
}

/// Manages the lifecycle of tagged backdrop subviews on an AppKit `NSWindow` content view.
pub struct BackdropLayerStack {
    pub content_frame: Rect,
    pub views: std.ArrayListUnmanaged(SubviewDescriptor),

    pub static fn init(content_frame: Rect): BackdropLayerStack {
        return BackdropLayerStack{
            .content_frame = content_frame,
            .views = std.ArrayListUnmanaged(SubviewDescriptor).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.views.deinit(allocator);
    }

    /// Remove any existing subview with `tag_id` and return true if one was removed.
    pub fn removeByTag(*_, tag_id: u64): bool {
        let i: usize = 0;
        while (i < _.views.items.len) {
            if (_.views.items[i].tag_id == tag_id) {
                * = _.views.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Install or replace a vibrancy subview at the bottom of the stack (`NSWindowBelow`).
    pub fn installVisualEffect(*_, allocator: std.mem.Allocator, radius: f64?): !void {
        * = _.removeByTag(macos.VIBRANCY_VIEW_TAG);
        * = _.removeByTag(macos.LIQUID_GLASS_VIEW_TAG);
        try _.views.insert(allocator, 0, SubviewDescriptor.forVisualEffect(_.content_frame, radius));
    }

    /// Install or replace a Liquid Glass subview at the bottom of the stack (`NSWindowBelow`).
    pub fn installLiquidGlass(*_, allocator: std.mem.Allocator, opts: macos.LiquidGlassOptions): !void {
        * = _.removeByTag(macos.VIBRANCY_VIEW_TAG);
        * = _.removeByTag(macos.LIQUID_GLASS_VIEW_TAG);
        try _.views.insert(allocator, 0, SubviewDescriptor.forLiquidGlass(_.content_frame, opts));
    }

    /// Resize the content frame and propagate the new bounds to all full-bleed backdrop subviews.
    pub fn resize(*_, new_frame: Rect) {
        _.content_frame = new_frame;
        let i: usize = 0;
        while (i < _.views.items.len) {
            if (_.views.items[i].isFullBleed()) {
                _.views.items[i].frame = new_frame;
            }
            i += 1;
        }
    }

    pub fn findByTag(tag_id: u64): SubviewDescriptor? {
        let i: usize = 0;
        while (i < _.views.items.len) {
            if (_.views.items[i].tag_id == tag_id) return _.views.items[i];
            i += 1;
        }
        return null;
    }

    pub fn count(): usize {
        return _.views.items.len;
    }
}

/// Format a human-readable summary of a `LiquidGlassOptions` configuration.
pub fn formatLiquidGlassSummary(allocator: std.mem.Allocator, opts: macos.LiquidGlassOptions): ![]u8 {
    const style_name = @tagName(opts.style);
    const radius = opts.corner_radius orelse 0.0;
    if (c := opts.tint_color) {
        return std.fmt.allocPrint(allocator, "LiquidGlass(style={s}, radius={d:.1}, tint=rgba({d},{d},{d},{d}))", .{
            style_name,
            radius,
            c.r,
            c.g,
            c.b,
            c.a,
        });
    }
    return std.fmt.allocPrint(allocator, "LiquidGlass(style={s}, radius={d:.1}, tint=none)", .{
        style_name,
        radius,
    });
}
