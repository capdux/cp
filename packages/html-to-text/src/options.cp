// html-to-text options, selector definitions, and default configuration
const std = @import("std");

pub const HtmlToTextError = error {
    OutOfMemory,
    InvalidInput,
};

pub enum SelectorFormat {
    inline_fmt,
    block_fmt,
    skip_fmt,
    inline_string_fmt,
    block_string_fmt,
    inline_tag_fmt,
    block_tag_fmt,
    inline_html_fmt,
    block_html_fmt,
    inline_surround_fmt,
    line_break_fmt,
    wbr_fmt,
    horizontal_line_fmt,
    paragraph_fmt,
    pre_fmt,
    heading_fmt,
    blockquote_fmt,
    image_fmt,
    anchor_fmt,
    unordered_list_fmt,
    ordered_list_fmt,
    table_fmt,
    data_table_fmt,
}

pub enum BaseOrderBy {
    selectors,
    occurrence,
}

pub struct LongWordSplitOptions {
    pub force_wrap_on_limit: bool = false,
    pub wrap_characters: []const u8 = "",
}

pub struct LimitsOptions {
    pub ellipsis: []const u8 = "...",
    pub max_base_elements: usize? = null,
    pub max_child_nodes: usize? = null,
    pub max_depth: usize? = null,
    pub max_input_length: usize = 16777216,
}

pub struct BaseElementsOptions {
    pub selectors: []const []const u8 = &DEFAULT_BASE_SELECTORS,
    pub order_by: BaseOrderBy = BaseOrderBy.selectors,
    pub return_dom_by_default: bool = true,
}

pub const DEFAULT_BASE_SELECTORS: [1][]const u8 = .{ "body" };

pub struct EncodeRule {
    pub from: []const u8,
    pub to: []const u8,
}

pub struct FormatOptions {
    pub leading_line_breaks: usize = 1,
    pub trailing_line_breaks: usize = 1,
    pub uppercase: bool = false,
    pub trim_empty_lines: bool = true,
    pub line_length: usize? = null,
    pub base_url: ([]const u8)? = null,
    pub hide_link_href_if_same_as_text: bool = false,
    pub ignore_href: bool = false,
    pub link_bracket_left: []const u8 = "[",
    pub link_bracket_right: []const u8 = "]",
    pub use_link_brackets: bool = true,
    pub no_anchor_url: bool = true,
    pub item_prefix: []const u8 = " * ",
    pub col_spacing: usize = 3,
    pub row_spacing: usize = 0,
    pub max_column_width: usize = 60,
    pub uppercase_header_cells: bool = true,
    pub text_string: []const u8 = "",
    pub prefix: []const u8 = "",
    pub suffix: []const u8 = "",
}

pub struct SelectorDef {
    pub selector: []const u8,
    pub format: SelectorFormat,
    pub options: FormatOptions = FormatOptions {},
}

pub struct Options {
    pub base_elements: BaseElementsOptions = BaseElementsOptions {},
    pub decode_entities: bool = true,
    pub encode_characters: []const EncodeRule = &.{},
    pub limits: LimitsOptions = LimitsOptions {},
    pub long_word_split: LongWordSplitOptions = LongWordSplitOptions {},
    pub preserve_newlines: bool = false,
    pub selectors: []const SelectorDef = &.{},
    pub tables: []const []const u8 = &.{},
    pub whitespace_characters: []const u8 = " \t\r\n\x0c\xe2\x80\x8b",
    pub wordwrap: usize? = 80,
}

