// Comprehensive test suite for `@cap/ui/android` (Phase 4 Track 4-1):
// Exercises `AndroidSurface` lifecycle, `AndroidInsets` & `Edges` safe-area/IME padding,
// display scale & frame-rate hints, touch/scroll/fling/predictive-back routing, TalkBack
// `projectReader` / `ReaderAction` / `scrollPage` / `readerEnabled`, `AndroidEditor` IME &
// UTF-16 <-> UTF-8 cursor/selection sync & `ImeFollow`, and generational handle + snapshot
// round-trip. Runs under `std.heap.DebugAllocator` enforcing ZERO memory leaks.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    HostEvent, Id, NO_KEY, QUAD_FIELD_MARK, QuadInst, Rect, ThemeKind, absF32, key,
} from "../../packages/@cap/ui/src/gpu/abi.cp";
import { BoxSpec, Insets as UiInsets, Sizing, Style } from "../../packages/@cap/ui/src/style.cp";
import { A11yNode, Role } from "../../packages/@cap/ui/src/a11y.cp";
import { View } from "../../packages/@cap/ui/src/view/builder.cp";
import {
    EV_DOWN, EV_KEY, EV_RESIZE, EV_SCROLL, EV_TICK, EV_UP,
    HOST_KEY_ESCAPE, packA11yEvent,
} from "../../packages/@cap/ui/src/window/coreEvents.cp";
import { Cmds } from "../../packages/@cap/ui/src/runtime/helpers.cp";
import { Scene } from "../../packages/@cap/ui/src/runtime/stepCore.cp";
import {
    ANDROID_SNAPSHOT_MAGIC, AndroidEditor, AndroidFrameRate, AndroidHandleTable,
    AndroidInsets, AndroidSurface, AndroidViewHostState, BACK_CANCEL, BACK_COMMIT,
    BACK_PROGRESS, BACK_START, CUSTOM, DISMISS, EDITOR_ACTION_BG_RGB, EDITOR_ACTION_FOLLOW_CARET,
    EDITOR_ACTION_HOLD_IME, EDITOR_ACTION_IME_FOLLOW, EDITOR_ACTION_SWIPE_DISMISS,
    EDITOR_ACTION_TOP_INSET, EDITOR_SPAN_MEDIUM, EDITOR_TAP_BYTES, EDITOR_WIRE_HEADER_BYTES,
    EDGES_WIRE_BYTES, EV_ACCESS, EV_ACCESS_ACTION, EV_BACK, EV_DISPLAY_RATE, EV_EDIT, EV_EDGES,
    EV_EDITOR_DISMISS, EV_EDITOR_HEIGHT, EV_EDITOR_READY, EV_IME, EV_PINCH, EV_SUBMIT,
    EV_TEXT_SCALE, EXPAND, EditResultKind, EditorSpan, EditorTap, Edges, EncodedFrameRate,
    FALLBACK_DISPLAY_SCALE, FocusFade, IME_FOLLOW_SCALE, ImeFollow, Keyboard, LONG_CLICK,
    MAX_TEXT_RUN_PX, MOD_NON_FINGER, REQ_BACK, REQ_BACK_PREVIEW, REQ_CAPTURE, REQ_HANDLED,
    REQ_SNAPSHOT, REQ_STOP_FLING, REQ_WANTS_FRAME, REQ_WANTS_KEYBOARD, ReaderAction, ReturnKey,
    SCROLL_BACKWARD, SCROLL_FORWARD, SET_PROGRESS, SET_TEXT, ScrollVelocity, TEXT_SCALE_CURVE_BYTES,
    bindFontAsset, decodeAccessAction, decodeBackPreview, decodeImeSample, decodePinch,
    decodeSubmitEvent, encodeBackPreview, encodeEditPayload, encodeFrameRate,
    encodeLinearTextScaleCurve, encodeScrollVelocity, maxTextRunDpForScale, scaledSize,
    scrollVelocity, selectionFromUtf16, selectionToUtf16, stripNonFinger, utf16ToUtf8Offset,
    utf8ToUtf16Offset,
} from "../../packages/@cap/ui/src/android/index.cp";
import {
    loadU32Le, loadU64Le, storeU32Le, storeU64Le,
} from "../../packages/@cap/ui/src/android/view.cp";

fn assertTrue(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        @panic("testCapUiAndroid assertion failed");
    }
}

