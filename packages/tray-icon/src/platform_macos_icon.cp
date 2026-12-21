// macOS NSImage / NSBitmapImageRep / Template Masking / NSTrackingArea helpers
// Ported from crates.io/tray-icon@0.28.0/src/platform_impl/macos/{icon.rs,mod.rs}
const std = @import("std");
import { TrayIconError } from "./error.cp";
import { Pixel, RgbaIcon } from "./icon.cp";
import { PhysicalPosition, PhysicalSize, Rect } from "./events.cp";

pub const MACOS_MENUBAR_DEFAULT_HEIGHT: f64 = 22.0;
pub const MACOS_MENUBAR_ICON_POINTS: f64 = 18.0;

pub struct LogicalSize {
    pub width: f64,
    pub height: f64,

    pub static fn init(width: f64, height: f64): LogicalSize {
        return LogicalSize { width: width, height: height };
    }

    pub fn toPhysical(scale_factor: f64): PhysicalSize {
        const sf = if (scale_factor > 0.0) scale_factor else 1.0;
        const w_f = @round(_.width * sf);
        const h_f = @round(_.height * sf);
        return PhysicalSize {
            width: if (w_f > 0.0) @intFromFloat(w_f) else 0,
            height: if (h_f > 0.0) @intFromFloat(h_f) else 0,
        };
    }

    pub fn aspectRatio(): f64 {
        if (_.height == 0.0) return 0.0;
        return _.width / _.height;
    }
}

/// Representation of a single scale-factor bitmap inside an AppKit NSImage.
pub struct NSBitmapImageRep {
    pub scale_factor: u8,
    pub pixels_wide: u32,
    pub pixels_high: u32,
    pub bits_per_sample: u8,
    pub samples_per_pixel: u8,
    pub has_alpha: bool,
    pub is_planar: bool,
    pub rgba: []u8,

    pub static fn fromRgbaIcon(allocator: std.mem.Allocator, icon: RgbaIcon, scale_factor: u8): !NSBitmapImageRep {
        const dup = try unsafe { allocator.dupe(u8, icon.rgba) };
        return NSBitmapImageRep {
            scale_factor: if (scale_factor == 0) 1 else scale_factor,
            pixels_wide: icon.width,
            pixels_high: icon.height,
            bits_per_sample: 8,
            samples_per_pixel: 4,
            has_alpha: true,
            is_planar: false,
            rgba: dup,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.rgba); }
    }

    pub fn logicalSize(): LogicalSize {
        const sf: f64 = @floatFromInt(_.scale_factor);
        return LogicalSize {
            width: @as(f64, @floatFromInt(_.pixels_wide)) / sf,
            height: @as(f64, @floatFromInt(_.pixels_high)) / sf,
        };
    }

    pub fn bytesPerRow(): usize {
        return @as(usize, _.pixels_wide) * 4;
    }
}

/// Multi-representation macOS NSImage container supporting @1x/@2x/@3x Retina bitmaps and template tinting.
pub struct NSImageContainer {
    pub point_size: LogicalSize,
    pub is_template: bool,
    pub reps: std.ArrayList(NSBitmapImageRep),

    pub static fn init(point_width: f64, point_height: f64, is_template: bool): NSImageContainer {
        return NSImageContainer {
            point_size: LogicalSize.init(point_width, point_height),
            is_template: is_template,
            reps: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*r of _.reps.items) {
            r.deinit(allocator);
        }
        _.reps.deinit(allocator);
    }

    pub fn addRepresentation(*_, allocator: std.mem.Allocator, rep: NSBitmapImageRep): !void {
        try _.reps.append(allocator, rep);
    }

    pub fn representationCount(): usize {
        return _.reps.items.len;
    }

