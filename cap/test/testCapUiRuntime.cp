// Origin: Integration test suite for Phase 3 Track 3-2 `@cap/ui/runtime` (ported from _ref/blood/pkg/ui MIT commit 302a713fa5f2)
// Exercises: multi-frame 4-phase `stepFrame`, warm-frame & O(1) fast-hover reuse, staged draft
// reuse, deferred GPU encode + LiveBox override, pointer/key/shortcut/IME/resize/tick/timer
// dispatch, scroll/pan/overscroll `absorbFling`, Context Menu / Submenu / Keyboard Navigation
// & wire codec round-trip, `Rev<T>` revision tracking, `ChoiceSet`, checked `MemoBook` replay,
// and post-frame `A11y` incremental diff — verified with `std.heap.DebugAllocator` 0 leaks.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import { SWIFT } from "../../packages/@cap/motion/src/index.cp";
import { Color, Id, NO_KEY, NO_NODE, Rect, ThemeKind, key } from "../../packages/@cap/ui/src/gpu/abi.cp";
import { Align, BoxSpec, Insets, Overscroll, Sizing, Style } from "../../packages/@cap/ui/src/style.cp";
import { Cause, FrameKind, KeyBind, NO_SLOT, NodeKind } from "../../packages/@cap/ui/src/slab/slab.cp";
import { Prop } from "../../packages/@cap/ui/src/motion/track.cp";
import { KeyIn, KeyKind, Mods } from "../../packages/@cap/ui/src/text/editCore.cp";
import { Button } from "../../packages/@cap/ui/src/view/events.cp";
import { DismissReason } from "../../packages/@cap/ui/src/routing/ephemera.cp";
import { encodeKeyCode, encodeModsBits } from "../../packages/@cap/ui/src/routing/routes.cp";
import { ScrollPhase } from "../../packages/@cap/ui/src/window/coreEvents.cp";
import * as rt from "../../packages/@cap/ui/src/runtime/index.cp";

enum AppMsg: u8 {
    Increment = 1,
    ChainedBonus = 2,
    DelayedPing = 3,
    SecondaryCtx = 4,
    ShortcutSave = 5,
    MenuCut = 6,
    MenuCopy = 7,
    MenuSubExportPdf = 8,
    MenuSubExportPng = 9,
}

struct DemoApp {
    clicks: u32 = 0,
    bonuses: u32 = 0,
    pings: u32 = 0,
    secondary_hits: u32 = 0,
    saves: u32 = 0,
    draw_count: u32 = 0,
    show_banner: bool = true,
}

fn check(cond: bool, label: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{label});
        @panic("testCapUiRuntime assertion failed");
    }
}

