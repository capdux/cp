// Source: cp/lib/doc/pdfLayout.cp (Typst/krilla-style Physical-mm PDF Layout, CJK Kinsoku Line-Wrapping & Cross-Page Seal Engine)
// High-level pure-CP layout & official seal primitives built directly on top of `pdfWriter.cp`.
// Provides:
//   1. Exact physical millimeter <-> PDF point geometry (`mmToPt`, `ptToMm`, `topMmToPdfY`, `PdfPagePreset`, `MmRect`, `MmMargins`, `MmPoint`).
//   2. UTF-8 CJK + mixed-Latin line wrapping with Kinsoku Shori (避头尾标点禁则) squeeze/backtrack rules.
//   3. Mobile 115mm WeChat-readable & A4 flowing Markdown -> PDF typesetter (`FlowPdfDoc`, `FlowLayoutConfig`, `renderMarkdownToPdf`).
//   4. Sub-0.01mm physical vector seal rendering (`SealSpec`, `drawPhysicalSealAtMm`) and multi-page
//      cross-page binding seal slicing (`computeCrossPageSealSlices`, `applyCrossPageSealToDoc`) with exact `q ... re W n ... Q` clipping.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    PdfError, PdfFont, PageSize, PdfPage, PdfDocument, PdfRgb,
    decodeUtf8NextCodepoint,
} from "./pdfWriter.cp";

// ============================================================================
// 1. Physical Millimeter Units & Page Specification Primitives (Typst / krilla)
// ============================================================================

/// Exact PostScript/PDF points per inch, millimeters per inch, and unit conversion factors.
pub const PT_PER_INCH: f64 = 72.0;
pub const MM_PER_INCH: f64 = 25.4;
pub const PT_PER_MM: f64 = 72.0 / 25.4;
pub const MM_PER_PT: f64 = 25.4 / 72.0;

/// Standard physical page dimensions in millimeters.
pub const A4_WIDTH_MM: f64 = 210.0;
pub const A4_HEIGHT_MM: f64 = 297.0;
pub const LETTER_WIDTH_MM: f64 = 215.9;
pub const LETTER_HEIGHT_MM: f64 = 279.4;
pub const MOBILE_WECHAT_WIDTH_MM: f64 = 115.0;
pub const MOBILE_WECHAT_HEIGHT_MM: f64 = 200.0;

/// Converts millimeters to PDF points (`mm * 72.0 / 25.4`).
pub fn mmToPt(mm: f64): f64 { return mm * PT_PER_INCH / MM_PER_INCH; }

/// Converts PDF points to millimeters (`pt * 25.4 / 72.0`).
pub fn ptToMm(pt: f64): f64 { return pt * MM_PER_INCH / PT_PER_INCH; }

/// Converts top-left origin Y (mm) into bottom-left origin PDF Y (pt).
pub fn topMmToPdfY(page_h_mm: f64, y_mm: f64): f64 { return mmToPt(page_h_mm - y_mm); }

/// Converts bottom-left origin PDF Y (pt) back into top-left origin Y (mm).
pub fn pdfYToTopMm(page_h_mm: f64, pdf_y_pt: f64): f64 { return page_h_mm - ptToMm(pdf_y_pt); }

/// Converts a top-left origin box (`top_y_mm`, `height_mm`) into its bottom edge PDF Y (pt).
pub fn topRectMmToPdfY(page_h_mm: f64, top_y_mm: f64, height_mm: f64): f64 {
    return mmToPt(page_h_mm - top_y_mm - height_mm);
}

/// Physical 2D point in millimeters using top-left page origin.
pub struct MmPoint {
    x_mm: f64 = 0.0,
    y_mm: f64 = 0.0,

    pub static fn init(x_mm: f64, y_mm: f64): MmPoint { return MmPoint{ x_mm: x_mm, y_mm: y_mm }; }
    pub fn isValid(): bool { return std.math.isFinite(_.x_mm) && std.math.isFinite(_.y_mm); }
    pub fn toPdfX(): f64 { return mmToPt(_.x_mm); }
    pub fn toPdfY(page_h_mm: f64): f64 { return topMmToPdfY(page_h_mm, _.y_mm); }

    pub fn isWithinPage(page_w_mm: f64, page_h_mm: f64): bool {
        if (!_.isValid() || !std.math.isFinite(page_w_mm) || !std.math.isFinite(page_h_mm)) return false;
        return _.x_mm >= 0.0 && _.y_mm >= 0.0 && _.x_mm <= page_w_mm + 1e-6 && _.y_mm <= page_h_mm + 1e-6;
    }
}

/// Page margins specified in physical millimeters.
pub struct MmMargins {
    top_mm: f64 = 20.0,
    right_mm: f64 = 20.0,
    bottom_mm: f64 = 20.0,
    left_mm: f64 = 20.0,

    pub static fn init(top_mm: f64, right_mm: f64, bottom_mm: f64, left_mm: f64): MmMargins {
        return MmMargins{ top_mm: top_mm, right_mm: right_mm, bottom_mm: bottom_mm, left_mm: left_mm };
    }
    pub static fn uniform(m_mm: f64): MmMargins {
        return MmMargins{ top_mm: m_mm, right_mm: m_mm, bottom_mm: m_mm, left_mm: m_mm };
    }
    pub static fn symmetric(vertical_mm: f64, horizontal_mm: f64): MmMargins {
        return MmMargins{ top_mm: vertical_mm, right_mm: horizontal_mm, bottom_mm: vertical_mm, left_mm: horizontal_mm };
    }
    /// Standard A4 document margins (22mm top/bottom, 20mm left/right).
    pub static fn a4Standard(): MmMargins {
        return MmMargins{ top_mm: 22.0, right_mm: 20.0, bottom_mm: 22.0, left_mm: 20.0 };
    }
    /// Compact mobile WeChat narrow-page margins (9mm top, 6.5mm sides, 11mm bottom).
    pub static fn mobileCompact(): MmMargins {
        return MmMargins{ top_mm: 9.0, right_mm: 6.5, bottom_mm: 11.0, left_mm: 6.5 };
    }

    pub fn isValid(): bool {
        return std.math.isFinite(_.top_mm) && std.math.isFinite(_.right_mm)
            && std.math.isFinite(_.bottom_mm) && std.math.isFinite(_.left_mm)
            && _.top_mm >= 0.0 && _.right_mm >= 0.0 && _.bottom_mm >= 0.0 && _.left_mm >= 0.0;
    }

    pub fn fitsIn(page_w_mm: f64, page_h_mm: f64): bool {
        if (!_.isValid() || !std.math.isFinite(page_w_mm) || !std.math.isFinite(page_h_mm)) return false;
        return (_.left_mm + _.right_mm) < page_w_mm && (_.top_mm + _.bottom_mm) < page_h_mm;
    }
}

/// Physical rectangle in millimeters using top-left origin (`x_mm`, `y_mm`, `w_mm`, `h_mm`).
pub struct MmRect {
    x_mm: f64 = 0.0,
    y_mm: f64 = 0.0,
    w_mm: f64 = 0.0,
    h_mm: f64 = 0.0,

    pub static fn init(x_mm: f64, y_mm: f64, w_mm: f64, h_mm: f64): MmRect {
        return MmRect{ x_mm: x_mm, y_mm: y_mm, w_mm: w_mm, h_mm: h_mm };
    }
    pub fn rightMm(): f64 { return _.x_mm + _.w_mm; }
    pub fn bottomMm(): f64 { return _.y_mm + _.h_mm; }

    pub fn isValid(): bool {
        return std.math.isFinite(_.x_mm) && std.math.isFinite(_.y_mm)
            && std.math.isFinite(_.w_mm) && std.math.isFinite(_.h_mm)
            && _.w_mm >= 0.0 && _.h_mm >= 0.0;
    }

    pub fn isWithinPage(page_w_mm: f64, page_h_mm: f64): bool {
        if (!_.isValid() || !std.math.isFinite(page_w_mm) || !std.math.isFinite(page_h_mm)) return false;
        return _.x_mm >= -1e-6 && _.y_mm >= -1e-6
            && _.rightMm() <= page_w_mm + 1e-6 && _.bottomMm() <= page_h_mm + 1e-6;
    }

    pub fn containsPoint(pt: MmPoint): bool {
        if (!_.isValid() || !pt.isValid()) return false;
        return pt.x_mm >= _.x_mm && pt.x_mm <= _.rightMm() && pt.y_mm >= _.y_mm && pt.y_mm <= _.bottomMm();
    }

    pub fn inset(margins: MmMargins): MmRect ! PdfError {
        if (!_.isValid() || !margins.isValid()) return PdfError.InvalidArgument;
        const nw = _.w_mm - margins.left_mm - margins.right_mm;
        const nh = _.h_mm - margins.top_mm - margins.bottom_mm;
        if (nw <= 0.0 || nh <= 0.0) return PdfError.InvalidArgument;
        return MmRect{ x_mm: _.x_mm + margins.left_mm, y_mm: _.y_mm + margins.top_mm, w_mm: nw, h_mm: nh };
    }

