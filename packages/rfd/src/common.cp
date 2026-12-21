// rfd core types: RfdError, FileFilter, RawWindowHandle, MessageLevel/Buttons/Result, Oneshot, FileHandle
// Ported from crates.io/rfd@0.18.0 (lib.rs, file_handle/, oneshot.rs)
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub const RfdError = error{
    Cancelled,
    BackendUnavailable,
    InvalidPath,
    InvalidUri,
    InvalidFilter,
    IoError,
    DbusError,
    ComError,
    ChannelClosed,
    AlreadySent,
    UnsupportedOperation,
    OutOfMemory,
};

pub fn describeRfdError(err: RfdError): []const u8 {
    return switch (err) {
        .Cancelled => "Dialog was cancelled by the user.",
        .BackendUnavailable => "No native dialog backend is available in this environment.",
        .InvalidPath => "Supplied filesystem path is invalid.",
        .InvalidUri => "Malformed file:// URI returned by portal.",
        .InvalidFilter => "Invalid file extension filter specification.",
        .IoError => "I/O error while reading or writing selected file.",
        .DbusError => "D-Bus communication error with XDG Desktop Portal.",
        .ComError => "Windows COM Common Item Dialog invocation failed.",
        .ChannelClosed => "Oneshot dialog response channel was closed.",
        .AlreadySent => "Oneshot dialog response was already delivered.",
        .UnsupportedOperation => "Operation is not supported on the active backend.",
        .OutOfMemory => "Memory allocation failed.",
    };
}

pub enum RawWindowKind: u8 {
    None,
    Win32Hwnd,
    AppKitNsView,
    XlibWindow,
    XcbWindow,
    WaylandSurface,
    WebCanvas,
}

pub struct RawWindowHandle {
    pub kind: RawWindowKind,
    pub handle: usize,
    pub display_handle: usize,

    pub static fn none(): RawWindowHandle {
        return RawWindowHandle { kind: RawWindowKind.None, handle: 0, display_handle: 0 };
    }

    pub static fn win32(hwnd: usize): RawWindowHandle {
        return RawWindowHandle { kind: RawWindowKind.Win32Hwnd, handle: hwnd, display_handle: 0 };
    }

    pub static fn appKit(ns_view: usize): RawWindowHandle {
        return RawWindowHandle { kind: RawWindowKind.AppKitNsView, handle: ns_view, display_handle: 0 };
    }

    pub static fn x11(xid: usize, display: usize): RawWindowHandle {
        return RawWindowHandle { kind: RawWindowKind.XlibWindow, handle: xid, display_handle: display };
    }

    pub static fn wayland(surface: usize, display: usize): RawWindowHandle {
        return RawWindowHandle { kind: RawWindowKind.WaylandSurface, handle: surface, display_handle: display };
    }

    pub static fn web(canvas_id: usize): RawWindowHandle {
        return RawWindowHandle { kind: RawWindowKind.WebCanvas, handle: canvas_id, display_handle: 0 };
    }

    pub fn isPresent(): bool {
        return _.kind != RawWindowKind.None and _.handle != 0;
    }
}

/// File extension filter (e.g. name="Images", extensions=["png", "jpg"]).
pub struct FileFilter {
    pub name: []u8,
    pub extensions: std.ArrayList([]u8),