fn drawDemoScene(app: &DemoApp, sc: *rt.Scene<AppMsg>): void ! RaiiColError {
    const id_root = key("root");
    const id_hdr = key("header");
    const id_btn1 = key("btn_inc");
    const id_btn2 = key("btn_ctx");
    const id_live = key("live_card");
    const id_scroll = key("scroll_box");

    let root_style = Style.plain();
    root_style.bg = Color{ r: 0.10, g: 0.11, b: 0.14, a: 1.0 };
    root_style.pad = Insets.all(8.0);
    const s_root = sc.slab.decl.internStyle(NO_SLOT, root_style)?;

    let btn_style = Style.plain();
    btn_style.bg = Color{ r: 0.20, g: 0.45, b: 0.85, a: 1.0 };
    btn_style.pad = Insets.xy(10.0, 6.0);
    const s_btn = sc.slab.decl.internStyle(NO_SLOT, btn_style)?;

    let card_style = Style.plain();
    card_style.bg = Color{ r: 0.16, g: 0.18, b: 0.22, a: 1.0 };
    const s_card = sc.slab.decl.internStyle(NO_SLOT, card_style)?;

    let scroll_style = Style.plain();
    scroll_style.clip_children = true;
    scroll_style.overscroll = Overscroll.Stretch;
    const s_scroll = sc.slab.decl.internStyle(NO_SLOT, scroll_style)?;

    // Root Col (node 0)
    const root_box = BoxSpec{ w: Sizing.Fill, h: Sizing.Fill, gap: 6.0 };
    const n_root = sc.slab.decl.pushNode(id_root, NodeKind{ .Col = Align.Start }, root_box, NO_NODE, s_root)?;

    // Header text (node 1)
    const hdr_label = if (app.show_banner) "CP Runtime Engine" else "CP Runtime Compact";
    const hdr_box = BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(24.0) };
    * = sc.slab.decl.pushTextNode(id_hdr, NodeKind.Text, hdr_box, n_root, 0, hdr_label)?;

    // Primary button (node 2) -> AppMsg.Increment
    const btn1_box = BoxSpec{ w: Sizing.fixed(160.0), h: Sizing.fixed(36.0) };
    const n_btn1 = sc.slab.decl.pushTextNode(id_btn1, NodeKind.Button, btn1_box, n_root, s_btn, "Increment")?;
    const msg_idx1: u32 = sc.live_msgs.len as u32;
    sc.live_msgs.push(AppMsg.Increment)?;
    sc.slab.decl.msg.buf[n_btn1 as usize] = msg_idx1;

    // Secondary right-click button (node 3) -> primary Increment, secondary SecondaryCtx
    const btn2_box = BoxSpec{ w: Sizing.fixed(160.0), h: Sizing.fixed(36.0) };
    const n_btn2 = sc.slab.decl.pushTextNode(id_btn2, NodeKind.Button, btn2_box, n_root, s_btn, "Options")?;
    const msg_idx2_pri: u32 = sc.live_msgs.len as u32;
    sc.live_msgs.push(AppMsg.Increment)?;
    sc.slab.decl.msg.buf[n_btn2 as usize] = msg_idx2_pri;
    const msg_idx2: u32 = sc.live_msgs.len as u32;
    sc.live_msgs.push(AppMsg.SecondaryCtx)?;
    sc.live_meta.markRightClick(n_btn2, msg_idx2)?;

    // LiveBox group (node 4, slot 0)
    const live_box_spec = BoxSpec{ w: Sizing.fixed(200.0), h: Sizing.fixed(40.0) };
    const n_live = sc.slab.decl.pushNode(id_live, NodeKind{ .Row = Align.Start }, live_box_spec, n_root, s_card)?;
    * = rt.bindLiveBox(*sc.slab.decl, n_live, 0)?;
    sc.slab.decl.closeNode(n_live);

    // Scroll container with Overscroll.Stretch + 12 tall child rows so `most > 0`
    const sc_box = BoxSpec{ w: Sizing.fixed(300.0), h: Sizing.fixed(120.0), gap: 4.0 };
    const n_scroll = sc.slab.decl.pushNode(id_scroll, NodeKind.Scroll, sc_box, n_root, s_scroll)?;
    let row_i: u64 = 0;
    while (row_i < 12) : (row_i += 1) {
        const rid = rt.idIndex(id_scroll, row_i);
        const rbox = BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(32.0) };
        * = sc.slab.decl.pushTextNode(rid, NodeKind.Text, rbox, n_scroll, 0, "Scroll Row")?;
    }
    sc.slab.decl.closeNode(n_scroll);

    // Register Cmd+S window shortcut bound to `id_root`
    const sc_msg_idx: u32 = sc.live_msgs.len as u32;
    sc.live_msgs.push(AppMsg.ShortcutSave)?;
    sc.slab.decl.keys.push(KeyBind{
        key_code: encodeKeyCode(KeyIn.charKey('s')),
        mods: encodeModsBits(Mods{ cmd: true }),
        msg: sc_msg_idx,
        id: key("shortcut_save"),
        scope: id_root,
        owner: NO_KEY,
    })?;

    sc.slab.decl.closeNode(n_root);
}

