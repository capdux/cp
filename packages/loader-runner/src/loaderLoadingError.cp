const std = @import("std");

/// Error raised when a loader module cannot be loaded or does not export normal/pitch.
pub struct LoaderLoadingError {
    pub name: []const u8 = "LoaderRunnerError",
    pub msg: []const u8 = "",
    pub loader_path: []const u8 = "",

    pub static fn init(msg: []const u8, loader_path: []const u8): LoaderLoadingError {
        return LoaderLoadingError{
            name: "LoaderRunnerError",
            msg: msg,
            loader_path: loader_path,
        };
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): !([]u8) {
        return try std.fmt.allocPrint(allocator, "{s}: {s}", .{ _.name, _.msg });
    }
}
