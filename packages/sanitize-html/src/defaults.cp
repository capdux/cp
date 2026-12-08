// Default allowlists, configuration structures, and transform helpers for sanitize-html@2.18.2.

const std = @import("std");

pub const MAX_IFRAME_FALLBACK_DEPTH: usize = 8;

pub err SanitizeError {
    OutOfMemory,
    InvalidSrcset,
    NestingExceeded,
}

pub enum DisallowedTagsMode: u8 {
    Discard = 0,
    Escape = 1,
    RecursiveEscape = 2,
    CompletelyDiscard = 3,
}

pub struct HtmlAttr {
    name: []u8,
    value: []u8,
    has_value: bool = true,
}

pub struct AttrSpec {
    name: []const u8,
    multiple: bool = false,
    values: []const []const u8 = &.{},
}

pub struct TagAttrRule {
    tag: []const u8,
    attrs: []const []const u8 = &.{},
    specs: []const AttrSpec = &.{},
}

pub struct TagSchemeRule {
    tag: []const u8,
    schemes: []const []const u8,
}

pub struct TagClassRule {
    tag: []const u8,
    classes: []const []const u8,
}

pub struct StylePropRule {
    prop: []const u8,
    allowed_values: []const []const u8,
}

pub struct TagStyleRule {
    tag: []const u8,
    props: []const StylePropRule,
}

pub struct StaticAttr {
    name: []const u8,
    value: []const u8,
}

pub struct TagTransform {
    from_tag: []const u8,
    to_tag: []const u8,
    add_attribs: []const StaticAttr = &.{},
    merge_attribs: bool = true,
}

pub struct FrameInfo {
    tag: []const u8,
    text: []const u8,
    attrib_count: usize,
    media_children_count: usize,
}

pub type ExclusiveFilterFn = fn (frame: FrameInfo) bool;
pub type TextFilterFn = fn (alloc: std.mem.Allocator, text: []const u8, tag_name: []const u8) SanitizeError![]u8;

pub const MEDIA_TAGS: [9][]const u8 = [
    "img", "audio", "video", "picture", "svg",
    "object", "map", "iframe", "embed",
];

pub const VULNERABLE_TAGS: [2][]const u8 = [
    "script", "style",
];

pub const SVG_ANIMATION_TAGS: [5][]const u8 = [
    "animate", "animatecolor", "animatemotion", "animatetransform", "set",
];

pub const ALWAYS_URL_ATTRIBUTES: [1][]const u8 = [
    "href",
];

pub const DEFAULT_NON_TEXT_TAGS: [5][]const u8 = [
    "script", "style", "textarea", "option", "xmp",
];

pub const DEFAULT_ALLOWED_EMPTY_ATTRIBUTES: [1][]const u8 = [
    "alt",
];

pub const DEFAULT_SELF_CLOSING: [10][]const u8 = [
    "img", "br", "hr", "area", "base", "basefont", "input", "link", "meta", "col",
];

pub const DEFAULT_ALLOWED_SCHEMES: [5][]const u8 = [
    "http", "https", "ftp", "mailto", "tel",
];

pub const DEFAULT_ALLOWED_SCHEMES_APPLIED_TO_ATTRIBUTES: [20][]const u8 = [
    "href", "src", "cite",
    "action", "formaction", "data", "xlink:href",
    "poster", "background", "ping",
    "longdesc", "usemap", "codebase", "classid", "archive",
    "profile", "manifest", "itemid",
    "dynsrc", "lowsrc",
];

pub const DEFAULT_ALLOWED_TAGS: [70][]const u8 = [
    // Content sectioning
    "address", "article", "aside", "footer", "header",
    "h1", "h2", "h3", "h4", "h5", "h6", "hgroup",
    "main", "nav", "section",
    // Text content
    "blockquote", "dd", "div", "dl", "dt", "figcaption", "figure",
    "hr", "li", "menu", "ol", "p", "pre", "ul",
    // Inline text semantics
    "a", "abbr", "b", "bdi", "bdo", "br", "cite", "code", "data", "dfn",
    "em", "i", "kbd", "mark", "q",
    "rb", "rp", "rt", "rtc", "ruby",
    "s", "samp", "small", "span", "strong", "sub", "sup", "time", "u", "var", "wbr",
    // Table content
    "caption", "col", "colgroup", "table", "tbody", "td", "tfoot", "th",
    "thead", "tr",
];

pub const DEFAULT_A_ATTRS: [3][]const u8 = [
    "href", "name", "target",
];

pub const DEFAULT_IMG_ATTRS: [7][]const u8 = [
    "src", "srcset", "alt", "title", "width", "height", "loading",
];

pub const DEFAULT_ALLOWED_ATTRIBUTES: [2]TagAttrRule = [
    TagAttrRule{ .tag = "a", .attrs = &DEFAULT_A_ATTRS },
    TagAttrRule{ .tag = "img", .attrs = &DEFAULT_IMG_ATTRS },
];

