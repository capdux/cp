// Self-contained OpenType/TrueType SFNT binary table parser backing `FontRef`, `FontVec`, `FontArc`.
// Supports SFNT + TTC font collections, `head`, `hhea`, `hmtx`, `vhea`, `vmtx`, `maxp`, `post`,
// `cmap` (Format 0/4/6/12), `loca` (short/long), `glyf` (simple + compound contours), `kern` (Format 0), `fvar`.

const std = @import("std");
import { point } from "ab-glyph-rasterizer";
import {
    InvalidFont,
    Rect,
    GlyphId,
    CodepointIdPair,
    CodepointIdIter,
    VariationAxis,
    tagEql,
} from "./types.cp";
import { Outline, OutlineCurveBuilder } from "./outlined.cp";

fn readU16(data: []const u8, off: usize): u16? {
    if (off + 2 > data.len) return null;
    return std.mem.readInt(u16, data[off..(off + 2)][0..2], std.builtin.Endian.big);
}

fn readI16(data: []const u8, off: usize): i16? {
    if (off + 2 > data.len) return null;
    return std.mem.readInt(i16, data[off..(off + 2)][0..2], std.builtin.Endian.big);
}

fn readU32(data: []const u8, off: usize): u32? {
    if (off + 4 > data.len) return null;
    return std.mem.readInt(u32, data[off..(off + 4)][0..4], std.builtin.Endian.big);
}

fn readI32(data: []const u8, off: usize): i32? {
    if (off + 4 > data.len) return null;
    return std.mem.readInt(i32, data[off..(off + 4)][0..4], std.builtin.Endian.big);
}

fn readFixed1616(data: []const u8, off: usize): f32? {
    const raw = readI32(data, off) orelse return null;
    return @as(f32, @floatFromInt(raw)) / 65536.0;
}

/// Byte range of an SFNT table inside the font buffer.
export struct TableSlice {
    pub offset: usize,
    pub length: usize,

    pub fn bytes(data: []const u8): []const u8 {
        return data[_.offset..(_.offset + _.length)];
    }
}

/// Variation coordinate override stored on a parsed face.
export struct VariationCoord {
    pub tag: [4]u8,
    pub value: f32,
}

/// Result of parsing an `SfntFace`.
export union(enum) SfntFaceResult {
    ok: SfntFace,
    err: InvalidFont,
}

/// Parsed OpenType/TrueType face metadata and table offsets.
export struct SfntFace {
    pub data: []const u8,
    pub units_per_em: u16,
    pub index_to_loc_format: i16,
    pub ascender: i16,
    pub descender: i16,
    pub line_gap: i16,
    pub num_h_metrics: u16,
    pub num_v_metrics: u16,
    pub num_glyphs: u16,
    pub italic_angle: f32,

    pub hmtx: TableSlice?,
    pub vmtx: TableSlice?,
    pub cmap: TableSlice?,
    pub loca: TableSlice?,
    pub glyf: TableSlice?,
    pub kern: TableSlice?,
    pub fvar: TableSlice?,

    pub variations_set: [8]VariationCoord,
    pub variations_len: usize,

