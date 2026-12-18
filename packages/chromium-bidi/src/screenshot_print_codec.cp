// packages/chromium-bidi/src/screenshot_print_codec.cp
// Complete `browsingContext.print` page-range parser, standard PDF paper presets,
// and `browsingContext.captureScreenshot` clip-region intersection math.

const std = @import("std");
import { trim } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";
import { ScreenshotClip } from "./browsing_context.cp";

/// Standard paper dimensions in centimeters (`browsingContext.PrintPageParameters`).
pub struct PaperSizeCm {
    pub widthCm: f64 = 21.59;
    pub heightCm: f64 = 27.94;
}

pub const PAPER_LETTER: PaperSizeCm = PaperSizeCm{ widthCm: 21.59, heightCm: 27.94 };
pub const PAPER_A4: PaperSizeCm = PaperSizeCm{ widthCm: 21.0, heightCm: 29.7 };
pub const PAPER_LEGAL: PaperSizeCm = PaperSizeCm{ widthCm: 21.59, heightCm: 35.56 };
pub const PAPER_TABLOID: PaperSizeCm = PaperSizeCm{ widthCm: 27.94, heightCm: 43.18 };

/// Inclusive 1-based page range (`start..end`).
pub struct PageRangeSpan {
    pub startPage: u32 = 1;
    pub endPage: u32 = 1;
}

/// Parse W3C WebDriver BiDi `print.pageRanges` string (`"1-3, 5, 8-10"`, `"-3"`, `"5-"`)
/// clamped to `totalPages`. Returns `null` on invalid range syntax.
pub fn parsePageRanges(alloc: std.mem.Allocator, raw: string, totalPages: u32): std.ArrayListUnmanaged(PageRangeSpan)?! {
    let out: std.ArrayListUnmanaged(PageRangeSpan) = .empty;
    errdefer out.deinit(alloc);

    const s = trim(raw);
    if (s.len == 0) return out;

    let it = std.mem.splitScalar(u8, s, ',');
    while (partRaw := it.next()) {
        const part = trim(partRaw);
        if (part.len == 0) {
            out.deinit(alloc);
            return null;
        }
        if (dash := std.mem.indexOfScalar(u8, part, '-')) {
            const leftStr = trim(part[0..dash]);
            const rightStr = trim(part[dash + 1 ..]);
            const startP: u32 = if (leftStr.len == 0) 1 else (std.fmt.parseInt(u32, leftStr, 10) catch {
                out.deinit(alloc);
                return null;
            });
            const endP: u32 = if (rightStr.len == 0) totalPages else (std.fmt.parseInt(u32, rightStr, 10) catch {
                out.deinit(alloc);
                return null;
            });
            if (startP == 0 || endP == 0 || startP > endP) {
                out.deinit(alloc);
                return null;
            }
            const clampedEnd = if (totalPages > 0 && endP > totalPages) totalPages else endP;
            if (startP <= clampedEnd) {
                try out.append(alloc, PageRangeSpan{ startPage: startP, endPage: clampedEnd });
            }
        } else {
            const p = std.fmt.parseInt(u32, part, 10) catch {
                out.deinit(alloc);
                return null;
            };
            if (p == 0) {
                out.deinit(alloc);
                return null;
            }
            if (totalPages == 0 || p <= totalPages) {
                try out.append(alloc, PageRangeSpan{ startPage: p, endPage: p });
            }
        }
    }
    return out;
}

/// Intersect a requested `ScreenshotClip` with `(boundsW, boundsH)` and validate non-empty area.
pub fn intersectClipWithBounds(clip: ScreenshotClip, boundsW: f64, boundsH: f64): ScreenshotClip? {
    const x1 = if (clip.x < 0.0) 0.0 else clip.x;
    const y1 = if (clip.y < 0.0) 0.0 else clip.y;
    const x2Raw = clip.x + clip.width;
    const y2Raw = clip.y + clip.height;
    const x2 = if (x2Raw > boundsW) boundsW else x2Raw;
    const y2 = if (y2Raw > boundsH) boundsH else y2Raw;
    if (x2 <= x1 || y2 <= y1) return null;
    return ScreenshotClip{
        x: x1,
        y: y1,
        width: x2 - x1,
        height: y2 - y1,
        scale: clip.scale,
    };
}

/// Compute CDP `Page.captureScreenshot` integer quality (0..100) from BiDi float `[0.0..1.0]`.
pub fn bidiQualityToCdpQuality(qOpt: f64?): u8 {
    const q = qOpt ?? 1.0;
    if (q <= 0.0) return 0;
    if (q >= 1.0) return 100;
    return u8(@round(q * 100.0));
}
