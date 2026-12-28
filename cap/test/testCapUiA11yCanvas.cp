// Origin: Ported from _ref/blood/pkg/ui/{a11y.blood,canvas.blood,tokens/*_tests.blood} (MIT, anomalyco/blood, commit 302a713fa5f2)
// End-to-end runtime verification for `@cap/ui` Phase 2 Track 2-4:
//   1. Accessibility (`a11y.cp` + `a11yTree.cp`): 14 roles, 6 flags, 64B C ABI, tree diff,
//      derived naming, modal occlusion, hit testing, focus navigation, live-region announcements.
//   2. 2D Vector Canvas (`canvas.cp`): stack `CanvasCtx`, cubic De Casteljau lowering, drift,
//      `PathBuilder` convex fan & `cap:gfx.triangulate` ear-clip fills, miter/bevel/round strokes.
//   3. Design Tokens, Theme & RichText (`tokens/`): `Area`, `PackedColor`, Kitty diacritics,
//      OKLCH dark/light palettes, WCAG 2.1 contrast (`cap:color`), SIMD width/wrap/fit,
//      `RichDoc`/`layoutRich` spans + atoms + ellipsis + UAX #9 BiDi RTL reordering.
// Verified with `std.heap.DebugAllocator` -> 0 memory leaks.

import std from "std";
import { ManagedVec, OwnedBytes } from "cap:col";
import {
    Color, FrameBuffers, Id, NO_CLIP, NO_KEY, NO_NODE, Rect, STROKE_ARC, STROKE_BEZIER,
    STROKE_LINE, StrokeInst, TriInst, key,
} from "../../packages/@cap/ui/src/gpu/abi.cp";
import { NodeKind } from "../../packages/@cap/ui/src/gpu/encodePrimitives.cp";
import { Align, Style } from "../../packages/@cap/ui/src/style.cp";
import {
    A11yDeclInput, A11yEphemera, A11yListMeta, A11yMark, A11yNode, A11yShownInput, Access,
    CHECKED, DISABLED, EXPANDED, LIVE_ASSERTIVE_FLAG, LIVE_POLITE_FLAG, LivePoliteness,
    MARK_IMAGE, MARK_LABEL, MARK_LIVE_ASSERTIVE, MARK_LIVE_POLITE, MARK_RADIO, PlatformBridgeKind,
    READ_ONLY, Role, SELECTABLE, SELECTED,
} from "../../packages/@cap/ui/src/a11yTree.cp";
import {
    BreatheSpec, CAP_ROUND, CTX_STROKES, CTX_TRIS, CanvasCtx, CanvasDrift, CanvasStrokeStyle,
    CanvasTime, LineCap, LineJoin, PathBuilder, PolyStrokeOpts, Pt, drifted, quadLen,
    scaleStroke, scaleTri, strokeInClip, strokePolylineToTris, triScaleAlpha,
} from "../../packages/@cap/ui/src/canvas.cp";
import {
    ATTR_BOLD, Area, AtomAlign, BORDER_FOCUS, BORDER_HAIRLINE, Cut, DARK_INKS, DARK_TONES,
    FixedMeasurer, FontSlot, InlineAtom, Ink, KEY_ENTER, KEY_F1, KITTY_DIACRITIC_COUNT,
    KITTY_PLACEHOLDER, LIGHT_INKS, LIGHT_TONES, MOD_CTRL, MOD_SHIFT, PackedColor, Pt64,
    RADIUS_MD, RichDoc, RichFontMetrics, RichLayout, RichTextAlign, SPACE_LG, SemanticTokens,
    TEXT_FLAG_ITALIC, TEXT_FLAG_UNDERLINE, TOK_INK_ACCENT, TOK_INK_TEXT, TextDirection,
    TextOverflow, TextStyle, TextWrap, Tok, TokenTheme, Tone, WidthMethod, cellA, contrastRatio,
    detectBidiRtl, fit, isHiddenOrControl, kittyDiacriticIndex, layoutRich, meetsAa, meetsAaa,
    nextWrappedLine, oklchToRgb24, relativeLuminance, strWidthWith, trim, wrapBreak,
} from "../../packages/@cap/ui/src/tokens/index.cp";

fn assertTrue(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        @panic(msg);
    }
}

fn assertApproxF32(actual: f32, expected: f32, eps: f32, msg: string) {
    const diff = if (actual > expected) (actual - expected) else (expected - actual);
    if (!(diff <= eps)) {
        std.debug.print("ASSERT APPROX FAILED ({s}): actual={d} expected={d}\n", .{ msg, actual, expected });
        @panic(msg);
    }
}

