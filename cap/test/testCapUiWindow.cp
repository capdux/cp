// Comprehensive verification suite for `@cap/ui/window` (Phase 2 Track 2-2):
// Exercises `WindowCaps`, `WindowDisplayMetrics`, `SurfaceMode`, `LiveBox` & `LiveBoxTracker`,
// `SurfaceRegistry` & `resolveTris`, `Reserve` frame budget & sidecar trim, `WindowCore` &
// `WindowInputMachine` (click/double-click/triple-click/drag/focus/blur/IME/horizontal-scroll/
// hotkeys), `WindowShell` lifecycle (`FakeHost` + `VTableHost` + `LiveRelayoutPool` + `FdWake`),
// and `WindowRunner` (`every`/`at`/`frame` wakeups + `runSimple`).
// Runs under `std.heap.DebugAllocator` enforcing ZERO memory leaks.

import std from "std";
import { ManagedVec, OwnedBytes } from "cap:col";
import {
    ClipRect, Color, CornerRadii, CornerShape, ExternalSlot, FrameBuffers, GlassKnobs, HostEvent,
    IconRun, Id, ImageId, ImageInst, LiveAt, LiveBox, NO_CLIP, NO_KEY, NO_NODE, PixelOrder,
    QUAD_RECT, QuadInst, Rect, StrokeInst, TextRun, ThemeKind, TriInst, absF32, key, quad,
    textRun, triSolid,
} from "../../packages/@cap/ui/src/gpu/abi.cp";
import { EncodeDecl, EncodeShown, NodeKind } from "../../packages/@cap/ui/src/gpu/encodePrimitives.cp";
import { BoxSpec, Insets, Sizing, Style, Transition } from "../../packages/@cap/ui/src/style.cp";
import {
    A11yNode, A11yUpdate, BackingScale, FloatingPanelSpec, HostImeCursor, OverlayHudSpec,
    PRESENT_OFFSCREEN, PRESENT_SYNC_TX, PanelFocus, PointerCursor, StandardSurfaceSpec,
    SurfaceMode, WindowLevel,
} from "../../packages/@cap/ui/src/host/fakeShell.cp";
import {
    Cause, Decl, FrameKind, Hit, Laid, Shown, SlabFrame, SurfaceAt, SurfacePlacement, TriAt,
} from "../../packages/@cap/ui/src/slab/slab.cp";
import { SizeInputs, Tracks } from "../../packages/@cap/ui/src/slab/motion.cp";
import { KeyKind, Mods, EditKeyKind } from "../../packages/@cap/ui/src/text/editCore.cp";
import { Button, DragKind } from "../../packages/@cap/ui/src/view/events.cp";
import {
    ALL_HOST_CAPS, A11Y_ACT_FOCUS, A11Y_ACT_PRESS, AccessReserveSlab, CAP_ACTIVE_COUNT,
    CAP_ACTIVE_MASK, CAP_ALL_REGISTERED, CAP_COUNT, CAP_EXTERNAL_PUMP, CAP_FILE_DROP, CAP_GLASS,
    CAP_HOTKEYS, CAP_IME, CAP_LAYER_OVERLAY, CAP_PANEL_ORIGIN, CAP_QUAD_FROST, CAP_REDUCE_MOTION,
    CAP_RESERVED_MASK, CAP_TRIS, CLOSE_WRONG_THREAD, COMMIT_COMPOSED, CapState, DISPLAY_HAS_NOTCH,
    DISPLAY_IS_PRIMARY, DISPLAY_TOP_LEFT_ORIGIN, DecodedInputKind, DraftTrim, EV_A11Y_ACTION,
    EV_BLUR, EV_COMMIT, EV_DOWN, EV_FOCUS, EV_HOTKEY, EV_KEY, EV_KEY_UP, EV_MODS, EV_MOVE,
    EV_PREEDIT, EV_QUIT, EV_RESIZE, EV_SCROLL, EV_TICK, EV_UP, FakeHost, FrameBudget, HOST_KEY_F5,
    HOST_KEY_TAB, HOST_KEY_UP, HostCap, LiveBoxTracker, LiveRelayoutPool, LiveRelayoutSlot,
    MOD_REPEAT, NS_PER_MS, PendingSubmit, RouteDriver, RoutingReserveSlab, RunnerDrawOutcome,
    ScrollPhase, SurfaceRegistry, VTableHost, WakeupEvent, WakeupKind, WakeupScheduler, WindowCaps,
    WindowCore, WindowDisplayMetrics, WindowHostVTable, WindowInputMachine, WindowInputTransition,
    WindowRunner, WindowShell, WindowSidecarCaps, a11yEventId, allHostCapMasks, buttonFromMods, capBitMask,
    capFindCollision, capMasksDisjoint, clampOpenDim, decodeHostEvent, decodeImeEvent,
    declClipBound, declFadeNeed, ensureSidecars, ensureTrackCapacity, evNeedsRoutes,
    liveBindingsOkSlab, liveGroup, macKey, macModBits, macMods, nextPow2From, packA11yEvent,
    packButtonMods, packWheelMods, presentWindow, presentWindowOffscreen, recordLiveFromShown,
    reserveDecl, reserveLaid, reserveShown, reserveSizes, reserveTracks, resolveTris, runSimple,
    surfacesDiffer, trimSidecars, trimTracks, wheelMomentumPhase, wheelPhase, wheelPrecise,
} from "../../packages/@cap/ui/src/window/index.cp";

fn assertTrue(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        @panic("testCapUiWindow assertion failed");
    }
}

fn approx(a: f32, b: f32, eps: f32): bool {
    return absF32(a - b) <= eps;
}

// ============================================================================
// 1. WindowCaps Registry & Collision Invariants
// ============================================================================