    /// Converts to PDF bottom-left `[x_pt, bottom_y_pt, w_pt, h_pt]`.
    pub fn toPdfCoords(page_h_mm: f64): [4]f64 {
        return [mmToPt(_.x_mm), topRectMmToPdfY(page_h_mm, _.y_mm, _.h_mm), mmToPt(_.w_mm), mmToPt(_.h_mm)];
    }
}

/// Page preset category identifier.
pub enum PdfPagePresetKind: u8 {
    A4 = 0,
    A4Landscape = 1,
    Letter = 2,
    Mobile115mm = 3,
    CustomMm = 4,
}

/// Typst/krilla-style physical millimeter page specification.
pub struct PdfPagePreset {
    kind: PdfPagePresetKind = PdfPagePresetKind.A4,
    width_mm: f64 = A4_WIDTH_MM,
    height_mm: f64 = A4_HEIGHT_MM,

    /// Standard ISO A4 portrait (210 x 297 mm).
    pub static fn A4(): PdfPagePreset {
        return PdfPagePreset{ kind: PdfPagePresetKind.A4, width_mm: A4_WIDTH_MM, height_mm: A4_HEIGHT_MM };
    }
    /// Standard ISO A4 landscape (297 x 210 mm).
    pub static fn A4Landscape(): PdfPagePreset {
        return PdfPagePreset{ kind: PdfPagePresetKind.A4Landscape, width_mm: A4_HEIGHT_MM, height_mm: A4_WIDTH_MM };
    }
    /// Standard US Letter portrait (215.9 x 279.4 mm).
    pub static fn Letter(): PdfPagePreset {
        return PdfPagePreset{ kind: PdfPagePresetKind.Letter, width_mm: LETTER_WIDTH_MM, height_mm: LETTER_HEIGHT_MM };
    }
    /// Mobile WeChat-readable narrow page (115 x 200 mm).
    pub static fn Mobile115mm(): PdfPagePreset {
        return PdfPagePreset{ kind: PdfPagePresetKind.Mobile115mm, width_mm: MOBILE_WECHAT_WIDTH_MM, height_mm: MOBILE_WECHAT_HEIGHT_MM };
    }
    /// Mobile WeChat-readable narrow page with custom height (`115 x height_mm`).
    pub static fn Mobile115mmWithHeight(height_mm: f64): PdfPagePreset {
        return PdfPagePreset{ kind: PdfPagePresetKind.Mobile115mm, width_mm: MOBILE_WECHAT_WIDTH_MM, height_mm: height_mm };
    }
    /// Custom physical page size in millimeters (`w_mm x h_mm`).
    pub static fn CustomMm(w_mm: f64, h_mm: f64): PdfPagePreset {
        return PdfPagePreset{ kind: PdfPagePresetKind.CustomMm, width_mm: w_mm, height_mm: h_mm };
    }

    pub fn isValid(): bool {
        return std.math.isFinite(_.width_mm) && std.math.isFinite(_.height_mm) && _.width_mm > 0.0 && _.height_mm > 0.0;
    }
    pub fn toPageSize(): PageSize { return PageSize.custom(mmToPt(_.width_mm), mmToPt(_.height_mm)); }
    pub fn pageRect(): MmRect { return MmRect{ x_mm: 0.0, y_mm: 0.0, w_mm: _.width_mm, h_mm: _.height_mm }; }

    pub fn contentRect(margins: MmMargins): MmRect ! PdfError {
        if (!_.isValid() || !margins.fitsIn(_.width_mm, _.height_mm)) return PdfError.InvalidArgument;
        return _.pageRect().inset(margins);
    }
}

// ============================================================================
// 2. CJK Smart Line-Wrapping & Kinsoku Shori (避头尾标点禁则) Engine
// ============================================================================

/// Returns true if `cp` is a fullwidth CJK ideograph, kana, hangul, or fullwidth CJK symbol/punctuation.
pub fn isCjkCodepoint(cp: u32): bool {
    if ((cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0x3400 && cp <= 0x4DBF)) return true; // CJK Unified + Ext A
    if ((cp >= 0x3000 && cp <= 0x30FF) || (cp >= 0x3100 && cp <= 0x312F)) return true; // CJK Punct, Kana, Bopomofo
    if ((cp >= 0xAC00 && cp <= 0xD7AF) || (cp >= 0xF900 && cp <= 0xFAFF)) return true; // Hangul + Compat Ideographs
    if ((cp >= 0xFE30 && cp <= 0xFE4F) || (cp >= 0xFF01 && cp <= 0xFF60)) return true; // Compat Forms + Fullwidth
    if ((cp >= 0xFFE0 && cp <= 0xFFE6) || (cp >= 0x20000 && cp <= 0x2CEAF)) return true; // Fullwidth Sym + Ext B-F
    return cp == 0x2014 || cp == 0x2018 || cp == 0x2019 || cp == 0x201C || cp == 0x201D || cp == 0x2026 || cp == 0x00B7;
}

/// Kinsoku Shori line-start forbidden punctuation (行首禁则: `，。、；：！？）》】」』”’…—·％` and ASCII `,.;:!?)]}%`).
pub fn isLineStartForbidden(cp: u32): bool {
    return switch (cp) {
        0xFF0C, 0x3002, 0x3001, 0xFF1B, 0xFF1A, 0xFF01, 0xFF1F, // ，。、；：！？
        0xFF09, 0x300B, 0x3011, 0x300D, 0x300F, 0x3009, 0x3015, // ）》】」』〉〕
        0xFF5D, 0xFF3D, 0x201D, 0x2019, 0x2026, 0x2014, 0x00B7, // ｝］”’…—·
        0xFF5E, 0xFF05, 0x2103, 0x2030,                         // ～％℃‰
        ',', '.', ';', ':', '!', '?', ')', ']', '}', '%' => true,
        else => false,
    };
}

/// Kinsoku Shori line-end forbidden punctuation (行尾禁则: `（《【「『“‘¥￥＄` and ASCII `([{$`).
pub fn isLineEndForbidden(cp: u32): bool {
    return switch (cp) {
        0xFF08, 0x300A, 0x3010, 0x300C, 0x300E, 0x3008, 0x3014, // （《【「『〈〔
        0xFF5B, 0xFF3B, 0x201C, 0x2018, 0x00A5, 0xFFE5, 0xFF04, 0xFF03, // ｛［“‘¥￥＄＃
        '(', '[', '{', '$' => true,
        else => false,
    };
}

/// Estimates advance width of a Unicode codepoint in PDF points.
/// Fullwidth CJK uses `font_size_pt * cjk_ratio`; ASCII uses Helvetica proportional widths.
pub fn estimateCodepointWidthPt(cp: u32, font_size_pt: f64, cjk_ratio: f64): f64 {
    if (cp == '\t') return font_size_pt * 1.12;
    if (cp == ' ') return font_size_pt * 0.28;
    if (isCjkCodepoint(cp)) return font_size_pt * cjk_ratio;
    if (cp < 0x80) {
        const ratio: f64 = switch (cp) {
            'i', 'l', 'I', '!', '|', '.', ',', ':', ';', '\'', '`' => 0.28,
            'f', 'j', 'r', 't', '(', ')', '[', ']', '{', '}', '/', '\\', '-', '"' => 0.34,
            'M', 'W' => 0.84,
            'm', 'w', '@', '%' => 0.82,
            '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '+', '=', '<', '>', '#', '$', '&', '*', '^', '~', '_' => 0.56,
            else => if (cp >= 'A' && cp <= 'Z') 0.67 else if (cp >= 'a' && cp <= 'z') 0.53 else 0.50,
        };
        return font_size_pt * ratio;
    }
    if (cp <= 0x024F) return font_size_pt * 0.55;
    return font_size_pt * 0.78 * cjk_ratio;
}

/// Measures the total rendered width of UTF-8 `text` in physical millimeters.
pub fn measureTextWidthMm(text: []const u8, font_size_pt: f64, cjk_ratio: f64): f64 {
    let pos: usize = 0;
    let total_pt: f64 = 0.0;
    while (pos < text.len) {
        const cp = decodeUtf8NextCodepoint(text, &pos);
        if (cp == '\r' || cp == '\n') continue;
        total_pt += estimateCodepointWidthPt(cp, font_size_pt, cjk_ratio);
    }
    return ptToMm(total_pt);
}

/// One wrapped output line returned by `wrapCjkLines` (`text` borrows zero-copy from input).
pub struct WrappedLine {
    text: []const u8 = "",
    byte_start: usize = 0,
    byte_end: usize = 0,
    width_mm: f64 = 0.0,
    is_paragraph_end: bool = false,
    kinsoku_adjusted: bool = false,
}

struct CodepointToken {
    cp: u32 = 0,
    byte_start: usize = 0,
    byte_end: usize = 0,
    width_mm: f64 = 0.0,
    is_latin_word: bool = false,
    is_space: bool = false,
}

