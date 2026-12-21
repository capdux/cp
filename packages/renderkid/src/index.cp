// Source: npm/renderkid@3.0.0 (https://github.com/AriaMinaei/RenderKid, MIT) | Upstream LOC: 3382 -> CP LOC: 2761 (81.6%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq, eqIgnoreCase } from "cap:ascii";
import { JsonValue } from "cap:json";
import { DomNodeType } from "dom-converter";

export {
    DEFAULT_TERMINAL_WIDTH,
    getCols,
    repeatString,
    quote,
    replaceAll,
    collapseWhitespace,
    RkNode,
    stringToDom,
    objectToDom,
} from "./tools.cp";
export {
    AnsiPainterError,
    lookupFgCode,
    lookupBgCode,
    isValidColorName,
    ansiColorSeq,
    ansiBgSeq,
    ansiResetSeq,
    PaintStyle,
    TagStyle,
    resolveTagStyle,
    paint,
    stripAnsi,
} from "./ansi_painter.cp";
export { SpecialString, SplitResult } from "./special_string.cp";
export {
    DisplayKind,
    BulletAlign,
    BulletConfig,
    Declaration,
    BoxValues,
    DeclarationBlock,
    MixedDeclarationSet,
    parseLength,
    parseDisplay,
    parseBullet,
    expandBoxShorthand,
} from "./declarations.cp";
export { StyleProp, Selector, Rule, StyleSheet, Styles } from "./styles.cp";
export { BlockConfig, AppliedStyle, applyInlineStyle, applyBlockStyle } from "./style_applier.cp";
export {
    LayoutConfig,
    LinePrependor,
    LineAppendor,
    BlockPrependor,
    BlockAppendor,
    LineWrapper,
    Block,
    Layout,
} from "./layout.cp";
export {
    DeclarationKind,
    classifyProperty,
    canonicalPropertyName,
    isValidDisplayValue,
    isValidColorValue,
    isValidLengthValue,
    validateDeclaration,
    normalizePropertyName,
    formatDeclarationCss,
    isBoxSpacingProperty,
    isVisualStyleProperty,
} from "./declaration_types.cp";
export {
    HorizontalAlign,
    MarginCollapser,
    BulletPadding,
    alignLine,
    fillBackgroundToWidth,
    computeHeightPaddingLines,
    computeBulletPadding,
    measureMaxLineWidth,
    countLines,
    indentLines,
} from "./box_decorators.cp";
export { applyCssString, applyHtmlDefaults } from "./default_styles.cp";

import {
    DEFAULT_TERMINAL_WIDTH,
    RkNode,
    stringToDom,
    objectToDom,
    collapseWhitespace,
    replaceAll,
} from "./tools.cp";
import { paint, stripAnsi } from "./ansi_painter.cp";
import { DisplayKind } from "./declarations.cp";
import { StyleProp, Styles } from "./styles.cp";
import { applyInlineStyle, applyBlockStyle } from "./style_applier.cp";
import { LayoutConfig, Block, Layout } from "./layout.cp";
import { applyCssString, applyHtmlDefaults } from "./default_styles.cp";

pub struct RenderKidConfig {
    terminal_width: usize = DEFAULT_TERMINAL_WIDTH,
}

/// Main RenderKid console HTML/CSS rendering engine (port of lib/RenderKid.js).
pub struct RenderKid {
    alloc: std.mem.Allocator,
    config: RenderKidConfig,
    styles: Styles,

    pub static fn init(alloc: std.mem.Allocator, config: RenderKidConfig): !RenderKid {
        return RenderKid{
            alloc: alloc,
            config: config,
            styles: try Styles.init(alloc, config.terminal_width),
        };
    }

    pub fn deinit(*_) {
        _.styles.deinit();
    }

    /// Add or override CSS style rules for a selector (mirrors `rk.style({ ... })`).
    pub fn style(*_, selector: []const u8, props: []const StyleProp): !void {
        try _.styles.setRule(selector, props);
    }

    /// Parse and apply a CSS stylesheet string (`selector { prop: val; ... }`).
    pub fn styleCss(*_, css: []const u8): !usize {
        return applyCssString(_.alloc, &_.styles, css);
    }

    /// Load semantic HTML default styles (`h1`..`h6`, `p`, `ul`, `li`, `code`, `blockquote`).
    pub fn loadHtmlDefaults(*_): !void {
        try applyHtmlDefaults(&_.styles);
    }

