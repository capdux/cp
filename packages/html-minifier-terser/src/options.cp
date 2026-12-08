// html-minifier-terser/src/options.cp — Full MinifyOptions configuration & errors
const std = @import("std");

pub err MinifyError {
    ParseError,
    UnclosedTag,
    InvalidEntity,
    OutOfMemory,
}

pub enum QuoteCharacter {
    Auto,
    Double,
    Single,
}

pub struct MinifyOptions {
    pub case_sensitive: bool = false,
    pub collapse_boolean_attributes: bool = false,
    pub collapse_inline_tag_whitespace: bool = false,
    pub collapse_whitespace: bool = false,
    pub conservative_collapse: bool = false,
    pub continue_on_parse_error: bool = false,
    pub decode_entities: bool = false,
    pub html5: bool = true,
    pub include_auto_generated_tags: bool = true,
    pub keep_closing_slash: bool = false,
    pub max_line_length: usize = 0,
    pub minify_css: bool = false,
    pub minify_js: bool = false,
    pub minify_urls: bool = false,
    pub no_newlines_before_tag_close: bool = false,
    pub preserve_line_breaks: bool = false,
    pub prevent_attributes_escaping: bool = false,
    pub process_conditional_comments: bool = false,
    pub quote_character: QuoteCharacter = .Auto,
    pub remove_attribute_quotes: bool = false,
    pub remove_comments: bool = false,
    pub remove_empty_attributes: bool = false,
    pub remove_empty_elements: bool = false,
    pub remove_optional_tags: bool = false,
    pub remove_redundant_attributes: bool = false,
    pub remove_script_type_attributes: bool = false,
    pub remove_style_link_type_attributes: bool = false,
    pub remove_tag_whitespace: bool = false,
    pub sort_attributes: bool = false,
    pub sort_class_name: bool = false,
    pub trim_custom_fragments: bool = false,
    pub use_short_doctype: bool = false,
    pub ignore_comment_prefixes: []const []const u8 = &.{},

    pub static fn aggressive(): MinifyOptions {
        return MinifyOptions{
            collapse_boolean_attributes: true,
            collapse_whitespace: true,
            decode_entities: true,
            minify_css: true,
            minify_js: true,
            remove_attribute_quotes: true,
            remove_comments: true,
            remove_empty_attributes: true,
            remove_optional_tags: true,
            remove_redundant_attributes: true,
            remove_script_type_attributes: true,
            remove_style_link_type_attributes: true,
            sort_attributes: true,
            sort_class_name: true,
            use_short_doctype: true,
        };
    }

    pub fn preferSingleQuote(): bool {
        return _.quote_character == .Single;
    }

    pub fn preferDoubleQuote(): bool {
        return _.quote_character == .Double;
    }
}