fn approx(a: f32, b: f32, eps: f32): bool {
    return absF32(a - b) <= eps;
}

// ============================================================================
// Test App & Draw/Update Callbacks
// ============================================================================

enum AndroidMsg: u8 {
    Tap = 0,
    Dismiss = 1,
    Tick = 2,
}

struct TestApp {
    taps: u32 = 0,
    dismisses: u32 = 0,
    editor: AndroidEditor,

    static fn init(alloc: std.mem.Allocator): TestApp {
        return TestApp{ editor: AndroidEditor.init(alloc) };
    }
    fn deinit(*_) { _.editor.deinit(); }
    ~init() { _.deinit(); }
}

fn drawAppView(app: &TestApp, v: *View<AndroidMsg>): void ! RaiiColError {
    const root_style = v.style(Style.plain().withPadAll(8.0))?;
    const g = v.openCol("root", BoxSpec.fill().withGap(8.0).withStyle(root_style))?;
    v.text("heading", "Cap Android Surface", v.style(Style.plain())?)?;
    v.button("action_btn", "Submit", AndroidMsg.Tap)?;
    app.editor.declare(AndroidMsg, v, "composer", "Message", Style.plain())?;
    assertTrue(v.tryEnd(g), "close root col");
}

fn drawSceneMinimal(app: &TestApp, w: *Scene<AndroidMsg>): void ! RaiiColError {
    * = app.taps;
    w.slab.decl.clear();
}

fn onAndroidMsg(app: *TestApp, msg: AndroidMsg, cmds: *Cmds<AndroidMsg>): void ! RaiiColError {
    * = cmds;
    switch (msg) {
        .Tap => app.taps += 1,
        .Dismiss => app.dismisses += 1,
        .Tick => {},
    }
}

// ============================================================================
// 1. Insets, Edges, Display Scale, Text Scale Curve, Pinch & Back Preview
// ============================================================================

