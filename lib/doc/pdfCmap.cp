// Source: cp/lib/doc/pdfCmap.cp (PDF 1.4 Type0/CIDFontType2 ToUnicode CMap, UTF-8 CID Encoder & @page PageBoxConfig)
// Provides pure-CP ToUnicode CMap generation, CID /W width array serialization,
// UTF-8 -> big-endian 16-bit hex CID encoding, and CSS @page margin/CropBox/pagination transforms.

const std = @import("std");

/// Mapping entry linking a Unicode codepoint to its TrueType Glyph ID (GID)
/// and advance width in 1000-unit PDF em space.
pub struct PdfUnicodeGlyphEntry {
    codepoint: u32 = 0,
    gid: u16 = 0,
    width: u16 = 1000,
}

/// CSS `@page` box & margin configuration for print-grade pagination and clipping.
/// Dimensions are in PDF points (72 pt = 1 inch); `scale` converts CSS px to PDF pt
/// (e.g., `0.75` for 96 CSS px/in -> 72 PDF pt/in, or `1.0` for 1:1 point space).
pub struct PageBoxConfig {
    page_width: f64 = 595.28,
    page_height: f64 = 841.89,
    margin_top: f64 = 36.0,
    margin_right: f64 = 36.0,
    margin_bottom: f64 = 36.0,
    margin_left: f64 = 36.0,
    scale: f64 = 0.75,
    use_crop_box: bool = true,

    /// Standard A4 portrait page with 0.5-inch (36 pt) margins and 96->72 CSS scale (0.75).
    pub static fn a4(margin_top: f64, margin_right: f64, margin_bottom: f64, margin_left: f64): PageBoxConfig {
        return PageBoxConfig{
            page_width: 595.28,
            page_height: 841.89,
            margin_top: margin_top,
            margin_right: margin_right,
            margin_bottom: margin_bottom,
            margin_left: margin_left,
            scale: 0.75,
            use_crop_box: true,
        };
    }

    /// Standard US Letter portrait page with configurable `@page` margins.
    pub static fn letter(margin_top: f64, margin_right: f64, margin_bottom: f64, margin_left: f64): PageBoxConfig {
        return PageBoxConfig{
            page_width: 612.0,
            page_height: 792.0,
            margin_top: margin_top,
            margin_right: margin_right,
            margin_bottom: margin_bottom,
            margin_left: margin_left,
            scale: 0.75,
            use_crop_box: true,
        };
    }

    /// Returns printable content width in PDF points (`page_width - margin_left - margin_right`).
    pub fn printableWidth(): f64 {
        return _.page_width - _.margin_left - _.margin_right;
    }

    /// Returns printable content height in PDF points (`page_height - margin_top - margin_bottom`).
    pub fn printableHeight(): f64 {
        return _.page_height - _.margin_top - _.margin_bottom;
    }

    /// Validates that dimensions, margins, printable area, and scale are finite and positive.
    pub fn isValid(): bool {
        if (!std.math.isFinite(_.page_width) || !std.math.isFinite(_.page_height)
            || _.page_width <= 0.0 || _.page_height <= 0.0)
        {
            return false;
        }
        if (!std.math.isFinite(_.margin_top) || !std.math.isFinite(_.margin_right)
            || !std.math.isFinite(_.margin_bottom) || !std.math.isFinite(_.margin_left))
        {
            return false;
        }
        if (_.margin_top < 0.0 || _.margin_right < 0.0 || _.margin_bottom < 0.0 || _.margin_left < 0.0) {
            return false;
        }
        if (!std.math.isFinite(_.scale) || _.scale <= 0.0) {
            return false;
        }
        return _.printableWidth() > 0.0 && _.printableHeight() > 0.0;
    }

    /// Computes how many uniform pages are needed for a document of `doc_height_css` CSS pixels.
    pub fn uniformPageCount(doc_height_css: f64): usize {
        if (!_.isValid() || !std.math.isFinite(doc_height_css) || doc_height_css <= 0.0) {
            return 1;
        }
        const band_css_h = _.printableHeight() / _.scale;
        if (band_css_h <= 0.0) return 1;
        const pages_f = std.math.ceil(doc_height_css / band_css_h);
        if (!std.math.isFinite(pages_f) || pages_f < 1.0) return 1;
        return @as(usize, @intFromFloat(pages_f));
    }