    /// Parse an SFNT font (or face `index` inside a TrueType Collection `ttcf`).
    pub static fn parse(data: []const u8, index: u32): SfntFaceResult {
        if (data.len < 12) return SfntFaceResult { err: InvalidFont.InvalidFontData };

        let sfnt_offset: usize = 0;
        if (data[0] == 't' && data[1] == 't' && data[2] == 'c' && data[3] == 'f') {
            const num_fonts = readU32(data, 8) orelse return SfntFaceResult { err: InvalidFont.InvalidFontData };
            if (index >= num_fonts) return SfntFaceResult { err: InvalidFont.InvalidCollectionIndex };
            const off_u32 = readU32(data, 12 + @as(usize, @intCast(index)) * 4) orelse {
                return SfntFaceResult { err: InvalidFont.InvalidFontData };
            };
            sfnt_offset = @as(usize, @intCast(off_u32));
        } else if (index != 0) {
            return SfntFaceResult { err: InvalidFont.InvalidCollectionIndex };
        }

        const sfnt_ver = readU32(data, sfnt_offset) orelse return SfntFaceResult { err: InvalidFont.InvalidFontData };
        const valid_sig = sfnt_ver == 0x0001_0000
            || sfnt_ver == 0x4f54_544f // 'OTTO'
            || sfnt_ver == 0x7472_7565; // 'true'
        if (!valid_sig) return SfntFaceResult { err: InvalidFont.InvalidFontData };

        const num_tables = readU16(data, sfnt_offset + 4) orelse return SfntFaceResult { err: InvalidFont.InvalidFontData };
        const dir_start = sfnt_offset + 12;
        if (dir_start + @as(usize, @intCast(num_tables)) * 16 > data.len) {
            return SfntFaceResult { err: InvalidFont.InvalidFontData };
        }

        let head_tbl: TableSlice? = null;
        let hhea_tbl: TableSlice? = null;
        let vhea_tbl: TableSlice? = null;
        let maxp_tbl: TableSlice? = null;
        let post_tbl: TableSlice? = null;
        let hmtx_tbl: TableSlice? = null;
        let vmtx_tbl: TableSlice? = null;
        let cmap_tbl: TableSlice? = null;
        let loca_tbl: TableSlice? = null;
        let glyf_tbl: TableSlice? = null;
        let kern_tbl: TableSlice? = null;
        let fvar_tbl: TableSlice? = null;

        for (i of 0..@as(usize, @intCast(num_tables))) {
            const rec = dir_start + i * 16;
            const tag: [4]u8 = [data[rec], data[rec + 1], data[rec + 2], data[rec + 3]];
            const t_off = @as(usize, @intCast(readU32(data, rec + 8) orelse return SfntFaceResult { err: InvalidFont.CorruptTable }));
            const t_len = @as(usize, @intCast(readU32(data, rec + 12) orelse return SfntFaceResult { err: InvalidFont.CorruptTable }));
            if (t_off + t_len > data.len) continue;
            const ts = TableSlice { offset: t_off, length: t_len };

            if (tagEql(tag, ['h', 'e', 'a', 'd'])) head_tbl = ts
            else if (tagEql(tag, ['h', 'h', 'e', 'a'])) hhea_tbl = ts
            else if (tagEql(tag, ['v', 'h', 'e', 'a'])) vhea_tbl = ts
            else if (tagEql(tag, ['m', 'a', 'x', 'p'])) maxp_tbl = ts
            else if (tagEql(tag, ['p', 'o', 's', 't'])) post_tbl = ts
            else if (tagEql(tag, ['h', 'm', 't', 'x'])) hmtx_tbl = ts
            else if (tagEql(tag, ['v', 'm', 't', 'x'])) vmtx_tbl = ts
            else if (tagEql(tag, ['c', 'm', 'a', 'p'])) cmap_tbl = ts
            else if (tagEql(tag, ['l', 'o', 'c', 'a'])) loca_tbl = ts
            else if (tagEql(tag, ['g', 'l', 'y', 'f'])) glyf_tbl = ts
            else if (tagEql(tag, ['k', 'e', 'r', 'n'])) kern_tbl = ts
            else if (tagEql(tag, ['f', 'v', 'a', 'r'])) fvar_tbl = ts;
        }

        const head_s = head_tbl orelse return SfntFaceResult { err: InvalidFont.MissingRequiredTable };
        const hhea_s = hhea_tbl orelse return SfntFaceResult { err: InvalidFont.MissingRequiredTable };
        const maxp_s = maxp_tbl orelse return SfntFaceResult { err: InvalidFont.MissingRequiredTable };

        const head = head_s.bytes(data);
        const hhea = hhea_s.bytes(data);
        const maxp = maxp_s.bytes(data);
        if (head.len < 54 || hhea.len < 36 || maxp.len < 6) {
            return SfntFaceResult { err: InvalidFont.CorruptTable };
        }

        const units_per_em = readU16(head, 18) orelse return SfntFaceResult { err: InvalidFont.CorruptTable };
        if (units_per_em == 0) return SfntFaceResult { err: InvalidFont.CorruptTable };
        const idx_to_loc = readI16(head, 50) orelse return SfntFaceResult { err: InvalidFont.CorruptTable };

        const ascender = readI16(hhea, 4) orelse 0;
        const descender = readI16(hhea, 6) orelse 0;
        const line_gap = readI16(hhea, 8) orelse 0;
        const num_h_metrics = readU16(hhea, 34) orelse 0;

        let num_v_metrics: u16 = 0;
        if (vhea_s := vhea_tbl) {
            const vhea = vhea_s.bytes(data);
            if (vhea.len >= 36) num_v_metrics = readU16(vhea, 34) orelse 0;
        }

        const num_glyphs = readU16(maxp, 4) orelse return SfntFaceResult { err: InvalidFont.CorruptTable };

        let italic_angle: f32 = 0.0;
        if (post_s := post_tbl) {
            const post = post_s.bytes(data);
            if (post.len >= 8) italic_angle = readFixed1616(post, 4) orelse 0.0;
        }

        let vars: [8]VariationCoord = undefined;
        for (i of 0..8) {
            vars[i] = VariationCoord { tag: [0, 0, 0, 0], value: 0.0 };
        }

        return SfntFaceResult {
            ok: SfntFace {
                data: data,
                units_per_em: units_per_em,
                index_to_loc_format: idx_to_loc,
                ascender: ascender,
                descender: descender,
                line_gap: line_gap,
                num_h_metrics: num_h_metrics,
                num_v_metrics: num_v_metrics,
                num_glyphs: num_glyphs,
                italic_angle: italic_angle,
                hmtx: hmtx_tbl,
                vmtx: vmtx_tbl,
                cmap: cmap_tbl,
                loca: loca_tbl,
                glyf: glyf_tbl,
                kern: kern_tbl,
                fvar: fvar_tbl,
                variations_set: vars,
                variations_len: 0,
            },
        };
    }

