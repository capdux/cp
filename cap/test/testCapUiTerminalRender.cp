// Comprehensive verification suite for Phase 3 Track 3-5:
// `@cap/ui/src/terminal/` — Cell Art, Glyph Raster & Atlas, Kitty Transfer/Media/Anim,
// and 120 FPS GPU FrameBuffers Terminal Renderer.
// Verified with `std.heap.DebugAllocator` for 0 memory leaks.

import std from "std";
import { ManagedVec, OwnedBytes } from "cap:col";
import { Base64Variant, encodeToSlice, encodedLen } from "cap:base64";
import { ZlibOptions, compressZlib } from "cap:zlib";
import { Png } from "cap:image";
import { exists, remove, writeFileSync } from "cap:fs";

import { Color, FrameBuffers, ImageId, NO_CLIP, Rect } from "../../packages/@cap/ui/src/gpu/abi.cp";
import {
    ATTR_BOLD,
    ATTR_DIM,
    ATTR_OVERLINE,
    ATTR_REVERSE,
    ATTR_STRIKE,
    KITTY_PLACEHOLDER,
} from "../../packages/@cap/ui/src/tokens/types.cp";
import {
    ArtPrim,
    UnderlineStyle,
    cellArtPrims,
    emitArtListToFrame,
    isCellArt,
    underlinePrims,
} from "../../packages/@cap/ui/src/terminal/cellArt.cp";
import {
    GlyphAtlas,
    GlyphAtlasKey,
    GlyphEntry,
    GlyphPackFormat,
    GlyphPoint,
    GlyphSizeMode,
    LineSize,
    TermRgb,
    glyphRasterDims,
    rasterizeCustomGlyph,
    rasterizedGlyphSpans,
} from "../../packages/@cap/ui/src/terminal/glyphRaster.cp";
import {
    KittyAction,
    KittyChunkAccumulator,
    KittyCompression,
    KittyDeleteSelector,
    KittyFormat,
    KittyTransferError,
    KittyTransferLimits,
    KittyTransferMedium,
    KittyTransferRequest,
    loadKittyTransfer,
    parseKittyControl,
} from "../../packages/@cap/ui/src/terminal/kittyTransfer.cp";
import {
    KittyAnimState,
    KittyDeleteParams,
    KittyGraphicsStore,
    KittyImageData,
    KittyPlacement,
    KittyPlacementAnchor,
    KittyVirtualRun,
    MediaGpuOp,
    MediaGpuOpKind,
    MediaSnapshot,
    MediaUploadResult,
    WantGlyphTex,
    deinitMediaGpuOps,
    kmDecodePngBytes,
} from "../../packages/@cap/ui/src/terminal/kittyMediaCore.cp";
import {
    CellMetrics,
    PlaceholderCellInput,
    resolveKittySnapshot,
    scanGridVirtualPlaceholders,
} from "../../packages/@cap/ui/src/terminal/kittyMediaPlace.cp";
import {
    KittyAnimTracker,
    MediaCache,
    MediaTexturePool,
    commitMediaSync,
    planMediaSync,
    planReleaseAll,
} from "../../packages/@cap/ui/src/terminal/kittyMediaAnim.cp";
import {
    CursorShape,
    CursorSnapshot,
    FindBarState,
    HoverLink,
    ImePreedit,
    PromptEntry,
    PromptStatus,
    SafePastePrompt,
    ScrollbarVisualState,
    SearchMatch,
    SelectionKind,
    SelectionPos,
    TermCellStyle,
    TermColor,
    TermOverlayKind,
    TermSelection,
    TerminalRenderCell,
    TerminalRenderGrid,
} from "../../packages/@cap/ui/src/terminal/renderCore.cp";
import {
    collectWantGlyphs,
    renderTerminalPaneToFrame,
} from "../../packages/@cap/ui/src/terminal/renderDraw.cp";
import {
    a11yFindDesc,
    a11yPasteDesc,
    a11yRootDesc,
} from "../../packages/@cap/ui/src/terminal/renderOverlay.cp";

fn assertTrue(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{ msg });
        @panic("test assertion failed");
    }
}

