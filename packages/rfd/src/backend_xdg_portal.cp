// XDG Desktop Portal backend (org.freedesktop.portal.FileChooser + WindowIdentifier + libdbus wire)
// Ported from crates.io/rfd@0.18.0/src/backend/xdg_desktop_portal/
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { RfdError, FileFilter, RawWindowHandle, RawWindowKind, DialogOperation } from "./common.cp";
import { FileDialogConfig } from "./file_dialog.cp";

pub const PORTAL_BUS_NAME: []const u8 = "org.freedesktop.portal.Desktop";
pub const PORTAL_OBJECT_PATH: []const u8 = "/org/freedesktop/portal/desktop";
pub const PORTAL_FILE_CHOOSER_IFACE: []const u8 = "org.freedesktop.portal.FileChooser";
pub const PORTAL_REQUEST_IFACE: []const u8 = "org.freedesktop.portal.Request";

pub const PORTAL_FILTER_TYPE_GLOB: u32 = 0;
pub const PORTAL_FILTER_TYPE_MIME: u32 = 1;

pub enum PortalResponseCode: u32 {
    Success = 0,
    Cancelled = 1,
    Other = 2,
}

pub fn parsePortalResponseCode(code: u32): PortalResponseCode {
    if (code == 0) return PortalResponseCode.Success;
    if (code == 1) return PortalResponseCode.Cancelled;
    return PortalResponseCode.Other;
}

/// Format XDG Portal parent window identifier (`x11:<hex>` or `wayland:<exported>`).
pub fn formatWindowIdentifier(allocator: std.mem.Allocator, parent: RawWindowHandle, wayland_exported: ([]const u8)?): ![]u8 {
    if (parent.kind == RawWindowKind.XlibWindow or parent.kind == RawWindowKind.XcbWindow) {
        return std.fmt.allocPrint(allocator, "x11:{x}", .{parent.handle});
    }
    if (parent.kind == RawWindowKind.WaylandSurface) {
        if (tok := wayland_exported) {
            return std.fmt.allocPrint(allocator, "wayland:{s}", .{tok});
        }
    }
    return unsafe { allocator.dupe(u8, "") };
}

/// Decode a `file://` URI returned by XDG Desktop Portal into a local filesystem path.
pub fn decodeFileUri(allocator: std.mem.Allocator, uri: []const u8): ![]u8 {
    if (!std.mem.startsWith(u8, uri, "file://")) {
        return RfdError.InvalidUri;
    }
    let rest = uri[7..];
    if (std.mem.startsWith(u8, rest, "localhost/")) {
        rest = rest[9..];
    }
    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < rest.len) {
        if (rest[i] == '%' and i + 2 < rest.len) {
            const hi = hexNibble(rest[i + 1]);
            const lo = hexNibble(rest[i + 2]);
            if (hi != null and lo != null) {
                const byte: u8 = (@as(u8, hi.?) << 4) | @as(u8, lo.?);
                try out.appendByte(byte);
                i += 3;
                continue;
            }
        }
        try out.appendByte(rest[i]);
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Percent-encode a local path into a `file://` URI.
pub fn encodeFileUri(allocator: std.mem.Allocator, path: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("file://");
    const hex_chars = "0123456789ABCDEF";
    for (b of path) {
        const unreserved = (b >= 'a' and b <= 'z') or
            (b >= 'A' and b <= 'Z') or
            (b >= '0' and b <= '9') or
            b == '/' or b == '-' or b == '_' or b == '.' or b == '~';
        if (unreserved) {
            try out.appendByte(b);
        } else {
            try out.appendByte('%');
            try out.appendByte(hex_chars[b >> 4]);
            try out.appendByte(hex_chars[b & 0x0F]);
        }
    }
    return out.toOwnedSlice();
}

fn hexNibble(ch: u8): u4? {
    if (ch >= '0' and ch <= '9') return @truncate(ch - '0');
    if (ch >= 'a' and ch <= 'f') return @truncate(ch - 'a' + 10);
    if (ch >= 'A' and ch <= 'F') return @truncate(ch - 'A' + 10);
    return null;
}

/// XDG Portal FileFilter rule `(u, s)` where `u=0` is glob pattern, `u=1` is MIME type.
pub struct PortalFilterRule {
    pub rule_type: u32,
    pub pattern: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.pattern); }
    }
}

/// XDG Portal filter group `(s, a(us))`.
pub struct PortalFilterGroup {
    pub label: []u8,
    pub rules: std.ArrayList(PortalFilterRule),