pub const DEFAULT_SELECTORS: [29]SelectorDef = .{
    SelectorDef { selector: "*", format: SelectorFormat.inline_fmt },
    SelectorDef { selector: "script", format: SelectorFormat.skip_fmt },
    SelectorDef { selector: "style", format: SelectorFormat.skip_fmt },
    SelectorDef {
        selector: "a",
        format: SelectorFormat.anchor_fmt,
        options: FormatOptions {
            base_url: null,
            hide_link_href_if_same_as_text: false,
            ignore_href: false,
            link_bracket_left: "[",
            link_bracket_right: "]",
            use_link_brackets: true,
            no_anchor_url: true,
        },
    },
    SelectorDef { selector: "article", format: SelectorFormat.block_fmt, options: FormatOptions { leading_line_breaks: 1, trailing_line_breaks: 1 } },
    SelectorDef { selector: "aside", format: SelectorFormat.block_fmt, options: FormatOptions { leading_line_breaks: 1, trailing_line_breaks: 1 } },
    SelectorDef {
        selector: "blockquote",
        format: SelectorFormat.blockquote_fmt,
        options: FormatOptions { leading_line_breaks: 2, trailing_line_breaks: 2, trim_empty_lines: true },
    },
    SelectorDef { selector: "br", format: SelectorFormat.line_break_fmt },
    SelectorDef { selector: "div", format: SelectorFormat.block_fmt, options: FormatOptions { leading_line_breaks: 1, trailing_line_breaks: 1 } },
    SelectorDef { selector: "footer", format: SelectorFormat.block_fmt, options: FormatOptions { leading_line_breaks: 1, trailing_line_breaks: 1 } },
    SelectorDef { selector: "form", format: SelectorFormat.block_fmt, options: FormatOptions { leading_line_breaks: 1, trailing_line_breaks: 1 } },
    SelectorDef { selector: "h1", format: SelectorFormat.heading_fmt, options: FormatOptions { leading_line_breaks: 3, trailing_line_breaks: 2, uppercase: true } },
    SelectorDef { selector: "h2", format: SelectorFormat.heading_fmt, options: FormatOptions { leading_line_breaks: 3, trailing_line_breaks: 2, uppercase: true } },
    SelectorDef { selector: "h3", format: SelectorFormat.heading_fmt, options: FormatOptions { leading_line_breaks: 3, trailing_line_breaks: 2, uppercase: true } },
    SelectorDef { selector: "h4", format: SelectorFormat.heading_fmt, options: FormatOptions { leading_line_breaks: 2, trailing_line_breaks: 2, uppercase: true } },
    SelectorDef { selector: "h5", format: SelectorFormat.heading_fmt, options: FormatOptions { leading_line_breaks: 2, trailing_line_breaks: 2, uppercase: true } },
    SelectorDef { selector: "h6", format: SelectorFormat.heading_fmt, options: FormatOptions { leading_line_breaks: 2, trailing_line_breaks: 2, uppercase: true } },
    SelectorDef { selector: "header", format: SelectorFormat.block_fmt, options: FormatOptions { leading_line_breaks: 1, trailing_line_breaks: 1 } },
    SelectorDef {
        selector: "hr",
        format: SelectorFormat.horizontal_line_fmt,
        options: FormatOptions { leading_line_breaks: 2, trailing_line_breaks: 2, line_length: null },
    },
    SelectorDef {
        selector: "img",
        format: SelectorFormat.image_fmt,
        options: FormatOptions { base_url: null, link_bracket_left: "[", link_bracket_right: "]", use_link_brackets: true },
    },
    SelectorDef { selector: "main", format: SelectorFormat.block_fmt, options: FormatOptions { leading_line_breaks: 1, trailing_line_breaks: 1 } },
    SelectorDef { selector: "nav", format: SelectorFormat.block_fmt, options: FormatOptions { leading_line_breaks: 1, trailing_line_breaks: 1 } },
    SelectorDef {
        selector: "ol",
        format: SelectorFormat.ordered_list_fmt,
        options: FormatOptions { leading_line_breaks: 2, trailing_line_breaks: 2 },
    },
    SelectorDef { selector: "p", format: SelectorFormat.paragraph_fmt, options: FormatOptions { leading_line_breaks: 2, trailing_line_breaks: 2 } },
    SelectorDef { selector: "pre", format: SelectorFormat.pre_fmt, options: FormatOptions { leading_line_breaks: 2, trailing_line_breaks: 2 } },
    SelectorDef { selector: "section", format: SelectorFormat.block_fmt, options: FormatOptions { leading_line_breaks: 1, trailing_line_breaks: 1 } },
    SelectorDef {
        selector: "table",
        format: SelectorFormat.table_fmt,
        options: FormatOptions {
            col_spacing: 3,
            leading_line_breaks: 2,
            max_column_width: 60,
            row_spacing: 0,
            trailing_line_breaks: 2,
            uppercase_header_cells: true,
        },
    },
    SelectorDef {
        selector: "ul",
        format: SelectorFormat.unordered_list_fmt,
        options: FormatOptions { item_prefix: " * ", leading_line_breaks: 2, trailing_line_breaks: 2 },
    },
    SelectorDef { selector: "wbr", format: SelectorFormat.wbr_fmt },
};

/// Merge user selectors on top of DEFAULT_SELECTORS (later selectors win on duplicate keys).
pub fn composeSelectors(alloc: std.mem.Allocator, user_selectors: []const SelectorDef): ([]SelectorDef) ! HtmlToTextError {
    let list: std.ArrayListUnmanaged(SelectorDef) = .empty;
    errdefer list.deinit(alloc);
    for (def of DEFAULT_SELECTORS) {
        try list.append(alloc, def);
    }
    for (u_def of user_selectors) {
        let replaced = false;
        for (i of 0..list.items.len) {
            if (std.mem.eql(u8, list.items[i].selector, u_def.selector)) {
                list.items[i] = u_def;
                replaced = true;
                break;
            }
        }
        if (!replaced) {
            try list.append(alloc, u_def);
        }
    }
    return list.toOwnedSlice(alloc);
}

pub fn maxLineLengthFromOptions(options: *const Options): usize {
    if (w := options.wordwrap) {
        return if (w > 0) w else 1000000000;
    }
    return 1000000000;
}
