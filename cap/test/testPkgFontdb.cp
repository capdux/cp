// Tests for fontdb (crates.io/fontdb@0.24.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Database,
    FaceInfo,
    Family,
    ID,
    Language,
    Query,
    Stretch,
    Style,
    Weight,
    isFontFileName,
} from "fontdb";

/// Build a valid minimal TrueType SFNT binary in memory with `name`, `OS/2`, and `post` tables!
fn buildSyntheticTtf(
    alloc: std.mem.Allocator,
    family_name: []const u8,
    ps_name: []const u8,
    weight_class: u16,
    width_class: u16,
    fs_selection: u16,
    is_fixed_pitch: bool,
): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    // Build `name` table (format 0, 2 records: Family=1, PostScript=6, Windows UTF-16BE US English)
    let name_tbl: std.ArrayList(u8) = .empty;
    defer name_tbl.deinit(alloc);
    const storage_off: u16 = 6 + 2 * 12;
    const fam_utf16_len: u16 = @intCast(family_name.len * 2);
    const ps_utf16_len: u16 = @intCast(ps_name.len * 2);

    try appendU16Be(alloc, &name_tbl, 0); // format
    try appendU16Be(alloc, &name_tbl, 2); // count
    try appendU16Be(alloc, &name_tbl, storage_off);

    // Record 0: Family (nameID = 1)
    try appendU16Be(alloc, &name_tbl, 3); // Windows
    try appendU16Be(alloc, &name_tbl, 1); // Unicode BMP
    try appendU16Be(alloc, &name_tbl, 0x0409); // en-US
    try appendU16Be(alloc, &name_tbl, 1); // Family
    try appendU16Be(alloc, &name_tbl, fam_utf16_len);
    try appendU16Be(alloc, &name_tbl, 0);

    // Record 1: PostScript name (nameID = 6)
    try appendU16Be(alloc, &name_tbl, 3);
    try appendU16Be(alloc, &name_tbl, 1);
    try appendU16Be(alloc, &name_tbl, 0x0409);
    try appendU16Be(alloc, &name_tbl, 6);
    try appendU16Be(alloc, &name_tbl, ps_utf16_len);
    try appendU16Be(alloc, &name_tbl, fam_utf16_len);

    // UTF-16BE string storage
    for (i of 0..family_name.len) {
        try name_tbl.append(alloc, 0);
        try name_tbl.append(alloc, family_name[i]);
    }
    for (i of 0..ps_name.len) {
        try name_tbl.append(alloc, 0);
        try name_tbl.append(alloc, ps_name[i]);
    }

    // Build `OS/2` table (version 4, 78 bytes)
    let os2_tbl: [78]u8 = undefined;
    for (i of 0..78) { os2_tbl[i] = 0; }
    writeU16Be(&os2_tbl, 0, 4); // version
    writeU16Be(&os2_tbl, 4, weight_class);
    writeU16Be(&os2_tbl, 6, width_class);
    writeU16Be(&os2_tbl, 62, fs_selection);

    // Build `post` table (16 bytes)
    let post_tbl: [16]u8 = undefined;
    for (i of 0..16) { post_tbl[i] = 0; }
    writeU32Be(&post_tbl, 0, 0x00030000);
    writeU32Be(&post_tbl, 12, if (is_fixed_pitch) 1 else 0);

    // SFNT header: 12 bytes + 3 * 16 = 60 bytes
    const header_size: u32 = 12 + 3 * 16;
    const os2_off: u32 = header_size;
    const name_off: u32 = os2_off + 78;
    const post_off: u32 = name_off + @as(u32, @intCast(name_tbl.items.len));

    // Offset Table
    try appendU32Be(alloc, &out, 0x00010000); // TrueType magic
    try appendU16Be(alloc, &out, 3); // numTables
    try appendU16Be(alloc, &out, 32); // searchRange
    try appendU16Be(alloc, &out, 1); // entrySelector
    try appendU16Be(alloc, &out, 16); // rangeShift

    // Sorted Table Directory: 'OS/2', 'name', 'post'
    try out.appendSlice(alloc, "OS/2");
    try appendU32Be(alloc, &out, 0);
    try appendU32Be(alloc, &out, os2_off);
    try appendU32Be(alloc, &out, 78);

    try out.appendSlice(alloc, "name");
    try appendU32Be(alloc, &out, 0);
    try appendU32Be(alloc, &out, name_off);
    try appendU32Be(alloc, &out, @intCast(name_tbl.items.len));

    try out.appendSlice(alloc, "post");
    try appendU32Be(alloc, &out, 0);
    try appendU32Be(alloc, &out, post_off);
    try appendU32Be(alloc, &out, 16);

    // Table payloads
    try out.appendSlice(alloc, &os2_tbl);
    try out.appendSlice(alloc, name_tbl.items);
    try out.appendSlice(alloc, &post_tbl);

    return out.toOwnedSlice(alloc);
}

