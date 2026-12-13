// Source: npm/typed-query-selector@2.12.4 (https://github.com/g-plane/typed-query-selector, MIT) | Upstream LOC: 283 -> CP LOC: 267 (94.3%)
const std = @import("std");

/// DOM element interface category inferred from a CSS selector.
pub enum ElementInterface {
    html_anchor,
    html_area,
    html_audio,
    html_base,
    html_body,
    html_br,
    html_button,
    html_canvas,
    html_data,
    html_datalist,
    html_details,
    html_dialog,
    html_div,
    html_dlist,
    html_embed,
    html_fieldset,
    html_form,
    html_head,
    html_heading,
    html_hr,
    html_html,
    html_iframe,
    html_image,
    html_input,
    html_label,
    html_legend,
    html_li,
    html_link,
    html_map,
    html_menu,
    html_meta,
    html_meter,
    html_mod,
    html_object,
    html_olist,
    html_optgroup,
    html_option,
    html_output,
    html_paragraph,
    html_picture,
    html_pre,
    html_progress,
    html_quote,
    html_script,
    html_select,
    html_slot,
    html_source,
    html_span,
    html_style,
    html_table,
    html_table_caption,
    html_table_cell,
    html_table_col,
    html_table_row,
    html_table_section,
    html_template,
    html_textarea,
    html_time,
    html_title,
    html_track,
    html_ulist,
    html_video,
    svg_element,
    svg_svg,
    svg_path,
    svg_circle,
    svg_rect,
    svg_line,
    svg_g,
    svg_text,
    mathml_element,
    generic_element,
}

/// Parsed selector component representing the subject compound selector.
pub struct ParsedSelector {
    pub raw: []const u8,
    pub subject_tag: []const u8,
    pub has_id: bool,
    pub has_class: bool,
    pub has_attr: bool,
    pub has_pseudo: bool,
    pub combinator_count: usize,
    pub element_type: ElementInterface,
}

/// Map a lowercase HTML/SVG/MathML tag name to its typed DOM interface.
pub fn tagNameToInterface(tag: []const u8): ElementInterface {
    if (tag.len == 0 or std.mem.eql(u8, tag, "*")) return .generic_element;
    if (std.mem.eql(u8, tag, "a")) return .html_anchor;
    if (std.mem.eql(u8, tag, "area")) return .html_area;
    if (std.mem.eql(u8, tag, "audio")) return .html_audio;
    if (std.mem.eql(u8, tag, "base")) return .html_base;
    if (std.mem.eql(u8, tag, "body")) return .html_body;
    if (std.mem.eql(u8, tag, "br")) return .html_br;
    if (std.mem.eql(u8, tag, "button")) return .html_button;
    if (std.mem.eql(u8, tag, "canvas")) return .html_canvas;
    if (std.mem.eql(u8, tag, "data")) return .html_data;
    if (std.mem.eql(u8, tag, "datalist")) return .html_datalist;
    if (std.mem.eql(u8, tag, "details")) return .html_details;
    if (std.mem.eql(u8, tag, "dialog")) return .html_dialog;
    if (std.mem.eql(u8, tag, "div")) return .html_div;
    if (std.mem.eql(u8, tag, "dl")) return .html_dlist;
    if (std.mem.eql(u8, tag, "embed")) return .html_embed;
    if (std.mem.eql(u8, tag, "fieldset")) return .html_fieldset;
    if (std.mem.eql(u8, tag, "form")) return .html_form;
    if (std.mem.eql(u8, tag, "head")) return .html_head;
    if (std.mem.eql(u8, tag, "h1") or std.mem.eql(u8, tag, "h2") or std.mem.eql(u8, tag, "h3") or std.mem.eql(u8, tag, "h4") or std.mem.eql(u8, tag, "h5") or std.mem.eql(u8, tag, "h6")) return .html_heading;
    if (std.mem.eql(u8, tag, "hr")) return .html_hr;
    if (std.mem.eql(u8, tag, "html")) return .html_html;
    if (std.mem.eql(u8, tag, "iframe")) return .html_iframe;
    if (std.mem.eql(u8, tag, "img")) return .html_image;
    if (std.mem.eql(u8, tag, "input")) return .html_input;
    if (std.mem.eql(u8, tag, "label")) return .html_label;
    if (std.mem.eql(u8, tag, "legend")) return .html_legend;
    if (std.mem.eql(u8, tag, "li")) return .html_li;
    if (std.mem.eql(u8, tag, "link")) return .html_link;
    if (std.mem.eql(u8, tag, "map")) return .html_map;
    if (std.mem.eql(u8, tag, "menu")) return .html_menu;
    if (std.mem.eql(u8, tag, "meta")) return .html_meta;
    if (std.mem.eql(u8, tag, "meter")) return .html_meter;
    if (std.mem.eql(u8, tag, "del") or std.mem.eql(u8, tag, "ins")) return .html_mod;
    if (std.mem.eql(u8, tag, "object")) return .html_object;
    if (std.mem.eql(u8, tag, "ol")) return .html_olist;
    if (std.mem.eql(u8, tag, "optgroup")) return .html_optgroup;
    if (std.mem.eql(u8, tag, "option")) return .html_option;
    if (std.mem.eql(u8, tag, "output")) return .html_output;
    if (std.mem.eql(u8, tag, "p")) return .html_paragraph;
    if (std.mem.eql(u8, tag, "picture")) return .html_picture;
    if (std.mem.eql(u8, tag, "pre")) return .html_pre;
    if (std.mem.eql(u8, tag, "progress")) return .html_progress;
    if (std.mem.eql(u8, tag, "q") or std.mem.eql(u8, tag, "blockquote")) return .html_quote;
    if (std.mem.eql(u8, tag, "script")) return .html_script;
    if (std.mem.eql(u8, tag, "select")) return .html_select;
    if (std.mem.eql(u8, tag, "slot")) return .html_slot;
    if (std.mem.eql(u8, tag, "source")) return .html_source;
    if (std.mem.eql(u8, tag, "span")) return .html_span;
    if (std.mem.eql(u8, tag, "style")) return .html_style;
    if (std.mem.eql(u8, tag, "table")) return .html_table;
    if (std.mem.eql(u8, tag, "caption")) return .html_table_caption;
    if (std.mem.eql(u8, tag, "td") or std.mem.eql(u8, tag, "th")) return .html_table_cell;
    if (std.mem.eql(u8, tag, "col") or std.mem.eql(u8, tag, "colgroup")) return .html_table_col;
    if (std.mem.eql(u8, tag, "tr")) return .html_table_row;
    if (std.mem.eql(u8, tag, "thead") or std.mem.eql(u8, tag, "tbody") or std.mem.eql(u8, tag, "tfoot")) return .html_table_section;
    if (std.mem.eql(u8, tag, "template")) return .html_template;
    if (std.mem.eql(u8, tag, "textarea")) return .html_textarea;
    if (std.mem.eql(u8, tag, "time")) return .html_time;
    if (std.mem.eql(u8, tag, "title")) return .html_title;
    if (std.mem.eql(u8, tag, "track")) return .html_track;
    if (std.mem.eql(u8, tag, "ul")) return .html_ulist;
    if (std.mem.eql(u8, tag, "video")) return .html_video;
    if (std.mem.eql(u8, tag, "svg")) return .svg_svg;
    if (std.mem.eql(u8, tag, "path")) return .svg_path;
    if (std.mem.eql(u8, tag, "circle")) return .svg_circle;
    if (std.mem.eql(u8, tag, "rect")) return .svg_rect;
    if (std.mem.eql(u8, tag, "line")) return .svg_line;
    if (std.mem.eql(u8, tag, "g")) return .svg_g;
    if (std.mem.eql(u8, tag, "text")) return .svg_text;
    if (std.mem.eql(u8, tag, "math")) return .mathml_element;
    return .generic_element;
}

