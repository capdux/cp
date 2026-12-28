// Comprehensive verification suite for `@cap/ui` Phase 1 Wave 2 Track 2A:
// 4-phase Retained Slab engine, `packages/taffy` Flexbox/Grid layout bridge + Fenwick `VList`,
// Retained Subtree & Layout Memoization (`MemoBook`), Closed-Form Motion (`Tracks` + `@cap/motion`),
// Enter/Exit Ghosts, `SpringBook`, `Track`/`Clock`/`Scope`, and `MorphSession` reload transactions.
// Runs under `std.heap.DebugAllocator` enforcing ZERO memory leaks.

import std from "std";
import { ManagedVec } from "cap:col";
import {
    Color, Id, NO_KEY, NO_NODE, Rect, absF32, key,
} from "../../packages/@cap/ui/src/gpu/abi.cp";
import {
    Align, BoxSpec, Direction, GridTrack, Insets, Justify, Sizing, Style, Transition,
} from "../../packages/@cap/ui/src/style.cp";
import {
    Cause, CardSlot, Decl, FrameKind, FramePhase, GridKindData, Laid, MemoBook, MemoContext,
    MemoStart, MotionTrace, NodeKind, OutlineText, Share, SizeInputs, SlabFrame, SurfaceAt,
    TaffyLayoutBridge, TextMeasurer, Tracks, VList, collectSurfaces, handOff, heightUnits,
    isExact64, keepGhosts, place, placeFrame, savesLayout, startTracks, surfacesDiffer,
} from "../../packages/@cap/ui/src/slab/index.cp";
import {
    Channel, Clock, Curve, MorphSession, MorphSnapshot, Motion, MotionPref, OwnerMember, Pair,
    Phase, Pose, Prop, REFLOW, SETTLE, SNAP, SWIFT, Scope, ScrollEphemera, Spring, SpringBook,
    StickyOptions, Track, band, rateStep, resetMotion, rubber, specFromSpring, springFromSpec,
    stickyClamp, unband, unrubber,
} from "../../packages/@cap/ui/src/motion/index.cp";

fn assertTrue(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        @panic("testCapUiSlab assertion failed");
    }
}

fn approx(a: f32, b: f32, eps: f32): bool {
    return absF32(a - b) <= eps;
}

fn populateShownFromLaid(decl: &Decl, laid: &Laid, t: &Tracks, now_ns: u64, shown: *SlabFrame)! {
    shown.shown.clear();
    const n = decl.len();
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const id = decl.id.buf[i];
        let st = decl.styleOf(i);
        const dx = t.at(id, Prop.X, now_ns).x;
        const dy = t.at(id, Prop.Y, now_ns).x;
        const r = laid.target.buf[i];
        const op = t.opacity(id, st.opacity, now_ns).x;
        t.surfaceAt(id, *st, now_ns);
        shown.shown.id.push(id)?;
        shown.shown.kind.push(decl.kind.buf[i])?;
        shown.shown.laid.push(r)?;
        shown.shown.presented.push(Rect.init(r.x + dx, r.y + dy, r.w, r.h))?;
        shown.shown.scales.push(st.scale)?;
        shown.shown.scales_y.push(st.scale)?;
        shown.shown.clip.push(Rect.zero())?;
        const zero_r: [4]f32 = [0.0, 0.0, 0.0, 0.0];
        shown.shown.clip_radii.push(zero_r)?;
        shown.shown.alpha.push(op)?;
        shown.shown.state.push(0)?;
        shown.shown.style.push(st)?;
        shown.shown.exit_transition.push(st.transition)?;
    }
    shown.shown.exiting_from = n as u32;
}