    pub static fn init(allocator: std.mem.Allocator, name: []const u8, extensions: []const []const u8): !FileFilter {
        const dup_name = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(dup_name); } }
        let exts = ManagedVec<[]u8>.init(allocator);
        errdefer {
            for (e of exts.items) unsafe { allocator.free(e); }
            exts.deinit();
        }
        for (ext of extensions) {
            const trimmed = std.mem.trimStart(u8, ext, ".");
            try exts.push(try unsafe { allocator.dupe(u8, trimmed) });
        }
        return FileFilter {
            name: dup_name,
            extensions: exts,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        for (e of _.extensions.items) {
            unsafe { allocator.free(e); }
        }
        _.extensions.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !FileFilter {
        const dup_name = try unsafe { allocator.dupe(u8, _.name) };
        errdefer { unsafe { allocator.free(dup_name); } }
        let exts = ManagedVec<[]u8>.init(allocator);
        errdefer {
            for (e of exts.items) unsafe { allocator.free(e); }
            exts.deinit();
        }
        for (e of _.extensions.items) {
            try exts.push(try unsafe { allocator.dupe(u8, e) });
        }
        return FileFilter { name: dup_name, extensions: exts };
    }

    /// Check whether a filename matches any extension in this filter (case-insensitive, supports '*').
    pub fn matchesFileName(filename: []const u8): bool {
        if (_.extensions.items.len == 0) return true;
        for (ext of _.extensions.items) {
            if (std.mem.eql(u8, ext, "*")) return true;
            if (filename.len > ext.len + 1) {
                const dot_pos = filename.len - ext.len - 1;
                if (filename[dot_pos] == '.') {
                    const tail = filename[dot_pos + 1 ..];
                    if (std.ascii.eqlIgnoreCase(tail, ext)) return true;
                }
            }
        }
        return false;
    }

    /// Format glob pattern list (e.g. "*.png;*.jpg").
    pub fn formatGlobList(allocator: std.mem.Allocator, sep: []const u8): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.extensions.items.len) : (i += 1) {
            if (i > 0) try out.appendSlice(sep);
            const ext = _.extensions.items[i];
            if (std.mem.eql(u8, ext, "*")) {
                try out.appendSlice("*");
            } else {
                try out.appendSlice("*.");
                try out.appendSlice(ext);
            }
        }
        return out.toOwnedSlice();
    }
}

pub enum DialogOperation: u8 {
    PickFile,
    PickFiles,
    PickFolder,
    PickFolders,
    SaveFile,
}

pub enum MessageLevel: u8 {
    Info,
    Warning,
    Error,
}

pub enum MessageButtonsKind: u8 {
    Ok,
    OkCancel,
    YesNo,
    YesNoCancel,
    OkCustom,
    OkCancelCustom,
    YesNoCancelCustom,
}

pub struct MessageButtons {
    pub kind: MessageButtonsKind,
    pub custom_ok_or_yes: ([]u8)?,
    pub custom_no: ([]u8)?,
    pub custom_cancel: ([]u8)?,

    pub static fn ok(): MessageButtons {
        return MessageButtons {
            kind: MessageButtonsKind.Ok,
            custom_ok_or_yes: null,
            custom_no: null,
            custom_cancel: null,
        };
    }

    pub static fn okCancel(): MessageButtons {
        return MessageButtons {
            kind: MessageButtonsKind.OkCancel,
            custom_ok_or_yes: null,
            custom_no: null,
            custom_cancel: null,
        };
    }

    pub static fn yesNo(): MessageButtons {
        return MessageButtons {
            kind: MessageButtonsKind.YesNo,
            custom_ok_or_yes: null,
            custom_no: null,
            custom_cancel: null,
        };
    }

    pub static fn yesNoCancel(): MessageButtons {
        return MessageButtons {
            kind: MessageButtonsKind.YesNoCancel,
            custom_ok_or_yes: null,
            custom_no: null,
            custom_cancel: null,
        };
    }

    pub static fn okCustom(allocator: std.mem.Allocator, ok_label: []const u8): !MessageButtons {
        return MessageButtons {
            kind: MessageButtonsKind.OkCustom,
            custom_ok_or_yes: try unsafe { allocator.dupe(u8, ok_label) },
            custom_no: null,
            custom_cancel: null,
        };
    }

    pub static fn okCancelCustom(allocator: std.mem.Allocator, ok_label: []const u8, cancel_label: []const u8): !MessageButtons {
        const ok_l = try unsafe { allocator.dupe(u8, ok_label) };
        errdefer { unsafe { allocator.free(ok_l); } }
        const can_l = try unsafe { allocator.dupe(u8, cancel_label) };
        return MessageButtons {
            kind: MessageButtonsKind.OkCancelCustom,
            custom_ok_or_yes: ok_l,
            custom_no: null,
            custom_cancel: can_l,
        };
    }

