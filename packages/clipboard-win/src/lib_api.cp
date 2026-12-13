// clipboard_win::lib_api — RAII Clipboard guard & ergonomic top-level helpers (src/lib.rs)
const std = @import("std");
import { CfHtmlDocument } from "./html.cp";
import { RawClipboard } from "./raw.cp";
import { ClipboardOptions } from "./types.cp";

/// RAII clipboard session guard mirroring `clipboard_win::Clipboard`.
/// Automatically closes the clipboard when `deinit()` is called.
pub struct Clipboard {
    pub raw: *RawClipboard,
    pub closed: bool,

    pub static fn new(raw: *RawClipboard): !Clipboard {
        try raw.open(0);
        return .{ .raw = raw, .closed = false };
    }

    pub static fn newAttempts(raw: *RawClipboard, attempts: u32): !Clipboard {
        try raw.openWithAttempts(0, attempts);
        return .{ .raw = raw, .closed = false };
    }

    pub fn empty(*_, allocator: std.mem.Allocator): !void {
        try _.raw.empty(allocator);
    }

    pub fn setString(*_, allocator: std.mem.Allocator, text: []const u8): !void {
        try _.raw.setString(allocator, text, ClipboardOptions.defaults());
    }

    pub fn getString(allocator: std.mem.Allocator): ![]u8 {
        return try _.raw.getString(allocator);
    }

    pub fn setBytes(*_, allocator: std.mem.Allocator, format_id: u32, data: []const u8): !void {
        try _.raw.setBytes(allocator, format_id, data, ClipboardOptions.defaults());
    }

    pub fn getBytes(allocator: std.mem.Allocator, format_id: u32): ![]u8 {
        return try _.raw.getBytes(allocator, format_id);
    }

    pub fn setFileList(*_, allocator: std.mem.Allocator, paths: []const []const u8): !void {
        try _.raw.setFileList(allocator, paths, ClipboardOptions.defaults());
    }

    pub fn getFileList(allocator: std.mem.Allocator): ![][]u8 {
        return try _.raw.getFileList(allocator);
    }

    pub fn setBitmap(*_, allocator: std.mem.Allocator, bmp: []const u8): !void {
        try _.raw.setBitmap(allocator, bmp, ClipboardOptions.defaults());
    }

    pub fn getBitmap(allocator: std.mem.Allocator): ![]u8 {
        return try _.raw.getBitmap(allocator);
    }

    pub fn setHtml(*_, allocator: std.mem.Allocator, fragment: []const u8, source_url: ([]const u8)?): !u32 {
        return try _.raw.setHtml(allocator, fragment, source_url, ClipboardOptions.defaults());
    }

    pub fn getHtml(allocator: std.mem.Allocator): !CfHtmlDocument {
        return try _.raw.getHtml(allocator);
    }

    pub fn deinit(*_) {
        if (!_.closed) {
            _.raw.close() catch {};
            _.closed = true;
        }
    }
}

/// Top-level helper mirroring `clipboard_win::set_clipboard_string`.
pub fn setClipboardString(allocator: std.mem.Allocator, raw: *RawClipboard, text: []const u8): !void {
    let clip = try Clipboard.new(raw);
    defer clip.deinit();
    try clip.setString(allocator, text);
}

/// Top-level helper mirroring `clipboard_win::get_clipboard_string`.
pub fn getClipboardString(allocator: std.mem.Allocator, raw: *RawClipboard): ![]u8 {
    let clip = try Clipboard.new(raw);
    defer clip.deinit();
    return try clip.getString(allocator);
}

/// Top-level helper mirroring `clipboard_win::empty`.
pub fn emptyClipboard(allocator: std.mem.Allocator, raw: *RawClipboard): !void {
    let clip = try Clipboard.new(raw);
    defer clip.deinit();
    try clip.empty(allocator);
}

/// Top-level helper: write multiple formats in a single clipboard lock session without clearing between them.
pub fn setMultipleFormats(
    allocator: std.mem.Allocator,
    raw: *RawClipboard,
    text: []const u8,
    html_fragment: []const u8,
    source_url: ([]const u8)?,
): !void {
    let clip = try Clipboard.new(raw);
    defer clip.deinit();
    try raw.empty(allocator);
    try raw.setString(allocator, text, ClipboardOptions.noClear());
    * = try raw.setHtml(allocator, html_fragment, source_url, ClipboardOptions.noClear());
}
