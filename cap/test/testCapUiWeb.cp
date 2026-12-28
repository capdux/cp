// Origin: Integration test suite for Phase 4 Track 4-3 `@cap/ui/web` (ported from _ref/blood/pkg/ui/web MIT commit 302a713fa5f2)
// Exercises: `WebFrameHeader` (128 B) & `SurfaceWire` (64 B) C-ABI binary sizes/offsets,
// 12-plane growable `WebFrameSnapshot` packing & `copy*` pulls, pointer/wheel/key/IME/A11y routing,
// zero-key modality sentinel, DOM editor UTF-16/UTF-8 `edit`/`editUtf16` & `filterNonEditableRuns`,
// modal dialog `FLAG_MODAL` detection, portal `SurfaceWire` placement, `reserve`, `EV_QUIT`,
// and `std.heap.DebugAllocator` 0-leak verification.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    Color, CornerRadii, GlyphInst, IconRun, Id, ImageInst, NO_KEY, NO_NODE,
    QuadInst, Rect, StrokeInst, TextRun, ThemeKind, TriInst, key, textRun,
} from "../../packages/@cap/ui/src/gpu/abi.cp";
import { ClipRect } from "../../packages/@cap/ui/src/gpu/clipIndex.cp";
import { A11yNode, Role, Sem } from "../../packages/@cap/ui/src/a11y.cp";
import { Align, BoxSpec, Insets, Overscroll, Sizing, Style } from "../../packages/@cap/ui/src/style.cp";
import { Cause, FrameKind, NO_SLOT, NodeKind, SurfaceAt } from "../../packages/@cap/ui/src/slab/slab.cp";
import { Selection } from "../../packages/@cap/ui/src/text/editCore.cp";
import { FieldChange, FieldOperation } from "../../packages/@cap/ui/src/field/textField.cp";
import { FieldBinding, FieldKind } from "../../packages/@cap/ui/src/view/events.cp";
import {
    A11Y_ACT_FOCUS, A11Y_ACT_PRESS, COMMIT_COMPOSED, EV_A11Y_ACTION, EV_COMMIT, EV_DOWN,
    EV_KEY, EV_MOVE, EV_PREEDIT, EV_QUIT, EV_RESIZE, EV_SCROLL, EV_UP,
} from "../../packages/@cap/ui/src/window/coreEvents.cp";
import * as rt from "../../packages/@cap/ui/src/runtime/index.cp";
import * as web from "../../packages/@cap/ui/src/web/index.cp";

enum WebMsg: u8 {
    ClickBtn = 1,
    CloseModal = 2,
    QuitApp = 3,
}

struct WebDemoApp {
    clicks: u32 = 0,
    show_modal: bool = false,
    hide_field_offscreen: bool = false,
    field_text: OwnedBytes,
    field_rev: u64 = 1,
    field_anchor: usize = 0,
    field_caret: usize = 0,
    edit_ops_seen: u32 = 0,

    static fn init(alloc: std.mem.Allocator): WebDemoApp ! RaiiColError {
        let txt = OwnedBytes.init(alloc);
        let ok = false; defer if (!ok) txt.~init();
        txt.appendSlice("Hi\xF0\x9F\x98\x80!")?;
        ok = true;
        return WebDemoApp{ field_text: move txt, field_rev: 1, field_anchor: 0, field_caret: 7 };
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.field_text.~init(); }
}

fn check(cond: bool, label: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{label});
        @panic("testCapUiWeb assertion failed");
    }
}

