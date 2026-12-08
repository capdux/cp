// CSSParsedDeclaration, CSSParsedPseudoDeclaration, CSSParsedCounterDeclaration (port of css/index.ts)
const std = @import("std");
import { contains } from "../core/bitwise.cp";
import { Parser, CSSValue, freeCSSValueList, nonWhiteSpace } from "./syntax/parser.cp";
import { Color, COLOR_BLACK, COLOR_TRANSPARENT, parseColorValue } from "./types/color.cp";
import { LengthPercentage, LengthPercentageTuple, ZERO_LENGTH, parseLengthPercentage, parseLengthPercentageTuple } from "./types/length.cp";
import { CSSImageValue } from "./types/image.cp";
import { ListStyleType } from "./types/counter.cp";
import {
    BackgroundClip, parseBackgroundClip,
    BackgroundOrigin, parseBackgroundOrigin,
    BackgroundRepeat, parseBackgroundRepeat,
    parseBackgroundPosition,
    BackgroundSizeInfo, parseBackgroundSize,
    parseBackgroundImage,
    BorderStyle, parseBorderStyle, parseBorderWidth,
    BoxShadowItem, parseBoxShadow,
    Direction, parseDirection,
    DISPLAY_NONE, DISPLAY_INLINE, DISPLAY_INLINE_BLOCK, DISPLAY_INLINE_FLEX,
    DISPLAY_INLINE_GRID, DISPLAY_INLINE_LIST_ITEM, DISPLAY_INLINE_TABLE,
    parseDisplay,
    Float, parseFloat,
    FontStyle, parseFontStyle, parseFontWeight, parseFontFamily,
    parseLetterSpacing, LineBreak, parseLineBreak, parseLineHeight,
    ListStylePosition, parseListStylePosition, parseListStyleType,
    parseOpacity, Overflow, parseOverflow, OverflowWrap, parseOverflowWrap,
    PaintOrderLayer, parsePaintOrder,
    Position, parsePosition,
    TextAlign, parseTextAlign,
    TEXT_DECORATION_NONE, parseTextDecorationLine,
    TextShadowItem, parseTextShadow,
    TextTransform, parseTextTransform,
    TransformMatrix, parseTransform, parseTransformOrigin,
    Visibility, parseVisibility,
    WordBreak, parseWordBreak,
    ZIndex, parseZIndex,
    parseDuration, CounterItem, parseCounterSpec,
    parseWebkitTextStrokeWidth,
} from "./property_descriptors.cp";