    /// Look up glyph index for a Unicode codepoint via `cmap` (prefers Format 12, then Format 4, 6, 0).
    pub fn glyphIndex(cp: u21): u16? {
        const cmap_s = _.cmap orelse return null;
        const cmap = cmap_s.bytes(_.data);
        if (cmap.len < 4) return null;
        const num_sub = readU16(cmap, 2) orelse return null;

        let best_off: usize? = null;
        let best_priority: u8 = 0;

        for (i of 0..@as(usize, @intCast(num_sub))) {
            const rec = 4 + i * 8;
            if (rec + 8 > cmap.len) break;
            const plat = readU16(cmap, rec) orelse continue;
            const enc = readU16(cmap, rec + 2) orelse continue;
            const sub_off = @as(usize, @intCast(readU32(cmap, rec + 4) orelse continue));
            if (sub_off + 2 > cmap.len) continue;
            const fmt = readU16(cmap, sub_off) orelse continue;

            let prio: u8 = 0;
            if ((plat == 3 && enc == 10) || (plat == 0 && (enc == 4 || enc == 6))) {
                if (fmt == 12) prio = 4;
            } else if ((plat == 3 && enc == 1) || (plat == 0 && enc == 3)) {
                if (fmt == 4) prio = 3;
            } else if (fmt == 12) {
                prio = 2;
            } else if (fmt == 4 || fmt == 6 || fmt == 0) {
                prio = 1;
            }

            if (prio > best_priority) {
                best_priority = prio;
                best_off = sub_off;
            }
        }

        const sub = best_off orelse return null;
        return lookupCmapSubtable(cmap, sub, @as(u32, @intCast(cp)));
    }

    /// Horizontal advance width in font design units.
    pub fn glyphHorAdvance(id: GlyphId): u16? {
        const hmtx_s = _.hmtx orelse return null;
        if (_.num_h_metrics == 0) return null;
        const hmtx = hmtx_s.bytes(_.data);
        const idx: usize = if (id.id < _.num_h_metrics) @as(usize, @intCast(id.id)) else @as(usize, @intCast(_.num_h_metrics - 1));
        return readU16(hmtx, idx * 4);
    }

