// Comprehensive verification suite for `@cap/ui` Phase 2 Track 2-3:
// Event Routing, Resident Authority & Membership Reconciliation, Ephemera (Hover/Press/Focus/
// Caret/IME Preedit/Popup & Menu Dismissal Stack), Two-Axis Rubber-Band & Android EdgeEffect
// Overscroll Physics (reusing `@cap/motion` springs), Phase 3 Commit & Clipped/Overlay Hit
// Projection, and Unified Pointer / Wheel / Key / IME Event Routing.
// Runs under `std.heap.DebugAllocator` enforcing ZERO memory leaks.

import std from "std";
import { ManagedVec } from "cap:col";
import {
    Color, CornerRadii, Id, NO_KEY, NO_NODE, Rect, absF32, key,
} from "../../packages/@cap/ui/src/gpu/abi.cp";
import {
    Align, BoxSpec, Insets, Overscroll, Sizing, Style, Transition,
} from "../../packages/@cap/ui/src/style.cp";
import {
    Cause, Decl, FOCUS, FrameKind, HOVER, KeyBind, Laid, NodeKind, OutlineText, PRESS,
    Projected, Shown, SlabFrame, TextMeasurer, Tracks, place,
} from "../../packages/@cap/ui/src/slab/index.cp";
import {
    Button, FieldBinding, FieldKind, Input, InputFlag, InputMask, SceneInputKind,
} from "../../packages/@cap/ui/src/view/index.cp";
import { KeyIn, KeyKind, Mods, Selection as DocSelection } from "../../packages/@cap/ui/src/text/editCore.cp";
import { GlyphStop } from "../../packages/@cap/ui/src/field/textField.cp";
import { SNAP, SWIFT, Spring } from "../../packages/@cap/motion/src/index.cp";
import {
    Action, ActionSlotKind, AuthorityChange, AuthorityRegistry, Bindings, BindingsPool,
    DismissReason, DisplayedLatch, DragGrip, EDGE_STRETCH_SPRING, EdgeStretch, EditDelta,
    EditorTarget, Ephemera, InputGrip, InputTarget, Lane, Membership, Mount, OverscrollAxisPair,
    Owner, Pick, PointerState, PopupKind, PopupLayer, Presentation, ProjectionMode,
    RUBBER_BAND_SPRING, Region, RouteMeta, RouteOutcomeKind, RouteTable, Routing, Slot, Stamp,
    StretchOutset, StretchPair, StretchPhase, Submission, Target, activeModalRange, admit,
    applyAuthorityChange, clearFocusState, commit, dampStretch, dragGripLive, focusIsVisible,
    focusOccluded, inputOwnerLive, inputOwnerWants, lookup, lookupControl, matchConfirmedShortcut,
    modalBackdropCover, overscrollSpringPreset, pick, pickBelow, pickRightButtonBelow, project,
    projectControls, projectFrame, rectHolds, rectOk, refreshLiveImageStamps, releaseOccludedFocus,
    ringVisible, routeInput, stepDisplayedTabFocus, stretchFlingDistancePx, syncFocusShown,
    syncHoverEffects, syncHoverState,
} from "../../packages/@cap/ui/src/routing/index.cp";

fn assertTrue(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        @panic("testCapUiRouting assertion failed");
    }
}

fn approx(a: f32, b: f32, eps: f32): bool {
    return absF32(a - b) <= eps;
}

// ============================================================================
// 1. Authority Ownership, Hierarchy, Epochs, Tickets, Latch & Region Picking
// ============================================================================