fn drawWebApp(app: &WebDemoApp, sc: *rt.Scene<WebMsg>): void ! RaiiColError {
    const id_root = key("web_root");
    const id_title = key("web_title");
    const id_btn = key("web_btn");
    const id_field = key("web_input");
    const id_portal = key("web_portal");
    const id_scroll = key("web_scroll");
    const id_backdrop = key("web_modal_backdrop");
    const id_dialog = key("web_modal_dialog");

    let root_style = Style.plain();
    root_style.bg = Color{ r: 0.08, g: 0.09, b: 0.12, a: 1.0 };
    root_style.pad = Insets.all(10.0);
    const s_root = sc.slab.decl.internStyle(NO_SLOT, root_style)?;

    let btn_style = Style.plain();
    btn_style.bg = Color{ r: 0.18, g: 0.45, b: 0.88, a: 1.0 };
    btn_style.pad = Insets.xy(12.0, 6.0);
    const s_btn = sc.slab.decl.internStyle(NO_SLOT, btn_style)?;

    let field_style = Style.plain();
    field_style.bg = Color{ r: 0.14, g: 0.16, b: 0.20, a: 1.0 };
    field_style.pad = Insets.xy(8.0, 4.0);
    const s_field = sc.slab.decl.internStyle(NO_SLOT, field_style)?;

    let scroll_style = Style.plain();
    scroll_style.clip_children = true;
    scroll_style.overscroll = Overscroll.Stretch;
    const s_scroll = sc.slab.decl.internStyle(NO_SLOT, scroll_style)?;

    let portal_style = Style.plain();
    portal_style.radius = 8.0;
    const s_portal = sc.slab.decl.internStyle(NO_SLOT, portal_style)?;

    // Root column
    const n_root = sc.slab.decl.pushNode(
        id_root, NodeKind{ .Col = Align.Start },
        BoxSpec{ w: Sizing.Fill, h: Sizing.Fill, gap: 8.0 }, NO_NODE, s_root,
    )?;

    // Static label
    * = sc.slab.decl.pushTextNode(
        id_title, NodeKind.Text,
        BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(24.0) }, n_root, 0, "CP Web Surface",
    )?;

    // Interactive button (node 2)
    const n_btn = sc.slab.decl.pushTextNode(
        id_btn, NodeKind.Button,
        BoxSpec{ w: Sizing.fixed(180.0), h: Sizing.fixed(36.0) }, n_root, s_btn, "Click Me",
    )?;
    const msg_idx: u32 = sc.live_msgs.len as u32;
    sc.live_msgs.push(WebMsg.ClickBtn)?;
    sc.slab.decl.msg.buf[n_btn as usize] = msg_idx;

    // Single-line editable field (node 3) — optionally pushed offscreen via zero-size clip
    const fval = app.field_text.asSlice();
    if (app.hide_field_offscreen) {
        let clip_zero = Style.plain();
        clip_zero.clip_children = true;
        const s_cz = sc.slab.decl.internStyle(NO_SLOT, clip_zero)?;
        const n_hide = sc.slab.decl.pushNode(
            key("web_offscreen_box"), NodeKind{ .Col = Align.Start },
            BoxSpec{ w: Sizing.fixed(0.0), h: Sizing.fixed(0.0) }, n_root, s_cz,
        )?;
        const n_field = sc.slab.decl.pushTextNode(
            id_field, NodeKind.Button,
            BoxSpec{ w: Sizing.fixed(220.0), h: Sizing.fixed(34.0) }, n_hide, s_field, fval,
        )?;
        sc.live_meta.markField(n_field, false)?;
        sc.live_fields.push(FieldBinding{
            node: n_field, id: id_field,
            selection: Selection{ anchor: app.field_anchor, caret: app.field_caret },
            text_rev: app.field_rev, kind: FieldKind.SingleLine,
            value_len: fval.len as u32, read_only: false,
        })?;
        sc.slab.decl.closeNode(n_hide);
    } else {
        const n_field = sc.slab.decl.pushTextNode(
            id_field, NodeKind.Button,
            BoxSpec{ w: Sizing.fixed(220.0), h: Sizing.fixed(34.0) }, n_root, s_field, fval,
        )?;
        sc.live_meta.markField(n_field, false)?;
        sc.live_fields.push(FieldBinding{
            node: n_field, id: id_field,
            selection: Selection{ anchor: app.field_anchor, caret: app.field_caret },
            text_rev: app.field_rev, kind: FieldKind.SingleLine,
            value_len: fval.len as u32, read_only: false,
        })?;
    }

    // Hosted portal surface (slot 7)
    const n_portal = sc.slab.decl.pushNode(
        id_portal, NodeKind{ .Surface = 7 },
        BoxSpec{ w: Sizing.fixed(240.0), h: Sizing.fixed(100.0) }, n_root, s_portal,
    )?;
    sc.slab.decl.surfaces.push(SurfaceAt{ node: n_portal, slot_id: 7 })?;

    // Scrollable region
    const n_scroll = sc.slab.decl.pushNode(
        id_scroll, NodeKind.Scroll,
        BoxSpec{ w: Sizing.fixed(240.0), h: Sizing.fixed(80.0), gap: 4.0 }, n_root, s_scroll,
    )?;
    let row: u64 = 0;
    while (row < 8) : (row += 1) {
        const rid = rt.idIndex(id_scroll, row);
        * = sc.slab.decl.pushTextNode(rid, NodeKind.Text, BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(28.0) }, n_scroll, 0, "Item")?;
    }
    sc.slab.decl.closeNode(n_scroll);

    // Optional modal overlay dialog
    if (app.show_modal) {
        let ov_style = Style.plain();
        ov_style.overlay = true;
        ov_style.blocks_input = true;
        ov_style.bg = Color{ r: 0.0, g: 0.0, b: 0.0, a: 0.6 };
        const s_ov = sc.slab.decl.internStyle(NO_SLOT, ov_style)?;
        sc.slab.decl.has_overlay = true;

        let dlg_style = Style.plain();
        dlg_style.overlay = true;
        dlg_style.bg = Color{ r: 0.15, g: 0.17, b: 0.22, a: 1.0 };
        const s_dlg = sc.slab.decl.internStyle(NO_SLOT, dlg_style)?;

        const n_bd = sc.slab.decl.pushNode(
            id_backdrop, NodeKind{ .Col = Align.Center },
            BoxSpec{ w: Sizing.fixed(400.0), h: Sizing.fixed(300.0) }, n_root, s_ov,
        )?;
        const n_dlg = sc.slab.decl.pushNode(
            id_dialog, NodeKind{ .Col = Align.Start },
            BoxSpec{ w: Sizing.fixed(280.0), h: Sizing.fixed(140.0) }, n_bd, s_dlg,
        )?;
        * = sc.slab.decl.pushTextNode(
            key("web_dlg_title"), NodeKind.Text,
            BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(24.0) }, n_dlg, s_dlg, "Confirm Action",
        )?;
        sc.slab.decl.closeNode(n_dlg);
        sc.slab.decl.closeNode(n_bd);
    }

    sc.slab.decl.closeNode(n_root);
}