fn isAsciiLatinWordChar(cp: u32): bool {
    return (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z')
        || (cp >= '0' && cp <= '9') || cp == '_' || cp == '\'' || cp == '-'
        || (cp >= 0x00C0 && cp <= 0x024F);
}

fn sumTokenWidths(tokens: []const CodepointToken, start: usize, end: usize): f64 {
    let w: f64 = 0.0;
    let i: usize = start;
    while (i < end) : (i += 1) { w += tokens[i].width_mm; }
    return w;
}

fn wrapSingleParagraph(
    alloc: std.mem.Allocator,
    full_text: []const u8,
    para_start: usize,
    para_end: usize,
    max_width_mm: f64,
    font_size_pt: f64,
    cjk_ratio: f64,
    out: *ManagedVec<WrappedLine>,
): void ! PdfError {
    if (para_start >= para_end) {
        out.push(WrappedLine{
            text: full_text[para_start..para_start], byte_start: para_start, byte_end: para_start,
            width_mm: 0.0, is_paragraph_end: true, kinsoku_adjusted: false,
        }) catch return PdfError.OutOfMemory;
        return;
    }

    let tokens = ManagedVec<CodepointToken>.init(alloc);
    const para_slice = full_text[para_start..para_end];
    let pos: usize = 0;
    while (pos < para_slice.len) {
        const s_off = pos;
        const cp = decodeUtf8NextCodepoint(para_slice, &pos);
        tokens.push(CodepointToken{
            cp: cp, byte_start: para_start + s_off, byte_end: para_start + pos,
            width_mm: ptToMm(estimateCodepointWidthPt(cp, font_size_pt, cjk_ratio)),
            is_latin_word: isAsciiLatinWordChar(cp),
            is_space: cp == ' ' || cp == '\t',
        }) catch return PdfError.OutOfMemory;
    }

    const tok_slice = tokens.asSlice();
    const total_toks = tok_slice.len;
    const squeeze_slack_mm = ptToMm(font_size_pt * cjk_ratio) * 0.52;

    let line_start: usize = 0;
    while (line_start < total_toks) {
        if (line_start > 0) {
            while (line_start < total_toks && tok_slice[line_start].is_space) { line_start += 1; }
            if (line_start >= total_toks) break;
        }

        let cur: usize = line_start;
        let cur_w: f64 = 0.0;
        let broke_early = false;

        while (cur < total_toks) {
            if (tok_slice[cur].is_latin_word) {
                let word_end: usize = cur + 1;
                let word_w: f64 = tok_slice[cur].width_mm;
                while (word_end < total_toks && tok_slice[word_end].is_latin_word) {
                    word_w += tok_slice[word_end].width_mm;
                    word_end += 1;
                }
                if (cur > line_start && cur_w + word_w > max_width_mm + 1e-6) {
                    broke_early = true;
                    break;
                }
                if (cur == line_start && word_w > max_width_mm + 1e-6) {
                    while (cur < word_end) {
                        if (cur > line_start && cur_w + tok_slice[cur].width_mm > max_width_mm + 1e-6) {
                            broke_early = true;
                            break;
                        }
                        cur_w += tok_slice[cur].width_mm;
                        cur += 1;
                    }
                    if (broke_early) break;
                } else {
                    cur_w += word_w;
                    cur = word_end;
                }
            } else {
                const tw = tok_slice[cur].width_mm;
                if (cur > line_start && cur_w + tw > max_width_mm + 1e-6) {
                    broke_early = true;
                    break;
                }
                cur_w += tw;
                cur += 1;
            }
        }

        let split: usize = cur;
        let kinsoku_adj = false;

        if (broke_early && split < total_toks) {
            // Rule A: Line-start forbidden punctuation (行首禁则) — squeeze or push back
            if (isLineStartForbidden(tok_slice[split].cp)) {
                const squeezed_w = cur_w + tok_slice[split].width_mm;
                if (squeezed_w <= max_width_mm + squeeze_slack_mm) {
                    split += 1;
                    cur_w = squeezed_w;
                    kinsoku_adj = true;
                } else if (split > line_start + 1) {
                    let back: usize = split - 1;
                    if (tok_slice[back].is_latin_word) {
                        while (back > line_start + 1 && tok_slice[back - 1].is_latin_word) { back -= 1; }
                    }
                    if (back > line_start) {
                        split = back;
                        kinsoku_adj = true;
                    }
                }
            }
            // Rule B: Line-end forbidden punctuation (行尾禁则) — push opening mark to next line
            let steps: usize = 0;
            while (split > line_start + 1 && steps < 4 && isLineEndForbidden(tok_slice[split - 1].cp)) {
                split -= 1;
                steps += 1;
                kinsoku_adj = true;
            }
        }

        if (split <= line_start) split = line_start + 1;

        let emit_end: usize = split;
        if (split < total_toks) {
            while (emit_end > line_start && tok_slice[emit_end - 1].is_space) { emit_end -= 1; }
            if (emit_end == line_start) emit_end = split;
        }

        const b_start = tok_slice[line_start].byte_start;
        const b_end = tok_slice[emit_end - 1].byte_end;
        out.push(WrappedLine{
            text: full_text[b_start..b_end], byte_start: b_start, byte_end: b_end,
            width_mm: sumTokenWidths(tok_slice, line_start, emit_end),
            is_paragraph_end: split >= total_toks, kinsoku_adjusted: kinsoku_adj,
        }) catch return PdfError.OutOfMemory;
        line_start = split;
    }
}

/// Wraps UTF-8 `text` into physical lines fitting `max_width_mm` (mm), keeping Latin words intact
/// and enforcing CJK Kinsoku Shori (避头尾标点禁则). Returned slices borrow directly from `text`.
pub fn wrapCjkLines(
    alloc: std.mem.Allocator,
    text: []const u8,
    max_width_mm: f64,
    font_size_pt: f64,
    cjk_ratio: f64,
): ManagedVec<WrappedLine> ! PdfError {
    if (!std.math.isFinite(max_width_mm) || max_width_mm <= 0.0
        || !std.math.isFinite(font_size_pt) || font_size_pt <= 0.0
        || !std.math.isFinite(cjk_ratio) || cjk_ratio <= 0.0)
    {
        return PdfError.InvalidArgument;
    }
    let lines = ManagedVec<WrappedLine>.init(alloc);
    if (text.len == 0) return lines;

    let p_start: usize = 0;
    let i: usize = 0;
    while (i <= text.len) : (i += 1) {
        if (i == text.len || text[i] == '\n') {
            let p_end = i;
            if (p_end > p_start && text[p_end - 1] == '\r') p_end -= 1;
            wrapSingleParagraph(alloc, text, p_start, p_end, max_width_mm, font_size_pt, cjk_ratio, &lines)?;
            p_start = i + 1;
        }
    }
    return lines;
}

// ============================================================================
// 3. Mobile 115mm WeChat-Readable & A4 Flowing Markdown -> PDF Typesetter
// ============================================================================

/// Layout & typography configuration for `FlowPdfDoc` and `renderMarkdownToPdf`.
pub struct FlowLayoutConfig {
    page_preset: PdfPagePreset = PdfPagePreset.A4(),
    margins: MmMargins = MmMargins.a4Standard(),
    body_font: PdfFont = PdfFont.Helvetica,
    bold_font: PdfFont = PdfFont.HelveticaBold,
    mono_font: PdfFont = PdfFont.Courier,
    unicode_font_res: ([]const u8)? = null,
    body_size_pt: f64 = 10.5,
    h1_size_pt: f64 = 18.0,
    h2_size_pt: f64 = 14.5,
    h3_size_pt: f64 = 12.0,
    line_height_factor: f64 = 1.50,
    paragraph_spacing_mm: f64 = 3.4,
    cjk_width_ratio: f64 = 1.0,
    show_header: bool = true,
    show_footer_page_num: bool = true,
    header_text: []const u8 = "",
    footer_prefix: []const u8 = "Page ",
    text_color: PdfRgb = PdfRgb{ r: 0.10, g: 0.12, b: 0.16 },
    muted_color: PdfRgb = PdfRgb{ r: 0.45, g: 0.48, b: 0.54 },
    accent_color: PdfRgb = PdfRgb{ r: 0.12, g: 0.34, b: 0.64 },
    rule_color: PdfRgb = PdfRgb{ r: 0.82, g: 0.85, b: 0.89 },
    table_header_bg: PdfRgb = PdfRgb{ r: 0.94, g: 0.96, b: 0.98 },
    code_bg: PdfRgb = PdfRgb{ r: 0.96, g: 0.96, b: 0.97 },

    /// Preset tuned for 115mm WeChat mobile PDF reading (115 x 200mm, comfortable readable type).
    pub static fn mobileWechat115mm(): FlowLayoutConfig {
        return FlowLayoutConfig{
            page_preset: PdfPagePreset.Mobile115mm(),
            margins: MmMargins.mobileCompact(),
            body_size_pt: 11.5, h1_size_pt: 16.5, h2_size_pt: 14.0, h3_size_pt: 12.5,
            line_height_factor: 1.60, paragraph_spacing_mm: 3.0,
            show_header: false, show_footer_page_num: true, footer_prefix: "",
            accent_color: PdfRgb{ r: 0.08, g: 0.42, b: 0.30 },
            table_header_bg: PdfRgb{ r: 0.93, g: 0.96, b: 0.95 },
        };
    }

    /// Mobile 115mm WeChat preset with custom page height in millimeters.
    pub static fn mobileWechat115mmWithHeight(height_mm: f64): FlowLayoutConfig {
        let cfg = FlowLayoutConfig.mobileWechat115mm();
        cfg.page_preset = PdfPagePreset.Mobile115mmWithHeight(height_mm);
        return cfg;
    }

    /// Preset tuned for standard ISO A4 documents (210 x 297mm).
    pub static fn a4Standard(): FlowLayoutConfig {
        return FlowLayoutConfig{};
    }

    pub fn isValid(): bool {
        if (!_.page_preset.isValid() || !_.margins.fitsIn(_.page_preset.width_mm, _.page_preset.height_mm)) return false;
        return std.math.isFinite(_.body_size_pt) && _.body_size_pt > 0.0
            && std.math.isFinite(_.h1_size_pt) && _.h1_size_pt > 0.0
            && std.math.isFinite(_.h2_size_pt) && _.h2_size_pt > 0.0
            && std.math.isFinite(_.h3_size_pt) && _.h3_size_pt > 0.0
            && std.math.isFinite(_.line_height_factor) && _.line_height_factor > 0.5
            && std.math.isFinite(_.paragraph_spacing_mm) && _.paragraph_spacing_mm >= 0.0
            && std.math.isFinite(_.cjk_width_ratio) && _.cjk_width_ratio > 0.0;
    }

    pub fn contentWidthMm(): f64 { return _.page_preset.width_mm - _.margins.left_mm - _.margins.right_mm; }
    pub fn contentHeightMm(): f64 { return _.page_preset.height_mm - _.margins.top_mm - _.margins.bottom_mm; }
}

fn drawStyledTextLine(
    page: *PdfPage, x_pt: f64, y_pt: f64, font: PdfFont,
    unicode_font_res: ([]const u8)?, size_pt: f64, text: []const u8,
): void ! PdfError {
    if (text.len == 0) return;
    if (res := unicode_font_res) {
        page.drawUnicodeText(x_pt, y_pt, res, size_pt, text)?;
    } else {
        page.drawText(x_pt, y_pt, font, size_pt, text)?;
    }
}

fn trimAsciiSpaces(s: []const u8): []const u8 {
    let a: usize = 0;
    let b: usize = s.len;
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) { a += 1; }
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) { b -= 1; }
    return s[a..b];
}