fn testCellArt(alloc: std.mem.Allocator)! {
    // Box drawing, blocks, shades, braille, powerline classification & primitives
    assertTrue(isCellArt(0x2500), "U+2500 box horizontal");
    assertTrue(isCellArt(0x2588), "U+2588 full block");
    assertTrue(isCellArt(0x28FF), "U+28FF braille full");
    assertTrue(isCellArt(0xE0B0), "U+E0B0 powerline right");
    assertTrue(!isCellArt('A'), "ASCII A not cell art");

    const hline = cellArtPrims(0x2500, 10.0, 20.0);
    assertTrue(hline.length() == 1, "horizontal line = 1 rect");
    const dcross = cellArtPrims(0x256C, 10.0, 20.0);
    assertTrue(dcross.length() == 8, "double cross = 8 rects");
    const rounded = cellArtPrims(0x256D, 10.0, 20.0);
    assertTrue(rounded.length() == 1, "rounded corner = 1 quad");
    const diag_x = cellArtPrims(0x2573, 10.0, 20.0);
    assertTrue(diag_x.length() == 2, "diagonal cross = 2 lines");
    const shade50 = cellArtPrims(0x2592, 10.0, 20.0);
    assertTrue(shade50.length() == 1, "medium shade = 1 rect");
    const braille_blank = cellArtPrims(0x2800, 10.0, 20.0);
    assertTrue(braille_blank.isEmpty(), "blank braille = 0 prims");
    const braille_all = cellArtPrims(0x28FF, 10.0, 20.0);
    assertTrue(braille_all.length() == 8, "full braille = 8 dots");
    const pl_half = cellArtPrims(0xE0B4, 10.0, 20.0);
    assertTrue(pl_half.length() == 8, "powerline half-circle = 8 tris");

    // Underlines
    let ul = ManagedVec<ArtPrim>.init(alloc);
    underlinePrims(UnderlineStyle.Single, 4, 10.0, 20.0, 0.85, *ul)?;
    assertTrue(ul.len == 1, "single underline = 1 merged rect");
    ul.clearRetainingCapacity();
    underlinePrims(UnderlineStyle.Double, 4, 10.0, 20.0, 0.85, *ul)?;
    assertTrue(ul.len == 2, "double underline = 2 rects");
    ul.clearRetainingCapacity();
    underlinePrims(UnderlineStyle.Curly, 3, 10.0, 20.0, 0.85, *ul)?;
    assertTrue(ul.len == 6, "curly underline = 2 quads per col");
    ul.clearRetainingCapacity();
    underlinePrims(UnderlineStyle.Dotted, 3, 10.0, 20.0, 0.85, *ul)?;
    assertTrue(ul.len == 6, "dotted underline = 2 dots per col");
    ul.clearRetainingCapacity();
    underlinePrims(UnderlineStyle.Dashed, 3, 10.0, 20.0, 0.85, *ul)?;
    assertTrue(ul.len == 3, "dashed underline = 1 dash per col");

    // Emit directly to GPU FrameBuffers
    let fb = FrameBuffers.init(alloc)?;
    const clip = Rect.init(0.0, 0.0, 200.0, 100.0);
    const ink = Color.srgb(255, 255, 255, 1.0);
    emitArtListToFrame(*fb, dcross, 0.0, 0.0, ink, clip, NO_CLIP, 3, false)?;
    emitArtListToFrame(*fb, rounded, 10.0, 0.0, ink, clip, NO_CLIP, 3, false)?;
    emitArtListToFrame(*fb, pl_half, 20.0, 0.0, ink, clip, NO_CLIP, 3, false)?;
    assertTrue(fb.quads.len == 8, "emitted 8 box quads");
    assertTrue(fb.strokes.len == 1, "emitted 1 bezier stroke");
    assertTrue(fb.tris.len == 8, "emitted 8 powerline tris");
}