fn testWindowCaps(alloc: std.mem.Allocator)! {
    assertTrue(CAP_COUNT == 19, "CAP_COUNT == 19");
    assertTrue(CAP_ACTIVE_COUNT == 16, "CAP_ACTIVE_COUNT == 16");
    assertTrue((CAP_ACTIVE_MASK | CAP_RESERVED_MASK) == CAP_ALL_REGISTERED, "active|reserved == all");
    assertTrue((CAP_ACTIVE_MASK & CAP_RESERVED_MASK) == 0, "active & reserved disjoint");

    const masks = allHostCapMasks();
    assertTrue(capMasksDisjoint(masks[0..CAP_COUNT]), "all host cap masks disjoint");
    assertTrue(capFindCollision(masks[0..CAP_COUNT]) == null, "no collision in host cap masks");

    const bad_masks: [3]u64 = [1, 2, 1];
    assertTrue(capFindCollision(bad_masks[0..3]) == 2, "detects duplicate mask at idx 2");
    const zero_masks: [2]u64 = [0, 4];
    assertTrue(capFindCollision(zero_masks[0..2]) == 0, "detects zero mask at idx 0");

    assertTrue(capBitMask(0) == 1, "capBitMask(0) == 1");
    assertTrue(capBitMask(64) == null, "capBitMask(64) == null");

    let active_cnt: usize = 0;
    let i: usize = 0;
    while (i < CAP_COUNT) : (i += 1) {
        const c = ALL_HOST_CAPS[i];
        assertTrue((c.bit() as usize) == i, "HostCap bit matches table index");
        assertTrue(HostCap.fromBit(c.bit()) == c, "fromBit roundtrip");
        assertTrue(HostCap.fromMask(c.mask()) == c, "fromMask roundtrip");
        assertTrue(HostCap.fromName(c.name()) == c, "fromName roundtrip");
        assertTrue(HostCap.fromCMacro(c.cMacro()) == c, "fromCMacro roundtrip");
        if (c.isActive()) {
            assertTrue(c.state() == CapState.Active, "active state");
            active_cnt += 1;
        } else {
            assertTrue(c.state() == CapState.Reserved, "reserved state");
        }
    }
    assertTrue(active_cnt == CAP_ACTIVE_COUNT, "active count == 16");
    assertTrue(HostCap.fromMask(0) == null, "fromMask(0) == null");
    assertTrue(HostCap.fromMask(3) == null, "fromMask(multi) == null");

    let wc = WindowCaps.none().withCap(HostCap.Tris).withCap(HostCap.Ime).withCap(HostCap.ExternalPump);
    assertTrue(wc.hasCap(HostCap.Tris) && wc.hasCap(HostCap.Ime), "hasCap");
    assertTrue(wc.reservedBits() == CAP_EXTERNAL_PUMP, "reservedBits");
    assertTrue(wc.unknownBits() == 0, "unknownBits == 0");
    assertTrue(wc.activeOnly().count() == 2, "activeOnly drops reserved");
    assertTrue(!wc.audit().isClean(), "audit flags reserved bit");

    const dirty = WindowCaps.fromBits(CAP_ACTIVE_MASK | (1 as u64 << 40));
    assertTrue(dirty.unknownBits() == (1 as u64 << 40), "unknownBits bit 40");
    assertTrue(dirty.activeOnly().audit().isClean(), "activeOnly is clean");

    assertTrue(wc.withCap(HostCap.PanelOrigin).supportsSurfaceMode(SurfaceMode{ .FloatingPanel = FloatingPanelSpec{} }), "panel mode supported");
    assertTrue(!wc.supportsSurfaceMode(SurfaceMode{ .OverlayHud = OverlayHudSpec{} }), "overlay requires CAP_LAYER_OVERLAY");

    let names = OwnedBytes.init(alloc);
    defer names.~init();
    wc.appendNames(*names)?;
    assertTrue(std.mem.eql(u8, names.asSlice(), "tris,ime,external_pump"), "appendNames formatting");
}

// ============================================================================
// 2. DisplayMetrics, SurfaceMode, LiveBox, SurfaceRegistry & resolveTris
// ============================================================================