    /// Returns the CSS vertical start offset (`band_start_y` in CSS px) for 0-based `page_idx`.
    pub fn pageBandStartCssY(page_idx: usize): f64 {
        if (!_.isValid()) return 0.0;
        const band_css_h = _.printableHeight() / _.scale;
        return (page_idx as f64) * band_css_h;
    }

    /// Converts a top-down CSS rectangle `(css_x, css_y, css_w, css_h)` relative to `band_start_y`
    /// into a bottom-up PDF `/Rect` `[x1, y1, x2, y2]` in PDF points.
    pub fn cssRectToPdfRect(css_x: f64, css_y: f64, css_w: f64, css_h: f64, band_start_y: f64): [4]f64 {
        const x1 = _.margin_left + css_x * _.scale;
        const x2 = x1 + css_w * _.scale;
        const local_y = css_y - band_start_y;
        const y_top = _.page_height - _.margin_top - local_y * _.scale;
        const y_bottom = y_top - css_h * _.scale;
        return [x1, y_bottom, x2, y_top];
    }

    /// Converts a top-down CSS Y coordinate relative to `band_start_y` into a bottom-up PDF Y coordinate.
    pub fn cssYToPdfY(css_y: f64, band_start_y: f64): f64 {
        return _.page_height - _.margin_top - (css_y - band_start_y) * _.scale;
    }
}

/// Decodes one UTF-8 codepoint starting at `bytes[pos.*]` and advances `pos.*`.
/// Returns `0xFFFD` on malformed byte sequences.
pub fn decodeUtf8NextCodepoint(bytes: []const u8, pos: *usize): u32 {
    const i = pos.*;
    if (i >= bytes.len) return 0;
    const b0: u32 = bytes[i] as u32;
    if (b0 < 0x80) {
        pos.* = i + 1;
        return b0;
    }
    if ((b0 & 0xE0) == 0xC0 && i + 1 < bytes.len) {
        const b1: u32 = bytes[i + 1] as u32;
        if ((b1 & 0xC0) == 0x80) {
            pos.* = i + 2;
            return ((b0 & 0x1F) << 6) | (b1 & 0x3F);
        }
    } else if ((b0 & 0xF0) == 0xE0 && i + 2 < bytes.len) {
        const b1: u32 = bytes[i + 1] as u32;
        const b2: u32 = bytes[i + 2] as u32;
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80) {
            pos.* = i + 3;
            return ((b0 & 0x0F) << 12) | ((b1 & 0x3F) << 6) | (b2 & 0x3F);
        }
    } else if ((b0 & 0xF8) == 0xF0 && i + 3 < bytes.len) {
        const b1: u32 = bytes[i + 1] as u32;
        const b2: u32 = bytes[i + 2] as u32;
        const b3: u32 = bytes[i + 3] as u32;
        if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80) {
            pos.* = i + 4;
            return ((b0 & 0x07) << 18) | ((b1 & 0x3F) << 12) | ((b2 & 0x3F) << 6) | (b3 & 0x3F);
        }
    }
    pos.* = i + 1;
    return 0xFFFD;
}

fn appendHexU16(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u16): bool {
    const hex = "0123456789ABCDEF";
    const buf: [4]u8 = [
        hex[((v >> 12) & 0x0F) as usize],
        hex[((v >> 8) & 0x0F) as usize],
        hex[((v >> 4) & 0x0F) as usize],
        hex[(v & 0x0F) as usize],
    ];
    out.appendSlice(alloc, buf[0..]) catch return false;
    return true;
}

fn appendCodepointUtf16Hex(out: *std.ArrayList(u8), alloc: std.mem.Allocator, cp: u32): bool {
    if (cp <= 0xFFFF) {
        return appendHexU16(out, alloc, cp as u16);
    }
    const v: u32 = cp - 0x10000;
    const hi: u16 = ((v >> 10) + 0xD800) as u16;
    const lo: u16 = ((v & 0x3FF) + 0xDC00) as u16;
    if (!appendHexU16(out, alloc, hi)) return false;
    return appendHexU16(out, alloc, lo);
}

fn appendUsizeRaw(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: usize): bool {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return false;
    out.appendSlice(alloc, s) catch return false;
    return true;
}

/// Looks up the GID for a Unicode `codepoint` in `entries`.
/// Returns `null` if not found.
pub fn lookupGlyphIdForCodepoint(entries: []const PdfUnicodeGlyphEntry, cp: u32): u16? {
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (entries[i].codepoint == cp) {
            return entries[i].gid;
        }
    }
    return null;
}

