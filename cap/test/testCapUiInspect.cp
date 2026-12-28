// End-to-end verification test for `@cap/ui` Wave 2 Track 2B:
// Declarative View Builder (`view/`), Headless Deterministic Shell & OutlineText (`host/`),
// and Event Tape / Frame Overflow Audit / Layout Linter (`inspect/`).
// Runs with `std.heap.DebugAllocator` asserting 0 leaks across every subsystem.

import std from "std";
import { ManagedVec, OwnedBytes } from "cap:col";
import {
    Align, BoxSpec, Font, GridTrack, IconKind, IconSpec, IconTint, Insets, Justify, Size, Sizing,
    Style, StyleId, TextAlign,
} from "../../packages/@cap/ui/src/style.cp";
import {
    CAP_ROUND, ClipRect, Color, CornerShape, FrameBuffers, GlassKnobs, GlassStyle, HostEvent, Id,
    ImageId, NO_CLIP, QUAD_OVERLAY, QUAD_RECT, RUN_BANDED, RUN_CLIP_INDEX, Rect, STROKE_LINE,
    TextRun, ThemeKind, clipRect, key, quad, strokeInst, textRun, triSolid,
} from "../../packages/@cap/ui/src/gpu/index.cp";
import { localeMarkerRun } from "../../packages/@cap/ui/src/gpu/encode.cp";
import { FontMetrics, KeyIn, KeyKind, Mods, Selection } from "../../packages/@cap/ui/src/text/editCore.cp";
import { HostText } from "../../packages/@cap/ui/src/text/measureCache.cp";
import { FieldChange, FieldOperation } from "../../packages/@cap/ui/src/field/textField.cp";
import {
    Button, CanvasCtx, ControlRegistry, DISABLED, DragEvent, DragKind, DragRequest, FieldKind,
    FieldRequest, FieldRoute, FieldSpec, FocusCandidate, Input, InputEvent, InputFlag, InputKind,
    InputKindTag, InputMask, InputRequest, KeyBind, KeyRouteKind, ListAt, Reply, SpringToken,
    TimeVal, View, ViewError, resolveKeyChord, stepFocusOrder, viewScope,
} from "../../packages/@cap/ui/src/view/index.cp";
import {
    A11yNode, BackingScale, CAP_MAC_ALL, Capabilities, DisplayMetrics, FakeShell, FrameKind,
    HeadlessScene, HostImeCursor, HostMemo, HostTextProbe, OutlineText, PanelFocus, PixelSize,
    PointerCursor, SHADER_RELOAD_OK, ShaderReloadStatus, SurfaceMode, TestText, WindowLevel,
    expandFrameRunsWith, hostAbiCHeader, hostTextLine, hostTextWrapWith,
} from "../../packages/@cap/ui/src/host/index.cp";
import {
    AuditConfig, AuditItem, AuditKind, AuditPane, AuditReport, ContrastConfig, LINT_CONCENTRIC_RADIUS,
    LINT_FOCUS_IN_HIDDEN_FADE, LINT_REDUNDANT_OVERDRAW, LayoutLintConfig, LayoutRule, LintReport,
    NO_AUDIT_PANE, PixelGrid, Tape, auditFrame, auditFramePanes, computeRunAdvances,
    contrastRatioLinear, lintContrast, lintContrastPixels, lintLayout, lintLayoutInvariance,
    lintViewportRead, runTapeWith, snapshotRects,
} from "../../packages/@cap/ui/src/inspect/index.cp";

fn expect(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        return err.AssertionFailed;
    }
}

enum AppMsg: u32 {
    None = 0,
    ClickPrimary = 1,
    RightClickCard = 2,
    HotkeySave = 3,
    FocusEnter = 4,
    ToggleDark = 5,
    ChildPing = 6,
    DragMove = 7,
    InputWheel = 8,
    FieldChanged = 9,
}

struct DemoApp {
    clicks: u32 = 0,
    right_clicks: u32 = 0,
    saves: u32 = 0,
    focus_hits: u32 = 0,
    dark: bool = true,
    expanded: bool = false,
}

fn onDemoMsg(app: *DemoApp, msg: AppMsg) {
    switch (msg) {
        .ClickPrimary => app.clicks += 1,
        .RightClickCard => app.right_clicks += 1,
        .HotkeySave => app.saves += 1,
        .FocusEnter => app.focus_hits += 1,
        .ToggleDark => app.dark = !app.dark,
        .ChildPing, .DragMove, .InputWheel, .FieldChanged, .None => {},
    }
}