fn testAuthorityAndPicking(alloc: std.mem.Allocator)! {
    let reg = AuthorityRegistry.init(alloc, 32, 16)?;
    defer reg.~init();

    const k_root = key("auth.root").bits;
    const k_child = key("auth.child").bits;
    const k_grand = key("auth.grand").bits;
    const k_other = key("auth.other").bits;

    const root_own = reg.attach(k_root, Mount{ window: 1, parent: null }, Action.Scope.toU32()) orelse @panic("attach root");
    assertTrue(reg.attach(k_root, Mount{ window: 1, parent: null }, Action.Scope.toU32()) == null, "duplicate attach rejected");
    const child_own = reg.attach(k_child, Mount{ window: 1, parent: root_own }, Action.Press.toU32()) orelse @panic("attach child");
    const grand_own = reg.attach(k_grand, Mount{ window: 1, parent: child_own }, Action.Field.toU32()) orelse @panic("attach grand");
    const other_own = reg.attach(k_other, Mount{ window: 1, parent: null }, Action.Press.toU32()) orelse @panic("attach other");

    // Cycle reparenting must be rejected
    assertTrue(!reg.moveOwner(root_own, Mount{ window: 1, parent: grand_own }), "cycle move rejected");

    // Inherited disablement rotates subtree epochs & disables descendants
    const grand_before = reg.right(k_grand) orelse @panic("right grand");
    assertTrue(grand_before.enabled, "grand initially enabled");
    assertTrue(reg.setEnabled(root_own, false), "disable root");
    const grand_disabled = reg.right(k_grand) orelse @panic("right grand disabled");
    assertTrue(!grand_disabled.enabled, "grand inherits disable");
    assertTrue(grand_disabled.target.epoch > grand_before.target.epoch, "disable rotates epoch");

    // Re-enable rotates epoch again, so stale target from before disable is never re-admitted
    assertTrue(reg.setEnabled(root_own, true), "re-enable root");
    const grand_reenabled = reg.right(k_grand) orelse @panic("right grand reenabled");
    assertTrue(grand_reenabled.enabled, "grand reenabled");
    assertTrue(grand_reenabled.target.epoch > grand_disabled.target.epoch, "reenable rotates epoch");
    assertTrue(admit(&reg, Pick{ stamp: Stamp{ window: 1, rev: 1 }, target: grand_before.target }) == null, "stale epoch denied");
    assertTrue(admit(&reg, Pick{ stamp: Stamp{ window: 1, rev: 1 }, target: grand_reenabled.target }) != null, "fresh epoch admitted");

    // Service tickets: supersede same slot, single consume
    const t1 = reg.start(child_own, Slot{ id: 7, schema_ver: 1 }) orelse @panic("start t1");
    const t2 = reg.start(child_own, Slot{ id: 7, schema_ver: 2 }) orelse @panic("start t2");
    assertTrue(!reg.consume(t1), "superseded ticket rejected");
    assertTrue(reg.consume(t2), "latest ticket consumed once");
    assertTrue(!reg.consume(t2), "double consume rejected");

    // Reparenting child under other_own rotates subtree epochs
    assertTrue(reg.moveOwner(child_own, Mount{ window: 1, parent: other_own }), "reparent child");
    const grand_moved = reg.right(k_grand) orelse @panic("right grand moved");
    assertTrue(grand_moved.target.epoch > grand_reenabled.target.epoch, "reparent rotates descendant epoch");

    // Triple-buffered DisplayedLatch + rounded/rotated/blocker Region picking
    let latch = DisplayedLatch.init(alloc, 1, 16, 16)?;
    defer latch.~init();
    let frame1 = RouteTable.init(alloc, 1, 8, 8)?;
    defer frame1.~init();
    frame1.stamp = Stamp{ window: 1, rev: 1 };

    const r_child = reg.right(k_child) orelse @panic("r_child");
    const r_other = reg.right(k_other) orelse @panic("r_other");

    // Base button (with rounded clip corner r=20)
    frame1.rows.push(Region{
        x: 0.0, y: 0.0, w: 100.0, h: 100.0, lane: Lane.Control, target: r_child.target,
        clip_x: 0.0, clip_y: 0.0, clip_w: 100.0, clip_h: 100.0,
        r_tl: 20.0, r_tr: 20.0, r_br: 20.0, r_bl: 20.0,
    })?;
    // Modal blocker covering x in [50, 100)
    frame1.rows.push(Region{ x: 50.0, y: 0.0, w: 50.0, h: 100.0, lane: Lane.Control, target: null })?;
    // Rotated 45-deg control on top centered at (150, 50)
    frame1.rows.push(Region{
        degrees: 45.0, pivot_x: 150.0, pivot_y: 50.0,
        x: 130.0, y: 30.0, w: 40.0, h: 40.0, lane: Lane.Control, target: r_other.target,
    })?;

    assertTrue(latch.prepare(*frame1), "latch prepare rev 1");
    const sub1 = Submission{ stamp: Stamp{ window: 1, rev: 1 }, device_gen: 0, fence: 1 };
    assertTrue(latch.submit(sub1), "latch submit rev 1");
    // Dropped frame must NOT publish
    assertTrue(latch.confirm(sub1, Presentation.Dropped), "latch drop rev 1");
    assertTrue(latch.visibleStamp().rev == 0, "dropped frame kept rev 0 visible");

    // Now publish rev 2
    frame1.stamp = Stamp{ window: 1, rev: 2 };
    frame1.rows.push(Region{
        x: 0.0, y: 0.0, w: 100.0, h: 100.0, lane: Lane.Control, target: r_child.target,
        clip_x: 0.0, clip_y: 0.0, clip_w: 100.0, clip_h: 100.0,
        r_tl: 20.0, r_tr: 20.0, r_br: 20.0, r_bl: 20.0,
    })?;
    frame1.rows.push(Region{ x: 50.0, y: 0.0, w: 50.0, h: 100.0, lane: Lane.Control, target: null })?;
    frame1.rows.push(Region{
        degrees: 45.0, pivot_x: 150.0, pivot_y: 50.0,
        x: 130.0, y: 30.0, w: 40.0, h: 40.0, lane: Lane.Control, target: r_other.target,
    })?;
    assertTrue(latch.prepare(*frame1), "latch prepare rev 2");
    const sub2 = Submission{ stamp: Stamp{ window: 1, rev: 2 }, device_gen: 0, fence: 2 };
    assertTrue(latch.submit(sub2), "latch submit rev 2");
    assertTrue(latch.confirm(sub2, Presentation.Displayed), "latch confirm rev 2");
    assertTrue(latch.visibleStamp().rev == 2, "rev 2 now visible");

    // Corner outside rounded arc (1, 1) with r=20 misses
    assertTrue(pick(&latch.visible, Lane.Control, 1.0, 1.0) == null, "rounded corner outside arc misses");
    // Inside unblocked half (25, 50) hits child
    const p_child = pick(&latch.visible, Lane.Control, 25.0, 50.0) orelse @panic("pick child");
    assertTrue(p_child.target.owner.eql(child_own), "unblocked point picks child");
    // Inside modal blocker (75, 50) stops search and returns null
    assertTrue(pick(&latch.visible, Lane.Control, 75.0, 50.0) == null, "blocker stops pick");
    // Rotated region center (150, 50) hits other_own; corner outside rotated square misses
    const p_rot = pick(&latch.visible, Lane.Control, 150.0, 50.0) orelse @panic("pick rotated");
    assertTrue(p_rot.target.owner.eql(other_own), "rotated center hits");
    assertTrue(pick(&latch.visible, Lane.Control, 131.0, 31.0) == null, "rotated corner outside diamond misses");

    // Retiring other_own removes child + grand in postorder
    assertTrue(reg.retire(other_own), "retire subtree");
    assertTrue(reg.right(k_other) == null && reg.right(k_child) == null && reg.right(k_grand) == null, "subtree retired");
    assertTrue(reg.right(k_root) != null, "root still alive");
}

// ============================================================================
// 2. Ephemera Stack, Click-Outside & Escape Dismissal, IME Preedit Reconcile
// ============================================================================