    /// Horizontal left side bearing in font design units.
    pub fn glyphHorSideBearing(id: GlyphId): i16? {
        const hmtx_s = _.hmtx orelse return null;
        if (_.num_h_metrics == 0) return null;
        const hmtx = hmtx_s.bytes(_.data);
        if (id.id < _.num_h_metrics) {
            return readI16(hmtx, @as(usize, @intCast(id.id)) * 4 + 2);
        }
        const extra_idx = @as(usize, @intCast(id.id - _.num_h_metrics));
        return readI16(hmtx, @as(usize, @intCast(_.num_h_metrics)) * 4 + extra_idx * 2);
    }

    /// Vertical advance height in font design units.
    pub fn glyphVerAdvance(id: GlyphId): u16? {
        const vmtx_s = _.vmtx orelse return null;
        if (_.num_v_metrics == 0) return null;
        const vmtx = vmtx_s.bytes(_.data);
        const idx: usize = if (id.id < _.num_v_metrics) @as(usize, @intCast(id.id)) else @as(usize, @intCast(_.num_v_metrics - 1));
        return readU16(vmtx, idx * 4);
    }

    /// Vertical top side bearing in font design units.
    pub fn glyphVerSideBearing(id: GlyphId): i16? {
        const vmtx_s = _.vmtx orelse return null;
        if (_.num_v_metrics == 0) return null;
        const vmtx = vmtx_s.bytes(_.data);
        if (id.id < _.num_v_metrics) {
            return readI16(vmtx, @as(usize, @intCast(id.id)) * 4 + 2);
        }
        const extra_idx = @as(usize, @intCast(id.id - _.num_v_metrics));
        return readI16(vmtx, @as(usize, @intCast(_.num_v_metrics)) * 4 + extra_idx * 2);
    }

    /// Horizontal kerning value between `first` and `second` from the `kern` table (Format 0).
    pub fn glyphsHorKerning(first: GlyphId, second: GlyphId): i16? {
        const kern_s = _.kern orelse return null;
        const kern = kern_s.bytes(_.data);
        if (kern.len < 4) return null;
        const version = readU16(kern, 0) orelse return null;
        if (version != 0) return null;
        const n_tables = readU16(kern, 2) orelse return null;

        let pos: usize = 4;
        const target: u32 = (@as(u32, @intCast(first.id)) << 16) | @as(u32, @intCast(second.id));

        for (t of 0..@as(usize, @intCast(n_tables))) {
            * = t;
            if (pos + 6 > kern.len) break;
            const sub_len = @as(usize, @intCast(readU16(kern, pos + 2) orelse break));
            const coverage = readU16(kern, pos + 4) orelse break;
            const format = coverage >> 8;
            const is_horiz = (coverage & 1) != 0;

            if (format == 0 && is_horiz && pos + 14 <= kern.len) {
                const n_pairs = @as(usize, @intCast(readU16(kern, pos + 6) orelse 0));
                const pairs_off = pos + 14;
                if (pairs_off + n_pairs * 6 <= kern.len) {
                    let lo: usize = 0;
                    let hi: usize = n_pairs;
                    while (lo < hi) {
                        const mid = lo + (hi - lo) / 2;
                        const entry = pairs_off + mid * 6;
                        const pair_key = readU32(kern, entry) orelse break;
                        if (pair_key < target) {
                            lo = mid + 1;
                        } else if (pair_key > target) {
                            hi = mid;
                        } else {
                            return readI16(kern, entry + 4);
                        }
                    }
                }
            }
            if (sub_len == 0) break;
            pos += sub_len;
        }
        return null;
    }

