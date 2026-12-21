// CanvasRenderer & ForeignObjectRenderer (port of render/canvas/canvas-renderer.ts & foreignobject-renderer.ts)
const std = @import("std");
import { Context } from "../core/context.cp";
import { contains } from "../core/bitwise.cp";
import { Bounds } from "../css/layout/bounds.cp";
import { Color, COLOR_TRANSPARENT, COLOR_WHITE, COLOR_BLACK, isTransparent, packBytes } from "../css/types/color.cp";
import { CSSImageType, calculateGradientDirection, calculateRadius, processColorStops } from "../css/types/image.cp";
import { getAbsoluteValue } from "../css/types/length.cp";
import {
    BackgroundClip, BorderStyle, ListStylePosition,
    TEXT_DECORATION_UNDERLINE, TEXT_DECORATION_OVERLINE, TEXT_DECORATION_LINE_THROUGH,
} from "../css/property_descriptors.cp";
import { ContainerTree, ElementContainer, ElementKind } from "../dom/containers.cp";
import { DomDocument, DomNode, DomNodeKind, NO_DOM_NODE } from "../dom/node.cp";
import { BoundCurves, calculateBorderBoxPath, calculateContentBox, calculatePaddingBox } from "./geometry.cp";
import { RenderEffect, EffectType, EFFECT_TARGET_BACKGROUND_BORDERS, EFFECT_TARGET_CONTENT } from "./effects.cp";
import { BorderSide, calculateBackgroundPaintingArea, calculateBackgroundRendering, getShadedBorderColor } from "./background_border.cp";
import { StackingTree, parseStackingContexts, NO_STACK } from "./stacking_context.cp";
import { Canvas2D, FontMetrics, boundsOfQuadPath } from "./canvas_surface.cp";

pub struct RenderOptions {
    pub background_color: Color? = COLOR_WHITE,
    pub scale: f64 = 1.0,
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub width: f64 = 0.0,
    pub height: f64 = 0.0,
}

