// packages/epaint/src/text/layout_job.cp — LayoutJob, LayoutSection, TextFormat, TextWrapMode, TextWrapping (epaint::text::text_layout_types)
const std = @import("std");
import { Align, canonicalF32Bits } from "../../../emath/src/index.cp";
import { Color32 } from "../../../ecolor/src/index.cp";
import { CornerRadius } from "../corner_radius.cp";
import { Margin } from "../margin.cp";
import { Stroke } from "../stroke.cp";
import { FontId } from "./font_id.cp";
import { VariationCoords } from "./font_tweak.cp";
import { ByteIndex, ByteRange } from "./index.cp";
import { OwnedList } from "../util.cp";

/// Formatting options for a contiguous section of text.
pub struct TextFormat {
    font_id: FontId = FontId.default(),
    /// Extra spacing between letters, in points.
    extra_letter_spacing: f32 = 0.0,
    /// Explicit line height of the text in points (null = determined by font).
    line_height: f32? = null,
    /// Text color.
    color: Color32 = Color32.GRAY,
    /// Background color covering the font height.
    background: Color32 = Color32.TRANSPARENT,
    /// Amount to expand background fill by (visual only, default 1.0).
    expand_bg: f32 = 1.0,
    /// Inner margin of the background.
    background_margin: Margin = Margin.ZERO,
    /// Corner radius of the background.
    background_corner_radius: CornerRadius = CornerRadius.ZERO,
    /// Outline of the background, painted inside its edge.
    background_stroke: Stroke = Stroke.NONE,
    /// Font variation coordinates.
    coords: VariationCoords = VariationCoords{ items: undefined, len: 0 },
    /// Faux-italics slant.
    italics: bool = false,
    /// Underline stroke at the bottom of the font.
    underline: Stroke = Stroke.NONE,
    /// Strikethrough stroke at the middle of the font.
    strikethrough: Stroke = Stroke.NONE,
    /// Vertical alignment within the row.
    valign: Align = .Max,

    pub static fn default(): TextFormat {
        return TextFormat{
            font_id: FontId.default(),
            extra_letter_spacing: 0.0,
            line_height: null,
            color: Color32.GRAY,
            background: Color32.TRANSPARENT,
            expand_bg: 1.0,
            background_margin: Margin.ZERO,
            background_corner_radius: CornerRadius.ZERO,
            background_stroke: Stroke.NONE,
            coords: VariationCoords.default(),
            italics: false,
            underline: Stroke.NONE,
            strikethrough: Stroke.NONE,
            valign: .Max,
        };
    }

    pub static fn simple(font_id: FontId, color: Color32): TextFormat {
        let fmt = TextFormat.default();
        fmt.font_id = font_id;
        fmt.color = color;
        return fmt;
    }

    pub fn eq(other: TextFormat): bool {
        const lh_eq = if (_.line_height != null && other.line_height != null)
            _.line_height.? == other.line_height.?
        else
            (_.line_height == null && other.line_height == null);
        return _.font_id.eq(other.font_id)
            && _.extra_letter_spacing == other.extra_letter_spacing
            && lh_eq
            && _.color.eql(other.color)
            && _.background.eql(other.background)
            && _.expand_bg == other.expand_bg
            && _.background_margin.eq(other.background_margin)
            && _.background_corner_radius.eq(other.background_corner_radius)
            && _.background_stroke.eq(other.background_stroke)
            && _.coords.eq(other.coords)
            && _.italics == other.italics
            && _.underline.eq(other.underline)
            && _.strikethrough.eq(other.strikethrough)
            && _.valign == other.valign;
    }