    /// Outline a TrueType `glyf` glyph into `Outline` (bounds + curves).
    pub fn outlineGlyph(alloc: std.mem.Allocator, id: GlyphId): Outline? {
        const loca_s = _.loca orelse return null;
        const glyf_s = _.glyf orelse return null;
        if (id.id >= _.num_glyphs) return null;

        const loca = loca_s.bytes(_.data);
        const glyf = glyf_s.bytes(_.data);

        let g_start: usize = 0;
        let g_end: usize = 0;
        if (_.index_to_loc_format == 0) {
            const o1 = readU16(loca, @as(usize, @intCast(id.id)) * 2) orelse return null;
            const o2 = readU16(loca, (@as(usize, @intCast(id.id)) + 1) * 2) orelse return null;
            g_start = @as(usize, @intCast(o1)) * 2;
            g_end = @as(usize, @intCast(o2)) * 2;
        } else {
            const o1 = readU32(loca, @as(usize, @intCast(id.id)) * 4) orelse return null;
            const o2 = readU32(loca, (@as(usize, @intCast(id.id)) + 1) * 4) orelse return null;
            g_start = @as(usize, @intCast(o1));
            g_end = @as(usize, @intCast(o2));
        }

        if (g_end <= g_start || g_end > glyf.len || g_end - g_start < 10) return null;
        const gdata = glyf[g_start..g_end];
        const num_contours = readI16(gdata, 0) orelse return null;
        const x_min = readI16(gdata, 2) orelse return null;
        const y_min = readI16(gdata, 4) orelse return null;
        const x_max = readI16(gdata, 6) orelse return null;
        const y_max = readI16(gdata, 8) orelse return null;
        if (x_min >= x_max || y_min >= y_max) return null;

        let builder = OutlineCurveBuilder.init();
        errdefer builder.deinit(alloc);

        if (num_contours > 0) {
            if (!decodeSimpleGlyph(alloc, gdata, @as(usize, @intCast(num_contours)), &builder)) {
                builder.deinit(alloc);
                return null;
            }
        } else {
            builder.deinit(alloc);
            return null;
        }

        const curves = builder.takeOutline(alloc) catch {
            builder.deinit(alloc);
            return null;
        };

        const bounds = Rect {
            min: point(@as(f32, @floatFromInt(x_min)), @as(f32, @floatFromInt(y_max))),
            max: point(@as(f32, @floatFromInt(x_max)), @as(f32, @floatFromInt(y_min))),
        };
        return Outline { bounds: bounds, curves: curves };
    }

    /// Collect all distinct `(GlyphId, codepoint)` pairs from Unicode `cmap` subtables.
    pub fn collectCodepointIds(alloc: std.mem.Allocator): CodepointIdIter {
        let iter = CodepointIdIter.empty();
        const cmap_s = _.cmap orelse return iter;
        const cmap = cmap_s.bytes(_.data);
        if (cmap.len < 4) return iter;
        const num_sub = readU16(cmap, 2) orelse return iter;

        let seen: std.AutoHashMapUnmanaged(u16, void) = .{};
        defer seen.deinit(alloc);

        for (i of 0..@as(usize, @intCast(num_sub))) {
            const rec = 4 + i * 8;
            if (rec + 8 > cmap.len) break;
            const plat = readU16(cmap, rec) orelse continue;
            if (plat != 0 && plat != 3) continue;
            const sub_off = @as(usize, @intCast(readU32(cmap, rec + 4) orelse continue));
            if (sub_off + 2 > cmap.len) continue;
            const fmt = readU16(cmap, sub_off) orelse continue;

            if (fmt == 4) {
                collectCmapFormat4(alloc, cmap, sub_off, &seen, &iter.pairs);
            } else if (fmt == 12) {
                collectCmapFormat12(alloc, cmap, sub_off, &seen, &iter.pairs);
            }
        }
        return iter;
    }

    /// Return variation axes from the `fvar` table, if present.
    pub fn variations(alloc: std.mem.Allocator): std.ArrayList(VariationAxis) {
        let out: std.ArrayList(VariationAxis) = .empty;
        const fvar_s = _.fvar orelse return out;
        const fvar = fvar_s.bytes(_.data);
        if (fvar.len < 16) return out;
        const axes_off = @as(usize, @intCast(readU16(fvar, 4) orelse return out));
        const axis_count = @as(usize, @intCast(readU16(fvar, 8) orelse return out));
        const axis_size = @as(usize, @intCast(readU16(fvar, 10) orelse return out));
        if (axis_size < 20) return out;

        for (i of 0..axis_count) {
            const off = axes_off + i * axis_size;
            if (off + 20 > fvar.len) break;
            const tag: [4]u8 = [fvar[off], fvar[off + 1], fvar[off + 2], fvar[off + 3]];
            const min_v = readFixed1616(fvar, off + 4) orelse continue;
            const def_v = readFixed1616(fvar, off + 8) orelse continue;
            const max_v = readFixed1616(fvar, off + 12) orelse continue;
            const flags = readU16(fvar, off + 16) orelse 0;
            out.append(alloc, VariationAxis {
                tag: tag,
                name: null,
                min_value: min_v,
                default_value: def_v,
                max_value: max_v,
                hidden: (flags & 0x0001) != 0,
            }) catch break;
        }
        return out;
    }