    /// Render an HTML/XML markup string into ANSI-colored (or plain) console output.
    pub fn render(input: []const u8, with_colors: bool): ![]u8 {
        let wrapped = OwnedBytes.init(_.alloc);
        try wrapped.appendSlice("<body>");
        try wrapped.appendSlice(input);
        try wrapped.appendSlice("</body>");

        let frag = try stringToDom(_.alloc, wrapped.items);
        defer {
            frag.deinit(_.alloc);
            unsafe { _.alloc.destroy(frag); }
        }

        const raw_markup = try _.renderDom(frag);
        defer { unsafe { _.alloc.free(raw_markup); } }
        return _.paintOutput(raw_markup, with_colors);
    }

    /// Render a `cap:json` object/array structure (converted via `dom-converter`) into console output.
    pub fn renderObject(val: JsonValue, with_colors: bool): ![]u8 {
        let inner_frag = try objectToDom(_.alloc, val);
        defer {
            inner_frag.deinit(_.alloc);
            unsafe { _.alloc.destroy(inner_frag); }
        }

        let body = try RkNode.createTag(_.alloc, "body");
        defer {
            body.deinit(_.alloc);
            unsafe { _.alloc.destroy(body); }
        }
        // Move parsed children into fake <body> root
        for (i of 0..inner_frag.children.items.len) {
            try body.appendChild(_.alloc, inner_frag.children.items[i]);
        }
        inner_frag.children.clearRetainingCapacity();

        let layout = try Layout.init(_.alloc, LayoutConfig{ terminal_width: _.config.terminal_width });
        defer layout.deinit();
        const root_block = layout.getRootBlock();
        try _.renderBlockNode(body, root_block);

        const raw_markup = try layout.get(_.alloc);
        defer { unsafe { _.alloc.free(raw_markup); } }
        return _.paintOutput(raw_markup, with_colors);
    }

    fn paintOutput(markup: []const u8, with_colors: bool): ![]u8 {
        const painted = try paint(_.alloc, markup);
        if (with_colors) return painted;
        defer { unsafe { _.alloc.free(painted); } }
        return stripAnsi(_.alloc, painted);
    }

    fn renderDom(frag: *const RkNode): ![]u8 {
        let layout = try Layout.init(_.alloc, LayoutConfig{ terminal_width: _.config.terminal_width });
        defer layout.deinit();
        const root_block = layout.getRootBlock();
        if (frag.children.items.len > 0) {
            try _.renderBlockNode(frag.children.items[0], root_block);
        }
        return layout.get(_.alloc);
    }

    fn renderChildrenOf(parent_node: *const RkNode, parent_display: DisplayKind, parent_block: *Block): !void {
        for (i of 0..parent_node.children.items.len) {
            try _.renderNode(parent_node.children.items[i], parent_display, parent_block);
        }
    }

    fn renderNode(node: *const RkNode, parent_display: DisplayKind, parent_block: *Block): !void {
        if (node.node_type == .Text) {
            try _.renderText(node, parent_display, parent_block);
            return;
        }
        if (eqIgnoreCase(node.name, "br")) {
            try parent_block.write("\n");
            return;
        }

        let computed = try _.styles.getStyleFor(node);
        defer computed.deinit();
        const disp = computed.display();
        if (disp == .None) return;

        if (disp == .Block) {
            try _.renderBlockNode(node, parent_block);
        } else {
            try _.renderInlineNode(node, parent_block);
        }
    }

    fn renderText(node: *const RkNode, parent_display: DisplayKind, parent_block: *Block): !void {
        const collapsed = try collapseWhitespace(_.alloc, node.data);
        defer { unsafe { _.alloc.free(collapsed); } }
        const text = if (parent_display != .Inline) std.mem.trim(u8, collapsed, " \t\r\n") else collapsed;
        if (text.len == 0) return;
        const with_nl = try replaceAll(_.alloc, text, "&nl;", "\n");
        defer { unsafe { _.alloc.free(with_nl); } }
        try parent_block.write(with_nl);
    }

    fn renderBlockNode(node: *const RkNode, parent_block: *Block): !void {
        let computed = try _.styles.getStyleFor(node);
        defer computed.deinit();
        let applied = try applyBlockStyle(_.alloc, &computed);
        defer applied.deinit(_.alloc);

        let block = try parent_block.openBlock(&applied.block_config, node.name);
        defer block.deinit();
        if (applied.before.len > 0) try block.write(applied.before);
        try _.renderChildrenOf(node, .Block, block);
        if (applied.after.len > 0) try block.write(applied.after);
        try block.close();
    }

    fn renderInlineNode(node: *const RkNode, parent_block: *Block): !void {
        let computed = try _.styles.getStyleFor(node);
        defer computed.deinit();
        let applied = try applyInlineStyle(_.alloc, &computed);
        defer applied.deinit(_.alloc);

        if (applied.before.len > 0) try parent_block.write(applied.before);
        try _.renderChildrenOf(node, .Inline, parent_block);
        if (applied.after.len > 0) try parent_block.write(applied.after);
    }
}
