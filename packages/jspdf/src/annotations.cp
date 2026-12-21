// Pure CP port of jsPDF 4.2.1 PDF annotations (URI link, GoTo internal link, Text, FreeText, Square, Circle, Highlight, etc.).
const std = @import("std");
import { Color, JsPdfError } from "./types.cp";
import { pdfEscape, appendF2, transformY } from "./utils.cp";

/// Supported PDF Annotation subtypes matching jsPDF annotations module.
pub enum AnnotationType {
    Link,
    Text,
    FreeText,
    Square,
    Circle,
    Highlight,
    Underline,
    StrikeOut,
    Stamp,
    Ink,

    pub fn pdfSubtype(): []const u8 {
        return switch (_) {
            .Link => "/Link",
            .Text => "/Text",
            .FreeText => "/FreeText",
            .Square => "/Square",
            .Circle => "/Circle",
            .Highlight => "/Highlight",
            .Underline => "/Underline",
            .StrikeOut => "/StrikeOut",
            .Stamp => "/Stamp",
            .Ink => "/Ink",
        };
    }
}

/// PDF Annotation record stored per page.
pub struct Annotation {
    page_number: usize,
    ann_type: AnnotationType,
    /// Bounding box in user units [x, y, w, h].
    x: f64,
    y: f64,
    w: f64,
    h: f64,
    /// Optional URI for external link annotations.
    url: []const u8 = "",
    /// Optional target 1-based page number for internal GoTo links.
    target_page: usize? = null,
    /// Optional vertical destination offset in user units for GoTo links.
    target_top: f64? = null,
    /// Optional title (popup header / author).
    title: []const u8 = "",
    /// Optional contents (note text / free text body).
    contents: []const u8 = "",
    /// Optional popup open state for Text annotations.
    open: bool = false,
    /// Optional border color.
    color: Color? = null,
    /// Border width in points (0 = no border).
    border_width: f64 = 0.0,
    /// Assigned PDF object number during serialization.
    object_number: u32 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        if (_.title.len > 0) unsafe { alloc.free(_.title); }
        if (_.contents.len > 0) unsafe { alloc.free(_.contents); }
    }
}

/// Options for creating a general annotation (`createAnnotation`).
pub struct AnnotationOptions {
    ann_type: AnnotationType = AnnotationType.Text,
    x: f64 = 0.0,
    y: f64 = 0.0,
    w: f64 = 10.0,
    h: f64 = 10.0,
    url: []const u8 = "",
    target_page: usize? = null,
    target_top: f64? = null,
    title: []const u8 = "",
    contents: []const u8 = "",
    open: bool = false,
    color: Color? = null,
    border_width: f64 = 0.0,
}

/// Registry storing all annotations across pages.
pub struct AnnotationRegistry {
    items: std.ArrayListUnmanaged(Annotation) = std.ArrayListUnmanaged(Annotation).empty,

    pub static fn init(): AnnotationRegistry {
        return .{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit(alloc);
            i += 1;
        }
        _.items.deinit(alloc);
    }

    pub fn add(*_, alloc: std.mem.Allocator, page_number: usize, opts: AnnotationOptions): !usize {
        const url_copy = if (opts.url.len > 0) try unsafe { alloc.dupe(u8, opts.url) } else "";
        errdefer if (url_copy.len > 0) unsafe { alloc.free(url_copy); }
        const title_copy = if (opts.title.len > 0) try unsafe { alloc.dupe(u8, opts.title) } else "";
        errdefer if (title_copy.len > 0) unsafe { alloc.free(title_copy); }
        const contents_copy = if (opts.contents.len > 0) try unsafe { alloc.dupe(u8, opts.contents) } else "";
        errdefer if (contents_copy.len > 0) unsafe { alloc.free(contents_copy); }

        const idx = _.items.items.len;
        try _.items.append(alloc, .{
            .page_number = page_number,
            .ann_type = opts.ann_type,
            .x = opts.x,
            .y = opts.y,
            .w = opts.w,
            .h = opts.h,
            .url = url_copy,
            .target_page = opts.target_page,
            .target_top = opts.target_top,
            .title = title_copy,
            .contents = contents_copy,
            .open = opts.open,
            .color = opts.color,
            .border_width = opts.border_width,
        });
        return idx;
    }

    /// Add a URI link annotation on `page_number`.
    pub fn addUriLink(
        *_,
        alloc: std.mem.Allocator,
        page_number: usize,
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        url: []const u8,
    ): !usize {
        return _.add(alloc, page_number, .{
            .ann_type = .Link,
            .x = x,
            .y = y,
            .w = w,
            .h = h,
            .url = url,
        });
    }

