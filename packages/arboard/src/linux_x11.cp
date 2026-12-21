// arboard::platform::linux::x11 — X11 ICCCM/EWMH selection protocol, INCR transfers & URI-list codec (src/platform/linux/x11.rs)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { ArboardError, ImageData, LinuxClipboardKind, PrivacyFlags } from "./common.cp";

/// Well-known X11 clipboard atom identifiers & MIME target names.
pub const X11Atoms = struct {
    pub const CLIPBOARD = "CLIPBOARD";
    pub const PRIMARY = "PRIMARY";
    pub const SECONDARY = "SECONDARY";
    pub const TARGETS = "TARGETS";
    pub const TIMESTAMP = "TIMESTAMP";
    pub const INCR = "INCR";
    pub const UTF8_STRING = "UTF8_STRING";
    pub const STRING = "STRING";
    pub const TEXT_PLAIN_UTF8 = "text/plain;charset=utf-8";
    pub const TEXT_HTML = "text/html";
    pub const IMAGE_PNG = "image/png";
    pub const TEXT_URI_LIST = "text/uri-list";
    pub const GNOME_COPIED_FILES = "x-special/gnome-copied-files";
    pub const PASSWORD_MANAGER_HINT = "x-kde-passwordManagerHint";
};

/// Maximum single-property transfer size before switching to ICCCM `INCR` chunked transfer (256 KiB).
pub const X11_INCR_THRESHOLD_BYTES: usize = 262144;

/// Single MIME target payload held by an X11 selection owner.
pub struct X11TargetEntry {
    pub mime: []u8,
    pub payload: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.mime); }
        unsafe { allocator.free(_.payload); }
    }
}

/// Chunked ICCCM `INCR` transfer state for large clipboard payloads (e.g. high-res images).
pub struct X11IncrTransfer {
    pub total_bytes: usize,
    pub chunk_size: usize,
    pub offset: usize,
    pub completed: bool,

    pub static fn init(total_bytes: usize, chunk_size: usize): X11IncrTransfer {
        return .{
            .total_bytes = total_bytes,
            .chunk_size = if (chunk_size == 0) 65536 else chunk_size,
            .offset = 0,
            .completed = total_bytes == 0,
        };
    }

    pub fn nextChunkSlice(full_data: []const u8): ([]const u8)? {
        if (_.completed or _.offset >= full_data.len) return null;
        const end = if (_.offset + _.chunk_size < full_data.len) _.offset + _.chunk_size else full_data.len;
        return full_data[_.offset..end];
    }

    pub fn advance(*_, sent_bytes: usize) {
        _.offset += sent_bytes;
        if (_.offset >= _.total_bytes) {
            _.completed = true;
        }
    }

    pub fn remainingBytes(): usize {
        return if (_.offset <= _.total_bytes) _.total_bytes - _.offset else 0;
    }
}

/// Per-selection storage slot (`CLIPBOARD`, `PRIMARY`, or `SECONDARY`).
pub struct X11SelectionSlot {
    pub kind: LinuxClipboardKind,
    pub entries: std.ArrayList(X11TargetEntry),
    pub image: ImageData?,
    pub privacy: PrivacyFlags,
    pub timestamp: u64,

    pub static fn init(kind: LinuxClipboardKind): X11SelectionSlot {
        return .{
            .kind = kind,
            .entries = .empty,
            .image = null,
            .privacy = PrivacyFlags.none(),
            .timestamp = 0,
        };
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) _.entries.items[i].deinit(allocator);
        _.entries.clearRetainingCapacity();
        if (_.image != null) {
            _.image.?.deinit(allocator);
            _.image = null;
        }
        _.privacy = PrivacyFlags.none();
    }

    pub fn putTarget(*_, allocator: std.mem.Allocator, mime: []const u8, payload: []const u8): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].mime, mime)) {
                unsafe { allocator.free(_.entries.items[i].payload); }
                _.entries.items[i].payload = try unsafe { allocator.dupe(u8, payload) };
                return;
            }
        }
        const dm = try unsafe { allocator.dupe(u8, mime) };
        errdefer { unsafe { allocator.free(dm); } }
        const dp = try unsafe { allocator.dupe(u8, payload) };
        try _.entries.append(allocator, .{ .mime = dm, .payload = dp });
    }

    pub fn getTarget(mime: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.mime, mime)) return e.payload;
        }
        return null;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clear(allocator);
        _.entries.deinit(allocator);
    }
}

/// Complete X11 clipboard backend (`arboard::platform::linux::x11::Clipboard`).
pub struct X11Clipboard {
    pub clipboard_slot: X11SelectionSlot,
    pub primary_slot: X11SelectionSlot,
    pub secondary_slot: X11SelectionSlot,
    pub server_clock: u64,
    pub display_name: []u8,

    pub static fn init(allocator: std.mem.Allocator, display_name: []const u8): !X11Clipboard {
        return .{
            .clipboard_slot = X11SelectionSlot.init(.Clipboard),
            .primary_slot = X11SelectionSlot.init(.Primary),
            .secondary_slot = X11SelectionSlot.init(.Secondary),
            .server_clock = 1,
            .display_name = try unsafe { allocator.dupe(u8, display_name) },
        };
    }

    fn slotMut(*_, kind: LinuxClipboardKind): *X11SelectionSlot {
        return switch (kind) {
            .Clipboard => &_.clipboard_slot,
            .Primary => &_.primary_slot,
            .Secondary => &_.secondary_slot,
        };
    }

