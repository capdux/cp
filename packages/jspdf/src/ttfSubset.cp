// Pure CP port of jsPDF 4.2.1 TrueType / OpenType (SFNT) binary reader, Cmap4/12, Hmtx, Loca, Glyf, Name, and Subset builder.
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";
import { JsPdfError } from "./types.cp";
import { findSfntTable, parseTtfInfo, TtfFontInfo, buildToUnicodeCMap } from "./font.cp";

/// Big-endian binary cursor matching jsPDF `Data` class in ttfsupport.
pub struct TtfDataReader {
    data: []const u8,
    pos: usize = 0,

    pub static fn init(data: []const u8): TtfDataReader {
        return .{ .data = data, .pos = 0 };
    }

    pub fn seek(*_, offset: usize): !void {
        if (offset > _.data.len) return JsPdfError.InvalidFont;
        _.pos = offset;
    }

    pub fn skip(*_, delta: usize): !void {
        if (_.pos + delta > _.data.len) return JsPdfError.InvalidFont;
        _.pos += delta;
    }

    pub fn remaining(): usize {
        return if (_.pos <= _.data.len) _.data.len - _.pos else 0;
    }

    pub fn readByte(*_): !u8 {
        if (_.pos >= _.data.len) return JsPdfError.InvalidFont;
        const b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    pub fn readU16(*_): !u16 {
        if (_.pos + 2 > _.data.len) return JsPdfError.InvalidFont;
        const v = (@as(u16, _.data[_.pos]) << 8) | @as(u16, _.data[_.pos + 1]);
        _.pos += 2;
        return v;
    }

    pub fn readI16(*_): !i16 {
        const u = try _.readU16();
        return @bitCast(u);
    }

    pub fn readU32(*_): !u32 {
        if (_.pos + 4 > _.data.len) return JsPdfError.InvalidFont;
        const v = (@as(u32, _.data[_.pos]) << 24) |
            (@as(u32, _.data[_.pos + 1]) << 16) |
            (@as(u32, _.data[_.pos + 2]) << 8) |
            @as(u32, _.data[_.pos + 3]);
        _.pos += 4;
        return v;
    }

    pub fn readI32(*_): !i32 {
        const u = try _.readU32();
        return @bitCast(u);
    }

    pub fn readSlice(*_, length: usize): ![]const u8 {
        if (_.pos + length > _.data.len) return JsPdfError.InvalidFont;
        const s = _.data[_.pos .. _.pos + length];
        _.pos += length;
        return s;
    }
}

/// Big-endian binary writer for rebuilding subsetted TrueType tables.
pub struct TtfDataWriter {
    buf: OwnedBytes? = null,

    pub static fn init(): TtfDataWriter {
        return .{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.buf != null) {
            _.buf.?.deinit();
            _.buf = null;
        }
    }

    pub fn writeByte(*_, alloc: std.mem.Allocator, v: u8): !void {
        if (_.buf == null) {
            _.buf = OwnedBytes.init(alloc);
        }
        try _.buf.?.appendByte(v);
    }

    pub fn writeU16(*_, alloc: std.mem.Allocator, v: u16): !void {
        if (_.buf == null) {
            _.buf = OwnedBytes.init(alloc);
        }
        try _.buf.?.appendByte(@truncate((v >> 8) & 0xFF));
        try _.buf.?.appendByte(@truncate(v & 0xFF));
    }

    pub fn writeI16(*_, alloc: std.mem.Allocator, v: i16): !void {
        const u: u16 = @bitCast(v);
        try _.writeU16(alloc, u);
    }

    pub fn writeU32(*_, alloc: std.mem.Allocator, v: u32): !void {
        if (_.buf == null) {
            _.buf = OwnedBytes.init(alloc);
        }
        try _.buf.?.appendByte(@truncate((v >> 24) & 0xFF));
        try _.buf.?.appendByte(@truncate((v >> 16) & 0xFF));
        try _.buf.?.appendByte(@truncate((v >> 8) & 0xFF));
        try _.buf.?.appendByte(@truncate(v & 0xFF));
    }

    pub fn writeSlice(*_, alloc: std.mem.Allocator, bytes: []const u8): !void {
        if (_.buf == null) {
            _.buf = OwnedBytes.init(alloc);
        }
        try _.buf.?.appendSlice(bytes);
    }

    /// Pad to 4-byte boundary as required by SFNT table directory specification.
    pub fn padTo4(*_, alloc: std.mem.Allocator): !void {
        if (_.buf == null) return;
        while ((_.buf.?.items.len % 4) != 0) {
            try _.buf.?.appendByte(0);
        }
    }

