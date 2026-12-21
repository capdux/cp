// FileDialog and AsyncFileDialog builders (ported from crates.io/rfd@0.18.0/src/file_dialog.rs)
const std = @import("std");
import {
    RfdError,
    FileFilter,
    RawWindowHandle,
    DialogOperation,
    FileHandle,
} from "./common.cp";

pub struct FileDialogConfig {
    pub filters: std.ArrayList(FileFilter),
    pub starting_directory: ([]u8)?,
    pub file_name: ([]u8)?,
    pub title: ([]u8)?,
    pub parent: RawWindowHandle,
    pub can_create_directories: bool?,
    pub show_hidden_files: bool?,
    pub format_label: ([]u8)?,

    pub static fn init(): FileDialogConfig {
        return FileDialogConfig {
            filters: .empty,
            starting_directory: null,
            file_name: null,
            title: null,
            parent: RawWindowHandle.none(),
            can_create_directories: null,
            show_hidden_files: null,
            format_label: null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*f of _.filters.items) {
            f.deinit(allocator);
        }
        _.filters.deinit(allocator);
        if (d := _.starting_directory) {
            unsafe { allocator.free(d); }
            _.starting_directory = null;
        }
        if (n := _.file_name) {
            unsafe { allocator.free(n); }
            _.file_name = null;
        }
        if (t := _.title) {
            unsafe { allocator.free(t); }
            _.title = null;
        }
        if (fl := _.format_label) {
            unsafe { allocator.free(fl); }
            _.format_label = null;
        }
    }

    pub fn clone(allocator: std.mem.Allocator): !FileDialogConfig {
        let out = FileDialogConfig.init();
        errdefer out.deinit(allocator);
        for (f of _.filters.items) {
            try out.filters.append(allocator, try f.clone(allocator));
        }
        if (d := _.starting_directory) out.starting_directory = try unsafe { allocator.dupe(u8, d) };
        if (n := _.file_name) out.file_name = try unsafe { allocator.dupe(u8, n) };
        if (t := _.title) out.title = try unsafe { allocator.dupe(u8, t) };
        out.parent = _.parent;
        out.can_create_directories = _.can_create_directories;
        out.show_hidden_files = _.show_hidden_files;
        if (fl := _.format_label) out.format_label = try unsafe { allocator.dupe(u8, fl) };
        return out;
    }

    pub fn addFilter(*_, allocator: std.mem.Allocator, name: []const u8, extensions: []const []const u8): !void {
        try _.filters.append(allocator, try FileFilter.init(allocator, name, extensions));
    }

    pub fn setDirectory(*_, allocator: std.mem.Allocator, path: []const u8): !void {
        if (old := _.starting_directory) {
            unsafe { allocator.free(old); }
            _.starting_directory = null;
        }
        if (path.len > 0) {
            _.starting_directory = try unsafe { allocator.dupe(u8, path) };
        }
    }

    pub fn setFileName(*_, allocator: std.mem.Allocator, name: []const u8): !void {
        if (old := _.file_name) {
            unsafe { allocator.free(old); }
            _.file_name = null;
        }
        _.file_name = try unsafe { allocator.dupe(u8, name) };
    }

    pub fn setTitle(*_, allocator: std.mem.Allocator, title: []const u8): !void {
        if (old := _.title) {
            unsafe { allocator.free(old); }
            _.title = null;
        }
        _.title = try unsafe { allocator.dupe(u8, title) };
    }

    pub fn setParent(*_, parent: RawWindowHandle) {
        _.parent = parent;
    }

    pub fn setCanCreateDirectories(*_, can: bool) {
        _.can_create_directories = can;
    }

    pub fn setShowHiddenFiles(*_, show: bool) {
        _.show_hidden_files = show;
    }

    pub fn setFormatLabel(*_, allocator: std.mem.Allocator, label: []const u8): !void {
        if (old := _.format_label) {
            unsafe { allocator.free(old); }
            _.format_label = null;
        }
        _.format_label = try unsafe { allocator.dupe(u8, label) };
    }

    pub fn matchesAnyFilter(filename: []const u8): bool {
        if (_.filters.items.len == 0) return true;
        for (f of _.filters.items) {
            if (f.matchesFileName(filename)) return true;
        }
        return false;
    }

    /// Resolve default save path from starting_directory + file_name.
    pub fn resolveDefaultSavePath(allocator: std.mem.Allocator): ![]u8 {
        const dir = _.starting_directory orelse ".";
        const name = _.file_name orelse "untitled";
        if (dir.len > 0 and (dir[dir.len - 1] == '/' or dir[dir.len - 1] == '\\')) {
            return std.fmt.allocPrint(allocator, "{s}{s}", .{ dir, name });
        }
        return std.fmt.allocPrint(allocator, "{s}/{s}", .{ dir, name });
    }
}

/// Synchronous native FileDialog builder (`rfd::FileDialog`).
pub struct FileDialog {
    pub config: FileDialogConfig,

    pub static fn init(): FileDialog {
        return FileDialog { config: FileDialogConfig.init() };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.config.deinit(allocator);
    }

    pub fn addFilter(*_, allocator: std.mem.Allocator, name: []const u8, extensions: []const []const u8): !void {
        try _.config.addFilter(allocator, name, extensions);
    }

    pub fn setDirectory(*_, allocator: std.mem.Allocator, path: []const u8): !void {
        try _.config.setDirectory(allocator, path);
    }

    pub fn setFileName(*_, allocator: std.mem.Allocator, name: []const u8): !void {
        try _.config.setFileName(allocator, name);
    }

    pub fn setTitle(*_, allocator: std.mem.Allocator, title: []const u8): !void {
        try _.config.setTitle(allocator, title);
    }

    pub fn setParent(*_, parent: RawWindowHandle) {
        _.config.setParent(parent);
    }

    pub fn setCanCreateDirectories(*_, can: bool) {
        _.config.setCanCreateDirectories(can);
    }

    pub fn setShowHiddenFiles(*_, show: bool) {
        _.config.setShowHiddenFiles(show);
    }

    pub fn filterCount(): usize {
        return _.config.filters.items.len;
    }
}

/// Asynchronous native FileDialog builder (`rfd::AsyncFileDialog`).
pub struct AsyncFileDialog {
    pub config: FileDialogConfig,

    pub static fn init(): AsyncFileDialog {
        return AsyncFileDialog { config: FileDialogConfig.init() };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.config.deinit(allocator);
    }

    pub fn addFilter(*_, allocator: std.mem.Allocator, name: []const u8, extensions: []const []const u8): !void {
        try _.config.addFilter(allocator, name, extensions);
    }

    pub fn setDirectory(*_, allocator: std.mem.Allocator, path: []const u8): !void {
        try _.config.setDirectory(allocator, path);
    }

    pub fn setFileName(*_, allocator: std.mem.Allocator, name: []const u8): !void {
        try _.config.setFileName(allocator, name);
    }

    pub fn setTitle(*_, allocator: std.mem.Allocator, title: []const u8): !void {
        try _.config.setTitle(allocator, title);
    }

    pub fn setParent(*_, parent: RawWindowHandle) {
        _.config.setParent(parent);
    }

    pub fn setCanCreateDirectories(*_, can: bool) {
        _.config.setCanCreateDirectories(can);
    }

    pub fn setShowHiddenFiles(*_, show: bool) {
        _.config.setShowHiddenFiles(show);
    }

    pub fn filterCount(): usize {
        return _.config.filters.items.len;
    }
}
