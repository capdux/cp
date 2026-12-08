// cap/test/testPkgOwnedTtfParser.cp — Tests for owned-ttf-parser package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Face,
    OwnedFace,
    PreParsedSubtables,
    GlyphId,
    Tag,
    tagFromBytes,
} from "owned-ttf-parser";

fn appendBe16(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u16) {
    let b: [2]u8 = undefined;
    std.mem.writeInt(u16, &b, v, std.builtin.Endian.big);
    out.appendSlice(alloc, &b) catch @panic("oom");
}

fn appendBeI16(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: i16) {
    let b: [2]u8 = undefined;
    std.mem.writeInt(i16, &b, v, std.builtin.Endian.big);
    out.appendSlice(alloc, &b) catch @panic("oom");
}

fn appendBe32(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u32) {
    let b: [4]u8 = undefined;
    std.mem.writeInt(u32, &b, v, std.builtin.Endian.big);
    out.appendSlice(alloc, &b) catch @panic("oom");
}

struct TableBuild {
    pub tag: [4]u8,
    pub data: std.ArrayList(u8),
}

fn buildMinimalTtf(alloc: std.mem.Allocator): std.ArrayList(u8) {
    let tables: [6]TableBuild = undefined;

    // 0: head (54 bytes)
    tables[0] = TableBuild { tag: ['h', 'e', 'a', 'd'], data: .empty };
    for (i of 0..54) {
        * = i;
        tables[0].data.append(alloc, 0) catch @panic("oom");
    }
    std.mem.writeInt(u16, tables[0].data.items[18..20], 1000, std.builtin.Endian.big);
    std.mem.writeInt(i16, tables[0].data.items[50..52], 1, std.builtin.Endian.big);

    // 1: hhea (36 bytes)
    tables[1] = TableBuild { tag: ['h', 'h', 'e', 'a'], data: .empty };
    for (i of 0..36) {
        * = i;
        tables[1].data.append(alloc, 0) catch @panic("oom");
    }
    std.mem.writeInt(i16, tables[1].data.items[4..6], 800, std.builtin.Endian.big);
    std.mem.writeInt(i16, tables[1].data.items[6..8], -200, std.builtin.Endian.big);
    std.mem.writeInt(i16, tables[1].data.items[8..10], 100, std.builtin.Endian.big);
    std.mem.writeInt(u16, tables[1].data.items[34..36], 2, std.builtin.Endian.big);

    // 2: maxp (6 bytes)
    tables[2] = TableBuild { tag: ['m', 'a', 'x', 'p'], data: .empty };
    appendBe32(&tables[2].data, alloc, 0x0001_0000);
    appendBe16(&tables[2].data, alloc, 2);

    // 3: hmtx (2 entries * 4 bytes)
    tables[3] = TableBuild { tag: ['h', 'm', 't', 'x'], data: .empty };
    appendBe16(&tables[3].data, alloc, 500);
    appendBeI16(&tables[3].data, alloc, 0);
    appendBe16(&tables[3].data, alloc, 600);
    appendBeI16(&tables[3].data, alloc, 20);

    // 4: cmap (Platform 3, Encoding 1, Format 4 mapping 'A' (65) -> gid 1)
    tables[4] = TableBuild { tag: ['c', 'm', 'a', 'p'], data: .empty };
    appendBe16(&tables[4].data, alloc, 0); // version
    appendBe16(&tables[4].data, alloc, 1); // numTables
    appendBe16(&tables[4].data, alloc, 3); // platformID = Windows
    appendBe16(&tables[4].data, alloc, 1); // encodingID = Unicode BMP
    appendBe32(&tables[4].data, alloc, 12); // offset
    // Format 4 subtable (segCount=2: 'A'..'A' and 0xFFFF..0xFFFF)
    appendBe16(&tables[4].data, alloc, 4); // format
    appendBe16(&tables[4].data, alloc, 32); // length
    appendBe16(&tables[4].data, alloc, 0); // language
    appendBe16(&tables[4].data, alloc, 4); // segCountX2
    appendBe16(&tables[4].data, alloc, 4); // searchRange
    appendBe16(&tables[4].data, alloc, 1); // entrySelector
    appendBe16(&tables[4].data, alloc, 0); // rangeShift
    appendBe16(&tables[4].data, alloc, 65); // endCode[0] = 'A'
    appendBe16(&tables[4].data, alloc, 0xFFFF); // endCode[1]
    appendBe16(&tables[4].data, alloc, 0); // reservedPad
    appendBe16(&tables[4].data, alloc, 65); // startCode[0] = 'A'
    appendBe16(&tables[4].data, alloc, 0xFFFF); // startCode[1]
    appendBeI16(&tables[4].data, alloc, -64); // idDelta[0] => 65 - 64 = 1
    appendBeI16(&tables[4].data, alloc, 1); // idDelta[1]
    appendBe16(&tables[4].data, alloc, 0); // idRangeOffset[0]
    appendBe16(&tables[4].data, alloc, 0); // idRangeOffset[1]

    // 5: kern (Format 0 horizontal pair (1, 1) -> -50)
    tables[5] = TableBuild { tag: ['k', 'e', 'r', 'n'], data: .empty };
    appendBe16(&tables[5].data, alloc, 0); // version
    appendBe16(&tables[5].data, alloc, 1); // nTables
    appendBe16(&tables[5].data, alloc, 0); // subtable version
    appendBe16(&tables[5].data, alloc, 20); // subtable length
    appendBe16(&tables[5].data, alloc, 1); // coverage (horizontal, format 0)
    appendBe16(&tables[5].data, alloc, 1); // nPairs
    appendBe16(&tables[5].data, alloc, 6); // searchRange
    appendBe16(&tables[5].data, alloc, 0); // entrySelector
    appendBe16(&tables[5].data, alloc, 0); // rangeShift
    appendBe16(&tables[5].data, alloc, 1); // left = 1
    appendBe16(&tables[5].data, alloc, 1); // right = 1
    appendBeI16(&tables[5].data, alloc, -50); // value = -50

    // Assemble SFNT container
    let out = std.ArrayList(u8).empty;
    const n_tables: u16 = 6;
    appendBe32(&out, alloc, 0x0001_0000);
    appendBe16(&out, alloc, n_tables);
    appendBe16(&out, alloc, 64);
    appendBe16(&out, alloc, 2);
    appendBe16(&out, alloc, 32);

    let offset: u32 = 12 + @as(u32, n_tables) * 16;
    for (idx of 0..6) {
        out.appendSlice(alloc, &tables[idx].tag) catch @panic("oom");
        appendBe32(&out, alloc, 0); // checksum
        appendBe32(&out, alloc, offset);
        appendBe32(&out, alloc, @as(u32, @intCast(tables[idx].data.items.len)));
        const padded = (@as(u32, @intCast(tables[idx].data.items.len)) + 3) & ~@as(u32, 3);
        offset += padded;
    }
    for (idx of 0..6) {
        out.appendSlice(alloc, tables[idx].data.items) catch @panic("oom");
        while (out.items.len % 4 != 0) {
            out.append(alloc, 0) catch @panic("oom");
        }
        tables[idx].data.deinit(alloc);
    }
    return out;
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. OwnedFace fromVec, metrics, asSlice, intoVec
    {
        let buf = buildMinimalTtf(alloc);
        const orig_len = buf.items.len;
        const res = OwnedFace.fromVec(alloc, &buf, 0);
        expect(res.ok);
        let owned = res.value;
        const face = owned.asFaceRef();
        expect(face.unitsPerEm() == 1000);
        expect(face.ascender() == 800);
        expect(face.descender() == -200);
        expect(face.lineGap() == 100);
        expect(face.numberOfGlyphs() == 2);
        expect(owned.asSlice().len == orig_len);

        const unwrapped = owned.intoVec();
        expect(unwrapped.len == orig_len);
        alloc.free(unwrapped);
        owned.deinit(); // safe no-op after intoVec
    }

    // 2. PreParsedSubtables with OwnedFace and Face
    {
        let buf = buildMinimalTtf(alloc);
        const res = OwnedFace.fromVec(alloc, &buf, 0);
        expect(res.ok);
        let fast = PreParsedSubtables<OwnedFace>.fromOwnedFace(alloc, res.value);
        defer {
            fast.deinitSubtables();
            fast.face.deinit();
        }

        const gid = fast.glyphIndex('A') orelse @panic("preparsed missing A");
        expect(gid.toU32() == 1);
        expect(fast.glyphIndex('Z') == null);

        const kern = fast.glyphsHorKerning(gid, gid) orelse @panic("preparsed missing kern");
        expect(kern == -50);
        expect(fast.asFaceRef().ascender() == 800);

        const wght = tagFromBytes(['w', 'g', 'h', 't']);
        expect(!fast.setVariation(wght, 500.0));
    }

    // 3. OwnedFace rejects malformed data
    {
        const bad = "not-a-font";
        const res = OwnedFace.fromSliceCopy(alloc, bad, 0);
        expect(!res.ok);
    }
}