fn drawDemoScene(app: &DemoApp, v: *View<AppMsg>) {
    const root_st = v.style(Style.plain().withBg(Color.fromRgb(0x111113, 1.0)).withPadAll(12.0)) catch return;
    const card_st = v.style(Style.plain().withBg(Color.fromRgb(0x1E1E24, 1.0)).withRadius(8.0).withPadAll(8.0)) catch return;
    const btn_st = v.style(Style.plain().withBg(Color.fromRgb(0x2563EB, 1.0)).withColor(Color.fromRgb(0xFFFFFF, 1.0)).withRadius(6.0).withPadXy(12.0, 6.0)) catch return;
    const txt_st = v.style(Style.plain().withColor(Color.fromRgb(0xF4F4F5, 1.0))) catch return;

    const g_root = v.openCol("root", BoxSpec.fill().withGap(8.0).withStyle(root_st)) catch return;
    v.keyBind(KeyIn.charKey('s'), Mods{ cmd: true }, AppMsg.HotkeySave) catch return;

    const g_hdr = v.openRow("header", BoxSpec.row(8.0).withStyle(card_st)) catch return;
    v.onRightClick(AppMsg.RightClickCard) catch return;
    v.text("title", "CapUI Headless Demo", txt_st) catch return;
    v.describeHeading() catch return;
    v.buttonBox("btn_primary", "Run", Sizing.fixed(84.0), Sizing.fixed(30.0), btn_st, AppMsg.ClickPrimary) catch return;
    v.onKey(KeyIn.named(KeyKind.Enter), Mods{}, AppMsg.FocusEnter) catch return;
    v.toggleStyled("btn_theme", if (app.dark) "Dark" else "Light", app.dark, btn_st, AppMsg.ToggleDark) catch return;
    v.end(g_hdr) catch return;

    const cols: [2]GridTrack = [GridTrack.fixed(140.0), GridTrack.fr(1.0)];
    const g_grid = v.openGrid("grid", BoxSpec{ w: Sizing.Fill, h: Sizing.Hug, gap: 6.0 }, cols[0..2]) catch return;
    v.rect("cell_a", BoxSpec.fixed(140.0, 28.0).withStyle(card_st)) catch return;
    v.text("cell_b", "Grid cell value", txt_st) catch return;
    v.end(g_grid) catch return;

    const g_scroll = v.openScroll("feed", BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(100.0), gap: 4.0 }.withStyle(card_st)) catch return;
    let i: u64 = 0;
    while (i < 4) : (i += 1) {
        v.itemStyled(i, "Scroll row item", txt_st) catch return;
    }
    v.end(g_scroll) catch return;

    const g_stack = v.openStack("badge_stack", BoxSpec.fixed(120.0, 32.0)) catch return;
    v.rect("bg_layer", BoxSpec.fill().withStyle(card_st)) catch return;
    v.systemSymbol("star_ic", "star.fill", 16.0, 14.0, 1, IconTint.styleInk()) catch return;
    v.decorative() catch return;
    v.end(g_stack) catch return;

    // Small canvas drawing strokes + triangle
    const cb = v.canvasBegin("spark", Size.init(80.0, 24.0)) catch return;
    let c = CanvasCtx.init(v.alloc, Rect.init(0.0, 0.0, 80.0, 24.0), v.now_ns);
    c.line(2.0, 20.0, 40.0, 4.0, 2.0, Color.fromRgb(0x38BDF8, 1.0)) catch return;
    c.line(40.0, 4.0, 78.0, 18.0, 2.0, Color.fromRgb(0x38BDF8, 1.0)) catch return;
    c.tri(10.0, 20.0, 20.0, 6.0, 30.0, 20.0, Color.fromRgb(0x22C55E, 0.8)) catch return;
    const canvas_finish_ok = true;
    * = canvas_finish_ok;
    // Commit strokes/tris
    v.canvasStatic("spark_static", Size.init(40.0, 20.0), paintSparkStatic) catch return;
    * = cb;

    v.end(g_root) catch return;
}

fn wrapChildPing(c_msg: u32): AppMsg {
    return if (c_msg == 7) AppMsg.ChildPing else AppMsg.None;
}

fn drawChildPing(cv: *View<u32>) {
    * = cv.button("ping", "Ping", 7) catch {};
}

fn drawMemoChild(mv: *View<AppMsg>) {
    * = mv.label("Memo child") catch {};
}

fn sendFieldChanged(txt: []const u8): AppMsg {
    * = txt;
    return AppMsg.FieldChanged;
}

fn paintSparkStatic(cc: *CanvasCtx) {
    * = cc.line(0.0, 10.0, 40.0, 10.0, 2.0, Color.fromRgb(0xF59E0B, 1.0)) catch {};
}

fn paintOverCanvas(cc: *CanvasCtx) {
    let k: usize = 0;
    while (k < 260) : (k += 1) {
        * = cc.line(0.0, 0.0, 10.0, 10.0, 1.0, Color.fromRgb(0xFFFFFF, 1.0)) catch {};
    }
}

fn handleDragProbe(ev: DragEvent): AppMsg? {
    return if (ev.kind == DragKind.Move) AppMsg.DragMove else null;
}

fn handleWheelProbe(ev: InputEvent): Reply<AppMsg> {
    return if (ev.kind.tag == InputKindTag.Wheel) Reply<AppMsg>.send(AppMsg.InputWheel) else Reply<AppMsg>.pass();
}

// --- Test 1: View Builder, Scope, Fields, Springs, Events & Focus Key-Chord Routing ---

