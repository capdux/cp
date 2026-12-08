// html-minifier-terser/src/tags.cp — HTML5 tag classification, boolean/URI/redundant/optional tag rules
const std = @import("std");
import { eqIgnoreCase, strEq, trim } from "cap:ascii";

pub struct AttrView {
    pub name: []const u8,
    pub value: ([]const u8)? = null,
}

fn inList(needle: []const u8, list: []const []const u8): bool {
    for (item of list) {
        if (eqIgnoreCase(needle, item)) return true;
    }
    return false;
}

pub fn isEmptyElement(tag: []const u8): bool {
    const empty_tags: [16][]const u8 = [
        "area", "base", "basefont", "br", "col", "embed", "frame", "hr",
        "img", "input", "isindex", "keygen", "link", "meta", "param", "source",
    ];
    if (inList(tag, &empty_tags)) return true;
    return eqIgnoreCase(tag, "track") || eqIgnoreCase(tag, "wbr");
}

pub fn isSpecialTag(tag: []const u8): bool {
    return eqIgnoreCase(tag, "script") || eqIgnoreCase(tag, "style");
}

pub fn isCloseSelfTag(tag: []const u8): bool {
    const tags: [11][]const u8 = [
        "colgroup", "dd", "dt", "li", "option", "p", "td", "tfoot", "th", "thead", "tr",
    ];
    return inList(tag, &tags);
}

pub fn isKeepWhitespaceTag(tag: []const u8): bool {
    return eqIgnoreCase(tag, "pre") || eqIgnoreCase(tag, "textarea") ||
        eqIgnoreCase(tag, "script") || eqIgnoreCase(tag, "style");
}

pub fn isInlineTag(tag: []const u8): bool {
    const tags: [34][]const u8 = [
        "a", "abbr", "acronym", "b", "bdi", "bdo", "big", "button", "cite", "code",
        "del", "dfn", "em", "font", "i", "ins", "kbd", "label", "mark", "math",
        "nobr", "object", "q", "rp", "rt", "rtc", "ruby", "s", "samp", "select",
        "small", "span", "strike", "strong",
    ];
    if (inList(tag, &tags)) return true;
    const more: [9][]const u8 = [
        "sub", "sup", "svg", "textarea", "time", "tt", "u", "var", "img",
    ];
    return inList(tag, &more);
}

pub fn canCollapseWhitespace(tag: []const u8): bool {
    return !isKeepWhitespaceTag(tag);
}

pub fn canTrimWhitespace(tag: []const u8): bool {
    if (isKeepWhitespaceTag(tag)) return false;
    return !eqIgnoreCase(tag, "a") && !eqIgnoreCase(tag, "span") &&
        !eqIgnoreCase(tag, "b") && !eqIgnoreCase(tag, "i") &&
        !eqIgnoreCase(tag, "em") && !eqIgnoreCase(tag, "strong") &&
        !eqIgnoreCase(tag, "code") && !eqIgnoreCase(tag, "small");
}

pub fn isBooleanAttribute(attr_name: []const u8): bool {
    const attrs: [32][]const u8 = [
        "allowfullscreen", "async", "autofocus", "autoplay", "checked", "compact",
        "controls", "declare", "default", "defaultchecked", "defaultmuted",
        "defaultselected", "defer", "disabled", "enabled", "formnovalidate",
        "hidden", "indeterminate", "inert", "ismap", "itemscope", "loop",
        "multiple", "muted", "nohref", "noresize", "noshade", "novalidate",
        "nowrap", "open", "pauseonexit", "readonly",
    ];
    if (inList(attr_name, &attrs)) return true;
    const more: [11][]const u8 = [
        "required", "reversed", "scoped", "seamless", "selected", "sortable",
        "truespeed", "typemustmatch", "visible", "nomodule", "playsinline",
    ];
    return inList(attr_name, &more);
}

pub fn isEventAttribute(attr_name: []const u8): bool {
    if (attr_name.len < 4) return false;
    if (!eqIgnoreCase(attr_name[0..2], "on")) return false;
    const events: [24][]const u8 = [
        "onclick", "ondblclick", "onmousedown", "onmouseup", "onmouseover",
        "onmousemove", "onmouseout", "onkeydown", "onkeypress", "onkeyup",
        "onload", "onunload", "onabort", "onerror", "onresize", "onscroll",
        "onselect", "onchange", "onsubmit", "onreset", "onfocus", "onblur",
        "oninput", "oninvalid",
    ];
    return inList(attr_name, &events);
}