/// Encodes a UTF-8 string into a PDF big-endian 16-bit hexadecimal CID string `<XXXX...>`.
/// When `entries` is non-empty, each codepoint is mapped via `entries` (`codepoint -> gid`).
/// If a codepoint is not present in `entries` (or `entries` is empty), falls back to the BMP
/// 16-bit codepoint value (or `0xFFFD` for non-BMP unmapped codepoints).
pub fn appendUtf8AsCidHexString(
    out: *std.ArrayList(u8),
    alloc: std.mem.Allocator,
    utf8_text: []const u8,
    entries: []const PdfUnicodeGlyphEntry,
): bool {
    out.append(alloc, '<') catch return false;
    let pos: usize = 0;
    while (pos < utf8_text.len) {
        const cp = decodeUtf8NextCodepoint(utf8_text, &pos);
        let cid: u16 = 0;
        if (entries.len > 0) {
            if (gid := lookupGlyphIdForCodepoint(entries, cp)) {
                cid = gid;
            } else if (cp <= 0xFFFF) {
                cid = cp as u16;
            } else {
                cid = 0xFFFD;
            }
        } else {
            if (cp <= 0xFFFF) {
                cid = cp as u16;
            } else {
                cid = 0xFFFD;
            }
        }
        if (!appendHexU16(out, alloc, cid)) return false;
    }
    out.append(alloc, '>') catch return false;
    return true;
}

/// Builds a standard PDF 1.4 `/ToUnicode` CMap stream payload mapping CID (GID) -> Unicode
/// using `begincodespacerange` + batched `beginbfchar`/`endbfchar` (max 100 entries per block).
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn buildToUnicodeCmapStream(
    alloc: std.mem.Allocator,
    entries: []const PdfUnicodeGlyphEntry,
): ([]u8)? {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    const header =
        "/CIDInit /ProcSet findresource begin\n"
        ++ "12 dict begin\n"
        ++ "begincmap\n"
        ++ "/CIDSystemInfo << /Registry (Adobe) /Ordering (UCS) /Supplement 0 >> def\n"
        ++ "/CMapName /Adobe-Identity-UCS def\n"
        ++ "/CMapType 2 def\n"
        ++ "1 begincodespacerange\n"
        ++ "<0000> <FFFF>\n"
        ++ "endcodespacerange\n";
    out.appendSlice(alloc, header) catch return null;

    // Emit beginbfchar/endbfchar blocks (PDF spec max 100 entries per block)
    let idx: usize = 0;
    while (idx < entries.len) {
        const remain = entries.len - idx;
        const batch: usize = if (remain > 100) 100 else remain;
        if (!appendUsizeRaw(&out, alloc, batch)) return null;
        out.appendSlice(alloc, " beginbfchar\n") catch return null;

        let bi: usize = 0;
        while (bi < batch) : (bi += 1) {
            const e = entries[idx + bi];
            out.append(alloc, '<') catch return null;
            if (!appendHexU16(&out, alloc, e.gid)) return null;
            out.appendSlice(alloc, "> <") catch return null;
            if (!appendCodepointUtf16Hex(&out, alloc, e.codepoint)) return null;
            out.appendSlice(alloc, ">\n") catch return null;
        }
        out.appendSlice(alloc, "endbfchar\n") catch return null;
        idx += batch;
    }

    const footer =
        "endcmap\n"
        ++ "CMapName currentdict /CMap defineresource pop\n"
        ++ "end\n"
        ++ "end\n";
    out.appendSlice(alloc, footer) catch return null;

    return out.toOwnedSlice(alloc) catch return null;
}

