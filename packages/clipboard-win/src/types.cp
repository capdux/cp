// clipboard_win::types — Standard Win32 CF_* format IDs, ErrorCode, and ClipboardOptions
const std = @import("std");

/// Standard Win32 predefined clipboard format identifiers (`<winuser.h>`).
pub const CF_TEXT: u32 = 1;
pub const CF_BITMAP: u32 = 2;
pub const CF_METAFILEPICT: u32 = 3;
pub const CF_SYLK: u32 = 4;
pub const CF_DIF: u32 = 5;
pub const CF_TIFF: u32 = 6;
pub const CF_OEMTEXT: u32 = 7;
pub const CF_DIB: u32 = 8;
pub const CF_PALETTE: u32 = 9;
pub const CF_PENDATA: u32 = 10;
pub const CF_RIFF: u32 = 11;
pub const CF_WAVE: u32 = 12;
pub const CF_UNICODETEXT: u32 = 13;
pub const CF_ENHMETAFILE: u32 = 14;
pub const CF_HDROP: u32 = 15;
pub const CF_LOCALE: u32 = 16;
pub const CF_DIBV5: u32 = 17;
pub const CF_OWNERDISPLAY: u32 = 0x0080;
pub const CF_DSPTEXT: u32 = 0x0081;
pub const CF_DSPBITMAP: u32 = 0x0082;
pub const CF_DSPMETAFILEPICT: u32 = 0x0083;
pub const CF_DSPENHMETAFILE: u32 = 0x008E;

/// First dynamic format ID returned by Win32 `RegisterClipboardFormatW`.
pub const REGISTERED_FORMAT_BASE: u32 = 0xC000;
pub const REGISTERED_FORMAT_MAX: u32 = 0xFFFF;

/// Win32 error codes commonly returned by clipboard APIs.
pub const ERROR_SUCCESS: u32 = 0;
pub const ERROR_ACCESS_DENIED: u32 = 5;
pub const ERROR_INVALID_HANDLE: u32 = 6;
pub const ERROR_NOT_ENOUGH_MEMORY: u32 = 8;
pub const ERROR_INVALID_DATA: u32 = 13;
pub const ERROR_INVALID_PARAMETER: u32 = 87;
pub const ERROR_INSUFFICIENT_BUFFER: u32 = 122;
pub const ERROR_CLIPBOARD_NOT_OPEN: u32 = 1418;

/// Error set for `clipboard-win` operations.
pub const ClipboardError = error{
    NotOpen,
    AlreadyOpen,
    AccessDenied,
    FormatNotAvailable,
    InvalidFormat,
    InvalidData,
    InvalidUtf8,
    InvalidUtf16,
    InvalidHtmlHeader,
    InvalidBitmapHeader,
    InvalidDropFiles,
    BufferTooSmall,
    MonitorShutdown,
    OutOfMemory,
};

/// Structured Win32 error code wrapper (`clipboard_win::ErrorCode`).
pub struct ErrorCode {
    pub raw_code: u32,

    pub static fn init(code: u32): ErrorCode {
        return .{ .raw_code = code };
    }

    pub static fn success(): ErrorCode {
        return .{ .raw_code = ERROR_SUCCESS };
    }

    pub fn isZero(): bool {
        return _.raw_code == 0;
    }

    pub fn describe(): []const u8 {
        return switch (_.raw_code) {
            ERROR_SUCCESS => "The operation completed successfully.",
            ERROR_ACCESS_DENIED => "Access is denied (clipboard locked by another window).",
            ERROR_INVALID_HANDLE => "The handle is invalid.",
            ERROR_NOT_ENOUGH_MEMORY => "Not enough memory resources are available.",
            ERROR_INVALID_DATA => "The clipboard data is invalid.",
            ERROR_INVALID_PARAMETER => "The parameter is incorrect.",
            ERROR_INSUFFICIENT_BUFFER => "The data area passed to a system call is too small.",
            ERROR_CLIPBOARD_NOT_OPEN => "Thread does not have a clipboard open.",
            else => "Unknown Win32 clipboard error.",
        };
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "OS Error {d}: {s}", .{ _.raw_code, _.describe() });
    }
}

/// Return the standard human-readable name for a predefined `CF_*` format ID.
pub fn standardFormatName(format_id: u32): ([]const u8)? {
    return switch (format_id) {
        CF_TEXT => "CF_TEXT",
        CF_BITMAP => "CF_BITMAP",
        CF_METAFILEPICT => "CF_METAFILEPICT",
        CF_SYLK => "CF_SYLK",
        CF_DIF => "CF_DIF",
        CF_TIFF => "CF_TIFF",
        CF_OEMTEXT => "CF_OEMTEXT",
        CF_DIB => "CF_DIB",
        CF_PALETTE => "CF_PALETTE",
        CF_PENDATA => "CF_PENDATA",
        CF_RIFF => "CF_RIFF",
        CF_WAVE => "CF_WAVE",
        CF_UNICODETEXT => "CF_UNICODETEXT",
        CF_ENHMETAFILE => "CF_ENHMETAFILE",
        CF_HDROP => "CF_HDROP",
        CF_LOCALE => "CF_LOCALE",
        CF_DIBV5 => "CF_DIBV5",
        else => null,
    };
}

/// Options controlling clipboard write behavior (`clipboard_win::options`).
pub struct ClipboardOptions {
    pub clear_before_set: bool = true,
    pub retry_attempts: u32 = 10,
    pub retry_delay_ms: u32 = 5,

    pub static fn defaults(): ClipboardOptions {
        return .{
            .clear_before_set = true,
            .retry_attempts = 10,
            .retry_delay_ms = 5,
        };
    }

    pub static fn noClear(): ClipboardOptions {
        return .{
            .clear_before_set = false,
            .retry_attempts = 10,
            .retry_delay_ms = 5,
        };
    }

    pub fn withRetries(attempts: u32, delay_ms: u32): ClipboardOptions {
        return .{
            .clear_before_set = _.clear_before_set,
            .retry_attempts = attempts,
            .retry_delay_ms = delay_ms,
        };
    }
}