pub fn isUriTypeAttribute(attr_name: []const u8, tag: []const u8): bool {
    if (eqIgnoreCase(attr_name, "href")) {
        return eqIgnoreCase(tag, "a") || eqIgnoreCase(tag, "area") ||
            eqIgnoreCase(tag, "link") || eqIgnoreCase(tag, "base");
    }
    if (eqIgnoreCase(attr_name, "src")) {
        return eqIgnoreCase(tag, "img") || eqIgnoreCase(tag, "script") ||
            eqIgnoreCase(tag, "iframe") || eqIgnoreCase(tag, "audio") ||
            eqIgnoreCase(tag, "video") || eqIgnoreCase(tag, "source") ||
            eqIgnoreCase(tag, "embed") || eqIgnoreCase(tag, "track") ||
            eqIgnoreCase(tag, "input");
    }
    if (eqIgnoreCase(attr_name, "action") && eqIgnoreCase(tag, "form")) return true;
    if (eqIgnoreCase(attr_name, "cite")) return eqIgnoreCase(tag, "blockquote") || eqIgnoreCase(tag, "q") || eqIgnoreCase(tag, "del") || eqIgnoreCase(tag, "ins");
    if (eqIgnoreCase(attr_name, "data") && eqIgnoreCase(tag, "object")) return true;
    if (eqIgnoreCase(attr_name, "poster") && eqIgnoreCase(tag, "video")) return true;
    return false;
}

pub fn isNumberTypeAttribute(attr_name: []const u8, tag: []const u8): bool {
    if (eqIgnoreCase(attr_name, "tabindex")) return true;
    if (eqIgnoreCase(attr_name, "colspan") || eqIgnoreCase(attr_name, "rowspan")) {
        return eqIgnoreCase(tag, "td") || eqIgnoreCase(tag, "th");
    }
    if (eqIgnoreCase(attr_name, "maxlength") || eqIgnoreCase(attr_name, "size")) {
        return eqIgnoreCase(tag, "input") || eqIgnoreCase(tag, "textarea");
    }
    if (eqIgnoreCase(attr_name, "cols") || eqIgnoreCase(attr_name, "rows")) {
        return eqIgnoreCase(tag, "textarea");
    }
    if (eqIgnoreCase(attr_name, "span")) {
        return eqIgnoreCase(tag, "col") || eqIgnoreCase(tag, "colgroup");
    }
    return false;
}

pub fn canRemoveAttributeQuotes(value: []const u8): bool {
    if (value.len == 0) return false;
    for (c of value) {
        if (c <= ' ' || c == '"' || c == '\'' || c == '`' || c == '=' || c == '<' || c == '>') {
            return false;
        }
    }
    return true;
}

pub fn isScriptTypeAttribute(value: []const u8): bool {
    const t = trim(value);
    if (t.len == 0) return true;
    const js_types: [8][]const u8 = [
        "text/javascript", "text/ecmascript", "text/jscript",
        "application/javascript", "application/x-javascript", "application/ecmascript",
        "text/javascript1.0", "text/javascript1.5",
    ];
    return inList(t, &js_types);
}

pub fn isStyleLinkTypeAttribute(value: []const u8): bool {
    return eqIgnoreCase(trim(value), "text/css");
}

pub fn hasAttrName(name: []const u8, attrs: []const AttrView): bool {
    for (a of attrs) {
        if (eqIgnoreCase(a.name, name)) return true;
    }
    return false;
}

pub fn getAttrValue(name: []const u8, attrs: []const AttrView): ([]const u8)? {
    for (a of attrs) {
        if (eqIgnoreCase(a.name, name)) return a.value;
    }
    return null;
}

pub fn isAttributeRedundant(tag: []const u8, attr_name: []const u8, attr_value: []const u8, attrs: []const AttrView): bool {
    const val = trim(attr_value);
    if (eqIgnoreCase(tag, "script") && eqIgnoreCase(attr_name, "language") && eqIgnoreCase(val, "javascript")) return true;
    if (eqIgnoreCase(tag, "script") && eqIgnoreCase(attr_name, "charset") && !hasAttrName("src", attrs)) return true;
    if (eqIgnoreCase(tag, "form") && eqIgnoreCase(attr_name, "method") && eqIgnoreCase(val, "get")) return true;
    if (eqIgnoreCase(tag, "form") && eqIgnoreCase(attr_name, "enctype") && eqIgnoreCase(val, "application/x-www-form-urlencoded")) return true;
    if (eqIgnoreCase(tag, "input") && eqIgnoreCase(attr_name, "type") && eqIgnoreCase(val, "text")) return true;
    if (eqIgnoreCase(tag, "a") && eqIgnoreCase(attr_name, "name")) {
        if (id_val := getAttrValue("id", attrs)) {
            if (strEq(id_val, val)) return true;
        }
    }
    if (eqIgnoreCase(tag, "area") && eqIgnoreCase(attr_name, "shape") && eqIgnoreCase(val, "rect")) return true;
    if (eqIgnoreCase(attr_name, "media") && eqIgnoreCase(val, "all")) {
        if (eqIgnoreCase(tag, "style") || eqIgnoreCase(tag, "link")) return true;
    }
    return false;
}

pub fn canDeleteEmptyAttribute(tag: []const u8, attr_name: []const u8, attr_value: []const u8): bool {
    if (trim(attr_value).len > 0) return false;
    if (eqIgnoreCase(attr_name, "class") || eqIgnoreCase(attr_name, "id") ||
        eqIgnoreCase(attr_name, "style") || eqIgnoreCase(attr_name, "title") ||
        eqIgnoreCase(attr_name, "lang") || eqIgnoreCase(attr_name, "dir")) {
        return true;
    }
    if (isEventAttribute(attr_name)) return true;
    if (eqIgnoreCase(tag, "input") && eqIgnoreCase(attr_name, "value")) return true;
    return false;
}