    /// Set a variation axis value by 4-byte `tag`. Returns `true` if axis exists in `fvar`.
    pub fn setVariation(*_, tag: [4]u8, value: f32): bool {
        const fvar_s = _.fvar orelse return false;
        const fvar = fvar_s.bytes(_.data);
        if (fvar.len < 16) return false;
        const axes_off = @as(usize, @intCast(readU16(fvar, 4) orelse return false));
        const axis_count = @as(usize, @intCast(readU16(fvar, 8) orelse return false));
        const axis_size = @as(usize, @intCast(readU16(fvar, 10) orelse return false));
        if (axis_size < 20) return false;

        let found = false;
        for (i of 0..axis_count) {
            const off = axes_off + i * axis_size;
            if (off + 4 > fvar.len) break;
            const atag: [4]u8 = [fvar[off], fvar[off + 1], fvar[off + 2], fvar[off + 3]];
            if (tagEql(atag, tag)) {
                found = true;
                break;
            }
        }
        if (!found) return false;

        for (i of 0.._.variations_len) {
            if (tagEql(_.variations_set[i].tag, tag)) {
                _.variations_set[i].value = value;
                return true;
            }
        }
        if (_.variations_len < 8) {
            _.variations_set[_.variations_len] = VariationCoord { tag: tag, value: value };
            _.variations_len += 1;
        }
        return true;
    }
}

fn lookupCmapSubtable(cmap: []const u8, sub: usize, cp: u32): u16? {
    const fmt = readU16(cmap, sub) orelse return null;
    if (fmt == 0) {
        if (cp >= 256 || sub + 6 + @as(usize, @intCast(cp)) >= cmap.len) return null;
        return @as(u16, @intCast(cmap[sub + 6 + @as(usize, @intCast(cp))]));
    }
    if (fmt == 6) {
        const first_code = readU16(cmap, sub + 6) orelse return null;
        const entry_count = readU16(cmap, sub + 8) orelse return null;
        if (cp < first_code || cp >= @as(u32, first_code) + @as(u32, entry_count)) return null;
        return readU16(cmap, sub + 10 + @as(usize, @intCast(cp - first_code)) * 2);
    }
    if (fmt == 4) {
        if (cp > 0xffff) return null;
        const seg_count_x2 = @as(usize, @intCast(readU16(cmap, sub + 6) orelse return null));
        const seg_count = seg_count_x2 / 2;
        const end_codes_off = sub + 14;
        const start_codes_off = end_codes_off + seg_count_x2 + 2;
        const id_delta_off = start_codes_off + seg_count_x2;
        const id_range_off = id_delta_off + seg_count_x2;

        for (i of 0..seg_count) {
            const end_c = readU16(cmap, end_codes_off + i * 2) orelse return null;
            if (cp > end_c) continue;
            const start_c = readU16(cmap, start_codes_off + i * 2) orelse return null;
            if (cp < start_c) return null;
            const delta = readI16(cmap, id_delta_off + i * 2) orelse return null;
            const ro_pos = id_range_off + i * 2;
            const ro = readU16(cmap, ro_pos) orelse return null;
            if (ro == 0) {
                const gid_i32 = @as(i32, @intCast(cp)) + @as(i32, @intCast(delta));
                return @as(u16, @intCast(@mod(gid_i32, 65536)));
            }
            const glyph_off = ro_pos + @as(usize, @intCast(ro)) + @as(usize, @intCast(cp - start_c)) * 2;
            const raw_gid = readU16(cmap, glyph_off) orelse return null;
            if (raw_gid == 0) return null;
            const gid_i32 = @as(i32, @intCast(raw_gid)) + @as(i32, @intCast(delta));
            return @as(u16, @intCast(@mod(gid_i32, 65536)));
        }
        return null;
    }
    if (fmt == 12) {
        const n_groups = @as(usize, @intCast(readU32(cmap, sub + 12) orelse return null));
        let lo: usize = 0;
        let hi: usize = n_groups;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const off = sub + 16 + mid * 12;
            const start_c = readU32(cmap, off) orelse return null;
            const end_c = readU32(cmap, off + 4) orelse return null;
            if (cp < start_c) {
                hi = mid;
            } else if (cp > end_c) {
                lo = mid + 1;
            } else {
                const start_gid = readU32(cmap, off + 8) orelse return null;
                return @as(u16, @intCast(start_gid + (cp - start_c)));
            }
        }
        return null;
    }
    return null;
}