pub struct RawCSSDeclaration {
    pub animation_duration: []const u8 = "0s",
    pub background_clip: []const u8 = "border-box",
    pub background_color: []const u8 = "transparent",
    pub background_image: []const u8 = "none",
    pub background_origin: []const u8 = "padding-box",
    pub background_position: []const u8 = "0% 0%",
    pub background_repeat: []const u8 = "repeat",
    pub background_size: []const u8 = "auto",
    pub border_top_color: []const u8 = "transparent",
    pub border_right_color: []const u8 = "transparent",
    pub border_bottom_color: []const u8 = "transparent",
    pub border_left_color: []const u8 = "transparent",
    pub border_top_left_radius: []const u8 = "0px",
    pub border_top_right_radius: []const u8 = "0px",
    pub border_bottom_right_radius: []const u8 = "0px",
    pub border_bottom_left_radius: []const u8 = "0px",
    pub border_top_style: []const u8 = "none",
    pub border_right_style: []const u8 = "none",
    pub border_bottom_style: []const u8 = "none",
    pub border_left_style: []const u8 = "none",
    pub border_top_width: []const u8 = "0px",
    pub border_right_width: []const u8 = "0px",
    pub border_bottom_width: []const u8 = "0px",
    pub border_left_width: []const u8 = "0px",
    pub box_shadow: []const u8 = "none",
    pub color: []const u8 = "rgb(0, 0, 0)",
    pub direction: []const u8 = "ltr",
    pub display: []const u8 = "block",
    pub css_float: []const u8 = "none",
    pub font_family: []const u8 = "sans-serif",
    pub font_size: []const u8 = "16px",
    pub font_style: []const u8 = "normal",
    pub font_variant: []const u8 = "normal",
    pub font_weight: []const u8 = "400",
    pub letter_spacing: []const u8 = "normal",
    pub line_break: []const u8 = "normal",
    pub line_height: []const u8 = "normal",
    pub list_style_image: []const u8 = "none",
    pub list_style_position: []const u8 = "outside",
    pub list_style_type: []const u8 = "disc",
    pub margin_top: []const u8 = "0px",
    pub margin_right: []const u8 = "0px",
    pub margin_bottom: []const u8 = "0px",
    pub margin_left: []const u8 = "0px",
    pub opacity: []const u8 = "1",
    pub overflow: []const u8 = "visible",
    pub overflow_wrap: []const u8 = "normal",
    pub padding_top: []const u8 = "0px",
    pub padding_right: []const u8 = "0px",
    pub padding_bottom: []const u8 = "0px",
    pub padding_left: []const u8 = "0px",
    pub paint_order: []const u8 = "normal",
    pub position: []const u8 = "static",
    pub text_align: []const u8 = "left",
    pub text_decoration_color: ([]const u8)? = null,
    pub text_decoration_line: []const u8 = "none",
    pub text_shadow: []const u8 = "none",
    pub text_transform: []const u8 = "none",
    pub transform: []const u8 = "none",
    pub transform_origin: []const u8 = "50% 50%",
    pub visibility: []const u8 = "visible",
    pub webkit_text_stroke_color: []const u8 = "transparent",
    pub webkit_text_stroke_width: []const u8 = "0px",
    pub word_break: []const u8 = "normal",
    pub z_index: []const u8 = "auto",
    pub content: []const u8 = "none",
    pub counter_increment: []const u8 = "none",
    pub counter_reset: []const u8 = "none",
}

pub struct CSSParsedDeclaration {
    pub animation_duration: std.ArrayListUnmanaged(f64),
    pub background_clip: std.ArrayListUnmanaged(BackgroundClip),
    pub background_color: Color,
    pub background_image: std.ArrayListUnmanaged(CSSImageValue),
    pub background_origin: std.ArrayListUnmanaged(BackgroundOrigin),
    pub background_position: std.ArrayListUnmanaged(LengthPercentageTuple),
    pub background_repeat: std.ArrayListUnmanaged(BackgroundRepeat),
    pub background_size: std.ArrayListUnmanaged(BackgroundSizeInfo),
    pub border_top_color: Color,
    pub border_right_color: Color,
    pub border_bottom_color: Color,
    pub border_left_color: Color,
    pub border_top_left_radius: LengthPercentageTuple,
    pub border_top_right_radius: LengthPercentageTuple,
    pub border_bottom_right_radius: LengthPercentageTuple,
    pub border_bottom_left_radius: LengthPercentageTuple,
    pub border_top_style: BorderStyle,
    pub border_right_style: BorderStyle,
    pub border_bottom_style: BorderStyle,
    pub border_left_style: BorderStyle,
    pub border_top_width: f64,
    pub border_right_width: f64,
    pub border_bottom_width: f64,
    pub border_left_width: f64,
    pub box_shadow: std.ArrayListUnmanaged(BoxShadowItem),
    pub color: Color,
    pub direction: Direction,
    pub display: u32,
    pub float: Float,
    pub font_family: std.ArrayListUnmanaged([]const u8),
    pub font_size: LengthPercentage,
    pub font_style: FontStyle,
    pub font_weight: u32,
    pub letter_spacing: f64,
    pub line_break: LineBreak,
    pub line_height: f64,
    pub list_style_position: ListStylePosition,
    pub list_style_type: ListStyleType,
    pub margin_top: LengthPercentage,
    pub margin_right: LengthPercentage,
    pub margin_bottom: LengthPercentage,
    pub margin_left: LengthPercentage,
    pub opacity: f64,
    pub overflow_x: Overflow,
    pub overflow_y: Overflow,
    pub overflow_wrap: OverflowWrap,
    pub padding_top: LengthPercentage,
    pub padding_right: LengthPercentage,
    pub padding_bottom: LengthPercentage,
    pub padding_left: LengthPercentage,
    pub paint_order: [3]PaintOrderLayer,
    pub position: Position,
    pub text_align: TextAlign,
    pub text_decoration_color: Color,
    pub text_decoration_line: u32,
    pub text_shadow: std.ArrayListUnmanaged(TextShadowItem),
    pub text_transform: TextTransform,
    pub transform: TransformMatrix?,
    pub transform_origin: LengthPercentageTuple,
    pub visibility: Visibility,
    pub webkit_text_stroke_color: Color,
    pub webkit_text_stroke_width: f64,
    pub word_break: WordBreak,
    pub z_index: ZIndex,
    pub alloc: std.mem.Allocator,