/// Appends the PDF CIDFont `/W [...]` width array entries for `entries`.
/// Format: `gid [width]` for each unique GID in ascending GID order.
pub fn appendCidWidthsArray(
    out: *std.ArrayList(u8),
    alloc: std.mem.Allocator,
    entries: []const PdfUnicodeGlyphEntry,
): bool {
    out.append(alloc, '[') catch return false;
    if (entries.len > 0) {
        // Copy and sort by gid (insertion sort: fast and zero extra deps for typical glyph subsets)
        let sorted = alloc.dupe(PdfUnicodeGlyphEntry, entries) catch return false;
        defer alloc.free(sorted);

        let i: usize = 1;
        while (i < sorted.len) : (i += 1) {
            const key = sorted[i];
            let j: usize = i;
            while (j > 0 && sorted[j - 1].gid > key.gid) : (j -= 1) {
                sorted[j] = sorted[j - 1];
            }
            sorted[j] = key;
        }

        // Emit consecutive GID runs as `start_gid [w1 w2 ...]`
        let k: usize = 0;
        let first_run = true;
        while (k < sorted.len) {
            const start_gid = sorted[k].gid;
            if (!first_run) {
                out.append(alloc, ' ') catch return false;
            }
            first_run = false;
            if (!appendUsizeRaw(out, alloc, start_gid as usize)) return false;
            out.appendSlice(alloc, " [") catch return false;

            let expected_gid: u32 = start_gid as u32;
            let first_w = true;
            while (k < sorted.len && (sorted[k].gid as u32) == expected_gid) {
                if (!first_w) {
                    out.append(alloc, ' ') catch return false;
                }
                first_w = false;
                if (!appendUsizeRaw(out, alloc, sorted[k].width as usize)) return false;
                const cur_gid = sorted[k].gid;
                // Skip duplicate GIDs
                while (k < sorted.len && sorted[k].gid == cur_gid) : (k += 1) {}
                expected_gid += 1;
            }
            out.append(alloc, ']') catch return false;
        }
    }
    out.append(alloc, ']') catch return false;
    return true;
}

fn readU16BE(data: []const u8, off: usize): u16 {
    return ((data[off] as u16) << 8) | (data[off + 1] as u16);
}

fn readI16BE(data: []const u8, off: usize): i16 {
    const raw = readU16BE(data, off);
    if (raw >= 0x8000) {
        return ((raw as i32) - 65536) as i16;
    }
    return raw as i16;
}

fn readU32BE(data: []const u8, off: usize): u32 {
    return ((data[off] as u32) << 24)
        | ((data[off + 1] as u32) << 16)
        | ((data[off + 2] as u32) << 8)
        | (data[off + 3] as u32);
}

fn appendI32Raw(out: *std.ArrayList(u8), alloc: std.mem.Allocator, val: i32): bool {
    let buf: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{val}) catch return false;
    out.appendSlice(alloc, s) catch return false;
    return true;
}

/// Extracted TrueType font bounding-box & vertical metrics scaled to 1000-unit PDF em space.
pub struct PdfTtfMetrics {
    x_min: i32 = 0,
    y_min: i32 = -200,
    x_max: i32 = 1000,
    y_max: i32 = 800,
    ascent: i32 = 800,
    descent: i32 = -200,
    cap_height: i32 = 700,
}

/// Extracts `head` / `hhea` metrics from a raw TrueType/OpenType SFNT binary.
pub fn extractPdfTtfMetrics(ttf_bytes: []const u8): PdfTtfMetrics {
    let m = PdfTtfMetrics{};
    if (ttf_bytes.len < 12) return m;
    const ver = readU32BE(ttf_bytes, 0);
    if (ver != 0x00010000 && ver != 0x4F54544F && ver != 0x74727565) return m;
    const num_tables = readU16BE(ttf_bytes, 4) as usize;
    if (12 + num_tables * 16 > ttf_bytes.len) return m;

    let upem: i32 = 1000;
    let has_head = false;
    let hx0: i32 = 0;
    let hy0: i32 = -200;
    let hx1: i32 = 1000;
    let hy1: i32 = 800;
    let has_hhea = false;
    let hasc: i32 = 800;
    let hdesc: i32 = -200;

    let ti: usize = 0;
    while (ti < num_tables) : (ti += 1) {
        const rec_off = 12 + ti * 16;
        const t_off = readU32BE(ttf_bytes, rec_off + 8) as usize;
        const t_len = readU32BE(ttf_bytes, rec_off + 12) as usize;
        if (t_off > ttf_bytes.len || t_len > ttf_bytes.len - t_off) continue;

        if (ttf_bytes[rec_off] == 'h' && ttf_bytes[rec_off + 1] == 'e' && ttf_bytes[rec_off + 2] == 'a' && ttf_bytes[rec_off + 3] == 'd') {
            if (t_len >= 54 && readU32BE(ttf_bytes, t_off + 12) == 0x5F0F3CF5) {
                const raw_upem = readU16BE(ttf_bytes, t_off + 18) as i32;
                if (raw_upem > 0) {
                    upem = raw_upem;
                    hx0 = readI16BE(ttf_bytes, t_off + 36) as i32;
                    hy0 = readI16BE(ttf_bytes, t_off + 38) as i32;
                    hx1 = readI16BE(ttf_bytes, t_off + 40) as i32;
                    hy1 = readI16BE(ttf_bytes, t_off + 42) as i32;
                    has_head = true;
                }
            }
        } else if (ttf_bytes[rec_off] == 'h' && ttf_bytes[rec_off + 1] == 'h' && ttf_bytes[rec_off + 2] == 'e' && ttf_bytes[rec_off + 3] == 'a') {
            if (t_len >= 36) {
                hasc = readI16BE(ttf_bytes, t_off + 4) as i32;
                hdesc = readI16BE(ttf_bytes, t_off + 6) as i32;
                has_hhea = true;
            }
        }
    }

    if (has_head && upem > 0) {
        m.x_min = @divTrunc(hx0 * 1000, upem);
        m.y_min = @divTrunc(hy0 * 1000, upem);
        m.x_max = @divTrunc(hx1 * 1000, upem);
        m.y_max = @divTrunc(hy1 * 1000, upem);
    }
    if (has_hhea && upem > 0) {
        m.ascent = @divTrunc(hasc * 1000, upem);
        m.descent = @divTrunc(hdesc * 1000, upem);
        m.cap_height = @divTrunc(m.ascent * 7, 8);
    }
    return m;
}

