// Pure CP port of jsPDF 4.2.1 core JsPDF document builder, PDF object/xref/trailer serializer, page tree, text, VFS, and output.
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import { compressZlib } from "cap:deflate";
import { encodeAlloc, Base64Variant } from "cap:base64";
import {
    JsPdfError,
    JsPdfOptions,
    PdfVersion,
    Unit,
    Orientation,
    PageFormat,
    PageSizeSpec,
    Color,
    Matrix,
    GState,
    LineCapStyle,
    LineJoinStyle,
    PaintStyle,
    TextAlign,
    TextBaseline,
    TextOptions,
    TextRenderingMode,
    DocumentProperties,
    DisplayMode,
    ZoomMode,
    LayoutMode,
    PageMode,
    ViewerPreferences,
    OutputFormat,
    Point2D,
} from "./types.cp";
import {
    pdfEscape,
    appendF2,
    appendF3,
    appendF5,
    transformY,
    generateFileIdHex,
    escapeXml,
    unixSecondsToPdfDate,
} from "./utils.cp";
import { PdfSecurity } from "./encryption.cp";
import { FontRegistry, FontEncoding, PdfFont } from "./font.cp";
import { GraphicsWriter, FormXObject } from "./graphics.cp";
import {
    ImageResource,
    ImageProperties,
    prepareImageResource,
    getImageProperties,
    decodeImageDataUri,
    encodeDataUri,
} from "./images.cp";
import {
    AnnotationRegistry,
    AnnotationOptions,
    AnnotationType,
    serializeAnnotationDict,
} from "./annotations.cp";
import {
    AcroFormRegistry,
    AcroFormField,
    buildCheckBoxAppearanceOn,
    buildCheckBoxAppearanceOff,
    buildPushButtonAppearance,
    buildTextFieldAppearance,
} from "./acroform.cp";
import { Outline } from "./outline.cp";

/// Individual PDF page buffer and dimensions.
pub struct PdfPage {
    width_pt: f64,
    height_pt: f64,
    content: OwnedBytes,
    page_object_number: u32 = 0,
    content_object_number: u32 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.content.deinit();
    }

    pub fn widthInUnit(scale_factor: f64): f64 {
        return _.width_pt / scale_factor;
    }

    pub fn heightInUnit(scale_factor: f64): f64 {
        return _.height_pt / scale_factor;
    }
}

/// Virtual File System entry (matching jsPDF `addFileToVFS` / `getFileFromVFS`).
pub struct VfsEntry {
    filename: []u8,
    content: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.filename.len > 0) unsafe { alloc.free(_.filename); }
        if (_.content.len > 0) unsafe { alloc.free(_.content); }
    }
}

/// Registered ExtGState entry for `/Resources /ExtGState`.
pub struct RegisteredGState {
    id: []u8,
    state: GState,
    object_number: u32 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
    }
}

/// Low-level PDF binary builder tracking object offsets for xref generation.
pub struct PdfObjectWriter {
    buf: OwnedBytes? = null,
    offsets: ManagedVec<usize>? = null,
    object_count: u32 = 0,

    pub static fn init(): PdfObjectWriter {
        return .{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.buf != null) {
            _.buf.?.deinit();
            _.buf = null;
        }
        if (_.offsets != null) {
            _.offsets.?.deinit();
            _.offsets = null;
        }
    }

    fn ensureInit(*_, alloc: std.mem.Allocator) {
        if (_.buf == null) {
            _.buf = OwnedBytes.init(alloc);
        }
        if (_.offsets == null) {
            _.offsets = ManagedVec<usize>.init(alloc);
        }
    }

    /// Write PDF header `%PDF-1.x` and binary comment line.
    pub fn writeHeader(*_, alloc: std.mem.Allocator, version: PdfVersion): !void {
        _.ensureInit(alloc);
        try _.buf.?.appendSlice("%PDF-");
        try _.buf.?.appendSlice(version.asString());
        try _.buf.?.appendByte('\n');
        // 4 high-bit bytes mark file as binary per PDF Reference 1.4 §3.4.1
        try _.buf.?.appendSlice("\x25\xe2\xe3\xcf\xd3\n");
    }

    /// Reserve and begin a new numbered indirect object (`N 0 obj\n`), returning its 1-based object number.
    pub fn beginObject(*_, alloc: std.mem.Allocator): !u32 {
        _.ensureInit(alloc);
        _.object_count += 1;
        const obj_num = _.object_count;
        try _.offsets.?.push(_.buf.?.items.len);
        const hdr = try std.fmt.allocPrint(alloc, "{d} 0 obj\n", .{obj_num});
        defer { unsafe { alloc.free(hdr); } }
        try _.buf.?.appendSlice(hdr);
        return obj_num;
    }

    /// Write a pre-assigned object number header at its exact slot (for forward-referenced objects).
    pub fn beginFixedObject(*_, alloc: std.mem.Allocator, obj_num: u32): !void {
        _.ensureInit(alloc);
        while (_.offsets.?.items.len < obj_num) {
            try _.offsets.?.push(0);
        }
        if (obj_num > _.object_count) {
            _.object_count = obj_num;
        }
        _.offsets.?.items[obj_num - 1] = _.buf.?.items.len;
        const hdr = try std.fmt.allocPrint(alloc, "{d} 0 obj\n", .{obj_num});
        defer { unsafe { alloc.free(hdr); } }
        try _.buf.?.appendSlice(hdr);
    }

    pub fn writeRaw(*_, alloc: std.mem.Allocator, data: []const u8): !void {
        _.ensureInit(alloc);
        try _.buf.?.appendSlice(data);
    }

    pub fn endObject(*_, alloc: std.mem.Allocator): !void {
        _.ensureInit(alloc);
        try _.buf.?.appendSlice("\nendobj\n");
    }

    /// Emit xref table, trailer, startxref, and `%%EOF`.
    pub fn writeXrefAndTrailer(
        *_,
        alloc: std.mem.Allocator,
        root_obj: u32,
        info_obj: u32,
        encrypt_obj: u32?,
        file_id_hex: []const u8,
    ): !void {
        _.ensureInit(alloc);
        const xref_offset = _.buf.?.items.len;
        const total_entries = _.object_count + 1;
        const xref_hdr = try std.fmt.allocPrint(alloc, "xref\n0 {d}\n0000000000 65535 f \n", .{total_entries});
        defer { unsafe { alloc.free(xref_hdr); } }
        try _.buf.?.appendSlice(xref_hdr);

        let i: usize = 0;
        while (i < _.object_count) {
            const off = if (i < _.offsets.?.items.len) _.offsets.?.items[i] else 0;
            const entry = try std.fmt.allocPrint(alloc, "{d:0>10} 00000 n \n", .{off});
            defer { unsafe { alloc.free(entry); } }
            try _.buf.?.appendSlice(entry);
            i += 1;
        }

        try _.buf.?.appendSlice("trailer\n<<\n");
        const size_s = try std.fmt.allocPrint(alloc, "/Size {d}\n/Root {d} 0 R\n/Info {d} 0 R\n", .{
            total_entries, root_obj, info_obj,
        });
        defer { unsafe { alloc.free(size_s); } }
        try _.buf.?.appendSlice(size_s);

        if (enc := encrypt_obj) {
            const enc_s = try std.fmt.allocPrint(alloc, "/Encrypt {d} 0 R\n", .{enc});
            defer { unsafe { alloc.free(enc_s); } }
            try _.buf.?.appendSlice(enc_s);
        }

        const id_s = try std.fmt.allocPrint(alloc, "/ID [ <{s}> <{s}> ]\n>>\nstartxref\n{d}\n%%EOF\n", .{
            file_id_hex, file_id_hex, xref_offset,
        });
        defer { unsafe { alloc.free(id_s); } }
        try _.buf.?.appendSlice(id_s);
    }
}