    pub fn hash(): u64 {
        let h: u64 = _.font_id.hash();
        h = (h *% 1099511628211) ^ u64(canonicalF32Bits(_.extra_letter_spacing));
        if (lh := _.line_height) {
            h = (h *% 1099511628211) ^ u64(canonicalF32Bits(lh));
        }
        h = (h *% 1099511628211) ^ u64(_.color.r()) ^ (u64(_.color.g()) << 8) ^ (u64(_.color.b()) << 16) ^ (u64(_.color.a()) << 24);
        h = (h *% 1099511628211) ^ u64(_.background.r()) ^ (u64(_.background.g()) << 8) ^ (u64(_.background.b()) << 16) ^ (u64(_.background.a()) << 24);
        h = (h *% 1099511628211) ^ u64(canonicalF32Bits(_.expand_bg));
        h = (h *% 1099511628211) ^ _.background_corner_radius.hash();
        h = (h *% 1099511628211) ^ _.background_stroke.hash();
        h = (h *% 1099511628211) ^ _.coords.hash();
        h = (h *% 1099511628211) ^ (if (_.italics) @as(u64, 1) else @as(u64, 0));
        h = (h *% 1099511628211) ^ _.underline.hash();
        h = (h *% 1099511628211) ^ _.strikethrough.hash();
        return h;
    }
}

/// A contiguous range of `LayoutJob.text` that shares the same `TextFormat`.
pub struct LayoutSection {
    /// Leading horizontal space (e.g. first-row indentation).
    leading_space: f32 = 0.0,
    /// Hanging indent for wrapped continuation rows of a paragraph.
    wrap_indent: f32 = 0.0,
    /// Byte range into `LayoutJob.text`.
    byte_range: ByteRange = ByteRange{ start: ByteIndex.ZERO, end: ByteIndex.ZERO },
    /// Formatting applied to this section.
    format: TextFormat = TextFormat.default(),

    pub static fn new(byte_range: ByteRange, format: TextFormat): LayoutSection {
        return LayoutSection{
            leading_space: 0.0,
            wrap_indent: 0.0,
            byte_range: byte_range,
            format: format,
        };
    }

    pub fn eq(other: LayoutSection): bool {
        return _.leading_space == other.leading_space
            && _.wrap_indent == other.wrap_indent
            && _.byte_range.eq(other.byte_range)
            && _.format.eq(other.format);
    }

    pub fn hash(): u64 {
        let h: u64 = u64(canonicalF32Bits(_.leading_space));
        h = (h *% 1099511628211) ^ u64(canonicalF32Bits(_.wrap_indent));
        h = (h *% 1099511628211) ^ u64(_.byte_range.start.value);
        h = (h *% 1099511628211) ^ u64(_.byte_range.end.value);
        h = (h *% 1099511628211) ^ _.format.hash();
        return h;
    }
}

/// High-level text wrapping and elision mode.
pub enum TextWrapMode {
    /// Expand container when reaching its boundary.
    Extend,
    /// Wrap to the next line.
    Wrap,
    /// Truncate with an ellipsis ("…").
    Truncate,

    pub fn eq(other: TextWrapMode): bool {
        return _ == other;
    }
}

/// Controls text wrapping and elision of a `LayoutJob`.
pub struct TextWrapping {
    /// Wrap text so no row is wider than this (`inf` disables wrapping).
    max_width: f32 = std.math.inf(f32),
    /// Maximum number of rows (`maxInt(usize)` for unlimited).
    max_rows: usize = std.math.maxInt(usize),
    /// Allow breaking between any characters instead of only word boundaries.
    break_anywhere: bool = false,
    /// Character appended to elided text (default U+2026 '…').
    overflow_character: u21? = 0x2026,

    pub static fn default(): TextWrapping {
        return TextWrapping{
            max_width: std.math.inf(f32),
            max_rows: std.math.maxInt(usize),
            break_anywhere: false,
            overflow_character: 0x2026,
        };
    }

    pub static fn fromWrapModeAndWidth(mode: TextWrapMode, max_width: f32): TextWrapping {
        switch (mode) {
            .Extend => return TextWrapping.noMaxWidth(),
            .Wrap => return TextWrapping.wrapAtWidth(max_width),
            .Truncate => return TextWrapping.truncateAtWidth(max_width),
        }
    }

    pub static fn noMaxWidth(): TextWrapping {
        return TextWrapping.default();
    }

    pub static fn wrapAtWidth(max_width: f32): TextWrapping {
        let w = TextWrapping.default();
        w.max_width = max_width;
        return w;
    }

