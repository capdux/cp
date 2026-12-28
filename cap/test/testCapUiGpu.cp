// Comprehensive verification test for `@cap/ui` Style system & 2-layer 6-band GPU Frame ABI/Encoder.
// Verifies exact `@c struct` binary layouts, `Style`/`Font`/`OpacityWindow`, `ClipIndex`,
// `ImageId.external`, `RenderQueue` generational leases, glass/frost/gradient/squircle quads,
// 2-layer 6-band ordering, live-box patching, card isolation, and 0-leak DebugAllocator teardown.

import std from "std";
import { ManagedVec } from "cap:col";
import {
    Align, BoxSpec, Direction, Font, GlyphMetrics, GridTrack, IconKind, IconSpec, IconTint,
    Insets, Justify, OpacityWindow, Overscroll, Size, Sizing, SpringSpec, Style, StyleId,
    Transition, cleanLetterSpacing, lineInset, trackedAdvance, trackedSpanWidth,
} from "../../packages/@cap/ui/src/style.cp";
import {
    BandTrace, CAP_ROUND, CardSlot, ClipIndex, ClipRect, Color, CornerRadii, CornerShape,
    EncodeDecl, EncodeShown, ExternalSlot, ExternalSource, FACE_BOLD, FACE_MONO, FACE_REGULAR,
    FADE_TEXT_BACKDROP, FOCUS, Fence, FrameBuffers, FrameUniforms, FrostUniforms, Glass, GlassAppearance,
    GlassKnobs, GlassRim, GlassStyle, GlyphInst, Gradient, HOVER, HostEvent, ICON_CLIP_INDEX,
    ICON_EMOJI, ICON_MULTICOLOR, ICON_OVERLAY, ICON_PREWARM, ICON_SYMBOL, IMAGE_EXTERNAL, IconAt,
    IconRun, Id, ImageAt, ImageId, ImageInst, LiveAt, LiveBox, MARK_LOCALE, MAX_CLIPS,
    MAX_EXTERNAL, Mark, NO_CLIP, NO_NODE, NodeKind, PRESS, PaintAt, PaintRect, PaintTextAt, Pass,
    Pin, PixelOrder, PlanError, QUAD_CLIP_INDEX, QUAD_DRAW_BAND_MASK, QUAD_DRAW_BAND_SHIFT,
    QUAD_FROST, QUAD_GLASS, QUAD_GLASS_PILL, QUAD_GLOW, QUAD_GRADIENT, QUAD_MATERIAL_BASE,
    QUAD_OVERLAY, QUAD_RECT, QUAD_SQUIRCLE, QuadInst, ROT_CARD_KIND, RUN_BANDED, RUN_CLIP_INDEX,
    RUN_LOCALE_MAGIC, RUN_ON_DARK, RUN_ON_LIGHT, RUN_TRIM_CAP, Rect, RenderQueue, STROKE_LINE,
    STROKE_OVERLAY, StrokeInst, TextAlign, TextRun, TextSlide, TextTrim, Theme, ThemeKind,
    TRI_SHARP_CA, TriInst, abiCHeader, abiMetalHeader, clipRect, clipRectRounded, clipRectUniform,
    decodeRotCardMarker, encodeGpu, encodeGpuBands, encodeGpuFiltered, ensureFrameBuffersFor,
    frosted, glassQuad, glowQuad, glyph, gradientQuad, imageInst, key, linearToSrgbU8, quad,
    sameClipBits, srgbU8ToLinearF32, strokeInst, textRun, triInst, triSolid, CanvasRec,
} from "../../packages/@cap/ui/src/gpu/index.cp";

fn expect(cond: bool, msg: string)! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        return err.AssertionFailed;
    }
}