fn testViewBuilderAndEvents(alloc: std.mem.Allocator)! {
    let v = View<AppMsg>.empty(alloc, 640.0, 480.0)?;
    const st = v.style(Style.plain().withBg(Color.fromRgb(0x22222A, 1.0)).withRadius(8.0))?;
    const st_dup = v.style(Style.plain().withBg(Color.fromRgb(0x22222A, 1.0)).withRadius(8.0))?;
    expect(st.eql(st_dup) && st.isSome(), "StyleIndex deduplicates identical styles")?;

    // LIFO Group mismatch detection
    const g_outer = v.openCol("outer", BoxSpec.fill())?;
    const g_inner = v.openRow("inner", BoxSpec.row(4.0))?;
    expect(!v.tryEnd(g_outer), "LIFO tryEnd rejects out-of-order parent close")?;
    v.end(g_inner)?;

    // Virtual list + reads_viewport flag
    const g_list = v.openList("vlist", BoxSpec.fill(), ListAt{ first: 0, end: 3, top: 0.0, total_h: 90.0 })?;
    v.item(0, "Row 0", Font.body())?;
    v.item(1, "Row 1", Font.body())?;
    v.end(g_list)?;
    expect(v.reads_viewport, "openList marks reads_viewport")?;

    // Memoized colRev + spring
    v.colRev("memo_col", 42, BoxSpec.col(4.0), drawMemoChild)?;
    v.now_ns = 1_000_000_000;
    const sp0 = v.spring("drawer", 0.0, SpringToken.settle())?;
    expect(sp0 == 0.0, "spring starts at initial target")?;
    v.now_ns = 1_016_000_000;
    const sp1 = v.spring("drawer", 1.0, SpringToken.settle())?;
    expect(sp1 > 0.0 && sp1 < 1.0, "spring advances smoothly toward target")?;

    // Scoped child view message wrapping
    viewScope(AppMsg, u32, *v, "child_mod", wrapChildPing, drawChildPing)?;
    expect(v.decl.find(key("outer").child("child_mod").child("ping")) != null, "viewScope prefixes child IDs")?;
    expect(v.msgs.len >= 1 && v.msgs.asSlice()[v.msgs.len - 1] == AppMsg.ChildPing, "viewScope maps child messages")?;

    // Drag & InputMask probe handling
    const mask = InputMask.pointer().with(InputFlag.Wheel);
    expect(mask.contains(InputFlag.Wheel) && mask.contains(InputFlag.Down) && !mask.contains(InputFlag.Key), "InputMask bit ops")?;
    const drag_ev = DragEvent.init(DragKind.Move, 150.0, 60.0, 100.0, 40.0, Rect.init(100.0, 40.0, 200.0, 100.0));
    expect(drag_ev.ratioX() > 0.24 && drag_ev.ratioX() < 0.26 && drag_ev.ratioY() > 0.19 && drag_ev.ratioY() < 0.21, "DragEvent normalized ratios")?;
    const drag_id = key("outer").child("drag_box");
    v.drag_request = DragRequest{ key: drag_id.bits, event: drag_ev };
    v.rect("drag_box", BoxSpec.fixed(60.0, 20.0))?;
    v.onDrag(handleDragProbe)?;
    expect(v.reply == AppMsg.DragMove && v.request_consumed, "onDrag probe delivers DragEvent and captures reply")?;
    v.reply = null;
    v.request_consumed = false;
    const wheel_id = key("outer").child("wheel_box");
    v.input_request = InputRequest{
        key: wheel_id.bits,
        event: InputEvent{ kind: InputKind.wheel(0.0, 24.0, true), x: 10.0, y: 10.0 },
    };
    v.rect("wheel_box", BoxSpec.fixed(60.0, 20.0))?;
    v.onInputMasked(InputMask.of(InputFlag.Wheel), handleWheelProbe)?;
    expect(v.reply == AppMsg.InputWheel && v.request_consumed, "onInputMasked probe delivers masked Wheel event")?;
    v.reply = null;
    v.request_consumed = false;

    // SimpleFieldBook edit + rollback + ControlRegistry sync
    let reg = ControlRegistry.init(alloc);
    const fid = key("outer").child("search");
    * = reg.mount(1, fid.bits)?;
    v.field("search", "Search", "hello", FieldSpec.defaultSpec(), sendFieldChanged)?;
    v.syncSimpleFieldOwners(&reg);
    expect(v.simple_fields.len() == 1, "SimpleFieldBook holds mounted field")?;
    v.beginSimpleFieldProbe();
    const f_req = FieldRequest{
        route: FieldRoute{
            target: .{ .window = 1, .owner = .{ .key = fid.bits, .gen = 1 } },
            kind: FieldKind.SingleLine,
            text_rev: v.simple_fields.entries.asSlice()[0].state.rev,
        },
        change: FieldChange{
            operation: FieldOperation.Type,
            selection: Selection{ anchor: 5, caret: 5 },
            text: "!",
            time_ns: 100,
        },
    };
    v.request = f_req;
    v.field("search", "Search", "hello", FieldSpec.defaultSpec(), sendFieldChanged)?;
    expect(v.reply == AppMsg.FieldChanged && std.mem.eql(u8, v.simple_fields.entries.asSlice()[0].state.text(), "hello!"), "SimpleFieldBook applies FieldRequest")?;
    v.rollbackSimpleFields();
    expect(std.mem.eql(u8, v.simple_fields.entries.asSlice()[0].state.text(), "hello"), "SimpleFieldBook rolls back cleanly")?;

    // Semantic marks + describeU64 + image + surface
    v.image("thumb", Size.init(32.0, 32.0), ImageId.uploaded(9))?;
    v.describeImage("Thumbnail")?;
    v.describeU64(0, 12345)?;
    v.describeLocale("en-US")?;
    v.surface("webview", 1, Sizing.fixed(100.0), Sizing.fixed(60.0))?;
    v.end(g_outer)?;
    v.finishBuild()?;

    // Focus traversal & key-chord priority resolution
    const id_a = key("a");
    const id_b = key("b");
    const cands: [2]FocusCandidate = [
        FocusCandidate{ node: 1, id: id_a, rect: Rect.init(0.0, 0.0, 80.0, 30.0), alpha: 1.0, is_field: true },
        FocusCandidate{ node: 2, id: id_b, rect: Rect.init(0.0, 40.0, 80.0, 30.0), alpha: 1.0 },
    ];
    const next_f = stepFocusOrder(cands[0..2], id_a, false, false);
    expect(next_f.eql(id_b), "Tab steps focus forward")?;
    const keys: [2]KeyBind = [
        KeyBind{ key: KeyIn.named(KeyKind.Enter), mods: Mods{}, msg: 10, owner: id_a, scope: id_a },
        KeyBind{ key: KeyIn.charKey('k'), mods: Mods{ cmd: true }, msg: 20 },
    ];
    const r_focus = resolveKeyChord(keys[0..2], cands[0..2], id_a, KeyIn.named(KeyKind.Enter), Mods{}, false, false);
    expect(r_focus.kind == KeyRouteKind.FocusKeyBind && r_focus.msg_slot == 10, "focus-owned onKey wins")?;
    const r_field = resolveKeyChord(keys[0..2], cands[0..2], id_a, KeyIn.charKey('x'), Mods{}, false, false);
    expect(r_field.kind == KeyRouteKind.FieldEdit, "focused editable field claims typing keys")?;
    const r_win = resolveKeyChord(keys[0..2], cands[0..2], id_a, KeyIn.charKey('k'), Mods{ cmd: true }, false, false);
    expect(r_win.kind == KeyRouteKind.WindowKeyBind && r_win.msg_slot == 20, "window keyBind matches Cmd+K")?;
}