fn testDisplaySurfaceAndLiveBox(alloc: std.mem.Allocator)! {
    assertTrue(@sizeOf(WindowDisplayMetrics) == 64, "WindowDisplayMetrics is exactly 64 bytes");

    const mbp = WindowDisplayMetrics.notched(1512.0, 982.0, 38.0, 620.0, 2.0);
    assertTrue(mbp.hasNotch() && mbp.isPrimary() && !mbp.topLeftOrigin(), "notched display flags");
    assertTrue(approx(mbp.safeAreaRect().y, 38.0, 0.01), "safeAreaRect top inset");
    assertTrue(approx(mbp.notchLeftEarRect().w, 620.0, 0.01), "notch left ear width");
    assertTrue(approx(mbp.notchRightEarRect().x, 1512.0 - 620.0, 0.01), "notch right ear x");
    assertTrue(approx(mbp.physicalSize().w, 3024.0, 0.01), "Retina physical width");

    const centered = mbp.centerInVisible(800.0, 600.0);
    assertTrue(centered.x >= 0.0 && centered.y >= 38.0, "centered inside visible");
    const clamped = mbp.clampOriginInVisible(-100.0, 5000.0, 800.0, 600.0);
    assertTrue(approx(clamped.x, 0.0, 0.01), "clamped left");
    assertTrue(approx(clamped.y, 982.0 - 600.0, 0.01), "clamped bottom");

    const hd = mbp.toHostDisplay(7, 120.0);
    const rt = WindowDisplayMetrics.fromHostDisplay(hd);
    assertTrue(approx(rt.frameRect().w, 1512.0, 0.01) && approx(rt.backingScale(), 2.0, 0.01), "host display bridge");

    // SurfaceMode checks
    const panel_mode = SurfaceMode{ .FloatingPanel = FloatingPanelSpec{ start_hidden: true, focus: PanelFocus.Activating, min_w_pt: 320.0, min_h_pt: 240.0 } };
    assertTrue(panel_mode.startsHidden(), "panel startsHidden");
    assertTrue(approx(panel_mode.minSizePt().w, 320.0, 0.01), "panel min width");
    const headless_1x = SurfaceMode.headless(BackingScale.Scale1x);
    assertTrue(!headless_1x.startsHidden() && headless_1x.openBits() != 0, "headless 1x openBits");

    // LiveBox & LiveBoxTracker
    assertTrue(liveGroup(NodeKind.Stack), "Stack is live group");
    assertTrue(!liveGroup(NodeKind.Text), "Text is not live group");

    let decl = Decl.init(alloc, 16)?;
    defer decl.~init();
    let shown = Shown.init(alloc, 16)?;
    defer shown.~init();

    const root_id = key("live_root");
    const root_ix = decl.pushNode(root_id, NodeKind.Stack, BoxSpec.fixed(400.0, 300.0), NO_NODE, 0)?;
    decl.closeNode(root_ix);
    decl.live_boxes.push(LiveAt{ node: root_ix, slot: 0 })?;

    shown.id.push(root_id)?;
    shown.kind.push(NodeKind.Stack)?;
    shown.laid.push(Rect.init(10.0, 20.0, 400.0, 300.0))?;
    shown.presented.push(Rect.init(10.0, 20.0, 400.0, 300.0))?;
    shown.scales.push(1.0)?;
    shown.scales_y.push(1.0)?;
    const zero_r4: [4]f32 = [0.0, 0.0, 0.0, 0.0];
    shown.clip.push(Rect.zero())?;
    shown.clip_radii.push(zero_r4)?;
    shown.alpha.push(1.0)?;
    shown.state.push(0)?;
    shown.style.push(Style.plain())?;
    shown.exiting_from = 1;

    assertTrue(liveBindingsOkSlab(&decl, &shown), "liveBindingsOkSlab accepts plain Stack");

    let fb = FrameBuffers.init(alloc)?;
    defer fb.~init();
    fb.quads.push(quad(Rect.init(10.0, 20.0, 400.0, 300.0), Rect.zero(), QUAD_RECT, 0, 0.0, 0.0, Color.fromRgb(0x222222, 1.0), Color.clear(), 0.0, 0.0, 0.0, 1.0))?;
    recordLiveFromShown(*fb, LiveAt{ node: root_ix, slot: 0 }, &shown)?;
    fb.live_valid = true;

    let tracker = LiveBoxTracker.init(alloc);
    defer tracker.~init();
    assertTrue(tracker.syncFromShown(&decl, &shown)?, "tracker syncFromShown");
    tracker.setSlot(0, LiveBox{ fill: Color.fromRgb(0x3366FF, 1.0), rect: Rect.init(5.0, 5.0, 200.0, 150.0) })?;
    assertTrue(tracker.applyTo(*fb), "applyLive succeeds with valid subrect");
    assertTrue(approx(fb.quads.buf[0].rect[0], 15.0, 0.01) && approx(fb.quads.buf[0].rect[2], 200.0, 0.01), "live quad offset applied");

    // Out-of-bounds subrect rejects without retiring table (retryable)
    tracker.setSlot(0, LiveBox{ fill: Color.fromRgb(0xFF0000, 1.0), rect: Rect.init(350.0, 0.0, 100.0, 100.0) })?;
    assertTrue(!tracker.applyTo(*fb) && fb.isLiveValid(), "bad sample rejected but table stays live");

    // Tampering with quad directly retires table
    fb.quads.buf[0].rect[0] = 999.0;
    tracker.setSlot(0, LiveBox{ fill: Color.fromRgb(0x00FF00, 1.0), rect: null })?;
    assertTrue(!tracker.applyTo(*fb) && !fb.isLiveValid() && tracker.retire_count == 1, "tampered quad retires live table");

    // SurfaceRegistry & resolveTris
    decl.surfaces.push(SurfaceAt{ node: root_ix, slot_id: 42 })?;
    let sreg = SurfaceRegistry.init(alloc);
    defer sreg.~init();
    assertTrue(sreg.commit(&decl, *shown)?, "initial surface commit marks dirty");
    assertTrue(sreg.visibleCount() == 1 && sreg.surface(42) != null, "surface slot 42 visible");
    assertTrue(!sreg.commit(&decl, *shown)?, "unchanged surface commit is clean");
    shown.presented.buf[0].x += 0.5;
    assertTrue(sreg.commit(&decl, *shown)?, "moved surface > 0.001pt marks dirty");

    // Triangles: add an overlay and base triangle out of node order
    const child_id = key("tri_child");
    const child_ix = decl.pushNode(child_id, NodeKind.Spacer, BoxSpec.fixed(100.0, 100.0), root_ix, 0)?;
    decl.closeNode(child_ix);
    shown.id.push(child_id)?;
    shown.kind.push(NodeKind.Spacer)?;
    shown.laid.push(Rect.init(0.0, 0.0, 100.0, 100.0))?;
    shown.presented.push(Rect.init(0.0, 0.0, 100.0, 100.0))?;
    shown.scales.push(1.0)?;
    shown.scales_y.push(1.0)?;
    shown.clip.push(Rect.zero())?;
    shown.clip_radii.push(zero_r4)?;
    shown.alpha.push(1.0)?;
    shown.state.push(0)?;
    shown.style.push(Style.plain().withOverlay(true))?;
    shown.exiting_from = 2;

    const t_child = triSolid(0.0, 0.0, 20.0, 0.0, 10.0, 20.0, Color.fromRgb(0xFFFFFF, 1.0), 1.0, NO_CLIP, 0);
    const t_root = triSolid(0.0, 0.0, 30.0, 0.0, 15.0, 30.0, Color.fromRgb(0xFF0000, 1.0), 1.0, NO_CLIP, 0);
    decl.tris.push(TriAt{ node: child_ix, tri: t_child, clip: Rect.zero() })?;
    decl.tris.push(TriAt{ node: root_ix, tri: t_root, clip: Rect.zero() })?;
    resolveTris(&decl, *shown)?;
    assertTrue(shown.tris.len == 2, "resolved 2 triangles");
    assertTrue(shown.tri_nodes.buf[0] == root_ix && shown.tri_nodes.buf[1] == child_ix, "base sorted before overlay");
}