fn testAbiLayouts(alloc: std.mem.Allocator)! {
    // Exact binary layout parity with Blood `mac/ui_types.h`
    expect(@sizeOf(QuadInst) == 80 && @alignOf(QuadInst) == 16, "QuadInst size/align")?;
    expect(@offsetOf(QuadInst, "rect") == 0 && @offsetOf(QuadInst, "clip") == 16, "QuadInst rect/clip")?;
    expect(@offsetOf(QuadInst, "kind") == 32 && @offsetOf(QuadInst, "flags") == 36, "QuadInst kind/flags")?;
    expect(@offsetOf(QuadInst, "radii") == 40 && @offsetOf(QuadInst, "border") == 48, "QuadInst radii/border")?;
    expect(@offsetOf(QuadInst, "fill") == 56 && @offsetOf(QuadInst, "second_ink") == 64 && @offsetOf(QuadInst, "shadow") == 72, "QuadInst inks/shadow")?;

    expect(@sizeOf(FrostUniforms) == 48 && @alignOf(FrostUniforms) == 16, "FrostUniforms size/align")?;
    expect(@offsetOf(FrostUniforms, "viewport_pt") == 16 && @offsetOf(FrostUniforms, "radius") == 24 && @offsetOf(FrostUniforms, "pad") == 40, "FrostUniforms offsets")?;

    expect(@sizeOf(GlyphInst) == 32 && @alignOf(GlyphInst) == 8, "GlyphInst size/align")?;
    expect(@offsetOf(GlyphInst, "color") == 8 && @offsetOf(GlyphInst, "size") == 16 && @offsetOf(GlyphInst, "uv_size") == 24 && @offsetOf(GlyphInst, "clip_ix") == 28, "GlyphInst offsets")?;

    expect(@sizeOf(StrokeInst) == 64 && @alignOf(StrokeInst) == 16, "StrokeInst size/align")?;
    expect(@offsetOf(StrokeInst, "end_w") == 16 && @offsetOf(StrokeInst, "arc") == 32 && @offsetOf(StrokeInst, "ink") == 40 && @offsetOf(StrokeInst, "meta") == 48, "StrokeInst offsets")?;

    expect(@sizeOf(TriInst) == 64 && @alignOf(TriInst) == 16, "TriInst size/align")?;
    expect(@offsetOf(TriInst, "b") == 8 && @offsetOf(TriInst, "c") == 16 && @offsetOf(TriInst, "ink_a") == 24 && @offsetOf(TriInst, "meta") == 48, "TriInst offsets")?;

    expect(@sizeOf(ImageInst) == 64 && @alignOf(ImageInst) == 16, "ImageInst size/align")?;
    expect(@offsetOf(ImageInst, "uv") == 32 && @offsetOf(ImageInst, "tint") == 48 && @offsetOf(ImageInst, "image") == 56 && @offsetOf(ImageInst, "flags") == 60, "ImageInst offsets")?;

    expect(@sizeOf(TextRun) == 64 && @alignOf(TextRun) == 16, "TextRun size/align")?;
    expect(@offsetOf(TextRun, "byte_off") == 32 && @offsetOf(TextRun, "size_milli") == 40 && @offsetOf(TextRun, "shift") == 48 && @offsetOf(TextRun, "fade_y") == 60, "TextRun offsets")?;

    expect(@sizeOf(IconRun) == 48 && @alignOf(IconRun) == 16, "IconRun size/align")?;
    expect(@offsetOf(IconRun, "byte_off") == 32 && @offsetOf(IconRun, "kind") == 42 && @offsetOf(IconRun, "rgba") == 44, "IconRun offsets")?;

    expect(@sizeOf(HostEvent) == 24 && @alignOf(HostEvent) == 8 && @offsetOf(HostEvent, "t_ns") == 16, "HostEvent layout")?;
    expect(@sizeOf(FrameUniforms) == 16 && @alignOf(FrameUniforms) == 8 && @offsetOf(FrameUniforms, "frame_ix") == 12, "FrameUniforms layout")?;
    expect(@sizeOf(ClipRect) == 32 && @alignOf(ClipRect) == 16 && @offsetOf(ClipRect, "radii") == 16, "ClipRect layout")?;
    expect(@sizeOf(GlassKnobs) == 28 && @alignOf(GlassKnobs) == 4 && @offsetOf(GlassKnobs, "appearance") == 24, "GlassKnobs layout")?;

    const c_hdr = abiCHeader(alloc)?;
    const m_hdr = abiMetalHeader(alloc)?;
    expect(std.mem.indexOf(u8, c_hdr.asSlice(), "QuadInst: size") != null, "C header contains QuadInst assert")?;
    expect(std.mem.indexOf(u8, m_hdr.asSlice(), "struct QuadInst") != null, "Metal header contains QuadInst")?;

    // Verify GlassKnobs constructors
    const gk_off = GlassKnobs.off();
    const gk_on = GlassKnobs.glass(GlassStyle.Clear, 14.0);
    expect(gk_off.glass_opacity == 0.0 && gk_on.glass_opacity == 1.0 && gk_on.corner_radius == 14.0, "GlassKnobs constructors")?;
    expect((ExternalSource.Surface as u32) == 2 && (PixelOrder.Bgra8 as u32) == 1, "External enums")?;
}