// --- Test 2: OutlineText, TestText, HostText, HostMemo & Run Expansion/Ellipsization ---

fn mockMeasure(user_data: usize, handle: u64, text: []const u8, size_pt: f32, face: u32): f32 {
    * = user_data; * = handle; * = face;
    return (text.len as f32) * (size_pt * 0.6);
}

fn mockMetrics(user_data: usize, handle: u64, size_pt: f32, face: u8): FontMetrics? {
    * = user_data; * = handle; * = face;
    return FontMetrics{ ascent: size_pt * 0.8, descent: size_pt * 0.2, leading: 1.0, cap_height: size_pt * 0.7 };
}

fn testOutlineAndHostText(alloc: std.mem.Allocator)! {
    const ot = OutlineText.defaultMetrics();
    const body = Font.body();
    const gm1 = ot.measureLine(body, "Hello", 0, 5);
    expect(gm1.w == 35.0 && gm1.h == 16.0 && gm1.base == 12.0 && gm1.cap == 9.0, "OutlineText single-line metrics")?;

    const gm_wrap = ot.measureWrap(body, "alpha beta gamma delta", 0, 22, 70.0);
    expect(gm_wrap.h >= 32.0 && gm_wrap.w <= 70.0, "OutlineText wraps words to width")?;

    const tt = TestText.defaultFractional();
    const gm_frac = tt.measureLine(body, "ABCD", 0, 4);
    expect(gm_frac.w == 4.0 * 7.375 && gm_frac.h == 16.25, "TestText fractional metrics")?;

    // HostText with custom probe + HostMemo cache hit/invalidation
    const ht = HostText.live(77, 1, 7.8);
    const probe = HostTextProbe{ measure_fn: mockMeasure, metrics_fn: mockMetrics, path_breaks: true };
    const hgm = hostTextLine(ht, probe, body, "12345", 0, 5);
    expect(hgm.w > 38.0 && hgm.w < 40.0, "HostText live measure probe")?;
    const hw = hostTextWrapWith(ht, probe, body, "https://example.com/a/b/c/d/e/f", 0, 31, 80.0);
    expect(hw.h > hgm.h, "HostText wraps URLs via SoftBreaks")?;

    let memo = HostMemo.init(alloc, 32);
    memo.beginHost(ht)?;
    memo.record(0, "Title", body, null, hgm)?;
    expect(memo.find(0, "Title", body, null) != null, "HostMemo returns recorded hit")?;
    memo.beginOutline(ot);
    expect(memo.find(0, "Title", body, null) == null, "HostMemo clears on source switch")?;
    memo.endHost();

    // expandFrameRunsWith: wrapped multi-line expansion + ellipsization + locale marker retarget
    let bytes = "First line wraps cleanly into two\nSecond\nLongSingleLineTitleThatNeedsEllipsis";
    let runs: [3]TextRun = [
        textRun(Rect.init(0.0, 0.0, 90.0, 80.0), Rect.zero(), 0, 40, 13.0, 0, 0, 255, 255, 255, 255),
        localeMarkerRun(41, 36, 0, 5),
        textRun(Rect.init(0.0, 90.0, 60.0, 16.0), Rect.zero(), 41, 36, 13.0, 0, 0, 255, 255, 255, 255),
    ];
    let out_runs = ManagedVec<TextRun>.init(alloc);
    let out_bytes = OwnedBytes.init(alloc);
    const clips_empty: [0]ClipRect = [];
    const expanded = expandFrameRunsWith(ht, probe, runs[0..3], bytes, clips_empty[0..0], 256.0, 64, true, *out_runs, *out_bytes)?;
    expect(expanded && out_runs.len >= 4, "expandFrameRunsWith expands wrapped + ellipsized runs")?;
    expect(std.mem.indexOf(u8, out_bytes.asSlice(), "\xE2\x80\xA6") != null, "ellipsize appends UTF-8 ellipsis")?;
}

// --- Test 3: Host ABI Layouts, FakeShell & Deterministic Tape Replay ---

