// Document Cloner (port of dom/document-cloner.ts)
const std = @import("std");
import { Context } from "../core/context.cp";
import { Bounds } from "../css/layout/bounds.cp";
import { CounterState } from "../css/types/counter.cp";
import { CSSParsedCounterDeclaration } from "../css/declaration.cp";
import { asciiEqualsIgnoreCase } from "../css/syntax/tokenizer.cp";
import { DomDocument, DomNode, DomNodeKind, NO_DOM_NODE } from "./node.cp";

pub const IGNORE_ATTRIBUTE: []const u8 = "data-html2canvas-ignore";

pub struct CloneOptions {
    pub allow_taint: bool = false,
    pub inline_images: bool = false,
    pub copy_styles: bool = false,
    pub ignore_tag: ([]const u8)? = null,
}

pub struct ClonedIFrame {
    pub bounds: Bounds,
    pub attached: bool = true,
}

pub struct DocumentCloner {
    pub cloned_doc: DomDocument,
    pub cloned_reference_id: u32 = NO_DOM_NODE,
    pub counters: CounterState,
    pub options: CloneOptions,
    pub cloned_count: usize = 0,
    pub ignored_count: usize = 0,
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, ctx: *Context, src_doc: *const DomDocument, reference_id: u32, options: CloneOptions): !DocumentCloner {
        let cloner = DocumentCloner {
            cloned_doc: DomDocument.init(alloc),
            counters: CounterState.init(alloc),
            options: options,
            alloc: alloc,
        };
        errdefer cloner.deinit();

        cloner.cloned_doc.window = src_doc.window;
        const root_id = if (src_doc.document_element != NO_DOM_NODE) src_doc.document_element else reference_id;
        if (root_id != NO_DOM_NODE) {
            * = try cloner.cloneNode(ctx, src_doc, root_id, reference_id);
        }
        return cloner;
    }

    pub fn deinit(*_) {
        _.cloned_doc.deinit();
        _.counters.deinit();
    }

    fn shouldIgnore(node: DomNode): bool {
        if (node.kind == DomNodeKind.Comment) return true;
        if (node.kind == DomNodeKind.Element) {
            if (asciiEqualsIgnoreCase(node.tag, "script")) return true;
            if (node.hasAttribute(IGNORE_ATTRIBUTE)) return true;
            if (ign := _.options.ignore_tag) {
                if (asciiEqualsIgnoreCase(node.tag, ign)) return true;
            }
        }
        return false;
    }

    fn cloneNode(*_, ctx: *Context, src_doc: *const DomDocument, src_id: u32, reference_id: u32): !u32 {
        const src_node = src_doc.getNode(src_id) orelse return NO_DOM_NODE;
        if (_.shouldIgnore(src_node)) {
            _.ignored_count += 1;
            return NO_DOM_NODE;
        }

        if (src_node.kind == DomNodeKind.Text) {
            const tid = try _.cloned_doc.createTextNode(src_node.text, src_node.bounds);
            _.cloned_count += 1;
            return tid;
        }

        // Element node
        const cid = try _.cloned_doc.createElement(src_node.tag, src_node.bounds, src_node.styles);
        _.cloned_count += 1;
        if (src_id == reference_id) {
            _.cloned_reference_id = cid;
        }

        // Copy attributes
        for (a of src_node.attrs.items) {
            try _.cloned_doc.setAttribute(cid, a.name, a.value);
        }

        // Copy form/media/list state
        _.cloned_doc.nodes.items[cid].ol_start = src_node.ol_start;
        _.cloned_doc.nodes.items[cid].ol_reversed = src_node.ol_reversed;
        _.cloned_doc.nodes.items[cid].li_value = src_node.li_value;
        if (src_node.input_value.len > 0 || src_node.checked) {
            try _.cloned_doc.setInputState(cid, src_node.input_type, src_node.input_value, src_node.checked);
        }
        if (src_node.img_src.len > 0) {
            try _.cloned_doc.setImageSource(cid, src_node.img_src, src_node.intrinsic_width, src_node.intrinsic_height);
        }
        if (src_node.canvas_pixels.len > 0) {
            try _.cloned_doc.setCanvasPixels(cid, src_node.intrinsic_width, src_node.intrinsic_height, src_node.canvas_pixels);
        }
        if (src_node.svg_markup.len > 0) {
            try _.cloned_doc.setSvgMarkup(cid, src_node.svg_markup, src_node.intrinsic_width, src_node.intrinsic_height);
        }

        // Resolve CSS counters
        let counter_decl = try CSSParsedCounterDeclaration.parse(_.alloc, src_node.styles.counter_increment, src_node.styles.counter_reset);
        defer counter_decl.deinit();
        for (cr of counter_decl.counter_reset.items) {
            try _.counters.reset(cr.counter, cr.value);
        }
        for (ci of counter_decl.counter_increment.items) {
            try _.counters.increment(ci.counter, ci.value);
        }

        // Recursively clone children
        for (child_src_id of src_node.children.items) {
            const child_cid = try _.cloneNode(ctx, src_doc, child_src_id, reference_id);
            if (child_cid != NO_DOM_NODE) {
                try _.cloned_doc.appendChild(cid, child_cid);
            }
        }

        for (cr of counter_decl.counter_reset.items) {
            _.counters.pop(cr.counter);
        }

        return cid;
    }

    pub fn toIFrame(window_bounds: Bounds): ClonedIFrame {
        return ClonedIFrame {
            bounds: window_bounds,
            attached: true,
        };
    }

    pub static fn destroy(iframe: *ClonedIFrame): bool {
        if (!iframe.attached) return false;
        iframe.attached = false;
        return true;
    }
}
