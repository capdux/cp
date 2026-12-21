// arboard::common — Error types, ImageData (RGBA8888), LinuxClipboardKind & WaitConfig (src/common.rs)
const std = @import("std");

/// Error set mirroring `arboard::Error`.
pub const ArboardError = error{
    /// Clipboard contents are empty or not in the requested format.
    ContentNotAvailable,
    /// Clipboard is not supported in this environment (e.g. headless without display).
    ClipboardNotSupported,
    /// Clipboard is currently locked by another process/window.
    ClipboardOccupied,
    /// Image or text encoding/decoding conversion failed.
    ConversionFailure,
    /// Platform-specific error.
    Unknown,
    /// Invalid image dimensions or buffer length mismatch.
    InvalidImageData,
    /// Memory allocation failed.
    OutOfMemory,
};

/// Human-readable description of an `ArboardError`.
pub fn describeArboardError(e: ArboardError): []const u8 {
    return switch (e) {
        ArboardError.ContentNotAvailable => "The clipboard contents were not available in the requested format or the clipboard is empty.",
        ArboardError.ClipboardNotSupported => "The native clipboard is not accessible due to limitations of the environment.",
        ArboardError.ClipboardOccupied => "The clipboard cannot be opened because another application holds it.",
        ArboardError.ConversionFailure => "The selected clipboard format could not be converted to the requested type.",
        ArboardError.Unknown => "An unknown error occurred while interacting with the system clipboard.",
        ArboardError.InvalidImageData => "Image buffer length does not match width * height * 4 RGBA bytes.",
        ArboardError.OutOfMemory => "Out of memory while allocating clipboard buffer.",
    };
}

/// Raw 32-bit RGBA8888 image stored on or retrieved from the OS clipboard (`arboard::ImageData`).
pub struct ImageData {
    pub width: usize,
    pub height: usize,
    pub bytes: []u8,

    /// Construct an `ImageData` by copying a validated RGBA8888 byte slice (`width * height * 4`).
    pub static fn fromRgba(allocator: std.mem.Allocator, width: usize, height: usize, rgba: []const u8): !ImageData {
        const expected = width * height * 4;
        if (width == 0 or height == 0 or rgba.len != expected) {
            return ArboardError.InvalidImageData;
        }
        return .{
            .width = width,
            .height = height,
            .bytes = try unsafe { allocator.dupe(u8, rgba) },
        };
    }

    /// Construct a solid-color RGBA8888 `ImageData`.
    pub static fn solid(allocator: std.mem.Allocator, width: usize, height: usize, r: u8, g: u8, b: u8, a: u8): !ImageData {
        if (width == 0 or height == 0) return ArboardError.InvalidImageData;
        const total = width * height * 4;
        let buf = try unsafe { allocator.alloc(u8, total) };
        let i: usize = 0;
        while (i < total) : (i += 4) {
            buf[i + 0] = r;
            buf[i + 1] = g;
            buf[i + 2] = b;
            buf[i + 3] = a;
        }
        return .{ .width = width, .height = height, .bytes = buf };
    }

    pub fn pixelCount(): usize {
        return _.width * _.height;
    }

    pub fn byteLen(): usize {
        return _.bytes.len;
    }

    pub fn pixelAt(x: usize, y: usize): ([4]u8)? {
        if (x >= _.width or y >= _.height) return null;
        const off = (y * _.width + x) * 4;
        return .{ _.bytes[off], _.bytes[off + 1], _.bytes[off + 2], _.bytes[off + 3] };
    }

    pub fn setPixelAt(*_, x: usize, y: usize, r: u8, g: u8, b: u8, a: u8): bool {
        if (x >= _.width or y >= _.height) return false;
        const off = (y * _.width + x) * 4;
        _.bytes[off + 0] = r;
        _.bytes[off + 1] = g;
        _.bytes[off + 2] = b;
        _.bytes[off + 3] = a;
        return true;
    }

    /// Convert RGBA8888 pixels to BGRA8888 byte order (for Win32 `CF_DIB` / `CF_DIBV5`).
    pub fn toBgra(allocator: std.mem.Allocator): ![]u8 {
        let out = try unsafe { allocator.alloc(u8, _.bytes.len) };
        let i: usize = 0;
        while (i + 3 < _.bytes.len) : (i += 4) {
            out[i + 0] = _.bytes[i + 2];
            out[i + 1] = _.bytes[i + 1];
            out[i + 2] = _.bytes[i + 0];
            out[i + 3] = _.bytes[i + 3];
        }
        return out;
    }

    /// Construct an `ImageData` from BGRA8888 pixels.
    pub static fn fromBgra(allocator: std.mem.Allocator, width: usize, height: usize, bgra: []const u8): !ImageData {
        const expected = width * height * 4;
        if (width == 0 or height == 0 or bgra.len != expected) return ArboardError.InvalidImageData;
        let out = try unsafe { allocator.alloc(u8, expected) };
        let i: usize = 0;
        while (i + 3 < expected) : (i += 4) {
            out[i + 0] = bgra[i + 2];
            out[i + 1] = bgra[i + 1];
            out[i + 2] = bgra[i + 0];
            out[i + 3] = bgra[i + 3];
        }
        return .{ .width = width, .height = height, .bytes = out };
    }

    pub fn clone(allocator: std.mem.Allocator): !ImageData {
        return .{
            .width = _.width,
            .height = _.height,
            .bytes = try unsafe { allocator.dupe(u8, _.bytes) },
        };
    }

    pub fn eql(other: ImageData): bool {
        if (_.width != other.width or _.height != other.height) return false;
        return std.mem.eql(u8, _.bytes, other.bytes);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.bytes); }
    }
}

/// Selection target on X11 / Wayland (`arboard::LinuxClipboardKind`).
pub const LinuxClipboardKind = enum {
    /// Standard Ctrl+C / Ctrl+V clipboard (`CLIPBOARD`).
    Clipboard,
    /// Middle-click highlight selection (`PRIMARY`).
    Primary,
    /// Legacy secondary selection (`SECONDARY`).
    Secondary,

    pub fn atomName(): []const u8 {
        return switch (_) {
            .Clipboard => "CLIPBOARD",
            .Primary => "PRIMARY",
            .Secondary => "SECONDARY",
        };
    }
};

/// Wait behavior for Linux clipboard ownership (`arboard::SetExtLinux::wait`).
pub const WaitConfig = enum {
    None,
    UntilReplaced,
    UntilTimeoutMs,

    pub fn label(): []const u8 {
        return switch (_) {
            .None => "none",
            .UntilReplaced => "until_replaced",
            .UntilTimeoutMs => "until_timeout",
        };
    }
};

/// Privacy / history exclusion flags shared across Windows, macOS, and Linux (`arboard` sensitive data support).
pub struct PrivacyFlags {
    pub exclude_from_history: bool = false,
    pub exclude_from_cloud: bool = false,
    pub exclude_from_monitoring: bool = false,

    pub static fn none(): PrivacyFlags {
        return .{};
    }

    pub static fn sensitive(): PrivacyFlags {
        return .{
            .exclude_from_history = true,
            .exclude_from_cloud = true,
            .exclude_from_monitoring = true,
        };
    }

    pub fn isSensitive(): bool {
        return _.exclude_from_history or _.exclude_from_cloud or _.exclude_from_monitoring;
    }
}