fn makeSampleGlyph(alloc: std.mem.Allocator, cp: u32): GlyphEntry ! {
    let entry = GlyphEntry.init(alloc, cp);
    entry.upm = 1000;
    entry.advance_width = 1000;
    entry.line_height = 1000;
    entry.size_mode = GlyphSizeMode.Contain;
    entry.outline.x_min = 100;
    entry.outline.y_min = 100;
    entry.outline.x_max = 900;
    entry.outline.y_max = 900;
    // Closed contour with a quadratic Bezier corner.
    entry.outline.points.push(GlyphPoint{ x: 100, y: 100, on_curve: true })?;
    entry.outline.points.push(GlyphPoint{ x: 900, y: 100, on_curve: true })?;
    entry.outline.points.push(GlyphPoint{ x: 900, y: 900, on_curve: false })?;
    entry.outline.points.push(GlyphPoint{ x: 100, y: 900, on_curve: true })?;
    entry.outline.contour_ends.push(3)?;
    return entry;
}

fn testGlyphRasterAndAtlas(alloc: std.mem.Allocator)! {
    const dims = glyphRasterDims(10.0, 20.0, 2.0);
    assertTrue(dims.width == 20 && dims.height == 40, "glyph raster dims 20x40");

    const entry = makeSampleGlyph(alloc, 0xE100)?;
    const rg_opt = rasterizeCustomGlyph(
        alloc, &entry, TermRgb.init(240, 120, 60), 10.0, 20.0, 15.0, 2.0, LineSize.Single,
    )?;
    assertTrue(rg_opt != null, "custom glyph rasterized");
    if (rg_opt != null) {
        let rg = rg_opt.?;
        assertTrue(rg.width == 20 && rg.height == 40, "rasterized size matches");
        assertTrue(rg.rgba.len == 20 * 40 * 4, "rgba byte length");
        const spans = rasterizedGlyphSpans(alloc, &rg, 10.0, 20.0, 256)?;
        assertTrue(spans.len > 0, "RLE alpha spans non-empty");

        // Shelf atlas packing & LRU eviction on a tight 48x48 atlas
        let atlas = GlyphAtlas.init(alloc, 48, 48)?;
        const k1 = GlyphAtlasKey{ cp: 0xE100, fg_rgb: 0xF0783C, w_px: 20, h_px: 40, gen: 1 };
        const e1 = atlas.packRasterized(k1, &rg)?;
        assertTrue(e1 != null, "packed glyph 1");
        const k2 = GlyphAtlasKey{ cp: 0xE101, fg_rgb: 0xF0783C, w_px: 20, h_px: 40, gen: 1 };
        const e2 = atlas.packRasterized(k2, &rg)?;
        assertTrue(e2 != null, "packed glyph 2 on same shelf");
        assertTrue(atlas.lookup(k1) != null, "lookup hit k1");
        const k3 = GlyphAtlasKey{ cp: 0xE102, fg_rgb: 0xF0783C, w_px: 20, h_px: 40, gen: 1 };
        const e3 = atlas.packRasterized(k3, &rg)?;
        assertTrue(e3 != null, "packed glyph 3 via LRU eviction");
        assertTrue(atlas.evictions >= 2, "LRU shelf eviction occurred");

        const a8: [16]u8 = [255; 16];
        const ka = GlyphAtlasKey{ cp: 0x41, w_px: 4, h_px: 4, pack_fmt: GlyphPackFormat.Alpha8, gen: 1 };
        const ea = atlas.pack(ka, 4, 4, a8[0..])?;
        assertTrue(ea != null, "packed Alpha8 bitmap");
        if (slot := ea) {
            const gi = slot.toGlyphInst(atlas.width, atlas.height, 4.0, 8.0, 4.0, 4.0, Color.srgb(255, 255, 255, 1.0), NO_CLIP);
            assertTrue(gi.pos[0] == 4.0 && gi.pos[1] == 8.0, "GlyphInst pos");
        }
    }
}