/// Core jsPDF Document Builder (1:1 port of `jsPDF` class).
pub struct JsPDF {
    alloc: std.mem.Allocator,
    pdf_version: PdfVersion = PdfVersion.V1_3,
    unit: Unit = Unit.Mm,
    orientation: Orientation = Orientation.Portrait,
    default_format: PageSizeSpec = PageSizeSpec.standard(PageFormat.A4),
    scale_factor: f64 = 72.0 / 25.4,
    user_unit: f64 = 1.0,
    compress: bool = false,
    precision: u8 = 2,
    put_only_used_fonts: bool = true,
    line_height_factor: f64 = 1.15,
    r2l: bool = false,
    advanced_api_mode: bool = false,

    pages: ManagedVec<PdfPage>,
    current_page: usize = 1, // 1-based page index

    fonts: FontRegistry,
    graphics: GraphicsWriter = GraphicsWriter.init(841.89, 72.0 / 25.4),
    images: ManagedVec<ImageResource>,
    gstates: ManagedVec<RegisteredGState>,
    form_xobjects: ManagedVec<FormXObject>,
    annotations: AnnotationRegistry = AnnotationRegistry.init(),
    acroform: AcroFormRegistry = AcroFormRegistry.init(),
    outline: Outline = Outline.init(),
    vfs: ManagedVec<VfsEntry>,

    properties: DocumentProperties = DocumentProperties{},
    display_mode: DisplayMode = DisplayMode{},
    viewer_prefs: ViewerPreferences = ViewerPreferences{},
    language: []u8 = "",
    creation_date: []u8 = "",
    file_id: []u8 = "",
    xmp_metadata: []u8 = "",
    xmp_namespace_uri: []u8 = "",
    javascript: []u8 = "",
    auto_print_mode: []u8 = "",
    security: PdfSecurity? = null,

    /// Create a new JsPDF document with the given options.
    pub static fn init(alloc: std.mem.Allocator, opts: JsPdfOptions): !JsPDF {
        let doc = JsPDF{
            .alloc = alloc,
            .pdf_version = opts.pdf_version,
            .unit = opts.unit,
            .orientation = opts.orientation,
            .default_format = opts.format,
            .scale_factor = opts.unit.scaleFactor(),
            .user_unit = opts.user_unit,
            .compress = opts.compress,
            .precision = opts.precision,
            .put_only_used_fonts = opts.put_only_used_fonts,
            .pages = ManagedVec<PdfPage>.init(alloc),
            .fonts = try FontRegistry.init(alloc),
            .images = ManagedVec<ImageResource>.init(alloc),
            .gstates = ManagedVec<RegisteredGState>.init(alloc),
            .form_xobjects = ManagedVec<FormXObject>.init(alloc),
            .vfs = ManagedVec<VfsEntry>.init(alloc),
        };
        errdefer doc.deinit();

        doc.file_id = try generateFileIdHex(alloc, "jsPDF-4.2.1-CP");
        doc.creation_date = try unixSecondsToPdfDate(alloc, 1735689600); // deterministic default 2025-01-01

        if (enc_opts := opts.encryption) {
            doc.pdf_version = .V1_4;
            doc.security = try PdfSecurity.init(
                alloc,
                enc_opts.permissions,
                enc_opts.user_password,
                enc_opts.owner_password,
                doc.file_id,
            );
        }

        // Create initial page 1
        try doc.addPageWithSpec(opts.format, opts.orientation);
        return doc;
    }

    /// Create a default A4 Portrait millimeter JsPDF document.
    pub static fn initDefault(alloc: std.mem.Allocator): !JsPDF {
        return JsPDF.init(alloc, JsPdfOptions{});
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.pages.items.len) {
            _.pages.items[i].deinit(_.alloc);
            i += 1;
        }
        _.pages.deinit();
        _.fonts.deinit(_.alloc);
        _.graphics.deinit(_.alloc);

        i = 0;
        while (i < _.images.items.len) {
            _.images.items[i].deinit(_.alloc);
            i += 1;
        }
        _.images.deinit();

        i = 0;
        while (i < _.gstates.items.len) {
            _.gstates.items[i].deinit(_.alloc);
            i += 1;
        }
        _.gstates.deinit();

        i = 0;
        while (i < _.form_xobjects.items.len) {
            _.form_xobjects.items[i].deinit(_.alloc);
            i += 1;
        }
        _.form_xobjects.deinit();

        _.annotations.deinit(_.alloc);
        _.acroform.deinit(_.alloc);
        _.outline.deinit(_.alloc);

        i = 0;
        while (i < _.vfs.items.len) {
            _.vfs.items[i].deinit(_.alloc);
            i += 1;
        }
        _.vfs.deinit();