fn testInsetsDisplayScaleAndViewWire(alloc: std.mem.Allocator) {
    * = alloc;
    // AndroidInsets sanitization (negative, -0.0, NaN, +Inf)
    const dirty = AndroidInsets.init(-12.0, 24.0, std.math.nan(f32), std.math.inf(f32));
    const clean = dirty.sanitize();
    assertTrue(clean.left == 0.0 && clean.top == 24.0 && clean.right == 0.0 && clean.bottom == 0.0, "sanitize insets");

    // Edges wire encode/decode & overlap-free combined()
    const edges = Edges{
        status: AndroidInsets.init(0.0, 28.0, 0.0, 0.0),
        navigation: AndroidInsets.init(0.0, 0.0, 0.0, 48.0),
        cutout: AndroidInsets.init(0.0, 36.0, 0.0, 0.0),
        ime: AndroidInsets.init(0.0, 0.0, 0.0, 312.5),
    };
    let ebuf: [EDGES_WIRE_BYTES]u8 = [0; EDGES_WIRE_BYTES];
    assertTrue(edges.encode(ebuf[0..EDGES_WIRE_BYTES]), "edges encode");
    const dec_edges = Edges.decode(ebuf[0..EDGES_WIRE_BYTES]) orelse @panic("edges decode");
    assertTrue(dec_edges.eql(edges), "edges roundtrip equal");
    const comb = dec_edges.combined();
    assertTrue(approx(comb.top, 36.0, 0.01) && approx(comb.bottom, 312.5, 0.01), "edges combined max");
    assertTrue(Edges.decode(ebuf[0..16]) == null, "short edges rejected");

    // Scroll velocity encode/decode & dp conversion
    let vbuf: [8]u8 = [0; 8];
    assertTrue(encodeScrollVelocity(120.0, -480.0, vbuf[0..8]), "vel encode");
    const vel = scrollVelocity(vbuf[0..8]);
    assertTrue(approx(vel.vx, 120.0, 0.01) && approx(vel.vy, -480.0, 0.01), "vel decode");
    const vdp = vel.toDp(2.0);
    assertTrue(approx(vdp.vx, 60.0, 0.01) && approx(vdp.vy, -240.0, 0.01), "vel toDp");
    assertTrue(scrollVelocity(vbuf[0..4]).eql(ScrollVelocity{}), "short vel zero");

    // Display scale -> maxTextRunDpForScale
    assertTrue(approx(maxTextRunDpForScale(2.0), MAX_TEXT_RUN_PX / 2.0, 0.01), "scale 2.0");
    assertTrue(approx(maxTextRunDpForScale(0.25), MAX_TEXT_RUN_PX / 0.5, 0.01), "scale clamped to MIN 0.5");
    assertTrue(approx(maxTextRunDpForScale(0.0), MAX_TEXT_RUN_PX / FALLBACK_DISPLAY_SCALE, 0.01), "scale 0 fallback");
    assertTrue(approx(maxTextRunDpForScale(std.math.nan(f32)), MAX_TEXT_RUN_PX / FALLBACK_DISPLAY_SCALE, 0.01), "scale NaN fallback");

    // Frame rate encoding
    assertTrue(encodeFrameRate(AndroidFrameRate.Auto).eql(EncodedFrameRate{ kind: 0, milli_hz: 0 }), "rate Auto");
    assertTrue(encodeFrameRate(AndroidFrameRate.Low).eql(EncodedFrameRate{ kind: 1, milli_hz: 0 }), "rate Low");
    assertTrue(encodeFrameRate(AndroidFrameRate.Normal).eql(EncodedFrameRate{ kind: 2, milli_hz: 0 }), "rate Normal");
    assertTrue(encodeFrameRate(AndroidFrameRate.High).eql(EncodedFrameRate{ kind: 3, milli_hz: 0 }), "rate High");
    assertTrue(encodeFrameRate(AndroidFrameRate.fixed(120.0)).eql(EncodedFrameRate{ kind: 4, milli_hz: 120_000 }), "rate 120Hz");
    assertTrue(encodeFrameRate(AndroidFrameRate.fixed(-5.0)).eql(EncodedFrameRate{ kind: 0, milli_hz: 0 }), "negative Hz -> Auto");

    // sp-to-dp curve interpolation
    let curve: [TEXT_SCALE_CURVE_BYTES]u8 = [0; TEXT_SCALE_CURVE_BYTES];
    assertTrue(encodeLinearTextScaleCurve(1.25, curve[0..TEXT_SCALE_CURVE_BYTES]), "curve encode");
    assertTrue(approx(scaledSize(curve[0..TEXT_SCALE_CURVE_BYTES], 16.0), 20.0, 0.01), "scaledSize 16sp");
    assertTrue(approx(scaledSize(curve[0..TEXT_SCALE_CURVE_BYTES], 16.5), 20.625, 0.01), "scaledSize 16.5sp interp");
    assertTrue(approx(scaledSize(curve[0..TEXT_SCALE_CURVE_BYTES], 120.0), 150.0, 0.01), "scaledSize >=100sp");

    // Predictive Back preview, IME sample, Pinch sample, stripNonFinger
    const bp_ev = encodeBackPreview(BACK_PROGRESS, 0.425, 0, 5_000_000);
    const bp = decodeBackPreview(bp_ev) orelse @panic("back preview decode");
    assertTrue(bp.phase == BACK_PROGRESS && approx(bp.progress, 0.425, 0.001) && bp.edge == 0, "back preview roundtrip");

    let upper_buf: [4]u8 = [0; 4];
    storeU32Le(upper_buf[0..4], 0, 300 * 16);
    const ime_ev = HostEvent{ kind: EV_IME, mods: 1, a: 150 * 16, b: 0, t_ns: 100 };
    const ime = decodeImeSample(ime_ev, upper_buf[0..4]) orelse @panic("ime decode");
    assertTrue(ime.animating && approx(ime.height_dp, 150.0, 0.01) && approx(ime.upper_dp, 300.0, 0.01), "ime sample");

    const ratio_bits: u32 = @bitCast(1.5 as f32);
    const pinch_ev = HostEvent{ kind: EV_PINCH, mods: ratio_bits, a: 200 * 16, b: 300 * 16, t_ns: 200 };
    const pinch = decodePinch(pinch_ev, "") orelse @panic("pinch decode");
    assertTrue(pinch.is_start && approx(pinch.ratio, 1.5, 0.01) && approx(pinch.focus_x, 200.0, 0.01), "pinch start");

    const nf_ev = HostEvent{ kind: EV_DOWN, mods: MOD_NON_FINGER | 2, a: 16, b: 32, t_ns: 300 };
    const stripped = stripNonFinger(nf_ev);
    assertTrue((stripped.mods & MOD_NON_FINGER) == 0 && stripped.mods == 2, "stripNonFinger clears bit 23");
}

