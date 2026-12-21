// clipboard_win::raw — Low-level Windows clipboard state machine, lock guard & raw format I/O (src/raw.rs)
const std = @import("std");
import { FormatRegistry, FormatSlot, registerHtmlFormat } from "./formats.cp";
import { CfHtmlDocument, encodeCfHtml, parseCfHtml } from "./html.cp";
import { CF_DIB, CF_HDROP, CF_TEXT, CF_UNICODETEXT, ClipboardError, ClipboardOptions } from "./types.cp";
import { bmpToDib, decodeDropFiles, dibToBmp, encodeDropFiles, utf16LeBytesToUtf8, utf8ToUtf16LeBytes } from "./utils.cp";

/// Complete low-level Windows clipboard state backing `clipboard_win::raw`.
pub struct RawClipboard {
    pub is_open: bool = false,
    pub owner_window: usize = 0,
    pub seq_num: u32 = 0,
    pub slots: std.ArrayList(FormatSlot),
    pub formats: FormatRegistry,

    pub static fn init(): RawClipboard {
        return .{
            .is_open = false,
            .owner_window = 0,
            .seq_num = 0,
            .slots = .empty,
            .formats = FormatRegistry.init(),
        };
    }

    /// Open the clipboard for exclusive access (`OpenClipboard`).
    pub fn open(*_, owner_hwnd: usize): !void {
        if (_.is_open) return ClipboardError.AlreadyOpen;
        _.is_open = true;
        _.owner_window = owner_hwnd;
    }

    /// Open the clipboard with retry count (`open_clipboard_attempts`).
    pub fn openWithAttempts(*_, owner_hwnd: usize, attempts: u32): !void {
        let tried: u32 = 0;
        while (tried <= attempts) : (tried += 1) {
            if (!_.is_open) {
                _.is_open = true;
                _.owner_window = owner_hwnd;
                return;
            }
        }
        return ClipboardError.AccessDenied;
    }

    /// Close the clipboard (`CloseClipboard`).
    pub fn close(*_): !void {
        if (!_.is_open) return ClipboardError.NotOpen;
        _.is_open = false;
    }