/// Owned embedded Unicode Type0 / CIDFontType2 font descriptor.
pub struct PdfUnicodeFont {
    resource_name: []u8 = [],
    font_name: []u8 = [],
    ttf_bytes: []u8 = [],
    glyph_entries: []PdfUnicodeGlyphEntry = [],
}

/// Heap-stable registry of embedded Unicode Type0 fonts shared safely between `PdfDocument` and `PdfPage`.
pub struct PdfFontRegistry {
    unicode_fonts: std.ArrayList(PdfUnicodeFont) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (uf of _.unicode_fonts.items) {
            if (uf.resource_name.len > 0) alloc.free(uf.resource_name);
            if (uf.font_name.len > 0) alloc.free(uf.font_name);
            if (uf.ttf_bytes.len > 0) alloc.free(uf.ttf_bytes);
            if (uf.glyph_entries.len > 0) alloc.free(uf.glyph_entries);
        }
        _.unicode_fonts.deinit(alloc);
    }

    pub fn findEntries(font_resource: []const u8): ([]const PdfUnicodeGlyphEntry)? {
        const clean = if (font_resource.len > 0 && font_resource[0] == '/') font_resource[1..] else font_resource;
        for (uf of _.unicode_fonts.items) {
            const uf_clean = if (uf.resource_name.len > 0 && uf.resource_name[0] == '/') uf.resource_name[1..] else uf.resource_name;
            if (std.mem.eql(u8, uf_clean, clean)) {
                return uf.glyph_entries;
            }
        }
        return null;
    }
}

