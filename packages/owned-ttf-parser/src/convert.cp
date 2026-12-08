// Trait conversions and lightweight OpenType/TrueType `Face` mirroring `owned_ttf_parser::convert`.
// Reuses `font-types` (`Tag`, `GlyphId`, big-endian readers).

const std = @import("std");
import { Tag, GlyphId, readBeU16, readBeI16, readBeU32 } from "font-types";

pub fn getU16(data: []const u8, off: usize): u16? {
    if (off + 2 > data.len) return null;
    return readBeU16(data[off..(off + 2)][0..2].*);
}
pub fn getI16(data: []const u8, off: usize): i16? {
    if (off + 2 > data.len) return null;
    return readBeI16(data[off..(off + 2)][0..2].*);
}
pub fn getU32(data: []const u8, off: usize): u32? {
    if (off + 4 > data.len) return null;
    return readBeU32(data[off..(off + 4)][0..4].*);
}

pub enum FaceParsingError { MalformedFont, UnknownMagic, FaceIndexOutOfBounds, NoHeadTable, NoHheaTable, NoMaxpTable }

pub struct TableSlice {
    pub offset: usize,
    pub length: usize,
    pub fn bytes(data: []const u8): []const u8 { return data[_.offset..(_.offset + _.length)]; }
}

pub struct VariationCoord { pub tag: [4]u8, pub value: f32 }
pub struct FaceResult { pub ok: bool, pub value: Face, pub err: FaceParsingError }

/// Borrowed OpenType/TrueType font face.
pub struct Face {
    pub data: []const u8,
    pub units_per_em: u16,
    pub ascender_val: i16,
    pub descender_val: i16,
    pub line_gap_val: i16,
    pub num_glyphs: u16,
    pub cmap: TableSlice?,
    pub kern: TableSlice?,
    pub fvar: TableSlice?,
    pub variations: [8]VariationCoord,
    pub variation_count: usize,

    pub static fn empty(): Face {
        return Face {
            data: "", units_per_em: 0, ascender_val: 0, descender_val: 0, line_gap_val: 0,
            num_glyphs: 0, cmap: null, kern: null, fvar: null,
            variations: std.mem.zeroes([8]VariationCoord), variation_count: 0,
        };
    }

    pub static fn parse(data: []const u8, index: u32): FaceResult {
        const fail = Face.empty();
        if (data.len < 12) return FaceResult { ok: false, value: fail, err: FaceParsingError.MalformedFont };
        let sfnt_off: usize = 0;
        const magic = getU32(data, 0) orelse return FaceResult { ok: false, value: fail, err: FaceParsingError.MalformedFont };
        if (magic == 0x74746366) {
            const count = getU32(data, 8) orelse return FaceResult { ok: false, value: fail, err: FaceParsingError.MalformedFont };
            if (index >= count) return FaceResult { ok: false, value: fail, err: FaceParsingError.FaceIndexOutOfBounds };
            sfnt_off = @as(usize, getU32(data, 12 + @as(usize, index) * 4) orelse return FaceResult { ok: false, value: fail, err: FaceParsingError.MalformedFont });
        } else if (magic != 0x00010000 and magic != 0x4F54544F and magic != 0x74727565) {
            return FaceResult { ok: false, value: fail, err: FaceParsingError.UnknownMagic };
        } else if (index != 0) {
            return FaceResult { ok: false, value: fail, err: FaceParsingError.FaceIndexOutOfBounds };
        }
        const num_tables = getU16(data, sfnt_off + 4) orelse return FaceResult { ok: false, value: fail, err: FaceParsingError.MalformedFont };
        let head_ts: TableSlice? = null;
        let hhea_ts: TableSlice? = null;
        let maxp_ts: TableSlice? = null;
        let face = Face.empty();
        face.data = data;

        let i: usize = 0;
        while (i < @as(usize, num_tables)) {
            const rec = sfnt_off + 12 + i * 16;
            if (rec + 16 > data.len) break;
            const tag = getU32(data, rec) orelse break;
            const off = @as(usize, getU32(data, rec + 8) orelse break);
            const len = @as(usize, getU32(data, rec + 12) orelse break);
            if (off + len <= data.len) {
                const ts = TableSlice { offset: off, length: len };
                if (tag == 0x68656164) head_ts = ts;
                if (tag == 0x68686561) hhea_ts = ts;
                if (tag == 0x6D617870) maxp_ts = ts;
                if (tag == 0x636D6170) face.cmap = ts;
                if (tag == 0x6B65726E) face.kern = ts;
                if (tag == 0x66766172) face.fvar = ts;
            }
            i += 1;
        }
        const h = head_ts orelse return FaceResult { ok: false, value: fail, err: FaceParsingError.NoHeadTable };
        const hh = hhea_ts orelse return FaceResult { ok: false, value: fail, err: FaceParsingError.NoHheaTable };
        const mp = maxp_ts orelse return FaceResult { ok: false, value: fail, err: FaceParsingError.NoMaxpTable };
        face.units_per_em = getU16(h.bytes(data), 18) orelse return FaceResult { ok: false, value: fail, err: FaceParsingError.NoHeadTable };
        face.ascender_val = getI16(hh.bytes(data), 4) orelse return FaceResult { ok: false, value: fail, err: FaceParsingError.NoHheaTable };
        face.descender_val = getI16(hh.bytes(data), 6) orelse return FaceResult { ok: false, value: fail, err: FaceParsingError.NoHheaTable };
        face.line_gap_val = getI16(hh.bytes(data), 8) orelse return FaceResult { ok: false, value: fail, err: FaceParsingError.NoHheaTable };
        face.num_glyphs = getU16(mp.bytes(data), 4) orelse return FaceResult { ok: false, value: fail, err: FaceParsingError.NoMaxpTable };
        return FaceResult { ok: true, value: face, err: FaceParsingError.MalformedFont };
    }

    pub fn asFaceRef(*_): *const Face { return _; }
    pub fn unitsPerEm(): u16 { return _.units_per_em; }
    pub fn ascender(): i16 { return _.ascender_val; }
    pub fn descender(): i16 { return _.descender_val; }
    pub fn lineGap(): i16 { return _.line_gap_val; }
    pub fn numberOfGlyphs(): u16 { return _.num_glyphs; }
    pub fn rawData(): []const u8 { return _.data; }

    pub fn setVariation(*_, axis: Tag, value: f32): bool {
        if (_.fvar == null) return false;
        const tb = axis.toBeBytes();
        let i: usize = 0;
        while (i < _.variation_count) {
            if (std.mem.eql(u8, &_.variations[i].tag, &tb)) { _.variations[i].value = value; return true; }
            i += 1;
        }
        if (_.variation_count < 8) {
            _.variations[_.variation_count] = VariationCoord { tag: tb, value: value };
            _.variation_count += 1;
            return true;
        }
        return false;
    }
}

pub trait AsFaceRef { fn asFaceRef(*_): *const Face; }
pub trait FaceMut { fn setVariation(*_, axis: Tag, value: f32): bool; }
pub fn tagFromBytes(bytes: [4]u8): Tag { return Tag.new(bytes); }