// ============================================================================
// 2. AndroidEditor: UTF-16 <-> UTF-8 Sync, Receive/Conflict, ImeFollow & Wire
// ============================================================================

fn testAndroidEditorAndIme(alloc: std.mem.Allocator) {
    // UTF-16 <-> UTF-8 with ASCII + 3-byte BMP ("中") + 4-byte emoji surrogate pair ("😀")
    const sample = "a\xE4\xB8\xAD\xF0\x9F\x98\x80z"; // len = 1 + 3 + 4 + 1 = 9 UTF-8 bytes; UTF-16 units = 1 + 1 + 2 + 1 = 5
    assertTrue(utf8ToUtf16Offset(sample, 0) == 0, "u8->u16 0");
    assertTrue(utf8ToUtf16Offset(sample, 1) == 1, "u8->u16 after a");
    assertTrue(utf8ToUtf16Offset(sample, 4) == 2, "u8->u16 after CJK");
    assertTrue(utf8ToUtf16Offset(sample, 8) == 4, "u8->u16 after emoji");
    assertTrue(utf8ToUtf16Offset(sample, 9) == 5, "u8->u16 end");

    assertTrue(utf16ToUtf8Offset(sample, 1) == 1, "u16->u8 1");
    assertTrue(utf16ToUtf8Offset(sample, 2) == 4, "u16->u8 2");
    assertTrue(utf16ToUtf8Offset(sample, 3) == 4, "u16->u8 mid-surrogate snaps safely");
    assertTrue(utf16ToUtf8Offset(sample, 4) == 8, "u16->u8 after emoji");
    assertTrue(utf16ToUtf8Offset(sample, 5) == 9, "u16->u8 end");

    let ed = AndroidEditor.init(alloc);
    defer ed.deinit();
    ed.keyboard = Keyboard.Message;
    ed.action = ReturnKey.Send;
    ed.max_height = 140.0;
    ed.top_inset = 12.0;
    ed.swipe_dismiss = true;
    ed.follow_caret = true;
    ed.caret_rgb = 0x33AAFF;
    ed.bg_rgb = 0x101820;
    ed.ime_follow = ImeFollow.follow(0.75);
    ed.setPlaceholder("Type a reply...") catch @panic("placeholder");
    ed.setUtf16(sample, 1, 4) catch @panic("setUtf16");
    assertTrue(ed.revision == 1, "revision incremented");
    assertTrue(ed.selection.anchor == 1 && ed.selection.caret == 8, "setUtf16 byte selection");
    const u16_sel = ed.utf16Selection();
    assertTrue(u16_sel.anchor == 1 && u16_sel.caret == 4, "utf16Selection roundtrip");
    assertTrue(ed.syncSelectionUtf16(2, 5), "syncSelectionUtf16 updated");
    assertTrue(ed.selection.anchor == 4 && ed.selection.caret == 9, "synced selection bytes");

    const fid = key("composer");
    // Valid EV_EDIT at matching revision -> Applied
    let pay_ok = encodeEditPayload(alloc, fid, ed.revision, "hello cp") catch @panic("enc edit");
    defer pay_ok.deinit();
    const ev_ok = HostEvent{ kind: EV_EDIT, mods: 0, a: 0, b: 8, t_ns: 1000 };
    let res_ok = ed.receiveChecked(fid, ev_ok, pay_ok.asSlice()) catch @panic("recv ok");
    defer res_ok.deinit();
    assertTrue(res_ok.isApplied(), "EV_EDIT applied");
    assertTrue(std.mem.eql(u8, ed.text(), "hello cp"), "editor text updated");

    // Stale revision EV_EDIT -> Conflict with full snapshot, leaving model intact
    let pay_stale = encodeEditPayload(alloc, fid, 0, "stale draft") catch @panic("enc stale");
    defer pay_stale.deinit();
    let res_conf = ed.receiveChecked(fid, ev_ok, pay_stale.asSlice()) catch @panic("recv stale");
    defer res_conf.deinit();
    assertTrue(res_conf.isConflict() && res_conf.revision == 0, "stale revision returns Conflict");
    assertTrue(std.mem.eql(u8, res_conf.conflictText(), "stale draft"), "conflict carries full snapshot");
    assertTrue(std.mem.eql(u8, ed.text(), "hello cp"), "model unchanged on conflict");

    // EV_EDITOR_HEIGHT clamping on Message keyboard
    let pay_h = encodeEditPayload(alloc, fid, ed.revision, "") catch @panic("enc height");
    defer pay_h.deinit();
    const ev_h = HostEvent{ kind: EV_EDITOR_HEIGHT, mods: 0, a: 200 * 16, b: 0, t_ns: 2000 };
    assertTrue(ed.receive(fid, ev_h, pay_h.asSlice()) catch @panic("recv height"), "height applied");
    assertTrue(approx(ed.height, 140.0, 0.01), "height clamped to max_height");

    // EV_SUBMIT decode
    const ev_sub = HostEvent{ kind: EV_SUBMIT, mods: 0, a: 2, b: 0, t_ns: 2500 };
    const sub = decodeSubmitEvent(ev_sub, pay_h.asSlice()) orelse @panic("submit decode");
    assertTrue(sub.field.eql(fid) && sub.revision == ed.revision && sub.action_code == 2, "EV_SUBMIT decoded");

    // ImeFollow wire encode/decode & NaN/-Inf/+Inf clamping
    const fw = ImeFollow.follow(0.5).encode();
    assertTrue((fw & 0xFF) == 1 && (fw >> 16) == 5000, "ImeFollow.Follow(0.5) = 5000");
    const fdec = ImeFollow.decode(fw) orelse @panic("ImeFollow decode");
    assertTrue(fdec.eql(ImeFollow.follow(0.5)), "ImeFollow roundtrip");
    assertTrue((ImeFollow.follow(std.math.nan(f32)).encode() >> 16) == 0, "NaN -> 0");
    assertTrue((ImeFollow.follow(std.math.inf(f32)).encode() >> 16) == IME_FOLLOW_SCALE, "+Inf -> 10000");
    assertTrue(ImeFollow.FinishHidden.encode() == 2 && ImeFollow.FinishShown.encode() == 3 && ImeFollow.HideWhileHeld.encode() == 4, "ImeFollow modes");

    // Password masking (UTF-8 scalars -> '•')
    let pw = AndroidEditor.init(alloc);
    defer pw.deinit();
    pw.keyboard = Keyboard.Password;
    pw.set("a\xE4\xB8\xAD!", 0, 0) catch @panic("pw set");
    let masked = pw.display(alloc) catch @panic("pw display");
    defer masked.deinit();
    assertTrue(std.mem.eql(u8, masked.asSlice(), "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2"), "Password masks 3 scalars");

    // EditorTap encode/decode & validation
    const tap = EditorTap{
        field: fid, revision: 3, local_x: 14.5, local_y: 22.0, field_w: 300.0, viewport_h: 96.0,
        began_ms: 1000, ended_ms: 1080, utf8_offset: 5, on_last_visible_line: true,
    };
    let tbuf: [EDITOR_TAP_BYTES]u8 = [0; EDITOR_TAP_BYTES];
    assertTrue(tap.encode(tbuf[0..EDITOR_TAP_BYTES]), "tap encode");
    const tdec = EditorTap.decode(tbuf[0..EDITOR_TAP_BYTES]) orelse @panic("tap decode");
    assertTrue(tdec.field.eql(fid) && tdec.on_last_visible_line && tdec.utf8_offset == 5, "tap roundtrip");
    storeU64Le(tbuf[0..EDITOR_TAP_BYTES], 0, 0);
    assertTrue(EditorTap.decode(tbuf[0..EDITOR_TAP_BYTES]) == null, "zero field tap rejected");
}