pub struct CanvasRenderer {
    pub options: RenderOptions,
    pub canvas: Canvas2D,
    pub font_metrics: FontMetrics,
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, options: RenderOptions): !CanvasRenderer {
        const w: u32 = (@max(1.0, @ceil(options.width * options.scale))) as u32;
        const h: u32 = (@max(1.0, @ceil(options.height * options.scale))) as u32;
        const canvas = try Canvas2D.init(alloc, w, h, options.scale);
        return CanvasRenderer {
            options: options,
            canvas: canvas,
            font_metrics: FontMetrics.init(),
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        _.canvas.deinit();
    }

    pub fn render(*_, ctx: *Context, tree: *const ContainerTree): !void {
        if (bg := _.options.background_color) {
            if (!isTransparent(bg)) {
                _.canvas.fillRect(0.0, 0.0, _.options.width, _.options.height, bg);
            }
        }
        _.canvas.translate(-_.options.x, -_.options.y);

        let stacking = try parseStackingContexts(_.alloc, tree);
        defer stacking.deinit();

        if (stacking.root_stack_id != NO_STACK) {
            ctx.logger.debug("Starting stacking context render pass");
            try _.renderStack(ctx, tree, &stacking, stacking.root_stack_id);
        }
    }

    fn applyEffects(*_, effects: []const RenderEffect): !void {
        for (eff of effects) {
            switch (eff.kind) {
                EffectType.Opacity => {
                    _.canvas.setGlobalAlpha(_.canvas.state.global_alpha * eff.opacity);
                },
                EffectType.Transform => {
                    _.canvas.translate(eff.offset_x, eff.offset_y);
                    _.canvas.applyTransform(eff.matrix);
                    _.canvas.translate(-eff.offset_x, -eff.offset_y);
                },
                EffectType.Clip => {
                    if (cp := eff.clip_path) {
                        const b = boundsOfQuadPath(cp);
                        _.canvas.setClipRect(Bounds.init(
                            (b.left - _.options.x) * _.options.scale,
                            (b.top - _.options.y) * _.options.scale,
                            b.width * _.options.scale,
                            b.height * _.options.scale,
                        ));
                    }
                },
            }
        }
    }

    fn renderStack(*_, ctx: *Context, tree: *const ContainerTree, st: *const StackingTree, stack_id: u32): !void {
        const stack = &st.contexts.items[stack_id];
        const root_paint = &st.paints.items[stack.element_paint_id];
        const root_c = &tree.containers.items[root_paint.container_id];
        if (!root_c.styles.isVisible()) return;

        // 1. Background and borders of the stacking context root
        try _.renderNodeBackgroundAndBorders(ctx, tree, st, stack.element_paint_id);

        // 2. Negative z-index child stacking contexts
        for (neg_sid of stack.negative_z_index.items) {
            try _.renderStack(ctx, tree, st, neg_sid);
        }

        // 3. Root element content
        try _.renderNodeContent(ctx, tree, st, stack.element_paint_id);

        // 4. Non-inline-level in-flow descendants
        for (pid of stack.non_inline_level.items) {
            try _.renderNode(ctx, tree, st, pid);
        }

        // 5. Non-positioned floats
        for (flt_sid of stack.non_positioned_floats.items) {
            try _.renderStack(ctx, tree, st, flt_sid);
        }

        // 6. Non-positioned inline-level stacking contexts
        for (inl_sid of stack.non_positioned_inline_level.items) {
            try _.renderStack(ctx, tree, st, inl_sid);
        }

        // 7. Inline-level descendants
        for (pid of stack.inline_level.items) {
            try _.renderNode(ctx, tree, st, pid);
        }

        // 8. Zero / auto z-index, transformed, or opacity < 1 stacking contexts
        for (z_sid of stack.zero_or_auto_z_index.items) {
            try _.renderStack(ctx, tree, st, z_sid);
        }

        // 9. Positive z-index stacking contexts
        for (pos_sid of stack.positive_z_index.items) {
            try _.renderStack(ctx, tree, st, pos_sid);
        }
    }

    fn renderNode(*_, ctx: *Context, tree: *const ContainerTree, st: *const StackingTree, paint_id: u32): !void {
        const paint = &st.paints.items[paint_id];
        const c = &tree.containers.items[paint.container_id];
        if (!c.styles.isVisible()) return;
        try _.renderNodeBackgroundAndBorders(ctx, tree, st, paint_id);
        try _.renderNodeContent(ctx, tree, st, paint_id);
    }

    fn renderNodeBackgroundAndBorders(*_, ctx: *Context, tree: *const ContainerTree, st: *const StackingTree, paint_id: u32): !void {
        const paint = &st.paints.items[paint_id];
        const c = &tree.containers.items[paint.container_id];

        let effects = try st.getEffectsForTarget(_.alloc, tree, paint_id, EFFECT_TARGET_BACKGROUND_BORDERS);
        defer effects.deinit(_.alloc);

        try _.canvas.save();
        defer _.canvas.restore();
        try _.applyEffects(effects.items);

        // Outer box shadows
        for (sh of c.styles.box_shadow.items) {
            if (sh.inset || isTransparent(sh.color)) continue;
            const ox = getAbsoluteValue(sh.offset_x, c.bounds.width);
            const oy = getAbsoluteValue(sh.offset_y, c.bounds.height);
            const sp = getAbsoluteValue(sh.spread, c.bounds.width);
            _.canvas.fillRect(
                c.bounds.left + ox - sp,
                c.bounds.top + oy - sp,
                c.bounds.width + sp * 2.0,
                c.bounds.height + sp * 2.0,
                sh.color,
            );
        }

        // Background color
        if (!isTransparent(c.styles.background_color)) {
            const clip = if (c.styles.background_clip.items.len > 0) c.styles.background_clip.items[0] else BackgroundClip.BorderBox;
            const paint_area = calculateBackgroundPaintingArea(paint.curves, clip);
            _.canvas.fillQuadPath(paint_area, c.styles.background_color);
        }

        // Background images & gradients (reverse painter's order per CSS spec)
        let img_idx = c.styles.background_image.items.len;
        while (img_idx > 0) {
            img_idx -= 1;
            const bg_img = &c.styles.background_image.items[img_idx];
            const geom = calculateBackgroundRendering(c.bounds, &c.styles, img_idx, c.bounds.width, c.bounds.height);
            if (bg_img.kind == CSSImageType.LinearGradient) {
                const line = calculateGradientDirection(bg_img.angle, geom.area.width, geom.area.height);
                let stops = try processColorStops(_.alloc, bg_img.stops.items, line.line_length);
                defer stops.deinit(_.alloc);
                _.canvas.fillLinearGradient(geom.area, line.x0, line.y0, line.x1, line.y1, stops.items);
            } else if (bg_img.kind == CSSImageType.RadialGradient) {
                const rad = calculateRadius(bg_img.*, geom.area.width, geom.area.height);
                let stops = try processColorStops(_.alloc, bg_img.stops.items, @max(rad.rx, rad.ry));
                defer stops.deinit(_.alloc);
                _.canvas.fillRadialGradient(geom.area, rad.cx, rad.cy, rad.rx, rad.ry, stops.items);
            } else if (bg_img.kind == CSSImageType.Url && bg_img.url.len > 0) {
                if (cached := ctx.cache.match(bg_img.url)) {
                    if (cached.pixels.len > 0) {
                        _.canvas.drawImageRgba(cached.width, cached.height, cached.pixels, geom.offset_x, geom.offset_y, geom.image_width, geom.image_height);
                    }
                }
            }
        }

        // Inset box shadows
        for (sh of c.styles.box_shadow.items) {
            if (!sh.inset || isTransparent(sh.color)) continue;
            const pad = calculatePaddingBox(c.bounds, &c.styles);
            const ox = getAbsoluteValue(sh.offset_x, pad.width);
            const oy = getAbsoluteValue(sh.offset_y, pad.height);
            _.canvas.fillRect(pad.left + ox, pad.top + oy, pad.width, pad.height, sh.color);
        }

        // Borders (top, right, bottom, left)
        _.renderBorders(c);
    }

    fn renderBorders(*_, c: *const ElementContainer) {
        const b = c.bounds;
        if (c.styles.border_top_width > 0.0 && c.styles.border_top_style != BorderStyle.None) {
            const col = getShadedBorderColor(c.styles.border_top_color, c.styles.border_top_style, BorderSide.Top);
            _.canvas.fillRect(b.left, b.top, b.width, c.styles.border_top_width, col);
        }
        if (c.styles.border_right_width > 0.0 && c.styles.border_right_style != BorderStyle.None) {
            const col = getShadedBorderColor(c.styles.border_right_color, c.styles.border_right_style, BorderSide.Right);
            _.canvas.fillRect(b.right() - c.styles.border_right_width, b.top, c.styles.border_right_width, b.height, col);
        }
        if (c.styles.border_bottom_width > 0.0 && c.styles.border_bottom_style != BorderStyle.None) {
            const col = getShadedBorderColor(c.styles.border_bottom_color, c.styles.border_bottom_style, BorderSide.Bottom);
            _.canvas.fillRect(b.left, b.bottom() - c.styles.border_bottom_width, b.width, c.styles.border_bottom_width, col);
        }
        if (c.styles.border_left_width > 0.0 && c.styles.border_left_style != BorderStyle.None) {
            const col = getShadedBorderColor(c.styles.border_left_color, c.styles.border_left_style, BorderSide.Left);
            _.canvas.fillRect(b.left, b.top, c.styles.border_left_width, b.height, col);
        }
    }

    fn renderNodeContent(*_, ctx: *Context, tree: *const ContainerTree, st: *const StackingTree, paint_id: u32): !void {
        const paint = &st.paints.items[paint_id];
        const c = &tree.containers.items[paint.container_id];

        let effects = try st.getEffectsForTarget(_.alloc, tree, paint_id, EFFECT_TARGET_CONTENT);
        defer effects.deinit(_.alloc);

        try _.canvas.save();
        defer _.canvas.restore();
        try _.applyEffects(effects.items);

        // List item marker
        if (marker := paint.list_marker) {
            if (marker.len > 0) {
                const fs = if (c.styles.font_size.number > 0.0) c.styles.font_size.number else 16.0;
                const mx = if (c.styles.list_style_position == ListStylePosition.Inside) c.bounds.left else c.bounds.left - fs;
                _.canvas.drawText(marker, mx, c.bounds.top, fs, c.styles.color, 0.0);
            }
        }

        // Text nodes
        const fs = if (c.styles.font_size.number > 0.0) c.styles.font_size.number else 16.0;
        const metrics = _.font_metrics.getMetrics(fs);
        for (tn of c.text_nodes.items) {
            for (tb of tn.text_bounds.items) {
                // Text shadows
                for (ts of c.styles.text_shadow.items) {
                    const scol = if (isTransparent(ts.color)) c.styles.color else ts.color;
                    const sx = tb.bounds.left + getAbsoluteValue(ts.offset_x, tb.bounds.width);
                    const sy = tb.bounds.top + getAbsoluteValue(ts.offset_y, tb.bounds.height);
                    _.canvas.drawText(tb.text, sx, sy, fs, scol, c.styles.letter_spacing);
                }
                _.canvas.drawText(tb.text, tb.bounds.left, tb.bounds.top, fs, c.styles.color, c.styles.letter_spacing);

                // Text decorations
                const dec_col = c.styles.text_decoration_color;
                if (contains(c.styles.text_decoration_line, TEXT_DECORATION_UNDERLINE)) {
                    _.canvas.fillRect(tb.bounds.left, tb.bounds.top + metrics.baseline + 1.0, tb.bounds.width, 1.0, dec_col);
                }
                if (contains(c.styles.text_decoration_line, TEXT_DECORATION_OVERLINE)) {
                    _.canvas.fillRect(tb.bounds.left, tb.bounds.top, tb.bounds.width, 1.0, dec_col);
                }
                if (contains(c.styles.text_decoration_line, TEXT_DECORATION_LINE_THROUGH)) {
                    _.canvas.fillRect(tb.bounds.left, tb.bounds.top + metrics.middle, tb.bounds.width, 1.0, dec_col);
                }
            }
        }

        // Replaced elements & form controls
        const content_box = calculateContentBox(c.bounds, &c.styles);
        if (c.kind == ElementKind.Canvas && c.canvas_pixels.len > 0) {
            _.canvas.drawImageRgba(c.intrinsic_width, c.intrinsic_height, c.canvas_pixels, content_box.left, content_box.top, content_box.width, content_box.height);
        } else if (c.kind == ElementKind.Image && c.img_src.len > 0) {
            if (cached := ctx.cache.match(c.img_src)) {
                if (cached.pixels.len > 0) {
                    _.canvas.drawImageRgba(cached.width, cached.height, cached.pixels, content_box.left, content_box.top, content_box.width, content_box.height);
                }
            }
        } else if (c.kind == ElementKind.Input) {
            if (std.mem.eql(u8, c.input_type, "checkbox") || std.mem.eql(u8, c.input_type, "radio")) {
                _.canvas.fillRect(content_box.left, content_box.top, content_box.width, content_box.height, packBytes(240, 240, 240, 255));
                if (c.input_checked) {
                    const inset = @max(2.0, content_box.width * 0.25);
                    _.canvas.fillRect(content_box.left + inset, content_box.top + inset, @max(1.0, content_box.width - inset * 2.0), @max(1.0, content_box.height - inset * 2.0), COLOR_BLACK);
                }
            } else if (c.form_value.len > 0) {
                _.canvas.drawText(c.form_value, content_box.left, content_box.top, fs, c.styles.color, c.styles.letter_spacing);
            }
        } else if ((c.kind == ElementKind.Textarea || c.kind == ElementKind.Select) && c.form_value.len > 0) {
            _.canvas.drawText(c.form_value, content_box.left, content_box.top, fs, c.styles.color, c.styles.letter_spacing);
        }
    }
}