    pub static fn parse(alloc: std.mem.Allocator, decl: RawCSSDeclaration): !CSSParsedDeclaration {
        let dur_toks = try Parser.parseValues(alloc, decl.animation_duration);
        defer freeCSSValueList(alloc, &dur_toks);
        let bg_clip_toks = try Parser.parseValues(alloc, decl.background_clip);
        defer freeCSSValueList(alloc, &bg_clip_toks);
        let bg_color_val = try Parser.parseValue(alloc, decl.background_color);
        defer bg_color_val.deinit(alloc);
        let bg_img_toks = try Parser.parseValues(alloc, decl.background_image);
        defer freeCSSValueList(alloc, &bg_img_toks);
        let bg_origin_toks = try Parser.parseValues(alloc, decl.background_origin);
        defer freeCSSValueList(alloc, &bg_origin_toks);
        let bg_pos_toks = try Parser.parseValues(alloc, decl.background_position);
        defer freeCSSValueList(alloc, &bg_pos_toks);
        let bg_rep_toks = try Parser.parseValues(alloc, decl.background_repeat);
        defer freeCSSValueList(alloc, &bg_rep_toks);
        let bg_size_toks = try Parser.parseValues(alloc, decl.background_size);
        defer freeCSSValueList(alloc, &bg_size_toks);

        let btc_val = try Parser.parseValue(alloc, decl.border_top_color);
        defer btc_val.deinit(alloc);
        let brc_val = try Parser.parseValue(alloc, decl.border_right_color);
        defer brc_val.deinit(alloc);
        let bbc_val = try Parser.parseValue(alloc, decl.border_bottom_color);
        defer bbc_val.deinit(alloc);
        let blc_val = try Parser.parseValue(alloc, decl.border_left_color);
        defer blc_val.deinit(alloc);

        let btlr = try parseTupleStr(alloc, decl.border_top_left_radius);
        let btrr = try parseTupleStr(alloc, decl.border_top_right_radius);
        let bbrr = try parseTupleStr(alloc, decl.border_bottom_right_radius);
        let bblr = try parseTupleStr(alloc, decl.border_bottom_left_radius);

        let bts_val = try Parser.parseValue(alloc, decl.border_top_style);
        defer bts_val.deinit(alloc);
        let brs_val = try Parser.parseValue(alloc, decl.border_right_style);
        defer brs_val.deinit(alloc);
        let bbs_val = try Parser.parseValue(alloc, decl.border_bottom_style);
        defer bbs_val.deinit(alloc);
        let bls_val = try Parser.parseValue(alloc, decl.border_left_style);
        defer bls_val.deinit(alloc);

        let btw_val = try Parser.parseValue(alloc, decl.border_top_width);
        defer btw_val.deinit(alloc);
        let brw_val = try Parser.parseValue(alloc, decl.border_right_width);
        defer brw_val.deinit(alloc);
        let bbw_val = try Parser.parseValue(alloc, decl.border_bottom_width);
        defer bbw_val.deinit(alloc);
        let blw_val = try Parser.parseValue(alloc, decl.border_left_width);
        defer blw_val.deinit(alloc);

        let bs_toks = try Parser.parseValues(alloc, decl.box_shadow);
        defer freeCSSValueList(alloc, &bs_toks);

        let col_val = try Parser.parseValue(alloc, decl.color);
        defer col_val.deinit(alloc);
        let dir_val = try Parser.parseValue(alloc, decl.direction);
        defer dir_val.deinit(alloc);
        let disp_toks = try Parser.parseValues(alloc, decl.display);
        defer freeCSSValueList(alloc, &disp_toks);
        let flt_val = try Parser.parseValue(alloc, decl.css_float);
        defer flt_val.deinit(alloc);

        let ff_toks = try Parser.parseValues(alloc, decl.font_family);
        defer freeCSSValueList(alloc, &ff_toks);
        let fs_val = try Parser.parseValue(alloc, decl.font_size);
        defer fs_val.deinit(alloc);
        let fst_val = try Parser.parseValue(alloc, decl.font_style);
        defer fst_val.deinit(alloc);
        let fw_val = try Parser.parseValue(alloc, decl.font_weight);
        defer fw_val.deinit(alloc);

        let ls_val = try Parser.parseValue(alloc, decl.letter_spacing);
        defer ls_val.deinit(alloc);
        let lb_val = try Parser.parseValue(alloc, decl.line_break);
        defer lb_val.deinit(alloc);
        let lh_val = try Parser.parseValue(alloc, decl.line_height);
        defer lh_val.deinit(alloc);
        let lsp_val = try Parser.parseValue(alloc, decl.list_style_position);
        defer lsp_val.deinit(alloc);
        let lst_val = try Parser.parseValue(alloc, decl.list_style_type);
        defer lst_val.deinit(alloc);

        let op_val = try Parser.parseValue(alloc, decl.opacity);
        defer op_val.deinit(alloc);
        let ov_toks = try Parser.parseValues(alloc, decl.overflow);
        defer freeCSSValueList(alloc, &ov_toks);
        const ov_pair = parseOverflow(ov_toks.items);
        let ow_val = try Parser.parseValue(alloc, decl.overflow_wrap);
        defer ow_val.deinit(alloc);

        let po_toks = try Parser.parseValues(alloc, decl.paint_order);
        defer freeCSSValueList(alloc, &po_toks);
        let pos_val = try Parser.parseValue(alloc, decl.position);
        defer pos_val.deinit(alloc);
        let ta_val = try Parser.parseValue(alloc, decl.text_align);
        defer ta_val.deinit(alloc);

        const parsed_color = parseColorValue(col_val);
        let tdc_color = parsed_color;
        if (tdc_str := decl.text_decoration_color) {
            let tdc_val = try Parser.parseValue(alloc, tdc_str);
            defer tdc_val.deinit(alloc);
            tdc_color = parseColorValue(tdc_val);
        }

        let tdl_toks = try Parser.parseValues(alloc, decl.text_decoration_line);
        defer freeCSSValueList(alloc, &tdl_toks);
        let ts_toks = try Parser.parseValues(alloc, decl.text_shadow);
        defer freeCSSValueList(alloc, &ts_toks);
        let tt_val = try Parser.parseValue(alloc, decl.text_transform);
        defer tt_val.deinit(alloc);
        let tr_val = try Parser.parseValue(alloc, decl.transform);
        defer tr_val.deinit(alloc);
        let to_toks = try Parser.parseValues(alloc, decl.transform_origin);
        defer freeCSSValueList(alloc, &to_toks);
        let vis_val = try Parser.parseValue(alloc, decl.visibility);
        defer vis_val.deinit(alloc);
        let wtsc_val = try Parser.parseValue(alloc, decl.webkit_text_stroke_color);
        defer wtsc_val.deinit(alloc);
        let wtsw_val = try Parser.parseValue(alloc, decl.webkit_text_stroke_width);
        defer wtsw_val.deinit(alloc);
        let wb_val = try Parser.parseValue(alloc, decl.word_break);
        defer wb_val.deinit(alloc);
        let zi_val = try Parser.parseValue(alloc, decl.z_index);
        defer zi_val.deinit(alloc);

        const font_size = parseLengthPercentage(fs_val);
        const fs_px = if (font_size.number > 0.0) font_size.number else 16.0;

        return CSSParsedDeclaration {
            animation_duration: try parseDuration(alloc, dur_toks.items),
            background_clip: try parseBackgroundClip(alloc, bg_clip_toks.items),
            background_color: parseColorValue(bg_color_val),
            background_image: try parseBackgroundImage(alloc, bg_img_toks.items),
            background_origin: try parseBackgroundOrigin(alloc, bg_origin_toks.items),
            background_position: try parseBackgroundPosition(alloc, bg_pos_toks.items),
            background_repeat: try parseBackgroundRepeat(alloc, bg_rep_toks.items),
            background_size: try parseBackgroundSize(alloc, bg_size_toks.items),
            border_top_color: parseColorValue(btc_val),
            border_right_color: parseColorValue(brc_val),
            border_bottom_color: parseColorValue(bbc_val),
            border_left_color: parseColorValue(blc_val),
            border_top_left_radius: btlr,
            border_top_right_radius: btrr,
            border_bottom_right_radius: bbrr,
            border_bottom_left_radius: bblr,
            border_top_style: parseBorderStyle(bts_val),
            border_right_style: parseBorderStyle(brs_val),
            border_bottom_style: parseBorderStyle(bbs_val),
            border_left_style: parseBorderStyle(bls_val),
            border_top_width: parseBorderWidth(btw_val),
            border_right_width: parseBorderWidth(brw_val),
            border_bottom_width: parseBorderWidth(bbw_val),
            border_left_width: parseBorderWidth(blw_val),
            box_shadow: try parseBoxShadow(alloc, bs_toks.items),
            color: parsed_color,
            direction: parseDirection(dir_val),
            display: parseDisplay(disp_toks.items),
            float: parseFloat(flt_val),
            font_family: try parseFontFamily(alloc, ff_toks.items),
            font_size: font_size,
            font_style: parseFontStyle(fst_val),
            font_weight: parseFontWeight(fw_val),
            letter_spacing: parseLetterSpacing(ls_val),
            line_break: parseLineBreak(lb_val),
            line_height: parseLineHeight(lh_val, fs_px),
            list_style_position: parseListStylePosition(lsp_val),
            list_style_type: parseListStyleType(lst_val),
            margin_top: try parseSingleLengthStr(alloc, decl.margin_top),
            margin_right: try parseSingleLengthStr(alloc, decl.margin_right),
            margin_bottom: try parseSingleLengthStr(alloc, decl.margin_bottom),
            margin_left: try parseSingleLengthStr(alloc, decl.margin_left),
            opacity: parseOpacity(op_val),
            overflow_x: ov_pair[0],
            overflow_y: ov_pair[1],
            overflow_wrap: parseOverflowWrap(ow_val),
            padding_top: try parseSingleLengthStr(alloc, decl.padding_top),
            padding_right: try parseSingleLengthStr(alloc, decl.padding_right),
            padding_bottom: try parseSingleLengthStr(alloc, decl.padding_bottom),
            padding_left: try parseSingleLengthStr(alloc, decl.padding_left),
            paint_order: parsePaintOrder(po_toks.items),
            position: parsePosition(pos_val),
            text_align: parseTextAlign(ta_val),
            text_decoration_color: tdc_color,
            text_decoration_line: parseTextDecorationLine(tdl_toks.items),
            text_shadow: try parseTextShadow(alloc, ts_toks.items),
            text_transform: parseTextTransform(tt_val),
            transform: parseTransform(tr_val),
            transform_origin: parseTransformOrigin(to_toks.items),
            visibility: parseVisibility(vis_val),
            webkit_text_stroke_color: parseColorValue(wtsc_val),
            webkit_text_stroke_width: parseWebkitTextStrokeWidth(wtsw_val),
            word_break: parseWordBreak(wb_val),
            z_index: parseZIndex(zi_val),
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        _.animation_duration.deinit(_.alloc);
        _.background_clip.deinit(_.alloc);
        let i: usize = 0;
        while (i < _.background_image.items.len) {
            _.background_image.items[i].deinit(_.alloc);
            i += 1;
        }
        _.background_image.deinit(_.alloc);
        _.background_origin.deinit(_.alloc);
        _.background_position.deinit(_.alloc);
        _.background_repeat.deinit(_.alloc);
        _.background_size.deinit(_.alloc);
        _.box_shadow.deinit(_.alloc);
        for (f of _.font_family.items) {
            _.alloc.free(f);
        }
        _.font_family.deinit(_.alloc);
        _.text_shadow.deinit(_.alloc);
    }

    pub fn isVisible(): bool {
        return _.display > DISPLAY_NONE && _.opacity > 0.0 && _.visibility == Visibility.Visible;
    }

    pub fn isTransparent(): bool {
        return (_.background_color & 0xFF) == 0;
    }

    pub fn isTransformed(): bool {
        return _.transform != null;
    }

    pub fn isPositioned(): bool {
        return _.position != Position.Static;
    }

    pub fn isPositionedWithZIndex(): bool {
        return _.isPositioned() && !_.z_index.auto;
    }

    pub fn isFloating(): bool {
        return _.float != Float.None;
    }

    pub fn isInlineLevel(): bool {
        return contains(_.display, DISPLAY_INLINE) ||
            contains(_.display, DISPLAY_INLINE_BLOCK) ||
            contains(_.display, DISPLAY_INLINE_FLEX) ||
            contains(_.display, DISPLAY_INLINE_GRID) ||
            contains(_.display, DISPLAY_INLINE_LIST_ITEM) ||
            contains(_.display, DISPLAY_INLINE_TABLE);
    }
}

pub struct CSSParsedCounterDeclaration {
    pub counter_increment: std.ArrayListUnmanaged(CounterItem),
    pub counter_reset: std.ArrayListUnmanaged(CounterItem),
    pub alloc: std.mem.Allocator,

