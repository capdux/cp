// Type definitions for CP

export error MinifyError { ParseError, UnclosedTag, InvalidEntity, OutOfMemory }

export enum QuoteCharacter {
    Auto,
    Double,
    Single
}

export class MinifyOptions {
    case_sensitive: bool,
    collapse_boolean_attributes: bool,
    collapse_inline_tag_whitespace: bool,
    collapse_whitespace: bool,
    conservative_collapse: bool,
    continue_on_parse_error: bool,
    decode_entities: bool,
    html5: bool,
    include_auto_generated_tags: bool,
    keep_closing_slash: bool,
    max_line_length: usize,
    minify_css: bool,
    minify_js: bool,
    minify_urls: bool,
    no_newlines_before_tag_close: bool,
    preserve_line_breaks: bool,
    prevent_attributes_escaping: bool,
    process_conditional_comments: bool,
    quote_character: QuoteCharacter,
    remove_attribute_quotes: bool,
    remove_comments: bool,
    remove_empty_attributes: bool,
    remove_empty_elements: bool,
    remove_optional_tags: bool,
    remove_redundant_attributes: bool,
    remove_script_type_attributes: bool,
    remove_style_link_type_attributes: bool,
    remove_tag_whitespace: bool,
    sort_attributes: bool,
    sort_class_name: bool,
    trim_custom_fragments: bool,
    use_short_doctype: bool,
    ignore_comment_prefixes: &[]&[]u8,
    fn aggressive(): MinifyOptions;
    fn preferSingleQuote(): bool;
    fn preferDoubleQuote(): bool;
}

export class AttrView {
    name: &[]u8,
    value: (&[]u8)?,
}

export fn isEmptyElement(tag: &[]u8): bool;
export fn isSpecialTag(tag: &[]u8): bool;
export fn isCloseSelfTag(tag: &[]u8): bool;
export fn isKeepWhitespaceTag(tag: &[]u8): bool;
export fn isInlineTag(tag: &[]u8): bool;
export fn canCollapseWhitespace(tag: &[]u8): bool;
export fn canTrimWhitespace(tag: &[]u8): bool;
export fn isBooleanAttribute(attr_name: &[]u8): bool;
export fn isEventAttribute(attr_name: &[]u8): bool;
export fn isUriTypeAttribute(attr_name: &[]u8, tag: &[]u8): bool;
export fn isNumberTypeAttribute(attr_name: &[]u8, tag: &[]u8): bool;
export fn canRemoveAttributeQuotes(value: &[]u8): bool;
export fn isScriptTypeAttribute(value: &[]u8): bool;
export fn isStyleLinkTypeAttribute(value: &[]u8): bool;
export fn hasAttrName(name: &[]u8, attrs: &[]AttrView): bool;
export fn getAttrValue(name: &[]u8, attrs: &[]AttrView): (&[]u8)?;
export fn isAttributeRedundant(tag: &[]u8, attr_name: &[]u8, attr_value: &[]u8, attrs: &[]AttrView): bool;
export fn canDeleteEmptyAttribute(tag: &[]u8, attr_name: &[]u8, attr_value: &[]u8): bool;
export fn canRemoveElement(tag: &[]u8, attrs: &[]AttrView): bool;
export fn isOptionalEndTag(tag: &[]u8): bool;
export fn canRemovePrecedingEndTag(optional_end_tag: &[]u8, next_start_tag: &[]u8): bool;
export fn canRemoveClosingTagAtParentEnd(optional_end_tag: &[]u8, parent_end_tag: &[]u8): bool;
export class TokenFreq {
    token: []u8,
    count: usize,
}

export class TokenSorter {
    ordered_tokens: std.ArrayList([]u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn rankOf(token: &[]u8): usize;
    fn sortTokens(tokens: []&[]u8);
    fn sortClassList(allocator: std.mem.Allocator, class_value: &[]u8): ![]u8;
}

export class TokenChain {
    counts: std.ArrayList(TokenFreq),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addOne(_: auto, allocator: std.mem.Allocator, token: &[]u8): !void;
    fn add(_: auto, allocator: std.mem.Allocator, tokens: &[]&[]u8): !void;
    fn addClassString(_: auto, allocator: std.mem.Allocator, class_value: &[]u8): !void;
    fn createSorter(allocator: std.mem.Allocator): !TokenSorter;
}

export enum HtmlTokenKind {
    Doctype,
    StartTag,
    EndTag,
    Text,
    Comment,
    CData
}

export class HtmlAttr {
    name: []u8,
    value: ([]u8)?,
    quote: u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class HtmlToken {
    kind: HtmlTokenKind,
    name: []u8,
    text: []u8,
    attrs: std.ArrayList(HtmlAttr),
    unary: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn decodeHtmlEntities(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn parseHtml(allocator: std.mem.Allocator, html: &[]u8, case_sensitive: bool, decode_entities: bool): !std.ArrayList(HtmlToken);
export fn isHtmlWhitespace(c: u8): bool;
export fn trimWhitespace(s: &[]u8): &[]u8;
export fn collapseWhitespaceAll(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn collapseWhitespace(allocator: std.mem.Allocator, input: &[]u8, options: MinifyOptions, trim_left: bool, trim_right: bool): ![]u8;
export fn collapseWhitespaceSmart(allocator: std.mem.Allocator, input: &[]u8, prev_tag: (&[]u8)?, next_tag: (&[]u8)?, options: MinifyOptions): ![]u8;
export fn isConditionalComment(text: &[]u8): bool;
export fn isIgnoredComment(text: &[]u8, options: MinifyOptions): bool;
export fn minifyInlineCss(allocator: std.mem.Allocator, css: &[]u8): ![]u8;
export fn minifyInlineJs(allocator: std.mem.Allocator, js: &[]u8): ![]u8;
export fn buildAttr(allocator: std.mem.Allocator, attr_name: &[]u8, attr_value: (&[]u8)?, has_unary_slash: bool, is_last: bool, options: MinifyOptions): ![]u8;
export fn minify(allocator: std.mem.Allocator, html: &[]u8, options: MinifyOptions): ![]u8;