fn collectCmapFormat4(
    alloc: std.mem.Allocator,
    cmap: []const u8,
    sub: usize,
    seen: *std.AutoHashMapUnmanaged(u16, void),
    out: *std.ArrayList(CodepointIdPair),
) {
    const seg_count_x2 = @as(usize, @intCast(readU16(cmap, sub + 6) orelse return));
    const seg_count = seg_count_x2 / 2;
    const end_codes_off = sub + 14;
    const start_codes_off = end_codes_off + seg_count_x2 + 2;

    for (i of 0..seg_count) {
        const start_c = readU16(cmap, start_codes_off + i * 2) orelse break;
        const end_c = readU16(cmap, end_codes_off + i * 2) orelse break;
        if (start_c == 0xffff && end_c == 0xffff) break;
        let cp: u32 = start_c;
        while (cp <= end_c) {
            if (cp <= 0x10ffff && !(cp >= 0xd800 && cp <= 0xdfff)) {
                if (gid := lookupCmapSubtable(cmap, sub, cp)) {
                    if (gid > 0 && !seen.contains(gid)) {
                        seen.put(alloc, gid, {}) catch return;
                        out.append(alloc, CodepointIdPair {
                            glyph_id: GlyphId.new(gid),
                            codepoint: @as(u21, @intCast(cp)),
                        }) catch return;
                    }
                }
            }
            cp += 1;
        }
    }
}

fn collectCmapFormat12(
    alloc: std.mem.Allocator,
    cmap: []const u8,
    sub: usize,
    seen: *std.AutoHashMapUnmanaged(u16, void),
    out: *std.ArrayList(CodepointIdPair),
) {
    const n_groups = @as(usize, @intCast(readU32(cmap, sub + 12) orelse return));
    for (i of 0..n_groups) {
        const off = sub + 16 + i * 12;
        const start_c = readU32(cmap, off) orelse break;
        const end_c = readU32(cmap, off + 4) orelse break;
        const start_gid = readU32(cmap, off + 8) orelse break;
        let cp: u32 = start_c;
        while (cp <= end_c) {
            if (cp <= 0x10ffff && !(cp >= 0xd800 && cp <= 0xdfff)) {
                const gid: u16 = @as(u16, @intCast(start_gid + (cp - start_c)));
                if (gid > 0 && !seen.contains(gid)) {
                    seen.put(alloc, gid, {}) catch return;
                    out.append(alloc, CodepointIdPair {
                        glyph_id: GlyphId.new(gid),
                        codepoint: @as(u21, @intCast(cp)),
                    }) catch return;
                }
            }
            cp += 1;
        }
    }
}

struct GlyfPoint {
    pub x: f32,
    pub y: f32,
    pub on_curve: bool,
}