// ============================================================================
// 3. Reserve Frame Budget, Pre-Reserved Slabs & Sidecar Trimming
// ============================================================================

fn testReserveBudgetAndTrim(alloc: std.mem.Allocator)! {
    assertTrue(nextPow2From(16, 17) == 32, "nextPow2From(16, 17) == 32");
    assertTrue(nextPow2From(64, 10) == 64, "nextPow2From respects floor");

    let primary = Decl.init(alloc, 8)?;
    defer primary.~init();
    let other = Decl.init(alloc, 8)?;
    defer other.~init();
    let laid = Laid.init(alloc, 8)?;
    defer laid.~init();
    let shown = Shown.init(alloc, 8)?;
    defer shown.~init();
    let prev = Shown.init(alloc, 8)?;
    defer prev.~init();
    let sizes = SizeInputs.init(alloc, 8)?;
    defer sizes.~init();
    let tracks = Tracks.init(alloc, 8)?;
    defer tracks.~init();

    reserveDecl(*primary, 64)?;
    reserveDecl(*other, 64)?;
    reserveLaid(*laid, 64)?;
    reserveSizes(*sizes, 64)?;
    reserveShown(*shown, 64)?;
    reserveShown(*prev, 64)?;
    reserveTracks(alloc, *tracks, 64)?;

    let scaps = WindowSidecarCaps.forCap(64);
    let budget = FrameBudget.standard();

    // Push 100 triangles to trigger geometric growth to 128
    const tri = triSolid(0.0, 0.0, 10.0, 0.0, 5.0, 10.0, Color.fromRgb(0xABCDEF, 1.0), 1.0, NO_CLIP, 0);
    let i: usize = 0;
    while (i < 100) : (i += 1) {
        primary.tris.push(TriAt{ node: 0, tri: tri, clip: Rect.zero() })?;
    }
    assertTrue(declClipBound(&primary) > 0, "declClipBound > 0");
    assertTrue(declFadeNeed(&primary).isZero(), "declFadeNeed zero without fade_exit");

    const grew1 = ensureSidecars(*primary, *other, *shown, *prev, *scaps)?;
    assertTrue(grew1 && scaps.tris == 128, "sidecars grew geometrically to 128");
    assertTrue(budget.noteFrame(64, tracks.items.len, scaps, grew1), "within standard budget");

    // Warm frame allocates nothing
    const grew2 = ensureSidecars(*primary, *other, *shown, *prev, *scaps)?;
    assertTrue(!grew2, "warm frame does not grow sidecars");
    assertTrue(budget.noteFrame(64, tracks.items.len, scaps, grew2), "warm frame tracked");
    assertTrue(budget.warm_frames == 1 && budget.growth_events == 1, "budget telemetry");

    // Track capacity ensure + trim
    * = ensureTrackCapacity(alloc, *tracks, &primary, &prev, FrameKind.rebuild(Cause.Msg))?;
    trimTracks(alloc, *tracks, true)?;

    // Clear triangles and trim sidecars back to 0
    primary.tris.clearRetainingCapacity();
    trimSidecars(alloc, *primary, *other, false, *shown, *prev, 64, *scaps)?;
    budget.noteTrim();
    assertTrue(scaps.tris == 0 && budget.trim_events == 1, "trimSidecars released spare tris");

    // Access & Routing pre-reserved slabs
    let acc_slab = AccessReserveSlab.init(alloc, 32)?;
    defer acc_slab.~init();
    acc_slab.reserve(alloc, 128)?;
    let rt_slab = RoutingReserveSlab.init(alloc, 32)?;
    defer rt_slab.~init();
    rt_slab.reserve(alloc, 128)?;
    rt_slab.clear();
}

// ============================================================================
// 4. WindowCore, Wire Codec, Input State Machine & RouteDriver
// ============================================================================

