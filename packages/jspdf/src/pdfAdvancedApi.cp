// Pure CP port of jsPDF 4.2.1 Advanced API helpers: Form XObjects, Pattern Registry, Text Dimensions, and Coordinate Modes.
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import {
    Color,
    Matrix,
    GState,
    ShadingPattern,
    TilingPattern,
    PaintStyle,
    JsPdfError,
} from "./types.cp";
import {
    FormXObject,
    serializeShadingPatternDict,
    serializeTilingPatternDict,
} from "./graphics.cp";
import { JsPDF } from "./pdfCore.cp";

/// Dimensions of a rendered text block returned by `getTextDimensions`.
pub struct TextDimensions {
    w: f64,
    h: f64,
}

/// Compute width and height (in user units) of a text string (supports multi-line `\n` and `max_width`).
pub fn getTextDimensions(
    doc: *JsPDF,
    text_str: []const u8,
    font_size_opt: f64?,
    max_width: f64,
): !TextDimensions {
    const saved_size = doc.getFontSize();
    if (fs := font_size_opt) {
        doc.setFontSize(fs);
    }
    defer doc.setFontSize(saved_size);

    const lh_user = doc.getLineHeight() / doc.scale_factor;
    if (max_width > 0.0) {
        const lines = try doc.splitTextToSize(text_str, max_width);
        defer {
            for (l of lines) unsafe { doc.alloc.free(l); }
            unsafe { doc.alloc.free(lines); }
        }
        let max_w: f64 = 0.0;
        for (line of lines) {
            const lw = doc.getTextWidth(line);
            if (lw > max_w) max_w = lw;
        }
        return .{
            .w = max_w,
            .h = @as(f64, @floatFromInt(lines.len)) * lh_user,
        };
    }

    let max_w: f64 = 0.0;
    let line_count: usize = 0;
    let it = std.mem.splitScalar(u8, text_str, '\n');
    while (raw_line := it.next()) {
        const line = std.mem.trimEnd(u8, raw_line, "\r");
        const lw = doc.getTextWidth(line);
        if (lw > max_w) max_w = lw;
        line_count += 1;
    }
    if (line_count == 0) line_count = 1;
    return .{
        .w = max_w,
        .h = @as(f64, @floatFromInt(line_count)) * lh_user,
    };
}

/// Named pattern entry stored in a `PatternRegistry`.
pub struct RegisteredPattern {
    id: []u8,
    key: []u8,
    is_shading: bool,
    pdf_dict: []u8,
    object_number: u32 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { alloc.free(_.id); }
        if (_.key.len > 0) unsafe { alloc.free(_.key); }
        if (_.pdf_dict.len > 0) unsafe { alloc.free(_.pdf_dict); }
    }
}

/// Registry managing PDF ShadingPatterns (gradients) and TilingPatterns (repeating tiles).
pub struct PatternRegistry {
    patterns: ManagedVec<RegisteredPattern>? = null,

    pub static fn init(): PatternRegistry {
        return .{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.patterns != null) {
            let i: usize = 0;
            while (i < _.patterns.?.items.len) {
                _.patterns.?.items[i].deinit(alloc);
                i += 1;
            }
            _.patterns.?.deinit();
            _.patterns = null;
        }
    }

    pub fn addShadingPattern(*_, alloc: std.mem.Allocator, key: []const u8, pattern: ShadingPattern): ![]const u8 {
        if (_.patterns == null) {
            _.patterns = ManagedVec<RegisteredPattern>.init(alloc);
        }
        const idx = _.patterns.?.items.len;
        const id = try std.fmt.allocPrint(alloc, "P{d}", .{idx + 1});
        errdefer { unsafe { alloc.free(id); } }
        const key_copy = try unsafe { alloc.dupe(u8, key) };
        errdefer { unsafe { alloc.free(key_copy); } }
        const dict = try serializeShadingPatternDict(alloc, pattern);
        errdefer { unsafe { alloc.free(dict); } }

        try _.patterns.?.push(.{
            .id = id,
            .key = key_copy,
            .is_shading = true,
            .pdf_dict = dict,
        });
        return _.patterns.?.items[idx].id;
    }

    pub fn addTilingPattern(*_, alloc: std.mem.Allocator, key: []const u8, pattern: TilingPattern): ![]const u8 {
        if (_.patterns == null) {
            _.patterns = ManagedVec<RegisteredPattern>.init(alloc);
        }
        const idx = _.patterns.?.items.len;
        const id = try std.fmt.allocPrint(alloc, "P{d}", .{idx + 1});
        errdefer { unsafe { alloc.free(id); } }
        const key_copy = try unsafe { alloc.dupe(u8, key) };
        errdefer { unsafe { alloc.free(key_copy); } }
        const dict = try serializeTilingPatternDict(alloc, pattern);
        errdefer { unsafe { alloc.free(dict); } }

        try _.patterns.?.push(.{
            .id = id,
            .key = key_copy,
            .is_shading = false,
            .pdf_dict = dict,
        });
        return _.patterns.?.items[idx].id;
    }