fn testEphemeraPopupsAndIme(alloc: std.mem.Allocator)! {
    let eph = Ephemera.init(alloc)?;
    defer eph.~init();

    const id_btn = key("trigger.btn");
    const id_field = key("editor.field");
    const id_menu = key("popup.menu");
    const id_sub = key("popup.submenu");
    const id_modal = key("popup.modal");

    assertTrue(eph.focusTo(id_btn), "focus trigger btn");
    assertTrue(eph.state(id_btn) == FOCUS, "state reports FOCUS");
    assertTrue(eph.hoverTo(id_btn) && eph.state(id_btn) == (FOCUS | HOVER), "state reports FOCUS|HOVER");

    // Push nested menus (menu + submenu), restoring trigger btn focus on dismissal
    assertTrue(eph.pushPopup(PopupLayer{
        id: id_menu, kind: PopupKind.Menu,
        bounds: Rect.init(100.0, 40.0, 160.0, 200.0),
        anchor_bounds: Rect.init(100.0, 10.0, 80.0, 30.0),
        modal: false, dismiss_on_escape: true, dismiss_on_outside: true,
    }), "push menu");
    * = eph.focusTo(id_menu);
    assertTrue(eph.pushPopup(PopupLayer{
        id: id_sub, kind: PopupKind.Popover,
        bounds: Rect.init(260.0, 80.0, 140.0, 120.0),
        modal: false, dismiss_on_escape: true, dismiss_on_outside: true,
    }), "push submenu");
    assertTrue(eph.popupCount() == 2, "2 popups stacked");

    // Escape dismisses ONLY top submenu and restores menu focus
    const esc1 = eph.dismissOnEscape();
    assertTrue(esc1.dismissed_count == 1 && esc1.reason == DismissReason.Escape && esc1.top_dismissed.eql(id_sub), "escape pops submenu");
    assertTrue(eph.popupCount() == 1 && eph.focus.eql(id_menu), "focus restored to menu");

    // Re-push submenu, then click INSIDE submenu -> does NOT dismiss
    assertTrue(eph.pushPopup(PopupLayer{
        id: id_sub, kind: PopupKind.Popover,
        bounds: Rect.init(260.0, 80.0, 140.0, 120.0),
        modal: false, dismiss_on_escape: true, dismiss_on_outside: true,
    }), "re-push submenu");
    const inside = eph.dismissOnOutsidePointer(300.0, 100.0);
    assertTrue(inside.dismissed_count == 0 && !inside.consumed_event, "click inside submenu keeps stack");

    // Click inside parent menu (outside submenu) -> dismisses ONLY submenu
    const mid = eph.dismissOnOutsidePointer(150.0, 100.0);
    assertTrue(mid.dismissed_count == 1 && mid.top_dismissed.eql(id_sub) && eph.popupCount() == 1, "click in parent menu pops submenu only");

    // Click completely outside -> dismisses parent menu & restores original trigger focus!
    const out = eph.dismissOnOutsidePointer(10.0, 10.0);
    assertTrue(out.dismissed_count == 1 && out.reason == DismissReason.OutsidePointer && eph.popupCount() == 0, "outside click dismisses menu");
    assertTrue(eph.focus.eql(id_btn), "original trigger focus restored");

    // Modal dialog blocks cascading outside dismissal past itself
    assertTrue(eph.pushPopup(PopupLayer{
        id: id_menu, kind: PopupKind.Menu, bounds: Rect.init(10.0, 10.0, 100.0, 100.0), modal: false,
    }), "push base menu");
    assertTrue(eph.pushPopup(PopupLayer{
        id: id_modal, kind: PopupKind.Dialog, bounds: Rect.init(200.0, 200.0, 300.0, 200.0), modal: true,
    }), "push modal dialog");
    assertTrue(eph.hasModalPopup(), "hasModalPopup true");
    const m_out = eph.dismissOnOutsidePointer(5.0, 5.0);
    assertTrue(m_out.dismissed_count == 1 && m_out.top_dismissed.eql(id_modal) && m_out.consumed_event, "modal dismiss stops cascade");
    assertTrue(eph.popupCount() == 1, "underlying menu preserved by modal barrier");
    assertTrue(eph.dismissAllPopups() == 1, "dismissAllPopups clears remaining");

    // IME preedit start, valid shift before preedit, and conflict cancellation
    * = eph.focusTo(id_field);
    const doc_v1 = "hello world";
    assertTrue(eph.beginPreedit(id_field, doc_v1, 1, DocSelection{ anchor: 6, caret: 6 }, "nihao", 5, 5)?, "beginPreedit ok");
    assertTrue(std.mem.eql(u8, eph.preeditText(), "nihao"), "preedit text stored");
    // External insert of 2 bytes at offset 0 shifts preedit span 6..6 -> 8..8
    const doc_v2 = ">>hello world";
    assertTrue(!eph.reconcilePreedit(id_field, doc_v2, 2, EditDelta{ rev: 2, at: 0, deleted_len: 0, inserted_len: 2 }), "shift before preedit preserves composition");
    const p_after = eph.preedit orelse @panic("preedit still active");
    assertTrue(p_after.start == 8 && p_after.end == 8 && p_after.doc_rev == 2, "preedit span remapped");
    // External edit crossing preedit cancels IME
    const doc_v3 = ">>hello!";
    assertTrue(eph.reconcilePreedit(id_field, doc_v3, 3, EditDelta{ rev: 3, at: 7, deleted_len: 6, inserted_len: 1 }), "crossing edit cancels preedit");
    assertTrue(eph.preedit == null && eph.cancel_ime, "cancel_ime flagged");
}

// ============================================================================
// 3. Overscroll Physics: Rubber-Band Drag & `@cap/motion` Spring Snap-Back (X & Y!)
// ============================================================================

fn testOverscrollTwoAxes(alloc: std.mem.Allocator)! {
    // 3a. Damp stretch curve & spline fling distance
    const d_pos = dampStretch(0.5);
    const d_neg = dampStretch(-0.5);
    assertTrue(d_pos > 0.01 && d_pos < 0.035, "dampStretch positive in range");
    assertTrue(approx(d_pos, -d_neg, 1e-6), "dampStretch odd symmetric");
    assertTrue(stretchFlingDistancePx(2.0, 2000.0) > stretchFlingDistancePx(2.0, 500.0), "fling distance grows with speed");

    // 3b. Direct EdgeStretch pull -> release -> `@cap/motion` closed-form spring recede -> Idle
    let edge = EdgeStretch.idle();
    const pull_res = edge.pullDistance(0.45, 600.0, 1_000_000_000);
    edge = pull_res.edge;
    assertTrue(edge.phase == StretchPhase.Pull && approx(edge.distance, 0.45, 1e-5), "edge pulled to 0.45");
    edge = edge.releaseEdge(1_000_000_000);
    assertTrue(edge.phase == StretchPhase.Recede && edge.isBusy(), "edge receding");
    const settle_est = edge.estimatedSettleSec();
    assertTrue(settle_est > 0.05 && settle_est < 2.0, "estimatedSettleSec reasonable");

    let prev_d = edge.distance;
    let t_ns: u64 = 1_000_000_000;
    let step_i: usize = 0;
    while (step_i < 80 && edge.isBusy()) : (step_i += 1) {
        t_ns += 16_000_000; // 16ms frames
        edge = edge.step(t_ns);
        assertTrue(edge.distance <= prev_d + 1e-5, "edge stretch monotonically recedes without opposite overshoot");
        prev_d = edge.distance;
    }
    assertTrue(!edge.isBusy() && edge.phase == StretchPhase.Idle && edge.distance == 0.0, "edge settled cleanly to Idle");

    // 3c. Ephemera two-axis rubber-band pan + `@cap/motion` spring snap-back (BOTH X and Y!)
    let eph = Ephemera.init(alloc)?;
    defer eph.~init();
    eph.pixel_scale = 2.0;
    const sc_id = key("scroll.canvas");
    const t0: u64 = 10_000_000_000;
    const spring = overscrollSpringPreset(false);

    // Drag past top (negative Y) AND past left (negative X) simultaneously!
    assertTrue(eph.pan(sc_id, -120.0, 500.0, 400.0, t0, spring), "Y overscroll pan past 0");
    assertTrue(eph.panX(sc_id, -90.0, 300.0, 400.0, t0, spring), "X overscroll pan past 0");
    const y0 = eph.scrollAt(sc_id, t0);
    const x0 = eph.scrollAtX(sc_id, t0);
    assertTrue(y0.x < -20.0 && y0.x > -120.0, "Y rubber-banded past 0");
    assertTrue(x0.x < -15.0 && x0.x > -90.0, "X rubber-banded past 0");
    assertTrue(eph.scrollBusy(t0), "both springs busy at t0");

    // Mid-flight snap-back moves back toward 0 on both axes
    const y_mid = eph.scrollAt(sc_id, t0 + 80_000_000);
    const x_mid = eph.scrollAtX(sc_id, t0 + 80_000_000);
    assertTrue(y_mid.x > y0.x && x_mid.x > x0.x, "X and Y snap-back springs pulling back to 0");

    // After settle window, both axes settle cleanly at 0.0
    const y_end = eph.scrollAt(sc_id, t0 + 2_000_000_000);
    const x_end = eph.scrollAtX(sc_id, t0 + 2_000_000_000);
    assertTrue(approx(y_end.x, 0.0, 1e-4) && approx(x_end.x, 0.0, 1e-4), "X and Y settled to 0");
    assertTrue(!eph.scrollBusy(t0 + 2_000_000_000), "springs no longer busy");

    // 3d. Ephemera two-axis Android stretch pull, relax, absorb, release, advanceStretches
    assertTrue(eph.setStretchOutset(sc_id, 20.0, 20.0), "setStretchOutset");
    assertTrue(eph.stretchPull(sc_id, -80.0, 400.0, t0), "pull vertical top stretch");
    assertTrue(eph.stretchXPull(sc_id, 60.0, 300.0, t0), "pull horizontal right stretch");
    assertTrue(eph.stretchAt(sc_id, t0) > 0.0, "vertical top stretch intensity > 0");
    assertTrue(eph.stretchXAt(sc_id, t0) < 0.0, "horizontal right stretch intensity < 0");

    // Opposite delta relaxes vertical top stretch partially
    const rx = eph.stretchRelax(sc_id, 30.0, 400.0, false, t0 + 5_000_000, true);
    assertTrue(rx.changed && rx.consumed > 0.0, "stretchRelax consumed opposing delta");

    // Release both axes & advance to settle
    assertTrue(eph.stretchReleaseAll(t0 + 10_000_000), "stretchReleaseAll transitions both axes to Recede");
    let t_adv: u64 = t0 + 10_000_000;
    let k: usize = 0;
    while (k < 100 && eph.scrollBusy(t_adv)) : (k += 1) {
        t_adv += 16_000_000;
        * = eph.advanceStretches(t_adv);
    }
    assertTrue(!eph.stretchActive(sc_id) && !eph.stretchXActive(sc_id), "both X and Y stretches settled");

    // 3e. Standalone OverscrollAxisPair 2D simultaneous pan + snap-back past max bounds
    let pair = OverscrollAxisPair.init(400.0, 300.0, 200.0, 500.0, 2.0).withSpring(SNAP.enter);
    assertTrue(pair.pan(280.0, 620.0, t0), "OverscrollAxisPair 2D pan past max");
    assertTrue(pair.poseX(t0).x > 200.0 && pair.poseY(t0).x > 500.0, "2D rubber-band overshot max_x and max_y");
    assertTrue(pair.isBusy(t0), "OverscrollAxisPair busy");
    assertTrue(approx(pair.poseX(t0 + 2_000_000_000).x, 200.0, 1e-3), "X snapped back to max_x");
    assertTrue(approx(pair.poseY(t0 + 2_000_000_000).x, 500.0, 1e-3), "Y snapped back to max_y");
}