fn testWindowCoreAndInputMachine(alloc: std.mem.Allocator)! {
    // Wire codec roundtrips
    const m = Mods{ cmd: true, shift: true, opt: false, ctrl: false };
    assertTrue(macMods(macModBits(m)).cmd && macMods(macModBits(m)).shift, "macMods roundtrip");
    assertTrue(buttonFromMods(packButtonMods(m, Button.Right)) == Button.Right, "buttonFromMods Right");
    assertTrue(macKey(HOST_KEY_F5).kind == KeyKind.FnKey && macKey(HOST_KEY_F5).code == 5, "macKey F5");
    assertTrue(macKey(HOST_KEY_UP).kind == KeyKind.Up, "macKey Up");

    const wmods = packWheelMods(m, ScrollPhase.Changed, ScrollPhase.Began, true);
    assertTrue(wheelPhase(wmods) == ScrollPhase.Changed, "wheelPhase Changed");
    assertTrue(wheelMomentumPhase(wmods) == ScrollPhase.Began, "wheelMomentumPhase Began");
    assertTrue(wheelPrecise(wmods), "wheelPrecise true");

    const a11y_id = key("btn_ok");
    const a11y_ev = packA11yEvent(A11Y_ACT_PRESS, a11y_id, 1000);
    assertTrue(a11yEventId(a11y_ev).eql(a11y_id), "a11yEventId 64-bit roundtrip");
    assertTrue(evNeedsRoutes(a11y_ev), "EV_A11Y_ACTION needs routes");

    // Scroll sign negation: +a content right -> -dx viewport left; +b content down -> -dy viewport up
    const scroll_ev = HostEvent{ kind: EV_SCROLL, mods: packWheelMods(Mods{}, ScrollPhase.Changed, ScrollPhase.None, true), a: 32, b: -64, t_ns: 100 };
    const scroll_dec = decodeHostEvent(scroll_ev, 50.0, 60.0).?;
    assertTrue(approx(scroll_dec.dx, -2.0, 0.01) && approx(scroll_dec.dy, 4.0, 0.01), "scroll sign negation");

    // Full WindowInputMachine transitions
    let core = WindowCore.init(alloc, ThemeKind.Dark)?;
    defer core.~init();
    const btn_id = key("primary_btn");
    const drag_id = key("slider_knob");

    // 1) Hover + Single Click + Double Click
    const tr_mv = core.feedEvent(HostEvent{ kind: EV_MOVE, mods: 0, a: 1600, b: 800, t_ns: 10_000_000 }, btn_id, "", true)?;
    assertTrue(tr_mv.hover_changed && core.input.hovered.eql(btn_id), "hover enter");

    const down1 = HostEvent{ kind: EV_DOWN, mods: packButtonMods(Mods{}, Button.Left), a: 1600, b: 800, t_ns: 20_000_000 };
    const up1 = HostEvent{ kind: EV_UP, mods: packButtonMods(Mods{}, Button.Left), a: 1600, b: 800, t_ns: 30_000_000 };
    const tr_d1 = core.feedEvent(down1, btn_id, "", true)?;
    assertTrue(tr_d1.click_count == 1 && tr_d1.focus_changed && tr_d1.capture_changed, "press 1 focuses & captures");
    const tr_u1 = core.feedEvent(up1, btn_id, "", true)?;
    assertTrue(tr_u1.click_fired && tr_u1.click_count == 1 && tr_u1.click_target.eql(btn_id), "single click fires");

    // Second click within 500ms -> double-click!
    const down2 = HostEvent{ kind: EV_DOWN, mods: packButtonMods(Mods{}, Button.Left), a: 1616, b: 800, t_ns: 150_000_000 };
    const up2 = HostEvent{ kind: EV_UP, mods: packButtonMods(Mods{}, Button.Left), a: 1616, b: 800, t_ns: 180_000_000 };
    * = core.feedEvent(down2, btn_id, "", true)?;
    const tr_u2 = core.feedEvent(up2, btn_id, "", true)?;
    assertTrue(tr_u2.click_fired && tr_u2.click_count == 2, "double-click fires with click_count == 2");

    // 2) Drag gesture threshold -> Start -> Move -> End
    * = core.feedEvent(HostEvent{ kind: EV_DOWN, mods: packButtonMods(Mods{}, Button.Left), a: 160, b: 160, t_ns: 900_000_000 }, drag_id, "", true)?;
    const tr_drag1 = core.feedEvent(HostEvent{ kind: EV_MOVE, mods: 0, a: 320, b: 160, t_ns: 910_000_000 }, drag_id, "", true)?;
    assertTrue(tr_drag1.has_drag && tr_drag1.drag_event.kind == DragKind.Start, "drag Start after exceeding 4pt threshold");
    const tr_drag2 = core.feedEvent(HostEvent{ kind: EV_MOVE, mods: 0, a: 480, b: 160, t_ns: 920_000_000 }, drag_id, "", true)?;
    assertTrue(tr_drag2.has_drag && tr_drag2.drag_event.kind == DragKind.Move && approx(tr_drag2.drag_event.dx, 10.0, 0.01), "drag Move delta 10pt");
    const tr_drag3 = core.feedEvent(HostEvent{ kind: EV_UP, mods: packButtonMods(Mods{}, Button.Left), a: 480, b: 160, t_ns: 930_000_000 }, drag_id, "", true)?;
    assertTrue(tr_drag3.has_drag && tr_drag3.drag_event.kind == DragKind.End && !tr_drag3.click_fired, "drag End suppresses click");

    // 3) Focus save/restore on EV_BLUR / EV_FOCUS
    assertTrue(core.input.focused.eql(drag_id), "drag_id is focused before blur");
    const tr_blur = core.feedEvent(HostEvent{ kind: EV_BLUR, mods: 0, a: 0, b: 0, t_ns: 940_000_000 }, NO_KEY, "", true)?;
    assertTrue(tr_blur.focus_changed && core.input.focused.isNone() && !core.info.focused, "blur clears focus");
    const tr_foc = core.feedEvent(HostEvent{ kind: EV_FOCUS, mods: 0, a: 0, b: 0, t_ns: 950_000_000 }, NO_KEY, "", true)?;
    assertTrue(tr_foc.focus_changed && core.input.focused.eql(drag_id) && core.info.focused, "focus restores saved focus");

    // 4) IME Preedit -> Composed Commit
    const tr_pre = core.feedEvent(HostEvent{ kind: EV_PREEDIT, mods: 6, a: 0, b: 6, t_ns: 960_000_000 }, NO_KEY, "nihao", true)?;
    assertTrue(tr_pre.ime_preedit_changed && core.input.ime_composing && std.mem.eql(u8, core.input.imePreeditSlice(), "nihao"), "IME preedit active");
    const tr_com = core.feedEvent(HostEvent{ kind: EV_COMMIT, mods: COMMIT_COMPOSED, a: 6, b: 0, t_ns: 970_000_000 }, NO_KEY, "你好", true)?;
    assertTrue(tr_com.ime_committed && tr_com.ime_composed && !core.input.ime_composing, "IME composed commit clears preedit");
    assertTrue(std.mem.eql(u8, core.input.imeLastCommitSlice(), "你好"), "IME commit text stored");

    // 5) Horizontal scroll (native dx + Shift+vertical wheel translation)
    const tr_h1 = core.feedEvent(HostEvent{ kind: EV_SCROLL, mods: packWheelMods(Mods{}, ScrollPhase.Changed, ScrollPhase.None, true), a: -80, b: 0, t_ns: 980_000_000 }, NO_KEY, "", true)?;
    assertTrue(tr_h1.scroll_fired && approx(tr_h1.scroll_dx, 5.0, 0.01) && approx(tr_h1.scroll_dy, 0.0, 0.01), "native horizontal scroll");
    const tr_h2 = core.feedEvent(HostEvent{ kind: EV_SCROLL, mods: packWheelMods(Mods{ shift: true }, ScrollPhase.None, ScrollPhase.None, false), a: 0, b: -160, t_ns: 990_000_000 }, NO_KEY, "", true)?;
    assertTrue(tr_h2.scroll_fired && approx(tr_h2.scroll_dx, 10.0, 0.01) && approx(tr_h2.scroll_dy, 0.0, 0.01), "Shift+vertical translates to horizontal scroll");

    // 6) Hotkeys
    assertTrue(core.input.registerHotkey(7, 'k', Mods{ cmd: true })?, "register local hotkey");
    const tr_hk = core.feedEvent(HostEvent{ kind: EV_KEY, mods: 1, a: 'k', b: 40, t_ns: 1_000_000_000 }, NO_KEY, "", true)?;
    assertTrue(tr_hk.hotkey_fired && tr_hk.hotkey_id == 7, "local hotkey matched");

    // 7) Moving TextRun auto-loosening & Ghost Image scrub
    core.fb.runs.push(textRun(Rect.init(10.0, 10.0, 80.0, 20.0), Rect.zero(), 0, 5, 13.0, 0, 0, 255, 255, 255, 255))?;
    core.runs_fresh = true;
    core.syncMovingRunLoose(true)?;
    assertTrue(core.fb.runs.buf[0].loose == 0.0, "first frame stationary loose == 0");
    core.fb.runs.buf[0].rect[0] = 14.5;
    core.runs_fresh = true;
    core.syncMovingRunLoose(true)?;
    assertTrue(core.fb.runs.buf[0].loose == 1.0, "moving run stamped loose == 1.0");
    core.restoreAutoLoose();
    assertTrue(core.fb.runs.buf[0].loose == 0.0, "restoreAutoLoose resets to 0.0");

    // RouteDriver backward tick & clipboard deferral
    let rdrv = RouteDriver.idle();
    let clk: u64 = 500;
    const back_tick = HostEvent{ kind: EV_TICK, mods: 0, a: 0, b: 0, t_ns: 400 };
    assertTrue(!rdrv.beginDispatch(back_tick, clk, true, decodeHostEvent(back_tick, 0.0, 0.0), false), "backward EV_TICK dropped");
    const copy_ev = HostEvent{ kind: EV_KEY, mods: 1, a: 'c', b: 0, t_ns: 600 };
    assertTrue(rdrv.beginDispatch(copy_ev, clk, true, decodeHostEvent(copy_ev, 0.0, 0.0), false), "Cmd+C dispatched");
    assertTrue(rdrv.host_clip == .Deferred, "Cmd+C defers host clipboard");
}