fn onWebMsg(app: *WebDemoApp, msg: WebMsg, cmds: *rt.Cmds<WebMsg>): void ! RaiiColError {
    switch (msg) {
        .ClickBtn => { app.clicks += 1; },
        .CloseModal => { app.show_modal = false; },
        .QuitApp => { cmds.quit()?; },
    }
}

fn onWebFieldEdit(app: *WebDemoApp, sc: *rt.Scene<WebMsg>, target: Id, change: FieldChange): bool ! RaiiColError {
    if (!target.eql(key("web_input"))) return false;
    app.edit_ops_seen += 1;
    const lo = if (change.selection.anchor < change.selection.caret) change.selection.anchor else change.selection.caret;
    const hi = if (change.selection.anchor > change.selection.caret) change.selection.anchor else change.selection.caret;
    if (change.operation == FieldOperation.Select) {
        app.field_anchor = change.selection.anchor;
        app.field_caret = change.selection.caret;
        // Also mirror selection into live field binding so settleFieldEdit sees fresh selection
        let i: usize = 0;
        while (i < sc.live_fields.len) : (i += 1) {
            if (sc.live_fields.buf[i].id.eql(target)) {
                sc.live_fields.buf[i].selection = change.selection;
            }
        }
        return true;
    }
    if (change.operation == FieldOperation.Type || change.operation == FieldOperation.Paste || change.operation == FieldOperation.Commit) {
        let next = OwnedBytes.init(app.field_text.alloc);
        let ok = false; defer if (!ok) next.~init();
        const cur = app.field_text.asSlice();
        if (lo > cur.len || hi > cur.len) return false;
        next.appendSlice(cur[0..lo])?;
        next.appendSlice(change.text)?;
        next.appendSlice(cur[hi..cur.len])?;
        ok = true;
        app.field_text.~init();
        app.field_text = move next;
        const end_pos = lo + change.text.len;
        app.field_anchor = end_pos;
        app.field_caret = end_pos;
        app.field_rev += 1;
        return true;
    }
    if (change.operation == FieldOperation.Backspace) {
        const cur = app.field_text.asSlice();
        if (lo == hi && lo == 0) return true;
        const del_lo = if (lo == hi) (lo - 1) else lo;
        let next = OwnedBytes.init(app.field_text.alloc);
        let ok = false; defer if (!ok) next.~init();
        next.appendSlice(cur[0..del_lo])?;
        next.appendSlice(cur[hi..cur.len])?;
        ok = true;
        app.field_text.~init();
        app.field_text = move next;
        app.field_anchor = del_lo;
        app.field_caret = del_lo;
        app.field_rev += 1;
        return true;
    }
    return true;
}

