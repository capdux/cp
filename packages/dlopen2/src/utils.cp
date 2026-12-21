// Platform library naming utilities and C-string helpers mirroring `dlopen2/src/utils.rs`.

const std = @import("std");
import { DlopenError } from "./err.cp";

pub const PLATFORM_FILE_PREFIX: []const u8 = if (@import("builtin").os.tag == .windows) "" else "lib";

pub const PLATFORM_FILE_EXTENSION: []const u8 = switch (@import("builtin").os.tag) {
    .macos, .ios => "dylib",
    .windows => "dll",
    else => "so",
};

/// Convert a core library name (e.g. `"m"`, `"z"`) into the platform-specific filename
/// (`"libm.so"` on Linux, `"libm.dylib"` on macOS, `"m.dll"` on Windows).
pub fn platformFileName(allocator: std.mem.Allocator, core_name: []const u8): ![]u8 {
    return std.fmt.allocPrint(
        allocator,
        "{s}{s}.{s}",
        .{ PLATFORM_FILE_PREFIX, core_name, PLATFORM_FILE_EXTENSION },
    );
}

/// Format a platform-specific library filename for an explicit target OS tag (`"linux"`, `"macos"`, `"windows"`).
pub fn platformFileNameForOs(allocator: std.mem.Allocator, os_name: []const u8, core_name: []const u8): ![]u8 {
    if (std.mem.eql(u8, os_name, "windows")) {
        return std.fmt.allocPrint(allocator, "{s}.dll", .{core_name});
    }
    if (std.mem.eql(u8, os_name, "macos") or std.mem.eql(u8, os_name, "ios")) {
        return std.fmt.allocPrint(allocator, "lib{s}.dylib", .{core_name});
    }
    return std.fmt.allocPrint(allocator, "lib{s}.so", .{core_name});
}

/// Format a versioned Unix SONAME like `lib<core>.so.<major>` (or `lib<core>.<major>.dylib` on macOS).
pub fn versionedLibraryName(allocator: std.mem.Allocator, core_name: []const u8, major_ver: u32): ![]u8 {
    const tag = @import("builtin").os.tag;
    if (tag == .windows) {
        return std.fmt.allocPrint(allocator, "{s}-{d}.dll", .{ core_name, major_ver });
    }
    if (tag == .macos or tag == .ios) {
        return std.fmt.allocPrint(allocator, "lib{s}.{d}.dylib", .{ core_name, major_ver });
    }
    return std.fmt.allocPrint(allocator, "lib{s}.so.{d}", .{ core_name, major_ver });
}

/// Return true if `s` contains an embedded NUL byte (`0x00`).
pub fn hasInteriorNul(s: []const u8): bool {
    return std.mem.indexOfScalar(u8, s, 0) != null;
}

/// Allocate a NUL-terminated copy of `s`, rejecting interior NUL bytes with `DlopenError.NullCharacter`.
pub fn toCStringAlloc(allocator: std.mem.Allocator, s: []const u8): ![:0]u8 {
    if (hasInteriorNul(s)) return DlopenError.NullCharacter;
    const buf = try unsafe { allocator.allocSentinel(u8, s.len, 0) };
    @memcpy(buf[0..s.len], s);
    return buf;
}

/// Validate a symbol name string is non-empty and free of NUL bytes.
pub fn validateSymbolName(name: []const u8): !void {
    if (name.len == 0) return DlopenError.SymbolGettingError;
    if (hasInteriorNul(name)) return DlopenError.NullCharacter;
}