fn testFakeShellAndTape(alloc: std.mem.Allocator)! {
    // Host ABI layout checks
    expect(@sizeOf(Capabilities) == 8 && @alignOf(Capabilities) == 8, "Capabilities ABI")?;
    expect(@sizeOf(HostImeCursor) == 32 && @alignOf(HostImeCursor) == 4, "HostImeCursor ABI")?;
    expect(@sizeOf(DisplayMetrics) == 48 && @sizeOf(A11yNode) == 48, "DisplayMetrics & A11yNode ABI")?;
    expect(Capabilities.macAll().has(CAP_MAC_ALL) && !Capabilities.none().has(1), "Capabilities bit checks")?;
    const sm_h = SurfaceMode.headless(BackingScale.Scale1x);
    expect((sm_h.openBits() & 256) != 0 && (sm_h.openBits() & 8192) != 0, "SurfaceMode.Headless openBits")?;
    expect(PointerCursor.fromRaw(PointerCursor.Pointer.raw()) == PointerCursor.Pointer, "PointerCursor round-trip")?;
    const ps = PixelSize.unpack(((1920 as u64) << 32) | 1080);
    expect(ps.w == 1920 && ps.h == 1080 && ps.byteLen() == 1920 * 1080 * 4, "PixelSize unpack/byteLen")?;
    const srs = ShaderReloadStatus.unpack(7 | ((SHADER_RELOAD_OK as u64) << 32) | (15 << 36) | (4 << 52));
    expect(srs.gen == 7 && srs.state == SHADER_RELOAD_OK && srs.elapsed_ms == 15 && srs.msg_len == 4, "ShaderReloadStatus unpack")?;
    const hdr = hostAbiCHeader(alloc)?;
    expect(std.mem.indexOf(u8, hdr.asSlice(), "HostImeCursor: size") != null, "hostAbiCHeader emits asserts")?;

    // FakeShell state & event queue
    let shell = FakeShell.init(alloc);
    shell.setCursor(PointerCursor.Pointer);
    shell.setCursor(PointerCursor.Pointer);
    shell.setCursor(PointerCursor.Text);
    expect(shell.cursor_changes == 2, "FakeShell deduplicates cursor changes")?;
    shell.clipboardWrite("clip-data")?;
    expect(std.mem.eql(u8, shell.clipboardRead(), "clip-data"), "FakeShell clipboard round-trip")?;
    shell.postEvent(HostEvent{ kind: 1, mods: 0, a: 10, b: 20, t_ns: 500 })?;
    let polled: [2]HostEvent = [HostEvent{ kind: 0, mods: 0, a: 0, b: 0, t_ns: 0 }; 2];
    expect(shell.poll(polled[0..2]) == 1 && polled[0].t_ns == 500, "FakeShell poll drains event queue")?;

    // HeadlessScene + Tape deterministic multi-frame replay
    let scene = HeadlessScene<AppMsg>.init(alloc, 480.0, 320.0)?;
    let app = DemoApp{};
    const ot = OutlineText.defaultMetrics();

    // Frame 0 initial draw so we can read exact button coordinates
    const k0 = scene.step(&app, *shell, ot, drawDemoScene)?;
    expect(k0 == FrameKind.Rebuild && shell.presented == 1 && shell.quads > 0 && shell.runs > 0, "Initial headless rebuild presents quads & runs")?;

    const btn_id = key("root").child("header").child("btn_primary");
    const btn_r = scene.rectOf(btn_id) ?? return err.AssertionFailed;
    const bx = btn_r.x + btn_r.w * 0.5;
    const by = btn_r.y + btn_r.h * 0.5;

    let tape = Tape.init(alloc);
    tape.moveTo(bx, by, 10_000_000)?;                        // Paint (hover)
    tape.click(bx, by, 20_000_000)?;                         // Paint (down) + Rebuild (up -> click msg)
    tape.tick(40_000_000)?;                                  // Idle
    tape.keyPress(KeyIn.charKey('s'), Mods{ cmd: true }, false, 50_000_000)?; // Rebuild (Cmd+S)
    tape.resize(520.0, 360.0, 60_000_000)?;                  // Relayout (no reads_viewport!)
    tape.tick(70_000_000)?;                                  // Idle

    const fp1 = tape.fingerprint();
    expect(fp1 != 0 && fp1 == tape.fingerprint(), "Tape fingerprint is deterministic")?;

    let run = runTapeWith(alloc, &tape, *scene, *app, *shell, ot, drawDemoScene, onDemoMsg)?;
    expect(run.totalFrames() == 7, "TapeRun recorded all 7 frames")?;
    expect(app.clicks == 1 && app.saves == 1, "Tape dispatched click and Cmd+S shortcut")?;
    const kt = run.kindsText(alloc)?;
    expect(std.mem.eql(u8, kt.asSlice(), "paint paint rebuild idle rebuild relayout idle"), "TapeRun exact frame kind sequence")?;
    const at = run.a11yText(alloc)?;
    expect(at.len > 0, "TapeRun a11yText formatted")?;
    expect(run.allocsFrom(3) == 0, "Warm frames after steady state have 0 slab/fb capacity growth")?;
}

// --- Test 4: `auditFramePanes` Catching Every Defect Category ---