    /// Select the best NSBitmapImageRep for a display's backingScaleFactor (1.0, 2.0, 3.0).
    pub fn bestRepForScale(*_, target_scale: u8): (*const NSBitmapImageRep)? {
        if (_.reps.items.len == 0) return null;
        let best_idx: usize = 0;
        let best_diff: i32 = @as(i32, _.reps.items[0].scale_factor) - @as(i32, target_scale);
        if (best_diff < 0) best_diff = -best_diff;

        let i: usize = 1;
        while (i < _.reps.items.len) : (i += 1) {
            let diff: i32 = @as(i32, _.reps.items[i].scale_factor) - @as(i32, target_scale);
            if (diff < 0) diff = -diff;
            if (diff < best_diff) {
                best_diff = diff;
                best_idx = i;
            }
        }
        return &_.reps.items[best_idx];
    }

    /// Convert an RGBA icon into a monochrome template mask tinted for Dark Mode (white) or Light Mode (black).
    pub static fn renderTemplateTint(
        allocator: std.mem.Allocator,
        icon: RgbaIcon,
        dark_menu_bar: bool,
    ): !RgbaIcon {
        const fill: u8 = if (dark_menu_bar) 255 else 0;
        let out = try unsafe { allocator.alloc(u8, icon.rgba.len) };
        let i: usize = 0;
        while (i < icon.rgba.len) : (i += 4) {
            const alpha = icon.rgba[i + 3];
            out[i + 0] = fill;
            out[i + 1] = fill;
            out[i + 2] = fill;
            out[i + 3] = alpha;
        }
        return RgbaIcon {
            rgba: out,
            width: icon.width,
            height: icon.height,
        };
    }

    /// Fit an arbitrary icon into the macOS menu bar height (default 18pt) preserving aspect ratio.
    pub static fn fitToMenuBarPoints(src_w: u32, src_h: u32): LogicalSize {
        if (src_w == 0 or src_h == 0) {
            return LogicalSize.init(MACOS_MENUBAR_ICON_POINTS, MACOS_MENUBAR_ICON_POINTS);
        }
        const wf: f64 = @floatFromInt(src_w);
        const hf: f64 = @floatFromInt(src_h);
        const scale = MACOS_MENUBAR_ICON_POINTS / hf;
        return LogicalSize.init(wf * scale, MACOS_MENUBAR_ICON_POINTS);
    }
}

/// AppKit NSTrackingArea options and coordinate flip converter (Cocoa bottom-left -> Top-left physical).
pub const NSTRACKING_MOUSE_ENTERED_AND_EXITED: u32 = 0x01;
pub const NSTRACKING_MOUSE_MOVED: u32 = 0x02;
pub const NSTRACKING_ACTIVE_ALWAYS: u32 = 0x80;
pub const NSTRACKING_IN_VISIBLE_RECT: u32 = 0x200;

pub struct CocoaScreenCoordConverter {
    pub primary_screen_height_pts: f64,
    pub backing_scale_factor: f64,

    pub static fn init(primary_height_pts: f64, scale_factor: f64): CocoaScreenCoordConverter {
        return CocoaScreenCoordConverter {
            primary_screen_height_pts: primary_height_pts,
            backing_scale_factor: if (scale_factor > 0.0) scale_factor else 1.0,
        };
    }

    /// Convert AppKit NSPoint (origin bottom-left, logical points) to PhysicalPosition (origin top-left, pixels).
    pub fn cocoaPointToPhysical(cocoa_x: f64, cocoa_y: f64): PhysicalPosition {
        const top_left_y = _.primary_screen_height_pts - cocoa_y;
        return PhysicalPosition {
            x: cocoa_x * _.backing_scale_factor,
            y: top_left_y * _.backing_scale_factor,
        };
    }

    /// Convert AppKit NSRect (origin bottom-left, logical points) to Physical Rect (origin top-left, pixels).
    pub fn cocoaRectToPhysical(x: f64, y: f64, w: f64, h: f64): Rect {
        const top_y = (_.primary_screen_height_pts - (y + h)) * _.backing_scale_factor;
        const left_x = x * _.backing_scale_factor;
        const pw_f = @round(w * _.backing_scale_factor);
        const ph_f = @round(h * _.backing_scale_factor);
        return Rect {
            position: PhysicalPosition.init(left_x, top_y),
            size: PhysicalSize.init(
                if (pw_f > 0.0) @intFromFloat(pw_f) else 0,
                if (ph_f > 0.0) @intFromFloat(ph_f) else 0,
            ),
        };
    }
}