fn testAbiLayoutsAndCodecs() {
    // Verify exact C-ABI sizes & alignments matching `packages/@cap/ui-host/web/abi.js`
    check(@sizeOf(web.WebFrameHeader) == 128, "sizeof(WebFrameHeader) == 128");
    check(@alignOf(web.WebFrameHeader) == 4, "alignof(WebFrameHeader) == 4");
    check(@sizeOf(web.SurfaceWire) == 64, "sizeof(SurfaceWire) == 64");
    check(@alignOf(web.SurfaceWire) == 4, "alignof(SurfaceWire) == 4");
    check(@sizeOf(QuadInst) == 80, "sizeof(QuadInst) == 80");
    check(@sizeOf(TriInst) == 64, "sizeof(TriInst) == 64");
    check(@sizeOf(IconRun) == 48, "sizeof(IconRun) == 48");
    check(@sizeOf(TextRun) == 64, "sizeof(TextRun) == 64");
    check(@sizeOf(GlyphInst) == 32, "sizeof(GlyphInst) == 32");
    check(@sizeOf(StrokeInst) == 64, "sizeof(StrokeInst) == 64");
    check(@sizeOf(ImageInst) == 64, "sizeof(ImageInst) == 64");
    check(@sizeOf(ClipRect) == 32, "sizeof(ClipRect) == 32");
    check(@sizeOf(A11yNode) == 64, "sizeof(A11yNode) == 64");

    // Verify exact field byte offsets in WebFrameHeader
    check(@offsetOf(web.WebFrameHeader, "abi") == 0, "WebFrameHeader.abi == 0");
    check(@offsetOf(web.WebFrameHeader, "flags") == 4, "WebFrameHeader.flags == 4");
    check(@offsetOf(web.WebFrameHeader, "quads") == 8, "WebFrameHeader.quads == 8");
    check(@offsetOf(web.WebFrameHeader, "surfaces") == 52, "WebFrameHeader.surfaces == 52");
    check(@offsetOf(web.WebFrameHeader, "focus_lo") == 56, "WebFrameHeader.focus_lo == 56");
    check(@offsetOf(web.WebFrameHeader, "deadline_lo") == 64, "WebFrameHeader.deadline_lo == 64");
    check(@offsetOf(web.WebFrameHeader, "selection_anchor") == 72, "WebFrameHeader.selection_anchor == 72");
    check(@offsetOf(web.WebFrameHeader, "selection_caret") == 76, "WebFrameHeader.selection_caret == 76");
    check(@offsetOf(web.WebFrameHeader, "glass_layers") == 80, "WebFrameHeader.glass_layers == 80");
    check(@offsetOf(web.WebFrameHeader, "glyph_layers") == 84, "WebFrameHeader.glyph_layers == 84");
    check(@offsetOf(web.WebFrameHeader, "focus_rev_lo") == 88, "WebFrameHeader.focus_rev_lo == 88");
    check(@offsetOf(web.WebFrameHeader, "focus_value_at") == 96, "WebFrameHeader.focus_value_at == 96");
    check(@offsetOf(web.WebFrameHeader, "focus_value_len") == 100, "WebFrameHeader.focus_value_len == 100");

    // Verify SurfaceWire offsets
    check(@offsetOf(web.SurfaceWire, "slot_id") == 0, "SurfaceWire.slot_id == 0");
    check(@offsetOf(web.SurfaceWire, "flags") == 4, "SurfaceWire.flags == 4");
    check(@offsetOf(web.SurfaceWire, "x") == 8, "SurfaceWire.x == 8");
    check(@offsetOf(web.SurfaceWire, "tl") == 24, "SurfaceWire.tl == 24");
    check(@offsetOf(web.SurfaceWire, "clip_x") == 40, "SurfaceWire.clip_x == 40");
    check(@offsetOf(web.SurfaceWire, "pad0") == 56, "SurfaceWire.pad0 == 56");
    check(@offsetOf(web.SurfaceWire, "pad1") == 60, "SurfaceWire.pad1 == 60");

    // Header wire round-trip
    const h = web.FrameHeader{
        focus_ring: true,
        wakeup: web.WebWakeup.at(9_000_000_123),
        quads: 12, tris: 3, icons: 2, runs: 5, glyphs: 14, strokes: 4, images: 1, clips: 2,
        text_bytes: 120, controls: 4, name_bytes: 64, surfaces: 1,
        focus: 0x11223344_55667788,
        selection_anchor: 2, selection_caret: 7,
        glass_layers: 1, glyph_layers: 2,
        quit: false, focus_rev: 0x00000002_00000009,
        has_focus_value: true, focus_value_at: 16, focus_value_len: 10,
        has_modal: true,
    };
    let bytes: [128]u8 = [0; 128];
    check(web.writeHeaderBytes(h, bytes[0..128]) == 1, "writeHeaderBytes ok");
    const wire = web.readHeaderBytes(bytes[0..128]) ?? @panic("readHeaderBytes null");
    check(wire.abi == web.ABI_VERSION, "wire.abi == 2");
    check(wire.focusId() == 0x11223344_55667788, "wire focus 64-bit round-trip");
    check(wire.deadlineNs() == 9_000_000_123, "wire deadline 64-bit round-trip");
    check(wire.focusRev() == 0x00000002_00000009, "wire focus_rev 64-bit round-trip");
    check((wire.flags & web.FLAG_MODAL) != 0, "FLAG_MODAL set");
    check((wire.flags & web.FLAG_HAS_FOCUS_VALUE) != 0, "FLAG_HAS_FOCUS_VALUE set");
    const back = web.FrameHeader.fromWire(wire);
    check(back.eql(h), "FrameHeader round-trip equality");

    // Wakeup precedence (Quit > Now > At > Idle)
    check(web.WebWakeup.decodeFlags(web.FLAG_QUIT | web.FLAG_ANIMATING | web.FLAG_HAS_DEADLINE, 99).isIdle(), "Quit wins wakeup");
    check(web.WebWakeup.decodeFlags(web.FLAG_ANIMATING | web.FLAG_HAS_DEADLINE, 99).isNow(), "Now wins over At");
    const wk_at = web.WebWakeup.decodeFlags(web.FLAG_BUSY | web.FLAG_HAS_DEADLINE, 5_000_000);
    check(wk_at.isAt() && wk_at.deadline_ns == 5_000_000, "At deadline decoded");

    // All 9 FieldOperation wire codes
    let code: u32 = 0;
    while (code <= 8) : (code += 1) {
        const op = web.decodeEditOp(code) ?? @panic("decodeEditOp failed");
        check(web.encodeEditOp(op) == code, "edit op round-trip");
    }
    check(web.decodeEditOp(99) == null, "unknown edit op rejected");

    // UTF-16 <-> UTF-8 surrogate pair & CJK conversions
    const emoji_str = "A\xF0\x9F\x98\x80B"; // 'A' (1B/1u16), '😀' (4B/2u16), 'B' (1B/1u16)
    check(web.utf8Valid(emoji_str), "valid utf8 emoji");
    check(!web.utf8Valid("\xFF\xFE"), "invalid utf8 rejected");
    check(web.utf8ToUtf16Offset(emoji_str, 0) == 0, "u8->u16 0");
    check(web.utf8ToUtf16Offset(emoji_str, 1) == 1, "u8->u16 after A");
    check(web.utf8ToUtf16Offset(emoji_str, 5) == 3, "u8->u16 after emoji (surrogate pair)");
    check(web.utf8ToUtf16Offset(emoji_str, 6) == 4, "u8->u16 end");
    check(web.utf16ToUtf8Offset(emoji_str, 1) == 1, "u16->u8 1");
    check(web.utf16ToUtf8Offset(emoji_str, 2) == 1, "u16->u8 mid-surrogate clamps down");
    check(web.utf16ToUtf8Offset(emoji_str, 3) == 5, "u16->u8 after emoji");
    check(web.utf16ToUtf8Offset(emoji_str, 4) == 6, "u16->u8 end");
}