// ============================================================================
// 5. WindowShell Lifecycle (`FakeHost`, `VTableHost`, `FdWake`, `LiveRelayoutPool`)
// ============================================================================

fn vtableOpenStub(w: u64, h: u64, title: []const u8, flags: u64): u64 {
    * = w; * = h; * = title; * = flags;
    return 77;
}

fn vtableCloseStub(handle: u64): u64 {
    return if (handle == 77) 0 else 1;
}

fn vtablePresentStub(
    handle: u64, q: []const QuadInst, t: []const TriInst, ic: []const IconRun,
    r: []const TextRun, txt: []const u8, st: []const StrokeInst,
    im: []const ImageInst, cl: []const ClipRect, fl: u64, sw: u64,
): u64 {
    * = handle; * = q; * = t; * = ic; * = r; * = txt; * = st; * = im; * = cl; * = fl; * = sw;
    return 123;
}

fn testWindowShellLifecycle(alloc: std.mem.Allocator)! {
    let host = FakeHost.init(alloc);
    defer host.~init();

    const mode = SurfaceMode{ .Standard = StandardSurfaceSpec{ min_w_pt: 400.0, min_h_pt: 300.0 } };
    let sh = WindowShell.open(alloc, *host, 300.0, 200.0, "CapWindow", ThemeKind.Dark, mode)?;
    defer * = sh.close(*host);

    assertTrue(sh.isOpen() && sh.hostHandle() == 1, "opened with handle 1");
    assertTrue(clampOpenDim(300.0, 400.0) == 400, "clampOpenDim enforces min_pt");
    assertTrue(sh.setTitle(*host, "CapWindow Updated"), "setTitle");
    assertTrue(sh.setTheme(*host, ThemeKind.Light), "setTheme Light");
    assertTrue(sh.setWindowLevel(*host, WindowLevel.Floating), "setWindowLevel");
    sh.setLogicalSize(*host, 900, 650);
    assertTrue(sh.setCursor(*host, PointerCursor.Pointer), "setCursor Pointer");
    assertTrue(sh.setCursor(*host, PointerCursor.Pointer), "setCursor deduped");
    assertTrue(host.slots.buf[0].shell.cursor_changes == 1, "cursor changed exactly once");

    // Fonts, measurement, images, external textures, glass, shaders, clipboard, a11y, overlay hits
    assertTrue(sh.font(*host, 16, "Inter", 4), "register user font");
    assertTrue(sh.fontFeatures(*host, 16, "liga,calt"), "fontFeatures ok");
    assertTrue(!sh.fontFeatures(*host, 10, "liga"), "reserved face slot 10 rejected");
    assertTrue(sh.measureBytes(*host, "hello", 14.0, 0, "") > 0.0, "measureBytes > 0");

    const px: [16]u8 = [255; 16];
    const img_id = sh.uploadImage(*host, px[0..16], 2, 2)?;
    assertTrue(!img_id.isNone(), "uploadImage allocated id");
    sh.releaseImage(*host, img_id);

    const ext_slot = ExternalSlot.init(1).?;
    assertTrue(sh.uploadExternal(*host, ext_slot, px[0..16], 2, 2, PixelOrder.Rgba8), "uploadExternal slot 1");
    sh.clearExternal(*host, ext_slot);

    assertTrue(sh.setGlass(*host, GlassKnobs.off()), "setGlass");
    assertTrue(sh.setUiScale(*host, 1250) && approx(sh.uiScale(*host), 1.25, 0.01), "setUiScale 1.25x");
    assertTrue(sh.registerHotkey(*host, 99, 'p', Mods{ cmd: true })?, "registerHotkey");
    assertTrue(sh.unregisterHotkey(*host, 99), "unregisterHotkey");
    assertTrue(sh.setPanelOrigin(*host, 200.0, 150.0), "setPanelOrigin in bounds");
    const orig = sh.panelOrigin(*host).?;
    assertTrue(approx(orig.x, 200.0, 0.01) && approx(orig.y, 150.0, 0.01), "panelOrigin readback");
    assertTrue(!sh.setPanelOrigin(*host, 99999.0, 99999.0), "off-screen panel origin rejected");

    assertTrue(sh.reloadShaders(*host, "fragment float4 fs() { return 0; }"), "reloadShaders");
    let diag: [64]u8 = [0; 64];
    const sstat = sh.shaderReloadStatus(*host, diag[0..64]);
    assertTrue(sstat.gen == 1 && sstat.state == 2 && sstat.msg_len == 2, "shaderReloadStatus decoded");

    assertTrue(sh.clipboardWrite(*host, "cp-window-clip"), "clipboardWrite");
    let cbuf: [64]u8 = [0; 64];
    const cn = sh.clipboardRead(*host, cbuf[0..64]);
    assertTrue(cn == 14 && std.mem.eql(u8, cbuf[0..14], "cp-window-clip"), "clipboardRead roundtrip");

    // Stage A11y + Overlay hits + Flush
    let a11y = A11yUpdate.init(alloc);
    defer a11y.~init();
    a11y.nodes.push(A11yNode{ id: 1, x: 0.0, y: 0.0, w: 100.0, h: 40.0 })?;
    assertTrue(sh.pushA11y(*host, &a11y)?, "pushA11y");
    assertTrue(sh.a11yAnnounceBytes(*host, "Ready", true), "a11yAnnounceBytes");

    const hits: [3]Hit = [
        Hit{ at: Rect.init(0.0, 0.0, 400.0, 300.0), overlay: true, blocks: true },
        Hit{ at: Rect.init(10.0, 10.0, 50.0, 20.0), overlay: true, blocks: false }, // covered by backdrop
        Hit{ at: Rect.init(500.0, 10.0, 80.0, 30.0), overlay: true, blocks: false }, // outside backdrop
    ];
    sh.stageOverlayHits(true, hits[0..3])?;
    assertTrue(sh.overlay_hits_blocking == 1 && sh.overlay_hits.len == 2, "overlay hits deduped covered child");

    // Present onscreen & offscreen
    const no_surf: [0]SurfacePlacement = [];
    sh.core.markEncoded(no_surf[0..0], FrameKind.Paint)?;
    const us_off = presentWindowOffscreen(*sh, *host, "", FrameKind.Paint, false)?;
    assertTrue(us_off == 250 && sh.hasPendingSubmit() && !sh.hasPendingOffscreen(), "offscreen leaves onscreen pending");
    const us_on = presentWindow(*sh, *host, "", FrameKind.Paint, true, false)?;
    assertTrue(us_on == 250 && !sh.hasPendingSubmit() && sh.overlay_hits_synced, "onscreen flushes pending & overlay hits");

    // FdWake & LiveRelayoutPool
    let fw = sh.watchFd(*host, 5, 0).?;
    assertTrue(fw.isValid() && fw.rearm(*host), "FdWake valid & rearm");
    fw.close(*host);
    assertTrue(!fw.isValid(), "FdWake closed");

    let pool = LiveRelayoutPool.init(alloc);
    defer pool.~init();
    assertTrue(pool.park(LiveRelayoutSlot{ host_handle: sh.hostHandle(), vw: 900.0, vh: 650.0 })?, "pool park");
    assertTrue(pool.dispatchModal(sh.hostHandle(), HostEvent{ kind: EV_RESIZE, mods: 0, a: 16000, b: 12000, t_ns: 5000 }), "modal resize dispatched");
    const unparked = pool.unparkLast().?;
    assertTrue(approx(unparked.vw, 1000.0, 0.01) && approx(unparked.vh, 750.0, 0.01) && unparked.handled_resizes == 1, "modal resize updated vw/vh");
    pool.close();

    // Detach -> Adopt -> Wrong-Thread Close rejection -> Retry Close
    const raw_h = sh.detach();
    assertTrue(raw_h == 1 && !sh.isOpen(), "detach returned handle 1");
    let adopted = WindowShell.adopt(alloc, *host, raw_h, ThemeKind.Dark, mode)?;
    assertTrue(adopted.isOpen() && adopted.hostHandle() == 1, "adopt succeeded");
    host.reject_close_wrong_thread = true;
    assertTrue(!adopted.close(*host) && adopted.isOpen(), "CLOSE_WRONG_THREAD keeps window intact");
    host.reject_close_wrong_thread = false;
    assertTrue(adopted.close(*host) && !adopted.isOpen(), "retry close succeeds");

    // VTableHost plug-in smoke test (proving @cap/ui-host dynamic plug-in works seamlessly)
    let vt = WindowHostVTable.noop();
    vt.open_fn = vtableOpenStub;
    vt.close_fn = vtableCloseStub;
    vt.present_frame_fn = vtablePresentStub;
    assertTrue(vt.isWired(), "VTableHost wired");
    let vhost = VTableHost.init(vt);
    let vsh = WindowShell.open(alloc, *vhost, 640.0, 480.0, "NativeVTable", ThemeKind.Dark, SurfaceMode.standard())?;
    assertTrue(vsh.isOpen() && vsh.hostHandle() == 77, "VTableHost open returned 77");
    const vus = vsh.flush(*vhost, "", FrameKind.Paint, false)?;
    assertTrue(vus == 123, "VTableHost present_frame invoked");
    assertTrue(vsh.close(*vhost) && !vsh.isOpen(), "VTableHost close succeeded");
}