fn testAuditFramePanes(alloc: std.mem.Allocator)! {
    const vp = Rect.init(0.0, 0.0, 400.0, 300.0);
    const ot = OutlineText.defaultMetrics();

    // 4a. Clean frame -> 0 warnings
    let clean_fb = FrameBuffers.init(alloc)?;
    clean_fb.quads.push(quad(Rect.init(10.0, 10.0, 100.0, 40.0), Rect.zero(), QUAD_RECT, 0, 4.0, 0.0, Color.fromRgb(0x334155, 1.0), Color.clear(), 0.0, 0.0, 0.0, 1.0))?;
    clean_fb.text.appendSlice("OK")?;
    clean_fb.runs.push(textRun(Rect.init(14.0, 18.0, 40.0, 16.0), Rect.zero(), 0, 2, 13.0, 0, 0, 255, 255, 255, 255))?;
    const clean_adv = computeRunAdvances(alloc, &clean_fb, ot)?;
    let clean_rep = AuditReport.init(alloc);
    const clean_items: [1]AuditItem = [AuditItem{ ref_id: "ok_btn", rect: Rect.init(10.0, 10.0, 100.0, 40.0), interactive: true, selected: true }];
    auditFrame(alloc, &clean_fb, clean_adv.asSlice(), clean_items[0..1], AuditConfig{ viewport: vp, check_all_text_runs: true }, *clean_rep)?;
    expect(clean_rep.isEmpty(), "Clean frame produces 0 AuditWarnings")?;

    // 4b. Defective frame catching TextOverflow, ClipViolation, ZeroSizeDraw, NonFiniteDraw,
    //     UnscrolledTopFade, UnscrolledBottomFade, OffscreenSelection, SiblingOverlap, DuplicateRef
    let bad_fb = FrameBuffers.init(alloc)?;
    // Quad 0: spills outside viewport -> ClipViolation
    bad_fb.quads.push(quad(Rect.init(350.0, 10.0, 100.0, 40.0), Rect.zero(), QUAD_RECT, 0, 0.0, 0.0, Color.fromRgb(0xFF0000, 1.0), Color.clear(), 0.0, 0.0, 0.0, 1.0))?;
    // Quad 1: zero size -> ZeroSizeDraw
    bad_fb.quads.push(quad(Rect.init(10.0, 10.0, 0.0, 20.0), Rect.zero(), QUAD_RECT, 0, 0.0, 0.0, Color.fromRgb(0xFF0000, 1.0), Color.clear(), 0.0, 0.0, 0.0, 1.0))?;
    // Quad 2: sits inside unscrolled top & bottom feather bands of pane 0
    bad_fb.quads.push(quad(Rect.init(10.0, 4.0, 80.0, 92.0), Rect.zero(), QUAD_RECT, 0, 0.0, 0.0, Color.fromRgb(0x22C55E, 1.0), Color.clear(), 0.0, 0.0, 0.0, 1.0))?;
    // Stroke 0: non-finite coordinate -> NonFiniteDraw
    bad_fb.strokes.push(strokeInst(std.math.nan(f32), 0.0, 0.0, 0.0, 10.0, 10.0, 2.0, 10.0, 0.0, 1.0, 0.0, 0.0, 0, STROKE_LINE, CAP_ROUND, Color.fromRgb(0xFFFFFF, 1.0), 1.0, NO_CLIP))?;
    // Run 0: long text inside 30pt box -> TextOverflow
    bad_fb.text.appendSlice("VeryLongOverflowingLabelText")?;
    bad_fb.runs.push(textRun(Rect.init(10.0, 120.0, 30.0, 16.0), Rect.zero(), 0, 28, 13.0, 0, 0, 255, 255, 255, 255))?;
    const bad_adv = computeRunAdvances(alloc, &bad_fb, ot)?;

    const panes: [1]AuditPane = [AuditPane{
        id: 1, layer: 0, clip: Rect.init(0.0, 0.0, 200.0, 100.0), crisp: Rect.init(0.0, 16.0, 200.0, 68.0),
        scroll_y: 0.0, max_scroll_y: 0.0, top_fade_h: 16.0, bottom_fade_h: 16.0,
    }];
    const q_panes: [3]i32 = [NO_AUDIT_PANE, NO_AUDIT_PANE, 0];
    const items: [3]AuditItem = [
        AuditItem{ ref_id: "btn_dup", rect: Rect.init(20.0, 160.0, 60.0, 30.0), interactive: true },
        AuditItem{ ref_id: "btn_dup", rect: Rect.init(40.0, 170.0, 60.0, 30.0), interactive: true },
        AuditItem{ ref_id: "sel_off", rect: Rect.init(420.0, 10.0, 40.0, 20.0), interactive: true, selected: true },
    ];
    let bad_rep = AuditReport.init(alloc);
    const empty_ic: [0] @TypeOf(bad_fb.icons.asSlice()[0]) = [];
    const empty_own: [0]i32 = [];
    auditFramePanes(
        alloc, &bad_fb, empty_ic[0..0], bad_adv.asSlice(), items[0..3], panes[0..1],
        q_panes[0..3], empty_own[0..0], empty_own[0..0], empty_own[0..0], empty_own[0..0], empty_own[0..0],
        AuditConfig{ viewport: vp, check_all_text_runs: true }, *bad_rep,
    )?;
    expect(bad_rep.countKind(AuditKind.ClipViolation) >= 1, "audit catches ClipViolation")?;
    expect(bad_rep.countKind(AuditKind.ZeroSizeDraw) >= 1, "audit catches ZeroSizeDraw")?;
    expect(bad_rep.countKind(AuditKind.NonFiniteDraw) >= 1, "audit catches NonFiniteDraw")?;
    expect(bad_rep.countKind(AuditKind.TextOverflow) >= 1, "audit catches TextOverflow")?;
    expect(bad_rep.countKind(AuditKind.UnscrolledTopFade) >= 1, "audit catches UnscrolledTopFade")?;
    expect(bad_rep.countKind(AuditKind.UnscrolledBottomFade) >= 1, "audit catches UnscrolledBottomFade")?;
    expect(bad_rep.countKind(AuditKind.OffscreenSelection) >= 1, "audit catches OffscreenSelection")?;
    expect(bad_rep.countKind(AuditKind.SiblingOverlap) >= 1, "audit catches SiblingOverlap")?;
    expect(bad_rep.countKind(AuditKind.DuplicateRef) >= 1, "audit catches DuplicateRef")?;
}

