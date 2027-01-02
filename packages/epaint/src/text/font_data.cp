// packages/epaint/src/text/font_data.cp — FontData and FontVariationAxis (epaint::text::font_data)
const std = @import("std");
import { Rangef } from "../../../emath/src/index.cp";
import { FontTweak, Tag } from "./font_tweak.cp";
import { OwnedList } from "../util.cp";

/// A single variation axis of a variable font, e.g. weight (`wght`) or width (`wdth`).
pub struct FontVariationAxis {
    /// Axis tag, e.g. `wght` or `wdth`.
    tag: Tag,
    /// Optional human-readable axis name (e.g. "Weight").
    name: ([]const u8)? = null,
    /// Valid range `[min, max]`.
    range: Rangef = Rangef{ min: 0.0, max: 0.0 },
    /// Default axis value.
    default_val: f32 = 0.0,
    /// Whether the font recommends hiding this axis from UI.
    hidden: bool = false,

    pub fn eq(other: FontVariationAxis): bool {
        const name_eq = if (_.name != null && other.name != null)
            std.mem.eql(u8, _.name.?, other.name.?)
        else
            (_.name == null && other.name == null);
        return _.tag.eq(other.tag)
            && name_eq
            && _.range.min == other.range.min
            && _.range.max == other.range.max
            && _.default_val == other.default_val
            && _.hidden == other.hidden;
    }
}

/// A `.ttf` or `.otf` font file byte slice and face index with layout/rendering tweaks.
pub struct FontData {
    /// Raw bytes of the font file (borrowed or owned depending on `owned`).
    font_bytes: []const u8 = "",
    /// True if `font_bytes` was allocated and should be freed on `deinit`.
    owned: bool = false,
    /// Which font face index in a TrueType collection (`.ttc`) to use (usually 0).
    index: u32 = 0,
    /// Tweaks to how this font face is laid out and rendered.
    tweak: FontTweak = FontTweak.default(),

    /// Wrap static/borrowed font bytes without copying.
    pub static fn fromStatic(raw_bytes: []const u8): FontData {
        return FontData{
            font_bytes: raw_bytes,
            owned: false,
            index: 0,
            tweak: FontTweak.default(),
        };
    }

    /// Create `FontData` by copying bytes into owned memory.
    pub static fn fromOwned(alloc: std.mem.Allocator, raw_bytes: []const u8): FontData! {
        const dup = unsafe { alloc.dupe(u8, raw_bytes) }?;
        return FontData{
            font_bytes: dup,
            owned: true,
            index: 0,
            tweak: FontTweak.default(),
        };
    }

    /// Create `FontData` with a specific face index.
    pub static fn fromBlob(raw_bytes: []const u8, index: u32): FontData {
        return FontData{
            font_bytes: raw_bytes,
            owned: false,
            index: index,
            tweak: FontTweak.default(),
        };
    }

    /// Free owned bytes if applicable.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.font_bytes.len > 0) {
            unsafe { alloc.free(_.font_bytes); }
            _.font_bytes = "";
            _.owned = false;
        }
    }

    /// Clone this `FontData` (duplicates bytes if owned).
    pub fn clone(alloc: std.mem.Allocator): FontData! {
        if (_.owned) {
            const dup = unsafe { alloc.dupe(u8, _.font_bytes) }?;
            return FontData{
                font_bytes: dup,
                owned: true,
                index: _.index,
                tweak: _.tweak,
            };
        }
        return _;
    }

    /// Return the raw font file bytes.
    pub fn bytes(): []const u8 {
        return _.font_bytes;
    }

    /// Return a copy with updated `FontTweak`.
    pub fn withTweak(tweak_in: FontTweak): FontData {
        return FontData{
            font_bytes: _.font_bytes,
            owned: _.owned,
            index: _.index,
            tweak: tweak_in,
        };
    }

    /// Parse OpenType `fvar` table (if present) to discover variable font axes.
    pub fn variationAxes(alloc: std.mem.Allocator): OwnedList<FontVariationAxis>! {
        let out = OwnedList<FontVariationAxis>.init();
        errdefer out.deinit(alloc);

        const data = _.font_bytes;
        if (data.len < 12) return out;

        const num_tables: u16 = std.mem.readInt(u16, data[4..6], .big);
        let fvar_offset: usize = 0;
        let fvar_len: usize = 0;

        for (i of 0..usize(num_tables)) {
            const rec_off = 12 + i * 16;
            if (rec_off + 16 > data.len) break;
            if (std.mem.eql(u8, data[rec_off..(rec_off + 4)], "fvar")) {
                fvar_offset = usize(std.mem.readInt(u32, data[(rec_off + 8)..(rec_off + 12)], .big));
                fvar_len = usize(std.mem.readInt(u32, data[(rec_off + 12)..(rec_off + 16)], .big));
                break;
            }
        }

        if (fvar_offset == 0 || fvar_len < 16 || fvar_offset + fvar_len > data.len) {
            return out;
        }

        const axes_array_off = usize(std.mem.readInt(u16, data[(fvar_offset + 4)..(fvar_offset + 6)], .big));
        const axis_count = usize(std.mem.readInt(u16, data[(fvar_offset + 8)..(fvar_offset + 10)], .big));
        const axis_size = usize(std.mem.readInt(u16, data[(fvar_offset + 10)..(fvar_offset + 12)], .big));

        if (axis_size < 20) return out;

        for (a of 0..axis_count) {
            const off = fvar_offset + axes_array_off + a * axis_size;
            if (off + 20 > data.len) break;
            const tag = Tag.fromBytes([data[off], data[off + 1], data[off + 2], data[off + 3]]);
            const min_fixed = std.mem.readInt(i32, data[(off + 4)..(off + 8)], .big);
            const def_fixed = std.mem.readInt(i32, data[(off + 8)..(off + 12)], .big);
            const max_fixed = std.mem.readInt(i32, data[(off + 12)..(off + 16)], .big);
            const flags = std.mem.readInt(u16, data[(off + 16)..(off + 18)], .big);

            out.append(alloc, FontVariationAxis{
                tag: tag,
                name: null,
                range: Rangef{
                    min: f32(min_fixed) / 65536.0,
                    max: f32(max_fixed) / 65536.0,
                },
                default_val: f32(def_fixed) / 65536.0,
                hidden: (flags & 0x0001) != 0,
            })?;
        }
        return out;
    }

    pub fn eq(other: FontData): bool {
        return _.index == other.index
            && _.tweak.eq(other.tweak)
            && std.mem.eql(u8, _.font_bytes, other.font_bytes);
    }
}