fn appendU16Be(alloc: std.mem.Allocator, list: *std.ArrayList(u8), v: u16): !void {
    try list.*.append(alloc, @intCast((v >> 8) & 0xFF));
    try list.*.append(alloc, @intCast(v & 0xFF));
}

fn appendU32Be(alloc: std.mem.Allocator, list: *std.ArrayList(u8), v: u32): !void {
    try list.*.append(alloc, @intCast((v >> 24) & 0xFF));
    try list.*.append(alloc, @intCast((v >> 16) & 0xFF));
    try list.*.append(alloc, @intCast((v >> 8) & 0xFF));
    try list.*.append(alloc, @intCast(v & 0xFF));
}

fn writeU16Be(buf: []u8, off: usize, v: u16) {
    buf[off] = @intCast((v >> 8) & 0xFF);
    buf[off + 1] = @intCast(v & 0xFF);
}

fn writeU32Be(buf: []u8, off: usize, v: u32) {
    buf[off] = @intCast((v >> 24) & 0xFF);
    buf[off + 1] = @intCast((v >> 16) & 0xFF);
    buf[off + 2] = @intCast((v >> 8) & 0xFF);
    buf[off + 3] = @intCast(v & 0xFF);
}

test("fontdb: load synthetic TTF faces and CSS Fonts Level 4 query matching", () => {
    const alloc = std.testing.allocator;
    let db = try Database.init(alloc);
    defer db.deinit();
    expect(db.isEmpty());

    const regular = try buildSyntheticTtf(alloc, "Inter", "Inter-Regular", 400, 5, 0x0040, false);
    defer alloc.free(regular);
    const bold = try buildSyntheticTtf(alloc, "Inter", "Inter-Bold", 700, 5, 0x0020, false);
    defer alloc.free(bold);
    const italic = try buildSyntheticTtf(alloc, "Inter", "Inter-Italic", 400, 5, 0x0001, false);
    defer alloc.free(italic);
    const mono = try buildSyntheticTtf(alloc, "JetBrains Mono", "JetBrainsMono-Regular", 400, 5, 0x0040, true);
    defer alloc.free(mono);

    expect((try db.loadFontData(regular)) == 1);
    expect((try db.loadFontData(bold)) == 1);
    expect((try db.loadFontData(italic)) == 1);
    expect((try db.loadFontData(mono)) == 1);
    expect(db.len() == 4);

    // Exact weight match (Bold = 700)
    const fam_inter: [1]Family = [ Family.named("Inter") ];
    const bold_id = db.query(Query {
        families: &fam_inter,
        weight: Weight.BOLD,
        stretch: .Normal,
        style: .Normal,
    });
    expect(bold_id != null);
    const bold_face = db.face(bold_id.?).?;
    expect(bold_face.weight.value == 700);
    expect(std.mem.eql(u8, bold_face.post_script_name, "Inter-Bold"));
    expect(!bold_face.monospaced);

    // Style match (Italic)
    const italic_id = db.query(Query {
        families: &fam_inter,
        weight: Weight.NORMAL,
        stretch: .Normal,
        style: .Italic,
    });
    expect(italic_id != null);
    expect(db.face(italic_id.?).?.style == .Italic);

    // Generic monospace family mapping
    try db.setMonospaceFamily("JetBrains Mono");
    const fam_mono: [1]Family = [ Family { .monospace = {} } ];
    const mono_id = db.query(Query { families: &fam_mono });
    expect(mono_id != null);
    const mono_face = db.face(mono_id.?).?;
    expect(mono_face.monospaced);
    expect(std.mem.eql(u8, mono_face.post_script_name, "JetBrainsMono-Regular"));

    // Fallback family list (missing family -> falls back to Inter)
    const fam_fallback: [2]Family = [ Family.named("NonExistentFont"), Family.named("inter") ];
    const fb_id = db.query(Query { families: &fam_fallback, weight: Weight.init(600) });
    expect(fb_id != null);
    expect(db.face(fb_id.?).?.weight.value == 700);

    // Remove face
    expect(db.removeFace(bold_id.?));
    expect(db.len() == 3);
    expect(db.face(bold_id.?) == null);
});

test("fontdb: Language LCID mapping and font extension checks", () => {
    expect(Language.fromWindowsId(0x0409).isEnglishUS());
    expect(std.mem.eql(u8, Language.fromWindowsId(0x0804).primaryLanguage(), "Chinese"));
    expect(std.mem.eql(u8, Language.fromWindowsId(0x0411).primaryLanguage(), "Japanese"));
    expect(isFontFileName("Roboto-Regular.ttf"));
    expect(isFontFileName("NotoSans.OTF"));
    expect(isFontFileName("PingFang.ttc"));
    expect(!isFontFileName("readme.txt"));
});