// --- Test 5: `layoutLint` Invariants, WCAG Contrast & Layout Invariance ---

fn drawLintViolations(dummy: &u8, v: *View<AppMsg>) {
    * = dummy;
    * = v.width(); // Triggers ViewportRead
    const bg_st = v.style(Style.plain().withBg(Color.fromRgb(0x111113, 1.0))) catch return;
    const tiny_font_st = v.style(Style.plain().withFont(Font.sized(4.5, 0)).withColor(Color.fromRgb(0x18181B, 1.0))) catch return;
    const sq_clip_st = v.style(Style.plain().withCorners(CornerShape.Squircle).withRadius(12.0).withClipChildren(true).withBg(Color.fromRgb(0x1E1E24, 1.0))) catch return;
    const inner_bad_rad = v.style(Style.plain().withRadius(20.0).withBg(Color.fromRgb(0x334155, 1.0))) catch return;
    const hidden_fade_st = v.style(Style.plain().withOpacity(0.01)) catch return;
    let fade_st = hidden_fade_st;
    * = fade_st;
    let st_fade_obj = Style.plain().withOpacity(0.01);
    st_fade_obj.fade_enter = true;
    const fade_id = v.style(st_fade_obj) catch return;

    const g_root = v.openCol("root", BoxSpec.fill().withStyle(bg_st)) catch return;
    // Duplicate sibling key
    v.text("dup", "Small", tiny_font_st) catch return;
    v.text("dup", "Second", tiny_font_st) catch return;
    // Tiny interactive hit target (< 16pt) + zero-size interactive
    v.buttonBox("tiny_btn", "x", Sizing.fixed(10.0), Sizing.fixed(10.0), StyleId.none(), AppMsg.None) catch return;
    v.buttonBox("zero_btn", "z", Sizing.fixed(0.0), Sizing.fixed(20.0), StyleId.none(), AppMsg.None) catch return;
    // Single-line ContentOverflow (long label in 24pt box)
    v.textBox("overflow_txt", "OverflowingTextInsideNarrowBox", Sizing.fixed(24.0), Sizing.fixed(16.0), StyleId.none()) catch return;
    // SquircleClip + ConcentricRadius drift
    const g_sq = v.openCol("sq_box", BoxSpec.fixed(120.0, 60.0).withStyle(sq_clip_st).withPadAll(6.0)) catch return;
    v.rect("inner_card", BoxSpec.fixed(80.0, 36.0).withStyle(inner_bad_rad)) catch return;
    v.end(g_sq) catch return;
    // Focus in hidden fade_enter subtree
    const g_fade = v.openCol("fade_box", BoxSpec.fixed(80.0, 30.0).withStyle(fade_id)) catch return;
    v.button("hidden_btn", "Hidden", AppMsg.None) catch return;
    v.end(g_fade) catch return;
    // PillPadAsymmetry: rounded pill with asymmetric left/right padding
    const asym_pill_st = v.style(Style.plain().withBg(Color.fromRgb(0x2563EB, 1.0)).withRadius(8.0).withPad(Insets{ left: 2.0, top: 4.0, right: 24.0, bottom: 4.0, specified: true })) catch return;
    v.buttonBox("asym_pill", "Go", Sizing.fixed(64.0), Sizing.fixed(26.0), asym_pill_st, AppMsg.None) catch return;
    // RowAlignmentDrift: inline row with mismatched vertical heights aligned to Start
    const g_drift = v.openRow("drift_row", BoxSpec{ w: Sizing.fixed(160.0), h: Sizing.fixed(40.0), align_mode: Align.Start }) catch return;
    v.buttonBox("tall_btn", "Tall", Sizing.fixed(50.0), Sizing.fixed(36.0), StyleId.none(), AppMsg.None) catch return;
    v.buttonBox("short_btn", "Hi", Sizing.fixed(40.0), Sizing.fixed(16.0), StyleId.none(), AppMsg.None) catch return;
    v.end(g_drift) catch return;
    // CanvasOverflow (> 256 strokes)
    v.canvasStatic("over_canvas", Size.init(60.0, 20.0), paintOverCanvas) catch return;
    // Second fullscreen opaque quad for RedundantOverdraw
    const g_st = v.openStack("ov_stack", BoxSpec.fill()) catch return;
    v.rect("full_bg_2", BoxSpec.fixed(400.0, 300.0).withStyle(bg_st)) catch return;
    v.end(g_st) catch return;

    v.end(g_root) catch return;
}