fn testColorAndStyle()! {
    // Full 0..255 sRGB round-trip via `cap:color`
    let i: u32 = 0;
    while (i < 256) : (i += 1) {
        const b: u8 = i as u8;
        const lin = srgbU8ToLinearF32(b);
        expect(linearToSrgbU8(lin) == b, "sRGB round-trip 0..255")?;
    }
    const black = Color.fromRgb(0x000000, 1.0);
    const white = Color.fromRgb(0xFFFFFF, 1.0);
    const mid = Color.overSrgb(black, white, 0.5);
    expect(linearToSrgbU8(mid.r) == 128 && linearToSrgbU8(mid.g) == 128 && linearToSrgbU8(mid.b) == 128, "overSrgb midpoint 128")?;
    const mixed = Color.mixSrgb(Color.srgb(16, 16, 16, 1.0), Color.srgb(255, 255, 255, 0.5), 0.5);
    expect(linearToSrgbU8(mixed.r) == 136 && mixed.a > 0.74 && mixed.a < 0.76, "mixSrgb midpoint & alpha")?;

    // OpacityWindow normalization & pose mapping
    const win = OpacityWindow.init(0.4, 0.8);
    expect(win.apply(0.2) == 0.0 && win.apply(0.6) > 0.49 && win.apply(0.6) < 0.51 && win.apply(0.95) == 1.0, "OpacityWindow apply")?;
    const pose = win.applyPose(0.6, 0.2);
    expect(pose.value > 0.49 && pose.value < 0.51 && pose.velocity > 0.49 && pose.velocity < 0.51, "OpacityWindow applyPose")?;
    const inv = win.invertPose(pose.value, pose.velocity, 1.0);
    expect(inv.value > 0.59 && inv.value < 0.61 && inv.velocity > 0.19 && inv.velocity < 0.21, "OpacityWindow invertPose")?;
    const step = OpacityWindow.init(0.7, 0.3).normalize();
    expect(step.start == 0.7 && step.end == 0.7 && step.apply(0.69) == 0.0 && step.apply(0.70) == 1.0, "OpacityWindow inverted hard step")?;

    // Font metrics & feature bits
    let f = Font.aligned(26.0, FACE_MONO, TextAlign.Center);
    f.line_height = 32.0;
    f.tabular_digits = true;
    f.letter_spacing = 0.5;
    expect(f.effectivePt() == 26.0 && f.effectiveScale() == 2.0, "Font effectivePt/Scale")?;
    expect(f.blockHeight(20.0, 3) == 84.0, "Font trimmed blockHeight")?;
    expect((f.featureBits() & 512) != 0 && f.measureKey() != 0 && f.runStyle() != 0, "Font featureBits/runStyle")?;
    expect(trackedAdvance(8.0, 0.5) == 8.5 && trackedSpanWidth(8.5, 4) == 34.0, "Font tracking math")?;
    expect(cleanLetterSpacing(0.0) == 0.0 && lineInset(32.0, 20.0, 15.0) == 9.0, "Font lineInset")?;

    // Style fluent builders & Box
    const st = Style.plain()
        .withBg(Color.fromRgb(0x1e293b, 0.9))
        .withBorder(1.5, Color.fromRgb(0x38bdf8, 0.8))
        .withCorners(CornerShape.Squircle)
        .withRadius(12.0)
        .withGlass(Glass.Surface)
        .withGlassRim(GlassRim{ width: 1.0, glow: 0.15, sheen: 0.7, corner: 0.5, wash: 0.05 })
        .withFrost(0.6)
        .withOverlay(true)
        .withPadXy(12.0, 8.0);
    expect(st.eql(st) && st.hashBits() != Style.plain().hashBits(), "Style eql/hashBits")?;
    const bx = BoxSpec.row(8.0).withSize(Sizing.fixed(200.0), Sizing.hug()).withStyle(StyleId.fromRaw(3)).withJustify(Justify.SpaceBetween);
    expect(bx.gap == 8.0 && bx.style.isSome() && bx.align_mode == Align.Center && Direction.RightToLeft.horizontal(5.0) == -5.0, "Box/Direction")?;
    expect(GridTrack.fr(1.0).eql(GridTrack.fr(1.0)) && Transition.Snap.eql(Transition.Snap) && Overscroll.Stretch == Overscroll.Stretch, "GridTrack/Transition/Overscroll")?;
    expect(Size.init(10.0, 20.0).eql(Size.init(10.0, 20.0)) && Insets.unset().specified == false, "Size/Insets")?;
    const gm = f.setLines(GlyphMetrics{ w: 100.0, h: 40.0, base: 15.0, cap: 11.0 }, 2);
    expect(gm.h == 52.0, "Font.setLines")?;
    const sp = SpringSpec{ stiffness: 400.0, damping: 28.0, mass: 1.0 };
    expect(Transition{ .Curve = sp }.eql(Transition{ .Curve = sp }), "Transition.Curve")?;
}