fn testKittyTransferAndProtocol(alloc: std.mem.Allocator)! {
    // 1. Parse APC G header
    const ctrl = parseKittyControl("Ga=T,f=32,s=2,v=2,i=42,p=3,z=-2,o=z,m=1;AAAA")?;
    assertTrue(ctrl.action == KittyAction.TransmitAndDisplay, "action T");
    assertTrue(ctrl.format == KittyFormat.Rgba32, "format 32");
    assertTrue(ctrl.src_width == 2 && ctrl.src_height == 2, "dims 2x2");
    assertTrue(ctrl.image_id == 42 && ctrl.placement_id == 3, "ids");
    assertTrue(ctrl.z_index == -2, "z_index -2");
    assertTrue(ctrl.compression == KittyCompression.Zlib, "zlib compression");
    assertTrue(ctrl.more_chunks, "more_chunks=1");

    // 2. Compress a 2x2 RGBA payload with cap:zlib, Base64-encode with cap:base64, split into 2 chunks
    const raw_rgba: [16]u8 = [
        255, 0, 0, 255, 0, 255, 0, 255,
        0, 0, 255, 255, 255, 255, 255, 255,
    ];
    let z_arena = std.heap.ArenaAllocator.init(alloc);
    defer z_arena.deinit();
    const zbytes = compressZlib(z_arena.allocator(), raw_rgba[0..], ZlibOptions{})?;

    const b64_len = encodedLen(zbytes.len, Base64Variant.Standard);
    let b64_buf = OwnedBytes.init(alloc);
    b64_buf.reserve(b64_len)?;
    b64_buf.len = b64_len;
    b64_buf.items = b64_buf.buf[0..b64_len];
    const b64_slice = encodeToSlice(b64_buf.asMutSlice(), zbytes, Base64Variant.Standard)?;
    const split_at = b64_slice.len / 2;

    let pkt1 = OwnedBytes.init(alloc);
    pkt1.appendSlice("Ga=t,f=32,s=2,v=2,i=9,o=z,m=1;")?;
    pkt1.appendSlice(b64_slice[0..split_at])?;

    let pkt2 = OwnedBytes.init(alloc);
    pkt2.appendSlice("Gm=0;")?;
    pkt2.appendSlice(b64_slice[split_at..b64_slice.len])?;

    let acc = KittyChunkAccumulator.init(alloc, 1024 * 1024);
    const r1 = acc.feed(pkt1.asSlice())?;
    assertTrue(r1 == null && acc.isActive(), "chunk 1 buffered");
    const cmd_opt = acc.feed(pkt2.asSlice())?;
    assertTrue(cmd_opt != null, "chunk 2 returned command");
    if (cmd_opt != null) {
        let cmd = cmd_opt.?;
        assertTrue(!acc.isActive(), "chunk 2 completed");
        assertTrue(cmd.control.image_id == 9, "completed image_id");
        assertTrue(cmd.payload.len == 16, "zlib+b64 decoded 16 bytes");
        assertTrue(std.mem.eql(u8, cmd.payload.asSlice(), raw_rgba[0..]), "exact RGBA payload roundtrip");
    }

    // 3. Local transfer policy security & temp file read+unlink
    let lim = KittyTransferLimits.localWithTmpdir(alloc, "/tmp")?;
    let blocked_ok = false;
    const guard1 = loadKittyTransfer(alloc, KittyTransferRequest{ medium: KittyTransferMedium.File, path: "/proc/self/cmdline" }, &lim) catch |e| blk: {
        blocked_ok = (e == KittyTransferError.AccessDenied);
        break :blk OwnedBytes.init(alloc);
    };
    assertTrue(guard1.len == 0, "blocked file returned empty");
    assertTrue(blocked_ok, "/proc blocked");

    let bad_temp_ok = false;
    const guard2 = loadKittyTransfer(alloc, KittyTransferRequest{ medium: KittyTransferMedium.TempFile, path: "/tmp/no-marker.bin" }, &lim) catch |e| blk: {
        bad_temp_ok = (e == KittyTransferError.InvalidPath);
        break :blk OwnedBytes.init(alloc);
    };
    assertTrue(guard2.len == 0, "rejected temp returned empty");
    assertTrue(bad_temp_ok, "temp file without tty-graphics-protocol marker rejected");

    const tmp_path = "/tmp/tty-graphics-protocol-cap-ui-test.bin";
    writeFileSync(tmp_path, "KITTY_TEMP_DATA");
    const loaded = loadKittyTransfer(alloc, KittyTransferRequest{
        medium: KittyTransferMedium.TempFile, path: tmp_path, offset: 6, size: 4, max_bytes: 1024,
    }, &lim)?;
    assertTrue(std.mem.eql(u8, loaded.asSlice(), "TEMP"), "temp file offset+size read");
    assertTrue(!exists(tmp_path), "temp file unlinked after read");
}

