// End-to-End Integration Test for read-fonts@0.47.0 + skrifa@0.50.0:
// OpenType 1.9 GSUB shaping (smcp/c2sc/pcap/c2pc/unic/titl) + CFF v1 (Private=[0,0], 3-arg rmoveto)
// single-step glyph rasterization on WPT FontWithFancyFeatures.otf.
// Strict-RAII 0 violations, std.testing.allocator 0 bytes leaked.

const std = @import("std");
import { test, expect, expect_eq } from "cap:test";
import { ManagedVec } from "cap:col";
import { readFileSync } from "cap:fs";
import {
    Tag,
    FontRef,
    Cmap,
    OtFeatureSetting,
    hasGsubFeature,
    shapeGsubGlyphs,
    RasterizedGlyph,
    rasterizeGlyph,
} from "../../packages/skrifa/src/index.cp";

const FANCY_FONT_PATH: []const u8 = "/data/dev/capsurf/test/wpt/.wpt/css/css-fonts/support/fonts/FontWithFancyFeatures.otf";

fn main() {
    test("1. read-fonts + skrifa GSUB shaping: J..O with smcp/c2sc/pcap/c2pc/unic/titl ON -> GID 1 (✓), OFF -> original GID (✗)", () => {
        const alloc = std.testing.allocator;
        const font_bytes = readFileSync(FANCY_FONT_PATH);
        expect(font_bytes.len > 0);

        const font = try FontRef.new(font_bytes);
        const latn = Tag.new(['l', 'a', 't', 'n']);
        const dflt = Tag.new(['D', 'F', 'L', 'T']);

        const feat_tags: [6]Tag = [
            Tag.new(['s', 'm', 'c', 'p']),
            Tag.new(['c', '2', 's', 'c']),
            Tag.new(['p', 'c', 'a', 'p']),
            Tag.new(['c', '2', 'p', 'c']),
            Tag.new(['u', 'n', 'i', 'c']),
            Tag.new(['t', 'i', 't', 'l']),
        ];
        const codepoints: [6]u32 = [
            0x4A, // 'J' -> smcp
            0x4B, // 'K' -> c2sc
            0x4C, // 'L' -> pcap
            0x4D, // 'M' -> c2pc
            0x4E, // 'N' -> unic
            0x4F, // 'O' -> titl
        ];

        // Verify hasGsubFeature for all 6 caps features + unknown tag false
        let fi: usize = 0;
        while (fi < 6) : (fi += 1) {
            expect(hasGsubFeature(&font, latn, feat_tags[fi]));
            expect(hasGsubFeature(&font, dflt, feat_tags[fi]));
        }
        expect(!hasGsubFeature(&font, latn, Tag.new(['z', 'z', 'z', 'z'])));

        const cmap = try font.cmap();
        fi = 0;
        while (fi < 6) : (fi += 1) {
            const orig_gid_opt = cmap.mapCodepoint(codepoints[fi]);
            expect(orig_gid_opt != null);
            const orig_gid: u16 = orig_gid_opt.?.toU32() as u16;
            expect(orig_gid != 1);

            // Feature OFF -> keeps original GID
            let glyphs_off = ManagedVec<u16>.init(alloc);
            defer glyphs_off.deinit();
            try glyphs_off.push(orig_gid);
            const off_feats: [1]OtFeatureSetting = [OtFeatureSetting { tag: feat_tags[fi], value: 0 }];
            try shapeGsubGlyphs(alloc, &font, latn, null, off_feats[0..], *glyphs_off);
            expect_eq(glyphs_off.items.len, 1);
            expect_eq(glyphs_off.items[0], orig_gid);

            // Feature ON -> replaced by GID 1 (✓)
            let glyphs_on = ManagedVec<u16>.init(alloc);
            defer glyphs_on.deinit();
            try glyphs_on.push(orig_gid);
            const on_feats: [1]OtFeatureSetting = [OtFeatureSetting { tag: feat_tags[fi], value: 1 }];
            try shapeGsubGlyphs(alloc, &font, latn, null, on_feats[0..], *glyphs_on);
            expect_eq(glyphs_on.items.len, 1);
            expect_eq(glyphs_on.items[0], 1);
        }
    });

    test("2. skrifa CFF v1 rasterizeGlyph: GID 1 (✓) vs unshaped GID (✗) produce distinct non-empty AlphaMasks with 0 leaks", () => {
        const alloc = std.testing.allocator;
        const font_bytes = readFileSync(FANCY_FONT_PATH);
        expect(font_bytes.len > 0);

        const font = try FontRef.new(font_bytes);
        const cmap = try font.cmap();
        const j_gid: u16 = cmap.mapCodepoint(0x4A).?.toU32() as u16;

        // Rasterize shaped GID 1 (✓) @ 32px
        let g_check = try rasterizeGlyph(alloc, &font, 1, 32.0);
        defer g_check.deinit();
        expect(!g_check.isEmpty());
        expect(g_check.width > 0 && g_check.height > 0);
        expect_eq(g_check.pixels.asSlice().len, (g_check.width as usize) * (g_check.height as usize));
        expect(g_check.coveredPixelCount() > 40);
        expect(g_check.advance_px > 20.0);
        expect(g_check.ascent_px > 20.0);

        // Rasterize unshaped 'J' GID (✗) @ 32px
        let g_cross = try rasterizeGlyph(alloc, &font, j_gid, 32.0);
        defer g_cross.deinit();
        expect(!g_cross.isEmpty());
        expect(g_cross.width > 0 && g_cross.height > 0);
        expect(g_cross.coveredPixelCount() > 100);
        // Checkmark (✓) and cross (✗) must produce clearly distinct masks
        expect(g_check.height != g_cross.height || g_check.coveredPixelCount() != g_cross.coveredPixelCount());
    });
}
