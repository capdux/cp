// Origin: Integration test suite for Phase 4 Track 4-2 `@cap/ui/ios` (ported from _ref/blood/pkg/ui/ios/ MIT commit 302a713fa5f2)
// Exercises: `IosSurface` lifecycle, Dynamic Island/notch/keyboard safe-area `IosInsets`,
// deferred touch-focus routing, drag/scroll capture cancellation, `EV_SELECT` (256) UTF-16
// selection (ASCII + CJK + surrogate-pair emoji), `IosTextFieldMirror` CJK IME preedit &
// UTF-8 budget filtering, VoiceOver A11y clipped projection + `EV_A11Y_ACTION` activation,
// `revealFocus` keyboard auto-scroll, request flags (`WantsFrame`/`WantsKeyboard`/`Snapshot`/
// `Dragging`), and `suspend`/`resumeSurface` binary snapshot round-trip + corruption rejection,
// verified with `std.heap.DebugAllocator` 0 leaks.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import {
    Color, HostEvent, Id, NO_KEY, NO_NODE, Rect, ThemeKind, key,
} from "../../packages/@cap/ui/src/gpu/abi.cp";
import { Align, BoxSpec, Insets, Overscroll, Sizing, Style } from "../../packages/@cap/ui/src/style.cp";
import { FrameKind, NO_SLOT, NodeKind } from "../../packages/@cap/ui/src/slab/slab.cp";
import { Selection } from "../../packages/@cap/ui/src/text/editCore.cp";
import { FieldBinding, FieldKind } from "../../packages/@cap/ui/src/view/events.cp";
import { A11yNode, Role } from "../../packages/@cap/ui/src/a11y.cp";
import { DragGrip, Owner } from "../../packages/@cap/ui/src/routing/authority.cp";
import { DISPLAY_HAS_NOTCH, DISPLAY_IS_PRIMARY } from "../../packages/@cap/ui/src/window/display.cp";
import { packA11yEvent } from "../../packages/@cap/ui/src/window/coreEvents.cp";
import { Cmds, Scene } from "../../packages/@cap/ui/src/runtime/index.cp";
import * as ios from "../../packages/@cap/ui/src/ios/index.cp";

enum IosAppMsg: u8 {
    Submit = 1,
    ButtonTapped = 2,
    FieldTapped = 3,
}

struct IosDemoApp {
    submits: u32 = 0,
    taps: u32 = 0,
    field_taps: u32 = 0,
    field_text: []const u8 = "Hi 你好😀!",
}

fn check(cond: bool, label: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{label});
        @panic("testCapUiIos assertion failed");
    }
}

fn fixed16(v: f32): i32 {
    return (v * 16.0) as i32;
}

fn onIosMsg(app: *IosDemoApp, msg: IosAppMsg, cmds: *Cmds<IosAppMsg>): void ! RaiiColError {
    * = cmds;
    switch (msg) {
        .Submit => { app.submits += 1; },
        .ButtonTapped => { app.taps += 1; },
        .FieldTapped => { app.field_taps += 1; },
    }
}