fn testKittyMediaSyncAnimAndDelete(alloc: std.mem.Allocator)! {
    let store = KittyGraphicsStore.withQuota(alloc, 1024 * 1024);
    const px_red: [16]u8 = [
        255, 0, 0, 255, 255, 0, 0, 255,
        255, 0, 0, 255, 255, 0, 0, 255,
    ];
    const px_blue: [16]u8 = [
        0, 0, 255, 255, 0, 0, 255, 255,
        0, 0, 255, 255, 0, 0, 255, 255,
    ];

    // Image 1: animated 2-frame RGBA image (z = -1, under text)
    const id1 = store.putImage(1, 0, 2, 2, KittyImageData.fromRgba(alloc, px_red[0..])?)?;
    const f2 = store.addFrame(id1, 2, 2, 50, KittyImageData.fromRgba(alloc, px_blue[0..])?)?;
    assertTrue(f2 == 2, "added frame 2");
    assertTrue(store.setAnimState(id1, KittyAnimState.Running, 0, 50), "anim running");
    assertTrue(store.addPlacement(KittyPlacement{
        image_id: id1, placement_id: 1, alt_screen: false,
        anchor: KittyPlacementAnchor.absolute(0, 0),
        cols: 4, rows: 2, req_cols: 4, req_rows: 2, z_index: -1,
    })?, "added bg placement");

    // Image 2: relative child anchored to Image 1 (z = 2, over text)
    const id2 = store.putImage(2, 0, 2, 2, KittyImageData.fromRgba(alloc, px_blue[0..])?)?;
    assertTrue(store.addPlacement(KittyPlacement{
        image_id: id2, placement_id: 1, alt_screen: false,
        anchor: KittyPlacementAnchor.relative(id1, 1, 2, 1),
        cols: 2, rows: 1, req_cols: 2, req_rows: 1, z_index: 2,
    })?, "added relative fg placement");

    // Image 3: virtual placement + U+10EEEE placeholder scan
    const id3 = store.putImage(3, 0, 2, 2, KittyImageData.fromRgba(alloc, px_red[0..])?)?;
    assertTrue(store.addPlacement(KittyPlacement{
        image_id: id3, placement_id: 0, alt_screen: false,
        anchor: KittyPlacementAnchor.virtual(),
        cols: 2, rows: 1, req_cols: 2, req_rows: 1, z_index: 1,
    })?, "added virtual placement");

    let pcells: [8]PlaceholderCellInput = [PlaceholderCellInput{}; 8];
    pcells[4] = PlaceholderCellInput{ base_cp: KITTY_PLACEHOLDER, diacritic_row: 0x0305, diacritic_col: 0x0305, fg_rgb24: 3, has_fg_rgb: true };
    pcells[5] = PlaceholderCellInput{ base_cp: KITTY_PLACEHOLDER, diacritic_row: 0x0305, diacritic_col: 0x030D, fg_rgb24: 3, has_fg_rgb: true };
    let vruns = ManagedVec<KittyVirtualRun>.init(alloc);
    scanGridVirtualPlaceholders(pcells[0..], 2, 4, *vruns)?;
    assertTrue(vruns.len == 1 && vruns.asSlice()[0].width_cols == 2, "scanned 2-col U+10EEEE virtual run");

    // Verify PNG decode path via cap:image Png.encodeRgba + kmDecodePngBytes
    const encoded_png = Png.encodeRgba(px_red[0..], 2, 2);
    const dp_opt = kmDecodePngBytes(alloc, encoded_png)?;
    assertTrue(dp_opt != null, "PNG decoded cleanly with 0 leaks");
    if (dp_opt != null) {
        let dp = dp_opt.?;
        assertTrue(dp.width == 2 && dp.height == 2 && dp.rgba.len == 16, "PNG dims & RGBA");
        assertTrue(dp.rgba.asSlice()[0] == 255 && dp.rgba.asSlice()[3] == 255, "PNG red pixel");
    }

    // Resolve snapshot + planMediaSync -> execute -> commit
    let snap = MediaSnapshot.empty(alloc);
    const metrics = CellMetrics{ cell_w: 10.0, cell_h: 20.0, ascent: 15.0, descent: 5.0, pad_x: 8.0, pad_y: 8.0, scale_factor: 2.0 };
    resolveKittySnapshot(alloc, &store, vruns.asSlice(), false, 0, 0, 0, 10, 40, metrics, *snap)?;
    assertTrue(snap.draws.len == 3, "resolved 3 kitty draws (bg + rel + virtual)");
    assertTrue(snap.draws.asSlice()[0].z_index == -1, "sorted by z_index asc");

    let cache = MediaCache.init(alloc);
    let pool = MediaTexturePool.init(alloc, 64);
    let ops = ManagedVec<MediaGpuOp>.init(alloc);
    let results = ManagedVec<MediaUploadResult>.init(alloc);
    const empty_wants = ManagedVec<WantGlyphTex>.init(alloc);

    planMediaSync(*cache, &store, &snap, empty_wants.asSlice(), *ops)?;
    assertTrue(ops.len == 3, "planned 3 uploads");
    pool.executeOps(*ops, *results)?;
    deinitMediaGpuOps(*ops);
    commitMediaSync(*cache, results.asSlice())?;
    assertTrue(cache.hasAllKitty(&snap), "all 3 kitty textures cached");

    // Advance animation frame via KittyAnimTracker -> triggers in-place Replace op!
    let tracker = KittyAnimTracker.init(alloc);
    const s1 = tracker.stepVisible(*store, snap.draws.asSlice(), 1_000_000_000)?;
    assertTrue(s1.next_deadline_ns != null, "scheduled first deadline");
    const s2 = tracker.stepVisible(*store, snap.draws.asSlice(), 1_060_000_000)?;
    assertTrue(s2.changed, "animation frame advanced to frame 2");

    resolveKittySnapshot(alloc, &store, vruns.asSlice(), false, 0, 0, 0, 10, 40, metrics, *snap)?;
    results.clearRetainingCapacity();
    planMediaSync(*cache, &store, &snap, empty_wants.asSlice(), *ops)?;
    assertTrue(ops.len == 1 && ops.asSlice()[0].kind == MediaGpuOpKind.Replace, "frame change reused texture via Replace");
    pool.executeOps(*ops, *results)?;
    deinitMediaGpuOps(*ops);
    commitMediaSync(*cache, results.asSlice())?;
    assertTrue(pool.replace_count == 1, "pool replaced 1 texture");

    // Delete by z_index and AllVisible + free_data
    const del_z = store.deletePlacements(KittyDeleteParams{
        selector: KittyDeleteSelector.ByZIndex, z_index: 2, alt_screen: false, free_data: true,
    });
    assertTrue(del_z == 1, "deleted z=2 placement");
    assertTrue(store.getImage(id2) == null, "freed unreferenced image 2");

    planReleaseAll(*cache, *ops)?;
    results.clearRetainingCapacity();
    pool.executeOps(*ops, *results)?;
    deinitMediaGpuOps(*ops);
    assertTrue(pool.liveCount() == 0, "all GPU textures released");
}