// 1. 4-Phase Retained Slab Warm-Frame Reuse, Style Dedup, CardSlot & Surfaces
fn testRetainedSlabWarmReuse(alloc: std.mem.Allocator)! {
    let frame = SlabFrame.init(alloc, 32, 800.0, 600.0)?;
    defer frame.~init();

    // FrameKind priority join: Open > Msg > Viewport > Motion
    const j1 = FrameKind.join(FrameKind.Paint, FrameKind.rebuild(Cause.Viewport));
    assertTrue(j1.eql(FrameKind.rebuild(Cause.Viewport)), "join Paint + Viewport");
    const j2 = FrameKind.join(FrameKind.rebuild(Cause.Viewport), FrameKind.rebuild(Cause.Msg));
    assertTrue(j2.eql(FrameKind.rebuild(Cause.Msg)), "join Viewport + Msg");
    const j3 = FrameKind.join(FrameKind.rebuild(Cause.Msg), FrameKind.rebuild(Cause.Open));
    assertTrue(j3.eql(FrameKind.rebuild(Cause.Open)), "join Msg + Open");

    const init_id_cap = frame.decl.id.capacity();
    let round: usize = 0;
    while (round < 5) : (round += 1) {
        frame.beginTurn();
        frame.beginBuild()?;
        const st_a = Style.plain().withBg(Color.srgb(30, 40, 50, 1.0)).withRadius(8.0);
        const slot1 = frame.decl.internStyle(0, st_a)?;
        const slot2 = frame.decl.internStyle(1, st_a)?;
        assertTrue(slot1 == slot2 && slot1 == 1, "style dedup matches");

        const root = frame.decl.pushNode(key("root"), NodeKind{ .Col = Align.Start }, BoxSpec.fill(), NO_NODE, slot1)?;
        * = frame.decl.pushTextNode(key("lbl"), NodeKind.Text, BoxSpec.hug(), root, slot2, "Warm Frame")?;
        const surf_node = frame.decl.pushNode(key("video"), NodeKind{ .Surface = 7 }, BoxSpec.fixed(320.0, 180.0), root, 0)?;
        frame.decl.surfaces.push(SurfaceAt{ node: surf_node, slot_id: 7 })?;
        frame.decl.closeNode(root);

        const meas = TextMeasurer.outlineDefault();
        place(&frame.decl, 800.0, 600.0, &meas, *frame.laid)?;
        frame.recordPhase(FramePhase.Layout)?;

        frame.swapShown();
        let tr = Tracks.init(alloc, 8)?;
        defer tr.~init();
        populateShownFromLaid(&frame.decl, &frame.laid, &tr, (round as u64) * 16_000_000, *frame)?;
        collectSurfaces(&frame.decl, *frame.shown)?;
        assertTrue(frame.shown.surfaces.len == 1 && frame.shown.surfaces.buf[0].visible, "surface collected");
        if (round > 0) {
            assertTrue(!surfacesDiffer(frame.prev.surfaces.asSlice(), frame.shown.surfaces.asSlice()), "steady surface no diff");
        }
        assertTrue(frame.shown.cardPush(CardSlot{ start_row: 0, end_row: 2, key: 1, group_alpha: 0.5 }), "card push");
        assertTrue(approx(frame.shown.groupAlphaAt(1), 0.5, 0.001), "groupAlphaAt inside card");
        assertTrue(approx(frame.shown.groupAlphaAt(2), 1.0, 0.001), "groupAlphaAt outside card");
        frame.projectShown()?;
        frame.recordPhase(FramePhase.Paint)?;
        frame.recordPhase(FramePhase.Present)?;
        assertTrue(frame.ran.len == 4, "all 4 phases ran");
    }
    assertTrue(frame.decl.id.capacity() == init_id_cap, "warm frames zero realloc");
}