pub fn canRemoveElement(tag: []const u8, attrs: []const AttrView): bool {
    if (attrs.len > 0) return false;
    if (eqIgnoreCase(tag, "textarea") || eqIgnoreCase(tag, "script") || eqIgnoreCase(tag, "iframe")) return false;
    if (isEmptyElement(tag)) return false;
    return true;
}

pub fn isOptionalEndTag(tag: []const u8): bool {
    const tags: [14][]const u8 = [
        "html", "head", "body", "colgroup", "thead", "tbody", "tfoot",
        "tr", "td", "th", "li", "dt", "dd", "p",
    ];
    if (inList(tag, &tags)) return true;
    return eqIgnoreCase(tag, "option") || eqIgnoreCase(tag, "optgroup") ||
        eqIgnoreCase(tag, "rt") || eqIgnoreCase(tag, "rp");
}

pub fn canRemovePrecedingEndTag(optional_end_tag: []const u8, next_start_tag: []const u8): bool {
    if (eqIgnoreCase(optional_end_tag, "li")) return eqIgnoreCase(next_start_tag, "li");
    if (eqIgnoreCase(optional_end_tag, "dt") || eqIgnoreCase(optional_end_tag, "dd")) {
        return eqIgnoreCase(next_start_tag, "dt") || eqIgnoreCase(next_start_tag, "dd");
    }
    if (eqIgnoreCase(optional_end_tag, "p")) {
        const p_closers: [18][]const u8 = [
            "address", "article", "aside", "blockquote", "div", "dl", "fieldset",
            "footer", "form", "h1", "h2", "h3", "h4", "h5", "h6", "header", "hr", "main",
        ];
        if (inList(next_start_tag, &p_closers)) return true;
        return eqIgnoreCase(next_start_tag, "nav") || eqIgnoreCase(next_start_tag, "ol") ||
            eqIgnoreCase(next_start_tag, "p") || eqIgnoreCase(next_start_tag, "pre") ||
            eqIgnoreCase(next_start_tag, "section") || eqIgnoreCase(next_start_tag, "table") ||
            eqIgnoreCase(next_start_tag, "ul");
    }
    if (eqIgnoreCase(optional_end_tag, "option")) {
        return eqIgnoreCase(next_start_tag, "option") || eqIgnoreCase(next_start_tag, "optgroup");
    }
    if (eqIgnoreCase(optional_end_tag, "optgroup")) return eqIgnoreCase(next_start_tag, "optgroup");
    if (eqIgnoreCase(optional_end_tag, "tr")) return eqIgnoreCase(next_start_tag, "tr");
    if (eqIgnoreCase(optional_end_tag, "td") || eqIgnoreCase(optional_end_tag, "th")) {
        return eqIgnoreCase(next_start_tag, "td") || eqIgnoreCase(next_start_tag, "th");
    }
    if (eqIgnoreCase(optional_end_tag, "thead")) {
        return eqIgnoreCase(next_start_tag, "tbody") || eqIgnoreCase(next_start_tag, "tfoot");
    }
    if (eqIgnoreCase(optional_end_tag, "tbody")) {
        return eqIgnoreCase(next_start_tag, "tbody") || eqIgnoreCase(next_start_tag, "tfoot");
    }
    if (eqIgnoreCase(optional_end_tag, "head")) return eqIgnoreCase(next_start_tag, "body");
    return false;
}

pub fn canRemoveClosingTagAtParentEnd(optional_end_tag: []const u8, parent_end_tag: []const u8): bool {
    if (eqIgnoreCase(optional_end_tag, "html") || eqIgnoreCase(optional_end_tag, "body") || eqIgnoreCase(optional_end_tag, "head")) return true;
    if (eqIgnoreCase(optional_end_tag, "li") && (eqIgnoreCase(parent_end_tag, "ul") || eqIgnoreCase(parent_end_tag, "ol"))) return true;
    if ((eqIgnoreCase(optional_end_tag, "dt") || eqIgnoreCase(optional_end_tag, "dd")) && eqIgnoreCase(parent_end_tag, "dl")) return true;
    if (eqIgnoreCase(optional_end_tag, "option") && (eqIgnoreCase(parent_end_tag, "select") || eqIgnoreCase(parent_end_tag, "optgroup"))) return true;
    if (eqIgnoreCase(optional_end_tag, "tr") && (eqIgnoreCase(parent_end_tag, "table") || eqIgnoreCase(parent_end_tag, "tbody") || eqIgnoreCase(parent_end_tag, "thead") || eqIgnoreCase(parent_end_tag, "tfoot"))) return true;
    if ((eqIgnoreCase(optional_end_tag, "td") || eqIgnoreCase(optional_end_tag, "th")) && eqIgnoreCase(parent_end_tag, "tr")) return true;
    if (eqIgnoreCase(optional_end_tag, "p") && !eqIgnoreCase(parent_end_tag, "a")) return true;
    return false;
}