fn onDemoMsg(app: *DemoApp, msg: AppMsg, cmds: *rt.Cmds<AppMsg>): void ! RaiiColError {
    switch (msg) {
        .Increment => {
            app.clicks += 1;
            app.show_banner = !app.show_banner;
            cmds.send(AppMsg.ChainedBonus)?;
            cmds.afterMs(50, AppMsg.DelayedPing)?;
            cmds.focus(key("btn_ctx"))?;
            cmds.animate(key("btn_inc"), Prop.Alpha, 0.85, SWIFT)?;
        },
        .ChainedBonus => {
            app.bonuses += 1;
        },
        .DelayedPing => {
            app.pings += 1;
        },
        .SecondaryCtx => {
            app.secondary_hits += 1;
        },
        .ShortcutSave => {
            app.saves += 1;
            cmds.fullscreen()?;
        },
        else => {},
    }
}

fn testRevChoiceMemoAndHelpers(alloc: std.mem.Allocator): void ! RaiiColError {
    // 1. Rev<T> monotonic unique revision tracking
    let r1 = rt.makeRev(u32, 10);
    let r2 = rt.makeRev(u32, 10);
    check(r1.stamp() != 0 && r2.stamp() != 0, "rev stamps nonzero");
    check(r1.stamp() != r2.stamp(), "independent Rev instances have distinct stamps");
    const s_before = r1.stamp();
    check(!r1.setIfChangedScalar(10), "setIfChangedScalar no-op when equal");
    check(r1.stamp() == s_before, "stamp unchanged on no-op");
    check(r1.setIfChangedScalar(20), "setIfChangedScalar bumps on change");
    check(r1.stamp() != s_before && r1.get() == 20, "stamp bumped and value updated");
    const s_mid = r1.stamp();
    let ptr_v = r1.beginEdit();
    ptr_v.* = 99;
    check(r1.stamp() != s_mid && r1.get() == 99, "beginEdit bumps stamp before write");

    // 2. StampBuilder asymmetry & geometry helpers
    let sb1 = rt.StampBuilder.init();
    sb1.mixU64(1); sb1.mixU64(2);
    let sb2 = rt.StampBuilder.init();
    sb2.mixU64(2); sb2.mixU64(1);
    check(sb1.finish() != sb2.finish(), "stampMix is asymmetric");
    check(rt.snappedEdge(0.5) == 1 && rt.snappedEdge(-0.5) == -1, "snappedEdge half-away-from-zero");
    const split = rt.rectSplitLeft(Rect.init(0.0, 0.0, 100.0, 40.0), 30.0, 10.0);
    check(split.first.w == 30.0 && split.rest.x == 40.0 && split.rest.w == 60.0, "rectSplitLeft exact");

    // 3. ChoiceSet navigation skipping disabled items
    let choices = rt.ChoiceSet.init(alloc);
    defer choices.~init();
    * = choices.pushOption("Light", true)?;
    * = choices.pushOption("HighContrast", false)?;
    * = choices.pushOption("Dark", true)?;
    check(choices.count() == 3 && choices.selectedIndex() == 0, "choice initial state");
    const next_c = choices.step(true);
    check(next_c != null && next_c.? == 2, "choice step skips disabled option");
    const found_dark = choices.findByLabel("Dark");
    check(found_dark != null && found_dark.? == 2, "choice findByLabel");

    // 4. Checked MemoGroup capture + warm replay
    let memo_book = rt.Scene<AppMsg>.open(alloc, 32, 400.0, 300.0)?;
    defer memo_book.~init();
    const root_id = key("memo_root");
    const r0 = memo_book.slab.decl.pushNode(root_id, NodeKind{ .Col = Align.Start }, BoxSpec{ w: Sizing.Fill, h: Sizing.Fill }, NO_NODE, 0)?;
    const g1 = rt.beginMemo(AppMsg, *memo_book.memo, *memo_book.live_memo_state, *memo_book.slab.decl, *memo_book.live_msgs, 0, root_id, r0, "panel_a", 0xABCD)?;
    check(g1 != null, "first beginMemo is cache miss");
    * = memo_book.slab.decl.pushTextNode(key("memo_lbl"), NodeKind.Text, BoxSpec{ w: Sizing.Hug, h: Sizing.fixed(18.0) }, r0, 0, "Cached Text")?;
    const closed = rt.endMemo(AppMsg, *memo_book.memo, *memo_book.live_memo_state, &memo_book.slab.decl, &memo_book.live_msgs, 0, r0, g1.?)?;
    check(closed, "endMemo captures clean region");
    memo_book.slab.decl.closeNode(r0);

    // Next draw: identical stamp -> cache hit!
    memo_book.memo.advance()?;
    memo_book.slab.decl.clear();
    const r1_node = memo_book.slab.decl.pushNode(root_id, NodeKind{ .Col = Align.Start }, BoxSpec{ w: Sizing.Fill, h: Sizing.Fill }, NO_NODE, 0)?;
    const g2 = rt.beginMemo(AppMsg, *memo_book.memo, *memo_book.live_memo_state, *memo_book.slab.decl, *memo_book.live_msgs, 0, root_id, r1_node, "panel_a", 0xABCD)?;
    check(g2 == null, "warm beginMemo hits cache");
    check(memo_book.memo.hits == 1 && memo_book.slab.decl.len() == 2, "memo replayed cached node");
}