fn testA11y(alloc: std.mem.Allocator)! {
    // 1. C ABI size/align and all 14 Roles + 6 flags
    assertTrue(@sizeOf(A11yNode) == 64, "A11yNode must be 64 bytes");
    assertTrue(@alignOf(A11yNode) == 8, "A11yNode must be 8-byte aligned");
    let r_i: u8 = 0;
    while (r_i < 14) : (r_i += 1) {
        const ro = Role.fromRaw(r_i);
        assertTrue(ro != null, "Role.fromRaw valid 0..13");
        assertTrue(ro.?.raw() == r_i, "Role.raw round-trip");
        assertTrue(ro.?.name().len > 0, "Role.name non-empty");
        assertTrue(ro.?.axRoleName().len > 0, "macOS AX role non-empty");
        assertTrue(ro.?.uiaControlTypeId() >= 50000, "Win UIA control type valid");
        assertTrue(ro.?.atspiRoleName().len > 0, "Linux AT-SPI role non-empty");
    }
    assertTrue(Role.fromRaw(14) == null, "Role.fromRaw rejects 14");
    assertTrue((CHECKED | EXPANDED | SELECTED | DISABLED | SELECTABLE | READ_ONLY) == 63, "6 state flags cover bits 0..5");

    // 2. Build semantic tree: Root(0) -> List(1) [Row0(2), Row1(3), StickyHeader(4)],
    //    Unnamed Clickable Button(5) [Text "Save"(6)], Switch(7), TextField(8),
    //    Disabled Group(9) [Child Button(10)], Live Status(11), Decorative Icon(12)
    let decl = A11yDeclInput.init(alloc);
    defer decl.~init();
    let shown = A11yShownInput.init(alloc);
    defer shown.~init();
    shown.viewport = Rect.init(0.0, 0.0, 800.0, 600.0);

    const id_root = key("root");
    const id_list = key("list");
    const id_row0 = key("row0");
    const id_row1 = key("row1");
    const id_hdr = key("hdr");
    const id_btn = key("save_btn");
    const id_btn_txt = key("save_txt");
    const id_sw = key("dark_sw");
    const id_tf = key("search_tf");
    const id_dis_grp = key("dis_grp");
    const id_dis_btn = key("dis_btn");
    const id_live = key("status_live");
    const id_deco = key("deco_icon");

    const n0 = decl.pushNode(id_root, NodeKind{ .Col = Align.Start }, NO_NODE, 13, false, "", false)?;
    const n1 = decl.pushNode(id_list, NodeKind{ .List = 0 }, n0, 5, false, "", true)?;
    const n2 = decl.pushNode(id_row0, NodeKind{ .Row = Align.Start }, n1, 3, false, "", false)?;
    const n3 = decl.pushNode(id_row1, NodeKind{ .Row = Align.Start }, n1, 4, false, "", false)?;
    const n4 = decl.pushNode(id_hdr, NodeKind{ .Row = Align.Start }, n1, 5, false, "", false)?;
    const n5 = decl.pushNode(id_btn, NodeKind.Button, n0, 7, true, "", false)?;
    const n6 = decl.pushNode(id_btn_txt, NodeKind.Text, n5, 7, false, "Save", false)?;
    const n7 = decl.pushNode(id_sw, NodeKind.Button, n0, 8, true, "Dark Mode", false)?;
    const n8 = decl.pushNode(id_tf, NodeKind.Button, n0, 9, false, "hello", false)?;
    const n9 = decl.pushNode(id_dis_grp, NodeKind{ .Row = Align.Start }, n0, 11, false, "", false)?;
    const n10 = decl.pushNode(id_dis_btn, NodeKind.Button, n9, 11, true, "Locked", false)?;
    const n11 = decl.pushNode(id_live, NodeKind.Text, n0, 12, false, "Connected", false)?;
    const n12 = decl.pushNode(id_deco, NodeKind.Icon, n0, 13, false, "", false)?;

    decl.lists.push(A11yListMeta{ first: 2, end: 4, count: 50, has_sticky: true })?;
    const row0_lbl = decl.pushBytes("Item Three")?;
    const tf_lbl = decl.pushBytes("Search")?;
    const tf_val = decl.pushBytes("query")?;
    decl.marks.push(A11yMark{ node: n2, extra: MARK_LABEL, value_at: row0_lbl.at, value_len: row0_lbl.len, flags: SELECTED | SELECTABLE })?;
    decl.marks.push(A11yMark{ node: n7, is_switch: true, flags: CHECKED })?;
    decl.marks.push(A11yMark{ node: n8, has_field_label: true, field_label_at: tf_lbl.at, field_label_len: tf_lbl.len, value_at: tf_val.at, value_len: tf_val.len, flags: READ_ONLY })?;
    decl.marks.push(A11yMark{ node: n9, flags: DISABLED })?;
    decl.marks.push(A11yMark{ node: n11, extra: MARK_LIVE_POLITE })?;
    decl.marks.push(A11yMark{ node: n12, decorative: true })?;

    const st_plain = Style.plain();
    const no_cl = Rect.zero();
    shown.pushRow(id_root, Rect.init(0.0, 0.0, 800.0, 600.0), no_cl, 1.0, st_plain)?;
    shown.pushRow(id_list, Rect.init(10.0, 10.0, 300.0, 200.0), no_cl, 1.0, st_plain)?;
    shown.pushRow(id_row0, Rect.init(10.0, 20.0, 280.0, 30.0), no_cl, 1.0, st_plain)?;
    shown.pushRow(id_row1, Rect.init(10.0, 50.0, 280.0, 30.0), no_cl, 1.0, st_plain)?;
    shown.pushRow(id_hdr, Rect.init(10.0, 10.0, 280.0, 24.0), no_cl, 1.0, st_plain)?;
    shown.pushRow(id_btn, Rect.init(20.0, 220.0, 120.0, 36.0), no_cl, 1.0, st_plain)?;
    shown.pushRow(id_btn_txt, Rect.init(30.0, 228.0, 60.0, 20.0), no_cl, 1.0, st_plain)?;
    shown.pushRow(id_sw, Rect.init(20.0, 270.0, 140.0, 32.0), no_cl, 1.0, st_plain)?;
    shown.pushRow(id_tf, Rect.init(20.0, 320.0, 200.0, 32.0), no_cl, 1.0, st_plain)?;
    shown.pushRow(id_dis_grp, Rect.init(20.0, 370.0, 200.0, 40.0), no_cl, 1.0, st_plain)?;
    shown.pushRow(id_dis_btn, Rect.init(24.0, 374.0, 100.0, 32.0), no_cl, 1.0, st_plain)?;
    shown.pushRow(id_live, Rect.init(20.0, 430.0, 240.0, 24.0), no_cl, 1.0, st_plain)?;
    shown.pushRow(id_deco, Rect.init(400.0, 20.0, 16.0, 16.0), no_cl, 1.0, st_plain)?;
    * = n3; * = n4; * = n6; * = n10;

    let acc = Access.init(alloc, 32)?;
    defer acc.~init();
    acc.begin();
    acc.sync(&decl, &shown, A11yEphemera{ focus: id_btn, voice: id_row0, scroll_clock: 1 }, true)?;

    assertTrue(acc.diffs == 1, "first sync increments diffs");
    assertTrue(acc.node(id_deco) == null, "decorative icon omitted from semantic tree");
    const btn_sem = acc.node(id_btn).?;
    assertTrue(btn_sem.role == Role.Button, "save_btn role Button");
    assertTrue(std.mem.eql(u8, acc.curr.labelSlice(btn_sem), "Save"), "derived label from child Text");

    const row0_sem = acc.node(id_row0).?;
    assertTrue(row0_sem.role == Role.ListItem && row0_sem.pos_in_set == 3 && row0_sem.set_size == 50, "list row 3 of 50");
    assertTrue(row0_sem.bounds.x == 0.0 && row0_sem.bounds.y == 10.0, "parent-relative bounds under list");
    const hdr_sem = acc.node(id_hdr).?;
    assertTrue(hdr_sem.role == Role.Heading, "sticky header role Heading");

    const dis_btn_sem = acc.node(id_dis_btn).?;
    assertTrue(dis_btn_sem.isDisabled(), "DISABLED propagates to descendants");

    const sw_sem = acc.node(id_sw).?;
    assertTrue(sw_sem.role == Role.Switch && sw_sem.isChecked(), "Switch role + CHECKED");

    const tf_sem = acc.node(id_tf).?;
    assertTrue(tf_sem.role == Role.TextField && tf_sem.isReadOnly(), "TextField role + READ_ONLY");

    let spoken = OwnedBytes.init(alloc);
    defer spoken.~init();
    acc.speakInto(id_row0, *spoken)?;
    assertTrue(std.mem.eql(u8, spoken.asSlice(), "Item Three, list item, selected, 3 of 50"), "speakInto list item");
    acc.speakInto(id_sw, *spoken)?;
    assertTrue(std.mem.eql(u8, spoken.asSlice(), "Dark Mode, switch, checked"), "speakInto switch");
    acc.speakInto(id_tf, *spoken)?;
    assertTrue(std.mem.eql(u8, spoken.asSlice(), "Search, text field, query, read-only"), "speakInto text field");

    // Live-region polite announcement automatically raised on insert
    assertTrue(acc.announcementCount() == 1, "polite live announcement emitted on insert");
    assertTrue(std.mem.eql(u8, acc.announcementText(0), "Connected"), "live announcement text matches");

    // 3. Hit testing & keyboard focus navigation + platform bridge descriptors
    assertTrue(acc.hitTest(35.0, 232.0).?.eql(id_btn_txt), "hitTest finds deepest child text inside button");
    assertTrue(acc.hitTest(110.0, 235.0).?.eql(id_btn), "hitTest finds button outside text span");
    assertTrue(acc.hitTest(30.0, 280.0).?.eql(id_sw), "hitTest finds switch");

    let focus_ids = ManagedVec<Id>.init(alloc);
    defer focus_ids.~init();
    acc.focusOrder(*focus_ids)?;
    assertTrue(focus_ids.len >= 5, "focusOrder collects focusable controls");
    // Disabled child button must not be focusable
    let fi: usize = 0;
    while (fi < focus_ids.len) : (fi += 1) {
        assertTrue(!focus_ids.buf[fi].eql(id_dis_btn), "disabled button excluded from focusOrder");
    }
    const f_next = acc.focusNext(id_btn).?;
    assertTrue(f_next.eql(id_sw), "focusNext advances button -> switch");
    const f_prev = acc.focusPrev(id_sw).?;
    assertTrue(f_prev.eql(id_btn), "focusPrev retreats switch -> button");

    const ax_desc = acc.describePlatformNode(id_sw, PlatformBridgeKind.MacOsAx).?;
    assertTrue(std.mem.eql(u8, ax_desc.role_name, "AXCheckBox"), "macOS AX role mapping");
    const uia_desc = acc.describePlatformNode(id_tf, PlatformBridgeKind.WinUia).?;
    assertTrue(uia_desc.uia_control_type == 50004, "Win UIA Edit control type");
    const atspi_desc = acc.describePlatformNode(id_btn, PlatformBridgeKind.LinuxAtSpi).?;
    assertTrue(std.mem.eql(u8, atspi_desc.role_name, "push-button"), "Linux AT-SPI role mapping");

    // 4. Idle frame does zero rebuild work
    acc.begin();
    acc.sync(&decl, &shown, A11yEphemera{ focus: id_btn, voice: id_row0, scroll_clock: 1 }, false)?;
    assertTrue(acc.diffs == 1 && acc.update.isEmpty(), "idle frame skips tree diff");

    // 5. Incremental diff + assertive live preemption + C ABI packUpdate & packCoalesced
    acc.begin();
    const new_live = decl.pushBytes("Offline!")?;
    decl.text_at.buf[11] = new_live.at;
    decl.text_len.buf[11] = new_live.len;
    decl.marks.buf[4].extra = MARK_LIVE_ASSERTIVE;
    // Hide switch to trigger removal diff
    shown.alpha.buf[7] = 0.0;
    acc.sync(&decl, &shown, A11yEphemera{ focus: id_tf, voice: id_row0, scroll_clock: 1 }, false)?;
    assertTrue(acc.diffs == 2, "visibility + mark change triggers incremental diff");
    assertTrue(acc.update.removes(id_sw), "hidden switch reported in removed");
    assertTrue(acc.update.focus.?.eql(id_tf), "focus delta reported");
    assertTrue(acc.announcementCount() == 1 && std.mem.eql(u8, acc.announcementText(0), "Offline!"), "assertive live update emitted");

    let abi_nodes = ManagedVec<A11yNode>.init(alloc);
    defer abi_nodes.~init();
    let abi_removed = ManagedVec<u64>.init(alloc);
    defer abi_removed.~init();
    let abi_bytes = OwnedBytes.init(alloc);
    defer abi_bytes.~init();
    const foc_upd = acc.packUpdate(*abi_nodes, *abi_removed, *abi_bytes)?;
    assertTrue(foc_upd.?.eql(id_tf), "packUpdate returns focus");
    assertTrue(abi_removed.len == 1 && abi_removed.buf[0] == id_sw.bits, "packUpdate packs removed id");
    assertTrue(abi_nodes.len > 0 && abi_bytes.len > 0, "packUpdate rebases changed nodes & bytes");
    * = acc.packCoalesced(*abi_nodes, *abi_removed, *abi_bytes)?;
    assertTrue(abi_nodes.len == acc.curr.len(), "packCoalesced packs full live tree");

    // Suppress unused constants check
    assertTrue(EXPANDED == 2 && MARK_RADIO == 1 && MARK_IMAGE == 2 && LIVE_POLITE_FLAG == 64 && LIVE_ASSERTIVE_FLAG == 128, "flag constants");
}

