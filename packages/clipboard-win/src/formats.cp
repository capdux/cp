// clipboard_win::formats — Format descriptors & custom registered format table (src/formats.rs)
const std = @import("std");
import {
    CF_BITMAP,
    CF_DIB,
    CF_HDROP,
    CF_TEXT,
    CF_UNICODETEXT,
    ClipboardError,
    REGISTERED_FORMAT_BASE,
    REGISTERED_FORMAT_MAX,
    standardFormatName,
} from "./types.cp";

/// Built-in high-level clipboard format descriptor (`clipboard_win::formats`).
pub const FormatSpec = union(enum) {
    Unicode: void,
    RawData: u32,
    Bitmap: void,
    FileList: void,
    Html: u32,
    AnsiText: void,

    pub fn formatId(): u32 {
        return switch (_) {
            .Unicode => CF_UNICODETEXT,
            .RawData => |id| id,
            .Bitmap => CF_DIB,
            .FileList => CF_HDROP,
            .Html => |id| id,
            .AnsiText => CF_TEXT,
        };
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .Unicode => "Unicode(CF_UNICODETEXT)",
            .RawData => "RawData",
            .Bitmap => "Bitmap(CF_DIB)",
            .FileList => "FileList(CF_HDROP)",
            .Html => "Html(HTML Format)",
            .AnsiText => "AnsiText(CF_TEXT)",
        };
    }
};

/// Registered custom format entry (`RegisterClipboardFormatW`).
pub struct RegisteredFormatEntry {
    pub id: u32,
    pub name: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
    }
}

/// Process-local registry simulating Windows `RegisterClipboardFormatW` / `GetClipboardFormatNameW`.
pub struct FormatRegistry {
    pub entries: std.ArrayList(RegisteredFormatEntry),
    pub next_id: u32,

    pub static fn init(): FormatRegistry {
        return .{
            .entries = .empty,
            .next_id = REGISTERED_FORMAT_BASE,
        };
    }

    /// Register a custom format name (case-insensitive per Win32 spec) and return its format ID.
    pub fn registerFormat(*_, allocator: std.mem.Allocator, name: []const u8): !u32 {
        if (name.len == 0) return ClipboardError.InvalidFormat;
        for (entry of _.entries.items) {
            if (std.ascii.eqlIgnoreCase(entry.name, name)) {
                return entry.id;
            }
        }
        if (_.next_id > REGISTERED_FORMAT_MAX) return ClipboardError.InvalidFormat;
        const id = _.next_id;
        _.next_id += 1;
        try _.entries.append(allocator, .{
            .id = id,
            .name = try unsafe { allocator.dupe(u8, name) },
        });
        return id;
    }

    /// Look up the name of either a predefined `CF_*` format or a custom registered format.
    pub fn formatName(format_id: u32): ([]const u8)? {
        if (std_name := standardFormatName(format_id)) return std_name;
        for (entry of _.entries.items) {
            if (entry.id == format_id) return entry.name;
        }
        return null;
    }

    pub fn isRegistered(format_id: u32): bool {
        return _.formatName(format_id) != null;
    }

    pub fn registeredCount(): usize {
        return _.entries.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) _.entries.items[i].deinit(allocator);
        _.entries.deinit(allocator);
    }
}

/// Convenience helper: register `"HTML Format"` (`CF_HTML`) in a `FormatRegistry`.
pub fn registerHtmlFormat(allocator: std.mem.Allocator, reg: *FormatRegistry): !u32 {
    return try reg.registerFormat(allocator, "HTML Format");
}

/// Convenience helper: register `"Rich Text Format"` (`CF_RTF`) in a `FormatRegistry`.
pub fn registerRtfFormat(allocator: std.mem.Allocator, reg: *FormatRegistry): !u32 {
    return try reg.registerFormat(allocator, "Rich Text Format");
}

/// Convenience helper: register `"PNG"` format in a `FormatRegistry`.
pub fn registerPngFormat(allocator: std.mem.Allocator, reg: *FormatRegistry): !u32 {
    return try reg.registerFormat(allocator, "PNG");
}

/// Descriptor for a single format slot stored on the clipboard.
pub struct FormatSlot {
    pub format_id: u32,
    pub data: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.data); }
    }
}

/// Check if a format ID is a predefined Windows standard format (`< 0xC000`).
pub fn isStandardFormat(format_id: u32): bool {
    return format_id > 0 and format_id < REGISTERED_FORMAT_BASE;
}

/// Check if a format ID is a custom registered format (`0xC000..=0xFFFF`).
pub fn isCustomFormat(format_id: u32): bool {
    return format_id >= REGISTERED_FORMAT_BASE and format_id <= REGISTERED_FORMAT_MAX;
}