    pub static fn parse(alloc: std.mem.Allocator, inc_str: []const u8, reset_str: []const u8): !CSSParsedCounterDeclaration {
        let inc_toks = try Parser.parseValues(alloc, inc_str);
        defer freeCSSValueList(alloc, &inc_toks);
        let res_toks = try Parser.parseValues(alloc, reset_str);
        defer freeCSSValueList(alloc, &res_toks);
        return CSSParsedCounterDeclaration {
            counter_increment: try parseCounterSpec(alloc, inc_toks.items, 1),
            counter_reset: try parseCounterSpec(alloc, res_toks.items, 0),
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        for (c of _.counter_increment.items) _.alloc.free(c.counter);
        _.counter_increment.deinit(_.alloc);
        for (c of _.counter_reset.items) _.alloc.free(c.counter);
        _.counter_reset.deinit(_.alloc);
    }
}

fn parseSingleLengthStr(alloc: std.mem.Allocator, s: []const u8): !LengthPercentage {
    let val = try Parser.parseValue(alloc, s);
    defer val.deinit(alloc);
    return parseLengthPercentage(val);
}

fn parseTupleStr(alloc: std.mem.Allocator, s: []const u8): !LengthPercentageTuple {
    let toks = try Parser.parseValues(alloc, s);
    defer freeCSSValueList(alloc, &toks);
    let filtered = std.ArrayListUnmanaged(CSSValue).empty;
    defer filtered.deinit(alloc);
    for (t of toks.items) {
        if (nonWhiteSpace(t)) try filtered.append(alloc, t);
    }
    return parseLengthPercentageTuple(filtered.items);
}
