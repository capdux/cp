// Unified html2canvas entry point (port of src/index.ts)
const std = @import("std");
import { Context, ContextOptions } from "./core/context.cp";
import { Bounds, parseDocumentSize } from "./css/layout/bounds.cp";
import { Color, COLOR_TRANSPARENT, COLOR_WHITE, isTransparent, parseColor } from "./css/types/color.cp";
import { DomDocument, NO_DOM_NODE } from "./dom/node.cp";
import { parseTree } from "./dom/containers.cp";
import { DocumentCloner, CloneOptions } from "./dom/document_cloner.cp";
import { Canvas2D } from "./render/canvas_surface.cp";
import { RenderOptions, CanvasRenderer, ForeignObjectRenderer } from "./render/renderer.cp";

pub struct Html2CanvasOptions {
    pub allow_taint: bool = false,
    pub background_color: ([]const u8)? = "#ffffff",
    pub transparent_background: bool = false,
    pub foreign_object_rendering: bool = false,
    pub image_timeout: u32 = 15000,
    pub logging: bool = false,
    pub proxy: ([]const u8)? = null,
    pub remove_container: bool = true,
    pub scale: f64? = null,
    pub use_cors: bool = false,
    pub width: f64? = null,
    pub height: f64? = null,
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub scroll_x: f64? = null,
    pub scroll_y: f64? = null,
    pub window_width: f64? = null,
    pub window_height: f64? = null,
    pub ignore_tag: ([]const u8)? = null,
}

pub struct Html2CanvasResult {
    pub canvas: Canvas2D,
    pub svg_markup: []u8 = "",
    pub cloned_nodes: usize = 0,
    pub ignored_nodes: usize = 0,
    pub alloc: std.mem.Allocator,

    pub fn deinit(*_) {
        _.canvas.deinit();
        if (_.svg_markup.len > 0) {
            unsafe { _.alloc.free(_.svg_markup); }
            _.svg_markup = "";
        }
    }
}

pub fn parseBackgroundColor(alloc: std.mem.Allocator, doc: *const DomDocument, target_id: u32, opts: Html2CanvasOptions): !Color {
    let doc_bg: Color = COLOR_TRANSPARENT;
    if (doc.document_element != NO_DOM_NODE) {
        if (de := doc.getNode(doc.document_element)) {
            doc_bg = try parseColor(alloc, de.styles.background_color);
        }
    }
    let body_bg: Color = COLOR_TRANSPARENT;
    if (doc.body != NO_DOM_NODE) {
        if (bn := doc.getNode(doc.body)) {
            body_bg = try parseColor(alloc, bn.styles.background_color);
        }
    }
    const default_bg: Color = if (opts.transparent_background)
        COLOR_TRANSPARENT
    else if (override_str := opts.background_color)
        try parseColor(alloc, override_str)
    else
        COLOR_WHITE;

    if (target_id == doc.document_element) {
        if (!isTransparent(doc_bg)) return doc_bg;
        if (!isTransparent(body_bg)) return body_bg;
        return default_bg;
    }
    return default_bg;
}

pub fn html2canvas(alloc: std.mem.Allocator, doc: *const DomDocument, element_id: u32, opts: Html2CanvasOptions): !Html2CanvasResult {
    const win_w = opts.window_width orelse doc.window.inner_width;
    const win_h = opts.window_height orelse doc.window.inner_height;
    const scroll_x = opts.scroll_x orelse doc.window.page_x_offset;
    const scroll_y = opts.scroll_y orelse doc.window.page_y_offset;
    const window_bounds = Bounds.init(scroll_x, scroll_y, win_w, win_h);

    let ctx = Context.init(alloc, ContextOptions {
        logging: opts.logging,
        allow_taint: opts.allow_taint,
        image_timeout: opts.image_timeout,
        proxy: opts.proxy,
        use_cors: opts.use_cors,
    }, window_bounds, 1);
    defer ctx.deinit();

    const clone_opts = CloneOptions {
        allow_taint: opts.allow_taint,
        inline_images: opts.foreign_object_rendering,
        copy_styles: opts.foreign_object_rendering,
        ignore_tag: opts.ignore_tag,
    };

    let cloner = try DocumentCloner.init(alloc, &ctx, doc, element_id, clone_opts);
    defer cloner.deinit();

    let iframe = cloner.toIFrame(window_bounds);
    const cloned_ref = cloner.cloned_reference_id;
    const target_bounds = if (cloned_ref != NO_DOM_NODE)
        (cloner.cloned_doc.getNode(cloned_ref) orelse doc.nodes.items[0]).bounds
    else
        Bounds.init(0.0, 0.0, win_w, win_h);

    const bg_color = try parseBackgroundColor(alloc, &cloner.cloned_doc, cloned_ref, opts);
    const scale = opts.scale orelse doc.window.device_pixel_ratio;
    const render_opts = RenderOptions {
        background_color: bg_color,
        scale: if (scale > 0.0) scale else 1.0,
        x: opts.x + target_bounds.left,
        y: opts.y + target_bounds.top,
        width: opts.width orelse @ceil(target_bounds.width),
        height: opts.height orelse @ceil(target_bounds.height),
    };

    let svg_out: []u8 = "";
    let out_canvas: Canvas2D = undefined;

    if (opts.foreign_object_rendering) {
        let fo = try ForeignObjectRenderer.init(alloc, render_opts);
        errdefer fo.deinit();
        if (cloned_ref != NO_DOM_NODE) {
            try fo.render(&cloner.cloned_doc, cloned_ref);
        }
        out_canvas = fo.canvas;
        svg_out = fo.svg_output;
    } else {
        let tree = try parseTree(alloc, &ctx, &cloner.cloned_doc, cloned_ref);
        defer tree.deinit();

        if (tree.root_id != 0xFFFFFFFF && tree.containers.items.len > 0) {
            if (tree.containers.items[tree.root_id].styles.background_color == bg_color) {
                tree.containers.items[tree.root_id].styles.background_color = COLOR_TRANSPARENT;
            }
        }

        let renderer = try CanvasRenderer.init(alloc, render_opts);
        errdefer renderer.deinit();
        try renderer.render(&ctx, &tree);
        out_canvas = renderer.canvas;
    }

    if (opts.remove_container) {
        * = DocumentCloner.destroy(&iframe);
    }

    return Html2CanvasResult {
        canvas: out_canvas,
        svg_markup: svg_out,
        cloned_nodes: cloner.cloned_count,
        ignored_nodes: cloner.ignored_count,
        alloc: alloc,
    };
}