fn isCombinatorByte(b: u8): bool {
    return b == ' ' or b == '\t' or b == '\n' or b == '>' or b == '+' or b == '~';
}

fn isTagChar(b: u8): bool {
    return (b >= 'a' and b <= 'z') or (b >= 'A' and b <= 'Z') or (b >= '0' and b <= '9') or b == '-' or b == '_';
}

/// Parse a single CSS complex selector and extract its rightmost subject compound selector.
pub fn parseSelector(selector: []const u8): ParsedSelector {
    let trimmed = std.mem.trim(u8, selector, " \t\r\n");
    let depth_bracket: usize = 0;
    let depth_paren: usize = 0;
    let last_subject_start: usize = 0;
    let combinators: usize = 0;
    let in_comb = false;

    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        let b = trimmed[i];
        if (b == '[') {
            depth_bracket += 1;
            in_comb = false;
        } else if (b == ']' and depth_bracket > 0) {
            depth_bracket -= 1;
        } else if (b == '(') {
            depth_paren += 1;
            in_comb = false;
        } else if (b == ')' and depth_paren > 0) {
            depth_paren -= 1;
        } else if (depth_bracket == 0 and depth_paren == 0 and isCombinatorByte(b)) {
            if (!in_comb) {
                combinators += 1;
                in_comb = true;
            }
            last_subject_start = i + 1;
        } else {
            in_comb = false;
        }
    }

    let subject = if (last_subject_start <= trimmed.len) trimmed[last_subject_start..] else "";
    let tag_end: usize = 0;
    while (tag_end < subject.len and isTagChar(subject[tag_end])) : (tag_end += 1) {}
    let subject_tag = subject[0..tag_end];

    let has_id = false;
    let has_class = false;
    let has_attr = false;
    let has_pseudo = false;
    for (b of subject) {
        if (b == '#') has_id = true;
        if (b == '.') has_class = true;
        if (b == '[') has_attr = true;
        if (b == ':') has_pseudo = true;
    }

    return ParsedSelector{
        raw: trimmed,
        subject_tag: subject_tag,
        has_id: has_id,
        has_class: has_class,
        has_attr: has_attr,
        has_pseudo: has_pseudo,
        combinator_count: combinators,
        element_type: tagNameToInterface(subject_tag),
    };
}

/// Resolve the common `ElementInterface` for a comma-separated selector list (`"a, button"`).
pub fn parseSelectorList(selector_list: []const u8): ElementInterface {
    let first: ElementInterface? = null;
    let start: usize = 0;
    let depth_paren: usize = 0;
    let depth_bracket: usize = 0;
    let i: usize = 0;
    while (i <= selector_list.len) : (i += 1) {
        let at_end = (i == selector_list.len);
        let is_comma = false;
        if (!at_end) {
            let b = selector_list[i];
            if (b == '(') depth_paren += 1;
            if (b == ')' and depth_paren > 0) depth_paren -= 1;
            if (b == '[') depth_bracket += 1;
            if (b == ']' and depth_bracket > 0) depth_bracket -= 1;
            if (b == ',' and depth_paren == 0 and depth_bracket == 0) is_comma = true;
        }
        if (at_end or is_comma) {
            let part = selector_list[start..i];
            let parsed = parseSelector(part);
            if (f := first) {
                if (f != parsed.element_type) return .generic_element;
            } else {
                first = parsed.element_type;
            }
            start = i + 1;
        }
    }
    return first orelse .generic_element;
}