    /// Add an internal page GoTo link annotation on `page_number`.
    pub fn addPageLink(
        *_,
        alloc: std.mem.Allocator,
        page_number: usize,
        x: f64,
        y: f64,
        w: f64,
        h: f64,
        target_page: usize,
        target_top: f64?,
    ): !usize {
        return _.add(alloc, page_number, .{
            .ann_type = .Link,
            .x = x,
            .y = y,
            .w = w,
            .h = h,
            .target_page = target_page,
            .target_top = target_top,
        });
    }

    pub fn count(): usize {
        return _.items.items.len;
    }

    pub fn countForPage(page_number: usize): usize {
        let n: usize = 0;
        for (ann of _.items.items) {
            if (ann.page_number == page_number) n += 1;
        }
        return n;
    }
}

/// Serialize a single Annotation into a PDF Annotation Dictionary string.
pub fn serializeAnnotationDict(
    alloc: std.mem.Allocator,
    ann: Annotation,
    page_height_pt: f64,
    scale_factor: f64,
    page_object_numbers: []const u32,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    const x1 = ann.x * scale_factor;
    const y2 = transformY(ann.y, page_height_pt, scale_factor);
    const x2 = (ann.x + ann.w) * scale_factor;
    const y1 = transformY(ann.y + ann.h, page_height_pt, scale_factor);

    try out.appendSlice(alloc, "<< /Type /Annot /Subtype ");
    try out.appendSlice(alloc, ann.ann_type.pdfSubtype());
    try out.appendSlice(alloc, " /Rect [");
    try appendF2(alloc, &out, x1);
    try out.append(alloc, ' ');
    try appendF2(alloc, &out, y1);
    try out.append(alloc, ' ');
    try appendF2(alloc, &out, x2);
    try out.append(alloc, ' ');
    try appendF2(alloc, &out, y2);
    try out.append(alloc, ']');

    // Border array
    const bw_s = try std.fmt.allocPrint(alloc, " /Border [0 0 {d:.2}]", .{ann.border_width});
    defer { unsafe { alloc.free(bw_s); } }
    try out.appendSlice(alloc, bw_s);

    // Optional color
    if (col := ann.color) {
        const rgb = col.toRgbBytes();
        const cs = try std.fmt.allocPrint(alloc, " /C [{d:.3} {d:.3} {d:.3}]", .{
            @as(f64, @floatFromInt(rgb[0])) / 255.0,
            @as(f64, @floatFromInt(rgb[1])) / 255.0,
            @as(f64, @floatFromInt(rgb[2])) / 255.0,
        });
        defer { unsafe { alloc.free(cs); } }
        try out.appendSlice(alloc, cs);
    }

    if (ann.ann_type == .Link) {
        if (ann.url.len > 0) {
            const esc = try pdfEscape(alloc, ann.url);
            defer { unsafe { alloc.free(esc); } }
            try out.appendSlice(alloc, " /A << /S /URI /URI (");
            try out.appendSlice(alloc, esc);
            try out.appendSlice(alloc, ") >>");
        } else if (tp := ann.target_page) {
            if (tp >= 1 and tp <= page_object_numbers.len) {
                const target_obj = page_object_numbers[tp - 1];
                if (top := ann.target_top) {
                    const top_pt = transformY(top, page_height_pt, scale_factor);
                    const dest = try std.fmt.allocPrint(alloc, " /Dest [{d} 0 R /XYZ 0 {d:.2} null]", .{ target_obj, top_pt });
                    defer { unsafe { alloc.free(dest); } }
                    try out.appendSlice(alloc, dest);
                } else {
                    const dest = try std.fmt.allocPrint(alloc, " /Dest [{d} 0 R /Fit]", .{target_obj});
                    defer { unsafe { alloc.free(dest); } }
                    try out.appendSlice(alloc, dest);
                }
            }
        }
    } else {
        if (ann.title.len > 0) {
            const esc = try pdfEscape(alloc, ann.title);
            defer { unsafe { alloc.free(esc); } }
            try out.appendSlice(alloc, " /T (");
            try out.appendSlice(alloc, esc);
            try out.append(alloc, ')');
        }
        if (ann.contents.len > 0) {
            const esc = try pdfEscape(alloc, ann.contents);
            defer { unsafe { alloc.free(esc); } }
            try out.appendSlice(alloc, " /Contents (");
            try out.appendSlice(alloc, esc);
            try out.append(alloc, ')');
        }
        if (ann.ann_type == .Text) {
            try out.appendSlice(alloc, if (ann.open) " /Open true" else " /Open false");
        }
        if (ann.ann_type == .FreeText) {
            try out.appendSlice(alloc, " /DA (/F1 12 Tf 0 g)");
        }
    }

    try out.appendSlice(alloc, " >>");
    return out.toOwnedSlice(alloc);
}