    pub fn toOwnedSlice(*_, alloc: std.mem.Allocator): ![]u8 {
        if (_.buf == null) {
            let empty_buf = OwnedBytes.init(alloc);
            return empty_buf.toOwnedSlice();
        }
        return _.buf.?.toOwnedSlice();
    }
}

/// Compute SFNT table checksum (sum of big-endian u32 words, zero-padded).
pub fn computeSfntChecksum(table_bytes: []const u8): u32 {
    let sum: u32 = 0;
    let i: usize = 0;
    while (i < table_bytes.len) {
        const b0: u32 = table_bytes[i];
        const b1: u32 = if (i + 1 < table_bytes.len) table_bytes[i + 1] else 0;
        const b2: u32 = if (i + 2 < table_bytes.len) table_bytes[i + 2] else 0;
        const b3: u32 = if (i + 3 < table_bytes.len) table_bytes[i + 3] else 0;
        const word = (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
        sum = sum +% word;
        i += 4;
    }
    return sum;
}

/// Single Unicode -> GlyphID range entry parsed from `cmap` Format 4 or Format 12.
pub struct CmapFormat4Segment {
    start_code: u16,
    end_code: u16,
    id_delta: i16,
    id_range_offset: u16,
    range_offset_pos: usize,
}

/// Parsed TrueType `cmap` table supporting Format 4 (BMP) and Format 12 (Full Unicode).
pub struct TtfCmapTable {
    font_data: []const u8,
    subtable_offset: usize,
    format: u16,
    segments: ManagedVec<CmapFormat4Segment>,

    pub static fn parse(alloc: std.mem.Allocator, font_data: []const u8): !TtfCmapTable {
        const rec = (try findSfntTable(font_data, "cmap")) orelse return JsPdfError.InvalidFont;
        let r = TtfDataReader.init(font_data);
        try r.seek(rec.offset);
        * = try r.readU16(); // version
        const num_subtables = try r.readU16();

        let best_offset: usize? = null;
        let best_priority: u8 = 0;
        let i: usize = 0;
        while (i < num_subtables) {
            const platform_id = try r.readU16();
            const encoding_id = try r.readU16();
            const rel_off = try r.readU32();
            const abs_off: usize = rec.offset + rel_off;
            let prio: u8 = 0;
            if (platform_id == 3 and encoding_id == 10) {
                prio = 4; // Windows UCS-4 (Format 12)
            } else if (platform_id == 3 and encoding_id == 1) {
                prio = 3; // Windows BMP (Format 4)
            } else if (platform_id == 0) {
                prio = 2; // Unicode
            }
            if (prio > best_priority and abs_off + 2 <= font_data.len) {
                best_priority = prio;
                best_offset = abs_off;
            }
            i += 1;
        }

        const sub_off = best_offset orelse return JsPdfError.InvalidFont;
        try r.seek(sub_off);
        const fmt = try r.readU16();

        let cmap = TtfCmapTable{
            .font_data = font_data,
            .subtable_offset = sub_off,
            .format = fmt,
            .segments = ManagedVec<CmapFormat4Segment>.init(alloc),
        };
        errdefer cmap.deinit(alloc);

        if (fmt == 4) {
            * = try r.readU16(); // length
            * = try r.readU16(); // language
            const seg_count_x2 = try r.readU16();
            const seg_count: usize = seg_count_x2 / 2;
            try r.skip(6); // searchRange, entrySelector, rangeShift

            const end_codes_pos = r.pos;
            const start_codes_pos = end_codes_pos + seg_count_x2 + 2;
            const id_delta_pos = start_codes_pos + seg_count_x2;
            const id_range_pos = id_delta_pos + seg_count_x2;

            let s: usize = 0;
            while (s < seg_count) {
                try r.seek(end_codes_pos + s * 2);
                const end_c = try r.readU16();
                try r.seek(start_codes_pos + s * 2);
                const start_c = try r.readU16();
                try r.seek(id_delta_pos + s * 2);
                const delta = try r.readI16();
                const ro_pos = id_range_pos + s * 2;
                try r.seek(ro_pos);
                const ro = try r.readU16();
                try cmap.segments.push(.{
                    .start_code = start_c,
                    .end_code = end_c,
                    .id_delta = delta,
                    .id_range_offset = ro,
                    .range_offset_pos = ro_pos,
                });
                s += 1;
            }
        }
        return cmap;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.segments.deinit();
    }

    /// Map a Unicode code point to its TrueType Glyph ID (0 = .notdef).
    pub fn lookupGlyphId(codepoint: u21): u16 {
        if (_.format == 4) {
            if (codepoint > 0xFFFF) return 0;
            const cp16: u16 = @intCast(codepoint);
            for (seg of _.segments.items) {
                if (cp16 >= seg.start_code and cp16 <= seg.end_code) {
                    if (seg.id_range_offset == 0) {
                        const signed_sum: i32 = @as(i32, cp16) + @as(i32, seg.id_delta);
                        return @truncate(@as(u32, @bitCast(signed_sum)));
                    } else {
                        const glyph_idx_addr = seg.range_offset_pos + seg.id_range_offset + (@as(usize, cp16 - seg.start_code) * 2);
                        if (glyph_idx_addr + 2 <= _.font_data.len) {
                            const raw_gid = (@as(u16, _.font_data[glyph_idx_addr]) << 8) | @as(u16, _.font_data[glyph_idx_addr + 1]);
                            if (raw_gid == 0) return 0;
                            const signed_sum: i32 = @as(i32, raw_gid) + @as(i32, seg.id_delta);
                            return @truncate(@as(u32, @bitCast(signed_sum)));
                        }
                    }
                }
            }
            return 0;
        } else if (_.format == 12) {
            let r = TtfDataReader.init(_.font_data);
            r.seek(_.subtable_offset + 12) catch return 0;
            const num_groups = r.readU32() catch return 0;
            let g: u32 = 0;
            while (g < num_groups) {
                const start_char = r.readU32() catch return 0;
                const end_char = r.readU32() catch return 0;
                const start_gid = r.readU32() catch return 0;
                if (codepoint >= start_char and codepoint <= end_char) {
                    return @intCast(start_gid + (@as(u32, codepoint) - start_char));
                }
                g += 1;
            }
            return 0;
        }
        return 0;
    }
}

/// Horizontal metric entry from TrueType `hmtx` table.
pub struct HMetric {
    advance_width: u16,
    left_side_bearing: i16,
}

/// Parse TrueType `hmtx` horizontal metrics table.
pub fn parseHmtxTable(
    alloc: std.mem.Allocator,
    font_data: []const u8,
    num_hmetrics: u16,
    num_glyphs: u16,
): ![]HMetric {
    const rec = (try findSfntTable(font_data, "hmtx")) orelse return JsPdfError.InvalidFont;
    let r = TtfDataReader.init(font_data);
    try r.seek(rec.offset);

    let metrics = try unsafe { alloc.alloc(HMetric, num_glyphs) };
    errdefer { unsafe { alloc.free(metrics); } }

    let last_advance: u16 = 0;
    let i: usize = 0;
    while (i < num_glyphs) {
        if (i < num_hmetrics) {
            const adv = try r.readU16();
            const lsb = try r.readI16();
            last_advance = adv;
            metrics[i] = .{ .advance_width = adv, .left_side_bearing = lsb };
        } else {
            const lsb = if (r.remaining() >= 2) try r.readI16() else 0;
            metrics[i] = .{ .advance_width = last_advance, .left_side_bearing = lsb };
        }
        i += 1;
    }
    return metrics;
}

/// Parse TrueType `loca` table (glyph byte offsets into `glyf` table).
pub fn parseLocaTable(
    alloc: std.mem.Allocator,
    font_data: []const u8,
    num_glyphs: u16,
    index_to_loc_format: i16,
): ![]u32 {
    const rec = (try findSfntTable(font_data, "loca")) orelse return JsPdfError.InvalidFont;
    let r = TtfDataReader.init(font_data);
    try r.seek(rec.offset);

    const count: usize = @as(usize, num_glyphs) + 1;
    let offsets = try unsafe { alloc.alloc(u32, count) };
    errdefer { unsafe { alloc.free(offsets); } }

    let i: usize = 0;
    while (i < count) {
        if (index_to_loc_format == 0) {
            offsets[i] = @as(u32, try r.readU16()) * 2;
        } else {
            offsets[i] = try r.readU32();
        }
        i += 1;
    }
    return offsets;
}

/// Compound glyph component reference inside a TrueType `glyf` record.
pub struct CompoundGlyphComponent {
    flags: u16,
    glyph_index: u16,
}

/// Extract component glyph indices from a compound glyph (numberOfContours < 0) in `glyf`.
pub fn parseCompoundGlyphComponents(
    alloc: std.mem.Allocator,
    glyf_bytes: []const u8,
): ![]CompoundGlyphComponent {
    let out = ManagedVec<CompoundGlyphComponent>.init(alloc);
    if (glyf_bytes.len < 10) return out.toOwnedSlice();

    let r = TtfDataReader.init(glyf_bytes);
    const num_contours = try r.readI16();
    if (num_contours >= 0) return out.toOwnedSlice();
    try r.skip(8); // xMin, yMin, xMax, yMax

    const ARG_1_AND_2_ARE_WORDS: u16 = 0x0001;
    const WE_HAVE_A_SCALE: u16 = 0x0008;
    const MORE_COMPONENTS: u16 = 0x0020;
    const WE_HAVE_AN_X_AND_Y_SCALE: u16 = 0x0040;
    const WE_HAVE_A_TWO_BY_TWO: u16 = 0x0080;

    while (r.remaining() >= 4) {
        const flags = try r.readU16();
        const gid = try r.readU16();
        try out.push(.{ .flags = flags, .glyph_index = gid });

        if ((flags & ARG_1_AND_2_ARE_WORDS) != 0) {
            try r.skip(4);
        } else {
            try r.skip(2);
        }
        if ((flags & WE_HAVE_A_SCALE) != 0) {
            try r.skip(2);
        } else if ((flags & WE_HAVE_AN_X_AND_Y_SCALE) != 0) {
            try r.skip(4);
        } else if ((flags & WE_HAVE_A_TWO_BY_TWO) != 0) {
            try r.skip(8);
        }
        if ((flags & MORE_COMPONENTS) == 0) break;
    }
    return out.toOwnedSlice();
}

/// TrueType font subsetter matching jsPDF `Subset` class.
pub struct TtfSubset {
    used_codepoints: ManagedVec<u16>,
    used_glyph_ids: ManagedVec<u16>,

    pub static fn init(alloc: std.mem.Allocator): !TtfSubset {
        let sub = TtfSubset{
            .used_codepoints = ManagedVec<u16>.init(alloc),
            .used_glyph_ids = ManagedVec<u16>.init(alloc),
        };
        try sub.used_glyph_ids.push(0); // Always retain .notdef glyph 0
        return sub;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.used_codepoints.deinit();
        _.used_glyph_ids.deinit();
    }

    /// Record all Unicode characters in `utf8_text` and their corresponding glyph IDs.
    pub fn useText(*_, alloc: std.mem.Allocator, cmap: *const TtfCmapTable, utf8_text: []const u8): !void {
        * = alloc;
        let i: usize = 0;
        while (i < utf8_text.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(utf8_text[i]) catch 1;
            const end = @min(i + seq_len, utf8_text.len);
            const cp: u21 = std.unicode.utf8Decode(utf8_text[i..end]) catch utf8_text[i];
            if (cp <= 0xFFFF) {
                const cp16: u16 = @intCast(cp);
                if (!_.containsCodepoint(cp16)) {
                    try _.used_codepoints.push(cp16);
                }
                const gid = cmap.lookupGlyphId(cp);
                if (!_.containsGlyphId(gid)) {
                    try _.used_glyph_ids.push(gid);
                }
            }
            i = end;
        }
    }

    fn containsCodepoint(cp: u16): bool {
        for (c of _.used_codepoints.items) {
            if (c == cp) return true;
        }
        return false;
    }

    fn containsGlyphId(gid: u16): bool {
        for (g of _.used_glyph_ids.items) {
            if (g == gid) return true;
        }
        return false;
    }

    pub fn glyphCount(): usize {
        return _.used_glyph_ids.items.len;
    }

    /// Generate PDF `/ToUnicode` CMap stream for all used code points in this subset.
    pub fn buildCMap(alloc: std.mem.Allocator): ![]u8 {
        return buildToUnicodeCMap(alloc, _.used_codepoints.items);
    }

    /// Generate PDF `/FontDescriptor` dictionary for an embedded TrueType font.
    pub fn buildFontDescriptorDict(
        alloc: std.mem.Allocator,
        postscript_name: []const u8,
        info: TtfFontInfo,
        font_file2_obj_num: u32,
    ): ![]u8 {
        const scale = 1000.0 / @as(f64, @floatFromInt(@max(info.head.units_per_em, 1)));
        const ascent: i32 = @intFromFloat(@as(f64, @floatFromInt(info.hhea.ascender)) * scale);
        const descent: i32 = @intFromFloat(@as(f64, @floatFromInt(info.hhea.descender)) * scale);
        const cap_h: i32 = if (os2 := info.os2) @intFromFloat(@as(f64, @floatFromInt(os2.cap_height)) * scale) else ascent;
        const italic_ang: f64 = if (post := info.post) post.italic_angle else 0.0;
        const x1: i32 = @intFromFloat(@as(f64, @floatFromInt(info.head.x_min)) * scale);
        const y1: i32 = @intFromFloat(@as(f64, @floatFromInt(info.head.y_min)) * scale);
        const x2: i32 = @intFromFloat(@as(f64, @floatFromInt(info.head.x_max)) * scale);
        const y2: i32 = @intFromFloat(@as(f64, @floatFromInt(info.head.y_max)) * scale);

        return std.fmt.allocPrint(
            alloc,
            "<< /Type /FontDescriptor /FontName /{s} /Flags 32 /FontBBox [{d} {d} {d} {d}] /ItalicAngle {d:.1} /Ascent {d} /Descent {d} /CapHeight {d} /StemV 80 /FontFile2 {d} 0 R >>",
            .{ postscript_name, x1, y1, x2, y2, italic_ang, ascent, descent, cap_h, font_file2_obj_num },
        );
    }
}