fn testContextMenuAndWireCodec(alloc: std.mem.Allocator): void ! RaiiColError {
    let menu = rt.createMenu<AppMsg>(alloc);
    defer menu.~init();

    // Build menu with sanitized label, shortcuts, disabled item, checked item, separator, submenu
    const id_cut = menu.item("Cut\x07\x1B", AppMsg.MenuCut)?;
    menu.key(rt.cmd("X"));
    const id_copy = menu.item("Copy", AppMsg.MenuCopy)?;
    menu.key(rt.cmd("c"));
    menu.checked(true);
    * = menu.line()?;
    const id_dis = menu.item("Disabled Action", AppMsg.Increment)?;
    menu.enabled(false);
    check(menu.beginSubmenu("Export")?, "submenu opens");
    const id_pdf = menu.item("Export PDF", AppMsg.MenuSubExportPdf)?;
    menu.key(rt.cmdShift("e"));
    const id_png = menu.item("Export PNG", AppMsg.MenuSubExportPng)?;
    check(menu.endSubmenu()?, "submenu closes");

    check(id_cut.? == 1 && id_copy.? == 2 && id_dis.? == 3 && id_pdf.? == 4 && id_png.? == 5, "monotonic item IDs");
    check(std.mem.eql(u8, menu.labelOf(0), "Cut"), "control chars stripped from menu label");
    check(menu.isEnabled(1) && !menu.isEnabled(3), "enabled query accurate");

    // Wire encode + strict decode round-trip
    let wire = menu.encodeBytes(alloc)?;
    defer wire.~init();
    let scratch = OwnedBytes.init(alloc);
    defer scratch.~init();
    check(menu.matchesWire(wire.asSlice(), *scratch)?, "matchesWire exact match");

    let decoded = rt.decodeMenu(alloc, wire.asSlice()) catch @panic("valid wire must decode");
    defer decoded.~init();
    check(decoded.len() == menu.nodeCount(), "decoded node count matches");

    // Malformed wire rejection checks
    let empty_err_ok = false;
    * = rt.decodeMenu(alloc, "") catch e => {
        empty_err_ok = (e == rt.MenuDecodeError.Empty);
    };
    check(empty_err_ok, "empty wire rejected");
    let ver_err_ok = false;
    const bad_ver: [1]u8 = [99];
    * = rt.decodeMenu(alloc, bad_ver[0..1]) catch e => {
        ver_err_ok = (e == rt.MenuDecodeError.UnsupportedVersion);
    };
    check(ver_err_ok, "bad version rejected");

    // Interactive ContextMenuState keyboard + submenu + pointer navigation
    let cm = rt.ContextMenuState.init(alloc);
    defer cm.~init();
    const spec = rt.MenuOpenSpec{
        menu_id: key("ctx_menu"),
        anchor_x: 100.0,
        anchor_y: 100.0,
        viewport_w: 800.0,
        viewport_h: 600.0,
    };
    const opened = cm.openFromMenu(AppMsg, &menu, spec, *scratch) catch @panic("openFromMenu failed");
    check(opened && cm.isOpen() && cm.panelDepth() == 1, "context menu opened at depth 1");

    // Down -> Cut (0), Down -> Copy (1), Down -> skips Line (2) & Disabled (3) -> lands on Export submenu (4)
    const m1 = cm.onKey(KeyIn.named(KeyKind.Down), Mods{});
    check(m1.kind == rt.MenuNavKind.Moved && cm.activeItemId() == 1, "Down 1 -> Cut");
    const m2 = cm.onKey(KeyIn.named(KeyKind.Down), Mods{});
    check(m2.kind == rt.MenuNavKind.Moved && cm.activeItemId() == 2, "Down 2 -> Copy");
    const m3 = cm.onKey(KeyIn.named(KeyKind.Down), Mods{});
    check(m3.kind == rt.MenuNavKind.Moved && cm.activeNode() == 4, "Down 3 skips line+disabled -> Export");

    // Right opens Export submenu (depth 2) with Export PDF selected
    const m4 = cm.onKey(KeyIn.named(KeyKind.Right), Mods{});
    check(m4.kind == rt.MenuNavKind.OpenedSubmenu && cm.panelDepth() == 2 && cm.activeItemId() == 4, "Right opens submenu");

    // Down inside submenu -> Export PNG (id 5), Left closes submenu back to depth 1
    const m5 = cm.onKey(KeyIn.named(KeyKind.Down), Mods{});
    check(m5.kind == rt.MenuNavKind.Moved && cm.activeItemId() == 5, "Down in submenu -> PNG");
    const m6 = cm.onKey(KeyIn.named(KeyKind.Left), Mods{});
    check(m6.kind == rt.MenuNavKind.ClosedSubmenu && cm.panelDepth() == 1, "Left closes submenu");

    // Right + Down + Enter activates Export PNG (id 5) and dismisses menu
    * = cm.onKey(KeyIn.named(KeyKind.Right), Mods{});
    * = cm.onKey(KeyIn.named(KeyKind.Down), Mods{});
    const act = cm.onKey(KeyIn.named(KeyKind.Enter), Mods{});
    check(act.kind == rt.MenuNavKind.Activated && act.item_id == 5 && !cm.isOpen(), "Enter activates submenu item");

    // Move-once Menu.take(5) returns MenuSubExportPng then null
    const payload1 = menu.take(5);
    const payload2 = menu.take(5);
    check(payload1 != null && payload1.? == AppMsg.MenuSubExportPng && payload2 == null, "Menu.take is move-once");

    // Re-open and test shortcut match + outside-click dismissal
    * = cm.openFromMenu(AppMsg, &menu, spec, *scratch) catch @panic("reopen failed");
    const sc_hit = cm.matchShortcut(rt.cmdShift("e"));
    check(sc_hit != null && sc_hit.? == 4, "shortcut Cmd+Shift+E matches Export PDF");
    const out_click = cm.onPointerDown(5.0, 5.0);
    check(out_click.kind == rt.MenuNavKind.Dismissed && out_click.dismiss_reason == DismissReason.OutsidePointer && !cm.isOpen(), "outside click dismisses context menu");
}