    pub static fn yesNoCancelCustom(
        allocator: std.mem.Allocator,
        yes_label: []const u8,
        no_label: []const u8,
        cancel_label: []const u8,
    ): !MessageButtons {
        const y_l = try unsafe { allocator.dupe(u8, yes_label) };
        errdefer { unsafe { allocator.free(y_l); } }
        const n_l = try unsafe { allocator.dupe(u8, no_label) };
        errdefer { unsafe { allocator.free(n_l); } }
        const c_l = try unsafe { allocator.dupe(u8, cancel_label) };
        return MessageButtons {
            kind: MessageButtonsKind.YesNoCancelCustom,
            custom_ok_or_yes: y_l,
            custom_no: n_l,
            custom_cancel: c_l,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.custom_ok_or_yes) {
            unsafe { allocator.free(s); }
            _.custom_ok_or_yes = null;
        }
        if (s := _.custom_no) {
            unsafe { allocator.free(s); }
            _.custom_no = null;
        }
        if (s := _.custom_cancel) {
            unsafe { allocator.free(s); }
            _.custom_cancel = null;
        }
    }

    pub fn clone(allocator: std.mem.Allocator): !MessageButtons {
        let a: ([]u8)? = null;
        let b: ([]u8)? = null;
        let c: ([]u8)? = null;
        if (s := _.custom_ok_or_yes) a = try unsafe { allocator.dupe(u8, s) };
        errdefer if (s := a) unsafe { allocator.free(s); }
        if (s := _.custom_no) b = try unsafe { allocator.dupe(u8, s) };
        errdefer if (s := b) unsafe { allocator.free(s); }
        if (s := _.custom_cancel) c = try unsafe { allocator.dupe(u8, s) };
        return MessageButtons {
            kind: _.kind,
            custom_ok_or_yes: a,
            custom_no: b,
            custom_cancel: c,
        };
    }

    pub fn primaryLabel(): []const u8 {
        if (s := _.custom_ok_or_yes) return s;
        return switch (_.kind) {
            .YesNo, .YesNoCancel, .YesNoCancelCustom => "Yes",
            else => "Ok",
        };
    }

    pub fn secondaryLabel(): ([]const u8)? {
        if (s := _.custom_no) return s;
        return switch (_.kind) {
            .YesNo, .YesNoCancel, .YesNoCancelCustom => "No",
            else => null,
        };
    }

    pub fn cancelLabel(): ([]const u8)? {
        if (s := _.custom_cancel) return s;
        return switch (_.kind) {
            .OkCancel, .YesNoCancel, .OkCancelCustom, .YesNoCancelCustom => "Cancel",
            else => null,
        };
    }
}

pub enum MessageDialogResultKind: u8 {
    Yes,
    No,
    Ok,
    Cancel,
    Custom,
}

pub struct MessageDialogResult {
    pub kind: MessageDialogResultKind,
    pub custom_label: ([]u8)?,

    pub static fn yes(): MessageDialogResult {
        return MessageDialogResult { kind: MessageDialogResultKind.Yes, custom_label: null };
    }

    pub static fn no(): MessageDialogResult {
        return MessageDialogResult { kind: MessageDialogResultKind.No, custom_label: null };
    }

    pub static fn ok(): MessageDialogResult {
        return MessageDialogResult { kind: MessageDialogResultKind.Ok, custom_label: null };
    }

    pub static fn cancel(): MessageDialogResult {
        return MessageDialogResult { kind: MessageDialogResultKind.Cancel, custom_label: null };
    }

    pub static fn custom(allocator: std.mem.Allocator, label: []const u8): !MessageDialogResult {
        return MessageDialogResult {
            kind: MessageDialogResultKind.Custom,
            custom_label: try unsafe { allocator.dupe(u8, label) },
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (s := _.custom_label) {
            unsafe { allocator.free(s); }
            _.custom_label = null;
        }
    }

    pub fn isAffirmative(): bool {
        return _.kind == MessageDialogResultKind.Yes or _.kind == MessageDialogResultKind.Ok;
    }

    pub fn displayName(): []const u8 {
        return switch (_.kind) {
            .Yes => "Yes",
            .No => "No",
            .Ok => "Ok",
            .Cancel => "Cancel",
            .Custom => _.custom_label orelse "Custom",
        };
    }
}

/// Cross-platform selected file handle (`rfd::FileHandle`).
pub struct FileHandle {
    pub path: []u8,
    pub file_name: []u8,
    pub in_memory_data: ([]u8)?,