fn isHorizontalRuleLine(trimmed: []const u8): bool {
    if (trimmed.len < 3) return false;
    const ch = trimmed[0];
    if (ch != '-' && ch != '*' && ch != '_') return false;
    let count: usize = 0;
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        if (trimmed[i] == ch) { count += 1; }
        else if (trimmed[i] != ' ') { return false; }
    }
    return count >= 3;
}

fn isTableSeparatorLine(trimmed: []const u8): bool {
    if (trimmed.len < 3) return false;
    let has_dash = false;
    let has_pipe = false;
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        const c = trimmed[i];
        if (c == '-') { has_dash = true; }
        else if (c == '|') { has_pipe = true; }
        else if (c != ':' && c != ' ' && c != '\t') { return false; }
    }
    return has_dash && has_pipe;
}

fn isPipeTableLine(trimmed: []const u8): bool {
    if (trimmed.len < 2) return false;
    let pipes: usize = 0;
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) { if (trimmed[i] == '|') pipes += 1; }
    return pipes >= 2 || (pipes == 1 && trimmed[0] != '|' && trimmed[trimmed.len - 1] != '|');
}

fn parseOrderedListPrefix(trimmed: []const u8): usize? {
    let i: usize = 0;
    while (i < trimmed.len && trimmed[i] >= '0' && trimmed[i] <= '9') { i += 1; }
    if (i > 0 && i + 1 < trimmed.len && (trimmed[i] == '.' || trimmed[i] == ')') && trimmed[i + 1] == ' ') {
        return i + 2;
    }
    return null;
}

fn stripInlineMarkdown(alloc: std.mem.Allocator, raw: []const u8): OwnedBytes ! PdfError {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < raw.len) {
        if (i + 1 < raw.len && ((raw[i] == '*' && raw[i + 1] == '*') || (raw[i] == '_' && raw[i + 1] == '_'))) {
            i += 2;
            continue;
        }
        if (raw[i] == '`') { i += 1; continue; }
        out.appendByte(raw[i]) catch return PdfError.OutOfMemory;
        i += 1;
    }
    return out;
}

fn splitPipeRowCells(alloc: std.mem.Allocator, line: []const u8): ManagedVec<[]const u8> ! PdfError {
    let cells = ManagedVec<[]const u8>.init(alloc);
    let s = trimAsciiSpaces(line);
    if (s.len > 0 && s[0] == '|') s = s[1..];
    if (s.len > 0 && s[s.len - 1] == '|') s = s[0 .. s.len - 1];
    let start: usize = 0;
    let i: usize = 0;
    while (i <= s.len) : (i += 1) {
        if (i == s.len || s[i] == '|') {
            cells.push(trimAsciiSpaces(s[start..i])) catch return PdfError.OutOfMemory;
            start = i + 1;
        }
    }
    return cells;
}

/// Flowing physical-millimeter PDF typesetter with automatic pagination,
/// headers/footers, CJK Kinsoku wrapping, headings, lists, code blocks, and tables.
pub struct FlowPdfDoc {
    alloc: std.mem.Allocator = undefined,
    doc: PdfDocument = undefined,
    config: FlowLayoutConfig = FlowLayoutConfig.a4Standard(),
    cursor_y_mm: f64 = 0.0,
    footers_stamped: bool = false,
    closed: bool = false,

    /// Initializes a new flowing PDF document with its first page ready.
    pub static fn init(alloc: std.mem.Allocator, config: FlowLayoutConfig): FlowPdfDoc ! PdfError {
        if (!config.isValid()) return PdfError.InvalidArgument;
        let flow = FlowPdfDoc{
            alloc: alloc, doc: PdfDocument.init(alloc), config: config,
            cursor_y_mm: config.margins.top_mm, footers_stamped: false, closed: false,
        };
        flow.newPage()?;
        return flow;
    }

    pub fn deinit(*_) { _.~init(); }

    ~init() {
        if (!_.closed) {
            _.doc.deinit();
            _.closed = true;
        }
    }

    /// Returns mutable access to the underlying `PdfDocument` (e.g. for seals or embedded fonts).
    pub fn documentMut(*_): *PdfDocument { return &_.doc; }
    pub fn pageCount(): usize { return _.doc.pageCount(); }

    pub fn currentPage(*_): (*PdfPage) ! PdfError {
        const cnt = _.doc.pageCount();
        if (cnt == 0) return _.newPage();
        return _.doc.pages.items[cnt - 1];
    }

    /// Starts a fresh page, draws the optional header bar, and resets vertical cursor.
    pub fn newPage(*_): (*PdfPage) ! PdfError {
        const page = _.doc.addPage(_.config.page_preset.toPageSize())?;
        _.cursor_y_mm = _.config.margins.top_mm;
        if (_.config.show_header && _.config.header_text.len > 0) {
            const hdr_y_mm = _.config.margins.top_mm * 0.55;
            const x_pt = mmToPt(_.config.margins.left_mm);
            const y_pt = topMmToPdfY(_.config.page_preset.height_mm, hdr_y_mm);
            page.setFillRgb(_.config.muted_color.r, _.config.muted_color.g, _.config.muted_color.b)?;
            drawStyledTextLine(page, x_pt, y_pt, _.config.body_font, _.config.unicode_font_res, 8.5, _.config.header_text)?;
            const rule_y_pt = topMmToPdfY(_.config.page_preset.height_mm, hdr_y_mm + 2.0);
            page.setStrokeRgb(_.config.rule_color.r, _.config.rule_color.g, _.config.rule_color.b)?;
            page.setLineWidth(0.4)?;
            page.drawLine(x_pt, rule_y_pt, mmToPt(_.config.page_preset.width_mm - _.config.margins.right_mm), rule_y_pt)?;
        }
        return page;
    }

    /// Ensures at least `needed_mm` vertical space remains on the current page, paginating if needed.
    pub fn ensureSpaceMm(*_, needed_mm: f64): void ! PdfError {
        const bottom_limit_mm = _.config.page_preset.height_mm - _.config.margins.bottom_mm;
        if (_.cursor_y_mm + needed_mm > bottom_limit_mm + 1e-6 && _.cursor_y_mm > _.config.margins.top_mm + 1e-3) {
            * = _.newPage()?;
        }
    }