        if (_.language.len > 0) unsafe { _.alloc.free(_.language); }
        if (_.creation_date.len > 0) unsafe { _.alloc.free(_.creation_date); }
        if (_.file_id.len > 0) unsafe { _.alloc.free(_.file_id); }
        if (_.xmp_metadata.len > 0) unsafe { _.alloc.free(_.xmp_metadata); }
        if (_.xmp_namespace_uri.len > 0) unsafe { _.alloc.free(_.xmp_namespace_uri); }
        if (_.javascript.len > 0) unsafe { _.alloc.free(_.javascript); }
        if (_.auto_print_mode.len > 0) unsafe { _.alloc.free(_.auto_print_mode); }
    }

    // -----------------------------------------------------------------------
    // Page Management (addPage, insertPage, movePage, deletePage, setPage)
    // -----------------------------------------------------------------------

    /// Append a new page using the document's default format and orientation.
    pub fn addPage(*_): !void {
        try _.addPageWithSpec(_.default_format, _.orientation);
    }

    /// Append a new page with explicit format and orientation.
    pub fn addPageWithSpec(*_, format: PageSizeSpec, orientation: Orientation): !void {
        const dims = format.resolvePt(_.unit, orientation);
        try _.pages.push(.{
            .width_pt = dims[0],
            .height_pt = dims[1],
            .content = OwnedBytes.init(_.alloc),
        });
        _.current_page = _.pages.items.len;
        _.graphics.updatePageMetrics(dims[1], _.scale_factor);
    }

    /// Insert a new blank page before 1-based `before_page` (matching jsPDF `insertPage`).
    pub fn insertPage(*_, before_page: usize): !void {
        if (before_page < 1 or before_page > _.pages.items.len + 1) {
            return JsPdfError.InvalidPageNumber;
        }
        const dims = _.default_format.resolvePt(_.unit, _.orientation);
        try _.pages.insert(before_page - 1, .{
            .width_pt = dims[0],
            .height_pt = dims[1],
            .content = OwnedBytes.init(_.alloc),
        });
        _.current_page = before_page;
        _.graphics.updatePageMetrics(dims[1], _.scale_factor);
    }

    /// Move page `target_page` (1-based) to position `before_page` (1-based).
    pub fn movePage(*_, target_page: usize, before_page: usize): !void {
        const n = _.pages.items.len;
        if (target_page < 1 or target_page > n or before_page < 1 or before_page > n) {
            return JsPdfError.InvalidPageNumber;
        }
        if (target_page == before_page) return;
        const page = _.pages.orderedRemove(target_page - 1).?;
        const dest_idx = if (before_page > target_page) before_page - 2 else before_page - 1;
        try _.pages.insert(dest_idx, page);
        _.current_page = dest_idx + 1;
        _.graphics.updatePageMetrics(_.pages.items[dest_idx].height_pt, _.scale_factor);
    }

    /// Delete 1-based page `target_page`.
    pub fn deletePage(*_, target_page: usize): !void {
        if (target_page < 1 or target_page > _.pages.items.len) {
            return JsPdfError.InvalidPageNumber;
        }
        let removed = _.pages.orderedRemove(target_page - 1).?;
        removed.deinit(_.alloc);
        if (_.pages.items.len == 0) {
            _.current_page = 0;
        } else if (_.current_page > _.pages.items.len) {
            _.current_page = _.pages.items.len;
            _.graphics.updatePageMetrics(_.pages.items[_.current_page - 1].height_pt, _.scale_factor);
        }
    }

    /// Switch active drawing page (1-based).
    pub fn setPage(*_, page_number: usize): !void {
        if (page_number < 1 or page_number > _.pages.items.len) {
            return JsPdfError.InvalidPageNumber;
        }
        _.current_page = page_number;
        _.graphics.updatePageMetrics(_.pages.items[page_number - 1].height_pt, _.scale_factor);
    }

    pub fn getNumberOfPages(): usize {
        return _.pages.items.len;
    }

    pub fn getCurrentPageNumber(): usize {
        return _.current_page;
    }

    pub fn getPageWidth(): f64 {
        if (_.current_page == 0 or _.current_page > _.pages.items.len) return 0.0;
        return _.pages.items[_.current_page - 1].widthInUnit(_.scale_factor);
    }

    pub fn getPageHeight(): f64 {
        if (_.current_page == 0 or _.current_page > _.pages.items.len) return 0.0;
        return _.pages.items[_.current_page - 1].heightInUnit(_.scale_factor);
    }

    pub fn currentPageStream(*_): *OwnedBytes {
        return &_.pages.items[_.current_page - 1].content;
    }

    /// Append raw PDF operator text to the active page's content stream.
    pub fn out(*_, raw: []const u8): !void {
        if (_.current_page == 0 or _.current_page > _.pages.items.len) return JsPdfError.InvalidPageNumber;
        let stream = &_.pages.items[_.current_page - 1].content;
        try stream.appendSlice(raw);
        if (raw.len == 0 or raw[raw.len - 1] != '\n') {
            try stream.appendByte('\n');
        }
    }

    // -----------------------------------------------------------------------
    // Fonts & Text (setFont, setFontSize, text, lstext, splitTextToSize)
    // -----------------------------------------------------------------------

    pub fn setFont(*_, font_name: []const u8, font_style: []const u8): bool {
        return _.fonts.setFont(font_name, font_style);
    }

    pub fn setFontSize(*_, size_pt: f64) {
        _.fonts.setFontSize(size_pt);
    }

    pub fn getFontSize(): f64 {
        return _.fonts.getFontSize();
    }

    pub fn setLineHeightFactor(*_, factor: f64) {
        if (factor > 0.0) _.line_height_factor = factor;
    }

    pub fn getLineHeightFactor(): f64 {
        return _.line_height_factor;
    }

    pub fn getLineHeight(): f64 {
        return _.fonts.getFontSize() * _.line_height_factor;
    }

    pub fn getStringUnitWidth(text_str: []const u8): f64 {
        return _.fonts.getStringUnitWidth(text_str, false);
    }

    pub fn getTextWidth(text_str: []const u8): f64 {
        return _.fonts.getTextWidth(text_str, _.scale_factor);
    }

    pub fn splitTextToSize(text_str: []const u8, max_width: f64): ![][]u8 {
        return _.fonts.splitTextToSize(_.alloc, text_str, max_width, _.scale_factor);
    }

    pub fn setR2L(*_, value: bool) {
        _.r2l = value;
    }

    pub fn getR2L(): bool {
        return _.r2l;
    }

    /// Render text at (x, y) in user units with full alignment, baseline, rotation, charSpace, and maxWidth wrapping.
    pub fn text(*_, content: []const u8, x: f64, y: f64, opts: TextOptions): !void {
        if (_.current_page == 0 or _.current_page > _.pages.items.len) return JsPdfError.InvalidPageNumber;
        if (opts.max_width > 0.0) {
            const wrapped = try _.fonts.splitTextToSize(_.alloc, content, opts.max_width, _.scale_factor);
            defer {
                for (l of wrapped) unsafe { _.alloc.free(l); }
                unsafe { _.alloc.free(wrapped); }
            }
            const lh_user = _.fonts.getFontSize() * opts.line_height_factor / _.scale_factor;
            let idx: usize = 0;
            while (idx < wrapped.len) {
                try _.emitSingleTextLine(wrapped[idx], x, y + @as(f64, @floatFromInt(idx)) * lh_user, opts);
                idx += 1;
            }
            return;
        }

        // Split on embedded newlines
        let it = std.mem.splitScalar(u8, content, '\n');
        const lh_user = _.fonts.getFontSize() * opts.line_height_factor / _.scale_factor;
        let line_idx: usize = 0;
        while (raw_line := it.next()) {
            const text_line = std.mem.trimEnd(u8, raw_line, "\r");
            try _.emitSingleTextLine(text_line, x, y + @as(f64, @floatFromInt(line_idx)) * lh_user, opts);
            line_idx += 1;
        }
    }

    /// Convenience overload: render simple text at (x, y) with default TextOptions.
    pub fn textSimple(*_, content: []const u8, x: f64, y: f64): !void {
        try _.text(content, x, y, TextOptions{});
    }

    /// Letter-spaced text helper (matching jsPDF `lstext`).
    pub fn lstext(*_, content: []const u8, x: f64, y: f64, spacing: f64): !void {
        let opts = TextOptions{};
        opts.char_space = spacing;
        try _.text(content, x, y, opts);
    }

    fn emitSingleTextLine(*_, text_line: []const u8, x: f64, y: f64, opts: TextOptions): !void {
        let page = &_.pages.items[_.current_page - 1];
        const font = _.fonts.activeFont();
        const font_size = _.fonts.getFontSize();

        // Compute horizontal alignment offset
        let adj_x = x;
        if (opts.align == .Center or opts.align == .Right) {
            const w_user = _.fonts.getTextWidth(text_line, _.scale_factor);
            if (opts.align == .Center) {
                adj_x -= w_user / 2.0;
            } else {
                adj_x -= w_user;
            }
        }

        // Compute baseline vertical adjustment (in points)
        const baseline_offset_pt: f64 = switch (opts.baseline) {
            .Alphabetic => 0.0,
            .Ideographic, .Bottom => -font_size * 0.2,
            .Top => font_size * 0.8,
            .Middle => font_size * 0.35,
            .Hanging => font_size * 0.72,
        };

        const px = adj_x * _.scale_factor;
        const py = transformY(y, page.height_pt, _.scale_factor) - baseline_offset_pt;

        const esc = try pdfEscape(_.alloc, text_line);
        defer { unsafe { _.alloc.free(esc); } }

        let stream = &page.content;
        try stream.appendSlice("BT\n");

        // Font & size
        const tf_s = try std.fmt.allocPrint(_.alloc, "/{s} {d:.2} Tf\n", .{ font.id, font_size });
        defer { unsafe { _.alloc.free(tf_s); } }
        try stream.appendSlice(tf_s);

        // Text color
        const tc_op = try _.graphics.state.text_color.toPdfOperator(_.alloc, false);
        defer { unsafe { _.alloc.free(tc_op); } }
        try stream.appendSlice(tc_op);
        try stream.appendByte('\n');

        // Optional rendering mode
        if (opts.rendering_mode != .Fill) {
            const tr_s = try std.fmt.allocPrint(_.alloc, "{d} Tr\n", .{opts.rendering_mode.pdfCode()});
            defer { unsafe { _.alloc.free(tr_s); } }
            try stream.appendSlice(tr_s);
        }

        // Optional character spacing
        if (@abs(opts.char_space) > 1e-6) {
            const tc_s = try std.fmt.allocPrint(_.alloc, "{d:.3} Tc\n", .{opts.char_space * _.scale_factor});
            defer { unsafe { _.alloc.free(tc_s); } }
            try stream.appendSlice(tc_s);
        }

        // Optional horizontal scaling
        if (@abs(opts.horizontal_scale - 1.0) > 1e-6) {
            const tz_s = try std.fmt.allocPrint(_.alloc, "{d:.2} Tz\n", .{opts.horizontal_scale * 100.0});
            defer { unsafe { _.alloc.free(tz_s); } }
            try stream.appendSlice(tz_s);
        }

        // Position / rotation matrix
        if (@abs(opts.angle) > 1e-6) {
            const rad = opts.angle * std.math.pi / 180.0 * @as(f64, @floatFromInt(opts.rotation_direction));
            const c = @cos(rad);
            const s = @sin(rad);
            const tm_s = try std.fmt.allocPrint(_.alloc, "{d:.5} {d:.5} {d:.5} {d:.5} {d:.2} {d:.2} Tm\n", .{
                c, s, -s, c, px, py,
            });
            defer { unsafe { _.alloc.free(tm_s); } }
            try stream.appendSlice(tm_s);
        } else {
            const td_s = try std.fmt.allocPrint(_.alloc, "{d:.2} {d:.2} Td\n", .{ px, py });
            defer { unsafe { _.alloc.free(td_s); } }
            try stream.appendSlice(td_s);
        }

        try stream.appendByte('(');
        try stream.appendSlice(esc);
        try stream.appendSlice(") Tj\nET\n");
    }

    // -----------------------------------------------------------------------
    // Graphics Delegates (rect, line, circle, ellipse, triangle, colors, GState)
    // -----------------------------------------------------------------------

    pub fn setLineWidth(*_, width: f64): !void {
        try _.graphics.setLineWidth(_.alloc, _.currentPageStream(), width);
    }

    pub fn setLineCap(*_, cap: LineCapStyle): !void {
        try _.graphics.setLineCap(_.alloc, _.currentPageStream(), cap);
    }

    pub fn setLineJoin(*_, join: LineJoinStyle): !void {
        try _.graphics.setLineJoin(_.alloc, _.currentPageStream(), join);
    }

    pub fn setLineMiterLimit(*_, limit: f64): !void {
        try _.graphics.setLineMiterLimit(_.alloc, _.currentPageStream(), limit);
    }

    pub fn setLineDashPattern(*_, dash_array: []const f64, dash_phase: f64): !void {
        try _.graphics.setLineDashPattern(_.alloc, _.currentPageStream(), dash_array, dash_phase);
    }

    pub fn setDrawColor(*_, color: Color): !void {
        try _.graphics.setDrawColor(_.alloc, _.currentPageStream(), color);
    }

    pub fn setFillColor(*_, color: Color): !void {
        try _.graphics.setFillColor(_.alloc, _.currentPageStream(), color);
    }

    pub fn setTextColor(*_, color: Color) {
        _.graphics.setTextColor(color);
    }

    pub fn saveGraphicsState(*_): !void {
        try _.graphics.saveGraphicsState(_.alloc, _.currentPageStream());
    }

    pub fn restoreGraphicsState(*_): !void {
        try _.graphics.restoreGraphicsState(_.alloc, _.currentPageStream());
    }

    pub fn setCurrentTransformationMatrix(*_, m: Matrix): !void {
        try _.graphics.setCurrentTransformationMatrix(_.alloc, _.currentPageStream(), m);
    }

    /// Register and activate an ExtGState (e.g. opacity / blend mode).
    pub fn setGState(*_, gs: GState): !void {
        // Deduplicate identical GStates
        for (existing of _.gstates.items) {
            if (existing.state.eql(gs)) {
                try _.graphics.applyGStateRef(_.alloc, _.currentPageStream(), existing.id);
                return;
            }
        }
        const id = try std.fmt.allocPrint(_.alloc, "GS{d}", .{_.gstates.items.len + 1});
        errdefer { unsafe { _.alloc.free(id); } }
        try _.gstates.push(.{ .id = id, .state = gs });
        try _.graphics.applyGStateRef(_.alloc, _.currentPageStream(), id);
    }

    pub fn moveTo(*_, x: f64, y: f64): !void {
        try _.graphics.moveTo(_.alloc, _.currentPageStream(), x, y);
    }

    pub fn lineTo(*_, x: f64, y: f64): !void {
        try _.graphics.lineTo(_.alloc, _.currentPageStream(), x, y);
    }

    pub fn curveTo(*_, x1: f64, y1: f64, x2: f64, y2: f64, x3: f64, y3: f64): !void {
        try _.graphics.curveTo(_.alloc, _.currentPageStream(), x1, y1, x2, y2, x3, y3);
    }

    pub fn close(*_): !void {
        try _.graphics.close(_.alloc, _.currentPageStream());
    }

    pub fn stroke(*_): !void {
        try _.graphics.stroke(_.alloc, _.currentPageStream());
    }

    pub fn fill(*_): !void {
        try _.graphics.fill(_.alloc, _.currentPageStream());
    }

    pub fn fillStroke(*_): !void {
        try _.graphics.fillStroke(_.alloc, _.currentPageStream());
    }

    pub fn clip(*_): !void {
        try _.graphics.clip(_.alloc, _.currentPageStream());
    }

    pub fn discardPath(*_): !void {
        try _.graphics.discardPath(_.alloc, _.currentPageStream());
    }

    pub fn line(*_, x1: f64, y1: f64, x2: f64, y2: f64, style: PaintStyle): !void {
        try _.graphics.line(_.alloc, _.currentPageStream(), x1, y1, x2, y2, style);
    }

    pub fn lines(
        *_,
        segments: []const []const f64,
        x: f64,
        y: f64,
        scale_x: f64,
        scale_y: f64,
        style: PaintStyle,
        closed: bool,
    ): !void {
        try _.graphics.lines(_.alloc, _.currentPageStream(), segments, x, y, scale_x, scale_y, style, closed);
    }

    pub fn rect(*_, x: f64, y: f64, w: f64, h: f64, style: PaintStyle): !void {
        try _.graphics.rect(_.alloc, _.currentPageStream(), x, y, w, h, style);
    }

    pub fn roundedRect(*_, x: f64, y: f64, w: f64, h: f64, rx: f64, ry: f64, style: PaintStyle): !void {
        try _.graphics.roundedRect(_.alloc, _.currentPageStream(), x, y, w, h, rx, ry, style);
    }

    pub fn ellipse(*_, cx: f64, cy: f64, rx: f64, ry: f64, style: PaintStyle): !void {
        try _.graphics.ellipse(_.alloc, _.currentPageStream(), cx, cy, rx, ry, style);
    }

    pub fn circle(*_, cx: f64, cy: f64, r: f64, style: PaintStyle): !void {
        try _.graphics.circle(_.alloc, _.currentPageStream(), cx, cy, r, style);
    }

    pub fn triangle(*_, x1: f64, y1: f64, x2: f64, y2: f64, x3: f64, y3: f64, style: PaintStyle): !void {
        try _.graphics.triangle(_.alloc, _.currentPageStream(), x1, y1, x2, y2, x3, y3, style);
    }

    // -----------------------------------------------------------------------
    // Images (addImage, addImageDataUri)
    // -----------------------------------------------------------------------

    /// Embed a raw image buffer (JPEG, PNG, or BMP) at (x, y) with dimensions (w, h) in user units.
    pub fn addImage(*_, raw_bytes: []const u8, x: f64, y: f64, w: f64, h: f64, alias: []const u8): !void {
        if (_.current_page == 0 or _.current_page > _.pages.items.len) return JsPdfError.InvalidPageNumber;
        // Reuse existing image if alias matches
        let img_idx: usize? = null;
        if (alias.len > 0) {
            let i: usize = 0;
            while (i < _.images.items.len) {
                if (std.mem.eql(u8, _.images.items[i].alias, alias)) {
                    img_idx = i;
                    break;
                }
                i += 1;
            }
        }
        let resolved_idx: usize = 0;
        if (existing := img_idx) {
            resolved_idx = existing;
        } else {
            const idx = _.images.items.len;
            const res = try prepareImageResource(_.alloc, raw_bytes, alias, idx);
            try _.images.push(res);
            resolved_idx = idx;
        }

        let page = &_.pages.items[_.current_page - 1];
        const px = x * _.scale_factor;
        const pw = w * _.scale_factor;
        const ph = h * _.scale_factor;
        const py = transformY(y + h, page.height_pt, _.scale_factor);

        const op = try std.fmt.allocPrint(
            _.alloc,
            "q\n{d:.2} 0 0 {d:.2} {d:.2} {d:.2} cm\n/I{d} Do\nQ\n",
            .{ pw, ph, px, py, resolved_idx },
        );
        defer { unsafe { _.alloc.free(op); } }
        try page.content.appendSlice(op);
    }

    /// Decode a base64 / data URI image using `cap:base64` and embed it at (x, y, w, h).
    pub fn addImageDataUri(*_, data_uri: []const u8, x: f64, y: f64, w: f64, h: f64, alias: []const u8): !void {
        const bytes = try decodeImageDataUri(_.alloc, data_uri);
        defer { unsafe { _.alloc.free(bytes); } }
        try _.addImage(bytes, x, y, w, h, alias);
    }

    // -----------------------------------------------------------------------
    // Annotations, AcroForm, Outline
    // -----------------------------------------------------------------------

    pub fn link(*_, x: f64, y: f64, w: f64, h: f64, url: []const u8): !void {
        * = try _.annotations.addUriLink(_.alloc, _.current_page, x, y, w, h, url);
    }

    pub fn linkToPage(*_, x: f64, y: f64, w: f64, h: f64, target_page: usize, top: f64?): !void {
        * = try _.annotations.addPageLink(_.alloc, _.current_page, x, y, w, h, target_page, top);
    }

    pub fn textWithLink(*_, label: []const u8, x: f64, y: f64, url: []const u8): !f64 {
        const w = _.getTextWidth(label);
        const h = _.getLineHeight() / _.scale_factor;
        try _.textSimple(label, x, y);
        try _.link(x, y - h * 0.8, w, h, url);
        return w;
    }

    pub fn createAnnotation(*_, opts: AnnotationOptions): !usize {
        return _.annotations.add(_.alloc, _.current_page, opts);
    }

    pub fn addField(*_, field: AcroFormField): !usize {
        return _.acroform.addField(_.alloc, _.current_page, field);
    }

    pub fn addOutline(*_, parent: usize?, title: []const u8, page_number: usize): !usize {
        return _.outline.add(_.alloc, parent, title, page_number);
    }

    // -----------------------------------------------------------------------
    // Metadata, DisplayMode, ViewerPreferences, Language, JS, AutoPrint, VFS
    // -----------------------------------------------------------------------

    pub fn setDocumentProperties(*_, props: DocumentProperties) {
        _.properties = props;
    }

    pub fn setDisplayMode(*_, zoom: ZoomMode, zoom_percent: f64, layout: LayoutMode, page_mode: PageMode) {
        _.display_mode = .{
            .zoom = zoom,
            .zoom_percent = zoom_percent,
            .layout = layout,
            .page_mode = page_mode,
        };
    }

    pub fn setViewerPreferences(*_, prefs: ViewerPreferences) {
        _.viewer_prefs = prefs;
    }

    pub fn setLanguage(*_, lang_code: []const u8): !void {
        if (_.language.len > 0) unsafe { _.alloc.free(_.language); }
        _.language = try unsafe { _.alloc.dupe(u8, lang_code) };
    }

    pub fn setCreationDate(*_, pdf_date: []const u8): !void {
        if (_.creation_date.len > 0) unsafe { _.alloc.free(_.creation_date); }
        _.creation_date = try unsafe { _.alloc.dupe(u8, pdf_date) };
    }

    pub fn setFileId(*_, hex_id: []const u8): !void {
        if (_.file_id.len > 0) unsafe { _.alloc.free(_.file_id); }
        _.file_id = try unsafe { _.alloc.dupe(u8, hex_id) };
    }

    pub fn getFileId(): []const u8 {
        return _.file_id;
    }

    pub fn addMetadata(*_, metadata: []const u8, namespace_uri: []const u8): !void {
        if (_.xmp_metadata.len > 0) unsafe { _.alloc.free(_.xmp_metadata); }
        if (_.xmp_namespace_uri.len > 0) unsafe { _.alloc.free(_.xmp_namespace_uri); }
        _.xmp_metadata = try unsafe { _.alloc.dupe(u8, metadata) };
        _.xmp_namespace_uri = try unsafe { _.alloc.dupe(u8, if (namespace_uri.len > 0) namespace_uri else "http://jspdf.default.namespaceuri/") };
    }

    pub fn addJS(*_, script: []const u8): !void {
        if (_.javascript.len > 0) unsafe { _.alloc.free(_.javascript); }
        _.javascript = try unsafe { _.alloc.dupe(u8, script) };
    }

    pub fn autoPrint(*_, variant: []const u8): !void {
        if (_.auto_print_mode.len > 0) unsafe { _.alloc.free(_.auto_print_mode); }
        _.auto_print_mode = try unsafe { _.alloc.dupe(u8, if (variant.len > 0) variant else "non-conform") };
    }

    /// Replace all occurrences of `placeholder` (e.g. `"{total_pages}"`) across all page streams with actual page count.
    pub fn putTotalPages(*_, placeholder: []const u8): !void {
        const total_str = try std.fmt.allocPrint(_.alloc, "{d}", .{_.pages.items.len});
        defer { unsafe { _.alloc.free(total_str); } }
        let p: usize = 0;
        while (p < _.pages.items.len) {
            const content = _.pages.items[p].content.items;
            if (std.mem.indexOf(u8, content, placeholder) != null) {
                const replaced = try std.mem.replaceOwned(u8, _.alloc, content, placeholder, total_str);
                defer { unsafe { _.alloc.free(replaced); } }
                _.pages.items[p].content.clearRetainingCapacity();
                try _.pages.items[p].content.appendSlice(replaced);
            }
            p += 1;
        }
    }

    // Virtual File System (addFileToVFS, getFileFromVFS, existsFileInVFS)
    pub fn addFileToVFS(*_, filename: []const u8, content: []const u8): !void {
        let i: usize = 0;
        while (i < _.vfs.items.len) {
            if (std.mem.eql(u8, _.vfs.items[i].filename, filename)) {
                unsafe { _.alloc.free(_.vfs.items[i].content); }
                _.vfs.items[i].content = try unsafe { _.alloc.dupe(u8, content) };
                return;
            }
            i += 1;
        }
        const fn_copy = try unsafe { _.alloc.dupe(u8, filename) };
        errdefer { unsafe { _.alloc.free(fn_copy); } }
        const c_copy = try unsafe { _.alloc.dupe(u8, content) };
        try _.vfs.push(.{ .filename = fn_copy, .content = c_copy });
    }

    pub fn getFileFromVFS(filename: []const u8): ([]const u8)? {
        for (entry of _.vfs.items) {
            if (std.mem.eql(u8, entry.filename, filename)) return entry.content;
        }
        return null;
    }

    pub fn existsFileInVFS(filename: []const u8): bool {
        return _.getFileFromVFS(filename) != null;
    }

    // -----------------------------------------------------------------------
    // PDF Document Serialization (`output`)
    // -----------------------------------------------------------------------

    /// Serialize the entire document into the requested output format (RawBytes, DataUriString, DataUrlString, Base64String).
    pub fn output(*_, format: OutputFormat): ![]u8 {
        const pdf_bytes = try _.buildPdfBytes();
        switch (format) {
            .RawBytes => return pdf_bytes,
            .Base64String => {
                defer { unsafe { _.alloc.free(pdf_bytes); } }
                return encodeAlloc(_.alloc, pdf_bytes, Base64Variant.Standard) catch return JsPdfError.InvalidBase64;
            },
            .DataUriString => {
                defer { unsafe { _.alloc.free(pdf_bytes); } }
                return encodeDataUri(_.alloc, "application/pdf;filename=generated.pdf", pdf_bytes);
            },
            .DataUrlString => {
                defer { unsafe { _.alloc.free(pdf_bytes); } }
                return encodeDataUri(_.alloc, "application/pdf", pdf_bytes);
            },
        }
    }

    /// Build complete spec-compliant PDF binary output.
    pub fn buildPdfBytes(*_): ![]u8 {
        let writer = PdfObjectWriter.init();
        errdefer writer.deinit(_.alloc);

        try writer.writeHeader(_.alloc, _.pdf_version);

        // Object 1: Pages tree placeholder (written after pages so we know all page object numbers)
        const pages_obj_num: u32 = 1;
        writer.object_count = 1;
        try writer.offsets.?.push(0);

        // Reserve object numbers for pages + content streams
        let page_obj_nums = try unsafe { _.alloc.alloc(u32, _.pages.items.len) };
        defer { unsafe { _.alloc.free(page_obj_nums); } }
        let page_heights = try unsafe { _.alloc.alloc(f64, _.pages.items.len) };
        defer { unsafe { _.alloc.free(page_heights); } }

        let p: usize = 0;
        while (p < _.pages.items.len) {
            writer.object_count += 1;
            _.pages.items[p].page_object_number = writer.object_count;
            page_obj_nums[p] = writer.object_count;
            page_heights[p] = _.pages.items[p].height_pt;
            try writer.offsets.?.push(0);

            writer.object_count += 1;
            _.pages.items[p].content_object_number = writer.object_count;
            try writer.offsets.?.push(0);
            p += 1;
        }

        // Write Font objects
        let font_i: usize = 0;
        while (font_i < _.fonts.fonts.items.len) {
            let f = &_.fonts.fonts.items[font_i];
            if (!_.put_only_used_fonts or f.is_used) {
                const f_obj = try writer.beginObject(_.alloc);
                f.object_number = f_obj;
                const dict = try std.fmt.allocPrint(
                    _.alloc,
                    "<< /Type /Font /Subtype /Type1 /BaseFont /{s} /Encoding /{s} >>",
                    .{ f.postscript_name, f.encoding.asPdfName() },
                );
                defer { unsafe { _.alloc.free(dict); } }
                try writer.writeRaw(_.alloc, dict);
                try writer.endObject(_.alloc);
            }
            font_i += 1;
        }

        // Write ExtGState objects
        let gs_i: usize = 0;
        while (gs_i < _.gstates.items.len) {
            const gs_obj = try writer.beginObject(_.alloc);
            _.gstates.items[gs_i].object_number = gs_obj;
            const dict = try _.gstates.items[gs_i].state.toPdfDict(_.alloc);
            defer { unsafe { _.alloc.free(dict); } }
            try writer.writeRaw(_.alloc, dict);
            try writer.endObject(_.alloc);
            gs_i += 1;
        }

        // Write Image XObjects (and optional SMask streams)
        let img_i: usize = 0;
        while (img_i < _.images.items.len) {
            let img = &_.images.items[img_i];
            if (sm := img.smask) {
                const sm_obj = try writer.beginObject(_.alloc);
                img.smask_object_number = sm_obj;
                let sm_bytes: []const u8 = sm;
                let enc_sm: ([]u8)? = null;
                defer if (e := enc_sm) unsafe { _.alloc.free(e); }
                if (sec := _.security) {
                    enc_sm = try sec.encryptObject(_.alloc, sm_obj, sm);
                    sm_bytes = enc_sm.?;
                }
                const sm_hdr = try std.fmt.allocPrint(
                    _.alloc,
                    "<< /Type /XObject /Subtype /Image /Width {d} /Height {d} /ColorSpace /DeviceGray /BitsPerComponent 8 /Filter /FlateDecode /Length {d} >>\nstream\n",
                    .{ img.width, img.height, sm_bytes.len },
                );
                defer { unsafe { _.alloc.free(sm_hdr); } }
                try writer.writeRaw(_.alloc, sm_hdr);
                try writer.writeRaw(_.alloc, sm_bytes);
                try writer.writeRaw(_.alloc, "\nendstream");
                try writer.endObject(_.alloc);
            }

            const img_obj = try writer.beginObject(_.alloc);
            img.object_number = img_obj;
            let img_bytes: []const u8 = img.data;
            let enc_img: ([]u8)? = null;
            defer if (e := enc_img) unsafe { _.alloc.free(e); }
            if (sec := _.security) {
                enc_img = try sec.encryptObject(_.alloc, img_obj, img.data);
                img_bytes = enc_img.?;
            }
            if (img.smask_object_number > 0) {
                const hdr = try std.fmt.allocPrint(
                    _.alloc,
                    "<< /Type /XObject /Subtype /Image /Width {d} /Height {d} /ColorSpace {s} /BitsPerComponent {d} /Filter {s} /SMask {d} 0 R /Length {d} >>\nstream\n",
                    .{ img.width, img.height, img.color_space.pdfName(), img.bits_per_component, img.filter, img.smask_object_number, img_bytes.len },
                );
                defer { unsafe { _.alloc.free(hdr); } }
                try writer.writeRaw(_.alloc, hdr);
            } else {
                const hdr = try std.fmt.allocPrint(
                    _.alloc,
                    "<< /Type /XObject /Subtype /Image /Width {d} /Height {d} /ColorSpace {s} /BitsPerComponent {d} /Filter {s} /Length {d} >>\nstream\n",
                    .{ img.width, img.height, img.color_space.pdfName(), img.bits_per_component, img.filter, img_bytes.len },
                );
                defer { unsafe { _.alloc.free(hdr); } }
                try writer.writeRaw(_.alloc, hdr);
            }
            try writer.writeRaw(_.alloc, img_bytes);
            try writer.writeRaw(_.alloc, "\nendstream");
            try writer.endObject(_.alloc);
            img_i += 1;
        }

        // Write Annotations
        if (_.annotations.items != null) {
            let ann_i: usize = 0;
            while (ann_i < _.annotations.items.?.items.len) {
                let ann = &_.annotations.items.?.items[ann_i];
                const ann_obj = try writer.beginObject(_.alloc);
                ann.object_number = ann_obj;
                const p_h = if (ann.page_number >= 1 and ann.page_number <= page_heights.len) page_heights[ann.page_number - 1] else 841.89;
                const dict = try serializeAnnotationDict(_.alloc, ann.*, p_h, _.scale_factor, page_obj_nums);
                defer { unsafe { _.alloc.free(dict); } }
                try writer.writeRaw(_.alloc, dict);
                try writer.endObject(_.alloc);
                ann_i += 1;
            }
        }

        // Write AcroForm fields & appearances
        let acroform_obj: u32? = null;
        if (!_.acroform.isEmpty()) {
            let f_i: usize = 0;
            while (f_i < _.acroform.fields.?.items.len) {
                let field = &_.acroform.fields.?.items[f_i];
                const w_pt = field.w * _.scale_factor;
                const h_pt = field.h * _.scale_factor;

                if (field.kind == .CheckBox) {
                    const on_stream = try buildCheckBoxAppearanceOn(_.alloc, w_pt, h_pt, field.check_style);
                    defer { unsafe { _.alloc.free(on_stream); } }
                    field.ap_normal_obj_num = try _.writeFormXObjectStream(&writer, w_pt, h_pt, on_stream);

                    const off_stream = try buildCheckBoxAppearanceOff(_.alloc, w_pt, h_pt);
                    defer { unsafe { _.alloc.free(off_stream); } }
                    field.ap_off_obj_num = try _.writeFormXObjectStream(&writer, w_pt, h_pt, off_stream);
                } else if (field.kind == .PushButton and field.caption.len > 0) {
                    const btn_stream = try buildPushButtonAppearance(_.alloc, w_pt, h_pt, field.caption);
                    defer { unsafe { _.alloc.free(btn_stream); } }
                    field.ap_normal_obj_num = try _.writeFormXObjectStream(&writer, w_pt, h_pt, btn_stream);
                } else if (field.kind == .TextField and field.value.len > 0) {
                    const tx_stream = try buildTextFieldAppearance(_.alloc, w_pt, h_pt, field.value, field.font_size);
                    defer { unsafe { _.alloc.free(tx_stream); } }
                    field.ap_normal_obj_num = try _.writeFormXObjectStream(&writer, w_pt, h_pt, tx_stream);
                }

                const f_obj = try writer.beginObject(_.alloc);
                field.object_number = f_obj;
                const p_h = if (field.page_number >= 1 and field.page_number <= page_heights.len) page_heights[field.page_number - 1] else 841.89;
                const f_dict = try AcroFormRegistry.serializeFieldDict(_.alloc, field.*, p_h, _.scale_factor);
                defer { unsafe { _.alloc.free(f_dict); } }
                try writer.writeRaw(_.alloc, f_dict);
                try writer.endObject(_.alloc);
                f_i += 1;
            }
            const af_obj = try writer.beginObject(_.alloc);
            _.acroform.acroform_dict_obj_num = af_obj;
            acroform_obj = af_obj;
            const af_dict = try _.acroform.serializeAcroFormDict(_.alloc);
            defer { unsafe { _.alloc.free(af_dict); } }
            try writer.writeRaw(_.alloc, af_dict);
            try writer.endObject(_.alloc);
        }

        // Write shared Resources dictionary
        const resources_obj = try writer.beginObject(_.alloc);
        try writer.writeRaw(_.alloc, "<< /ProcSet [/PDF /Text /ImageB /ImageC /ImageI]\n/Font << ");
        for (f of _.fonts.fonts.items) {
            if (f.object_number > 0) {
                const fs = try std.fmt.allocPrint(_.alloc, "/{s} {d} 0 R ", .{ f.id, f.object_number });
                defer { unsafe { _.alloc.free(fs); } }
                try writer.writeRaw(_.alloc, fs);
            }
        }
        try writer.writeRaw(_.alloc, ">>\n");
        if (_.images.items.len > 0) {
            try writer.writeRaw(_.alloc, "/XObject << ");
            for (img of _.images.items) {
                if (img.object_number > 0) {
                    const is = try std.fmt.allocPrint(_.alloc, "/I{d} {d} 0 R ", .{ img.index, img.object_number });
                    defer { unsafe { _.alloc.free(is); } }
                    try writer.writeRaw(_.alloc, is);
                }
            }
            try writer.writeRaw(_.alloc, ">>\n");
        }
        if (_.gstates.items.len > 0) {
            try writer.writeRaw(_.alloc, "/ExtGState << ");
            for (gs of _.gstates.items) {
                if (gs.object_number > 0) {
                    const gss = try std.fmt.allocPrint(_.alloc, "/{s} {d} 0 R ", .{ gs.id, gs.object_number });
                    defer { unsafe { _.alloc.free(gss); } }
                    try writer.writeRaw(_.alloc, gss);
                }
            }
            try writer.writeRaw(_.alloc, ">>\n");
        }
        try writer.writeRaw(_.alloc, ">>");
        try writer.endObject(_.alloc);

        // Write Pages tree (Object 1)
        try writer.beginFixedObject(_.alloc, pages_obj_num);
        try writer.writeRaw(_.alloc, "<< /Type /Pages /Kids [");
        for (p_obj of page_obj_nums) {
            const ks = try std.fmt.allocPrint(_.alloc, "{d} 0 R ", .{p_obj});
            defer { unsafe { _.alloc.free(ks); } }
            try writer.writeRaw(_.alloc, ks);
        }
        const cnt_s = try std.fmt.allocPrint(_.alloc, "] /Count {d} >>", .{_.pages.items.len});
        defer { unsafe { _.alloc.free(cnt_s); } }
        try writer.writeRaw(_.alloc, cnt_s);
        try writer.endObject(_.alloc);

        // Write each Page dictionary + Content stream
        p = 0;
        while (p < _.pages.items.len) {
            let page = &_.pages.items[p];
            const page_num = p + 1;

            // Content stream
            try writer.beginFixedObject(_.alloc, page.content_object_number);
            let raw_stream: []const u8 = page.content.items;
            let comp_buf: ([]u8)? = null;
            defer if (c := comp_buf) unsafe { _.alloc.free(c); }
            let used_flate = false;
            if (_.compress and raw_stream.len > 0) {
                comp_buf = compressZlib(_.alloc, raw_stream) catch return JsPdfError.CompressionFailed;
                raw_stream = comp_buf.?;
                used_flate = true;
            }
            let enc_buf: ([]u8)? = null;
            defer if (e := enc_buf) unsafe { _.alloc.free(e); }
            if (sec := _.security) {
                enc_buf = try sec.encryptObject(_.alloc, page.content_object_number, raw_stream);
                raw_stream = enc_buf.?;
            }
            if (used_flate) {
                const hdr = try std.fmt.allocPrint(_.alloc, "<< /Filter /FlateDecode /Length {d} >>\nstream\n", .{raw_stream.len});
                defer { unsafe { _.alloc.free(hdr); } }
                try writer.writeRaw(_.alloc, hdr);
            } else {
                const hdr = try std.fmt.allocPrint(_.alloc, "<< /Length {d} >>\nstream\n", .{raw_stream.len});
                defer { unsafe { _.alloc.free(hdr); } }
                try writer.writeRaw(_.alloc, hdr);
            }
            try writer.writeRaw(_.alloc, raw_stream);
            try writer.writeRaw(_.alloc, "\nendstream");
            try writer.endObject(_.alloc);

            // Page dictionary
            try writer.beginFixedObject(_.alloc, page.page_object_number);
            const p_hdr = try std.fmt.allocPrint(
                _.alloc,
                "<< /Type /Page /Parent {d} 0 R /Resources {d} 0 R /MediaBox [0 0 {d:.2} {d:.2}] /Contents {d} 0 R",
                .{ pages_obj_num, resources_obj, page.width_pt, page.height_pt, page.content_object_number },
            );
            defer { unsafe { _.alloc.free(p_hdr); } }
            try writer.writeRaw(_.alloc, p_hdr);

            if (@abs(_.user_unit - 1.0) > 1e-6) {
                const uu = try std.fmt.allocPrint(_.alloc, " /UserUnit {d:.4}", .{_.user_unit});
                defer { unsafe { _.alloc.free(uu); } }
                try writer.writeRaw(_.alloc, uu);
            }

            // Collect page annotations & AcroForm widgets
            let has_annots = false;
            if (_.annotations.items != null) {
                for (ann of _.annotations.items.?.items) {
                    if (ann.page_number == page_num and ann.object_number > 0) has_annots = true;
                }
            }
            if (_.acroform.fields != null) {
                for (fld of _.acroform.fields.?.items) {
                    if (fld.page_number == page_num and fld.object_number > 0) has_annots = true;
                }
            }
            if (has_annots) {
                try writer.writeRaw(_.alloc, " /Annots [");
                if (_.annotations.items != null) {
                    for (ann of _.annotations.items.?.items) {
                        if (ann.page_number == page_num and ann.object_number > 0) {
                            const rs = try std.fmt.allocPrint(_.alloc, "{d} 0 R ", .{ann.object_number});
                            defer { unsafe { _.alloc.free(rs); } }
                            try writer.writeRaw(_.alloc, rs);
                        }
                    }
                }
                if (_.acroform.fields != null) {
                    for (fld of _.acroform.fields.?.items) {
                        if (fld.page_number == page_num and fld.object_number > 0) {
                            const rs = try std.fmt.allocPrint(_.alloc, "{d} 0 R ", .{fld.object_number});
                            defer { unsafe { _.alloc.free(rs); } }
                            try writer.writeRaw(_.alloc, rs);
                        }
                    }
                }
                try writer.writeRaw(_.alloc, "]");
            }
            try writer.writeRaw(_.alloc, " >>");
            try writer.endObject(_.alloc);
            p += 1;
        }

        // Write Outline / Bookmarks tree if present
        let outline_root_obj: u32? = null;
        if (!_.outline.isEmpty()) {
            const start_num = writer.object_count + 1;
            const next_num = _.outline.assignObjectNumbers(start_num);
            * = next_num;
            outline_root_obj = _.outline.root_object_number;

            try writer.beginFixedObject(_.alloc, _.outline.root_object_number);
            const r_dict = try _.outline.serializeRootDict(_.alloc);
            defer { unsafe { _.alloc.free(r_dict); } }
            try writer.writeRaw(_.alloc, r_dict);
            try writer.endObject(_.alloc);

            let o_i: usize = 0;
            while (o_i < _.outline.items.?.items.len) {
                const o_obj = _.outline.items.?.items[o_i].object_number;
                try writer.beginFixedObject(_.alloc, o_obj);
                const item_dict = try _.outline.serializeItemDict(_.alloc, o_i, page_obj_nums, page_heights);
                defer { unsafe { _.alloc.free(item_dict); } }
                try writer.writeRaw(_.alloc, item_dict);
                try writer.endObject(_.alloc);
                o_i += 1;
            }
        }

        // Write XMP Metadata stream if present
        let xmp_obj: u32? = null;
        if (_.xmp_metadata.len > 0) {
            const esc_meta = try escapeXml(_.alloc, _.xmp_metadata);
            defer { unsafe { _.alloc.free(esc_meta); } }
            const packet = try std.fmt.allocPrint(
                _.alloc,
                "<?xpacket begin=\"\" id=\"W5M0MpCehiHzreSzNTczkc9d\"?>\n<x:xmpmeta xmlns:x=\"adobe:ns:meta/\"><rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\"><rdf:Description rdf:about=\"\" xmlns:jspdf=\"{s}\"><jspdf:metadata>{s}</jspdf:metadata></rdf:Description></rdf:RDF></x:xmpmeta>\n<?xpacket end=\"w\"?>",
                .{ _.xmp_namespace_uri, esc_meta },
            );
            defer { unsafe { _.alloc.free(packet); } }
            const m_obj = try writer.beginObject(_.alloc);
            xmp_obj = m_obj;
            const m_hdr = try std.fmt.allocPrint(_.alloc, "<< /Type /Metadata /Subtype /XML /Length {d} >>\nstream\n", .{packet.len});
            defer { unsafe { _.alloc.free(m_hdr); } }
            try writer.writeRaw(_.alloc, m_hdr);
            try writer.writeRaw(_.alloc, packet);
            try writer.writeRaw(_.alloc, "\nendstream");
            try writer.endObject(_.alloc);
        }

        // Write Info dictionary
        const info_obj = try writer.beginObject(_.alloc);
        try writer.writeRaw(_.alloc, "<<");
        try _.writeInfoEntry(&writer, "/Producer", _.properties.producer, info_obj);
        try _.writeInfoEntry(&writer, "/Creator", _.properties.creator, info_obj);
        if (_.properties.title.len > 0) try _.writeInfoEntry(&writer, "/Title", _.properties.title, info_obj);
        if (_.properties.subject.len > 0) try _.writeInfoEntry(&writer, "/Subject", _.properties.subject, info_obj);
        if (_.properties.author.len > 0) try _.writeInfoEntry(&writer, "/Author", _.properties.author, info_obj);
        if (_.properties.keywords.len > 0) try _.writeInfoEntry(&writer, "/Keywords", _.properties.keywords, info_obj);
        if (_.creation_date.len > 0) try _.writeInfoEntry(&writer, "/CreationDate", _.creation_date, info_obj);
        try writer.writeRaw(_.alloc, " >>");
        try writer.endObject(_.alloc);

        // Write optional /Encrypt dictionary
        let encrypt_obj: u32? = null;
        if (sec := _.security) {
            const e_obj = try writer.beginObject(_.alloc);
            encrypt_obj = e_obj;
            const e_dict = try sec.toEncryptDict(_.alloc);
            defer { unsafe { _.alloc.free(e_dict); } }
            try writer.writeRaw(_.alloc, e_dict);
            try writer.endObject(_.alloc);
        }

        // Write Catalog (Root)
        const root_obj = try writer.beginObject(_.alloc);
        const cat_base = try std.fmt.allocPrint(
            _.alloc,
            "<< /Type /Catalog /Pages {d} 0 R /PageLayout {s} /PageMode {s}",
            .{ pages_obj_num, _.display_mode.layout.asPdfName(), _.display_mode.page_mode.asPdfName() },
        );
        defer { unsafe { _.alloc.free(cat_base); } }
        try writer.writeRaw(_.alloc, cat_base);

        if (_.language.len > 0) {
            const esc_lang = try pdfEscape(_.alloc, _.language);
            defer { unsafe { _.alloc.free(esc_lang); } }
            try writer.writeRaw(_.alloc, " /Lang (");
            try writer.writeRaw(_.alloc, esc_lang);
            try writer.writeRaw(_.alloc, ")");
        }
        if (o_root := outline_root_obj) {
            const os = try std.fmt.allocPrint(_.alloc, " /Outlines {d} 0 R", .{o_root});
            defer { unsafe { _.alloc.free(os); } }
            try writer.writeRaw(_.alloc, os);
        }
        if (af := acroform_obj) {
            const afs = try std.fmt.allocPrint(_.alloc, " /AcroForm {d} 0 R", .{af});
            defer { unsafe { _.alloc.free(afs); } }
            try writer.writeRaw(_.alloc, afs);
        }
        if (xm := xmp_obj) {
            const xms = try std.fmt.allocPrint(_.alloc, " /Metadata {d} 0 R", .{xm});
            defer { unsafe { _.alloc.free(xms); } }
            try writer.writeRaw(_.alloc, xms);
        }
        if (!_.viewer_prefs.isEmpty()) {
            const vp = try _.viewer_prefs.toPdfDict(_.alloc);
            defer { unsafe { _.alloc.free(vp); } }
            try writer.writeRaw(_.alloc, " /ViewerPreferences ");
            try writer.writeRaw(_.alloc, vp);
        }
        if (_.javascript.len > 0 or _.auto_print_mode.len > 0) {
            const js_body: []const u8 = if (_.javascript.len > 0) _.javascript else "print({});";
            const esc_js = try pdfEscape(_.alloc, js_body);
            defer { unsafe { _.alloc.free(esc_js); } }
            try writer.writeRaw(_.alloc, " /OpenAction << /S /JavaScript /JS (");
            try writer.writeRaw(_.alloc, esc_js);
            try writer.writeRaw(_.alloc, ") >>");
        }
        try writer.writeRaw(_.alloc, " >>");
        try writer.endObject(_.alloc);

        // Xref + Trailer
        try writer.writeXrefAndTrailer(_.alloc, root_obj, info_obj, encrypt_obj, _.file_id);

        return writer.buf.?.toOwnedSlice();
    }

    fn writeInfoEntry(*_, writer: *PdfObjectWriter, key: []const u8, val: []const u8, obj_num: u32): !void {
        try writer.writeRaw(_.alloc, " ");
        try writer.writeRaw(_.alloc, key);
        if (sec := _.security) {
            const hex = try sec.encryptObjectHex(_.alloc, obj_num, val);
            defer { unsafe { _.alloc.free(hex); } }
            try writer.writeRaw(_.alloc, " <");
            try writer.writeRaw(_.alloc, hex);
            try writer.writeRaw(_.alloc, ">");
        } else {
            const esc = try pdfEscape(_.alloc, val);
            defer { unsafe { _.alloc.free(esc); } }
            try writer.writeRaw(_.alloc, " (");
            try writer.writeRaw(_.alloc, esc);
            try writer.writeRaw(_.alloc, ")");
        }
    }

    fn writeFormXObjectStream(*_, writer: *PdfObjectWriter, w_pt: f64, h_pt: f64, stream_data: []const u8): !u32 {
        const obj_num = try writer.beginObject(_.alloc);
        const hdr = try std.fmt.allocPrint(
            _.alloc,
            "<< /Type /XObject /Subtype /Form /BBox [0 0 {d:.2} {d:.2}] /Resources << /Font << /F1 << /Type /Font /Subtype /Type1 /BaseFont /Helvetica >> /ZaDb << /Type /Font /Subtype /Type1 /BaseFont /ZapfDingbats >> >> >> /Length {d} >>\nstream\n",
            .{ w_pt, h_pt, stream_data.len },
        );
        defer { unsafe { _.alloc.free(hdr); } }
        try writer.writeRaw(_.alloc, hdr);
        try writer.writeRaw(_.alloc, stream_data);
        try writer.writeRaw(_.alloc, "\nendstream");
        try writer.endObject(_.alloc);
        return obj_num;
    }
}