/// Serializes the 5 PDF objects of a Type0/CIDFontType2 composite font chain:
///   `type0_oid+0`: Type0 font (`/Encoding /Identity-H`, `/DescendantFonts`, `/ToUnicode`)
///   `type0_oid+1`: CIDFontType2 (`/CIDToGIDMap /Identity`, `/DW 1000`, `/W [...]`)
///   `type0_oid+2`: FontDescriptor (`/FontFile2`)
///   `type0_oid+3`: FontFile2 stream
///   `type0_oid+4`: ToUnicode CMap stream
pub fn writeUnicodeType0FontObjects(
    out: *std.ArrayList(u8),
    alloc: std.mem.Allocator,
    offsets: []usize,
    uf: PdfUnicodeFont,
    type0_oid: usize,
): bool {
    const cid_oid = type0_oid + 1;
    const desc_oid = type0_oid + 2;
    const stream_oid = type0_oid + 3;
    const cmap_oid = type0_oid + 4;
    const metrics = extractPdfTtfMetrics(uf.ttf_bytes);

    // +0: Type0 composite font dictionary
    offsets[type0_oid] = out.items.len;
    if (!appendUsizeRaw(out, alloc, type0_oid)) return false;
    out.appendSlice(alloc, " 0 obj\n<< /Type /Font /Subtype /Type0 /BaseFont /") catch return false;
    out.appendSlice(alloc, uf.font_name) catch return false;
    out.appendSlice(alloc, " /Encoding /Identity-H /DescendantFonts [") catch return false;
    if (!appendUsizeRaw(out, alloc, cid_oid)) return false;
    out.appendSlice(alloc, " 0 R] /ToUnicode ") catch return false;
    if (!appendUsizeRaw(out, alloc, cmap_oid)) return false;
    out.appendSlice(alloc, " 0 R >>\nendobj\n") catch return false;

    // +1: CIDFontType2 dictionary
    offsets[cid_oid] = out.items.len;
    if (!appendUsizeRaw(out, alloc, cid_oid)) return false;
    out.appendSlice(alloc, " 0 obj\n<< /Type /Font /Subtype /CIDFontType2 /BaseFont /") catch return false;
    out.appendSlice(alloc, uf.font_name) catch return false;
    out.appendSlice(alloc, " /CIDSystemInfo << /Registry (Adobe) /Ordering (Identity) /Supplement 0 >> /FontDescriptor ") catch return false;
    if (!appendUsizeRaw(out, alloc, desc_oid)) return false;
    out.appendSlice(alloc, " 0 R /CIDToGIDMap /Identity /DW 1000 /W ") catch return false;
    if (!appendCidWidthsArray(out, alloc, uf.glyph_entries)) return false;
    out.appendSlice(alloc, " >>\nendobj\n") catch return false;

    // +2: FontDescriptor dictionary
    offsets[desc_oid] = out.items.len;
    if (!appendUsizeRaw(out, alloc, desc_oid)) return false;
    out.appendSlice(alloc, " 0 obj\n<< /Type /FontDescriptor /FontName /") catch return false;
    out.appendSlice(alloc, uf.font_name) catch return false;
    out.appendSlice(alloc, " /Flags 4 /FontBBox [") catch return false;
    if (!appendI32Raw(out, alloc, metrics.x_min)) return false;
    out.append(alloc, ' ') catch return false;
    if (!appendI32Raw(out, alloc, metrics.y_min)) return false;
    out.append(alloc, ' ') catch return false;
    if (!appendI32Raw(out, alloc, metrics.x_max)) return false;
    out.append(alloc, ' ') catch return false;
    if (!appendI32Raw(out, alloc, metrics.y_max)) return false;
    out.appendSlice(alloc, "] /ItalicAngle 0 /Ascent ") catch return false;
    if (!appendI32Raw(out, alloc, metrics.ascent)) return false;
    out.appendSlice(alloc, " /Descent ") catch return false;
    if (!appendI32Raw(out, alloc, metrics.descent)) return false;
    out.appendSlice(alloc, " /CapHeight ") catch return false;
    if (!appendI32Raw(out, alloc, metrics.cap_height)) return false;
    out.appendSlice(alloc, " /StemV 80 /FontFile2 ") catch return false;
    if (!appendUsizeRaw(out, alloc, stream_oid)) return false;
    out.appendSlice(alloc, " 0 R >>\nendobj\n") catch return false;

    // +3: FontFile2 TrueType binary stream
    offsets[stream_oid] = out.items.len;
    if (!appendUsizeRaw(out, alloc, stream_oid)) return false;
    out.appendSlice(alloc, " 0 obj\n<< /Length ") catch return false;
    if (!appendUsizeRaw(out, alloc, uf.ttf_bytes.len)) return false;
    out.appendSlice(alloc, " /Length1 ") catch return false;
    if (!appendUsizeRaw(out, alloc, uf.ttf_bytes.len)) return false;
    out.appendSlice(alloc, " >>\nstream\n") catch return false;
    out.appendSlice(alloc, uf.ttf_bytes) catch return false;
    out.appendSlice(alloc, "\nendstream\nendobj\n") catch return false;

    // +4: ToUnicode CMap stream
    const cmap_bytes = buildToUnicodeCmapStream(alloc, uf.glyph_entries) orelse return false;
    defer alloc.free(cmap_bytes);
    offsets[cmap_oid] = out.items.len;
    if (!appendUsizeRaw(out, alloc, cmap_oid)) return false;
    out.appendSlice(alloc, " 0 obj\n<< /Length ") catch return false;
    if (!appendUsizeRaw(out, alloc, cmap_bytes.len)) return false;
    out.appendSlice(alloc, " >>\nstream\n") catch return false;
    out.appendSlice(alloc, cmap_bytes) catch return false;
    out.appendSlice(alloc, "\nendstream\nendobj\n") catch return false;

    return true;
}