pub const NON_BOOLEAN_ATTRIBUTES: [190][]const u8 = [
    "abbr", "accept", "accept-charset", "accesskey", "action",
    "allow", "alt", "as", "autocapitalize", "autocomplete",
    "blocking", "charset", "cite", "class", "color", "cols",
    "colspan", "content", "contenteditable", "coords", "crossorigin",
    "data", "datetime", "decoding", "dir", "dirname", "download",
    "draggable", "enctype", "enterkeyhint", "fetchpriority", "for",
    "form", "formaction", "formenctype", "formmethod", "formtarget",
    "headers", "height", "hidden", "high", "href", "hreflang",
    "http-equiv", "id", "imagesizes", "imagesrcset", "inputmode",
    "integrity", "is", "itemid", "itemprop", "itemref", "itemtype",
    "kind", "label", "lang", "list", "loading", "low", "max",
    "maxlength", "media", "method", "min", "minlength", "name",
    "nonce", "optimum", "pattern", "ping", "placeholder", "popover",
    "popovertarget", "popovertargetaction", "poster", "preload",
    "referrerpolicy", "rel", "rows", "rowspan", "sandbox", "scope",
    "shape", "size", "sizes", "slot", "span", "spellcheck", "src",
    "srcdoc", "srclang", "srcset", "start", "step", "style",
    "tabindex", "target", "title", "translate", "type", "usemap",
    "value", "width", "wrap",
    // Event handlers
    "onauxclick", "onafterprint", "onbeforematch", "onbeforeprint",
    "onbeforeunload", "onbeforetoggle", "onblur", "oncancel",
    "oncanplay", "oncanplaythrough", "onchange", "onclick", "onclose",
    "oncontextlost", "oncontextmenu", "oncontextrestored", "oncopy",
    "oncuechange", "oncut", "ondblclick", "ondrag", "ondragend",
    "ondragenter", "ondragleave", "ondragover", "ondragstart",
    "ondrop", "ondurationchange", "onemptied", "onended",
    "onerror", "onfocus", "onformdata", "onhashchange", "oninput",
    "oninvalid", "onkeydown", "onkeypress", "onkeyup",
    "onlanguagechange", "onload", "onloadeddata", "onloadedmetadata",
    "onloadstart", "onmessage", "onmessageerror", "onmousedown",
    "onmouseenter", "onmouseleave", "onmousemove", "onmouseout",
    "onmouseover", "onmouseup", "onoffline", "ononline", "onpagehide",
    "onpageshow", "onpaste", "onpause", "onplay", "onplaying",
    "onpopstate", "onprogress", "onratechange", "onreset", "onresize",
    "onrejectionhandled", "onscroll", "onscrollend",
    "onsecuritypolicyviolation", "onseeked", "onseeking", "onselect",
    "onslotchange", "onstalled", "onstorage", "onsubmit", "onsuspend",
    "ontimeupdate", "ontoggle", "onunhandledrejection", "onunload",
    "onvolumechange", "onwaiting", "onwheel",
];

pub struct SanitizeOptions {
    allowed_tags: []const []const u8 = &DEFAULT_ALLOWED_TAGS,
    allow_all_tags: bool = false,
    disallowed_tags_mode: DisallowedTagsMode = DisallowedTagsMode.Discard,
    allowed_attributes: []const TagAttrRule = &DEFAULT_ALLOWED_ATTRIBUTES,
    allow_all_attributes: bool = false,
    allowed_empty_attributes: []const []const u8 = &DEFAULT_ALLOWED_EMPTY_ATTRIBUTES,
    non_boolean_attributes: []const []const u8 = &NON_BOOLEAN_ATTRIBUTES,
    self_closing: []const []const u8 = &DEFAULT_SELF_CLOSING,
    allowed_schemes: []const []const u8 = &DEFAULT_ALLOWED_SCHEMES,
    allowed_schemes_by_tag: []const TagSchemeRule = &.{},
    allowed_schemes_applied_to_attributes: []const []const u8 = &DEFAULT_ALLOWED_SCHEMES_APPLIED_TO_ATTRIBUTES,
    allow_protocol_relative: bool = true,
    enforce_html_boundary: bool = false,
    parse_style_attributes: bool = true,
    preserve_escaped_attributes: bool = false,
    allow_vulnerable_tags: bool = false,
    xml_mode: bool = false,
    decode_entities: bool = true,
    non_text_tags: []const []const u8 = &DEFAULT_NON_TEXT_TAGS,
    allowed_classes: []const TagClassRule = &.{},
    allowed_styles: []const TagStyleRule = &.{},
    allowed_iframe_hostnames: []const []const u8 = &.{},
    allowed_iframe_domains: []const []const u8 = &.{},
    allow_iframe_relative_urls: bool = false,
    transform_tags: []const TagTransform = &.{},
    nesting_limit: usize? = null,
    exclusive_filter: ExclusiveFilterFn? = null,
    text_filter: TextFilterFn? = null,
}

pub fn defaultOptions(): SanitizeOptions {
    return SanitizeOptions{};
}

pub fn simpleTransform(from_tag: []const u8, to_tag: []const u8, add_attribs: []const StaticAttr, merge: bool): TagTransform {
    return TagTransform{
        .from_tag = from_tag,
        .to_tag = to_tag,
        .add_attribs = add_attribs,
        .merge_attribs = merge,
    };
}

pub fn listContains(list: []const []const u8, needle: []const u8): bool {
    for (i of 0..list.len) {
        if (std.mem.eql(u8, list[i], needle)) return true;
    }
    return false;
}

pub fn listContainsIgnoreCase(list: []const []const u8, needle: []const u8): bool {
    for (i of 0..list.len) {
        if (std.ascii.eqlIgnoreCase(list[i], needle)) return true;
    }
    return false;
}