// 2. 2-Pass Layout Kernel: Text Wrap (<= 2 probes), Water-Fill, RTL, Grid Fr
fn testTwoPassLayoutKernel(alloc: std.mem.Allocator)! {
    let decl = Decl.init(alloc, 32)?;
    defer decl.~init();
    let laid = Laid.init(alloc, 32)?;
    defer laid.~init();

    const rtl_style = decl.internStyle(NO_NODE, Style{ direction: Direction.RightToLeft })?;
    const root = decl.pushNode(key("root"), NodeKind{ .Col = Align.Start }, BoxSpec.fill().withGap(10.0), NO_NODE, 0)?;

    // Narrow text node that must wrap (probe 1 line, probe 2 wrap)
    const wrap_txt = decl.pushTextNode(
        key("wrap"), NodeKind.Text, BoxSpec.fixed(70.0, 0.0).withH(Sizing.Hug), root, 0,
        "Hello world wrapping across multiple lines cleanly",
    )?;

    // RTL Row with 2 fixed children
    const rtl_row = decl.pushNode(
        key("rtl"), NodeKind{ .Row = Align.Start }, BoxSpec.fixed(200.0, 40.0).withGap(10.0), root, rtl_style,
    )?;
    const r0 = decl.pushNode(key("r0"), NodeKind.Spacer, BoxSpec.fixed(40.0, 20.0), rtl_row, 0)?;
    const r1 = decl.pushNode(key("r1"), NodeKind.Spacer, BoxSpec.fixed(60.0, 20.0), rtl_row, 0)?;
    decl.closeNode(rtl_row);

    // 2-column Grid: 100pt + 1fr
    const t_at: u32 = decl.tracks.len as u32;
    decl.tracks.push(GridTrack.fixed(100.0))?;
    decl.tracks.push(GridTrack.fr(1.0))?;
    const grid = decl.pushNode(
        key("grid"), NodeKind{ .Grid = GridKindData{ at: t_at, cols: 2 } },
        BoxSpec.fixed(410.0, 80.0).withGap(10.0), root, 0,
    )?;
    const g0 = decl.pushNode(key("g0"), NodeKind.Spacer, BoxSpec.fill(), grid, 0)?;
    const g1 = decl.pushNode(key("g1"), NodeKind.Spacer, BoxSpec.fill(), grid, 0)?;
    decl.closeNode(grid);
    decl.closeNode(root);

    const meas = TextMeasurer.outlineDefault();
    place(&decl, 500.0, 400.0, &meas, *laid)?;

    assertTrue(laid.mostProbes() <= 2, "at most 2 text probes per node");
    assertTrue(laid.target.buf[wrap_txt as usize].h > 32.0, "text wrapped onto multiple lines");
    // RTL: r0 should be on the right edge (200 - 40 = 160), r1 to its left (200 - 40 - 10 - 60 = 90)
    assertTrue(approx(laid.target.buf[r0 as usize].x, 160.0, 0.5), "RTL child 0 mirrored");
    assertTrue(approx(laid.target.buf[r1 as usize].x, 90.0, 0.5), "RTL child 1 mirrored");
    // Grid: g0=100, g1=300 (410 - 100 - 10 gap)
    assertTrue(approx(laid.target.buf[g0 as usize].w, 100.0, 0.5), "Grid col 0 fixed 100");
    assertTrue(approx(laid.target.buf[g1 as usize].w, 300.0, 0.5), "Grid col 1 fr 300");
}