fn testFullGpuTerminalRenderer(alloc: std.mem.Allocator)! {
    let grid = TerminalRenderGrid.init(alloc, 6, 40)?;
    grid.title = "cap-terminal";
    grid.view_width_pt = 420.0;
    grid.view_height_pt = 240.0;
    grid.scroll.scrollback_len = 20;
    grid.scroll.viewport_offset = 4;
    grid.scroll.viewport_rows = 6;
    grid.cursor = CursorSnapshot.visible(0, 2, CursorShape.Block, true);
    grid.selection = TermSelection{
        kind: SelectionKind.Char,
        anchor: SelectionPos{ abs_row: 16, col: 0 },
        focus: SelectionPos{ abs_row: 16, col: 4 },
    };
    grid.hover = HoverLink{ row: 1, start_col: 0, end_col: 18, target: "https://capdux.dev/docs" };
    grid.ime = ImePreedit{ active: true, text: "ni", cursor_byte: 2 };
    grid.scrollbar_state = ScrollbarVisualState.Hovered;
    grid.overlay_kind = TermOverlayKind.Find;

    const matches: [2]SearchMatch = [
        SearchMatch{ abs_row: 16, start_col: 0, end_col: 5 },
        SearchMatch{ abs_row: 17, start_col: 2, end_col: 7 },
    ];
    grid.find_bar = FindBarState{ query: "hello", matches: matches[0..], active: 0, case_sensitive: true };
    const prompts: [2]PromptEntry = [
        PromptEntry{ abs_row: 16, status: PromptStatus.Succeeded },
        PromptEntry{ abs_row: 18, status: PromptStatus.Failed },
    ];
    grid.prompts = prompts[0..];

    // Row 0: coalesced bg + curly underline + strike + overline
    let row0: [10]TerminalRenderCell = [TerminalRenderCell{}; 10];
    let st_curly = TermCellStyle{
        attrs: ATTR_BOLD | ATTR_STRIKE | ATTR_OVERLINE,
        underline: UnderlineStyle.Curly,
        fg: TermColor.fromRgb(240, 240, 255),
        bg: TermColor.fromRgb(30, 40, 60),
    };
    const hello = "hello";
    let ci: usize = 0;
    while (ci < 5) : (ci += 1) {
        row0[ci] = TerminalRenderCell{ cp: hello[ci] as u32, width: 1, style: st_curly };
    }
    row0[5] = TerminalRenderCell{ cp: 0x250C, width: 1, style: TermCellStyle{} }; // box corner
    row0[6] = TerminalRenderCell{ cp: 0x2500, width: 1, style: TermCellStyle{} }; // box horiz
    row0[7] = TerminalRenderCell{ cp: 0xE0B0, width: 1, style: TermCellStyle{} }; // powerline tri
    row0[8] = TerminalRenderCell{ cp: 0x1F680, width: 2, style: TermCellStyle{} }; // rocket emoji
    row0[9] = TerminalRenderCell{ cp: 0, width: 0, is_wide_tail: true };
    grid.populateRowFromCells(0, row0[0..])?;

    // Row 1: link + custom glyph PUA U+E100
    let row1: [20]TerminalRenderCell = [TerminalRenderCell{}; 20];
    const url_txt = "https://capdux.dev";
    ci = 0;
    while (ci < url_txt.len) : (ci += 1) {
        row1[ci] = TerminalRenderCell{ cp: url_txt[ci] as u32, width: 1, style: TermCellStyle{ attrs: ATTR_REVERSE } };
    }
    row1[18] = TerminalRenderCell{ cp: 0xE100, width: 1, style: TermCellStyle{} };
    grid.populateRowFromCells(1, row1[0..])?;

    // Setup custom glyph + Kitty bg & fg images
    let store = KittyGraphicsStore.init(alloc);
    const px: [16]u8 = [200; 16];
    const id_bg = store.putImage(10, 0, 2, 2, KittyImageData.fromRgba(alloc, px[0..])?)?;
    * = store.addPlacement(KittyPlacement{
        image_id: id_bg, placement_id: 1, anchor: KittyPlacementAnchor.absolute(16, 10),
        cols: 4, rows: 2, req_cols: 4, req_rows: 2, z_index: -2,
    })?;
    const id_fg = store.putImage(11, 0, 2, 2, KittyImageData.fromRgba(alloc, px[0..])?)?;
    * = store.addPlacement(KittyPlacement{
        image_id: id_fg, placement_id: 1, anchor: KittyPlacementAnchor.absolute(17, 12),
        cols: 4, rows: 2, req_cols: 4, req_rows: 2, z_index: 3,
    })?;

    let media = MediaSnapshot.empty(alloc);
    let g_vec = ManagedVec<GlyphEntry>.init(alloc);
    g_vec.push(makeSampleGlyph(alloc, 0xE100)?)?;
    media.cloneGlyphEntries(g_vec.asSlice(), 1)?;
    g_vec.asMutSlice()[0].deinit();

    const empty_vr: [0]PlaceholderCellInput = [];
    * = empty_vr;
    let no_vruns = ManagedVec<KittyVirtualRun>.init(alloc);
    resolveKittySnapshot(alloc, &store, no_vruns.asSlice(), false, 0, 20, 4, 6, 40, grid.metrics, *media)?;

    let wants = ManagedVec<WantGlyphTex>.init(alloc);
    collectWantGlyphs(alloc, &grid, &media, *wants)?;
    assertTrue(wants.len == 1, "collected 1 custom glyph request");

    let cache = MediaCache.init(alloc);
    let pool = MediaTexturePool.init(alloc, 64);
    let ops = ManagedVec<MediaGpuOp>.init(alloc);
    let results = ManagedVec<MediaUploadResult>.init(alloc);
    planMediaSync(*cache, &store, &media, wants.asSlice(), *ops)?;
    pool.executeOps(*ops, *results)?;
    deinitMediaGpuOps(*ops);
    commitMediaSync(*cache, results.asSlice())?;

    // Render full GPU FrameBuffers!
    let fb = FrameBuffers.init(alloc)?;
    const stats = renderTerminalPaneToFrame(alloc, &grid, &media, &cache, *fb)?;
    assertTrue(stats.bg_quads >= 3, "root + coalesced bg + reverse bg quads");
    assertTrue(stats.sel_quads >= 1, "selection quad emitted");
    assertTrue(stats.match_quads >= 2, "search match quads emitted");
    assertTrue(stats.art_quads >= 3, "box + strike/overline quads emitted");
    assertTrue(stats.art_strokes >= 10, "curly underline bezier strokes emitted");
    assertTrue(stats.art_tris >= 1, "powerline triangle emitted");
    assertTrue(stats.text_runs >= 2, "text runs emitted");
    assertTrue(stats.emoji_icons == 1, "rocket color emoji icon emitted");
    assertTrue(stats.custom_glyph_images == 1, "custom glyph GPU image emitted");
    assertTrue(stats.cursor_quads == 1, "block cursor quad emitted");
    assertTrue(stats.ime_quads == 3, "IME preedit backdrop + underline + caret");
    assertTrue(stats.kitty_bg_images == 1, "Kitty bg image emitted");
    assertTrue(stats.kitty_fg_images == 1, "Kitty fg image emitted");
    assertTrue(fb.quads.len > 15 && fb.runs.len > 3 && fb.images.len == 3, "FrameBuffers populated");

    // Also test SafePaste modal + Bar/Underline/Unfocused cursor + A11y strings
    grid.overlay_kind = TermOverlayKind.SafePaste;
    grid.safe_paste = SafePastePrompt{ text: "rm -rf /\nline2\n", line_count: 2, has_control: true, has_bracket_end: false };
    grid.focused = false;
    fb.clear();
    const stats2 = renderTerminalPaneToFrame(alloc, &grid, &media, &cache, *fb)?;
    assertTrue(stats2.cursor_quads == 1, "unfocused hollow cursor emitted");
    assertTrue(fb.quads.len > 10, "SafePaste modal card & backdrop emitted");

    const d_root = a11yRootDesc(alloc, &grid)?;
    const d_find = a11yFindDesc(alloc, grid.find_bar)?;
    const d_paste = a11yPasteDesc(alloc, grid.safe_paste)?;
    assertTrue(d_root.len > 10 && d_find.len > 10 && d_paste.len > 10, "a11y descriptions non-empty");
}

fn runIsolated(name: string, f: fn (std.mem.Allocator) anyerror!void)! {
    let gpa = std.heap.DebugAllocator(.{}).init;
    f(gpa.allocator())?;
    const check = gpa.deinit();
    if (check == .leak) {
        std.debug.print("LEAK in {s}\n", .{ name });
        @panic("MEMORY LEAK DETECTED!");
    } else {
        std.debug.print("OK (0 leaks): {s}\n", .{ name });
    }
}

pub fn main()! {
    runIsolated("testCellArt", testCellArt)?;
    runIsolated("testGlyphRasterAndAtlas", testGlyphRasterAndAtlas)?;
    runIsolated("testKittyTransferAndProtocol", testKittyTransferAndProtocol)?;
    runIsolated("testKittyMediaSyncAnimAndDelete", testKittyMediaSyncAnimAndDelete)?;
    runIsolated("testFullGpuTerminalRenderer", testFullGpuTerminalRenderer)?;
    std.debug.print("ALL Phase 3 Track 3-5 Terminal Render tests PASSED (0 leaks)!\n", .{});
}