// --- ForeignObjectRenderer (port of render/canvas/foreignobject-renderer.ts) ---
pub struct ForeignObjectRenderer {
    pub options: RenderOptions,
    pub canvas: Canvas2D,
    pub svg_output: []u8 = "",
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, options: RenderOptions): !ForeignObjectRenderer {
        const w: u32 = (@max(1.0, @ceil(options.width * options.scale))) as u32;
        const h: u32 = (@max(1.0, @ceil(options.height * options.scale))) as u32;
        const canvas = try Canvas2D.init(alloc, w, h, options.scale);
        return ForeignObjectRenderer {
            options: options,
            canvas: canvas,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        _.canvas.deinit();
        if (_.svg_output.len > 0) {
            unsafe { _.alloc.free(_.svg_output); }
            _.svg_output = "";
        }
    }

    pub fn render(*_, doc: *const DomDocument, root_dom_id: u32): !void {
        if (bg := _.options.background_color) {
            if (!isTransparent(bg)) {
                _.canvas.fillRect(0.0, 0.0, _.options.width, _.options.height, bg);
            }
        }
        if (_.svg_output.len > 0) {
            unsafe { _.alloc.free(_.svg_output); }
        }
        _.svg_output = try createForeignObjectSVG(_.alloc, doc, root_dom_id, _.options.width, _.options.height, _.options.x, _.options.y);
    }
}