// ============================================================================
// 4. Phase 3 Commit & Hit Projection Across Clipped, Scrolled & Overlay Layers
// ============================================================================

fn testProjectionAndOverlayOcclusion(alloc: std.mem.Allocator)! {
    let slab = SlabFrame.init(alloc, 32, 800.0, 600.0)?;
    defer slab.~init();
    let meta = RouteMeta.withCapacity(alloc, 16)?;
    defer meta.~init();
    let motion = Tracks.init(alloc, 32)?;
    defer motion.~init();
    let eph = Ephemera.init(alloc)?;
    defer eph.~init();
    let a11y_out = Projected.init(alloc, 32)?;
    defer a11y_out.~init();

    const id_root = key("scene.root");
    const id_scroll = key("scene.scroll");
    const id_vis_btn = key("scene.vis_btn");
    const id_off_btn = key("scene.off_btn");
    const id_dis_btn = key("scene.dis_btn");
    const id_rc_btn = key("scene.rc_btn");
    const id_modal_bg = key("scene.modal_bg");
    const id_modal_ok = key("scene.modal_ok");

    // Build Decl manually with exact known laid rects
    let st_plain = slab.decl.internStyle(0, Style.plain())?;
    let st_clip = slab.decl.internStyle(1, Style.plain().withClipChildren(true).withRadius(12.0))?;
    let st_modal = slab.decl.internStyle(6, Style.plain().withOverlay(true).withBg(Color.srgb(0, 0, 0, 0.5)))?;
    let st_modal_btn = slab.decl.internStyle(7, Style.plain().withBg(Color.srgb(220, 40, 40, 1.0)))?;

    const n_root = slab.decl.pushNode(id_root, NodeKind.Stack, BoxSpec.fixed(800.0, 600.0), NO_NODE, st_plain)?;
    const n_scroll = slab.decl.pushNode(id_scroll, NodeKind.Scroll, BoxSpec.fixed(200.0, 150.0), n_root, st_clip)?;
    const n_vis = slab.decl.pushTextNode(id_vis_btn, NodeKind.Button, BoxSpec.fixed(180.0, 40.0), n_scroll, st_plain, "Visible")?;
    slab.decl.msg.buf[n_vis as usize] = 10;
    const n_off = slab.decl.pushTextNode(id_off_btn, NodeKind.Button, BoxSpec.fixed(180.0, 40.0), n_scroll, st_plain, "ClippedOff")?;
    slab.decl.msg.buf[n_off as usize] = 11;
    const n_dis = slab.decl.pushTextNode(id_dis_btn, NodeKind.Button, BoxSpec.fixed(180.0, 40.0), n_scroll, st_plain, "Disabled")?;
    slab.decl.msg.buf[n_dis as usize] = 12;
    meta.markDisabled(n_dis)?;
    slab.decl.closeNode(n_scroll);

    const n_rc = slab.decl.pushTextNode(id_rc_btn, NodeKind.Button, BoxSpec.fixed(100.0, 40.0), n_root, st_plain, "ContextOnly")?;
    meta.markRightClick(n_rc, 20)?;

    // Modal overlay backdrop covering x in [0, 300), y in [0, 200) -> completely covers n_scroll & n_vis!
    const n_modal = slab.decl.pushNode(id_modal_bg, NodeKind{ .Col = Align.Start }, BoxSpec.fixed(300.0, 200.0), n_root, st_modal)?;
    const n_ok = slab.decl.pushTextNode(id_modal_ok, NodeKind.Button, BoxSpec.fixed(100.0, 40.0), n_modal, st_modal_btn, "OK")?;
    slab.decl.msg.buf[n_ok as usize] = 30;
    slab.decl.closeNode(n_modal);
    slab.decl.closeNode(n_root);
    slab.decl.has_routes = true;

    // Populate Laid target rects directly
    slab.laid.clear();
    slab.laid.viewport_w = 800.0;
    slab.laid.viewport_h = 600.0;
    slab.laid.target.push(Rect.init(0.0, 0.0, 800.0, 600.0))?;    // n_root
    slab.laid.target.push(Rect.init(20.0, 20.0, 200.0, 150.0))?;  // n_scroll
    slab.laid.target.push(Rect.init(30.0, 30.0, 180.0, 40.0))?;   // n_vis (inside scroll, covered by modal)
    slab.laid.target.push(Rect.init(30.0, 400.0, 180.0, 40.0))?;  // n_off (clipped out of scroll!)
    slab.laid.target.push(Rect.init(30.0, 80.0, 180.0, 40.0))?;   // n_dis (disabled + covered by modal)
    slab.laid.target.push(Rect.init(400.0, 300.0, 100.0, 40.0))?; // n_rc (outside modal, right-click only)
    slab.laid.target.push(Rect.init(0.0, 0.0, 300.0, 200.0))?;    // n_modal
    slab.laid.target.push(Rect.init(50.0, 50.0, 100.0, 40.0))?;   // n_ok (inside modal)

    // Focus n_vis before commit, then commit & project
    * = eph.focusTo(id_vis_btn);
    commit(&slab.decl, &slab.laid, &meta, &eph, &slab.prev, *motion, FrameKind.rebuild(Cause.Open), 1_000_000_000, *slab.shown)?;
    project(&slab.decl, &slab.shown, &meta, true, *slab.projected)?;

    // Verify modal backdrop detection & occlusion
    assertTrue(modalBackdropCover(&slab.decl, &slab.shown, n_modal as usize) != null, "modal backdrop active");
    assertTrue(focusOccluded(&slab.decl, &slab.shown, id_vis_btn), "n_vis occluded by modal backdrop");
    assertTrue(!focusOccluded(&slab.decl, &slab.shown, id_modal_ok), "modal child OK NOT occluded");
    assertTrue(!focusOccluded(&slab.decl, &slab.shown, id_rc_btn), "outside rc_btn NOT occluded");
    const mr = activeModalRange(&slab.decl, &slab.shown);
    assertTrue(mr.depth == 1 && mr.start == (n_modal as usize) && mr.end == ((n_ok as usize) + 1), "activeModalRange exact");

    // Releasing occluded focus clears eph.focus
    assertTrue(releaseOccludedFocus(&slab.decl, &slab.shown, *eph), "releaseOccludedFocus cleared occluded focus");
    assertTrue(eph.focus.isNone(), "focus cleared");

    // Verify projected hits: n_vis & n_off & n_dis MUST be absent; n_modal, n_ok, n_rc, n_scroll present
    let saw_vis = false; let saw_off = false; let saw_dis = false; let saw_ok = false; let saw_rc = false;
    const hits = slab.projected.hits.asSlice();
    let i: usize = 0;
    while (i < hits.len) : (i += 1) {
        if (hits[i].id.eql(id_vis_btn)) saw_vis = true;
        if (hits[i].id.eql(id_off_btn)) saw_off = true;
        if (hits[i].id.eql(id_dis_btn)) saw_dis = true;
        if (hits[i].id.eql(id_modal_ok)) saw_ok = true;
        if (hits[i].id.eql(id_rc_btn)) saw_rc = true;
    }
    assertTrue(!saw_vis, "covered base button removed by removeCovered");
    assertTrue(!saw_off, "clipped offscreen button produced no hit");
    assertTrue(!saw_dis, "disabled button excluded from Input/Paint projection");
    assertTrue(saw_ok, "modal foreground OK button hittable");
    assertTrue(saw_rc, "secondary right-click button projected in Paint mode");

    // Accessibility projection excludes secondary-only right-click hits
    projectControls(&slab.decl, &slab.shown, &meta, &slab.projected, *a11y_out)?;
    let a11y_saw_rc = false;
    let j: usize = 0;
    while (j < a11y_out.hits.len) : (j += 1) {
        if (a11y_out.hits.buf[j].id.eql(id_rc_btn)) a11y_saw_rc = true;
    }
    assertTrue(!a11y_saw_rc, "Accessibility projection excludes secondary-only right-click control");

    // Fast-hover & focus sync helpers
    syncHoverState(&slab.decl, &meta, *slab.shown, *slab.projected, true, id_modal_ok);
    assertTrue((slab.shown.state.buf[n_ok as usize] & HOVER) != 0, "syncHoverState set HOVER bit");
    * = eph.focusTo(id_modal_ok);
    syncFocusShown(&slab.decl, &meta, &eph, *slab.shown);
    assertTrue((slab.shown.state.buf[n_ok as usize] & FOCUS) != 0, "syncFocusShown set FOCUS bit");
    assertTrue(ringVisible(&slab.decl, &slab.shown, &meta, id_modal_ok), "modal OK focus ring visible");
    refreshLiveImageStamps(*slab.shown);
}