// ============================================================================
// 3. AndroidSurface Lifecycle, Routing, Overlay, TalkBack & Snapshot Round-Trip
// ============================================================================

fn testSurfaceLifecycleTalkBackAndSnapshot(alloc: std.mem.Allocator) {
    // Generational Handle Table (non-zero, ABA safe)
    let table = AndroidHandleTable.init();
    const h1 = table.open();
    assertTrue(h1 != 0 && table.isLive(h1) && table.live_count == 1, "handle opened");
    assertTrue(table.close(h1) && !table.isLive(h1), "handle closed");
    const h2 = table.open();
    assertTrue(h2 != 0 && h2 != h1 && table.isLive(h2), "reused slot increments generation (no ABA)");

    let host = AndroidViewHostState.init(alloc);
    defer host.deinit();
    host.setDisplayScale(3.0);
    assertTrue(bindFontAsset(*host, h2, 0, "fonts/inter.ttf", 500, false) catch @panic("font"), "bindFont ok");
    assertTrue(!(bindFontAsset(*host, 0, 0, "fonts/inter.ttf", 500, false) catch @panic("font0")), "zero handle font fails");

    let app = TestApp.init(alloc);
    defer app.deinit();
    app.editor.keyboard = Keyboard.Message;
    app.editor.top_inset = 8.0;
    app.editor.ime_follow = ImeFollow.follow(0.5);
    app.editor.bg_rgb = 0x112233;
    app.editor.set("Hello Android", 0, 5) catch @panic("ed set");
    app.editor.pushSpan(EditorSpan{ start: 0, end: 5, rgb: 0xFFCC00, flags: EDITOR_SPAN_MEDIUM }) catch @panic("span");

    let surface = AndroidSurface<AndroidMsg>.open(alloc, 64, ThemeKind.Dark) catch @panic("surface open");
    defer surface.deinit();
    surface.handle_gen = 7;

    // Resize + stepWithView + show
    let view = View<AndroidMsg>.init(alloc, 64, 360.0, 800.0) catch @panic("view init");
    defer view.deinit();
    surface.route(TestApp, *app, HostEvent{ kind: EV_RESIZE, mods: 0, a: 360 * 16, b: 800 * 16, t_ns: 1_000_000 }, "", onAndroidMsg, null) catch @panic("resize route");
    const plan = surface.stepWithView(TestApp, &app, *view, drawAppView, &host, h2) catch @panic("stepWithView");
    assertTrue(plan.painted && surface.hasUnshown(), "initial frame painted and unshown");

    // Editor overlay & serialization
    const field_id = key("root").child("composer");
    surface.scene.eph.focus = field_id;
    // Inject a synthetic QUAD_FIELD_MARK quad to verify overlay strips it
    surface.scratch.fb.quads.push(QuadInst{
        rect: [0.0, 0.0, 10.0, 20.0], clip: [0.0, 0.0, 0.0, 0.0], kind: 0, flags: QUAD_FIELD_MARK,
        radii: [0.0, 0.0, 0.0, 0.0], border: [0.0, 0.0, 0.0, 0.0], fill: [1.0, 1.0, 1.0, 1.0],
        second_ink: [0.0, 0.0, 0.0, 0.0], shadow: [0.0, 0.0, 0.0, 0.0],
    }) catch @panic("push mark quad");
    const q_before = surface.scratch.fb.quads.len;
    assertTrue(surface.overlay(field_id), "overlay active on focused field");
    assertTrue(surface.scratch.fb.quads.len == q_before - 1, "overlay stripped QUAD_FIELD_MARK");

    // EV_EDITOR_READY marks platform_editor_drawn
    const ready_ev = HostEvent{
        kind: EV_EDITOR_READY, mods: 0,
        a: @bitCast((field_id.bits & 0xFFFF_FFFF) as u32),
        b: @bitCast(((field_id.bits >> 32) & 0xFFFF_FFFF) as u32),
        t_ns: 2_000_000,
    };
    surface.route(TestApp, *app, ready_ev, "", onAndroidMsg, null) catch @panic("editor ready route");
    assertTrue(surface.scene.platform_editor_drawn.eql(field_id), "platform_editor_drawn recorded");

    // Serialize editor wire record (size query then write)
    const need_sz = surface.writeEditor(&app.editor, field_id, "");
    assertTrue(need_sz > EDITOR_WIRE_HEADER_BYTES, "editor wire size > 96");
    let wbuf = OwnedBytes.init(alloc);
    defer wbuf.deinit();
    wbuf.reserve(need_sz) catch @panic("wbuf reserve");
    let zi: usize = 0;
    while (zi < need_sz) : (zi += 1) { wbuf.appendByte(0) catch @panic("wbuf fill"); }
    const wrote = surface.writeEditor(&app.editor, field_id, wbuf.asMutSlice());
    assertTrue(wrote == need_sz, "editor wire exact write");
    assertTrue(loadU64Le(wbuf.asSlice(), 0) == field_id.bits, "wire field id matches");
    const action_word = loadU32Le(wbuf.asSlice(), 76);
    assertTrue((action_word & EDITOR_ACTION_TOP_INSET) != 0, "wire top_inset flag");
    assertTrue((action_word & EDITOR_ACTION_IME_FOLLOW) != 0, "wire ime_follow flag");
    assertTrue((action_word & EDITOR_ACTION_BG_RGB) != 0, "wire bg_rgb flag");

    // Show frame -> host records display scale max_dp = 2048 / 3.0
    assertTrue(surface.show(*host, h2) catch @panic("show"), "show presented");
    assertTrue(host.present_count == 1 && approx(host.last_max_run_dp, MAX_TEXT_RUN_PX / 3.0, 0.05), "host saw 3x max_run_dp");
    assertTrue(approx(surface.scene.eph.pixel_scale, 3.0, 0.01), "scene pixel_scale applied");

    // Display rate event, edges routing, predictive back routing, scroll velocity
    surface.route(TestApp, *app, HostEvent{ kind: EV_DISPLAY_RATE, mods: 0, a: 120_000, b: 120_000, t_ns: 3_000_000 }, "", onAndroidMsg, null) catch @panic("rate route");
    assertTrue(approx(surface.scene.displayHz(), 120.0, 0.1) && approx(surface.scene.peakDisplayHz(), 120.0, 0.1), "EV_DISPLAY_RATE updated");

    let ebuf: [EDGES_WIRE_BYTES]u8 = [0; EDGES_WIRE_BYTES];
    assertTrue((Edges{ status: AndroidInsets.init(0.0, 32.0, 0.0, 0.0), ime: AndroidInsets.init(0.0, 0.0, 0.0, 280.0) }).encode(ebuf[0..EDGES_WIRE_BYTES]), "edges enc");
    surface.route(TestApp, *app, HostEvent{ kind: EV_EDGES, mods: 0, a: 1000, b: 0, t_ns: 4_000_000 }, ebuf[0..EDGES_WIRE_BYTES], onAndroidMsg, null) catch @panic("edges route");
    assertTrue(approx(surface.insets.top, 32.0, 0.01) && approx(surface.insets.bottom, 280.0, 0.01), "EV_EDGES updated surface insets");

    surface.route(TestApp, *app, encodeBackPreview(BACK_START, 0.1, 1, 5_000_000), "", onAndroidMsg, null) catch @panic("back start");
    surface.route(TestApp, *app, encodeBackPreview(BACK_COMMIT, 1.0, 1, 6_000_000), "", onAndroidMsg, null) catch @panic("back commit");
    assertTrue(surface.last_back_phase == BACK_COMMIT && approx(surface.last_back_progress, 1.0, 0.01) && surface.last_back_edge == 1, "EV_BACK tracked");

    let vbuf: [8]u8 = [0; 8];
    assertTrue(encodeScrollVelocity(0.0, -960.0, vbuf[0..8]), "scroll vel");
    surface.route(TestApp, *app, HostEvent{ kind: EV_SCROLL, mods: 0, a: 0, b: -64, t_ns: 7_000_000 }, vbuf[0..8], onAndroidMsg, null) catch @panic("scroll route");
    assertTrue(approx(surface.last_velocity.vy, -960.0, 0.01), "scroll velocity captured");

    // Requests & viewRequests packing
    surface.back_preview_enabled = true;
    surface.stop_fling_requested = true;
    surface.setFrameRate(AndroidFrameRate.High);
    surface.scene.key_handled = true;
    const req = surface.viewRequests(*host, h2, 256, true);
    assertTrue((req & REQ_WANTS_KEYBOARD) != 0 && (req >> 8) == 256, "editor budget packed");
    assertTrue((req & REQ_SNAPSHOT) != 0 && (req & REQ_HANDLED) != 0, "snapshot + handled bits");
    assertTrue((req & REQ_BACK_PREVIEW) != 0 && (req & REQ_STOP_FLING) != 0, "back preview + stop fling bits");
    assertTrue(host.frame_rate_kind == 3, "AndroidViewHost got High frame rate");

    // TalkBack: readerEnabled, projectReader with ReaderAction, visible, decodeAccessAction
    assertTrue(surface.readerEnabled(HostEvent{ kind: EV_ACCESS, mods: 0, a: 1, b: 0, t_ns: 8_000_000 }) catch @panic("reader on"), "reader enabled");
    assertTrue(!surface.platform_semantics, "platform_semantics disabled for CapView reader");
    let vis = ManagedVec<A11yNode>.init(alloc);
    defer vis.deinit();
    surface.visible(*vis) catch @panic("visible");
    assertTrue(vis.len >= 2, "visible emitted semantic nodes");

    const btn_id = key("root").child("action_btn");
    const actions: [2]ReaderAction = [
        ReaderAction.longClick(btn_id, "Inspect"),
        ReaderAction.custom(btn_id, "Share"),
    ];
    let proj = surface.projectReader(actions[0..2]) catch @panic("projectReader");
    defer proj.deinit();
    assertTrue(proj.len > 12, "projectReader emitted header + nodes");
    assertTrue(loadU64Le(proj.asSlice(), 0) == field_id.bits, "projection header focused id");
    assertTrue(loadU32Le(proj.asSlice(), 8) == 0, "projection header modal depth 0");

    const act_ev = HostEvent{
        kind: EV_ACCESS_ACTION, mods: SET_PROGRESS,
        a: @bitCast((btn_id.bits & 0xFFFF_FFFF) as u32),
        b: @bitCast(((btn_id.bits >> 32) & 0xFFFF_FFFF) as u32),
        t_ns: 9_000_000,
    };
    const dec_act = decodeAccessAction(act_ev, "0.625") orelse @panic("decodeAccessAction");
    assertTrue(dec_act.target.eql(btn_id) && dec_act.opcode == SET_PROGRESS, "SET_PROGRESS decoded");
    assertTrue(approx(dec_act.progress.?, 0.625, 0.001), "SET_PROGRESS value");
    assertTrue(decodeAccessAction(act_ev, "NaN") == null, "non-finite SET_PROGRESS rejected");

    // Material 3 FocusFade 45ms in / 150ms out
    let ff = FocusFade{};
    ff.advance(btn_id, 0, 1.0);
    assertTrue(ff.busy() && approx(ff.active_alpha, 0.0, 0.001), "fade starts at 0");
    ff.advance(btn_id, 22_500_000, 1.0);
    assertTrue(ff.busy() && approx(ff.active_alpha, 0.5, 0.02), "fade midpoint at 22.5ms");
    ff.advance(btn_id, 45_000_000, 1.0);
    assertTrue(!ff.busy() && approx(ff.active_alpha, 1.0, 0.001), "fade completes at 45ms");
    ff.advance(field_id, 45_000_000, 1.0);
    assertTrue(ff.busy() && ff.leaving_id.eql(btn_id), "old focus starts leaving fade");

    // Snapshot round-trip across Activity recreation
    let snap = surface.encodeSnapshot(alloc, "draft:hello-android") catch @panic("encodeSnapshot");
    defer snap.deinit();
    assertTrue(loadU32Le(snap.asSlice(), 0) == ANDROID_SNAPSHOT_MAGIC, "snapshot magic");

    let restored_surface = AndroidSurface<AndroidMsg>.open(alloc, 32, ThemeKind.Dark) catch @panic("open restored");
    defer restored_surface.deinit();
    let app_pay = OwnedBytes.init(alloc);
    defer app_pay.deinit();
    const meta = (restored_surface.restoreSnapshot(snap.asSlice(), *app_pay) catch @panic("restore")) orelse @panic("restore null");
    assertTrue(meta.handle_gen == 7 && meta.reader_active && meta.focused.eql(field_id), "snapshot meta restored");
    assertTrue(approx(meta.insets.top, 32.0, 0.01) && approx(meta.insets.bottom, 280.0, 0.01), "snapshot insets restored");
    assertTrue(approx(meta.pixel_scale, 3.0, 0.01), "snapshot scale restored");
    assertTrue(std.mem.eql(u8, app_pay.asSlice(), "draft:hello-android"), "snapshot app payload restored");
    assertTrue(restored_surface.back_preview_enabled, "snapshot back preview mode restored");

    // Corrupt snapshot rejected cleanly
    assertTrue((restored_surface.restoreSnapshot("BAD!", *app_pay) catch @panic("bad snap")) == null, "corrupt snapshot rejected");
}

pub fn main()! {
    let gpa = std.heap.DebugAllocator(.{}){};
    defer {
        const leak_check = gpa.deinit();
        assertTrue(leak_check == .ok, "DebugAllocator detected memory leak!");
    }
    const alloc = gpa.allocator();

    testInsetsDisplayScaleAndViewWire(alloc);
    testAndroidEditorAndIme(alloc);
    testSurfaceLifecycleTalkBackAndSnapshot(alloc);

    std.debug.print("PASS testCapUiAndroid: Surface+Insets+Scale+Routing+TalkBack+Editor+Snapshot (0 leaks)\n", .{});
}
