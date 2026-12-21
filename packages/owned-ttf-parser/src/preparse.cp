// Pre-parsed cmap & kern subtable cache mirroring `owned_ttf_parser::preparse`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Tag, GlyphId } from "font-types";
import { Face, getU16, getI16, getU32 } from "./convert.cp";
import { OwnedFace } from "./owned.cp";

pub enum GlyphVariationKind { Found, UseDefault }
pub struct GlyphVariationResult { pub kind: GlyphVariationKind, pub glyph: GlyphId }

pub struct CmapSubtable {
    pub platform_id: u16,
    pub encoding_id: u16,
    pub format: u16,
    pub data: []const u8,

    pub fn isUnicode(): bool {
        if (_.platform_id == 0) return true;
        return _.platform_id == 3 and (_.encoding_id == 0 or _.encoding_id == 1 or _.encoding_id == 10);
    }

    pub fn glyphIndex(cp: u32): GlyphId? {
        if (_.format == 4) {
            if (cp > 0xFFFF) return null;
            const seg_x2 = getU16(_.data, 6) orelse return null;
            const seg_count = @as(usize, seg_x2) / 2;
            const end_off: usize = 14;
            const start_off = end_off + seg_x2 + 2;
            const delta_off = start_off + seg_x2;
            const range_off = delta_off + seg_x2;
            let i: usize = 0;
            while (i < seg_count) {
                const end_c = getU16(_.data, end_off + i * 2) orelse return null;
                if (cp <= @as(u32, end_c)) {
                    const start_c = getU16(_.data, start_off + i * 2) orelse return null;
                    if (cp < @as(u32, start_c)) return null;
                    const delta = getI16(_.data, delta_off + i * 2) orelse return null;
                    const ro = getU16(_.data, range_off + i * 2) orelse return null;
                    if (ro == 0) return GlyphId.new(@as(u32, @intCast(@mod(@as(i32, @intCast(cp)) + @as(i32, delta), 65536))));
                    const raw_gid = getU16(_.data, range_off + i * 2 + @as(usize, ro) + (@as(usize, cp) - @as(usize, start_c)) * 2) orelse return null;
                    if (raw_gid == 0) return null;
                    return GlyphId.new(@as(u32, @intCast(@mod(@as(i32, raw_gid) + @as(i32, delta), 65536))));
                }
                i += 1;
            }
            return null;
        }
        if (_.format == 12) {
            const num_groups = getU32(_.data, 12) orelse return null;
            let lo: u32 = 0;
            let hi: u32 = num_groups;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const off = 16 + @as(usize, mid) * 12;
                const start_c = getU32(_.data, off) orelse return null;
                const end_c = getU32(_.data, off + 4) orelse return null;
                if (cp < start_c) { hi = mid; } else if (cp > end_c) { lo = mid + 1; } else {
                    const start_gid = getU32(_.data, off + 8) orelse return null;
                    return GlyphId.new(start_gid + (cp - start_c));
                }
            }
            return null;
        }
        if (_.format == 0 and cp < 256 and 6 + @as(usize, cp) < _.data.len) return GlyphId.new(@as(u32, _.data[6 + @as(usize, cp)]));
        if (_.format == 6) {
            const fc = getU16(_.data, 6) orelse return null;
            const cnt = getU16(_.data, 8) orelse return null;
            if (cp < @as(u32, fc) or cp >= @as(u32, fc) + @as(u32, cnt)) return null;
            return GlyphId.new(@as(u32, getU16(_.data, 10 + (@as(usize, cp) - @as(usize, fc)) * 2) orelse return null));
        }
        return null;
    }

    pub fn glyphVariationIndex(cp: u32, vs: u32): GlyphVariationResult? { * = cp; * = vs; return null; }
}

pub struct KernSubtable {
    pub horizontal: bool,
    pub variable: bool,
    pub n_pairs: u16,
    pub pairs_data: []const u8,

    pub fn glyphsKerning(first: GlyphId, second: GlyphId): i16? {
        if (!_.horizontal or _.variable) return null;
        const target: u32 = (first.toU32() << 16) | (second.toU32() & 0xFFFF);
        let lo: usize = 0;
        let hi: usize = @as(usize, _.n_pairs);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const off = mid * 6;
            const key = getU32(_.pairs_data, off) orelse return null;
            if (key < target) { lo = mid + 1; } else if (key > target) { hi = mid; } else { return getI16(_.pairs_data, off + 4); }
        }
        return null;
    }
}