    pub static fn fromFileFilter(allocator: std.mem.Allocator, f: FileFilter): !PortalFilterGroup {
        const lbl = try unsafe { allocator.dupe(u8, f.name) };
        errdefer { unsafe { allocator.free(lbl); } }
        let rules = ManagedVec<PortalFilterRule>.init(allocator);
        errdefer {
            for (*r of rules.items) r.deinit(allocator);
            rules.deinit();
        }
        for (ext of f.extensions.items) {
            const pat = if (std.mem.eql(u8, ext, "*"))
                try unsafe { allocator.dupe(u8, "*") }
            else
                try std.fmt.allocPrint(allocator, "*.{s}", .{ext});
            try rules.push(PortalFilterRule {
                rule_type: PORTAL_FILTER_TYPE_GLOB,
                pattern: pat,
            });
        }
        return PortalFilterGroup { label: lbl, rules: rules };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.label); }
        for (*r of _.rules.items) {
            r.deinit(allocator);
        }
        _.rules.deinit(allocator);
    }
}

/// Full XDG Desktop Portal FileChooser request payload.
pub struct XdgPortalFileRequest {
    pub method: []const u8,
    pub parent_window: []u8,
    pub title: []u8,
    pub handle_token: []u8,
    pub multiple: bool,
    pub directory: bool,
    pub modal: bool,
    pub current_name: ([]u8)?,
    pub current_folder: ([]u8)?,
    pub filters: std.ArrayList(PortalFilterGroup),

    pub static fn fromConfig(
        allocator: std.mem.Allocator,
        op: DialogOperation,
        cfg: FileDialogConfig,
        token_seq: u64,
    ): !XdgPortalFileRequest {
        const method: []const u8 = if (op == DialogOperation.SaveFile) "SaveFile" else "OpenFile";
        const parent_str = try formatWindowIdentifier(allocator, cfg.parent, null);
        errdefer { unsafe { allocator.free(parent_str); } }
        const title_str = try unsafe { allocator.dupe(u8, cfg.title orelse (if (op == DialogOperation.SaveFile) "Save File" else "Open File")) };
        errdefer { unsafe { allocator.free(title_str); } }
        const tok = try std.fmt.allocPrint(allocator, "rfd_{d}", .{token_seq});
        errdefer { unsafe { allocator.free(tok); } }

        let cur_name: ([]u8)? = null;
        if (fn_str := cfg.file_name) cur_name = try unsafe { allocator.dupe(u8, fn_str) };
        errdefer if (s := cur_name) unsafe { allocator.free(s); }

        let cur_folder: ([]u8)? = null;
        if (dir_str := cfg.starting_directory) cur_folder = try unsafe { allocator.dupe(u8, dir_str) };
        errdefer if (s := cur_folder) unsafe { allocator.free(s); }

        let filters = ManagedVec<PortalFilterGroup>.init(allocator);
        errdefer {
            for (*g of filters.items) g.deinit(allocator);
            filters.deinit();
        }
        for (f of cfg.filters.items) {
            try filters.push(try PortalFilterGroup.fromFileFilter(allocator, f));
        }

        return XdgPortalFileRequest {
            method: method,
            parent_window: parent_str,
            title: title_str,
            handle_token: tok,
            multiple: op == DialogOperation.PickFiles or op == DialogOperation.PickFolders,
            directory: op == DialogOperation.PickFolder or op == DialogOperation.PickFolders,
            modal: cfg.parent.isPresent(),
            current_name: cur_name,
            current_folder: cur_folder,
            filters: filters,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.parent_window); }
        unsafe { allocator.free(_.title); }
        unsafe { allocator.free(_.handle_token); }
        if (s := _.current_name) unsafe { allocator.free(s); }
        if (s := _.current_folder) unsafe { allocator.free(s); }
        for (*g of _.filters.items) {
            g.deinit(allocator);
        }
        _.filters.deinit(allocator);
    }

    /// Build expected D-Bus Request object path (`/org/freedesktop/portal/desktop/request/<sender>/<token>`).
    pub fn buildRequestObjectPath(allocator: std.mem.Allocator, unique_sender: []const u8): ![]u8 {
        let sanitized = OwnedBytes.init(allocator);
        const trimmed = std.mem.trimStart(u8, unique_sender, ":");
        for (ch of trimmed) {
            try sanitized.appendByte(if (ch == '.') '_' else ch);
        }
        return std.fmt.allocPrint(
            allocator,
            "/org/freedesktop/portal/desktop/request/{s}/{s}",
            .{ sanitized.items, _.handle_token },
        );
    }
}