fn testRunFiltering(alloc: std.mem.Allocator): void ! RaiiColError {
    // 3 runs: normal label [0..5], single-line field covered by HTML input [5..10], IME preedit [15..20]
    let src: [3]TextRun = [
        textRun(Rect.init(0, 0, 50, 20), Rect.zero(), 0, 5, 14.0, 0, 0, 255, 255, 255, 255),
        textRun(Rect.init(0, 30, 80, 20), Rect.zero(), 5, 5, 14.0, 0, 0, 255, 255, 255, 255),
        textRun(Rect.init(0, 60, 80, 20), Rect.zero(), 15, 5, 14.0, 0, 0, 255, 255, 255, 255),
    ];
    let fields: [1]FieldBinding = [
        FieldBinding{ node: 1, id: key("f1"), kind: FieldKind.SingleLine, value_len: 5, read_only: false },
    ];
    let ctrl_nodes: [1]u32 = [1];
    let text_at: [2]u32 = [0, 5];
    let text_len: [2]u32 = [5, 5];
    let dst = ManagedVec<TextRun>.init(alloc);
    defer dst.~init();

    web.filterNonEditableRuns(
        src[0..3], fields[0..1], ctrl_nodes[0..1], text_at[0..2], text_len[0..2],
        15, 99, 5, *dst,
    )?;
    check(dst.len == 1, "filterNonEditableRuns keeps only non-editable label run");
    check(dst.buf[0].byte_off == 0 && dst.buf[0].byte_len == 5, "kept run is [0..5]");
}