    /// Empty all formats on the clipboard and increment the sequence number (`EmptyClipboard`).
    pub fn empty(*_, allocator: std.mem.Allocator): !void {
        if (!_.is_open) return ClipboardError.NotOpen;
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) _.slots.items[i].deinit(allocator);
        _.slots.clearRetainingCapacity();
        _.seq_num += 1;
    }

    /// Return the current clipboard sequence number (`GetClipboardSequenceNumber`).
    pub fn seqNum(): u32 {
        return _.seq_num;
    }

    /// Return the number of formats currently stored (`CountClipboardFormats`).
    pub fn countFormats(): usize {
        return _.slots.items.len;
    }

    /// Check whether a specific clipboard format is currently available (`IsClipboardFormatAvailable`).
    pub fn isFormatAvail(format_id: u32): bool {
        for (slot of _.slots.items) {
            if (slot.format_id == format_id) return true;
        }
        return false;
    }

    /// Return the byte size of a stored format (`raw::size`).
    pub fn size(format_id: u32): usize? {
        for (slot of _.slots.items) {
            if (slot.format_id == format_id) return slot.data.len;
        }
        return null;
    }

    /// Enumerate all available format IDs (`EnumClipboardFormats`).
    pub fn enumFormats(allocator: std.mem.Allocator): ![]u32 {
        let out = try unsafe { allocator.alloc(u32, _.slots.items.len) };
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            out[i] = _.slots.items[i].format_id;
        }
        return out;
    }

    /// Register a custom format name (`RegisterClipboardFormatW`).
    pub fn registerFormat(*_, allocator: std.mem.Allocator, name: []const u8): !u32 {
        return try _.formats.registerFormat(allocator, name);
    }

    /// Query format name (`GetClipboardFormatNameW`).
    pub fn formatName(format_id: u32): ([]const u8)? {
        return _.formats.formatName(format_id);
    }

    /// Store raw bytes for `format_id` (`SetClipboardData`).
    pub fn setBytes(*_, allocator: std.mem.Allocator, format_id: u32, data: []const u8, opts: ClipboardOptions): !void {
        if (!_.is_open) return ClipboardError.NotOpen;
        if (opts.clear_before_set) {
            try _.empty(allocator);
        } else {
            // Replace existing slot if same format_id
            let i: usize = 0;
            while (i < _.slots.items.len) : (i += 1) {
                if (_.slots.items[i].format_id == format_id) {
                    let old = _.slots.orderedRemove(i);
                    old.deinit(allocator);
                    break;
                }
            }
        }
        try _.slots.append(allocator, .{
            .format_id = format_id,
            .data = try unsafe { allocator.dupe(u8, data) },
        });
        _.seq_num += 1;
    }

    /// Retrieve raw bytes for `format_id` (`GetClipboardData`).
    pub fn getBytes(allocator: std.mem.Allocator, format_id: u32): ![]u8 {
        if (!_.is_open) return ClipboardError.NotOpen;
        for (slot of _.slots.items) {
            if (slot.format_id == format_id) {
                return try unsafe { allocator.dupe(u8, slot.data) };
            }
        }
        return ClipboardError.FormatNotAvailable;
    }

    /// Store a UTF-8 string as `CF_UNICODETEXT` (UTF-16LE NUL-terminated) and `CF_TEXT`.
    pub fn setString(*_, allocator: std.mem.Allocator, text: []const u8, opts: ClipboardOptions): !void {
        const wide = try utf8ToUtf16LeBytes(allocator, text);
        defer { unsafe { allocator.free(wide); } }
        try _.setBytes(allocator, CF_UNICODETEXT, wide, opts);
        let ansi = try unsafe { allocator.alloc(u8, text.len + 1) };
        defer { unsafe { allocator.free(ansi); } }
        @memcpy(ansi[0..text.len], text);
        ansi[text.len] = 0;
        try _.setBytes(allocator, CF_TEXT, ansi, ClipboardOptions.noClear());
    }

    /// Retrieve the clipboard text as UTF-8 from `CF_UNICODETEXT` (falling back to `CF_TEXT`).
    pub fn getString(allocator: std.mem.Allocator): ![]u8 {
        if (!_.is_open) return ClipboardError.NotOpen;
        if (_.isFormatAvail(CF_UNICODETEXT)) {
            const raw = try _.getBytes(allocator, CF_UNICODETEXT);
            defer { unsafe { allocator.free(raw); } }
            return try utf16LeBytesToUtf8(allocator, raw);
        }
        if (_.isFormatAvail(CF_TEXT)) {
            const raw = try _.getBytes(allocator, CF_TEXT);
            defer { unsafe { allocator.free(raw); } }
            let end = raw.len;
            if (nul := std.mem.indexOfScalar(u8, raw, 0)) end = nul;
            return try unsafe { allocator.dupe(u8, raw[0..end]) };
        }
        return ClipboardError.FormatNotAvailable;
    }

    /// Store a list of file paths as `CF_HDROP`.
    pub fn setFileList(*_, allocator: std.mem.Allocator, paths: []const []const u8, opts: ClipboardOptions): !void {
        const drop = try encodeDropFiles(allocator, paths);
        defer { unsafe { allocator.free(drop); } }
        try _.setBytes(allocator, CF_HDROP, drop, opts);
    }

    /// Retrieve file paths from `CF_HDROP`.
    pub fn getFileList(allocator: std.mem.Allocator): ![][]u8 {
        const raw = try _.getBytes(allocator, CF_HDROP);
        defer { unsafe { allocator.free(raw); } }
        return try decodeDropFiles(allocator, raw);
    }

    /// Store a `.bmp` buffer as `CF_DIB`.
    pub fn setBitmap(*_, allocator: std.mem.Allocator, bmp: []const u8, opts: ClipboardOptions): !void {
        const dib = try bmpToDib(allocator, bmp);
        defer { unsafe { allocator.free(dib); } }
        try _.setBytes(allocator, CF_DIB, dib, opts);
    }

    /// Retrieve `CF_DIB` wrapped as a standalone `.bmp` buffer.
    pub fn getBitmap(allocator: std.mem.Allocator): ![]u8 {
        const dib = try _.getBytes(allocator, CF_DIB);
        defer { unsafe { allocator.free(dib); } }
        return try dibToBmp(allocator, dib);
    }

    /// Store an HTML fragment in registered `"HTML Format"` (`CF_HTML`).
    pub fn setHtml(*_, allocator: std.mem.Allocator, fragment: []const u8, source_url: ([]const u8)?, opts: ClipboardOptions): !u32 {
        const html_id = try registerHtmlFormat(allocator, &_.formats);
        const encoded = try encodeCfHtml(allocator, fragment, source_url);
        defer { unsafe { allocator.free(encoded); } }
        try _.setBytes(allocator, html_id, encoded, opts);
        return html_id;
    }

    /// Retrieve and parse the `"HTML Format"` (`CF_HTML`) clipboard document.
    pub fn getHtml(*_, allocator: std.mem.Allocator): !CfHtmlDocument {
        const html_id = try registerHtmlFormat(allocator, &_.formats);
        const raw = try _.getBytes(allocator, html_id);
        defer { unsafe { allocator.free(raw); } }
        return try parseCfHtml(allocator, raw);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) _.slots.items[i].deinit(allocator);
        _.slots.deinit(allocator);
        _.formats.deinit(allocator);
    }
}