fn testClipIndex(alloc: std.mem.Allocator)! {
    let clips = ManagedVec<ClipRect>.init(alloc);
    let ix = ClipIndex.init(alloc)?;
    expect(ix.isSized() && ix.generation() == 1, "ClipIndex sized")?;

    const c0 = clipRect(Rect.init(0.0, 0.0, 800.0, 600.0));
    const c1 = clipRectUniform(Rect.init(10.0, 20.0, 200.0, 100.0), 12.0);
    const c2 = clipRectRounded(Rect.init(10.0, 20.0, 200.0, 100.0), 12.0, 12.0, 0.0, 0.0);
    const s0 = ix.intern(*clips, c0);
    const s1 = ix.intern(*clips, c1);
    const s1_dup = ix.intern(*clips, c1);
    const s2 = ix.intern(*clips, c2);
    expect(s0 == 0 && s1 == 1 && s1_dup == 1 && s2 == 2 && clips.len == 3, "ClipIndex O(1) dedupe")?;
    expect(sameClipBits(clips.asSlice()[1], c1) && !sameClipBits(c1, c2), "sameClipBits")?;

    // Generation bump resets logical entries in O(1) without clearing slots array
    clips.clearRetainingCapacity();
    ix.reset();
    expect(ix.generation() == 2, "ClipIndex generation bumped")?;
    const r0 = ix.intern(*clips, c2);
    expect(r0 == 0 && clips.len == 1, "ClipIndex fresh frame intern")?;
}

