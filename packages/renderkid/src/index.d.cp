// Type definitions for CP

import { strEq, eqIgnoreCase } from "cap:ascii";
import { JsonValue } from "cap:json";
import { DomNodeType } from "dom-converter";
import { DEFAULT_TERMINAL_WIDTH, RkNode, stringToDom, objectToDom, collapseWhitespace, replaceAll } from "./tools.cp";
import { paint, stripAnsi } from "./ansi_painter.cp";
import { DisplayKind } from "./declarations.cp";
import { StyleProp, Styles } from "./styles.cp";
import { applyInlineStyle, applyBlockStyle } from "./style_applier.cp";
import { LayoutConfig, Block, Layout } from "./layout.cp";
import { applyCssString, applyHtmlDefaults } from "./default_styles.cp";
export class RenderKidConfig {
    terminal_width: usize,
}

export class RenderKid {
    alloc: std.mem.Allocator,
    config: RenderKidConfig,
    styles: Styles,
    fn init(alloc: std.mem.Allocator, config: RenderKidConfig): !RenderKid;
    fn deinit(_: auto);
    fn style(_: auto, selector: &[]u8, props: &[]StyleProp): !void;
    fn styleCss(_: auto, css: &[]u8): !usize;
    fn loadHtmlDefaults(_: auto): !void;
    fn render(input: &[]u8, with_colors: bool): ![]u8;
    fn renderObject(val: JsonValue, with_colors: bool): ![]u8;
    fn paintOutput(markup: &[]u8, with_colors: bool): ![]u8;
    fn renderDom(frag: &RkNode): ![]u8;
    fn renderChildrenOf(parent_node: &RkNode, parent_display: DisplayKind, parent_block: &mut Block): !void;
    fn renderNode(node: &RkNode, parent_display: DisplayKind, parent_block: &mut Block): !void;
    fn renderText(node: &RkNode, parent_display: DisplayKind, parent_block: &mut Block): !void;
    fn renderBlockNode(node: &RkNode, parent_block: &mut Block): !void;
    fn renderInlineNode(node: &RkNode, parent_block: &mut Block): !void;
}