    pub static fn fromPath(allocator: std.mem.Allocator, path: []const u8): !FileHandle {
        if (path.len == 0) return RfdError.InvalidPath;
        const dup_path = try unsafe { allocator.dupe(u8, path) };
        errdefer { unsafe { allocator.free(dup_path); } }
        const base = extractBaseName(path);
        const dup_name = try unsafe { allocator.dupe(u8, base) };
        return FileHandle {
            path: dup_path,
            file_name: dup_name,
            in_memory_data: null,
        };
    }

    pub static fn fromMemory(allocator: std.mem.Allocator, file_name: []const u8, data: []const u8): !FileHandle {
        const dup_path = try unsafe { allocator.dupe(u8, file_name) };
        errdefer { unsafe { allocator.free(dup_path); } }
        const dup_name = try unsafe { allocator.dupe(u8, extractBaseName(file_name)) };
        errdefer { unsafe { allocator.free(dup_name); } }
        const dup_data = try unsafe { allocator.dupe(u8, data) };
        return FileHandle {
            path: dup_path,
            file_name: dup_name,
            in_memory_data: dup_data,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.path); }
        unsafe { allocator.free(_.file_name); }
        if (d := _.in_memory_data) {
            unsafe { allocator.free(d); }
            _.in_memory_data = null;
        }
    }

    pub fn clone(allocator: std.mem.Allocator): !FileHandle {
        const p = try unsafe { allocator.dupe(u8, _.path) };
        errdefer { unsafe { allocator.free(p); } }
        const n = try unsafe { allocator.dupe(u8, _.file_name) };
        errdefer { unsafe { allocator.free(n); } }
        let d: ([]u8)? = null;
        if (mem := _.in_memory_data) {
            d = try unsafe { allocator.dupe(u8, mem) };
        }
        return FileHandle { path: p, file_name: n, in_memory_data: d };
    }

    pub fn getPath(): []const u8 {
        return _.path;
    }

    pub fn getFileName(): []const u8 {
        return _.file_name;
    }

    pub fn readBytes(allocator: std.mem.Allocator): ![]u8 {
        if (mem := _.in_memory_data) {
            return unsafe { allocator.dupe(u8, mem) };
        }
        return unsafe { allocator.dupe(u8, "") };
    }

    pub fn writeBytes(*_, allocator: std.mem.Allocator, data: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, data) };
        if (old := _.in_memory_data) {
            unsafe { allocator.free(old); }
        }
        _.in_memory_data = dup;
    }

    pub fn extension(): ([]const u8)? {
        let i: usize = _.file_name.len;
        while (i > 0) {
            i -= 1;
            if (_.file_name[i] == '.') {
                if (i == 0 or i + 1 >= _.file_name.len) return null;
                return _.file_name[i + 1 ..];
            }
        }
        return null;
    }
}

pub fn extractBaseName(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 and (path[end - 1] == '/' or path[end - 1] == '\\')) {
        end -= 1;
    }
    let i = end;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/' or path[i] == '\\') {
            return path[i + 1 .. end];
        }
    }
    return path[0..end];
}

/// Lightweight oneshot completion cell (`rfd/src/oneshot.rs`).
pub struct DialogOneshot {
    pub completed: bool,
    pub cancelled: bool,
    pub paths: std.ArrayList([]u8),

    pub static fn init(): DialogOneshot {
        return DialogOneshot {
            completed: false,
            cancelled: false,
            paths: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.paths.items) {
            unsafe { allocator.free(p); }
        }
        _.paths.deinit(allocator);
    }

    pub fn sendPaths(*_, allocator: std.mem.Allocator, items: []const []const u8): !void {
        if (_.completed) return RfdError.AlreadySent;
        for (item of items) {
            try _.paths.append(allocator, try unsafe { allocator.dupe(u8, item) });
        }
        _.completed = true;
    }

    pub fn sendCancel(*_): !void {
        if (_.completed) return RfdError.AlreadySent;
        _.cancelled = true;
        _.completed = true;
    }

    pub fn isReady(): bool {
        return _.completed;
    }

    pub fn resultCount(): usize {
        return _.paths.items.len;
    }
}