// 3. Real `packages/taffy` Flexbox/Grid Bridge + Dirty-Bit Caching + Fenwick `VList`
fn testTaffyBridgeAndFenwickVList(alloc: std.mem.Allocator)! {
    let bridge = TaffyLayoutBridge.init(alloc, 64)?;
    defer bridge.~init();
    let decl = Decl.init(alloc, 64)?;
    defer decl.~init();
    let laid = Laid.init(alloc, 64)?;
    defer laid.~init();

    // Create a 20-row Fenwick VList with sticky group headers at row 0 and row 10
    let init_h: [20]i64 = [heightUnits(30.0); 20];
    let init_heads: [20]bool = [false; 20];
    init_heads[0] = true;
    init_heads[10] = true;
    let vlist = VList.create(alloc, 32, 4, init_h[0..20], init_heads[0..20], 120.0, 30.0)?;
    defer vlist.~init();
    * = vlist.scrollToPt(95.0);
    const la = vlist.shown();
    assertTrue(la.sticky != null, "VList sticky header active");

    // Build Slab tree: Root Row (800x400, gap 20) -> [Fixed 100 Sidebar, Fill Main Col (Grid 1fr 2fr + VList)]
    const root = decl.pushNode(key("t_root"), NodeKind{ .Row = Align.Start }, BoxSpec.fill().withGap(20.0), NO_NODE, 0)?;
    const sidebar = decl.pushNode(key("t_side"), NodeKind.Spacer, BoxSpec.fixed(100.0, 400.0), root, 0)?;
    const main_col = decl.pushNode(key("t_main"), NodeKind{ .Col = Align.Start }, BoxSpec.fill().withGap(10.0), root, 0)?;

    const tr_at: u32 = decl.tracks.len as u32;
    decl.tracks.push(GridTrack.fr(1.0))?;
    decl.tracks.push(GridTrack.fr(2.0))?;
    const grid = decl.pushNode(
        key("t_grid"), NodeKind{ .Grid = GridKindData{ at: tr_at, cols: 2 } },
        BoxSpec.fixed(600.0, 80.0).withGap(0.0), main_col, 0,
    )?;
    const c0 = decl.pushNode(key("c0"), NodeKind.Spacer, BoxSpec.fixed(0.0, 80.0).withW(Sizing.Fill), grid, 0)?;
    const c1 = decl.pushNode(key("c1"), NodeKind.Spacer, BoxSpec.fixed(0.0, 80.0).withW(Sizing.Fill), grid, 0)?;
    decl.closeNode(grid);

    const list_idx: u32 = decl.lists.len as u32;
    decl.lists.push(la)?;
    const list_node = decl.pushNode(
        key("t_list"), NodeKind{ .List = list_idx }, BoxSpec.fixed(600.0, 120.0), main_col, 0,
    )?;
    let row_i: u64 = la.first;
    while (row_i < la.end) : (row_i += 1) {
        * = decl.pushNode(key("vrow").index(row_i), NodeKind.Spacer, BoxSpec.fixed(600.0, 30.0), list_node, 0)?;
    }
    if (st := la.sticky) {
        * = decl.pushNode(key("vsticky").index(st.row), NodeKind.Spacer, BoxSpec.fixed(600.0, 30.0), list_node, 0)?;
    }
    decl.closeNode(list_node);
    decl.closeNode(main_col);
    decl.closeNode(root);

    const meas = TextMeasurer.outlineDefault();
    bridge.solveLayout(&decl, decl.w.asSlice(), decl.h.asSlice(), 800.0, 400.0, &meas, *laid)?;

    // Verify real Taffy Flexbox + Grid outputs
    assertTrue(approx(laid.target.buf[sidebar as usize].w, 100.0, 0.5), "Taffy sidebar w=100");
    assertTrue(approx(laid.target.buf[main_col as usize].x, 120.0, 0.5), "Taffy main x=120");
    assertTrue(approx(laid.target.buf[main_col as usize].w, 680.0, 0.5), "Taffy main w=680");
    assertTrue(approx(laid.target.buf[c0 as usize].w, 200.0, 0.5), "Taffy Grid 1fr=200");
    assertTrue(approx(laid.target.buf[c1 as usize].w, 400.0, 0.5), "Taffy Grid 2fr=400");
    assertTrue(approx(laid.target.buf[c1 as usize].x, laid.target.buf[grid as usize].x + 200.0, 0.5), "Taffy Grid c1 x offset");

    // Incremental re-solve with dirty-bit invalidation on sidebar only -> hits Taffy 9-slot cache!
    bridge.resetCacheStats();
    bridge.markDirty(sidebar as usize);
    bridge.solveLayout(&decl, decl.w.asSlice(), decl.h.asSlice(), 800.0, 400.0, &meas, *laid)?;
    assertTrue(bridge.incremental_solves == 1, "Taffy incremental solve reused tree");
    assertTrue(bridge.cacheHits() > 0, "Taffy 9-slot cache hit on untouched subtrees");

    // Feed measured heights back to Fenwick VList
    let h_scratch = ManagedVec<f32>.init(alloc);
    defer h_scratch.~init();
    * = bridge.syncVListHeights(&decl, list_node as usize, &laid, *vlist, *h_scratch)?;
    assertTrue(approx(vlist.totalPt(), 600.0, 0.5), "VList Fenwick total height preserved");
}

