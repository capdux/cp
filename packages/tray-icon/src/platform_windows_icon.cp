// Windows HICON / BITMAPV5HEADER / ICO parser / Taskbar AppBar DPI geometry
// Ported from crates.io/tray-icon@0.28.0/src/platform_impl/windows/{icon.rs,util.rs}
const std = @import("std");
import { TrayIconError } from "./error.cp";
import { RgbaIcon } from "./icon.cp";
import { Rect, PhysicalPosition, PhysicalSize } from "./events.cp";

pub const BI_RGB: u32 = 0;
pub const BI_BITFIELDS: u32 = 3;
pub const LCS_sRGB: u32 = 0x73524742;
pub const LCS_GM_IMAGES: u32 = 4;

pub const ABE_LEFT: u32 = 0;
pub const ABE_TOP: u32 = 1;
pub const ABE_RIGHT: u32 = 2;
pub const ABE_BOTTOM: u32 = 3;

pub const SM_CXSMICON: i32 = 49;
pub const SM_CYSMICON: i32 = 50;
pub const SM_CXICON: i32 = 11;
pub const SM_CYICON: i32 = 12;

/// Win32 BITMAPV5HEADER for 32bpp alpha-blended HICON creation.
pub struct BitmapV5Header {
    pub size: u32,
    pub width: i32,
    pub height: i32,
    pub planes: u16,
    pub bit_count: u16,
    pub compression: u32,
    pub size_image: u32,
    pub red_mask: u32,
    pub green_mask: u32,
    pub blue_mask: u32,
    pub alpha_mask: u32,
    pub cs_type: u32,
    pub intent: u32,

    pub static fn forRgba32(width: u32, height: u32, top_down: bool): BitmapV5Header {
        const h_i32: i32 = @intCast(height);
        return BitmapV5Header {
            size: 124,
            width: @intCast(width),
            height: if (top_down) -h_i32 else h_i32,
            planes: 1,
            bit_count: 32,
            compression: BI_BITFIELDS,
            size_image: width * height * 4,
            red_mask: 0x00FF0000,
            green_mask: 0x0000FF00,
            blue_mask: 0x000000FF,
            alpha_mask: 0xFF000000,
            cs_type: LCS_sRGB,
            intent: LCS_GM_IMAGES,
        };
    }

    pub fn absHeight(): u32 {
        return if (_.height < 0) @intCast(-_.height) else @intCast(_.height);
    }

    pub fn strideBytes(): usize {
        return @as(usize, @intCast(_.width)) * 4;
    }

    pub fn serialize(allocator: std.mem.Allocator): ![]u8 {
        let buf = try unsafe { allocator.alloc(u8, 124) };
        @memset(buf, 0);
        std.mem.writeInt(u32, buf[0..4], _.size, .little);
        std.mem.writeInt(i32, buf[4..8], _.width, .little);
        std.mem.writeInt(i32, buf[8..12], _.height, .little);
        std.mem.writeInt(u16, buf[12..14], _.planes, .little);
        std.mem.writeInt(u16, buf[14..16], _.bit_count, .little);
        std.mem.writeInt(u32, buf[16..20], _.compression, .little);
        std.mem.writeInt(u32, buf[20..24], _.size_image, .little);
        std.mem.writeInt(u32, buf[40..44], _.red_mask, .little);
        std.mem.writeInt(u32, buf[44..48], _.green_mask, .little);
        std.mem.writeInt(u32, buf[48..52], _.blue_mask, .little);
        std.mem.writeInt(u32, buf[52..56], _.alpha_mask, .little);
        std.mem.writeInt(u32, buf[56..60], _.cs_type, .little);
        std.mem.writeInt(u32, buf[108..112], _.intent, .little);
        return buf;
    }
}

/// Parsed entry from a Windows .ICO ICONDIRENTRY directory.
pub struct IcoDirEntry {
    pub width: u32,
    pub height: u32,
    pub color_count: u8,
    pub planes: u16,
    pub bit_count: u16,
    pub bytes_in_res: u32,
    pub image_offset: u32,

    pub fn area(): u64 {
        return @as(u64, _.width) * @as(u64, _.height);
    }

    pub fn scoreForTarget(target_px: u32): i64 {
        const dw: i64 = @as(i64, _.width) - @as(i64, target_px);
        const dh: i64 = @as(i64, _.height) - @as(i64, target_px);
        const abs_dw: i64 = if (dw < 0) -dw else dw;
        const abs_dh: i64 = if (dh < 0) -dh else dh;
        const depth_bonus: i64 = @as(i64, _.bit_count) * 4;
        return depth_bonus - (abs_dw + abs_dh) * 16;
    }
}

/// Parse an .ICO file header and return all ICONDIRENTRY records.
pub fn parseIcoDirectory(allocator: std.mem.Allocator, data: []const u8): ![]IcoDirEntry {
    if (data.len < 6) return TrayIconError.InvalidIcon;
    const reserved = std.mem.readInt(u16, data[0..2], .little);
    const img_type = std.mem.readInt(u16, data[2..4], .little);
    const count = std.mem.readInt(u16, data[4..6], .little);
    if (reserved != 0 or img_type != 1 or count == 0) {
        return TrayIconError.InvalidIcon;
    }
    const dir_end: usize = 6 + @as(usize, count) * 16;
    if (data.len < dir_end) return TrayIconError.InvalidIcon;

    let entries = try unsafe { allocator.alloc(IcoDirEntry, count) };
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const base: usize = 6 + i * 16;
        const raw_w = data[base + 0];
        const raw_h = data[base + 1];
        entries[i] = IcoDirEntry {
            width: if (raw_w == 0) 256 else @as(u32, raw_w),
            height: if (raw_h == 0) 256 else @as(u32, raw_h),
            color_count: data[base + 2],
            planes: std.mem.readInt(u16, data[base + 4 .. base + 6][0..2], .little),
            bit_count: std.mem.readInt(u16, data[base + 6 .. base + 8][0..2], .little),
            bytes_in_res: std.mem.readInt(u32, data[base + 8 .. base + 12][0..4], .little),
            image_offset: std.mem.readInt(u32, data[base + 12 .. base + 16][0..4], .little),
        };
    }
    return entries;
}

