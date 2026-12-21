// clipboard_win::html — Windows CF_HTML ("HTML Format") header parser & encoder (src/html.rs)
const std = @import("std");
import { ClipboardError } from "./types.cp";

/// Parsed Windows `CF_HTML` clipboard payload (`Version:0.9`, `StartHTML`, `EndHTML`, `StartFragment`, `EndFragment`).
pub struct CfHtmlDocument {
    pub version: []u8,
    pub start_html: usize,
    pub end_html: usize,
    pub start_fragment: usize,
    pub end_fragment: usize,
    pub source_url: ([]u8)?,
    pub raw_payload: []u8,

    /// Return the full HTML slice (`raw_payload[start_html..end_html]`).
    pub fn htmlSlice(): []const u8 {
        if (_.start_html <= _.end_html and _.end_html <= _.raw_payload.len) {
            return _.raw_payload[_.start_html.._.end_html];
        }
        return "";
    }

    /// Return the selected HTML fragment (`raw_payload[start_fragment..end_fragment]`).
    pub fn fragmentSlice(): []const u8 {
        if (_.start_fragment <= _.end_fragment and _.end_fragment <= _.raw_payload.len) {
            return _.raw_payload[_.start_fragment.._.end_fragment];
        }
        return "";
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.version); }
        if (u := _.source_url) unsafe { allocator.free(u); }
        unsafe { allocator.free(_.raw_payload); }
    }
}

fn parseHeaderOffset(line: []const u8, prefix: []const u8): usize? {
    if (!std.mem.startsWith(u8, line, prefix)) return null;
    const rest = std.mem.trim(u8, line[prefix.len..], " \t\r\n");
    return std.fmt.parseInt(usize, rest, 10) catch null;
}

/// Parse a Windows `CF_HTML` payload into a `CfHtmlDocument`.
pub fn parseCfHtml(allocator: std.mem.Allocator, payload: []const u8): !CfHtmlDocument {
    let version_opt: ([]u8)? = null;
    errdefer if (v := version_opt) unsafe { allocator.free(v); }
    let source_url_opt: ([]u8)? = null;
    errdefer if (u := source_url_opt) unsafe { allocator.free(u); }

    let start_html: usize? = null;
    let end_html: usize? = null;
    let start_frag: usize? = null;
    let end_frag: usize? = null;

    let it = std.mem.splitScalar(u8, payload, '\n');
    while (raw_line := it.next()) {
        const line = std.mem.trimEnd(u8, raw_line, "\r");
        if (line.len == 0 or line[0] == '<') break;

        if (std.mem.startsWith(u8, line, "Version:")) {
            if (v := version_opt) unsafe { allocator.free(v); }
            version_opt = try unsafe { allocator.dupe(u8, std.mem.trim(u8, line[8..], " \t")) };
        } else if (v := parseHeaderOffset(line, "StartHTML:")) {
            start_html = v;
        } else if (v := parseHeaderOffset(line, "EndHTML:")) {
            end_html = v;
        } else if (v := parseHeaderOffset(line, "StartFragment:")) {
            start_frag = v;
        } else if (v := parseHeaderOffset(line, "EndFragment:")) {
            end_frag = v;
        } else if (std.mem.startsWith(u8, line, "SourceURL:")) {
            if (u := source_url_opt) unsafe { allocator.free(u); }
            source_url_opt = try unsafe { allocator.dupe(u8, std.mem.trim(u8, line[10..], " \t")) };
        }
    }

    const sh = start_html orelse return ClipboardError.InvalidHtmlHeader;
    const eh = end_html orelse return ClipboardError.InvalidHtmlHeader;
    const sf = start_frag orelse return ClipboardError.InvalidHtmlHeader;
    const ef = end_frag orelse return ClipboardError.InvalidHtmlHeader;

    if (sh > eh or eh > payload.len or sf > ef or ef > payload.len) {
        return ClipboardError.InvalidHtmlHeader;
    }

    const ver = version_opt orelse try unsafe { allocator.dupe(u8, "0.9") };
    const raw_copy = try unsafe { allocator.dupe(u8, payload) };
    return .{
        .version = ver,
        .start_html = sh,
        .end_html = eh,
        .start_fragment = sf,
        .end_fragment = ef,
        .source_url = source_url_opt,
        .raw_payload = raw_copy,
    };
}

/// Encode an HTML fragment into a spec-compliant Windows `CF_HTML` clipboard payload
/// with exact 10-digit byte offsets (`Version:0.9`).
pub fn encodeCfHtml(allocator: std.mem.Allocator, fragment: []const u8, source_url: ([]const u8)?): ![]u8 {
    const prefix_html = "<html>\r\n<body>\r\n<!--StartFragment-->";
    const suffix_html = "<!--EndFragment-->\r\n</body>\r\n</html>";

    const url_line = if (u := source_url)
        try std.fmt.allocPrint(allocator, "SourceURL:{s}\r\n", .{u})
    else
        try unsafe { allocator.dupe(u8, "") };
    defer { unsafe { allocator.free(url_line); } }

    // Fixed-width 10-digit header template so byte offsets are deterministic
    const header_template_len: usize =
        "Version:0.9\r\n".len +
        "StartHTML:0000000000\r\n".len +
        "EndHTML:0000000000\r\n".len +
        "StartFragment:0000000000\r\n".len +
        "EndFragment:0000000000\r\n".len +
        url_line.len;

    const start_html = header_template_len;
    const start_fragment = start_html + prefix_html.len;
    const end_fragment = start_fragment + fragment.len;
    const end_html = end_fragment + suffix_html.len;

    return try std.fmt.allocPrint(
        allocator,
        "Version:0.9\r\nStartHTML:{d:0>10}\r\nEndHTML:{d:0>10}\r\nStartFragment:{d:0>10}\r\nEndFragment:{d:0>10}\r\n{s}{s}{s}{s}",
        .{ start_html, end_html, start_fragment, end_fragment, url_line, prefix_html, fragment, suffix_html },
    );
}
