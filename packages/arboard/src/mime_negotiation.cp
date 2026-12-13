// arboard::mime_negotiation — Cross-platform MIME <-> macOS UTI <-> Win32 CF_* format translation table
const std = @import("std");

/// Cross-platform clipboard format mapping entry.
pub struct FormatMapping {
    pub mime: []const u8,
    pub osx_uti: []const u8,
    pub win_name: []const u8,
    pub x11_atom: []const u8,
    pub is_binary: bool,
}

/// Canonical cross-platform clipboard format equivalence table.
pub const FORMAT_EQUIVALENCE_TABLE: [10]FormatMapping = .{
    .{ .mime = "text/plain;charset=utf-8", .osx_uti = "public.utf8-plain-text", .win_name = "CF_UNICODETEXT", .x11_atom = "UTF8_STRING", .is_binary = false },
    .{ .mime = "text/plain", .osx_uti = "public.plain-text", .win_name = "CF_TEXT", .x11_atom = "STRING", .is_binary = false },
    .{ .mime = "text/html", .osx_uti = "public.html", .win_name = "HTML Format", .x11_atom = "text/html", .is_binary = false },
    .{ .mime = "text/rtf", .osx_uti = "public.rtf", .win_name = "Rich Text Format", .x11_atom = "text/rtf", .is_binary = false },
    .{ .mime = "text/uri-list", .osx_uti = "public.file-url", .win_name = "CF_HDROP", .x11_atom = "text/uri-list", .is_binary = false },
    .{ .mime = "image/png", .osx_uti = "public.png", .win_name = "PNG", .x11_atom = "image/png", .is_binary = true },
    .{ .mime = "image/tiff", .osx_uti = "public.tiff", .win_name = "CF_TIFF", .x11_atom = "image/tiff", .is_binary = true },
    .{ .mime = "image/bmp", .osx_uti = "com.microsoft.bmp", .win_name = "CF_DIBV5", .x11_atom = "image/bmp", .is_binary = true },
    .{ .mime = "image/jpeg", .osx_uti = "public.jpeg", .win_name = "JFIF", .x11_atom = "image/jpeg", .is_binary = true },
    .{ .mime = "application/json", .osx_uti = "public.json", .win_name = "application/json", .x11_atom = "application/json", .is_binary = false },
};

/// Translate a standard MIME type to its macOS Uniform Type Identifier (UTI).
pub fn mimeToOsxUti(mime: []const u8): ([]const u8)? {
    for (m of FORMAT_EQUIVALENCE_TABLE) {
        if (std.mem.eql(u8, m.mime, mime)) return m.osx_uti;
    }
    return null;
}

/// Translate a macOS UTI to its standard MIME type.
pub fn osxUtiToMime(uti: []const u8): ([]const u8)? {
    for (m of FORMAT_EQUIVALENCE_TABLE) {
        if (std.mem.eql(u8, m.osx_uti, uti)) return m.mime;
    }
    return null;
}

/// Translate a standard MIME type to its Windows clipboard format name.
pub fn mimeToWinFormatName(mime: []const u8): ([]const u8)? {
    for (m of FORMAT_EQUIVALENCE_TABLE) {
        if (std.mem.eql(u8, m.mime, mime)) return m.win_name;
    }
    return null;
}

/// Translate a Windows clipboard format name to its standard MIME type.
pub fn winFormatNameToMime(win_name: []const u8): ([]const u8)? {
    for (m of FORMAT_EQUIVALENCE_TABLE) {
        if (std.mem.eql(u8, m.win_name, win_name)) return m.mime;
    }
    return null;
}

/// Translate a MIME type to its X11 atom target name.
pub fn mimeToX11Atom(mime: []const u8): ([]const u8)? {
    for (m of FORMAT_EQUIVALENCE_TABLE) {
        if (std.mem.eql(u8, m.mime, mime)) return m.x11_atom;
    }
    return null;
}

/// Check if a MIME type carries binary payload data.
pub fn isBinaryClipboardMime(mime: []const u8): bool {
    for (m of FORMAT_EQUIVALENCE_TABLE) {
        if (std.mem.eql(u8, m.mime, mime)) return m.is_binary;
    }
    return !std.mem.startsWith(u8, mime, "text/");
}

/// Parsed MIME type components (`type/subtype; param=val`).
pub struct ParsedMime {
    pub main_type: []const u8,
    pub sub_type: []const u8,
    pub params: ([]const u8)?,

    pub static fn parse(raw: []const u8): ParsedMime? {
        const trimmed = std.mem.trim(u8, raw, " \t");
        const semi = std.mem.indexOfScalar(u8, trimmed, ';');
        const essence = if (si := semi) std.mem.trim(u8, trimmed[0..si], " \t") else trimmed;
        const params_opt: ([]const u8)? = if (si := semi) std.mem.trim(u8, trimmed[si + 1 ..], " \t") else null;

        const slash = std.mem.indexOfScalar(u8, essence, '/') orelse return null;
        const mt = essence[0..slash];
        const st = essence[slash + 1 ..];
        if (mt.len == 0 or st.len == 0) return null;
        return .{ .main_type = mt, .sub_type = st, .params = params_opt };
    }

    pub fn isText(): bool {
        return std.mem.eql(u8, _.main_type, "text");
    }

    pub fn isImage(): bool {
        return std.mem.eql(u8, _.main_type, "image");
    }
}

/// Negotiate the first common MIME type accepted by both `offered` (source) and `preferred` (sink).
pub fn negotiateCommonMime(offered: []const []const u8, preferred: []const []const u8): ([]const u8)? {
    for (pref of preferred) {
        for (off of offered) {
            if (std.mem.eql(u8, off, pref)) return pref;
        }
    }
    return null;
}