// ============================================================================
// 5. End-to-End Pointer / Wheel / Key / IME Routing (`Routing` + `routeInput`)
// ============================================================================

fn testFullEventRoutingPipeline(alloc: std.mem.Allocator)! {
    const win_id: u64 = 1;
    let reg = AuthorityRegistry.init(alloc, 64, 16)?;
    defer reg.~init();
    let mem = Membership.init(alloc, 32)?;
    defer mem.~init();
    let latch = DisplayedLatch.init(alloc, win_id, 64, 64)?;
    defer latch.~init();
    let routing = Routing.init(alloc, win_id, 32)?;
    defer routing.~init();
    let pool = BindingsPool<u32>.init(alloc, 32)?;
    defer pool.~init();
    let slab = SlabFrame.init(alloc, 32, 800.0, 600.0)?;
    defer slab.~init();
    let meta = RouteMeta.withCapacity(alloc, 16)?;
    defer meta.~init();
    let motion = Tracks.init(alloc, 32)?;
    defer motion.~init();
    let eph = Ephemera.init(alloc)?;
    defer eph.~init();

    const id_root = key("rt.root");
    const id_btn = key("rt.btn");
    const id_drag = key("rt.drag");
    const id_rc = key("rt.rc");
    const id_field = key("rt.field");
    const id_scroll = key("rt.scroll");
    const id_tall = key("rt.tall");
    const id_sc = key("rt.shortcut.save");

    let st_plain = slab.decl.internStyle(0, Style.plain())?;
    let st_scroll = slab.decl.internStyle(5, Style{ overscroll: Overscroll.Stretch, clip_children: true })?;

    const n_root = slab.decl.pushNode(id_root, NodeKind.Stack, BoxSpec.fixed(800.0, 600.0), NO_NODE, st_plain)?;
    const n_btn = slab.decl.pushTextNode(id_btn, NodeKind.Button, BoxSpec.fixed(120.0, 40.0), n_root, st_plain, "Save")?;
    slab.decl.msg.buf[n_btn as usize] = 0; // msg slot 0
    const n_drag = slab.decl.pushTextNode(id_drag, NodeKind.Button, BoxSpec.fixed(120.0, 40.0), n_root, st_plain, "DragMe")?;
    meta.markDraggable(n_drag)?;
    const n_rc = slab.decl.pushTextNode(id_rc, NodeKind.Button, BoxSpec.fixed(120.0, 40.0), n_root, st_plain, "Menu")?;
    meta.markRightClick(n_rc, 1)?; // msg slot 1
    const n_field = slab.decl.pushTextNode(id_field, NodeKind.Button, BoxSpec.fixed(200.0, 36.0), n_root, st_plain, "abc")?;
    meta.markField(n_field, false)?;
    const n_scroll = slab.decl.pushNode(id_scroll, NodeKind.Scroll, BoxSpec.fixed(200.0, 120.0), n_root, st_scroll)?;
    const n_tall = slab.decl.pushNode(id_tall, NodeKind.Spacer, BoxSpec.fixed(200.0, 500.0), n_scroll, st_plain)?;
    * = n_tall;
    slab.decl.closeNode(n_scroll);
    slab.decl.closeNode(n_root);
    slab.decl.has_routes = true;

    // Add Cmd+S shortcut (`KeyKind.Char` = 16, code 's' = 115, mods cmd = 1)
    const cmd_s_code: u32 = ((@intFromEnum(KeyKind.Char) as u32) << 24) | 115;
    slab.decl.keys.push(KeyBind{ key_code: cmd_s_code, mods: 1, msg: 2, id: id_sc, scope: id_root, owner: NO_KEY })?;

    slab.laid.clear();
    slab.laid.viewport_w = 800.0;
    slab.laid.viewport_h = 600.0;
    slab.laid.target.push(Rect.init(0.0, 0.0, 800.0, 600.0))?;    // n_root
    slab.laid.target.push(Rect.init(20.0, 20.0, 120.0, 40.0))?;   // n_btn
    slab.laid.target.push(Rect.init(160.0, 20.0, 120.0, 40.0))?;  // n_drag
    slab.laid.target.push(Rect.init(300.0, 20.0, 120.0, 40.0))?;  // n_rc
    slab.laid.target.push(Rect.init(20.0, 80.0, 200.0, 36.0))?;   // n_field
    slab.laid.target.push(Rect.init(20.0, 140.0, 200.0, 120.0))?; // n_scroll
    slab.laid.target.push(Rect.init(20.0, 140.0, 200.0, 500.0))?; // n_tall

    // Reconcile membership, capture bindings, commit, project, prepare & publish routes
    let empty_ed: [0]EditorTarget = [];
    mem.sync(*reg, win_id, &slab.decl, &meta, empty_ed[0..0])?;
    mem.applyBlocks(*slab.decl)?;

    let msg_src = ManagedVec<u32>.init(alloc);
    defer msg_src.~init();
    msg_src.push(100)?; msg_src.push(200)?; msg_src.push(300)?;
    pool.atMut(0).captureFromDecl(*msg_src, &slab.decl, &meta, &reg, mem.has_key_dups)?;
    routing.current = 0;

    commit(&slab.decl, &slab.laid, &meta, &eph, &slab.prev, *motion, FrameKind.rebuild(Cause.Open), 1_000_000_000, *slab.shown)?;
    project(&slab.decl, &slab.shown, &meta, true, *slab.projected)?;

    let fbinds: [1]FieldBinding = [FieldBinding{
        node: n_field, id: id_field, kind: FieldKind.SingleLine, text_rev: 1, first_stop: 0, stop_count: 2, value_len: 3, read_only: false,
    }];
    let stops: [2]GlyphStop = [GlyphStop{ byte: 0, x: 0.0 }, GlyphStop{ byte: 3, x: 24.0 }];
    assertTrue(routing.prepare(*latch, &mem, &slab.decl, &slab.laid, &slab.shown, &meta, slab.projected.hits.asSlice(), fbinds[0..1], empty_ed[0..0], stops[0..2])?, "routing prepare ok");
    routing.publish(*latch);

    // 5a. Pointer Move -> HoverChanged
    const r_mov = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), Input.moveTo(50.0, 35.0, 1_100_000_000), 1, RUBBER_BAND_SPRING);
    assertTrue(r_mov.kind == RouteOutcomeKind.HoverChanged && r_mov.target_id.eql(id_btn), "move hovers Save button");

    // 5b. Pointer Down + Up -> ClickActivated with msg_slot = 0
    const r_dn = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), Input.down(50.0, 35.0, Button.Left, Mods{}, 1_200_000_000), 2, RUBBER_BAND_SPRING);
    assertTrue(r_dn.kind == RouteOutcomeKind.PressStarted && r_dn.target_id.eql(id_btn), "down presses Save");
    const r_up = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), Input.up(50.0, 35.0, Button.Left, Mods{}, 1_250_000_000), 2, RUBBER_BAND_SPRING);
    assertTrue(r_up.kind == RouteOutcomeKind.ClickActivated && r_up.target_id.eql(id_btn), "up activates Save click");
    if (ms := r_up.msg_slot) { assertTrue(ms == 0, "primary click msg_slot == 0"); } else { @panic("missing click msg_slot"); }

    // 5c. Right-click on secondary-only control -> SecondaryActivated with msg_slot = 1
    const r_rc = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), Input.down(350.0, 35.0, Button.Right, Mods{}, 1_300_000_000), 3, RUBBER_BAND_SPRING);
    assertTrue(r_rc.kind == RouteOutcomeKind.SecondaryActivated && r_rc.target_id.eql(id_rc), "right click activates secondary");
    if (ms := r_rc.msg_slot) { assertTrue(ms == 1, "secondary msg_slot == 1"); } else { @panic("missing secondary msg_slot"); }

    // 5d. Drag gesture: Down -> Move -> Up
    const d1 = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), Input.down(200.0, 35.0, Button.Left, Mods{}, 1_400_000_000), 4, RUBBER_BAND_SPRING);
    assertTrue(d1.kind == RouteOutcomeKind.DragStarted && d1.target_id.eql(id_drag), "drag started");
    const d2 = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), Input.moveTo(240.0, 50.0, 1_420_000_000), 4, RUBBER_BAND_SPRING);
    assertTrue(d2.kind == RouteOutcomeKind.DragMoved && d2.target_id.eql(id_drag), "drag moved");
    const d3 = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), Input.up(240.0, 50.0, Button.Left, Mods{}, 1_450_000_000), 4, RUBBER_BAND_SPRING);
    assertTrue(d3.kind == RouteOutcomeKind.DragEnded && d3.target_id.eql(id_drag), "drag ended");

    // 5e. Popup click-outside & Escape interception in routeInput
    assertTrue(eph.pushPopup(PopupLayer{ id: key("rt.menu"), bounds: Rect.init(500.0, 100.0, 150.0, 150.0) }), "push rt.menu");
    const p_dis = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), Input.down(50.0, 35.0, Button.Left, Mods{}, 1_500_000_000), 5, RUBBER_BAND_SPRING);
    assertTrue(p_dis.kind == RouteOutcomeKind.PopupDismissed && eph.popupCount() == 0, "outside down dismissed popup instead of clicking Save");

    assertTrue(eph.pushPopup(PopupLayer{ id: key("rt.menu2"), bounds: Rect.init(500.0, 100.0, 150.0, 150.0) }), "push rt.menu2");
    const esc_ev = Input{ kind: SceneInputKind.Key, key: KeyIn.named(KeyKind.Escape), time_ns: 1_550_000_000 };
    const p_esc = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), esc_ev, 6, RUBBER_BAND_SPRING);
    assertTrue(p_esc.kind == RouteOutcomeKind.PopupDismissed && eph.popupCount() == 0, "Escape key dismissed popup");

    // 5f. Wheel scroll + overscroll pull when at top boundary
    const w_pull = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), Input.wheel(50.0, 180.0, 0.0, -30.0, false, 1_600_000_000), 7, RUBBER_BAND_SPRING);
    assertTrue(w_pull.kind == RouteOutcomeKind.OverscrollPulled && w_pull.target_id.eql(id_scroll), "wheel at top pulled stretch");
    const w_down = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), Input.wheel(50.0, 180.0, 0.0, 45.0, false, 1_650_000_000), 8, RUBBER_BAND_SPRING);
    assertTrue(w_down.kind == RouteOutcomeKind.ScrollMoved && approx(eph.scrollOf(id_scroll), 45.0, 1e-4), "wheel scrolled down 45pt");

    // 5g. Keyboard: Shortcut Cmd+S, Tab traversal, Field key routing, and IME Composing + Text
    const sc_ev = Input{ kind: SceneInputKind.Key, key: KeyIn.charKey(115), mods: Mods{ cmd: true }, time_ns: 1_700_000_000 };
    const r_sc = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), sc_ev, 9, RUBBER_BAND_SPRING);
    assertTrue(r_sc.kind == RouteOutcomeKind.ShortcutFired, "Cmd+S shortcut fired");
    if (ms := r_sc.msg_slot) { assertTrue(ms == 2, "shortcut msg_slot == 2"); } else { @panic("missing shortcut msg"); }

    const tab_ev = Input{ kind: SceneInputKind.Key, key: KeyIn.named(KeyKind.Tab), time_ns: 1_750_000_000 };
    const r_tab = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), tab_ev, 10, RUBBER_BAND_SPRING);
    assertTrue(r_tab.kind == RouteOutcomeKind.FocusChanged && !r_tab.target_id.isNone(), "Tab stepped focus");

    // Click field -> focus field -> key + IME composing + IME commit
    * = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), Input.down(50.0, 95.0, Button.Left, Mods{}, 1_800_000_000), 11, RUBBER_BAND_SPRING);
    assertTrue(eph.focus.eql(id_field), "clicking field focused field");
    const key_a = Input{ kind: SceneInputKind.Key, key: KeyIn.charKey(97), time_ns: 1_820_000_000 };
    const r_fk = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), key_a, 12, RUBBER_BAND_SPRING);
    assertTrue(r_fk.kind == RouteOutcomeKind.KeyRoutedToField && r_fk.target_id.eql(id_field), "key routed to focused field");

    const ime_comp = Input{ kind: SceneInputKind.Composing, text: "kanji", caret: 5, time_ns: 1_850_000_000 };
    const r_comp = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), ime_comp, 13, RUBBER_BAND_SPRING);
    assertTrue(r_comp.kind == RouteOutcomeKind.ImePreeditUpdated && std.mem.eql(u8, eph.preeditText(), "kanji"), "IME preedit updated");

    const ime_txt = Input{ kind: SceneInputKind.Text, text: "漢字", time_ns: 1_900_000_000 };
    const r_txt = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), ime_txt, 14, RUBBER_BAND_SPRING);
    assertTrue(r_txt.kind == RouteOutcomeKind.ImeCommitted && eph.preedit == null, "IME committed & preedit cleared");

    // 5h. Freeze pointer geometry & AuthorityChange disable command
    routing.freezePointer(&latch.visible)?;
    assertTrue(routing.pointer_frozen && routing.pointerRoutesLen(&latch) == latch.visible.rows.len, "pointer frozen");
    assertTrue(applyAuthorityChange(*reg, *mem, win_id, AuthorityChange.enable(id_btn, false)), "disable Save via AuthorityChange");
    assertTrue(routing.pickAt(&latch, &reg, Lane.Control, 50.0, 35.0) == null, "disabled Save denied even under frozen pointer routes");
    routing.unfreezePointer();
}