fn testWebSurfaceEndToEnd(alloc: std.mem.Allocator): void ! RaiiColError {
    let app = WebDemoApp.init(alloc)?;
    defer app.~init();

    let surf = web.WebSurface<WebMsg>.open(alloc, 800.0, 600.0, false)?;
    defer surf.~init();

    // Frame 1: initial resize & render
    const h1 = surf.step(WebDemoApp, *app, 10_000_000, EV_RESIZE, 0, 800 * 16, 600 * 16, drawWebApp, onWebMsg)?;
    check(!h1.quit, "frame 1 not quit");
    check(h1.quads > 0, "frame 1 emitted quads");
    check(h1.runs > 0, "frame 1 emitted text runs");
    check(h1.controls >= 2, "frame 1 projected interactive controls (button + input)");
    check(h1.text_bytes > 0, "frame 1 text bytes > 0");
    check(h1.name_bytes > 0, "frame 1 a11y name bytes > 0");
    check(h1.surfaces == 1, "frame 1 emitted 1 portal SurfaceWire");
    check(!h1.has_modal, "frame 1 has no modal dialog");

    // Verify portal SurfaceWire placement
    let portals: [2]web.SurfaceWire = [web.SurfaceWire{}, web.SurfaceWire{}];
    const np = surf.copySurfaces(portals[0..2]);
    check(np == 1, "copySurfaces returned 1");
    check(portals[0].slot_id == 7, "portal slot_id == 7");
    check(portals[0].isVisible(), "portal visible");
    check(portals[0].w > 200.0 && portals[0].h > 90.0, "portal rect dimensions valid");
    check(portals[0].tl == 8.0, "portal corner radius tl == 8.0");

    // Pack 12-plane growable WebFrameSnapshot and verify offsets & contents
    let snap = web.WebFrameSnapshot.init(alloc);
    defer snap.~init();
    const wire1 = surf.packSnapshot(*snap)?;
    check(wire1.abi == web.ABI_VERSION, "snapshot header abi == 2");
    check(snap.headerBytes().len == web.HEADER_BYTES, "snapshot header is 128 bytes");
    const parsed_hdr = web.readHeaderBytes(snap.headerBytes()) ?? @panic("snapshot header parse failed");
    check(parsed_hdr.eql(wire1), "snapshot binary header matches struct");
    check(snap.span(web.WebPlaneId.Quads).count == h1.quads, "snapshot quads count matches");
    check(snap.span(web.WebPlaneId.Quads).byte_len == h1.quads * 80, "snapshot quads byte_len == count*80");
    check((snap.span(web.WebPlaneId.Quads).byte_off & 15) == 0, "quads plane 16-byte aligned");
    check(snap.span(web.WebPlaneId.Surfaces).count == 1, "snapshot surfaces count == 1");
    check(snap.planeBytes(web.WebPlaneId.Surfaces).len == 64, "snapshot surfaces payload == 64 B");

    // Pointer click on button via hit coordinates from A11y controls
    const btn_id = key("web_btn");
    const field_id = key("web_input");
    let bx: f32 = 0.0; let by: f32 = 0.0; let found_btn = false;
    const ctrls = surf.controlsSlice();
    let ci: usize = 0;
    while (ci < ctrls.len) : (ci += 1) {
        if (ctrls[ci].id == btn_id.bits) {
            bx = ctrls[ci].x + ctrls[ci].w * 0.5;
            by = ctrls[ci].y + ctrls[ci].h * 0.5;
            found_btn = true;
        }
    }
    check(found_btn, "found button in projected A11y controls");

    const px16: i32 = (bx * 16.0) as i32;
    const py16: i32 = (by * 16.0) as i32;
    * = surf.step(WebDemoApp, *app, 20_000_000, EV_MOVE, 0, px16, py16, drawWebApp, onWebMsg)?;
    * = surf.step(WebDemoApp, *app, 21_000_000, EV_DOWN, 0, px16, py16, drawWebApp, onWebMsg)?;
    * = surf.step(WebDemoApp, *app, 22_000_000, EV_UP, 0, px16, py16, drawWebApp, onWebMsg)?;
    check(app.clicks == 1, "pointer down+up on button dispatched WebMsg.ClickBtn");

    // Wheel scroll event routing
    * = surf.step(WebDemoApp, *app, 25_000_000, EV_SCROLL, 0, 0, -48 * 16, drawWebApp, onWebMsg)?;

    // A11y focus on editable field preserves pointer_focus, then zero-key sentinel clears it
    const flo: i32 = @bitCast((field_id.bits & 0xFFFF_FFFF) as u32);
    const fhi: i32 = @bitCast(((field_id.bits >> 32) & 0xFFFF_FFFF) as u32);
    const hf = surf.step(WebDemoApp, *app, 30_000_000, EV_A11Y_ACTION, A11Y_ACT_FOCUS, flo, fhi, drawWebApp, onWebMsg)?;
    check(hf.focus == field_id.bits, "EV_A11Y_ACTION focused text field");
    check(surf.scene.eph.pointer_focus, "pointer_focus preserved after pointer-driven HTML focus");
    * = surf.step(WebDemoApp, *app, 31_000_000, EV_KEY, 0, 0, 0, drawWebApp, onWebMsg)?;
    check(!surf.scene.eph.pointer_focus, "zero-key sentinel cleared pointer_focus");

    // DOM editor UTF-16 edit: field currently holds "Hi😀!" (UTF-16 indices: H=0, i=1, 😀=2..4, !=4..5)
    // Stale basis rejected
    const stale_ok = surf.edit(WebDemoApp, *app, field_id.bits, 32_000_000, 999, web.EDIT_TYPE, 0, 0, "X", onWebFieldEdit)?;
    check(!stale_ok, "stale edit basis rejected");
    // Invalid UTF-8 rejected
    const bad_utf8 = surf.edit(WebDemoApp, *app, field_id.bits, 32_000_000, app.field_rev, web.EDIT_TYPE, 0, 0, "\xFF", onWebFieldEdit)?;
    check(!bad_utf8, "invalid UTF-8 edit rejected");
    // Replace '!' (UTF-16 range 4..5) with " CP" via editUtf16
    const edit_ok = surf.editUtf16(WebDemoApp, *app, field_id.bits, 33_000_000, app.field_rev, web.EDIT_PASTE, 4, 5, " CP", onWebFieldEdit)?;
    check(edit_ok, "editUtf16 succeeded");
    check(std.mem.eql(u8, app.field_text.asSlice(), "Hi\xF0\x9F\x98\x80 CP"), "editUtf16 spliced after surrogate pair accurately");
    const h_ed = surf.step(WebDemoApp, *app, 34_000_000, 0, 0, 0, 0, drawWebApp, onWebMsg)?;
    check(h_ed.focus_rev == 2, "focus_rev incremented to 2 after edit");

    // IME preedit + commit via stepIme
    * = surf.stepIme(WebDemoApp, *app, 35_000_000, EV_PREEDIT, 6, 0, 6, "\xE4\xBD\xA0\xE5\xA5\xBD", drawWebApp, onWebMsg)?;
    * = surf.stepIme(WebDemoApp, *app, 36_000_000, EV_COMMIT, COMMIT_COMPOSED, 6, 0, "\xE4\xBD\xA0\xE5\xA5\xBD", drawWebApp, onWebMsg)?;

    // Offscreen focused editable single-line field sets FLAG_HAS_FOCUS_VALUE
    app.hide_field_offscreen = true;
    surf.scene.invalidate();
    const h_off = surf.step(WebDemoApp, *app, 38_000_000, 0, 0, 0, 0, drawWebApp, onWebMsg)?;
    check(h_off.has_focus_value, "offscreen focused single-line field sets has_focus_value");
    const fv = surf.focusValue() ?? @panic("focusValue null for offscreen focused field");
    check(std.mem.eql(u8, fv, app.field_text.asSlice()), "focusValue matches authoritative UTF-8 field text");
    app.hide_field_offscreen = false;

    // Modal overlay dialog detection:
    // (a) Blocking overlay without semantic Role.Dialog must NOT set FLAG_MODAL.
    app.show_modal = true;
    surf.scene.invalidate();
    const h_ov_only = surf.step(WebDemoApp, *app, 40_000_000, 0, 0, 0, 0, drawWebApp, onWebMsg)?;
    check(!h_ov_only.has_modal, "blocking overlay without Role.Dialog does not set has_modal");

    // (b) Visible Role.Dialog inside active blocking overlay backdrop sets FLAG_MODAL.
    const dlg_id = key("web_modal_dialog");
    if (existing_ix := surf.scene.a11y.curr.find(dlg_id)) {
        surf.scene.a11y.curr.nodes.buf[existing_ix].role = Role.Dialog;
    } else {
        surf.scene.a11y.curr.nodes.push(Sem{ id: dlg_id, role: Role.Dialog })?;
        surf.scene.a11y.curr.ids.push(dlg_id)?;
        surf.scene.a11y.curr.seal()?;
    }
    check(web.hasActiveModalDialog(WebMsg, &surf.scene), "hasActiveModalDialog true with Role.Dialog");
    const h_mod = surf.finishStep(false)?;
    check(h_mod.has_modal, "visible Role.Dialog inside blocking overlay sets has_modal");
    const mod_wire = h_mod.toWire();
    check((mod_wire.flags & web.FLAG_MODAL) != 0, "FLAG_MODAL bit set in WebFrameHeader");

    // Grow surface capacity via reserve() while live
    surf.reserve(256)?;
    app.show_modal = false;
    surf.scene.invalidate();
    const h_post = surf.step(WebDemoApp, *app, 42_000_000, 0, 0, 0, 0, drawWebApp, onWebMsg)?;
    check(!h_post.has_modal, "has_modal cleared after dialog closes");

    // EV_A11Y_ACTION press on button
    const blo: i32 = @bitCast((btn_id.bits & 0xFFFF_FFFF) as u32);
    const bhi: i32 = @bitCast(((btn_id.bits >> 32) & 0xFFFF_FFFF) as u32);
    * = surf.step(WebDemoApp, *app, 45_000_000, EV_A11Y_ACTION, A11Y_ACT_PRESS, blo, bhi, drawWebApp, onWebMsg)?;
    check(app.clicks == 2, "EV_A11Y_ACTION press dispatched WebMsg.ClickBtn");

    // EV_QUIT terminates surface cleanly
    const h_quit = surf.step(WebDemoApp, *app, 50_000_000, EV_QUIT, 0, 0, 0, drawWebApp, onWebMsg)?;
    check(h_quit.quit, "EV_QUIT returns quit header");
    check(h_quit.wakeup.isIdle(), "quit wakeup is idle");
    check((h_quit.toWire().flags & web.FLAG_QUIT) != 0, "FLAG_QUIT set in wire header");
    const post_quit_edit = surf.edit(WebDemoApp, *app, field_id.bits, 51_000_000, app.field_rev, web.EDIT_SELECT, 0, 0, "", onWebFieldEdit)?;
    check(!post_quit_edit, "edits rejected after EV_QUIT");
}

pub fn main()! {
    let dbg = std.heap.DebugAllocator(.{}).init;
    const alloc = dbg.allocator();

    testAbiLayoutsAndCodecs();
    testRunFiltering(alloc)?;
    testWebSurfaceEndToEnd(alloc)?;

    const leak_status = dbg.deinit();
    check(leak_status == .ok, "DebugAllocator 0 leaks");
    std.debug.print("testCapUiWeb: ALL PASS (0 leaks)\n", .{});
}