    pub fn findByKey(key: []const u8): ([]const u8)? {
        if (_.patterns == null) return null;
        for (p of _.patterns.?.items) {
            if (std.mem.eql(u8, p.key, key)) return p.id;
        }
        return null;
    }

    pub fn count(): usize {
        if (_.patterns == null) return 0;
        return _.patterns.?.items.len;
    }
}

/// Reusable Form XObject recorder matching jsPDF `beginFormObject` / `endFormObject` / `doFormObject`.
pub struct FormXObjectRecorder {
    active: bool = false,
    bbox: [4]f64 = [ 0.0, 0.0, 100.0, 100.0 ],
    matrix: Matrix = Matrix.identity(),
    stream: OwnedBytes? = null,

    pub static fn init(): FormXObjectRecorder {
        return .{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.stream != null) {
            _.stream.?.deinit();
            _.stream = null;
        }
    }

    pub fn begin(*_, x: f64, y: f64, w: f64, h: f64, matrix: Matrix) {
        _.active = true;
        _.bbox = [ x, y, x + w, y + h ];
        _.matrix = matrix;
        if (_.stream != null) {
            _.stream.?.clearRetainingCapacity();
        }
    }

    pub fn appendOp(*_, alloc: std.mem.Allocator, op: []const u8): !void {
        if (!_.active) return JsPdfError.InvalidArgument;
        if (_.stream == null) {
            _.stream = OwnedBytes.init(alloc);
        }
        try _.stream.?.appendSlice(op);
        if (op.len == 0 or op[op.len - 1] != '\n') {
            try _.stream.?.appendByte('\n');
        }
    }

    pub fn finish(*_, alloc: std.mem.Allocator, id: []const u8, key: []const u8): !FormXObject {
        if (!_.active) return JsPdfError.InvalidArgument;
        _.active = false;
        const id_copy = try unsafe { alloc.dupe(u8, id) };
        errdefer { unsafe { alloc.free(id_copy); } }
        const key_copy = try unsafe { alloc.dupe(u8, key) };
        errdefer { unsafe { alloc.free(key_copy); } }
        let data: []u8 = &.{};
        if (_.stream != null) {
            data = try _.stream.?.toOwnedSlice();
        } else {
            let empty_buf = OwnedBytes.init(alloc);
            data = try empty_buf.toOwnedSlice();
        }
        return .{
            .id = id_copy,
            .key = key_copy,
            .bbox = _.bbox,
            .matrix = _.matrix,
            .stream = data,
        };
    }
}

/// Emit PDF `doFormObject` invocation (`q matrix cm /FoId Do Q`) into `doc`'s active page stream.
pub fn doFormObject(doc: *JsPDF, form_id: []const u8, matrix: Matrix): !void {
    try doc.saveGraphicsState();
    if (!matrix.isIdentity()) {
        try doc.setCurrentTransformationMatrix(matrix);
    }
    const op = try std.fmt.allocPrint(doc.alloc, "/{s} Do\n", .{form_id});
    defer { unsafe { doc.alloc.free(op); } }
    try doc.out(op);
    try doc.restoreGraphicsState();
}

/// Emit PDF `setFillPattern` (`/Pattern cs /P1 scn`) into `doc`'s active page stream.
pub fn setFillPattern(doc: *JsPDF, pattern_id: []const u8): !void {
    const op = try std.fmt.allocPrint(doc.alloc, "/Pattern cs /{s} scn\n", .{pattern_id});
    defer { unsafe { doc.alloc.free(op); } }
    try doc.out(op);
}

/// Emit PDF `setStrokePattern` (`/Pattern CS /P1 SCN`) into `doc`'s active page stream.
pub fn setStrokePattern(doc: *JsPDF, pattern_id: []const u8): !void {
    const op = try std.fmt.allocPrint(doc.alloc, "/Pattern CS /{s} SCN\n", .{pattern_id});
    defer { unsafe { doc.alloc.free(op); } }
    try doc.out(op);
}

/// Compute page-to-user-unit transform matrix for jsPDF `advancedAPI` mode.
pub fn buildAdvancedApiTransform(page_height_pt: f64, scale_factor: f64): Matrix {
    return Matrix.init(scale_factor, 0.0, 0.0, -scale_factor, 0.0, page_height_pt);
}

/// Enter `advancedAPI` coordinate mode (top-down user coordinates via CTM) on `doc`.
pub fn enterAdvancedApi(doc: *JsPDF): !void {
    if (doc.advanced_api_mode) return;
    try doc.saveGraphicsState();
    const page_h_pt = doc.getPageHeight() * doc.scale_factor;
    try doc.setCurrentTransformationMatrix(buildAdvancedApiTransform(page_h_pt, doc.scale_factor));
    doc.advanced_api_mode = true;
}

/// Exit `advancedAPI` coordinate mode back to `compatAPI` mode.
pub fn exitAdvancedApi(doc: *JsPDF): !void {
    if (!doc.advanced_api_mode) return;
    try doc.restoreGraphicsState();
    doc.advanced_api_mode = false;
}