// ============================================================================
// 6. Advanced Paths: ScaleXy, Stretch Cards, fitScrolls, Multi-Click & Offscreen Focus
// ============================================================================

fn testAdvancedRoutingAndScaleCommit(alloc: std.mem.Allocator)! {
    const win_id: u64 = 2;
    let reg = AuthorityRegistry.init(alloc, 32, 8)?;
    defer reg.~init();
    let mem = Membership.init(alloc, 32)?;
    defer mem.~init();
    let latch = DisplayedLatch.init(alloc, win_id, 32, 32)?;
    defer latch.~init();
    let routing = Routing.init(alloc, win_id, 32)?;
    defer routing.~init();
    let pool = BindingsPool<u32>.init(alloc, 16)?;
    defer pool.~init();
    let slab = SlabFrame.init(alloc, 32, 800.0, 600.0)?;
    defer slab.~init();
    let meta = RouteMeta.withCapacity(alloc, 16)?;
    defer meta.~init();
    let motion = Tracks.init(alloc, 32)?;
    defer motion.~init();
    let eph = Ephemera.init(alloc)?;
    defer eph.~init();
    eph.pixel_scale = 2.0;

    // 6a. InputClickTracker double & triple click within 400ms & 4pt
    const own_a = Owner{ key: 99, gen: 1 };
    assertTrue(eph.input_clicks.record(own_a, 1, Button.Left, 50.0, 50.0, 1_000_000_000) == 1, "click 1");
    assertTrue(eph.input_clicks.record(own_a, 1, Button.Left, 52.0, 51.0, 1_200_000_000) == 2, "click 2");
    assertTrue(eph.input_clicks.record(own_a, 1, Button.Left, 51.0, 50.0, 1_350_000_000) == 3, "click 3");
    assertTrue(eph.input_clicks.record(own_a, 1, Button.Left, 90.0, 90.0, 1_400_000_000) == 1, "far click resets to 1");

    // 6b. Fling velocity absorb & absorbToRelax on both X and Y axes
    const sc_id = key("adv.scroll");
    const t0: u64 = 2_000_000_000;
    assertTrue(eph.stretchAbsorb(sc_id, -1800.0, 400.0, t0), "Y top absorb");
    assertTrue(eph.stretchXAbsorb(sc_id, 1600.0, 300.0, t0), "X right absorb");
    assertTrue(eph.stretchActive(sc_id) && eph.stretchXActive(sc_id), "both axes active after absorb");
    assertTrue(eph.advanceStretches(t0 + 20_000_000), "advanceStretches steps both");
    // Pull strongly then absorb small opposing fling to relax
    assertTrue(eph.stretchPull(sc_id, -200.0, 400.0, t0 + 30_000_000), "deep Y pull");
    assertTrue(eph.stretchAbsorbToRelax(sc_id, 120.0, 400.0, t0 + 35_000_000), "Y absorbToRelax consumed small fling");
    assertTrue(eph.stretchXPull(sc_id, -180.0, 300.0, t0 + 30_000_000), "deep X left pull");
    assertTrue(eph.stretchXAbsorbToRelax(sc_id, 100.0, 300.0, t0 + 35_000_000), "X absorbToRelax consumed small fling");
    assertTrue(eph.stretchFinishAll(t0 + 40_000_000), "stretchFinishAll clears all");
    assertTrue(!eph.stretchActive(sc_id) && !eph.stretchXActive(sc_id), "all stretches cleared");

    // 6c. ScaleXy, rotation_supported stretch/group_opacity card slots, fitScrolls & offscreen focused input
    const id_root = key("adv.root");
    const id_card = key("adv.card");
    const id_input_parent = key("adv.in_parent");
    const id_input_child = key("adv.in_child");
    const id_off_in = key("adv.off_input");

    let st_plain = slab.decl.internStyle(0, Style.plain())?;
    let st_card = slab.decl.internStyle(1, Style{ opacity: 0.7, group_opacity: true, hover_opacity: 0.9 })?;
    let st_sc = slab.decl.internStyle(2, Style{ overscroll: Overscroll.Stretch, clip_children: true })?;

    const n_root = slab.decl.pushNode(id_root, NodeKind.Stack, BoxSpec.fixed(800.0, 600.0), NO_NODE, st_plain)?;
    const n_card = slab.decl.pushNode(id_card, NodeKind{ .Col = Align.Start }, BoxSpec.fixed(300.0, 200.0), n_root, st_card)?;
    const n_in_p = slab.decl.pushNode(id_input_parent, NodeKind.Stack, BoxSpec.fixed(200.0, 100.0), n_card, st_plain)?;
    meta.markInputHandler(n_in_p, InputMask.all().bits())?;
    const n_in_c = slab.decl.pushTextNode(id_input_child, NodeKind.Button, BoxSpec.fixed(100.0, 50.0), n_in_p, st_plain, "In")?;
    meta.markInputHandler(n_in_c, InputMask.all().bits())?;
    slab.decl.closeNode(n_in_p);
    slab.decl.closeNode(n_card);

    const n_sc = slab.decl.pushNode(sc_id, NodeKind.Scroll, BoxSpec.fixed(200.0, 100.0), n_root, st_sc)?;
    const n_off_in = slab.decl.pushTextNode(id_off_in, NodeKind.Button, BoxSpec.fixed(120.0, 40.0), n_sc, st_plain, "Off")?;
    meta.markInputHandler(n_off_in, InputMask.all().bits())?;
    slab.decl.closeNode(n_sc);
    slab.decl.closeNode(n_root);
    slab.decl.has_routes = true;

    slab.laid.clear();
    slab.laid.viewport_w = 800.0;
    slab.laid.viewport_h = 600.0;
    slab.laid.target.push(Rect.init(0.0, 0.0, 800.0, 600.0))?;    // n_root
    slab.laid.target.push(Rect.init(10.0, 10.0, 300.0, 200.0))?;  // n_card
    slab.laid.target.push(Rect.init(20.0, 20.0, 200.0, 100.0))?;  // n_in_p
    slab.laid.target.push(Rect.init(30.0, 30.0, 100.0, 50.0))?;   // n_in_c
    slab.laid.target.push(Rect.init(10.0, 250.0, 200.0, 100.0))?; // n_sc
    slab.laid.target.push(Rect.init(10.0, 600.0, 120.0, 40.0))?;  // n_off_in (clipped below scroll viewport!)

    assertTrue(eph.setScaleXy(id_card, 0.9, 0.85, 0.5, 0.5, 1.0, 1.0, 0.5, 0.0), "setScaleXy ok");
    assertTrue(eph.scrollBy(sc_id, 500.0, 500.0, t0), "scroll past shrink bound");
    assertTrue(eph.fitScrolls(&slab.decl, &slab.laid, t0), "fitScrolls clamped scroll offset");

    let empty_ed: [0]EditorTarget = [];
    mem.sync(*reg, win_id, &slab.decl, &meta, empty_ed[0..0])?;
    mem.applyBlocks(*slab.decl)?;

    slab.shown.rotation_supported = true;
    * = eph.focusTo(id_off_in);
    commit(&slab.decl, &slab.laid, &meta, &eph, &slab.prev, *motion, FrameKind.rebuild(Cause.Open), t0, *slab.shown)?;
    assertTrue(slab.shown.card_len >= 1, "group_opacity card slot claimed");
    assertTrue(slab.shown.has_hover_effects && slab.shown.has_state_opacity, "hover effects tracked");
    syncHoverEffects(&slab.decl, &meta, &eph, *slab.shown);

    project(&slab.decl, &slab.shown, &meta, true, *slab.projected)?;
    let empty_fb: [0]FieldBinding = [];
    let empty_st: [0]GlyphStop = [];
    * = routing.prepareAt(*latch, &mem, &slab.decl, &slab.laid, &slab.shown, &meta, slab.projected.hits.asSlice(), empty_fb[0..0], empty_ed[0..0], empty_st[0..0], true, 50.0, 50.0, id_off_in, true)?;
    routing.publish(*latch);

    // Nested on_input hover path captures both child and parent handlers!
    routing.captureHoverPath(&latch, &reg, &mem, 50.0, 50.0)?;
    assertTrue(routing.hover_path.len == 2, "hover_path captured nested child + parent on_input handlers");

    // Focused offscreen on_input still routes keyboard events!
    assertTrue(routing.displayed.focused_input != null, "focused_input captured offscreen clipped handler");
    const r_off_key = routeInput(u32, &routing, &latch, &reg, &mem, *eph, pool.asSlice(), Input{ kind: SceneInputKind.Key, key: KeyIn.charKey(120), time_ns: t0 + 50_000_000 }, 20, RUBBER_BAND_SPRING);
    assertTrue(r_off_key.kind == RouteOutcomeKind.KeyRoutedToInput && r_off_key.target_id.eql(id_off_in), "key routed to focused offscreen on_input handler");

    assertTrue(eph.clearAllScaleXy(), "clearAllScaleXy");
    * = eph.setListScroll(sc_id, 12.5, t0 + 60_000_000);
    assertTrue(eph.clearListScrolls(&slab.decl, t0 + 60_000_000), "clearListScrolls cleared residual");
}

pub fn main()! {
    let dbg = std.heap.DebugAllocator(.{}).init;
    const alloc = dbg.allocator();

    testAuthorityAndPicking(alloc)?;
    testEphemeraPopupsAndIme(alloc)?;
    testOverscrollTwoAxes(alloc)?;
    testProjectionAndOverlayOcclusion(alloc)?;
    testFullEventRoutingPipeline(alloc)?;
    testAdvancedRoutingAndScaleCommit(alloc)?;

    const leak_status = dbg.deinit();
    assertTrue(leak_status == .ok, "DebugAllocator detected memory leak!");
    std.debug.print("PASS testCapUiRouting: all 6 routing suites passed (0 leaks)\n", .{});
}