// ============================================================================
// 6. WindowRunner (`every` / `at` / `frame` Wakeups & `runSimple`)
// ============================================================================

struct RunnerAppState {
    draws: u64 = 0,
    events: u64 = 0,
    every_fires: u64 = 0,
    at_fires: u64 = 0,
    frame_fires: u64 = 0,
    saw_ime_commit: bool = false,
}

fn appDraw(st: *RunnerAppState, sh: *WindowShell, now_ns: u64): RunnerDrawOutcome {
    * = sh; * = now_ns;
    st.draws += 1;
    return RunnerDrawOutcome{ kind: FrameKind.Paint, animating: st.draws <= 2, surfaces_changed: false };
}

fn appEvent(st: *RunnerAppState, sh: *WindowShell, ev: HostEvent, tr: WindowInputTransition) {
    * = ev;
    st.events += 1;
    if (tr.ime_committed && std.mem.eql(u8, sh.core.input.imeLastCommitSlice(), "ok")) {
        st.saw_ime_commit = true;
    }
}

fn appWakeup(st: *RunnerAppState, sh: *WindowShell, wev: WakeupEvent) {
    * = sh;
    switch (wev.kind) {
        .Every => st.every_fires += 1,
        .At => st.at_fires += 1,
        .Frame => st.frame_fires += 1,
    }
}