    /// Draws a heading (`level` 1..3) with CJK line wrapping and subtle H1/H2 underline.
    pub fn addHeading(*_, level: u8, text: []const u8): void ! PdfError {
        const size_pt: f64 = switch (level) { 1 => _.config.h1_size_pt, 2 => _.config.h2_size_pt, else => _.config.h3_size_pt };
        const line_h_mm = ptToMm(size_pt) * 1.38;
        const space_before: f64 = if (_.cursor_y_mm > _.config.margins.top_mm + 0.5) (if (level == 1) 4.0 else 3.0) else 0.0;
        _.ensureSpaceMm(space_before + line_h_mm * 1.6)?;
        if (_.cursor_y_mm > _.config.margins.top_mm + 0.5) _.cursor_y_mm += space_before;

        let cleaned = stripInlineMarkdown(_.alloc, text)?;
        let lines = wrapCjkLines(_.alloc, cleaned.asSlice(), _.config.contentWidthMm(), size_pt, _.config.cjk_width_ratio)?;
        const x_pt = mmToPt(_.config.margins.left_mm);
        const ascent_mm = ptToMm(size_pt) * 0.85;

        let i: usize = 0;
        while (i < lines.length()) : (i += 1) {
            _.ensureSpaceMm(line_h_mm)?;
            const page = _.currentPage()?;
            page.setFillRgb(_.config.accent_color.r, _.config.accent_color.g, _.config.accent_color.b)?;
            const y_pt = topMmToPdfY(_.config.page_preset.height_mm, _.cursor_y_mm + ascent_mm);
            drawStyledTextLine(page, x_pt, y_pt, _.config.bold_font, _.config.unicode_font_res, size_pt, lines.items[i].text)?;
            _.cursor_y_mm += line_h_mm;
        }
        if (level <= 2) {
            const page = _.currentPage()?;
            const rule_y_pt = topMmToPdfY(_.config.page_preset.height_mm, _.cursor_y_mm + 0.6);
            page.setStrokeRgb(_.config.rule_color.r, _.config.rule_color.g, _.config.rule_color.b)?;
            page.setLineWidth(if (level == 1) 0.9 else 0.45)?;
            page.drawLine(x_pt, rule_y_pt, mmToPt(_.config.page_preset.width_mm - _.config.margins.right_mm), rule_y_pt)?;
            _.cursor_y_mm += 2.2;
        } else {
            _.cursor_y_mm += 1.4;
        }
    }

    /// Draws a flowing paragraph with CJK Kinsoku line wrapping and auto-pagination.
    pub fn addParagraph(*_, text: []const u8): void ! PdfError {
        let cleaned = stripInlineMarkdown(_.alloc, text)?;
        const body_pt = _.config.body_size_pt;
        const line_h_mm = ptToMm(body_pt) * _.config.line_height_factor;
        const ascent_mm = ptToMm(body_pt) * 0.82;
        const x_pt = mmToPt(_.config.margins.left_mm);
        let lines = wrapCjkLines(_.alloc, cleaned.asSlice(), _.config.contentWidthMm(), body_pt, _.config.cjk_width_ratio)?;

        let i: usize = 0;
        while (i < lines.length()) : (i += 1) {
            _.ensureSpaceMm(line_h_mm)?;
            const page = _.currentPage()?;
            page.setFillRgb(_.config.text_color.r, _.config.text_color.g, _.config.text_color.b)?;
            const y_pt = topMmToPdfY(_.config.page_preset.height_mm, _.cursor_y_mm + ascent_mm);
            drawStyledTextLine(page, x_pt, y_pt, _.config.body_font, _.config.unicode_font_res, body_pt, lines.items[i].text)?;
            _.cursor_y_mm += line_h_mm;
        }
        _.cursor_y_mm += _.config.paragraph_spacing_mm;
    }

    /// Draws a blockquote with a vertical left accent stripe.
    pub fn addBlockquote(*_, text: []const u8): void ! PdfError {
        let cleaned = stripInlineMarkdown(_.alloc, text)?;
        const body_pt = _.config.body_size_pt * 0.95;
        const line_h_mm = ptToMm(body_pt) * _.config.line_height_factor;
        const ascent_mm = ptToMm(body_pt) * 0.82;
        const indent_mm: f64 = 4.5;
        const avail_w = _.config.contentWidthMm() - indent_mm;
        if (avail_w <= 5.0) return _.addParagraph(text);

        let lines = wrapCjkLines(_.alloc, cleaned.asSlice(), avail_w, body_pt, _.config.cjk_width_ratio)?;
        const bar_x_pt = mmToPt(_.config.margins.left_mm + 1.2);
        const text_x_pt = mmToPt(_.config.margins.left_mm + indent_mm);

        let i: usize = 0;
        while (i < lines.length()) : (i += 1) {
            _.ensureSpaceMm(line_h_mm)?;
            const page = _.currentPage()?;
            page.setStrokeRgb(_.config.accent_color.r, _.config.accent_color.g, _.config.accent_color.b)?;
            page.setLineWidth(1.5)?;
            page.drawLine(bar_x_pt, topMmToPdfY(_.config.page_preset.height_mm, _.cursor_y_mm),
                bar_x_pt, topMmToPdfY(_.config.page_preset.height_mm, _.cursor_y_mm + line_h_mm))?;
            page.setFillRgb(_.config.muted_color.r, _.config.muted_color.g, _.config.muted_color.b)?;
            const y_pt = topMmToPdfY(_.config.page_preset.height_mm, _.cursor_y_mm + ascent_mm);
            drawStyledTextLine(page, text_x_pt, y_pt, _.config.body_font, _.config.unicode_font_res, body_pt, lines.items[i].text)?;
            _.cursor_y_mm += line_h_mm;
        }
        _.cursor_y_mm += _.config.paragraph_spacing_mm * 0.8;
    }

    /// Draws a bullet list item with circular vector marker and wrapped continuation lines.
    pub fn addBulletItem(*_, text: []const u8, indent_level: u8): void ! PdfError {
        let cleaned = stripInlineMarkdown(_.alloc, text)?;
        const body_pt = _.config.body_size_pt;
        const line_h_mm = ptToMm(body_pt) * _.config.line_height_factor;
        const ascent_mm = ptToMm(body_pt) * 0.82;
        const base_indent_mm = 4.2 + (indent_level as f64) * 4.0;
        const avail_w = _.config.contentWidthMm() - base_indent_mm;
        if (avail_w <= 6.0) return _.addParagraph(text);

        let lines = wrapCjkLines(_.alloc, cleaned.asSlice(), avail_w, body_pt, _.config.cjk_width_ratio)?;
        const text_x_pt = mmToPt(_.config.margins.left_mm + base_indent_mm);
        const dot_x_mm = _.config.margins.left_mm + base_indent_mm - 2.3;

        let i: usize = 0;
        while (i < lines.length()) : (i += 1) {
            _.ensureSpaceMm(line_h_mm)?;
            const page = _.currentPage()?;
            if (i == 0) {
                page.setFillRgb(_.config.accent_color.r, _.config.accent_color.g, _.config.accent_color.b)?;
                appendBezierCirclePath(page, mmToPt(dot_x_mm),
                    topMmToPdfY(_.config.page_preset.height_mm, _.cursor_y_mm + ascent_mm * 0.65), mmToPt(0.72))?;
                page.fillPath()?;
            }
            page.setFillRgb(_.config.text_color.r, _.config.text_color.g, _.config.text_color.b)?;
            const y_pt = topMmToPdfY(_.config.page_preset.height_mm, _.cursor_y_mm + ascent_mm);
            drawStyledTextLine(page, text_x_pt, y_pt, _.config.body_font, _.config.unicode_font_res, body_pt, lines.items[i].text)?;
            _.cursor_y_mm += line_h_mm;
        }
        _.cursor_y_mm += _.config.paragraph_spacing_mm * 0.45;
    }

    /// Draws a horizontal divider rule spanning the printable content width.
    pub fn addHorizontalRule(*_): void ! PdfError {
        _.ensureSpaceMm(4.0)?;
        _.cursor_y_mm += 1.5;
        const page = _.currentPage()?;
        const y_pt = topMmToPdfY(_.config.page_preset.height_mm, _.cursor_y_mm);
        page.setStrokeRgb(_.config.rule_color.r, _.config.rule_color.g, _.config.rule_color.b)?;
        page.setLineWidth(0.6)?;
        page.drawLine(mmToPt(_.config.margins.left_mm), y_pt, mmToPt(_.config.page_preset.width_mm - _.config.margins.right_mm), y_pt)?;
        _.cursor_y_mm += 2.5;
    }

    /// Draws a shaded monospace code block with automatic line wrapping.
    pub fn addCodeBlock(*_, code: []const u8): void ! PdfError {
        const mono_pt = _.config.body_size_pt * 0.86;
        const line_h_mm = ptToMm(mono_pt) * 1.42;
        const ascent_mm = ptToMm(mono_pt) * 0.82;
        const pad_x_mm: f64 = 2.5;
        const pad_y_mm: f64 = 1.6;
        const avail_w = _.config.contentWidthMm() - pad_x_mm * 2.0;
        if (avail_w <= 5.0) return;

        let lines = wrapCjkLines(_.alloc, code, avail_w, mono_pt, _.config.cjk_width_ratio)?;
        if (lines.length() == 0) return;
        const box_x_pt = mmToPt(_.config.margins.left_mm);
        const box_w_pt = mmToPt(_.config.contentWidthMm());
        const text_x_pt = mmToPt(_.config.margins.left_mm + pad_x_mm);

        let i: usize = 0;
        while (i < lines.length()) : (i += 1) {
            const extra_top: f64 = if (i == 0) pad_y_mm else 0.0;
            const extra_bot: f64 = if (i + 1 == lines.length()) pad_y_mm else 0.0;
            const band_h = line_h_mm + extra_top + extra_bot;
            _.ensureSpaceMm(band_h)?;
            const page = _.currentPage()?;
            page.setFillRgb(_.config.code_bg.r, _.config.code_bg.g, _.config.code_bg.b)?;
            page.fillRect(box_x_pt, topRectMmToPdfY(_.config.page_preset.height_mm, _.cursor_y_mm, band_h), box_w_pt, mmToPt(band_h))?;
            page.setFillRgb(_.config.text_color.r, _.config.text_color.g, _.config.text_color.b)?;
            const y_pt = topMmToPdfY(_.config.page_preset.height_mm, _.cursor_y_mm + extra_top + ascent_mm);
            drawStyledTextLine(page, text_x_pt, y_pt, _.config.mono_font, _.config.unicode_font_res, mono_pt, lines.items[i].text)?;
            _.cursor_y_mm += band_h;
        }
        _.cursor_y_mm += _.config.paragraph_spacing_mm;
    }