pub fn createForeignObjectSVG(alloc: std.mem.Allocator, doc: *const DomDocument, root_id: u32, width: f64, height: f64, x: f64, y: f64): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    const hdr = try std.fmt.allocPrint(
        alloc,
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"{d}\" height=\"{d}\"><foreignObject width=\"{d}\" height=\"{d}\" x=\"{d}\" y=\"{d}\">",
        .{ width, height, width, height, x, y },
    );
    defer { unsafe { alloc.free(hdr); } }
    try out.appendSlice(alloc, hdr);
    try serializeDomSubtree(alloc, &out, doc, root_id);
    try out.appendSlice(alloc, "</foreignObject></svg>");
    return try out.toOwnedSlice(alloc);
}

fn serializeDomSubtree(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), doc: *const DomDocument, node_id: u32): !void {
    const node = doc.getNode(node_id) orelse return;
    if (node.kind == DomNodeKind.Text) {
        try out.appendSlice(alloc, node.text);
        return;
    }
    if (node.kind != DomNodeKind.Element) return;
    try out.append(alloc, '<');
    try out.appendSlice(alloc, node.tag);
    for (a of node.attrs.items) {
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, a.name);
        try out.appendSlice(alloc, "=\"");
        try out.appendSlice(alloc, a.value);
        try out.append(alloc, '"');
    }
    try out.append(alloc, '>');
    for (cid of node.children.items) {
        try serializeDomSubtree(alloc, out, doc, cid);
    }
    try out.appendSlice(alloc, "</");
    try out.appendSlice(alloc, node.tag);
    try out.append(alloc, '>');
}
