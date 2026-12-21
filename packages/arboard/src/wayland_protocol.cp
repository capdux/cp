// arboard::wayland_protocol — Wayland zwlr_data_control_v1 seat negotiation & MIME classifier
const std = @import("std");

/// Wayland data-control protocol variant supported by the compositor.
pub const WaylandProtocolVariant = enum {
    ExtDataControlV1,
    WlrDataControlV1,
    CoreWlDataDevice,
    None,

    pub fn interfaceName(): []const u8 {
        return switch (_) {
            .ExtDataControlV1 => "ext_data_control_manager_v1",
            .WlrDataControlV1 => "zwlr_data_control_manager_v1",
            .CoreWlDataDevice => "wl_data_device_manager",
            .None => "none",
        };
    }

    pub fn supportsPrimarySelection(): bool {
        return _ == .ExtDataControlV1 or _ == .WlrDataControlV1;
    }
};

/// Wayland seat capability descriptor (`wl_seat`).
pub struct WaylandSeatInfo {
    pub seat_id: u32,
    pub name: []u8,
    pub protocol: WaylandProtocolVariant,
    pub protocol_version: u32,
    pub has_primary_selection: bool,

    pub static fn init(allocator: std.mem.Allocator, seat_id: u32, name: []const u8, proto: WaylandProtocolVariant, ver: u32): !WaylandSeatInfo {
        return .{
            .seat_id = seat_id,
            .name = try unsafe { allocator.dupe(u8, name) },
            .protocol = proto,
            .protocol_version = ver,
            .has_primary_selection = proto.supportsPrimarySelection() and ver >= 2,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
    }
}

/// Classify whether a MIME type string represents UTF-8 / plain text.
pub fn isWaylandTextMime(mime: []const u8): bool {
    return std.mem.eql(u8, mime, "text/plain;charset=utf-8") or
        std.mem.eql(u8, mime, "text/plain") or
        std.mem.eql(u8, mime, "UTF8_STRING") or
        std.mem.eql(u8, mime, "STRING");
}

/// Classify whether a MIME type string represents a raster image.
pub fn isWaylandImageMime(mime: []const u8): bool {
    return std.mem.startsWith(u8, mime, "image/");
}

/// Classify whether a MIME type string represents HTML markup.
pub fn isWaylandHtmlMime(mime: []const u8): bool {
    return std.mem.eql(u8, mime, "text/html") or std.mem.startsWith(u8, mime, "text/html;");
}

/// Choose the highest-priority text MIME from a Wayland offer list.
pub fn pickBestWaylandTextMime(offered: []const []const u8): ([]const u8)? {
    const order: [4][]const u8 = .{
        "text/plain;charset=utf-8",
        "UTF8_STRING",
        "text/plain",
        "STRING",
    };
    for (pref of order) {
        for (m of offered) {
            if (std.mem.eql(u8, m, pref)) return pref;
        }
    }
    return null;
}

/// Choose the highest-priority image MIME from a Wayland offer list (`image/png` preferred).
pub fn pickBestWaylandImageMime(offered: []const []const u8): ([]const u8)? {
    const order: [4][]const u8 = .{
        "image/png",
        "image/bmp",
        "image/tiff",
        "image/jpeg",
    };
    for (pref of order) {
        for (m of offered) {
            if (std.mem.eql(u8, m, pref)) return pref;
        }
    }
    return null;
}

/// Negotiate the best Wayland clipboard protocol from advertised compositor global interface names.
pub fn negotiateWaylandProtocol(globals: []const []const u8): WaylandProtocolVariant {
    for (g of globals) {
        if (std.mem.eql(u8, g, "ext_data_control_manager_v1")) return .ExtDataControlV1;
    }
    for (g of globals) {
        if (std.mem.eql(u8, g, "zwlr_data_control_manager_v1")) return .WlrDataControlV1;
    }
    for (g of globals) {
        if (std.mem.eql(u8, g, "wl_data_device_manager")) return .CoreWlDataDevice;
    }
    return .None;
}