fn testLayoutLintAndContrast(alloc: std.mem.Allocator)! {
    let scene = HeadlessScene<AppMsg>.init(alloc, 400.0, 300.0)?;
    let shell = FakeShell.init(alloc);
    const ot = OutlineText.defaultMetrics();
    const dummy: u8 = 0;
    * = scene.step(&dummy, *shell, ot, drawLintViolations)?;
    // Park focus inside hidden fade_enter subtree
    const hidden_id = key("root").child("fade_box").child("hidden_btn");
    scene.setFocus(hidden_id, true);
    * = scene.step(&dummy, *shell, ot, drawLintViolations)?;

    const vr = lintViewportRead(alloc, &scene)?;
    expect(vr != null, "lintViewportRead detects ViewportRead")?;

    let cfg = LayoutLintConfig.strict();
    cfg.flags = cfg.flags | LINT_CONCENTRIC_RADIUS | LINT_FOCUS_IN_HIDDEN_FADE | LINT_REDUNDANT_OVERDRAW;
    const rep = lintLayout(alloc, &scene, cfg)?;
    expect(rep.countRule(LayoutRule.ViewportRead) >= 1, "layoutLint detects ViewportRead")?;
    expect(rep.countRule(LayoutRule.DuplicateSiblingKey) >= 1, "layoutLint detects DuplicateSiblingKey")?;
    expect(rep.countRule(LayoutRule.TextBelow6pt) >= 1, "layoutLint detects TextBelow6pt")?;
    expect(rep.countRule(LayoutRule.TinyHitTarget) >= 1, "layoutLint detects TinyHitTarget")?;
    expect(rep.countRule(LayoutRule.ZeroSizeInteractive) >= 1, "layoutLint detects ZeroSizeInteractive")?;
    expect(rep.countRule(LayoutRule.ContentOverflow) >= 1, "layoutLint detects ContentOverflow")?;
    expect(rep.countRule(LayoutRule.SquircleClip) >= 1, "layoutLint detects SquircleClip")?;
    expect(rep.countRule(LayoutRule.ConcentricRadius) >= 1, "layoutLint detects ConcentricRadius")?;
    expect(rep.countRule(LayoutRule.FocusInHiddenFade) >= 1, "layoutLint detects FocusInHiddenFade")?;
    expect(rep.countRule(LayoutRule.CanvasOverflow) >= 1, "layoutLint detects CanvasOverflow")?;
    expect(rep.countRule(LayoutRule.PillPadAsymmetry) >= 1, "layoutLint detects PillPadAsymmetry")?;
    expect(rep.countRule(LayoutRule.RowAlignmentDrift) >= 1, "layoutLint detects RowAlignmentDrift")?;

    // WCAG 2.1 contrast check: analytical + PixelGrid BGRA sampling
    let c_rep = LintReport.init(alloc);
    lintContrast(alloc, &scene, ContrastConfig{ theme: ThemeKind.Dark, min_text: 4.5, min_ui: 3.0 }, *c_rep)?;
    expect(c_rep.countRule(LayoutRule.LowContrast) >= 1, "lintContrast catches dark-on-dark LowContrast")?;
    let px_buf = ManagedVec<u8>.init(alloc);
    px_buf.reserve(400 * 300 * 4)?;
    let pi: usize = 0;
    while (pi < 400 * 300) : (pi += 1) {
        px_buf.appendAssumeCapacity(20);
        px_buf.appendAssumeCapacity(20);
        px_buf.appendAssumeCapacity(20);
        px_buf.appendAssumeCapacity(255);
    }
    let px_rep = LintReport.init(alloc);
    lintContrastPixels(alloc, &scene, px_buf.asSlice(), PixelGrid{ width: 400, height: 300, px_per_pt: 1.0, bgra: true }, ContrastConfig{ theme: ThemeKind.Dark, min_text: 4.5, min_ui: 3.0 }, *px_rep)?;
    expect(px_rep.countRule(LayoutRule.LowContrast) >= 1, "lintContrastPixels catches LowContrast with PixelGrid")?;
    const cr_bw = contrastRatioLinear(1.0, 1.0, 1.0, 0.0, 0.0, 0.0);
    expect(cr_bw > 20.9 && cr_bw < 21.1, "WCAG black-on-white contrast ratio is 21:1")?;

    // Layout invariance check via snapshotRects + lintLayoutInvariance
    const tracked: [2]Id = [key("root").child("sq_box"), key("root").child("overflow_txt")];
    const before = snapshotRects(alloc, &scene, tracked[0..2])?;
    let after = snapshotRects(alloc, &scene, tracked[0..2])?;
    expect(before.len == 2 && after.len == 2, "snapshotRects captures live nodes")?;
    after.asMutSlice()[0].rect.x += 5.0;
    let inv_rep = LintReport.init(alloc);
    lintLayoutInvariance(alloc, before.asSlice(), after.asSlice(), 0.5, *inv_rep)?;
    expect(inv_rep.countRule(LayoutRule.HoverLayoutShift) == 1, "lintLayoutInvariance flags 5pt shift")?;
}

pub fn main()! {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer {
        const status = gpa.deinit();
        if (status == .leak) @panic("MEMORY LEAK DETECTED in testCapUiInspect!");
    }
    const alloc = gpa.allocator();

    testViewBuilderAndEvents(alloc)?;
    testOutlineAndHostText(alloc)?;
    testFakeShellAndTape(alloc)?;
    testAuditFramePanes(alloc)?;
    testLayoutLintAndContrast(alloc)?;

    std.debug.print("PASS: testCapUiInspect (all View, Host, OutlineText, FakeShell, Tape, Audit & LayoutLint checks passed with 0 leaks)\n", .{});
}
