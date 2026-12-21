// arboard::platform::linux::wayland — Wayland zwlr_data_control_v1 clipboard protocol (src/platform/linux/wayland.rs)
const std = @import("std");
import { ArboardError, ImageData, LinuxClipboardKind, PrivacyFlags } from "./common.cp";
import { decodeFileUriList, encodeFileUriList } from "./linux_x11.cp";

/// Standard Wayland data-control MIME types.
pub const WAYLAND_MIME_UTF8 = "text/plain;charset=utf-8";
pub const WAYLAND_MIME_PLAIN = "text/plain";
pub const WAYLAND_MIME_HTML = "text/html";
pub const WAYLAND_MIME_PNG = "image/png";
pub const WAYLAND_MIME_URI_LIST = "text/uri-list";
pub const WAYLAND_MIME_SECRET_HINT = "x-kde-passwordManagerHint";

/// Single MIME offer exposed by a Wayland `zwlr_data_control_offer_v1`.
pub struct WaylandMimeOffer {
    pub mime_type: []u8,
    pub data: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.mime_type); }
        unsafe { allocator.free(_.data); }
    }
}

/// Wayland seat selection state (`CLIPBOARD` or `PRIMARY` via `zwp_primary_selection_v1`).
pub struct WaylandSelection {
    pub offers: std.ArrayList(WaylandMimeOffer),
    pub image: ImageData?,
    pub privacy: PrivacyFlags,
    pub serial: u32,

    pub static fn init(): WaylandSelection {
        return .{
            .offers = .empty,
            .image = null,
            .privacy = PrivacyFlags.none(),
            .serial = 0,
        };
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.offers.items.len) : (i += 1) _.offers.items[i].deinit(allocator);
        _.offers.clearRetainingCapacity();
        if (_.image != null) {
            _.image.?.deinit(allocator);
            _.image = null;
        }
        _.privacy = PrivacyFlags.none();
    }

    pub fn addOffer(*_, allocator: std.mem.Allocator, mime: []const u8, data: []const u8): !void {
        const dm = try unsafe { allocator.dupe(u8, mime) };
        errdefer { unsafe { allocator.free(dm); } }
        const dd = try unsafe { allocator.dupe(u8, data) };
        try _.offers.append(allocator, .{ .mime_type = dm, .data = dd });
    }

    pub fn findOffer(mime: []const u8): ([]const u8)? {
        for (o of _.offers.items) {
            if (std.mem.eql(u8, o.mime_type, mime)) return o.data;
        }
        return null;
    }

    pub fn offerCount(): usize {
        return _.offers.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clear(allocator);
        _.offers.deinit(allocator);
    }
}

/// Wayland `wl-clipboard-rs` / `zwlr_data_control_v1` backend (`arboard::platform::linux::wayland`).
pub struct WaylandClipboard {
    pub wayland_display: []u8,
    pub clipboard_sel: WaylandSelection,
    pub primary_sel: WaylandSelection,
    pub next_serial: u32,

    pub static fn init(allocator: std.mem.Allocator, wayland_display: []const u8): !WaylandClipboard {
        return .{
            .wayland_display = try unsafe { allocator.dupe(u8, wayland_display) },
            .clipboard_sel = WaylandSelection.init(),
            .primary_sel = WaylandSelection.init(),
            .next_serial = 1,
        };
    }

    fn selMut(*_, kind: LinuxClipboardKind): !*WaylandSelection {
        return switch (kind) {
            .Clipboard => &_.clipboard_sel,
            .Primary => &_.primary_sel,
            .Secondary => ArboardError.ClipboardNotSupported,
        };
    }

    pub fn setText(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind, text: []const u8, privacy: PrivacyFlags): !void {
        const ser = _.next_serial;
        _.next_serial += 1;
        let sel = try _.selMut(kind);
        sel.clear(allocator);
        try sel.addOffer(allocator, WAYLAND_MIME_UTF8, text);
        try sel.addOffer(allocator, WAYLAND_MIME_PLAIN, text);
        if (privacy.exclude_from_history) {
            try sel.addOffer(allocator, WAYLAND_MIME_SECRET_HINT, "secret");
        }
        sel.privacy = privacy;
        sel.serial = ser;
    }

    pub fn getText(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![]u8 {
        const sel = try _.selMut(kind);
        if (s := sel.findOffer(WAYLAND_MIME_UTF8)) return try unsafe { allocator.dupe(u8, s) };
        if (s := sel.findOffer(WAYLAND_MIME_PLAIN)) return try unsafe { allocator.dupe(u8, s) };
        return ArboardError.ContentNotAvailable;
    }

    pub fn setHtml(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind, html: []const u8, alt_text: ([]const u8)?, privacy: PrivacyFlags): !void {
        const ser = _.next_serial;
        _.next_serial += 1;
        let sel = try _.selMut(kind);
        sel.clear(allocator);
        try sel.addOffer(allocator, WAYLAND_MIME_HTML, html);
        if (alt := alt_text) {
            try sel.addOffer(allocator, WAYLAND_MIME_UTF8, alt);
        }
        sel.privacy = privacy;
        sel.serial = ser;
    }

    pub fn getHtml(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![]u8 {
        const sel = try _.selMut(kind);
        if (h := sel.findOffer(WAYLAND_MIME_HTML)) return try unsafe { allocator.dupe(u8, h) };
        return ArboardError.ContentNotAvailable;
    }

    pub fn setImage(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind, img: ImageData, privacy: PrivacyFlags): !void {
        const ser = _.next_serial;
        _.next_serial += 1;
        let sel = try _.selMut(kind);
        sel.clear(allocator);
        sel.image = try img.clone(allocator);
        sel.privacy = privacy;
        sel.serial = ser;
    }

    pub fn getImage(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): !ImageData {
        const sel = try _.selMut(kind);
        if (img := sel.image) return try img.clone(allocator);
        return ArboardError.ContentNotAvailable;
    }

    pub fn setFileList(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind, paths: []const []const u8): !void {
        const ser = _.next_serial;
        _.next_serial += 1;
        let sel = try _.selMut(kind);
        sel.clear(allocator);
        const enc = try encodeFileUriList(allocator, paths);
        defer { unsafe { allocator.free(enc); } }
        try sel.addOffer(allocator, WAYLAND_MIME_URI_LIST, enc);
        sel.serial = ser;
    }

    pub fn getFileList(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![][]u8 {
        const sel = try _.selMut(kind);
        const raw = sel.findOffer(WAYLAND_MIME_URI_LIST) orelse return ArboardError.ContentNotAvailable;
        return try decodeFileUriList(allocator, raw);
    }

    pub fn clear(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): !void {
        let sel = try _.selMut(kind);
        sel.clear(allocator);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clipboard_sel.deinit(allocator);
        _.primary_sel.deinit(allocator);
        unsafe { allocator.free(_.wayland_display); }
    }
}