fn drawIosDemo(app: &IosDemoApp, sc: *Scene<IosAppMsg>): void ! RaiiColError {
    const id_root = key("ios_root");
    const id_title = key("ios_title");
    const id_btn = key("ios_btn");
    const id_scroll = key("ios_scroll");
    const id_spacer = key("ios_spacer");
    const id_field = key("ios_field");

    let root_st = Style.plain();
    root_st.bg = Color{ r: 0.08, g: 0.09, b: 0.12, a: 1.0 };
    root_st.pad = Insets.all(8.0);
    const s_root = sc.slab.decl.internStyle(NO_SLOT, root_st)?;

    let btn_st = Style.plain();
    btn_st.bg = Color{ r: 0.15, g: 0.48, b: 0.92, a: 1.0 };
    btn_st.pad = Insets.xy(10.0, 6.0);
    const s_btn = sc.slab.decl.internStyle(NO_SLOT, btn_st)?;

    let scroll_st = Style.plain();
    scroll_st.clip_children = true;
    scroll_st.overscroll = Overscroll.Stretch;
    const s_scroll = sc.slab.decl.internStyle(NO_SLOT, scroll_st)?;

    let field_st = Style.plain();
    field_st.bg = Color{ r: 0.14, g: 0.16, b: 0.20, a: 1.0 };
    field_st.pad = Insets.xy(8.0, 6.0);
    const s_field = sc.slab.decl.internStyle(NO_SLOT, field_st)?;

    // Root Col (node 0)
    const n_root = sc.slab.decl.pushNode(
        id_root, NodeKind{ .Col = Align.Start }, BoxSpec{ w: Sizing.Fill, h: Sizing.Fill, gap: 6.0 }, NO_NODE, s_root,
    )?;

    // Header label (node 1)
    * = sc.slab.decl.pushTextNode(
        id_title, NodeKind.Text, BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(24.0) }, n_root, 0, "Cap iOS Demo",
    )?;

    // Primary VoiceOver-activatable button (node 2)
    const n_btn = sc.slab.decl.pushTextNode(
        id_btn, NodeKind.Button, BoxSpec{ w: Sizing.fixed(160.0), h: Sizing.fixed(40.0) }, n_root, s_btn, "Save Draft",
    )?;
    const btn_msg_ix: u32 = sc.live_msgs.len as u32;
    sc.live_msgs.push(IosAppMsg.ButtonTapped)?;
    sc.slab.decl.msg.buf[n_btn as usize] = btn_msg_ix;

    // Scroll container (node 3) with tall spacer + single-line field below fold
    const n_scroll = sc.slab.decl.pushNode(
        id_scroll, NodeKind.Scroll, BoxSpec{ w: Sizing.Fill, h: Sizing.Fill, gap: 4.0 }, n_root, s_scroll,
    )?;
    * = sc.slab.decl.pushNode(
        id_spacer, NodeKind.Spacer, BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(360.0) }, n_scroll, 0,
    )?;

    // Editable single-line text field (node 5) inside scroll view
    const n_field = sc.slab.decl.pushTextNode(
        id_field, NodeKind.Button, BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(38.0) }, n_scroll, s_field, app.field_text,
    )?;
    const fld_msg_ix: u32 = sc.live_msgs.len as u32;
    sc.live_msgs.push(IosAppMsg.FieldTapped)?;
    sc.slab.decl.msg.buf[n_field as usize] = fld_msg_ix;
    sc.live_fields.push(FieldBinding{
        node: n_field,
        id: id_field,
        selection: Selection{ anchor: 0, caret: app.field_text.len },
        kind: FieldKind.SingleLine,
        value_len: app.field_text.len as u32,
        read_only: false,
    })?;

    sc.slab.decl.closeNode(n_scroll);
    sc.slab.decl.closeNode(n_root);
}

fn testInsetsAndDisplayMetrics() {
    const island = ios.IosInsets.iphoneDynamicIsland();
    check(island.has_dynamic_island && island.has_home_indicator, "dynamic island flags");
    check(!island.keyboardActive(), "keyboard initially inactive");
    check(island.effectiveBottom() == 34.0, "home indicator bottom");

    const cr = island.contentRect(393.0, 852.0);
    check(cr.x == 0.0 && cr.y == 59.0 && cr.w == 393.0 && cr.h == 759.0, "dynamic island contentRect");

    const with_kb = island.withKeyboard(336.0);
    check(with_kb.keyboardActive(), "keyboard active");
    check(with_kb.effectiveBottom() == 336.0, "keyboard overrides home indicator");
    const cr_kb = with_kb.contentRect(393.0, 852.0);
    check(cr_kb.h == 457.0, "keyboard shrinks content height");

    const dm = with_kb.toDisplayMetrics(393.0, 852.0);
    check((dm.flags & DISPLAY_HAS_NOTCH) != 0 && (dm.flags & DISPLAY_IS_PRIMARY) != 0, "display metrics notch+primary");
    check(dm.scale == 3.0 && dm.visible[3] == 457.0, "display metrics scale & visible height");

    const notch = ios.IosInsets.iphoneNotch();
    check(notch.top == 47.0 && !notch.has_dynamic_island, "notch preset");
    const ipad = ios.IosInsets.ipad();
    check(ipad.scale == 2.0 && ipad.bottom == 20.0, "ipad preset");
}