fn testWindowRunnerAndWakeups(alloc: std.mem.Allocator)! {
    // Direct WakeupScheduler unit test
    let sched = WakeupScheduler.init(alloc);
    defer sched.~init();
    const id_every = sched.scheduleEvery(20 * NS_PER_MS, 0)?;
    const id_at = sched.scheduleAt(35 * NS_PER_MS, 0)?;
    const id_frame = sched.requestFrame();
    assertTrue(sched.activeCount() == 3 && sched.wantsFrame(), "3 active wakeups");
    assertTrue(sched.nextWaitMs(0, 100, false) == 0, "frame wakeup => 0ms wait");

    let out = ManagedVec<WakeupEvent>.init(alloc);
    defer out.~init();
    const n1 = sched.collectDue(20 * NS_PER_MS, 1, *out)?;
    assertTrue(n1 == 2, "frame + first every fire at 20ms");
    assertTrue(!sched.wantsFrame(), "frame wakeup disarmed after firing");
    assertTrue(sched.nextWaitMs(20 * NS_PER_MS, 100, false) == 15, "next wait is 15ms until 35ms at-wakeup");

    out.clearRetainingCapacity();
    const n2 = sched.collectDue(40 * NS_PER_MS, 2, *out)?;
    assertTrue(n2 == 2, "at (35ms) + second every (40ms) fire at 40ms");
    assertTrue(sched.cancel(id_every), "cancel every wakeup");
    assertTrue(!sched.cancel(id_at), "at already disarmed");
    * = id_frame;

    // Full WindowRunner loop on FakeHost
    let host = FakeHost.init(alloc);
    defer host.~init();
    let sh = WindowShell.open(alloc, *host, 800.0, 600.0, "RunnerWin", ThemeKind.Dark, SurfaceMode.standard())?;
    defer * = sh.close(*host);

    * = host.setFakeImeCommit(sh.hostHandle(), "ok");
    * = host.enqueueHostEvent(sh.hostHandle(), HostEvent{ kind: EV_RESIZE, mods: 0, a: 12800, b: 9600, t_ns: 10 * NS_PER_MS });
    * = host.enqueueHostEvent(sh.hostHandle(), HostEvent{ kind: EV_COMMIT, mods: COMMIT_COMPOSED, a: 2, b: 0, t_ns: 12 * NS_PER_MS });

    let runner = WindowRunner.init(alloc, 16);
    defer runner.~init();
    runner.max_iterations = 5;
    runner.step_clock_ns = 16 * NS_PER_MS;
    * = runner.every(20 * NS_PER_MS)?;
    * = runner.at(30 * NS_PER_MS)?;
    * = runner.frame();

    let app = RunnerAppState{};
    const stats = runner.run(*sh, *host, *app, appDraw, appEvent, appWakeup)?;
    assertTrue(stats.exit_code == 0, "runner exit_code 0");
    assertTrue(stats.iterations == 5 && stats.frames_presented >= 5, "5 runner iterations presented");
    assertTrue(stats.resizes_handled == 1 && app.events == 2 && app.saw_ime_commit, "resize & IME commit routed");
    assertTrue(app.frame_fires == 1 && app.at_fires == 1 && app.every_fires >= 2, "frame, at, and every wakeups fired");

    // runSimple success & failure
    let app2 = RunnerAppState{};
    const rc_ok = runSimple(alloc, *host, "SimpleWin", 640.0, 480.0, 2, *app2, appDraw, appEvent, appWakeup)?;
    assertTrue(rc_ok == 0 && app2.draws == 2, "runSimple succeeded with 2 draws");

    host.fail_open = true;
    const rc_fail = runSimple(alloc, *host, "FailWin", 640.0, 480.0, 2, *app2, appDraw, appEvent, appWakeup)?;
    assertTrue(rc_fail == 2, "runSimple returns 2 when open fails");
}

pub fn main()! {
    let dba = std.heap.DebugAllocator(.{}).init;
    defer {
        const leak_status = dba.deinit();
        if (leak_status == .leak) {
            @panic("MEMORY LEAK DETECTED in testCapUiWindow");
        }
    }
    const alloc = dba.allocator();

    testWindowCaps(alloc)?;
    testDisplaySurfaceAndLiveBox(alloc)?;
    testReserveBudgetAndTrim(alloc)?;
    testWindowCoreAndInputMachine(alloc)?;
    testWindowShellLifecycle(alloc)?;
    testWindowRunnerAndWakeups(alloc)?;

    std.debug.print("ALL testCapUiWindow TESTS PASSED (0 leaks)\n", .{});
}