    pub static fn truncateAtWidth(max_width: f32): TextWrapping {
        let w = TextWrapping.default();
        w.max_width = max_width;
        w.max_rows = 1;
        w.break_anywhere = true;
        return w;
    }

    pub fn eq(other: TextWrapping): bool {
        const oc_eq = if (_.overflow_character != null && other.overflow_character != null)
            _.overflow_character.? == other.overflow_character.?
        else
            (_.overflow_character == null && other.overflow_character == null);
        return _.max_width == other.max_width
            && _.max_rows == other.max_rows
            && _.break_anywhere == other.break_anywhere
            && oc_eq;
    }

    pub fn hash(): u64 {
        let h: u64 = u64(canonicalF32Bits(_.max_width));
        h = (h *% 1099511628211) ^ u64(_.max_rows);
        h = (h *% 1099511628211) ^ (if (_.break_anywhere) @as(u64, 1) else @as(u64, 0));
        if (oc := _.overflow_character) {
            h = (h *% 1099511628211) ^ u64(oc);
        }
        return h;
    }
}

/// Describes a rich-text layout task with mixed fonts, colors, backgrounds, and wrapping rules.
pub struct LayoutJob {
    /// Complete UTF-8 text of the job.
    text: OwnedList<u8> = OwnedList<u8>.init(),
    /// Contiguous, ordered, non-overlapping sections covering `text`.
    sections: OwnedList<LayoutSection> = OwnedList<LayoutSection>.init(),
    /// Wrapping and elision rules.
    wrap: TextWrapping = TextWrapping.default(),
    /// Minimum height of the first row.
    first_row_min_height: f32 = 0.0,
    /// Whether `\n` starts a new paragraph (default true).
    break_on_newline: bool = true,
    /// Horizontal alignment (`Min`=Left, `Center`, `Max`=Right).
    halign: Align = .Min,
    /// Justify wrapped lines to fill `wrap.max_width`.
    justify: bool = false,
    /// Round output sizes to `GUI_ROUNDING`.
    round_output_to_gui: bool = true,
    /// Include trailing whitespace when computing alignment width (true for text editors).
    keep_trailing_whitespace: bool = false,

