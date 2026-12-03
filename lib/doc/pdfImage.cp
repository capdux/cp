// Source: cp/lib/doc/pdfImage.cp (PDF 1.4 Image XObject Embedding: JPEG /DCTDecode & Raw RGB + Optional SMask)
// Supports embedding baseline/progressive JPEG streams and raw 24-bit RGB rasters
// with optional 8-bit grayscale /SMask alpha channels while preserving exact xref byte offsets.

const std = @import("std");

/// Pixel encoding format of an embedded PDF Image XObject.
pub enum PdfEmbeddedImageKind: u8 {
    Jpeg = 0,
    RawRgb = 1,
}

/// Internal owned representation of an embedded Image XObject in `PdfDocument`.
pub struct PdfEmbeddedImage {
    resource_name: []u8 = [],
    kind: PdfEmbeddedImageKind = PdfEmbeddedImageKind.RawRgb,
    width: u32 = 0,
    height: u32 = 0,
    data: []u8 = [],
    alpha_mask: []u8 = [],

    pub fn hasAlphaMask(): bool {
        return _.alpha_mask.len > 0;
    }

    pub fn objectCount(): usize {
        return if (_.alpha_mask.len > 0) usize(2) else usize(1);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.resource_name.len > 0) alloc.free(_.resource_name);
        if (_.data.len > 0) alloc.free(_.data);
        if (_.alpha_mask.len > 0) alloc.free(_.alpha_mask);
        _.resource_name = [];
        _.data = [];
        _.alpha_mask = [];
    }
}

/// Returns true if `jpeg_bytes` starts with the standard JPEG SOI marker (`0xFF 0xD8`).
pub fn isValidJpegBytes(jpeg_bytes: []const u8): bool {
    return jpeg_bytes.len >= 2 && jpeg_bytes[0] == 0xFF && jpeg_bytes[1] == 0xD8;
}

fn appendUsizeImg(out: *std.ArrayList(u8), alloc: std.mem.Allocator, val: usize): bool {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return false;
    out.appendSlice(alloc, s) catch return false;
    return true;
}

/// Writes the Image XObject (and optional `/SMask` soft-mask Image XObject) into `out`
/// and records exact object byte offsets in `offsets[img_oid]` (and `offsets[img_oid + 1]` if SMask).
pub fn writePdfEmbeddedImageObjects(
    out: *std.ArrayList(u8),
    alloc: std.mem.Allocator,
    offsets: []usize,
    img: PdfEmbeddedImage,
    img_oid: usize,
): bool {
    const has_smask = img.alpha_mask.len > 0;
    const smask_oid = img_oid + 1;

    // 1. Primary Image XObject
    offsets[img_oid] = out.items.len;
    if (!appendUsizeImg(out, alloc, img_oid)) return false;
    out.appendSlice(alloc, " 0 obj\n<< /Type /XObject /Subtype /Image /Width ") catch return false;
    if (!appendUsizeImg(out, alloc, img.width as usize)) return false;
    out.appendSlice(alloc, " /Height ") catch return false;
    if (!appendUsizeImg(out, alloc, img.height as usize)) return false;
    out.appendSlice(alloc, " /ColorSpace /DeviceRGB /BitsPerComponent 8") catch return false;

    if (img.kind == PdfEmbeddedImageKind.Jpeg) {
        out.appendSlice(alloc, " /Filter /DCTDecode") catch return false;
    }
    if (has_smask) {
        out.appendSlice(alloc, " /SMask ") catch return false;
        if (!appendUsizeImg(out, alloc, smask_oid)) return false;
        out.appendSlice(alloc, " 0 R") catch return false;
    }

    out.appendSlice(alloc, " /Length ") catch return false;
    if (!appendUsizeImg(out, alloc, img.data.len)) return false;
    out.appendSlice(alloc, " >>\nstream\n") catch return false;
    out.appendSlice(alloc, img.data) catch return false;
    out.appendSlice(alloc, "\nendstream\nendobj\n") catch return false;

    // 2. Optional 8-bit grayscale SMask alpha channel XObject
    if (has_smask) {
        offsets[smask_oid] = out.items.len;
        if (!appendUsizeImg(out, alloc, smask_oid)) return false;
        out.appendSlice(alloc, " 0 obj\n<< /Type /XObject /Subtype /Image /Width ") catch return false;
        if (!appendUsizeImg(out, alloc, img.width as usize)) return false;
        out.appendSlice(alloc, " /Height ") catch return false;
        if (!appendUsizeImg(out, alloc, img.height as usize)) return false;
        out.appendSlice(alloc, " /ColorSpace /DeviceGray /BitsPerComponent 8 /Length ") catch return false;
        if (!appendUsizeImg(out, alloc, img.alpha_mask.len)) return false;
        out.appendSlice(alloc, " >>\nstream\n") catch return false;
        out.appendSlice(alloc, img.alpha_mask) catch return false;
        out.appendSlice(alloc, "\nendstream\nendobj\n") catch return false;
    }

    return true;
}