/// Select the best-matching ICONDIRENTRY for a desired system DPI icon size (e.g. 16, 24, 32).
pub fn selectBestIcoEntry(entries: []const IcoDirEntry, target_px: u32): IcoDirEntry? {
    if (entries.len == 0) return null;
    let best = entries[0];
    let best_score = best.scoreForTarget(target_px);
    let i: usize = 1;
    while (i < entries.len) : (i += 1) {
        const s = entries[i].scoreForTarget(target_px);
        if (s > best_score) {
            best = entries[i];
            best_score = s;
        }
    }
    return best;
}

/// Managed Win32 HICON handle encapsulating DIB color pixels + 1bpp AND mask.
pub struct Win32HIcon {
    pub handle_id: usize,
    pub width: u32,
    pub height: u32,
    pub header: BitmapV5Header,
    pub color_bgra: []u8,
    pub and_mask: []u8,

    pub static fn fromRgbaIcon(allocator: std.mem.Allocator, handle_id: usize, icon: RgbaIcon): !Win32HIcon {
        const bgra = try icon.toBgra(allocator, false);
        errdefer { unsafe { allocator.free(bgra); } }
        const mask = try icon.buildWin32AndMask(allocator);
        return Win32HIcon {
            handle_id: handle_id,
            width: icon.width,
            height: icon.height,
            header: BitmapV5Header.forRgba32(icon.width, icon.height, true),
            color_bgra: bgra,
            and_mask: mask,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.color_bgra); }
        unsafe { allocator.free(_.and_mask); }
    }

    pub fn byteFootprint(): usize {
        return _.color_bgra.len + _.and_mask.len + 124;
    }
}

/// Taskbar geometry and DPI scaling utilities for Windows notification area.
pub struct TaskbarMetrics {
    pub edge: u32,
    pub dpi: u32,
    pub screen_width: u32,
    pub screen_height: u32,
    pub taskbar_thickness: u32,

    pub static fn standard1080p(dpi: u32): TaskbarMetrics {
        return TaskbarMetrics {
            edge: ABE_BOTTOM,
            dpi: if (dpi == 0) 96 else dpi,
            screen_width: 1920,
            screen_height: 1080,
            taskbar_thickness: 40,
        };
    }

    pub fn scaleFactor(): f64 {
        return @as(f64, @floatFromInt(_.dpi)) / 96.0;
    }

    pub fn smallIconSize(): u32 {
        return (16 * _.dpi + 48) / 96;
    }

    pub fn largeIconSize(): u32 {
        return (32 * _.dpi + 48) / 96;
    }

    pub fn computeTraySlotRect(slot_index: u32): Rect {
        const icon_px = _.smallIconSize() + 8;
        if (_.edge == ABE_BOTTOM) {
            const x_val = @as(f64, @floatFromInt(_.screen_width - (slot_index + 1) * icon_px - 80));
            const y_val = @as(f64, @floatFromInt(_.screen_height - _.taskbar_thickness));
            return Rect.init(x_val, y_val, icon_px, _.taskbar_thickness);
        }
        if (_.edge == ABE_TOP) {
            const x_val = @as(f64, @floatFromInt(_.screen_width - (slot_index + 1) * icon_px - 80));
            return Rect.init(x_val, 0.0, icon_px, _.taskbar_thickness);
        }
        if (_.edge == ABE_LEFT) {
            const y_val = @as(f64, @floatFromInt(_.screen_height - (slot_index + 1) * icon_px - 80));
            return Rect.init(0.0, y_val, _.taskbar_thickness, icon_px);
        }
        const x_val = @as(f64, @floatFromInt(_.screen_width - _.taskbar_thickness));
        const y_val = @as(f64, @floatFromInt(_.screen_height - (slot_index + 1) * icon_px - 80));
        return Rect.init(x_val, y_val, _.taskbar_thickness, icon_px);
    }

    /// Compute ideal popup menu anchor coordinate so the menu stays inside monitor bounds.
    pub fn computePopupAnchor(tray_rect: Rect, menu_w: u32, menu_h: u32): PhysicalPosition {
        let ax = tray_rect.position.x;
        let ay = tray_rect.position.y;
        const sw = @as(f64, @floatFromInt(_.screen_width));
        const sh = @as(f64, @floatFromInt(_.screen_height));
        const mw = @as(f64, @floatFromInt(menu_w));
        const mh = @as(f64, @floatFromInt(menu_h));

        if (ax + mw > sw) {
            ax = if (sw > mw) sw - mw else 0.0;
        }
        if (ay + mh > sh) {
            ay = if (tray_rect.position.y > mh) tray_rect.position.y - mh else 0.0;
        }
        return PhysicalPosition.init(ax, ay);
    }
}