    pub static fn default(): LayoutJob {
        return LayoutJob{
            text: OwnedList<u8>.init(),
            sections: OwnedList<LayoutSection>.init(),
            wrap: TextWrapping.default(),
            first_row_min_height: 0.0,
            break_on_newline: true,
            halign: .Min,
            justify: false,
            round_output_to_gui: true,
            keep_trailing_whitespace: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.text.deinit(alloc);
        _.sections.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): LayoutJob! {
        let out = LayoutJob{
            text: OwnedList<u8>.init(),
            sections: OwnedList<LayoutSection>.init(),
            wrap: _.wrap,
            first_row_min_height: _.first_row_min_height,
            break_on_newline: _.break_on_newline,
            halign: _.halign,
            justify: _.justify,
            round_output_to_gui: _.round_output_to_gui,
            keep_trailing_whitespace: _.keep_trailing_whitespace,
        };
        errdefer out.deinit(alloc);
        out.text.appendSlice(alloc, _.text.items)?;
        out.sections.appendSlice(alloc, _.sections.items)?;
        return out;
    }

    pub fn clear(*_) {
        _.text.clearRetainingCapacity();
        _.sections.clearRetainingCapacity();
    }

    /// Create a simple single-format `LayoutJob` with newline breaking and wrap width.
    pub static fn simple(alloc: std.mem.Allocator, text_in: []const u8, font_id: FontId, color: Color32, wrap_width: f32): LayoutJob! {
        let job = LayoutJob.default();
        errdefer job.deinit(alloc);
        job.wrap.max_width = wrap_width;
        job.append(alloc, text_in, 0.0, TextFormat.simple(font_id, color))?;
        return job;
    }

    /// Create a `LayoutJob` with a single `TextFormat` and newline breaking.
    pub static fn simpleFormat(alloc: std.mem.Allocator, text_in: []const u8, format: TextFormat): LayoutJob! {
        let job = LayoutJob.default();
        errdefer job.deinit(alloc);
        job.append(alloc, text_in, 0.0, format)?;
        return job;
    }

    /// Create a single-line `LayoutJob` where `\n` does not break lines.
    pub static fn simpleSingleline(alloc: std.mem.Allocator, text_in: []const u8, font_id: FontId, color: Color32): LayoutJob! {
        let job = LayoutJob.default();
        errdefer job.deinit(alloc);
        job.break_on_newline = false;
        job.append(alloc, text_in, 0.0, TextFormat.simple(font_id, color))?;
        return job;
    }

    pub static fn singleSection(alloc: std.mem.Allocator, text_in: []const u8, format: TextFormat): LayoutJob! {
        return LayoutJob.simpleFormat(alloc, text_in, format);
    }

    pub fn isEmpty(): bool {
        return _.sections.items.len == 0;
    }

    pub fn textSlice(): []const u8 {
        return _.text.items;
    }

    /// Append text with the given leading space and `TextFormat`.
    /// Automatically merges into the previous section when formats match and `leading_space == 0`.
    pub fn append(*_, alloc: std.mem.Allocator, text_in: []const u8, leading_space: f32, format: TextFormat): ! {
        const start = _.text.items.len;
        _.text.appendSlice(alloc, text_in)?;
        const end = _.text.items.len;

        if (leading_space == 0.0 && _.sections.items.len > 0) {
            const last_idx = _.sections.items.len - 1;
            if (_.sections.items[last_idx].format.eq(format)) {
                _.sections.items[last_idx].byte_range.end = ByteIndex.new(end);
                return;
            }
        }

        let sec = LayoutSection.new(ByteRange.new(start, end), format);
        sec.leading_space = leading_space;
        _.sections.append(alloc, sec)?;
    }

    /// Return the `TextFormat` of the section containing `byte_idx` (or the last section if past end).
    pub fn formatAtByte(byte_idx: ByteIndex): TextFormat {
        if (_.sections.items.len == 0) {
            return TextFormat.default();
        }
        for (sec of _.sections.items) {
            if (byte_idx.value < sec.byte_range.end.value) {
                return sec.format;
            }
        }
        return _.sections.items[_.sections.items.len - 1].format;
    }

    /// Effective wrap width with small rounding margin when `round_output_to_gui` is enabled.
    pub fn effectiveWrapWidth(): f32 {
        if (_.round_output_to_gui) {
            return _.wrap.max_width + 0.5;
        }
        return _.wrap.max_width;
    }

    /// Compute a 64-bit hash of the entire `LayoutJob` for `GalleyCache`.
    pub fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        for (b of _.text.items) {
            h ^= u64(b);
            h *%= 1099511628211;
        }
        for (sec of _.sections.items) {
            h ^= sec.hash();
            h *%= 1099511628211;
        }
        h ^= _.wrap.hash();
        h *%= 1099511628211;
        h ^= u64(canonicalF32Bits(_.first_row_min_height));
        h *%= 1099511628211;
        h ^= (if (_.break_on_newline) @as(u64, 1) else @as(u64, 0))
            | (if (_.justify) @as(u64, 2) else @as(u64, 0))
            | (if (_.round_output_to_gui) @as(u64, 4) else @as(u64, 0))
            | (if (_.keep_trailing_whitespace) @as(u64, 8) else @as(u64, 0));
        return h;
    }

    pub fn eq(other: *const LayoutJob): bool {
        if (!std.mem.eql(u8, _.text.items, other.text.items)) return false;
        if (_.sections.items.len != other.sections.items.len) return false;
        for (i of 0.._.sections.items.len) {
            if (!_.sections.items[i].eq(other.sections.items[i])) return false;
        }
        return _.wrap.eq(other.wrap)
            && _.first_row_min_height == other.first_row_min_height
            && _.break_on_newline == other.break_on_newline
            && _.halign == other.halign
            && _.justify == other.justify
            && _.round_output_to_gui == other.round_output_to_gui
            && _.keep_trailing_whitespace == other.keep_trailing_whitespace;
    }
}