pub struct FaceSubtables {
    alloc: std.mem.Allocator,
    cmap: std.ArrayList(CmapSubtable),
    h_kern: std.ArrayList(KernSubtable),

    pub static fn fromFace(alloc: std.mem.Allocator, face: *const Face): FaceSubtables {
        let cmap_list = ManagedVec<CmapSubtable>.init(alloc);
        let kern_list = ManagedVec<KernSubtable>.init(alloc);
        if (cmap_ts := face.cmap) {
            const cbytes = cmap_ts.bytes(face.data);
            const num_tables = getU16(cbytes, 2) orelse 0;
            let i: usize = 0;
            while (i < @as(usize, num_tables)) {
                const rec = 4 + i * 8;
                const pid = getU16(cbytes, rec) orelse break;
                const eid = getU16(cbytes, rec + 2) orelse break;
                const sub_off = @as(usize, getU32(cbytes, rec + 4) orelse break);
                if (sub_off + 2 <= cbytes.len) {
                    const st = CmapSubtable {
                        platform_id: pid, encoding_id: eid,
                        format: getU16(cbytes, sub_off) orelse 0, data: cbytes[sub_off..],
                    };
                    if (st.isUnicode()) cmap_list.push(st) catch {};
                }
                i += 1;
            }
        }
        if (kern_ts := face.kern) {
            const kbytes = kern_ts.bytes(face.data);
            if ((getU16(kbytes, 0) orelse 1) == 0) {
                const n_tables = getU16(kbytes, 2) orelse 0;
                let off: usize = 4;
                let t: usize = 0;
                while (t < @as(usize, n_tables) and off + 6 <= kbytes.len) {
                    const sub_len = getU16(kbytes, off + 2) orelse break;
                    const cov = getU16(kbytes, off + 4) orelse break;
                    if ((cov >> 8) == 0 and (cov & 1) != 0 and off + 14 <= kbytes.len) {
                        const n_pairs = getU16(kbytes, off + 6) orelse 0;
                        const p_start = off + 14;
                        const p_end = @min(kbytes.len, p_start + @as(usize, n_pairs) * 6);
                        kern_list.push(KernSubtable {
                            horizontal: true, variable: false, n_pairs: n_pairs, pairs_data: kbytes[p_start..p_end],
                        }) catch {};
                    }
                    if (sub_len == 0) break;
                    off += @as(usize, sub_len);
                    t += 1;
                }
            }
        }
        return FaceSubtables { alloc: alloc, cmap: cmap_list, h_kern: kern_list };
    }

    pub fn deinit(*_) { _.cmap.deinit(_.alloc); _.h_kern.deinit(_.alloc); }
}

pub struct PreParsedSubtables<F> {
    pub face: F,
    subtables: FaceSubtables,

    pub static fn fromFace(alloc: std.mem.Allocator, face: Face): PreParsedSubtables<Face> {
        return PreParsedSubtables<Face> { face: face, subtables: FaceSubtables.fromFace(alloc, &face) };
    }
    pub static fn fromOwnedFace(alloc: std.mem.Allocator, owned: OwnedFace): PreParsedSubtables<OwnedFace> {
        const st = FaceSubtables.fromFace(alloc, &owned.face);
        return PreParsedSubtables<OwnedFace> { face: owned, subtables: st };
    }
    pub fn glyphIndex(c: u21): GlyphId? {
        for (st of _.subtables.cmap.items) { if (gid := st.glyphIndex(@as(u32, c))) return gid; }
        return null;
    }
    pub fn glyphVariationIndex(c: u21, v: u21): GlyphId? {
        for (st of _.subtables.cmap.items) {
            if (res := st.glyphVariationIndex(@as(u32, c), @as(u32, v))) {
                if (res.kind == GlyphVariationKind.Found) return res.glyph;
                return _.glyphIndex(c);
            }
        }
        return null;
    }
    pub fn glyphsHorKerning(first: GlyphId, second: GlyphId): i16? {
        for (st of _.subtables.h_kern.items) { if (k := st.glyphsKerning(first, second)) return k; }
        return null;
    }
    pub fn asFaceRef(*_): *const Face { return _.face.asFaceRef(); }
    pub fn setVariation(*_, axis: Tag, value: f32): bool { return _.face.setVariation(axis, value); }
    pub fn deinitSubtables(*_) { _.subtables.deinit(); }
}