    /// Renders a single table row of `cells` with automatic cell wrapping, header shading, and borders.
    pub fn addTableRow(*_, cells: []const []const u8, is_header: bool): void ! PdfError {
        const ncols = cells.len;
        if (ncols == 0) return;

        const font = if (is_header) _.config.bold_font else _.config.body_font;
        const size_pt = _.config.body_size_pt * 0.90;
        const line_h_mm = ptToMm(size_pt) * 1.40;
        const ascent_mm = ptToMm(size_pt) * 0.82;
        const pad_x_mm: f64 = 1.8;
        const pad_y_mm: f64 = 1.4;
        const col_w_mm = _.config.contentWidthMm() / (ncols as f64);
        const inner_w_mm = if (col_w_mm > pad_x_mm * 2.0 + 2.0) (col_w_mm - pad_x_mm * 2.0) else 2.0;

        let max_lines: usize = 1;
        let ci: usize = 0;
        while (ci < ncols) : (ci += 1) {
            let cleaned = stripInlineMarkdown(_.alloc, cells[ci])?;
            let wrapped = wrapCjkLines(_.alloc, cleaned.asSlice(), inner_w_mm, size_pt, _.config.cjk_width_ratio)?;
            if (wrapped.length() > max_lines) max_lines = wrapped.length();
        }

        const row_h_mm = (max_lines as f64) * line_h_mm + pad_y_mm * 2.0;
        _.ensureSpaceMm(row_h_mm)?;
        const page = _.currentPage()?;
        const row_top_mm = _.cursor_y_mm;
        const row_y_pt = topRectMmToPdfY(_.config.page_preset.height_mm, row_top_mm, row_h_mm);
        const row_h_pt = mmToPt(row_h_mm);

        if (is_header) {
            page.setFillRgb(_.config.table_header_bg.r, _.config.table_header_bg.g, _.config.table_header_bg.b)?;
            page.fillRect(mmToPt(_.config.margins.left_mm), row_y_pt, mmToPt(_.config.contentWidthMm()), row_h_pt)?;
        }

        page.setStrokeRgb(_.config.rule_color.r, _.config.rule_color.g, _.config.rule_color.b)?;
        page.setLineWidth(0.45)?;
        ci = 0;
        while (ci < ncols) : (ci += 1) {
            const cell_x_mm = _.config.margins.left_mm + (ci as f64) * col_w_mm;
            page.drawRect(mmToPt(cell_x_mm), row_y_pt, mmToPt(col_w_mm), row_h_pt)?;
            let cleaned = stripInlineMarkdown(_.alloc, cells[ci])?;
            let wrapped = wrapCjkLines(_.alloc, cleaned.asSlice(), inner_w_mm, size_pt, _.config.cjk_width_ratio)?;
            page.setFillRgb(_.config.text_color.r, _.config.text_color.g, _.config.text_color.b)?;
            let li: usize = 0;
            while (li < wrapped.length()) : (li += 1) {
                const line_y_mm = row_top_mm + pad_y_mm + (li as f64) * line_h_mm + ascent_mm;
                drawStyledTextLine(page, mmToPt(cell_x_mm + pad_x_mm), topMmToPdfY(_.config.page_preset.height_mm, line_y_mm),
                    font, _.config.unicode_font_res, size_pt, wrapped.items[li].text)?;
            }
        }
        _.cursor_y_mm += row_h_mm;
    }

    fn flushPara(*_, para_buf: *OwnedBytes): void ! PdfError {
        if (para_buf.length() > 0) {
            _.addParagraph(para_buf.asSlice())?;
            para_buf.clear();
        }
    }

    /// Parses and renders Markdown (`#`..`###`, paragraphs, lists, quotes, `---`, code blocks, GFM tables).
    pub fn renderMarkdown(*_, md: []const u8): void ! PdfError {
        let raw_lines = ManagedVec<[]const u8>.init(_.alloc);
        let start: usize = 0;
        let idx: usize = 0;
        while (idx <= md.len) : (idx += 1) {
            if (idx == md.len || md[idx] == '\n') {
                let end = idx;
                if (end > start && md[end - 1] == '\r') end -= 1;
                raw_lines.push(md[start..end]) catch return PdfError.OutOfMemory;
                start = idx + 1;
            }
        }

        let para_buf = OwnedBytes.init(_.alloc);
        let code_buf = OwnedBytes.init(_.alloc);
        let in_code = false;
        let i: usize = 0;

        while (i < raw_lines.length()) {
            const line = raw_lines.items[i];
            const trimmed = trimAsciiSpaces(line);

            if (trimmed.len >= 3 && trimmed[0] == '`' && trimmed[1] == '`' && trimmed[2] == '`') {
                _.flushPara(&para_buf)?;
                if (in_code) {
                    _.addCodeBlock(code_buf.asSlice())?;
                    code_buf.clear();
                    in_code = false;
                } else {
                    in_code = true;
                }
                i += 1;
                continue;
            }
            if (in_code) {
                if (code_buf.length() > 0) code_buf.appendByte('\n') catch return PdfError.OutOfMemory;
                code_buf.appendSlice(line) catch return PdfError.OutOfMemory;
                i += 1;
                continue;
            }
            if (trimmed.len == 0) {
                _.flushPara(&para_buf)?;
                i += 1;
                continue;
            }
            if (trimmed[0] == '#') {
                let level: usize = 0;
                while (level < trimmed.len && level < 6 && trimmed[level] == '#') { level += 1; }
                if (level < trimmed.len && trimmed[level] == ' ') {
                    _.flushPara(&para_buf)?;
                    _.addHeading(if (level > 3) 3 else (level as u8), trimAsciiSpaces(trimmed[level + 1 ..]))?;
                    i += 1;
                    continue;
                }
            }
            if (isHorizontalRuleLine(trimmed)) {
                _.flushPara(&para_buf)?;
                _.addHorizontalRule()?;
                i += 1;
                continue;
            }
            if (trimmed[0] == '>') {
                _.flushPara(&para_buf)?;
                _.addBlockquote(trimAsciiSpaces(trimmed[1..]))?;
                i += 1;
                continue;
            }
            if (isPipeTableLine(trimmed) && i + 1 < raw_lines.length() && isTableSeparatorLine(trimAsciiSpaces(raw_lines.items[i + 1]))) {
                _.flushPara(&para_buf)?;
                let header_cells = splitPipeRowCells(_.alloc, trimmed)?;
                _.addTableRow(header_cells.asSlice(), true)?;
                i += 2;
                while (i < raw_lines.length()) {
                    const row_trim = trimAsciiSpaces(raw_lines.items[i]);
                    if (row_trim.len == 0 || !isPipeTableLine(row_trim)) break;
                    let row_cells = splitPipeRowCells(_.alloc, row_trim)?;
                    _.addTableRow(row_cells.asSlice(), false)?;
                    i += 1;
                }
                _.cursor_y_mm += _.config.paragraph_spacing_mm;
                continue;
            }
            if (trimmed.len >= 2 && (trimmed[0] == '-' || trimmed[0] == '*' || trimmed[0] == '+') && trimmed[1] == ' ') {
                _.flushPara(&para_buf)?;
                let leading: usize = 0;
                while (leading < line.len && line[leading] == ' ') { leading += 1; }
                _.addBulletItem(trimAsciiSpaces(trimmed[2..]), (leading / 2) as u8)?;
                i += 1;
                continue;
            }
            if (ord_off := parseOrderedListPrefix(trimmed)) {
                _.flushPara(&para_buf)?;
                let leading: usize = 0;
                while (leading < line.len && line[leading] == ' ') { leading += 1; }
                _.addBulletItem(trimAsciiSpaces(trimmed[ord_off..]), (leading / 2) as u8)?;
                i += 1;
                continue;
            }

            if (para_buf.length() > 0) {
                const prev = para_buf.asSlice();
                if (prev[prev.len - 1] < 0x80 && trimmed[0] < 0x80 && prev[prev.len - 1] != ' ') {
                    para_buf.appendByte(' ') catch return PdfError.OutOfMemory;
                }
            }
            para_buf.appendSlice(trimmed) catch return PdfError.OutOfMemory;
            i += 1;
        }

        if (in_code && code_buf.length() > 0) _.addCodeBlock(code_buf.asSlice())?;
        _.flushPara(&para_buf)?;
    }