fn testCanvas(alloc: std.mem.Allocator)! {
    const red = Color.fromRgb(0xEF4444, 1.0);
    const blue = Color.fromRgb(0x3B82F6, 1.0);
    const green = Color.fromRgb(0x22C55E, 1.0);

    // 1. Point math & CanvasTime
    const p0 = Pt.init(10.0, 0.0);
    const pr = p0.rotate(Pt.init(0.0, 0.0), 1.57079632679);
    assertApproxF32(pr.x, 0.0, 0.001, "Pt.rotate x");
    assertApproxF32(pr.y, 10.0, 0.001, "Pt.rotate y");
    const tm = CanvasTime.fromNs(1_500_000_000);
    assertApproxF32(tm.cycleMs(1000), 0.5, 0.0001, "CanvasTime.cycleMs");

    // 2. Stack-resident CanvasCtx: line, quad, cubic De Casteljau lowering, pulse, arc, ring, tri
    let canvas = CanvasCtx.init(Rect.init(0.0, 0.0, 400.0, 300.0), 250_000_000);
    const st_line = CanvasStrokeStyle.widthInk(2.0, red).withCaps(CAP_ROUND);
    canvas.line(Pt.init(0.0, 0.0), Pt.init(100.0, 0.0), st_line);
    canvas.quadBezier(Pt.init(0.0, 10.0), Pt.init(50.0, 60.0), Pt.init(100.0, 10.0), st_line);
    assertTrue(quadLen(Pt.init(0.0, 10.0), Pt.init(50.0, 60.0), Pt.init(100.0, 10.0)) > 100.0, "quadLen > chord");
    // High-curvature cubic lowers into multiple C1 quadratic STROKE_BEZIER segments
    canvas.cubicBezier(
        Pt.init(0.0, 100.0), Pt.init(0.0, 20.0), Pt.init(180.0, 200.0), Pt.init(180.0, 100.0),
        CanvasStrokeStyle.widthInk(3.0, blue).sliced(0.1, 0.9),
    );
    assertTrue(canvas.len() >= 4, "cubicBezier lowers into multiple quadratic segments");
    canvas.pulse(Pt.init(0.0, 0.0), Pt.init(40.0, 20.0), Pt.init(80.0, 0.0), 0.2, 0.5, 8.0, st_line.withDrift(CanvasDrift{ .Slide = 1_000_000_000 }));
    canvas.ring(Pt.init(200.0, 150.0), 40.0, 0.0, 6.2831853, 0.75, CanvasStrokeStyle.widthInk(4.0, green).withDrift(CanvasDrift{ .Spin = 3.14159265 }));
    canvas.tri(Pt.init(0.0, 0.0), Pt.init(50.0, 0.0), Pt.init(25.0, 50.0), red, green, blue, 0);
    assertTrue(canvas.triLen() == 1, "CanvasCtx emits Gouraud triangle");

    // Local clip culling
    canvas.setClip(Rect.init(0.0, 0.0, 10.0, 10.0));
    const before_n = canvas.len();
    canvas.line(Pt.init(200.0, 200.0), Pt.init(250.0, 250.0), st_line);
    assertTrue(canvas.len() == before_n, "off-clip stroke culled");
    canvas.clearClip();

    // Drift & spatial scaling & flushToFrameBuffers
    const s_breathe = drifted(canvas.strokeAt(0), CanvasDrift{ .Breathe = BreatheSpec{ period_ns: 1_000_000_000, low: 0.2 } }, 500_000_000);
    assertTrue(strokeInClip(scaleStroke(s_breathe, 2.0, 2.0), 0.0, 0.0, Rect.zero()), "scaled drifted stroke valid");
    const t_scaled = scaleTri(triScaleAlpha(canvas.triAt(0), 0.5), 2.0, 2.0);
    assertApproxF32(t_scaled.b[0], 100.0, 0.001, "scaleTri scales vertex b.x");

    let fb = FrameBuffers.init(alloc)?;
    defer fb.~init();
    canvas.flushToFrameBuffers(10.0, 20.0, 500_000_000, NO_CLIP, *fb)?;
    assertTrue(fb.strokes.len == canvas.len() && fb.tris.len == canvas.triLen(), "flushToFrameBuffers emits all strokes & tris");
    assertTrue(CTX_STROKES == 256 && CTX_TRIS == 128 && STROKE_LINE == 0 && STROKE_BEZIER == 1 && STROKE_ARC == 2, "canvas constants");

    // 3. PathBuilder: convex roundedRect + circle + concave L-polygon (ear-clip via cap:gfx.triangulate)
    let pb = PathBuilder.init(alloc);
    defer pb.~init();
    pb.roundedRect(10.0, 10.0, 120.0, 60.0, 8.0)?;
    pb.circle(200.0, 80.0, 24.0)?;
    // Concave L-shape polygon (6 vertices) -> exercises cap:gfx.triangulate ear-clipping!
    const l_pts: [6]Pt = [
        Pt.init(0.0, 0.0), Pt.init(60.0, 0.0), Pt.init(60.0, 20.0),
        Pt.init(20.0, 20.0), Pt.init(20.0, 60.0), Pt.init(0.0, 60.0),
    ];
    pb.polyline(l_pts[0..6], true)?;

    let fill_tris = ManagedVec<TriInst>.init(alloc);
    defer fill_tris.~init();
    pb.fillToTris(alloc, 1.0, blue, 1.0, NO_CLIP, 0, *fill_tris)?;
    assertTrue(fill_tris.len >= 20, "PathBuilder triangulates roundedRect + circle + concave L-poly");

    // Stroked polyline with Miter, Bevel, Round joins and Butt, Square, Round caps
    let poly_tris = ManagedVec<TriInst>.init(alloc);
    defer poly_tris.~init();
    const zigzag: [4]Pt = [Pt.init(0.0, 0.0), Pt.init(40.0, 0.0), Pt.init(40.0, 40.0), Pt.init(80.0, 40.0)];
    strokePolylineToTris(zigzag[0..4], false, PolyStrokeOpts{ width: 6.0, join: LineJoin.Miter, cap: LineCap.Square, color: red }, *poly_tris)?;
    const miter_count = poly_tris.len;
    assertTrue(miter_count >= 12, "Miter + Square cap emits quads + joins + caps");
    poly_tris.clearRetainingCapacity();
    strokePolylineToTris(zigzag[0..4], false, PolyStrokeOpts{ width: 6.0, join: LineJoin.Round, cap: LineCap.Round, color: green }, *poly_tris)?;
    assertTrue(poly_tris.len > miter_count, "Round join + Round cap emits arc fans");
    poly_tris.clearRetainingCapacity();
    strokePolylineToTris(zigzag[0..4], true, PolyStrokeOpts{ width: 4.0, join: LineJoin.Bevel, cap: LineCap.Butt, color: blue }, *poly_tris)?;
    assertTrue(poly_tris.len >= 12, "Closed polyline with Bevel join emits closing seam");

    // PathBuilder -> CanvasCtx direct curve emission
    canvas.begin();
    pb.clear();
    pb.arc(50.0, 50.0, 30.0, 0.0, 3.14159265)?;
    pb.strokeToCtx(*canvas, st_line);
    assertTrue(canvas.len() >= 2, "PathBuilder.arc -> strokeToCtx emits Bezier StrokeInsts");
}