fn testMultiFrameStepInputA11yAndScroll(alloc: std.mem.Allocator): void ! RaiiColError {
    let session = rt.openSession(AppMsg, alloc, 64, 800.0, 600.0, ThemeKind.Dark)?;
    defer session.~init();
    let app = DemoApp{};

    // Frame 1 (Cold Rebuild:Open): full 4-phase pipeline + GPU encode + A11y tree diff
    const p1 = session.step(DemoApp, &app, drawDemoScene)?;
    check(p1.painted && p1.layout_ran && p1.encoded_gpu, "frame 1 ran build+layout+paint+encode");
    check(p1.live_nodes >= 16 && p1.quad_count > 0 && p1.run_count > 0, "frame 1 produced GPU quads & text runs");
    check(p1.a11y_changed && p1.a11y_node_count > 0, "frame 1 emitted a11y tree update");
    check(p1.phases_ran == 4, "frame 1 ran all 4 phases");

    // Verify packed a11y update snapshot
    let a11y_snap = rt.PackedA11ySnapshot.init(alloc);
    defer a11y_snap.~init();
    session.packA11yUpdate(*a11y_snap)?;
    check(a11y_snap.nodeCount() > 0, "packed a11y update non-empty");

    // Frame 2 (Idle): no work pending
    const p2 = session.step(DemoApp, &app, drawDemoScene)?;
    check(!p2.painted && p2.kind.eql(FrameKind.Idle), "frame 2 is clean Idle");

    // Frame 3 + 4: Quiescent hover-only Paint -> verifies O(1) fast-hover pose reuse
    const r_btn1 = session.scene.rectOf(key("btn_inc")) ?? @panic("btn_inc rect missing");
    const r_btn2 = session.scene.rectOf(key("btn_ctx")) ?? @panic("btn_ctx rect missing");
    const btn1_cx = r_btn1.x + r_btn1.w * 0.5;
    const btn1_cy = r_btn1.y + r_btn1.h * 0.5;
    const btn2_cx = r_btn2.x + r_btn2.w * 0.5;
    const btn2_cy = r_btn2.y + r_btn2.h * 0.5;

    const mv1 = rt.stepInputEvent(AppMsg, *session.scene, rt.RuntimeInput.moveEv(btn1_cx, btn1_cy))?;
    check(mv1.need.eql(FrameKind.Paint) && session.scene.hovered().eql(key("btn_inc")), "hover moved to btn_inc");
    const p3 = session.step(DemoApp, &app, drawDemoScene)?;
    check(p3.painted && p3.kind.eql(FrameKind.Paint), "frame 3 painted hover");

    const mv2 = rt.stepInputEvent(AppMsg, *session.scene, rt.RuntimeInput.moveEv(btn2_cx, btn2_cy))?;
    check(mv2.need.eql(FrameKind.Paint) && session.scene.hovered().eql(key("btn_ctx")), "hover moved to btn_ctx");
    const p4 = session.step(DemoApp, &app, drawDemoScene)?;
    check(p4.painted && p4.hover_fast_hit && session.scene.hover_fast_hits >= 1, "frame 4 hit O(1) fast-hover path");

    // Pointer Down + Up click on btn_inc -> fires Increment -> ChainedBonus + DelayedPing + Focus + Animate!
    * = rt.pumpInput(DemoApp, AppMsg, *session.scene, *app, rt.RuntimeInput.down(btn1_cx, btn1_cy, Button.Left), onDemoMsg, drawDemoScene)?;
    const up_res = rt.pumpInput(DemoApp, AppMsg, *session.scene, *app, rt.RuntimeInput.up(btn1_cx, btn1_cy, Button.Left), onDemoMsg, drawDemoScene)?;
    check(app.clicks == 1 && app.bonuses == 1, "click fired Increment + chained ChainedBonus");
    check(up_res.updates.timers_scheduled == 1 && session.scene.later.len == 1, "Cmds.afterMs scheduled 1 timer");
    check(session.scene.staged, "pumpInput staged refreshed draft declaration");

    // Frame 5: Warm staged-draft reuse (avoids redundant draw!)
    const p5 = session.step(DemoApp, &app, drawDemoScene)?;
    check(p5.painted && session.scene.telemetry.warm_reuses >= 1, "frame 5 reused staged draft");

    // Right-click on btn_ctx fires secondary action
    const rc_res = rt.pumpInput(DemoApp, AppMsg, *session.scene, *app, rt.RuntimeInput.down(btn2_cx, btn2_cy, Button.Right), onDemoMsg, null)?;
    check(rc_res.input.secondary_msg != null && app.secondary_hits == 1, "right-click fired SecondaryCtx");

    // Keyboard shortcut Cmd+S fires ShortcutSave + Fullscreen toggle
    const sc_res = rt.pumpInput(DemoApp, AppMsg, *session.scene, *app, rt.RuntimeInput.keyEv(KeyIn.charKey('s'), Mods{ cmd: true }), onDemoMsg, null)?;
    check(sc_res.input.key_handled && app.saves == 1, "Cmd+S fired ShortcutSave");
    const p6 = session.step(DemoApp, &app, drawDemoScene)?;
    check(p6.did_fullscreen, "fullscreen effect delivered on next step");

    // Monotonic Tick advances clock past 50ms -> fires DelayedPing timer!
    const tick_res = rt.pumpInput(DemoApp, AppMsg, *session.scene, *app, rt.RuntimeInput.tick(100_000_000), onDemoMsg, null)?;
    check(tick_res.input.timers_due == 1 && app.pings == 1 && session.scene.later.len == 0, "Tick fired due Cmds.after timer");

    // IME Preedit & Commit dispatch on focused control
    const pe_res = rt.stepInputEvent(AppMsg, *session.scene, rt.RuntimeInput.preedit("nihao", 0, 5))?;
    check(pe_res.ime_updated && session.scene.eph.preedit != null, "IME preedit updated");
    const cm_res = rt.stepInputEvent(AppMsg, *session.scene, rt.RuntimeInput.commit("你好", true))?;
    check(cm_res.ime_committed && session.scene.eph.preedit == null, "IME commit cleared preedit");

    // Scroll + Overscroll.Stretch + absorbFling + post-frame step
    const r_sc = session.scene.rectOf(key("scroll_box")) ?? @panic("scroll_box rect missing");
    const sc_cx = r_sc.x + r_sc.w * 0.5;
    const sc_cy = r_sc.y + r_sc.h * 0.5;
    const w_ev = rt.RuntimeInput.wheel(sc_cx, sc_cy, 0.0, 40.0, ScrollPhase.Began, ScrollPhase.None, true);
    const w_res = rt.stepInputEvent(AppMsg, *session.scene, w_ev)?;
    check(w_res.need.eql(FrameKind.Paint) && session.scene.scrollOf(key("scroll_box")) > 0.0, "wheel scrolled container");
    // Pull past top edge and absorb fling
    * = rt.stepInputEvent(AppMsg, *session.scene, rt.RuntimeInput.wheel(sc_cx, sc_cy, 0.0, -40.0, ScrollPhase.Changed, ScrollPhase.None, true))?;
    const absorbed = rt.absorbFling(AppMsg, *session.scene, sc_cx, sc_cy, -1200.0, false);
    check(absorbed, "absorbFling consumed edge fling into Overscroll.Stretch");

    // Deferred encode + LiveBox override + explicit encodeNow()
    session.scene.invalidate();
    const p_def = session.stepDeferred(DemoApp, &app, drawDemoScene)?;
    check(p_def.painted && !p_def.encoded_gpu, "stepDeferred skipped GPU encode");
    session.setLiveBox(0, rt.LiveBox.solid(Color{ r: 0.95, g: 0.30, b: 0.20, a: 1.0 }))?;
    const applied = session.encodeNow()?;
    check(applied == 1, "encodeNow applied LiveBox override");

    // Explicit resize + capacity reserve + trim
    const rz = rt.stepInputEvent(AppMsg, *session.scene, rt.RuntimeInput.resize(1024.0, 768.0))?;
    check(rz.need.eql(FrameKind.Relayout), "resize scheduled Relayout");
    const p_rz = session.step(DemoApp, &app, drawDemoScene)?;
    check(p_rz.layout_ran && session.scene.vp().w == 1024.0, "relayout applied new viewport");
    session.scene.reserve(128)?;
    session.scene.trim()?;
    check(session.scene.telemetry.trims == 1, "Scene.trim completed cleanly");
}

pub fn main()! {
    let dbg_alloc = std.heap.DebugAllocator(.{}).init;
    const alloc = dbg_alloc.allocator();
    testRevChoiceMemoAndHelpers(alloc)?;
    testContextMenuAndWireCodec(alloc)?;
    testMultiFrameStepInputA11yAndScroll(alloc)?;
    const leak_status = dbg_alloc.deinit();
    check(leak_status == .ok, "DebugAllocator 0 leaks");
    std.debug.print("PASS: testCapUiRuntime (0 leaks, all runtime phases verified)\n", .{});
}