    /// Stamps centered page numbers (`<prefix><i> / <N>`) onto the bottom margin of every page.
    pub fn finalizeFooters(*_): void ! PdfError {
        if (_.footers_stamped || !_.config.show_footer_page_num) return;
        const total = _.doc.pageCount();
        if (total == 0) return;

        const footer_pt: f64 = 8.5;
        const footer_y_pt = topMmToPdfY(_.config.page_preset.height_mm, _.config.page_preset.height_mm - _.config.margins.bottom_mm * 0.45);
        let pi: usize = 0;
        while (pi < total) : (pi += 1) {
            const page = _.doc.pages.items[pi];
            let label = OwnedBytes.init(_.alloc);
            if (_.config.footer_prefix.len > 0) label.appendSlice(_.config.footer_prefix) catch return PdfError.OutOfMemory;
            let num_buf: [64]u8 = undefined;
            const num_s = std.fmt.bufPrint(&num_buf, "{d} / {d}", .{ pi + 1, total }) catch return PdfError.InvalidArgument;
            label.appendSlice(num_s) catch return PdfError.OutOfMemory;

            const x_mm = (_.config.page_preset.width_mm - measureTextWidthMm(label.asSlice(), footer_pt, _.config.cjk_width_ratio)) * 0.5;
            page.setFillRgb(_.config.muted_color.r, _.config.muted_color.g, _.config.muted_color.b)?;
            page.drawText(mmToPt(x_mm), footer_y_pt, _.config.body_font, footer_pt, label.asSlice())?;
        }
        _.footers_stamped = true;
    }

    /// Finalizes footers and builds the complete PDF 1.4 byte buffer as RAII `OwnedBytes`.
    pub fn buildOwned(*_): OwnedBytes ! PdfError {
        _.finalizeFooters()?;
        const raw = _.doc.build(_.alloc)?;
        return OwnedBytes{ alloc: _.alloc, buf: raw, len: raw.len, items: raw };
    }
}

/// One-shot convenience API: renders Markdown directly into a complete PDF 1.4 `OwnedBytes` buffer.
pub fn renderMarkdownToPdf(alloc: std.mem.Allocator, md: []const u8, config: FlowLayoutConfig): OwnedBytes ! PdfError {
    let flow = FlowPdfDoc.init(alloc, config)?;
    flow.renderMarkdown(md)?;
    return flow.buildOwned();
}

// ============================================================================
// 4. Physical Millimeter Official Seal & Multi-Page Cross-Page Seal Slicing
// ============================================================================

/// Specification for a physical circular official seal (公章 / 合同专用章 / 骑缝章).
pub struct SealSpec {
    diameter_mm: f64 = 42.0,
    border_mm: f64 = 1.2,
    inner_ring_mm: f64 = 0.32,
    inner_ring_inset_mm: f64 = 1.5,
    star_radius_mm: f64 = 7.0,
    title: []const u8 = "OFFICIAL SEAL",
    subtitle: []const u8 = "",
    security_code: []const u8 = "",
    color: PdfRgb = PdfRgb{ r: 0.85, g: 0.11, b: 0.12 },
    opacity: f64 = 0.90,
    rotation_deg: f64 = 0.0,
    font: PdfFont = PdfFont.HelveticaBold,
    unicode_font_res: ([]const u8)? = null,

    /// Standard 42mm corporate official seal specification (国标企业公章 42mm).
    pub static fn corporate42mm(title: []const u8, subtitle: []const u8, security_code: []const u8): SealSpec {
        return SealSpec{ title: title, subtitle: subtitle, security_code: security_code };
    }

    /// Standard 40mm contract/finance seal specification (合同专用章 40mm).
    pub static fn contract40mm(title: []const u8, security_code: []const u8): SealSpec {
        return SealSpec{
            diameter_mm: 40.0, border_mm: 1.1, inner_ring_mm: 0.30, inner_ring_inset_mm: 1.4,
            star_radius_mm: 6.5, title: title, subtitle: "CONTRACT", security_code: security_code,
        };
    }

    pub fn radiusMm(): f64 { return _.diameter_mm * 0.5; }

    pub fn isValid(): bool {
        return std.math.isFinite(_.diameter_mm) && _.diameter_mm > 4.0
            && std.math.isFinite(_.border_mm) && _.border_mm > 0.0 && _.border_mm < _.diameter_mm * 0.25
            && std.math.isFinite(_.inner_ring_mm) && _.inner_ring_mm >= 0.0
            && std.math.isFinite(_.inner_ring_inset_mm) && _.inner_ring_inset_mm >= 0.0
            && std.math.isFinite(_.star_radius_mm) && _.star_radius_mm >= 0.0
            && std.math.isFinite(_.opacity) && _.opacity > 0.0 && _.opacity <= 1.0
            && std.math.isFinite(_.rotation_deg);
    }
}

/// High-precision 8-segment cubic Bézier circle (`radial error < 0.000004 * r < 0.0001mm`).
fn appendBezierCirclePath(page: *PdfPage, cx: f64, cy: f64, r: f64): void ! PdfError {
    const k: f64 = 0.265216489839544; // (4/3) * tan(pi / 16)
    const step: f64 = std.math.pi * 0.25;
    page.moveTo(cx + r, cy)?;
    let seg: usize = 0;
    while (seg < 8) : (seg += 1) {
        const a0 = (seg as f64) * step;
        const a1 = ((seg + 1) as f64) * step;
        const c0 = std.math.cos(a0);
        const s0 = std.math.sin(a0);
        const c1 = std.math.cos(a1);
        const s1 = std.math.sin(a1);
        const x0 = cx + r * c0;
        const y0 = cy + r * s0;
        const x1 = cx + r * c1;
        const y1 = cy + r * s1;
        page.curveTo(x0 - r * k * s0, y0 + r * k * c0, x1 + r * k * s1, y1 - r * k * c1, x1, y1)?;
    }
    page.closePath()?;
}

/// Draws and fills a regular 5-pointed vector star centered at `(cx, cy)`.
fn drawFivePointedStar(page: *PdfPage, cx: f64, cy: f64, r_outer: f64): void ! PdfError {
    const r_inner = r_outer * 0.3819660112501051; // sin(18 deg) / sin(54 deg)
    let vi: usize = 0;
    while (vi < 10) : (vi += 1) {
        const angle = std.math.pi * 0.5 + (vi as f64) * std.math.pi * 0.2;
        const rad = if ((vi % 2) == 0) r_outer else r_inner;
        const vx = cx + rad * std.math.cos(angle);
        const vy = cy + rad * std.math.sin(angle);
        if (vi == 0) { page.moveTo(vx, vy)?; } else { page.lineTo(vx, vy)?; }
    }
    page.closePath()?;
    page.fillPath()?;
}

fn countUtf8Codepoints(s: []const u8): usize {
    let pos: usize = 0;
    let count: usize = 0;
    while (pos < s.len) {
        * = decodeUtf8NextCodepoint(s, &pos);
        count += 1;
    }
    return count;
}

/// Places UTF-8 characters evenly distributed tangentially along a circular arc around `(0, 0)`.
fn drawArcText(
    page: *PdfPage, text: []const u8, radius_pt: f64, font: PdfFont,
    unicode_font_res: ([]const u8)?, font_size_pt: f64, start_deg: f64, end_deg: f64, top_arc: bool,
): void ! PdfError {
    const n = countUtf8Codepoints(text);
    if (n == 0 || radius_pt <= 0.0) return;
    const deg_to_rad: f64 = std.math.pi / 180.0;
    let pos: usize = 0;
    let idx: usize = 0;
    while (pos < text.len) : (idx += 1) {
        const g_start = pos;
        const cp = decodeUtf8NextCodepoint(text, &pos);
        const t: f64 = if (n == 1) 0.5 else ((idx as f64) / ((n - 1) as f64));
        const angle_rad = (start_deg + (end_deg - start_deg) * t) * deg_to_rad;
        const tangent_rad = if (top_arc) (angle_rad - std.math.pi * 0.5) else (angle_rad + std.math.pi * 0.5);
        const cos_t = std.math.cos(tangent_rad);
        const sin_t = std.math.sin(tangent_rad);
        const char_w_pt = estimateCodepointWidthPt(cp, font_size_pt, 1.0);

        page.saveState()?;
        page.concatMatrix(cos_t, sin_t, -sin_t, cos_t, radius_pt * std.math.cos(angle_rad), radius_pt * std.math.sin(angle_rad))?;
        drawStyledTextLine(page, -char_w_pt * 0.5, -font_size_pt * 0.32, font, unicode_font_res, font_size_pt, text[g_start..pos])?;
        page.restoreState()?;
    }
}

fn effectiveSealChannel(channel: f64, opacity: f64): f64 {
    return channel * opacity + (1.0 - opacity);
}