    pub fn setText(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind, text: []const u8, privacy: PrivacyFlags): !void {
        _.server_clock += 1;
        const ts = _.server_clock;
        let slot = _.slotMut(kind);
        slot.clear(allocator);
        try slot.putTarget(allocator, X11Atoms.UTF8_STRING, text);
        try slot.putTarget(allocator, X11Atoms.TEXT_PLAIN_UTF8, text);
        if (privacy.exclude_from_history) {
            try slot.putTarget(allocator, X11Atoms.PASSWORD_MANAGER_HINT, "secret");
        }
        slot.privacy = privacy;
        slot.timestamp = ts;
    }

    pub fn getText(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![]u8 {
        const slot = _.slotMut(kind);
        if (s := slot.getTarget(X11Atoms.UTF8_STRING)) return try unsafe { allocator.dupe(u8, s) };
        if (s := slot.getTarget(X11Atoms.TEXT_PLAIN_UTF8)) return try unsafe { allocator.dupe(u8, s) };
        if (s := slot.getTarget(X11Atoms.STRING)) return try unsafe { allocator.dupe(u8, s) };
        return ArboardError.ContentNotAvailable;
    }

    pub fn setHtml(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind, html: []const u8, alt_text: ([]const u8)?, privacy: PrivacyFlags): !void {
        _.server_clock += 1;
        const ts = _.server_clock;
        let slot = _.slotMut(kind);
        slot.clear(allocator);
        try slot.putTarget(allocator, X11Atoms.TEXT_HTML, html);
        if (alt := alt_text) {
            try slot.putTarget(allocator, X11Atoms.UTF8_STRING, alt);
            try slot.putTarget(allocator, X11Atoms.TEXT_PLAIN_UTF8, alt);
        }
        if (privacy.exclude_from_history) {
            try slot.putTarget(allocator, X11Atoms.PASSWORD_MANAGER_HINT, "secret");
        }
        slot.privacy = privacy;
        slot.timestamp = ts;
    }

    pub fn getHtml(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![]u8 {
        const slot = _.slotMut(kind);
        if (h := slot.getTarget(X11Atoms.TEXT_HTML)) return try unsafe { allocator.dupe(u8, h) };
        return ArboardError.ContentNotAvailable;
    }

    pub fn setImage(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind, img: ImageData, privacy: PrivacyFlags): !void {
        _.server_clock += 1;
        const ts = _.server_clock;
        let slot = _.slotMut(kind);
        slot.clear(allocator);
        slot.image = try img.clone(allocator);
        slot.privacy = privacy;
        slot.timestamp = ts;
    }

    pub fn getImage(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): !ImageData {
        const slot = _.slotMut(kind);
        if (img := slot.image) return try img.clone(allocator);
        return ArboardError.ContentNotAvailable;
    }

    pub fn setFileList(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind, paths: []const []const u8): !void {
        _.server_clock += 1;
        const ts = _.server_clock;
        let slot = _.slotMut(kind);
        slot.clear(allocator);
        const encoded = try encodeFileUriList(allocator, paths);
        defer { unsafe { allocator.free(encoded); } }
        try slot.putTarget(allocator, X11Atoms.TEXT_URI_LIST, encoded);
        slot.timestamp = ts;
    }

    pub fn getFileList(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind): ![][]u8 {
        const slot = _.slotMut(kind);
        const raw = slot.getTarget(X11Atoms.TEXT_URI_LIST) orelse return ArboardError.ContentNotAvailable;
        return try decodeFileUriList(allocator, raw);
    }

    pub fn clear(*_, allocator: std.mem.Allocator, kind: LinuxClipboardKind) {
        _.slotMut(kind).clear(allocator);
        _.server_clock += 1;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clipboard_slot.deinit(allocator);
        _.primary_slot.deinit(allocator);
        _.secondary_slot.deinit(allocator);
        unsafe { allocator.free(_.display_name); }
    }
}

/// Encode filesystem paths into RFC 2483 `text/uri-list` (`file:///path/to/file\r\n`).
pub fn encodeFileUriList(allocator: std.mem.Allocator, paths: []const []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (p of paths) {
        try out.appendSlice("file://");
        for (c of p) {
            if (c == ' ') {
                try out.appendSlice("%20");
            } else if (c == '%') {
                try out.appendSlice("%25");
            } else if (c == '#') {
                try out.appendSlice("%23");
            } else {
                try out.appendByte(c);
            }
        }
        try out.appendSlice("\r\n");
    }
    return try out.toOwnedSlice();
}

/// Decode an RFC 2483 `text/uri-list` payload into owned filesystem path strings.
pub fn decodeFileUriList(allocator: std.mem.Allocator, uri_list: []const u8): ![][]u8 {
    let paths: std.ArrayList([]u8) = .empty;
    errdefer {
        for (p of paths.items) unsafe { allocator.free(p); }
        paths.deinit(allocator);
    }
    let it = std.mem.splitScalar(u8, uri_list, '\n');
    while (raw_line := it.next()) {
        const line = std.mem.trim(u8, raw_line, " \t\r");
        if (line.len == 0 or line[0] == '#') continue;
        const body = if (std.mem.startsWith(u8, line, "file://")) line[7..] else line;
        let dec_buf = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < body.len) {
            if (body[i] == '%' and i + 2 < body.len) {
                const byte_val = std.fmt.parseInt(u8, body[i + 1 .. i + 3], 16) catch {
                    try dec_buf.appendByte(body[i]);
                    i += 1;
                    continue;
                };
                try dec_buf.appendByte(byte_val);
                i += 3;
            } else {
                try dec_buf.appendByte(body[i]);
                i += 1;
            }
        }
        try paths.append(allocator, try dec_buf.toOwnedSlice());
    }
    return try paths.toOwnedSlice(allocator);
}