// 4. Memoization Dirty-Bit Skip + Exact 1/64-pt Shift Reuse
fn testMemoDirtySkipAndShiftReuse(alloc: std.mem.Allocator)! {
    let book = MemoBook<u32>.init(alloc);
    defer book.~init();
    let decl = Decl.init(alloc, 32)?;
    defer decl.~init();
    let laid = Laid.init(alloc, 32)?;
    defer laid.~init();
    let msgs = ManagedVec<u32>.init(alloc);
    defer msgs.~init();

    const meas = TextMeasurer.outlineDefault();
    const src_sig = OutlineText.body().layoutSource();
    const scope = key("memo_scope");
    const env_v1 = MemoContext{ window: 1, stamp: 42, width: 400.0, height: 300.0 };

    // Frame 1: build 10-node subtree (>= 8 nodes for `savesLayout`) and capture into memo
    const root1 = decl.pushNode(key("m_root"), NodeKind{ .Col = Align.Start }, BoxSpec.fill(), NO_NODE, 0)?;
    const spacer1 = decl.pushNode(key("m_top"), NodeKind.Spacer, BoxSpec.fixed(200.0, 20.0), root1, 0)?;
    * = spacer1;
    const m_start = MemoStart.snapshot(&decl, msgs.len, 0, 0);
    const box_n = decl.pushNode(key("m_box"), NodeKind{ .Col = Align.Start }, BoxSpec.fixed(200.0, 160.0), root1, 0)?;
    let k: u64 = 0;
    while (k < 8) : (k += 1) {
        * = decl.pushTextNode(key("m_item").index(k), NodeKind.Text, BoxSpec.fixed(200.0, 18.0), box_n, 0, "Row Item")?;
    }
    decl.closeNode(box_n);
    decl.closeNode(root1);

    const slot = book.claim(scope, "card_list")?;
    book.captureSlot(slot, env_v1, &decl, msgs.asSlice(), m_start)?;
    assertTrue(book.entries.buf[slot].placeable, "captured subtree is layout-placeable");

    // Frame 2: replay hit -> first solve saves MemoLayout
    decl.clear();
    msgs.clearRetainingCapacity();
    book.runs.clearRetainingCapacity();
    const root2 = decl.pushNode(key("m_root"), NodeKind{ .Col = Align.Start }, BoxSpec.fill(), NO_NODE, 0)?;
    * = decl.pushNode(key("m_top"), NodeKind.Spacer, BoxSpec.fixed(200.0, 20.0), root2, 0)?;
    const hit2 = book.tryReplaySlot(slot, env_v1, root2, *decl, *msgs)?;
    decl.closeNode(root2);
    assertTrue(hit2 && book.hits == 1, "memo replay hit on matching stamp");
    laid.memo.openSource(src_sig, 64);
    assertTrue(book.solveRegionsIfReady(&decl, 400.0, 300.0, &meas, *laid)?, "solveRegionsIfReady ran");
    assertTrue(book.entries.buf[slot].layout.saves == 1, "MemoLayout saved once");

    // Frame 3: shift top spacer by +16.25 pt (exact 1/64-pt dyadic shift!) -> AxisReuse.Shifted!
    assertTrue(isExact64(16.25), "16.25 is exact 1/64-pt");
    decl.clear();
    msgs.clearRetainingCapacity();
    book.runs.clearRetainingCapacity();
    const root3 = decl.pushNode(key("m_root"), NodeKind{ .Col = Align.Start }, BoxSpec.fill(), NO_NODE, 0)?;
    * = decl.pushNode(key("m_top"), NodeKind.Spacer, BoxSpec.fixed(200.0, 36.25), root3, 0)?;
    const hit3 = book.tryReplaySlot(slot, env_v1, root3, *decl, *msgs)?;
    decl.closeNode(root3);
    assertTrue(hit3, "memo replay hit before shift");
    laid.memo.openSource(src_sig, 64);
    assertTrue(book.solveRegionsIfReady(&decl, 400.0, 300.0, &meas, *laid)?, "shifted layout solved");
    assertTrue(book.entries.buf[slot].layout.shifts >= 1, "exact 1/64-pt dyadic shift reused descendants");
    assertTrue(approx(laid.target.buf[3].y, 36.25, 0.01), "shifted child moved by exact +16.25");

    // Frame 4: dirty stamp invalidates memo!
    const env_v2 = MemoContext{ window: 1, stamp: 43, width: 400.0, height: 300.0 };
    const hit4 = book.tryReplaySlot(slot, env_v2, root3, *decl, *msgs)?;
    assertTrue(!hit4, "dirty stamp forces memo miss");
}