fn testTokensAndRichText(alloc: std.mem.Allocator)! {
    // 1. Area, cell_bits, PackedColor, keys, Kitty diacritics
    const a = Area.init(0, 0, 80, 24);
    const ins = a.inset(2, 1);
    assertTrue(ins.x == 2 && ins.y == 1 && ins.w == 76 && ins.h == 22, "Area.inset");
    const split = a.splitLeft(20, 2);
    assertTrue(split.first.w == 20 && split.rest.x == 22 && split.rest.w == 58, "Area.splitLeft");
    assertTrue(a.intersect(Area.init(10, 5, 100, 10)).w == 70, "Area.intersect");

    const pc_a = PackedColor.rgb(20, 40, 60);
    const pc_b = PackedColor.hex(0xDC2626);
    const pc_mix = pc_a.tint(pc_b, 128);
    assertTrue(pc_mix.tag() == 3 && pc_mix.toRgba() != null, "PackedColor.tint RGB");
    const expected_cell: u64 = ((1 as u64) << 48) | ((1 as u64) << 32) | 65;
    assertTrue(cellA(65, (ATTR_BOLD as u64) << 32, 1) == expected_cell, "cellA packing");
    assertTrue(KITTY_PLACEHOLDER == 0x10EEEE && KITTY_DIACRITIC_COUNT == 297, "Kitty constants");
    assertTrue(kittyDiacriticIndex(0x0305).? == 0 && kittyDiacriticIndex(0x1D244).? == 296, "kittyDiacriticIndex bounds");
    assertTrue(kittyDiacriticIndex(0x0041) == null, "kittyDiacriticIndex rejects ASCII");
    assertTrue(KEY_ENTER == 13 && KEY_F1 == 57364 && (MOD_CTRL | MOD_SHIFT) == 5, "key/mod constants");

    // 2. Design Scales, OKLCH Dark/Light Theme & WCAG 2.1 Contrast (reusing cap:color)
    assertTrue(SPACE_LG == 16.0 && RADIUS_MD == 6.0 && BORDER_HAIRLINE == 1.0 && BORDER_FOCUS == 2.0, "design scales");
    assertApproxF32(contrastRatio(0xFFFFFF, 0x000000), 21.0, 0.01, "WCAG white/black 21:1");
    assertApproxF32(relativeLuminance(0xFFFFFF), 1.0, 0.001, "WCAG white luma 1.0");
    assertTrue(meetsAa(0xDEE2E7, 0x0F1216) && meetsAaa(0xDEE2E7, 0x0F1216), "Dark text passes WCAG AAA");

    const dark_rep = TokenTheme.Dark.auditContrast();
    const light_rep = TokenTheme.Light.auditContrast();
    assertTrue(dark_rep.all_primary_aaa && dark_rep.all_semantic_aa, "Dark palette WCAG audit passes");
    assertTrue(light_rep.all_primary_aaa && light_rep.all_semantic_aa, "Light palette WCAG audit passes");
    assertTrue(TokenTheme.Dark.tone(Tone.Inherit).eql(DARK_TONES[1]), "Tone.Inherit resolves to Base");
    assertTrue(TokenTheme.Light.tone(Tone.Sunken).eql(LIGHT_TONES[0]), "Light Sunken is #FFFFFF");
    assertTrue(TokenTheme.Dark.ink(Ink.code(Tok.Keyword)).bold, "Keyword code ink is bold");
    assertTrue(TokenTheme.Dark.ink(Ink.code(Tok.Comment)).italic, "Comment code ink is italic");
    assertTrue(TokenTheme.Dark.resolveTokRgb(TOK_INK_ACCENT) == DARK_INKS[3].rgb, "resolveTokRgb Accent");
    assertTrue(TokenTheme.Light.resolveTokRgb(TOK_INK_TEXT) == LIGHT_INKS[0].rgb, "resolveTokRgb Light Text");

    const sem_tok = SemanticTokens.dark();
    const hover_col = sem_tok.hoverSurface(Tone.Base);
    assertTrue(hover_col.a == 1.0, "SemanticTokens.hoverSurface opaque");
    const ramp = SemanticTokens.generateOklchSurfaceRamp(255.0, true);
    assertTrue(relativeLuminance(ramp[4]) > relativeLuminance(ramp[0]), "OKLCH dark surface ramp ascending luminance");
    assertTrue(oklchToRgb24(0.5, 0.1, 250.0) != 0, "oklchToRgb24 non-zero");

    // 3. SIMD Unicode Width, Wrapping & Ellipsis Truncation (reusing cap:unicode)
    const long_ascii = "The quick brown fox jumps over the lazy dog and verifies 32-byte SIMD scanning!";
    assertTrue(strWidthWith(long_ascii, WidthMethod.Unicode) == long_ascii.len, "SIMD ASCII width exact");
    assertTrue(strWidthWith("你好世界", WidthMethod.Unicode) == 8, "CJK double-width");
    assertTrue(isHiddenOrControl(0x200B) && !isHiddenOrControl(0x41), "isHiddenOrControl");

    const wb = wrapBreak("hello world again", 0, 17, 11);
    assertTrue(wb.end == 11 && wb.next == 12 && wb.cols == 11, "wrapBreak splits on space");
    let cursor: usize = 0;
    const l1 = nextWrappedLine("alpha beta\ngamma", 8, *cursor);
    const l2 = nextWrappedLine("alpha beta\ngamma", 8, *cursor);
    const l3 = nextWrappedLine("alpha beta\ngamma", 8, *cursor);
    assertTrue(l1.cols == 5 && l2.cols == 4 && l3.cols == 5, "nextWrappedLine multi-line");

    const tr_mid = trim("abcdefghijkl", 0, 12, 7, Cut.Middle);
    assertTrue(tr_mid.dots && tr_mid.head == 3 && tr_mid.tail == 9, "trim Middle");
    let fitted = fit(alloc, "abcdefghijkl", 7, Cut.Right)?;
    defer fitted.~init();
    assertTrue(std.mem.eql(u8, fitted.asSlice(), "abcdef…"), "fit Right ellipsis");

    // 4. Pure-Integer Pt64 RichText Layout + Inline Atoms + Ellipsis + UAX #9 BiDi RTL
    let doc = RichDoc.init(alloc);
    defer doc.~init();
    let base_st = TextStyle.defaultStyle().withFlag(TEXT_FLAG_ITALIC | TEXT_FLAG_UNDERLINE);
    base_st.font = FontSlot.Ui;
    base_st.wrap = TextWrap.Words;
    base_st.max_lines = 2;
    base_st.overflow = TextOverflow.EllipsisEnd;
    base_st.text_align = RichTextAlign.Start;
    const s0 = doc.pushStyle(base_st)?;
    * = doc.pushText("Hello ", s0)?;
    * = doc.pushAtom(InlineAtom{ width: Pt64.fromPt(16).raw, height: Pt64.fromPt(16).raw, baseline: Pt64.fromPt(12).raw, id: 77, style_ix: s0, atom_align: AtomAlign.Baseline })?;
    * = doc.pushText(" world wide rich text layout kernel!", s0)?;

    const meas = FixedMeasurer.init(Pt64.fromPt(8).raw, RichFontMetrics{ ascent: 768, descent: 192, leading: 64, cap_height: 640, x_height: 448 });
    let layout = RichLayout.init(alloc);
    defer layout.~init();
    layoutRich(&doc, Pt64.fromPt(120).raw, meas, *layout)?;
    assertTrue(layout.lineCount() == 2 && layout.truncated, "RichLayout wraps & truncates at max_lines=2");
    assertTrue(layout.runs.buf[layout.runCount() - 1].is_ellipsis, "EllipsisEnd emits ellipsis run");
    assertTrue(layout.hitTestRun(Pt64.fromPt(10).raw, 100) != null, "RichLayout.hitTestRun hits line 0");

    // Warm relayout with EllipsisMiddle under NoWrap
    doc.styles.buf[0].wrap = TextWrap.NoWrap;
    doc.styles.buf[0].overflow = TextOverflow.EllipsisMiddle;
    layoutRich(&doc, Pt64.fromPt(80).raw, meas, *layout)?;
    assertTrue(layout.lineCount() == 1 && layout.truncated, "NoWrap + EllipsisMiddle truncates to 1 line");

    // UAX #9 BiDi RTL integration (Hebrew + embedded ASCII number)
    let rtl_doc = RichDoc.init(alloc);
    defer rtl_doc.~init();
    let rtl_st = TextStyle.defaultStyle();
    rtl_st.direction = TextDirection.Auto;
    rtl_st.wrap = TextWrap.NoWrap;
    const rs0 = rtl_doc.pushStyle(rtl_st)?;
    const hebrew_mix = "שלום 123 abc";
    assertTrue(detectBidiRtl(hebrew_mix), "detectBidiRtl detects Hebrew strong R");
    * = rtl_doc.pushText(hebrew_mix, rs0)?;
    layoutRich(&rtl_doc, Pt64.fromPt(300).raw, meas, *layout)?;
    assertTrue(layout.lineCount() == 1 && layout.lines.buf[0].rtl, "RichLayout auto-detects RTL and sets line.rtl");
    assertTrue(layout.runCount() >= 2, "RTL line splits directional runs");
    // Visual left-to-right order: the trailing LTR segment ("abc") appears left of the leading Hebrew word ("שלום")
    const first_vis = layout.runs.buf[0];
    const last_vis = layout.runs.buf[layout.runCount() - 1];
    assertTrue(first_vis.byte_start > last_vis.byte_start, "L2 visual reorder places Hebrew on right and LTR on left");
}

pub fn main()! {
    let dbg = std.heap.DebugAllocator(.{}){};
    defer {
        const status = dbg.deinit();
        if (status == .leak) @panic("MEMORY LEAK DETECTED in testCapUiA11yCanvas");
    }
    const alloc = dbg.allocator();

    testA11y(alloc)?;
    testCanvas(alloc)?;
    testTokensAndRichText(alloc)?;

    std.debug.print("ALL PASS: @cap/ui Phase 2 Track 2-4 (A11y + 2D Canvas + Design Tokens & RichText, 0 leaks)\n", .{});
}