fn testUtf16AndTextFieldMirror(alloc: std.mem.Allocator): void ! RaiiColError {
    // "Hi 你好😀!" -> 'H'(1,1) 'i'(1,1) ' '(1,1) '你'(3,1) '好'(3,1) '😀'(4,2) '!'(1,1)
    // Total UTF-8 = 14 bytes, Total UTF-16 = 8 code units (emoji = 2 surrogate units).
    const sample = "Hi 你好😀!";
    check(sample.len == 14, "sample utf8 len");
    check(ios.utf16AtByte(sample, 0, sample.len, sample.len) == 8, "sample utf16 total = 8");
    check(ios.byteAtUtf16(sample, 0, sample.len, 0) == 0, "u16 0 -> byte 0");
    check(ios.byteAtUtf16(sample, 0, sample.len, 3) == 3, "u16 3 -> byte 3");
    check(ios.byteAtUtf16(sample, 0, sample.len, 4) == 6, "u16 4 -> byte 6 (after 你)");
    check(ios.byteAtUtf16(sample, 0, sample.len, 5) == 9, "u16 5 -> byte 9 (after 好)");
    // Requesting mid-surrogate (6 units) stops cleanly before the 4-byte emoji
    check(ios.byteAtUtf16(sample, 0, sample.len, 6) == 9, "u16 6 mid-surrogate stops at byte 9");
    check(ios.byteAtUtf16(sample, 0, sample.len, 7) == 13, "u16 7 -> byte 13 (after emoji)");
    check(ios.byteAtUtf16(sample, 0, sample.len, 8) == 14, "u16 8 -> byte 14 (end)");

    let m = ios.IosTextFieldMirror.init(alloc);
    defer m.~init();
    const fid = key("ios_field");
    m.editor_budget = 16;
    check(m.mirrorField(fid, sample, 3, 7, false)?, "mirror initial sync");
    check(std.mem.eql(u8, m.textSlice(), sample), "mirror text matches");
    check(m.sel_start_u16 == 3 && m.sel_end_u16 == 7, "mirror selection matches");

    // Active CJK preedit (`marked_active`) prevents overwriting in-progress composition on same field
    m.marked_active = true;
    check(!m.mirrorField(fid, "changed", 0, 0, false)?, "marked_active guards same field");
    m.marked_active = false;

    // App-filtered edit preserves distance from end
    check(m.mirrorField(fid, "Hi 你好!", 0, 0, true)?, "filtered edit updates mirror");
    check(m.sel_start_u16 == 5 && m.sel_end_u16 == 5, "filtered edit preserves tail=1 -> pos=5");

    // Budget and newline rejection
    check(m.shouldAcceptEdit("short text"), "within budget accepted");
    check(!m.shouldAcceptEdit("line1\nline2"), "newline rejected");
    check(!m.shouldAcceptEdit("this string exceeds 16 bytes easily"), "over budget rejected");

    // Editor zero-area A11y wire node
    const enode: A11yNode = m.toEditorA11yNode(12, 10);
    check(enode.id == fid.bits && enode.role == Role.TextField.raw(), "editor node role/id");
    check(enode.w == 0.0 && enode.h == 0.0 && enode.pos_in_set == 5 && enode.set_size == 5, "editor node zero-area + u16 range");
}