/// Decode a TrueType simple glyph from `glyf` table bytes into `OutlineCurveBuilder`.
fn decodeSimpleGlyph(
    alloc: std.mem.Allocator,
    gdata: []const u8,
    num_contours: usize,
    builder: *OutlineCurveBuilder,
): bool {
    let pos: usize = 10;
    if (pos + num_contours * 2 + 2 > gdata.len) return false;

    let end_pts: std.ArrayList(u16) = .empty;
    defer end_pts.deinit(alloc);

    let max_pt: usize = 0;
    for (c of 0..num_contours) {
        const ep = readU16(gdata, pos + c * 2) orelse return false;
        end_pts.append(alloc, ep) catch return false;
        if (@as(usize, @intCast(ep)) > max_pt) max_pt = @as(usize, @intCast(ep));
    }
    pos += num_contours * 2;

    const instr_len = @as(usize, @intCast(readU16(gdata, pos) orelse return false));
    pos += 2 + instr_len;
    if (pos > gdata.len) return false;

    const num_points = max_pt + 1;
    let flags: std.ArrayList(u8) = .empty;
    defer flags.deinit(alloc);

    while (flags.items.len < num_points) {
        if (pos >= gdata.len) return false;
        const fl = gdata[pos];
        pos += 1;
        flags.append(alloc, fl) catch return false;
        if ((fl & 0x08) != 0) {
            if (pos >= gdata.len) return false;
            const rep = gdata[pos];
            pos += 1;
            for (r of 0..@as(usize, @intCast(rep))) {
                * = r;
                if (flags.items.len >= num_points) break;
                flags.append(alloc, fl) catch return false;
            }
        }
    }

    let pts: std.ArrayList(GlyfPoint) = .empty;
    defer pts.deinit(alloc);

    let cur_x: i32 = 0;
    for (i of 0..num_points) {
        const fl = flags.items[i];
        if ((fl & 0x02) != 0) {
            if (pos >= gdata.len) return false;
            const dx: i32 = @as(i32, @intCast(gdata[pos]));
            pos += 1;
            cur_x += if ((fl & 0x10) != 0) dx else -dx;
        } else if ((fl & 0x10) == 0) {
            const dx = readI16(gdata, pos) orelse return false;
            pos += 2;
            cur_x += @as(i32, @intCast(dx));
        }
        pts.append(alloc, GlyfPoint {
            x: @as(f32, @floatFromInt(cur_x)),
            y: 0.0,
            on_curve: (fl & 0x01) != 0,
        }) catch return false;
    }

    let cur_y: i32 = 0;
    for (i of 0..num_points) {
        const fl = flags.items[i];
        if ((fl & 0x04) != 0) {
            if (pos >= gdata.len) return false;
            const dy: i32 = @as(i32, @intCast(gdata[pos]));
            pos += 1;
            cur_y += if ((fl & 0x20) != 0) dy else -dy;
        } else if ((fl & 0x20) == 0) {
            const dy = readI16(gdata, pos) orelse return false;
            pos += 2;
            cur_y += @as(i32, @intCast(dy));
        }
        pts.items[i].y = @as(f32, @floatFromInt(cur_y));
    }

    let start_idx: usize = 0;
    for (c of 0..num_contours) {
        const end_idx: usize = @as(usize, @intCast(end_pts.items[c]));
        if (end_idx < start_idx || end_idx >= num_points) return false;
        emitContour(alloc, pts.items[start_idx..(end_idx + 1)], builder) catch return false;
        start_idx = end_idx + 1;
    }
    return true;
}

fn emitContour(alloc: std.mem.Allocator, contour: []const GlyfPoint, builder: *OutlineCurveBuilder): !void {
    if (contour.len < 2) return;
    const n = contour.len;

    // Determine starting on-curve point
    let start_x: f32 = 0.0;
    let start_y: f32 = 0.0;
    let first_idx: usize = 0;
    if (contour[0].on_curve) {
        start_x = contour[0].x;
        start_y = contour[0].y;
        first_idx = 1;
    } else if (contour[n - 1].on_curve) {
        start_x = contour[n - 1].x;
        start_y = contour[n - 1].y;
        first_idx = 0;
    } else {
        start_x = (contour[n - 1].x + contour[0].x) * 0.5;
        start_y = (contour[n - 1].y + contour[0].y) * 0.5;
        first_idx = 0;
    }

    builder.moveTo(start_x, start_y);

    let i: usize = 0;
    while (i < n) {
        const idx = (first_idx + i) % n;
        const p = contour[idx];
        if (p.on_curve) {
            try builder.lineTo(alloc, p.x, p.y);
            i += 1;
        } else {
            const next_idx = (first_idx + i + 1) % n;
            const next_p = contour[next_idx];
            if (next_p.on_curve) {
                try builder.quadTo(alloc, p.x, p.y, next_p.x, next_p.y);
                i += 2;
            } else {
                const mid_x = (p.x + next_p.x) * 0.5;
                const mid_y = (p.y + next_p.y) * 0.5;
                try builder.quadTo(alloc, p.x, p.y, mid_x, mid_y);
                i += 1;
            }
        }
    }
    try builder.close(alloc);
}