/// Draws a physical vector circular official seal centered at exact top-left physical millimeter
/// coordinates `(center_x_mm, center_y_mm)` on `page` (positional & circular accuracy `< 0.01mm`).
pub fn drawPhysicalSealAtMm(
    page: *PdfPage, page_h_mm: f64, center_x_mm: f64, center_y_mm: f64, spec: SealSpec,
): void ! PdfError {
    if (!std.math.isFinite(page_h_mm) || page_h_mm <= 0.0
        || !std.math.isFinite(center_x_mm) || !std.math.isFinite(center_y_mm) || !spec.isValid())
    {
        return PdfError.InvalidArgument;
    }

    const cx_pt = mmToPt(center_x_mm);
    const cy_pt = topMmToPdfY(page_h_mm, center_y_mm);
    const outer_r_mm = spec.radiusMm();
    const outer_ring_r_pt = mmToPt(outer_r_mm - spec.border_mm * 0.5);
    const sr = effectiveSealChannel(spec.color.r, spec.opacity);
    const sg = effectiveSealChannel(spec.color.g, spec.opacity);
    const sb = effectiveSealChannel(spec.color.b, spec.opacity);
    const rot_rad = spec.rotation_deg * std.math.pi / 180.0;
    const cos_r = std.math.cos(rot_rad);
    const sin_r = std.math.sin(rot_rad);

    page.saveState()?;
    page.concatMatrix(cos_r, sin_r, -sin_r, cos_r, cx_pt, cy_pt)?;
    page.setStrokeRgb(sr, sg, sb)?;
    page.setFillRgb(sr, sg, sb)?;

    // 1. Outer thick circular border (exact physical diameter = diameter_mm)
    page.setLineWidth(mmToPt(spec.border_mm))?;
    appendBezierCirclePath(page, 0.0, 0.0, outer_ring_r_pt)?;
    page.strokePath()?;

    // 2. Inner thin decorative ring
    if (spec.inner_ring_mm > 0.0) {
        const inner_r_mm = outer_r_mm - spec.border_mm - spec.inner_ring_inset_mm;
        if (inner_r_mm > 2.0) {
            page.setLineWidth(mmToPt(spec.inner_ring_mm))?;
            appendBezierCirclePath(page, 0.0, 0.0, mmToPt(inner_r_mm))?;
            page.strokePath()?;
        }
    }

    // 3. Center 5-pointed vector star
    const star_r_mm = if (spec.star_radius_mm > 0.0) spec.star_radius_mm else (spec.diameter_mm * 0.165);
    drawFivePointedStar(page, 0.0, 0.0, mmToPt(star_r_mm))?;

    // 4. Equatorial alignment dots (180 deg and 0 deg)
    const dot_ring_r_pt = mmToPt(outer_r_mm - spec.border_mm - spec.inner_ring_inset_mm - 3.6);
    if (dot_ring_r_pt > mmToPt(star_r_mm + 1.0)) {
        appendBezierCirclePath(page, -dot_ring_r_pt, 0.0, mmToPt(0.55))?;
        page.fillPath()?;
        appendBezierCirclePath(page, dot_ring_r_pt, 0.0, mmToPt(0.55))?;
        page.fillPath()?;
    }

    // 5. Upper arc title
    if (spec.title.len > 0) {
        const title_r_pt = mmToPt(outer_r_mm - spec.border_mm - spec.inner_ring_inset_mm - 3.8);
        if (title_r_pt > mmToPt(star_r_mm + 0.8)) {
            drawArcText(page, spec.title, title_r_pt, spec.font, spec.unicode_font_res, spec.diameter_mm * 0.22, 162.0, 18.0, true)?;
        }
    }

    // 6. Horizontal subtitle below star
    if (spec.subtitle.len > 0) {
        const sub_pt = spec.diameter_mm * 0.175;
        const sub_w_pt = mmToPt(measureTextWidthMm(spec.subtitle, sub_pt, 1.0));
        drawStyledTextLine(page, -sub_w_pt * 0.5, -mmToPt(star_r_mm + 3.2), spec.font, spec.unicode_font_res, sub_pt, spec.subtitle)?;
    }

    // 7. Bottom arc anti-counterfeit security code
    if (spec.security_code.len > 0) {
        const code_r_pt = mmToPt(outer_r_mm - spec.border_mm - spec.inner_ring_inset_mm - 2.6);
        if (code_r_pt > mmToPt(star_r_mm + 1.0)) {
            drawArcText(page, spec.security_code, code_r_pt, PdfFont.Helvetica, null, spec.diameter_mm * 0.135, -132.0, -48.0, false)?;
        }
    }

    page.restoreState()?;
}

/// Physical geometry descriptor for one page's vertical slice of a multi-page cross-page seal (骑缝章).
pub struct CrossPageSealSlice {
    page_index: usize = 0,
    total_pages: usize = 1,
    slice_start_mm: f64 = 0.0,
    slice_end_mm: f64 = 0.0,
    slice_width_mm: f64 = 0.0,
    clip_rect_mm: MmRect = MmRect{},
    seal_center_x_mm: f64 = 0.0,
    seal_center_y_mm: f64 = 0.0,
    clip_x_pt: f64 = 0.0,
    clip_y_pt: f64 = 0.0,
    clip_w_pt: f64 = 0.0,
    clip_h_pt: f64 = 0.0,
    translate_x_pt: f64 = 0.0,
    translate_y_pt: f64 = 0.0,
}

/// Computes exact physical vertical slices for a cross-page binding seal (骑缝章) across `total_pages`.
/// Page `i` receives slice `[i*D/N, (i+1)*D/N]` flush against the right edge `x = page_w_mm - D/N`
/// at identical vertical height `anchor_y_mm`, so stacking all `N` pages forms the unbroken circle.
pub fn computeCrossPageSealSlices(
    alloc: std.mem.Allocator,
    total_pages: usize,
    page_w_mm: f64,
    page_h_mm: f64,
    anchor_y_mm: f64,
    spec: SealSpec,
): ManagedVec<CrossPageSealSlice> ! PdfError {
    if (total_pages == 0 || !std.math.isFinite(page_w_mm) || page_w_mm <= 0.0
        || !std.math.isFinite(page_h_mm) || page_h_mm <= 0.0
        || !std.math.isFinite(anchor_y_mm) || !spec.isValid())
    {
        return PdfError.InvalidArgument;
    }
    const r_mm = spec.radiusMm();
    if (spec.diameter_mm > page_w_mm || anchor_y_mm < r_mm || anchor_y_mm > page_h_mm - r_mm) {
        return PdfError.InvalidArgument;
    }

    const slice_w_mm = spec.diameter_mm / (total_pages as f64);
    const clip_x_mm = page_w_mm - slice_w_mm;
    const v_pad_mm: f64 = 0.5;
    const clip_y_mm = if (anchor_y_mm - r_mm - v_pad_mm > 0.0) (anchor_y_mm - r_mm - v_pad_mm) else 0.0;
    const clip_h_mm = spec.diameter_mm + v_pad_mm * 2.0;

    let slices = ManagedVec<CrossPageSealSlice>.init(alloc);
    slices.reserve(total_pages) catch return PdfError.OutOfMemory;

    let i: usize = 0;
    while (i < total_pages) : (i += 1) {
        const s_start = (i as f64) * slice_w_mm;
        const s_end = ((i + 1) as f64) * slice_w_mm;
        // Virtual full-seal center X mapping seal interval `[s_start, s_end]` to `[page_w_mm - slice_w_mm, page_w_mm]`:
        const center_x_mm = page_w_mm + r_mm - s_end;
        const clip_rect = MmRect{ x_mm: clip_x_mm, y_mm: clip_y_mm, w_mm: slice_w_mm, h_mm: clip_h_mm };
        const pdf_clip = clip_rect.toPdfCoords(page_h_mm);
        slices.push(CrossPageSealSlice{
            page_index: i, total_pages: total_pages,
            slice_start_mm: s_start, slice_end_mm: s_end, slice_width_mm: slice_w_mm,
            clip_rect_mm: clip_rect, seal_center_x_mm: center_x_mm, seal_center_y_mm: anchor_y_mm,
            clip_x_pt: pdf_clip[0], clip_y_pt: pdf_clip[1], clip_w_pt: pdf_clip[2], clip_h_pt: pdf_clip[3],
            translate_x_pt: mmToPt(center_x_mm), translate_y_pt: topMmToPdfY(page_h_mm, anchor_y_mm),
        }) catch return PdfError.OutOfMemory;
    }
    return slices;
}

/// Draws a single clipped cross-page seal slice onto `page` using strict `q ... re W n ... Q` clipping.
pub fn drawCrossPageSealSlice(
    page: *PdfPage, page_h_mm: f64, slice: CrossPageSealSlice, spec: SealSpec,
): void ! PdfError {
    if (!spec.isValid() || !std.math.isFinite(page_h_mm) || page_h_mm <= 0.0) return PdfError.InvalidArgument;
    page.saveState()?;
    page.clipRect(slice.clip_x_pt, slice.clip_y_pt, slice.clip_w_pt, slice.clip_h_pt)?;
    drawPhysicalSealAtMm(page, page_h_mm, slice.seal_center_x_mm, slice.seal_center_y_mm, spec)?;
    page.restoreState()?;
}

/// Applies a multi-page cross-page binding seal (骑缝章) across all pages of `doc`
/// at right physical edge and vertical coordinate `anchor_y_mm`. Returns number of stamped pages.
pub fn applyCrossPageSealToDoc(
    doc: *PdfDocument, page_w_mm: f64, page_h_mm: f64, anchor_y_mm: f64, spec: SealSpec,
): usize ! PdfError {
    const total_pages = doc.pageCount();
    if (total_pages == 0) return PdfError.InvalidArgument;
    let slices = computeCrossPageSealSlices(doc.allocator, total_pages, page_w_mm, page_h_mm, anchor_y_mm, spec)?;
    let i: usize = 0;
    while (i < total_pages) : (i += 1) {
        drawCrossPageSealSlice(doc.pages.items[i], page_h_mm, slices.items[i], spec)?;
    }
    return total_pages;
}