// 5. `@cap/motion` Spring Retargeting, Premul RGBA, Size Springs & Enter/Exit Ghosts
fn testMotionTracksGhostsAndRetargeting(alloc: std.mem.Allocator)! {
    let tracks = Tracks.init(alloc, 16)?;
    defer tracks.~init();
    let frame = SlabFrame.init(alloc, 16, 400.0, 300.0)?;
    defer frame.~init();
    let sizes = SizeInputs.init(alloc, 16)?;
    defer sizes.~init();
    const meas = TextMeasurer.outlineDefault();

    // SpringSpec <-> @cap/motion.Spring conversion round-trip
    const sp = Spring{ duration: 0.3, bounce: 0.1 };
    const rt = springFromSpec(specFromSpring(sp));
    assertTrue(approx(rt.duration, sp.duration, 0.005) && approx(rt.bounce, sp.bounce, 0.005), "SpringSpec bridge round-trip");

    // Build Frame 1 with an animated + fade_exit card
    let card_st = Style.plain().withBg(Color.srgb(240, 80, 40, 1.0)).withRadius(6.0);
    card_st.animate = true;
    card_st.fade_exit = true;
    const s_slot1 = frame.decl.internStyle(NO_NODE, card_st)?;
    const r1 = frame.decl.pushNode(key("root"), NodeKind{ .Col = Align.Start }, BoxSpec.fill(), NO_NODE, 0)?;
    * = frame.decl.pushNode(key("mover"), NodeKind.Spacer, BoxSpec.fixed(100.0, 40.0), r1, s_slot1)?;
    * = frame.decl.pushNode(key("leaver"), NodeKind.Button, BoxSpec.fixed(80.0, 30.0), r1, s_slot1)?;
    frame.decl.closeNode(r1);
    place(&frame.decl, 400.0, 300.0, &meas, *frame.laid)?;
    populateShownFromLaid(&frame.decl, &frame.laid, &tracks, 0, *frame)?;

    // Frame 2: mover shifts +60pt down, leaver unmounts -> FLIP + exit ghost!
    frame.swapShown();
    frame.decl.clear();
    let card_st2 = Style.plain().withBg(Color.srgb(40, 120, 240, 0.0)).withRadius(14.0);
    card_st2.animate = true;
    const s_slot2 = frame.decl.internStyle(NO_NODE, card_st2)?;
    const r2 = frame.decl.pushNode(key("root"), NodeKind{ .Col = Align.Start }, BoxSpec.fill(), NO_NODE, 0)?;
    * = frame.decl.pushNode(key("pad"), NodeKind.Spacer, BoxSpec.fixed(100.0, 60.0), r2, 0)?;
    const mover_idx = frame.decl.pushNode(key("mover"), NodeKind.Spacer, BoxSpec.fixed(180.0, 40.0), r2, s_slot2)?;
    frame.decl.sprung.push(mover_idx)?;
    frame.decl.closeNode(r2);

    const t0: u64 = 100_000_000;
    tracks.startSizes(&frame.decl, &frame.prev, t0, FrameKind.rebuild(Cause.Msg), *sizes)?;
    placeFrame(&frame.decl, 400.0, 300.0, &meas, &tracks, t0 + 50_000_000, *sizes, *frame.laid)?;
    assertTrue(frame.laid.target.buf[mover_idx as usize].w > 100.0 && frame.laid.target.buf[mover_idx as usize].w < 180.0, "size spring mid-flight");

    startTracks(&frame.decl, &frame.laid, &frame.prev, *tracks, t0)?;
    populateShownFromLaid(&frame.decl, &frame.laid, &tracks, t0, *frame)?;
    keepGhosts(&frame.decl, &frame.prev, *tracks, true, t0, *frame.shown)?;

    // Verify exit ghost appended past exiting_from
    assertTrue(frame.shown.id.len == (frame.shown.exiting_from as usize) + 1, "unmounted fade_exit spawned 1 ghost");
    assertTrue(frame.shown.id.buf[frame.shown.exiting_from as usize].eql(key("leaver")), "ghost id matches leaver");

    // Verify premultiplied RGBA hue stays pure at mid-fade toward transparent
    let sample_st = card_st2;
    tracks.surfaceAt(key("mover"), *sample_st, t0 + 40_000_000);
    if (bg := sample_st.bg) {
        assertTrue(bg.a > 0.0 && bg.a < 1.0 && bg.r > 0.0, "premultiplied linear RGBA keeps hue");
    } else {
        assertTrue(false, "expected bg color");
    }

    // Verify FLIP motion trajectory is clean via MotionTrace.assertClean
    let trace = MotionTrace.init(alloc, 128)?;
    defer trace.~init();
    let step_i: u64 = 0;
    while (step_i <= 60) : (step_i += 1) {
        const ts = t0 + step_i * 16_666_667;
        trace.push(ts, tracks.at(key("mover"), Prop.Y, ts))?;
    }
    const clean = trace.assertClean(0.0, 0.25);
    assertTrue(clean.ok(), "FLIP MotionTrace clean (0 pops, 0 reversals, 0 jiggles, landed)");

    // Mid-flight retargeting preserves exact position & velocity continuity
    const mid_t = t0 + 40_000_000;
    const before_p = tracks.at(key("mover"), Prop.Y, mid_t);
    tracks.retarget(key("mover"), Prop.Y, 30.0, mid_t)?;
    const after_p = tracks.at(key("mover"), Prop.Y, mid_t);
    assertTrue(approx(before_p.x, after_p.x, 0.001) && approx(before_p.v, after_p.v, 0.001), "retarget continuous (x, v)");

    // Sweep after settle drops automatic tracks
    tracks.sweep(t0 + 5_000_000_000);
    assertTrue(!tracks.busy(t0 + 5_000_000_000), "tracks settled and swept");
}