fn testExternalTexturesAndRenderQueue(alloc: std.mem.Allocator)! {
    expect(ExternalSlot.init(0) == null && ExternalSlot.init(MAX_EXTERNAL + 1) == null, "ExternalSlot bounds")?;
    const slot1 = ExternalSlot.init(1) ?? return err.AssertionFailed;
    const slot2 = ExternalSlot.init(2) ?? return err.AssertionFailed;
    const ext1 = ImageId.external(slot1);
    const ext2 = ImageId.external(slot2);
    expect(ext1.isExternal() && !ext1.isNone() && (ext1.raw & IMAGE_EXTERNAL) != 0, "ImageId.external bits")?;
    const back1 = ext1.externalSlot() ?? return err.AssertionFailed;
    expect(back1.eql(slot1), "ImageId.externalSlot round-trip")?;

    let rq = RenderQueue.init(alloc, 1)?;
    let fb = FrameBuffers.init(alloc)?;
    fb.glass_layers = 3; // both base (1) and overlay (2) glass
    fb.glyph_layers = 3; // both base (1) and overlay (2) glyphs
    fb.images.push(imageInst(Rect.init(0.0, 0.0, 400.0, 300.0), Rect.zero(), ext1, 0, 1.0))?;
    fb.images.push(imageInst(Rect.init(20.0, 20.0, 200.0, 150.0), Rect.zero(), ext2, QUAD_OVERLAY, 1.0))?;

    // Bind slot1, leave slot2 unbound initially
    const tex1_v1 = rq.bindExternal(slot1) ?? return err.AssertionFailed;
    rq.planFrom(&fb);
    expect(rq.last_error == null && rq.passCount() > 5, "RenderQueue built 2-layer pass graph")?;

    // Binding previously-skipped slot2 invalidates the stale plan
    const tex2_v1 = rq.bindExternal(slot2) ?? return err.AssertionFailed;
    const stale_f = rq.submit() catch Fence{};
    * = stale_f;
    expect(rq.last_error != null && (rq.last_error ?? PlanError.Capacity) == PlanError.StaleTexture, "StaleTexture after binding empty slot")?;
    // Rebuild plan with both slots bound, submit 2 flights, retire tex1_v1 while in flight
    rq.planFrom(&fb);
    expect(rq.last_error == null, "RenderQueue rebuild clean")?;
    const f1 = rq.submit()?;
    rq.settle(f1, 0, 101);
    const f2 = rq.submit()?;
    rq.settle(f2, 101, 102);
    expect(rq.inFlightCount() == 2, "2 native flights in flight")?;

    expect(rq.retireExternal(tex1_v1), "retire tex1_v1 while in flight")?;
    expect(rq.reclaimExternal() == null, "cannot reclaim while leased by flights")?;

    // Out-of-order completion: land token 102 before 101
    expect(rq.land(102), "land flight 102 out of order")?;
    expect(rq.inFlightCount() == 1 && rq.reclaimExternal() == null, "still held by 101")?;
    expect(rq.land(101), "land flight 101")?;
    const reclaimed = rq.reclaimExternal() ?? return err.AssertionFailed;
    expect(reclaimed.eql(tex1_v1), "FIFO reclaim released tex1_v1")?;
    expect(rq.retireExternal(tex2_v1), "retire tex2_v1")?;
    const reclaimed2 = rq.reclaimExternal() ?? return err.AssertionFailed;
    expect(reclaimed2.eql(tex2_v1), "reclaim tex2_v1")?;
}

fn pushNode(
    decl: *EncodeDecl,
    shown: *EncodeShown,
    id: Id,
    kind: NodeKind,
    parent: u32,
    end_idx: u32,
    rect: Rect,
    clip: Rect,
    clip_r: [4]f32,
    style: Style,
    alpha: f32,
    state: u8,
    text: string,
    font: Font,
)! {
    const off: u32 = decl.bytes.len as u32;
    if (text.len > 0) decl.bytes.appendSlice(text)?;
    decl.id.push(id)?;
    decl.kind.push(kind)?;
    decl.parent.push(parent)?;
    decl.end_idx.push(end_idx)?;
    decl.msg.push(null)?;
    decl.text_at.push(off)?;
    decl.text_len.push(text.len as u32)?;
    decl.font.push(font)?;

    shown.id.push(id)?;
    shown.kind.push(kind)?;
    shown.presented.push(rect)?;
    shown.clip.push(clip)?;
    shown.clip_radii.push(clip_r)?;
    shown.alpha.push(alpha)?;
    shown.state.push(state)?;
    shown.style.push(style)?;
}