fn testSurfaceLifecycleRoutingA11ySnapshot(alloc: std.mem.Allocator): void ! RaiiColError {
    let app = IosDemoApp{};
    let surf = ios.IosSurface<IosAppMsg>.open(alloc, 64, 393.0, 852.0, ThemeKind.Dark)?;
    defer surf.~init();

    // 1. Apply Dynamic Island insets -> resizes viewport to 393 x 759
    const island = ios.IosInsets.iphoneDynamicIsland();
    check(surf.setInsets(island, 393.0, 852.0), "setInsets marks relayout");
    check(surf.window.slab.viewport_w == 393.0 && surf.window.slab.viewport_h == 759.0, "viewport shrunk to safe area");

    // 2. Two-phase stepHidden + hasUnshown + showSingleLine
    const plan1 = surf.stepHidden(IosDemoApp, &app, drawIosDemo)?;
    check(plan1.painted && surf.hasUnshown(), "stepHidden drew frame & marked unshown");
    check(surf.showSingleLine(0.0, 0)?, "showSingleLine presents frame");
    check(!surf.hasUnshown() && surf.frame_presents == 1, "unshown cleared & present counted");

    // 3. VoiceOver A11y visible() projection should include title & button with positive rects
    check(surf.a11y_nodes.len >= 2, "VoiceOver visible projected >= 2 nodes");
    const id_btn = key("ios_btn");
    const id_field = key("ios_field");
    let found_btn = false;
    let i: usize = 0;
    while (i < surf.a11y_nodes.len) : (i += 1) {
        const an = surf.a11y_nodes.buf[i];
        check(an.w > 0.0 && an.h > 0.0, "VoiceOver node has positive clipped bounds");
        if (an.id == id_btn.bits) found_btn = true;
    }
    check(found_btn, "VoiceOver projection contains Save Draft button");

    // 4. VoiceOver activation via EV_A11Y_ACTION + A11Y_ACT_PRESS dispatches ButtonTapped
    const a11y_ev = packA11yEvent(ios.A11Y_ACT_PRESS, id_btn, 1_000_000);
    const a11y_res = surf.routeEvent(IosDemoApp, *app, a11y_ev, "", onIosMsg, null)?;
    check(a11y_res.handled && a11y_res.a11y_activated && app.taps == 1, "VoiceOver press activates button");

    // 5. Touch-focus deferral on single-line field:
    // Down on field holds focus (does not focus immediately), scroll cancels tap, clean tap focuses!
    const field_r = surf.window.rectOf(id_field) ?? Rect.zero();
    check(field_r.w > 0.0 && field_r.h > 0.0, "field has laid out rect");
    const fx = fixed16(field_r.x + 12.0);
    const fy = fixed16(field_r.y + 12.0);
    const down_f = HostEvent{ kind: ios.EV_DOWN, mods: 0, a: fx, b: fy, t_ns: 2_000_000 };
    const down_res = surf.routeEvent(IosDemoApp, *app, down_f, "", onIosMsg, null)?;
    check(down_res.handled && down_res.deferred_focus, "touch down on plain field defers focus");
    check(surf.window.eph.focus.isNone(), "field not focused yet while touch undecided");

    // Simulate pan-scroll cancelling held touch (user scrolled instead of tapping field)
    const scr_ev = HostEvent{ kind: ios.EV_SCROLL, mods: 0, a: 0, b: fixed16(-24.0), t_ns: 2_500_000 };
    * = surf.routeEvent(IosDemoApp, *app, scr_ev, "", onIosMsg, null)?;
    check(surf.window.eph.held_field_tap == null, "EV_SCROLL clears held field tap");
    check(surf.window.eph.focus.isNone(), "scroll over field never popped soft keyboard");

    // Now focus the field explicitly + verify EV_SELECT UTF-16 selection & pushEditor()
    * = surf.window.eph.focusTo(id_field);
    const sel_ev = HostEvent{ kind: ios.EV_SELECT, mods: 0, a: 3, b: 7, t_ns: 3_000_000 };
    const sel_res = surf.routeEvent(IosDemoApp, *app, sel_ev, "", onIosMsg, null)?;
    check(sel_res.handled && sel_res.selection_changed, "EV_SELECT updated focused field selection");
    check(surf.mirror.wants_keyboard && surf.mirror.sel_start_u16 == 3 && surf.mirror.sel_end_u16 == 7, "mirror synced UTF-16 selection (3..7)");

    // Present frame with focused field -> pushEditor emits zero-area TextField node with UTF-16 range
    * = surf.frame(IosDemoApp, &app, drawIosDemo)?;
    const ed_node = surf.last_editor_node ?? A11yNode{
        id: 0, parent: 0, x: -1.0, y: -1.0, w: -1.0, h: -1.0,
        label_at: 0, label_len: 0, value_at: 0, value_len: 0,
        pos_in_set: 0, set_size: 0, role: 0, flags: 0, reserved: 0, pad: 0,
    };
    check(ed_node.id == id_field.bits && ed_node.role == Role.TextField.raw(), "pushEditor emitted focused field");
    check(ed_node.w == 0.0 && ed_node.h == 0.0, "pushEditor zero-area wire sentinel");
    check(ed_node.pos_in_set == 3 && ed_node.set_size == 7, "pushEditor carries UTF-16 selection 3..7");

    // 6. Keyboard shrinks viewport -> revealFocus auto-scrolls ancestor Scroll container!
    const kb_insets = island.withKeyboard(336.0);
    check(surf.setInsets(kb_insets, 393.0, 852.0), "keyboard inset shrinks surface");
    * = surf.frame(IosDemoApp, &app, drawIosDemo)?;
    const id_scroll = key("ios_scroll");
    check(surf.window.scrollOf(id_scroll) > 0.0, "revealFocus scrolled field into keyboard-visible viewport");

    // 7. Request flags: WantsFrame | WantsKeyboard | (budget << 8) | Snapshot | Dragging
    surf.window.eph.drag = DragGrip{
        owner: Owner{ key: id_btn.bits, gen: 1 },
        window: 1,
        epoch: 1,
        rect: Rect.init(0.0, 0.0, 100.0, 40.0),
        start_x: 10.0,
        start_y: 10.0,
    };
    surf.window.pending = FrameKind.Paint;
    const req = surf.requests(1024, true);
    check((req & ios.REQ_WANTS_FRAME) != 0, "REQ_WANTS_FRAME set");
    check((req & ios.REQ_WANTS_KEYBOARD) != 0, "REQ_WANTS_KEYBOARD set");
    check((req & ios.REQ_SNAPSHOT) != 0, "REQ_SNAPSHOT set");
    check((req & ios.REQ_DRAGGING) != 0, "REQ_DRAGGING set");
    check((req >> 8) == 1024, "upper 24 bits encode editor byte budget");
    surf.window.eph.drag = null;

    // 8. Stale EV_TICK dropped; EV_PREEDIT & EV_COMMIT update marked_active; EV_BLUR clears touch
    const stale_tick = HostEvent{ kind: ios.EV_TICK, mods: 0, a: 0, b: 0, t_ns: 100 };
    const stale_res = surf.routeEvent(IosDemoApp, *app, stale_tick, "", onIosMsg, null)?;
    check(!stale_res.handled, "stale EV_TICK ignored");
    const pre_ev = HostEvent{ kind: ios.EV_PREEDIT, mods: 0, a: 0, b: 6, t_ns: 4_000_000 };
    * = surf.routeEvent(IosDemoApp, *app, pre_ev, "nihao", onIosMsg, null)?;
    check(surf.mirror.marked_active, "EV_PREEDIT sets marked_active");
    const com_ev = HostEvent{ kind: ios.EV_COMMIT, mods: 1, a: 6, b: 0, t_ns: 4_500_000 };
    * = surf.routeEvent(IosDemoApp, *app, com_ev, "你好", onIosMsg, null)?;
    check(!surf.mirror.marked_active, "EV_COMMIT clears marked_active");

    // Background tap-up blurs active focus
    const bg_down = HostEvent{ kind: ios.EV_DOWN, mods: 0, a: fixed16(350.0), b: fixed16(12.0), t_ns: 5_000_000 };
    const bg_down_res = surf.routeEvent(IosDemoApp, *app, bg_down, "", onIosMsg, null)?;
    check(bg_down_res.deferred_focus && !surf.window.eph.focus.isNone(), "background down holds focus during undecided touch");
    const bg_up = HostEvent{ kind: ios.EV_UP, mods: 0, a: fixed16(350.0), b: fixed16(12.0), t_ns: 5_100_000 };
    const bg_up_res = surf.routeEvent(IosDemoApp, *app, bg_up, "", onIosMsg, null)?;
    check(bg_up_res.blur_dispatched && surf.window.eph.focus.isNone(), "background tap-up blurs focus");

    // 9. Suspend & Resume binary snapshot round-trip + corruption rejection
    * = surf.window.eph.focusTo(id_field);
    surf.mirror.sel_start_u16 = 3;
    surf.mirror.sel_end_u16 = 7;
    let snap = OwnedBytes.init(alloc);
    defer snap.~init();
    const payload_in = "draft:ios-session-v1";
    surf.suspendSurface(payload_in, *snap)?;
    check(surf.suspended && snap.len > 48, "suspend encoded non-empty snapshot");

    // Restore into a brand-new IosSurface instance
    let surf2 = ios.IosSurface<IosAppMsg>.open(alloc, 64, 100.0, 100.0, ThemeKind.Dark)?;
    defer surf2.~init();
    let payload_out = OwnedBytes.init(alloc);
    defer payload_out.~init();
    check(surf2.resumeSurface(snap.asSlice(), *payload_out)?, "resumeSurface accepted valid snapshot");
    check(std.mem.eql(u8, payload_out.asSlice(), payload_in), "snapshot app payload round-tripped");
    check(surf2.insets.eql(kb_insets), "snapshot insets round-tripped");
    check(surf2.window.slab.viewport_w == 393.0 && surf2.window.slab.viewport_h == 457.0, "snapshot viewport round-tripped");
    check(surf2.window.eph.focus.eql(id_field), "snapshot focus round-tripped");
    check(surf2.mirror.sel_start_u16 == 3 && surf2.mirror.sel_end_u16 == 7, "snapshot UTF-16 selection round-tripped");
    check(surf2.window.scrollOf(id_scroll) > 0.0, "snapshot scroll offset round-tripped");

    // Corrupted byte fails FNV-1a checksum cleanly
    let bad = OwnedBytes.init(alloc);
    defer bad.~init();
    bad.appendSlice(snap.asSlice())?;
    bad.buf[12] ^= 0xFF;
    check(!(surf2.resumeSurface(bad.asSlice(), *payload_out)?), "corrupted snapshot rejected");
    check(!(surf2.resumeSurface("short", *payload_out)?), "truncated snapshot rejected");
}

pub fn main()! {
    let gpa = std.heap.DebugAllocator(.{}){};
    const alloc = gpa.allocator();
    testInsetsAndDisplayMetrics();
    testUtf16AndTextFieldMirror(alloc)?;
    testSurfaceLifecycleRoutingA11ySnapshot(alloc)?;
    check(gpa.deinit() == .ok, "DebugAllocator 0-leak check");
    std.debug.print("PASS testCapUiIos (all assertions passed, 0 leaks)\n", .{});
}