// 6. 4-Axis Motion Algebra, Clock, Scope, SpringBook Rollback & MorphSession Hot-Reload
fn testMotionAlgebraBookAndMorph(alloc: std.mem.Allocator)! {
    // Clock 2x speed, pause/resume, sub-ns precision
    let clk = Clock.init(0);
    * = clk.advance(1000);
    clk.setScale(2000);
    assertTrue(clk.advance(1500) == 1000, "clock 2x advance");
    clk.pause();
    assertTrue(clk.advance(2500) == 1000, "paused clock holds");
    assertTrue(clk.step(250) == 1250, "explicit step advances while paused");

    // Scope domain separation
    const sc_a = Scope.init("listA");
    const sc_b = Scope.init("listB");
    const base_id = key("item");
    assertTrue(!sc_a.qualify(base_id).eql(sc_b.qualify(base_id)), "scopes separate identical IDs");
    assertTrue(sc_a.qualify(NO_KEY).eql(NO_KEY), "Scope preserves NO_KEY");

    // Sticky clamp & rubber-band round-trip
    const sp = stickyClamp(StickyOptions{
        top_y: -25.0, bottom_y: 120.0, stack_top: 0.0, header_height: 40.0, fade_distance: 50.0, min_remaining: 0.0,
    });
    assertTrue(sp.active && approx(sp.offset_y, 0.0, 0.01) && approx(sp.shadow_alpha, 0.5, 0.01), "stickyClamp active");
    const pulled = band(-40.0, 200.0, 300.0);
    assertTrue(pulled < 0.0 && pulled > -40.0, "rubber band dampens overscroll");
    assertTrue(approx(unband(pulled, 200.0, 300.0), -40.0, 0.01), "unband inverts band");

    // Rate step & Track
    assertTrue(approx(rateStep(0.0, 100.0, 50.0, 0.5), 25.0, 0.01), "rateStep monotonic");
    let trk = Track.rest(0.0);
    trk.retargetDefault(100.0, Curve.spring(SETTLE.enter), 0);
    assertTrue(trk.isActive(50_000_000), "Track active mid-flight");
    const p_mid = trk.sample(50_000_000);
    assertTrue(p_mid.x > 0.0 && p_mid.x < 100.0 && p_mid.v > 0.0, "Track samples exact @cap/motion pose");

    // SpringBook scope rollback & commit
    let sbook = SpringBook.withCapacity(alloc, 8)?;
    defer sbook.~init();
    sbook.begin();
    const v0 = sbook.at(key("alpha"), 0.0, SNAP, 0)?;
    assertTrue(approx(v0, 0.0, 0.001), "SpringBook starts at rest");
    sbook.commit(0);
    const snap = sbook.enterScope();
    * = sbook.at(key("alpha"), 1.0, SNAP, 16_000_000)?;
    * = sbook.at(key("temp"), 5.0, SNAP, 16_000_000)?;
    sbook.rollbackScope(snap);
    assertTrue(sbook.count() == 1, "SpringBook rollbackScope dropped temp spring");

    // MorphSession hot-reload capture -> reset -> resume
    let tracks = Tracks.init(alloc, 8)?;
    defer tracks.~init();
    let eph = ScrollEphemera.withCapacity(alloc, 4)?;
    defer eph.~init();
    let frame = SlabFrame.init(alloc, 8, 400.0, 300.0)?;
    defer frame.~init();
    let morph = MorphSession.init(alloc, 99, 8)?;
    defer morph.~init();

    const ctrl_id = key("ctrl_panel");
    const root = frame.decl.pushNode(ctrl_id, NodeKind.Spacer, BoxSpec.fixed(120.0, 60.0), NO_NODE, 0)?;
    frame.decl.owner_gen.push(7)?;
    frame.decl.closeNode(root);
    const meas = TextMeasurer.outlineDefault();
    place(&frame.decl, 400.0, 300.0, &meas, *frame.laid)?;
    tracks.transition(ctrl_id, Prop.X, Pose{ x: -40.0, v: 80.0 }, 0.0, 0, Transition.Inherit)?;
    populateShownFromLaid(&frame.decl, &frame.laid, &tracks, 20_000_000, *frame)?;

    const captured_n = morph.captureFromFrame(&tracks, &eph, &frame, 20_000_000, 36_000_000)?;
    assertTrue(captured_n == 1 && morph.validCount() == 1, "MorphSession captured owned control");

    resetMotion(*tracks);
    assertTrue(tracks.items.len == 0, "resetMotion cleared old image tracks");

    const members: [1]OwnerMember = [OwnerMember{ key_bits: ctrl_id.bits, gen: 7, has_parent: false }];
    const empty_snaps: []const MorphSnapshot = [];
    const rep = morph.beginResume(*tracks, *eph, members[0..1], empty_snaps)?;
    assertTrue(rep.matched_samples == 1, "MorphSession matched exact owner_gen");

    const new_rects: [1]Rect = [Rect.init(200.0, 50.0, 140.0, 60.0)];
    const seeded = morph.applyToIncoming(*tracks, &eph, &frame.decl, new_rects[0..1], 36_000_000)?;
    assertTrue(seeded == 1 && tracks.hasTrack(ctrl_id, Prop.X), "MorphSession seeded incoming tracks with velocity");
}

pub fn main()! {
    let gpa = std.heap.DebugAllocator(.{}).init;
    const alloc = gpa.allocator();

    testRetainedSlabWarmReuse(alloc)?;
    testTwoPassLayoutKernel(alloc)?;
    testTaffyBridgeAndFenwickVList(alloc)?;
    testMemoDirtySkipAndShiftReuse(alloc)?;
    testMotionTracksGhostsAndRetargeting(alloc)?;
    testMotionAlgebraBookAndMorph(alloc)?;

    const status = gpa.deinit();
    assertTrue(status == .ok, "DebugAllocator detected memory leak!");
    std.debug.print("PASS: testCapUiSlab (all 6 suites passed, 0 leaks)\n", .{});
}