fn testFull2Layer6BandEncoder(alloc: std.mem.Allocator)! {
    let decl = EncodeDecl.init(alloc);
    let shown = EncodeShown.init(alloc);
    let fb = FrameBuffers.empty(alloc);
    const vp = Rect.init(0.0, 0.0, 1280.0, 800.0);

    // Node 0: Base root container (flat rounded + clip_children + live box)
    const root_style = Style.plain()
        .withBg(Color.fromRgb(0x0f172a, 1.0))
        .withRadius(12.0)
        .withClipChildren(true);
    pushNode(*decl, *shown, key("root"), NodeKind{ .Col = Align.Start }, NO_NODE, 8, vp, Rect.zero(), [0.0, 0.0, 0.0, 0.0], root_style, 1.0, 0, "", Font.body())?;

    // Node 1: Base squircle gradient button with colored border + drop shadow + label text
    let grad_st = Style.plain()
        .withCorners(CornerShape.Squircle)
        .withRadius(16.0)
        .withBorder(2.0, Color.fromRgb(0x38bdf8, 1.0))
        .withGradient(Gradient{ start_color: Color.fromRgb(0x2563eb, 1.0), end_color: Color.fromRgb(0x7c3aed, 1.0), vertical: true, rim_alpha: 0.25 });
    grad_st.shadow_blur = 12.0;
    grad_st.shadow_dy = 4.0;
    grad_st.shadow_alpha = 0.4;
    pushNode(*decl, *shown, key("btn"), NodeKind.Button, 0, 2, Rect.init(24.0, 24.0, 220.0, 44.0), vp, [12.0, 12.0, 12.0, 12.0], grad_st, 1.0, HOVER, "Launch CapUI", Font.sized(14.0, FACE_BOLD))?;

    // Node 2: Base Liquid Glass pill surface (`QUAD_GLASS_PILL`)
    const pill_st = Style.plain()
        .withBg(Color.fromRgb(0xffffff, 0.08))
        .withCorners(CornerShape.Capsule)
        .withGlass(Glass.Pill)
        .withGlassRim(GlassRim{ width: 0.75, glow_spread: 6.0, glow: 0.12, prism: 0.04, sheen: 0.65, corner: 0.5, wash: 0.03 });
    pushNode(*decl, *shown, key("pill"), NodeKind.Stack, 0, 3, Rect.init(24.0, 84.0, 180.0, 36.0), vp, [0.0, 0.0, 0.0, 0.0], pill_st, 1.0, 0, "", Font.body())?;

    // Node 3: Base external texture viewport (`ImageId.external(slot 1)`) for CapSurf / CapEDA / CapBIM
    const slot1 = ExternalSlot.init(1) ?? return err.AssertionFailed;
    pushNode(*decl, *shown, key("viewport"), NodeKind.Spacer, 0, 4, Rect.init(24.0, 140.0, 640.0, 360.0), vp, [8.0, 8.0, 8.0, 8.0], Style.plain(), 1.0, 0, "", Font.body())?;
    decl.images.push(ImageAt{ node: 3, image: ImageId.external(slot1) })?;

    // Node 4: Overlapping base quad directly over Node 1's text & Node 3's image -> MUST advance base draw band!
    const overlap_st = Style.plain().withBg(Color.fromRgb(0xf59e0b, 0.9)).withRadius(6.0);
    pushNode(*decl, *shown, key("badge"), NodeKind.Stack, 0, 5, Rect.init(30.0, 30.0, 120.0, 140.0), vp, [0.0, 0.0, 0.0, 0.0], overlap_st, 1.0, 0, "", Font.body())?;

    // Node 5: Base icon node (SF Symbol + Emoji)
    pushNode(*decl, *shown, key("icon"), NodeKind.Icon, 0, 6, Rect.init(280.0, 24.0, 24.0, 24.0), vp, [0.0, 0.0, 0.0, 0.0], Style.plain().withColor(Color.fromRgb(0x22c55e, 1.0)), 1.0, 0, "sparkles", Font.body())?;
    decl.icons.push(IconAt{ node: 5, spec: IconSpec{ kind: IconKind.Symbol, weight: 2, pt_size: 18.0, tint: IconTint.styleInk(), overlay: false } })?;

    // Node 6: Overlay frosted glass modal (`QUAD_FROST | QUAD_OVERLAY`, `QUAD_GLASS`)
    const modal_st = Style.plain()
        .withBg(Color.fromRgb(0x18181b, 0.72))
        .withRadius(20.0)
        .withGlass(Glass.Surface)
        .withFrost(0.85)
        .withOverlay(true);
    pushNode(*decl, *shown, key("modal"), NodeKind.Stack, 0, 8, Rect.init(300.0, 180.0, 480.0, 280.0), vp, [0.0, 0.0, 0.0, 0.0], modal_st, 1.0, 0, "", Font.body())?;

    // Node 7: Overlay text with `TextTrim.Cap` + locale marker
    let modal_txt_st = Style.plain().withOverlay(true).withColor(Color.fromRgb(0xf8fafc, 1.0));
    modal_txt_st.text_trim = TextTrim.Cap;
    pushNode(*decl, *shown, key("modal_title"), NodeKind.Text, 6, 8, Rect.init(324.0, 204.0, 320.0, 24.0), vp, [0.0, 0.0, 0.0, 0.0], modal_txt_st, 1.0, 0, "Confirm GPU Deploy", Font.sized(16.0, FACE_REGULAR))?;
    const loc_off: u32 = decl.bytes.len as u32;
    decl.bytes.appendSlice("zh-CN")?;
    decl.marks.push(Mark{ node: 7, extra: MARK_LOCALE, value_at: loc_off, value_len: 5 })?;

    // Add local PaintRect (custom material slot 2) + PaintTextAt + Canvas Tri & Stroke (base + overlay)
    decl.paints.push(PaintAt{
        node: 0,
        mark: PaintRect{ at: Rect.init(10.0, 10.0, 60.0, 20.0), fill: Color.clear(), radius: 4.0, material: 2 },
    })?;
    const pt_off: u32 = decl.bytes.len as u32;
    decl.bytes.appendSlice("HUD")?;
    decl.paint_texts.push(PaintTextAt{
        node: 0, byte_off: pt_off, byte_len: 3, x: 4.0, y: 4.0, w: 40.0, h: 16.0,
        size_pt: 12.0, color_a: 1.0, rgb: [255, 255, 255], flags: PaintTextAt.packFlags(Pin.End, Pin.Start, true),
    })?;

    // Add one base tri & one overlay tri, plus one base stroke
    shown.tris.push(triSolid(0.0, 0.0, 30.0, 0.0, 15.0, 30.0, Color.fromRgb(0xef4444, 1.0), 1.0, NO_CLIP, TRI_SHARP_CA))?;
    shown.tri_nodes.push(0)?;
    shown.tris.push(triSolid(0.0, 0.0, 20.0, 0.0, 10.0, 20.0, Color.fromRgb(0x10b981, 1.0), 1.0, NO_CLIP, QUAD_OVERLAY))?;
    shown.tri_nodes.push(6)?;
    shown.live.push(strokeInst(0.0, 0.0, 20.0, 10.0, 40.0, 0.0, 1.5, 42.0, 0.0, 42.0, 1.0, 0.0, 0, STROKE_LINE, CAP_ROUND, Color.fromRgb(0xf43f5e, 1.0), 1.0, NO_CLIP))?;
    shown.lives.push(CanvasRec{ node: 0, start_idx: 0, end_idx: 1, live: true, overlay: false })?;
    shown.exiting_from = 8;
    shown.focus_anchor = 1;
    shown.focus_visible = true;

    // Run full traced encode (also runs `ensureFrameBuffersFor`)
    const trace = encodeGpuBands(alloc, &decl, &shown, ThemeKind.Dark, *fb)?;
    expect(fb.glass_layers == 3, "both base (pill) and overlay (modal) glass layers marked")?;
    expect(fb.glyph_layers == 3, "both base and overlay glyph layers marked")?;
    expect(fb.images.len == 1 && (fb.images.asSlice()[0].image & IMAGE_EXTERNAL) != 0, "external texture image encoded")?;
    expect(fb.icons.len == 1, "icon encoded")?;
    expect(fb.tris.len == 2, "base + overlay tris encoded")?;
    expect(fb.strokes.len == 1, "base stroke encoded")?;
    expect(fb.runs.len >= 3, "button text + HUD paint_text + locale marker + modal text encoded")?;

    // Verify gradient shadow + gradient body + gradient colored border + glass pill + frost overlay + custom material
    let saw_grad = false;
    let saw_pill = false;
    let saw_frost_ov = false;
    let saw_material = false;
    let badge_band: u32 = 0;
    const qs = fb.quads.asSlice();
    let qi: usize = 0;
    while (qi < qs.len) : (qi += 1) {
        const q = qs[qi];
        if (q.kind == QUAD_GRADIENT && (q.flags & QUAD_SQUIRCLE) != 0) saw_grad = true;
        if (q.kind == QUAD_GLASS_PILL) saw_pill = true;
        if (q.kind == QUAD_GLASS && (q.flags & QUAD_OVERLAY) != 0 && (q.flags & QUAD_FROST) != 0) saw_frost_ov = true;
        if (q.kind == QUAD_MATERIAL_BASE + 2) saw_material = true;
    }
    expect(saw_grad, "squircle gradient quad emitted")?;
    expect(saw_pill, "glass pill quad emitted")?;
    expect(saw_frost_ov, "overlay frosted glass modal emitted")?;
    expect(saw_material, "custom material PaintRect emitted")?;
    badge_band = trace.quad_band.asSlice()[4] as u32;
    expect(badge_band >= 1, "overlapping badge quad advanced base draw band above earlier text/image")?;

    // Verify locale marker run was emitted before modal text
    let saw_locale = false;
    const rs = fb.runs.asSlice();
    let ri: usize = 0;
    while (ri < rs.len) : (ri += 1) {
        const magic: u32 = @bitCast(rs[ri].clip[0]);
        if (rs[ri].size_milli == 0 && magic == RUN_LOCALE_MAGIC) saw_locale = true;
    }
    expect(saw_locale, "locale marker run emitted")?;

    // Test live-box patching without re-encoding
    decl.live_boxes.push(LiveAt{ node: 0, slot: 0 })?;
    encodeGpu(alloc, &decl, &shown, ThemeKind.Dark, *fb);
    expect(fb.isLiveValid(), "live binding valid on flat root container")?;
    const live_vals: [1]LiveBox = [LiveBox{ fill: Color.fromRgb(0x10b981, 1.0), rect: Rect.init(0.0, 0.0, 100.0, 50.0) }];
    expect(fb.applyLive(live_vals[0..1]), "applyLive updated root quad in place")?;

    // Test rotation / group_opacity offscreen card isolation marker
    decl.live_boxes.clearRetainingCapacity();
    expect(shown.pushCard(CardSlot{ start_row: 6, end_row: 8, key: 0x1234_5678_9abc_def0, group_alpha: 0.65 }), "pushCard overlay modal")?;
    const trace2 = encodeGpuBands(alloc, &decl, &shown, ThemeKind.Dark, *fb)?;
    let saw_card = false;
    qi = 0;
    while (qi < fb.quads.len) : (qi += 1) {
        if (cb := decodeRotCardMarker(fb.quads.asSlice()[qi])) {
            expect(cb.overlay && cb.alpha > 0.64 && cb.alpha < 0.66 && cb.last >= cb.first, "decoded ROT_CARD_KIND marker")?;
            saw_card = true;
        }
    }
    expect(saw_card && trace2.card_len == 1, "card marker emitted and traced")?;

    // Verify encodeGpuFiltered clean pass
    const inv_stamps: [2]u64 = [10, 20];
    encodeGpuFiltered(alloc, &decl, &shown, ThemeKind.Light, inv_stamps[0..2], 20, *fb);
    expect(fb.quads.len > 0, "encodeGpuFiltered light theme pass succeeded")?;
}

pub fn main()! {
    let gpa = std.heap.DebugAllocator(.{}).init;
    const alloc = gpa.allocator();

    testAbiLayouts(alloc)?;
    testColorAndStyle()?;
    testClipIndex(alloc)?;
    testExternalTexturesAndRenderQueue(alloc)?;
    testFull2Layer6BandEncoder(alloc)?;

    const leak_status = gpa.deinit();
    expect(leak_status == .ok, "DebugAllocator 0 leaks")?;
    std.debug.print("PASS testCapUiGpu: all Style + 2-layer 6-band GPU ABI/Encoder checks passed (0 leaks)!\n", .{});
}
