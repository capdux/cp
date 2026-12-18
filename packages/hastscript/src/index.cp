// Source: npm/hastscript@9.0.3 (syntax-tree/hastscript, MIT) | Upstream LOC: 538 -> CP LOC: 555 (103.2%)
const std = @import("std");
import { parseSelector } from "../../hast-util-parse-selector/src/index.cp";
import { findHtmlProp, PropInfo } from "../../property-information/src/index.cp";
import { parseSpaceTokens, parseCommaTokens } from "../../space-separated-tokens/src/index.cp";
import { toLower, eqIgnoreCase, strEq } from "cap:ascii";

pub const SVG_CASE_SENSITIVE_TAG_NAMES: [39][]const u8 = [
    "altGlyph",
    "altGlyphDef",
    "altGlyphItem",
    "animateColor",
    "animateMotion",
    "animateTransform",
    "clipPath",
    "feBlend",
    "feColorMatrix",
    "feComponentTransfer",
    "feComposite",
    "feConvolveMatrix",
    "feDiffuseLighting",
    "feDisplacementMap",
    "feDistantLight",
    "feDropShadow",
    "feFlood",
    "feFuncA",
    "feFuncB",
    "feFuncG",
    "feFuncR",
    "feGaussianBlur",
    "feImage",
    "feMerge",
    "feMergeNode",
    "feMorphology",
    "feOffset",
    "fePointLight",
    "feSpecularLighting",
    "feSpotLight",
    "feTile",
    "feTurbulence",
    "foreignObject",
    "glyphRef",
    "linearGradient",
    "radialGradient",
    "solidColor",
    "textArea",
    "textPath",
];

pub enum SchemaSpace {
    html,
    svg,
}

pub struct Schema {
    pub space: SchemaSpace = .html,
    pub default_tag_name: []const u8 = "div",
    pub case_sensitive: []const []const u8 = &.{},
}

pub const HTML_SCHEMA: Schema = Schema {
    space: .html,
    default_tag_name: "div",
    case_sensitive: &.{},
};

pub const SVG_SCHEMA: Schema = Schema {
    space: .svg,
    default_tag_name: "g",
    case_sensitive: SVG_CASE_SENSITIVE_TAG_NAMES[0..],
};

pub struct StyleEntry {
    pub key: []const u8,
    pub value: []const u8,
}

pub enum PropValueTag {
    null_val,
    boolean,
    number,
    str,
    list,
    style,
}

pub struct PropValue {
    pub tag: PropValueTag = .null_val,
    pub bool_val: bool = false,
    pub num_val: f64 = 0.0,
    pub str_val: []const u8 = "",
    pub owned_str: bool = false,
    pub list_val: [][]const u8 = &.{},
    pub style_entries: []const StyleEntry = &.{},

    pub static fn fromNull(): PropValue {
        return PropValue { tag: .null_val };
    }

    pub static fn fromBool(v: bool): PropValue {
        return PropValue { tag: .boolean, bool_val: v };
    }

    pub static fn fromNumber(v: f64): PropValue {
        return PropValue { tag: .number, num_val: v };
    }

    pub static fn fromStr(s: []const u8): PropValue {
        return PropValue { tag: .str, str_val: s, owned_str: false };
    }

    pub static fn fromOwnedStr(s: []u8): PropValue {
        return PropValue { tag: .str, str_val: s, owned_str: true };
    }

    pub static fn fromList(items: [][]const u8): PropValue {
        return PropValue { tag: .list, list_val: items };
    }

    pub static fn fromStyle(entries: []const StyleEntry): PropValue {
        return PropValue { tag: .style, style_entries: entries };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tag == .str && _.owned_str) {
            alloc.free(_.str_val);
            _.owned_str = false;
            _.str_val = "";
        } else if (_.tag == .list && _.list_val.len > 0) {
            alloc.free(_.list_val);
            _.list_val = &.{};
        }
    }
}

pub struct PropInput {
    pub key: []const u8,
    pub value: PropValue,
}

pub struct PropertyEntry {
    pub key: []const u8,
    pub value: PropValue,
}

pub enum HastNodeType {
    root,
    element,
    text,
}

pub enum ChildTag {
    null_val,
    text,
    number,
    node,
}

pub struct ChildInput {
    pub tag: ChildTag = .null_val,
    pub text_val: []const u8 = "",
    pub num_val: f64 = 0.0,
    pub node_val: HastNode? = null,

    pub static fn fromNull(): ChildInput {
        return ChildInput { tag: .null_val };
    }

    pub static fn fromText(s: []const u8): ChildInput {
        return ChildInput { tag: .text, text_val: s };
    }

    pub static fn fromNumber(n: f64): ChildInput {
        return ChildInput { tag: .number, num_val: n };
    }

    pub static fn fromNode(n: HastNode): ChildInput {
        return ChildInput { tag: .node, node_val: n };
    }
}

pub struct HastNode {
    pub node_type: HastNodeType = .element,
    pub tag_name: []const u8 = "",
    pub owned_tag: bool = false,
    pub text_value: []const u8 = "",
    pub owned_text: bool = false,
    pub properties: std.ArrayList(PropertyEntry) = .empty,
    pub children: std.ArrayList(HastNode) = .empty,
    pub content: (*HastNode)? = null,
    pub alloc: std.mem.Allocator,

    pub static fn initRoot(alloc: std.mem.Allocator): HastNode {
        return HastNode {
            node_type: .root,
            alloc: alloc,
        };
    }

    pub static fn initText(alloc: std.mem.Allocator, text: []const u8, owned: bool): HastNode {
        return HastNode {
            node_type: .text,
            text_value: text,
            owned_text: owned,
            alloc: alloc,
        };
    }

    pub static fn initElement(alloc: std.mem.Allocator, tag: []const u8, owned_tag: bool): HastNode {
        return HastNode {
            node_type: .element,
            tag_name: tag,
            owned_tag: owned_tag,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        if (_.owned_tag && _.tag_name.len > 0) {
            _.alloc.free(_.tag_name);
            _.owned_tag = false;
            _.tag_name = "";
        }
        if (_.owned_text && _.text_value.len > 0) {
            _.alloc.free(_.text_value);
            _.owned_text = false;
            _.text_value = "";
        }
        for (i of 0.._.properties.items.len) {
            _.properties.items[i].value.deinit(_.alloc);
        }
        _.properties.deinit(_.alloc);
        for (i of 0.._.children.items.len) {
            _.children.items[i].deinit();
        }
        _.children.deinit(_.alloc);
        if (c := _.content) {
            let mut_c = c;
            mut_c.deinit();
            _.alloc.destroy(mut_c);
            _.content = null;
        }
    }

    pub fn getProperty(key: []const u8): PropValue? {
        for (i of 0.._.properties.items.len) {
            if (strEq(_.properties.items[i].key, key)) {
                return _.properties.items[i].value;
            }
        }
        return null;
    }

    pub fn hasClass(cls: []const u8): bool {
        if (prop := _.getProperty("className")) {
            if (prop.tag == .list) {
                for (i of 0..prop.list_val.len) {
                    if (strEq(prop.list_val[i], cls)) return true;
                }
            } else if (prop.tag == .str) {
                return strEq(prop.str_val, cls);
            }
        }
        return false;
    }

    pub fn setProperty(*_, key: []const u8, val: PropValue): void! {
        for (i of 0.._.properties.items.len) {
            if (strEq(_.properties.items[i].key, key)) {
                _.properties.items[i].value.deinit(_.alloc);
                _.properties.items[i].value = val;
                return;
            }
        }
        try _.properties.append(_.alloc, PropertyEntry { key: key, value: val });
    }
}

pub fn serializeStyle(alloc: std.mem.Allocator, entries: []const StyleEntry): []u8! {
    let buf: std.ArrayList(u8) = .empty;
    errdefer buf.deinit(alloc);
    for (i of 0..entries.len) {
        if (i > 0) try buf.appendSlice(alloc, "; ");
        try buf.appendSlice(alloc, entries[i].key);
        try buf.appendSlice(alloc, ": ");
        try buf.appendSlice(alloc, entries[i].value);
    }
    return buf.toOwnedSlice(alloc);
}

pub fn adjustTagName(alloc: std.mem.Allocator, raw_tag: []const u8, case_sensitive: []const []const u8): struct { name: []const u8, owned: bool }! {
    let lower = try alloc.dupe(u8, raw_tag);
    for (i of 0..lower.len) lower[i] = std.ascii.toLower(lower[i]);
    for (i of 0..case_sensitive.len) {
        if (eqIgnoreCase(lower, case_sensitive[i])) {
            alloc.free(lower);
            return .{ name: case_sensitive[i], owned: false };
        }
    }
    return .{ name: lower, owned: true };
}

fn parseF64Slice(raw: []const u8): f64? {
    if (raw.len == 0) return null;
    const val = std.fmt.parseFloat(f64, raw) catch return null;
    if (std.math.isNan(val)) return null;
    return val;
}

pub fn parsePrimitive(info: PropInfo, name: []const u8, value: []const u8): PropValue {
    if (info.is_numeric) {
        if (num := parseF64Slice(value)) {
            return PropValue.fromNumber(num);
        }
    }
    if (info.is_boolean && (value.len == 0 || eqIgnoreCase(value, name) || eqIgnoreCase(value, info.attribute))) {
        return PropValue.fromBool(true);
    }
    return PropValue.fromStr(value);
}

fn parseTokensOwned(alloc: std.mem.Allocator, value: []const u8, comma: bool): [][]const u8! {
    let tmp: [64]string = undefined;
    const count = if (comma) parseCommaTokens(value, tmp[0..]) else parseSpaceTokens(value, tmp[0..]);
    let out = try alloc.alloc([]const u8, count);
    for (i of 0..count) out[i] = tmp[i];
    return out;
}

fn mergeClassNames(alloc: std.mem.Allocator, existing: []const []const u8, added: []const []const u8): [][]const u8! {
    let out = try alloc.alloc([]const u8, existing.len + added.len);
    for (i of 0..existing.len) out[i] = existing[i];
    for (i of 0..added.len) out[existing.len + i] = added[i];
    return out;
}

fn findPropInfo(schema: Schema, key: []const u8): PropInfo {
    if (schema.space == .html) {
        return findHtmlProp(key);
    }
    // SVG common properties fallback
    if (eqIgnoreCase(key, "class") || eqIgnoreCase(key, "className")) {
        return PropInfo {
            property: "className",
            attribute: "class",
            is_boolean: false,
            is_space_separated: true,
            is_comma_separated: false,
            is_numeric: false,
            found: true,
        };
    }
    if (eqIgnoreCase(key, "viewBox")) {
        return PropInfo {
            property: "viewBox",
            attribute: "viewBox",
            is_boolean: false,
            is_space_separated: false,
            is_comma_separated: false,
            is_numeric: false,
            found: true,
        };
    }
    return findHtmlProp(key);
}

pub fn addProperty(alloc: std.mem.Allocator, schema: Schema, node: *HastNode, key: []const u8, value: PropValue): void! {
    if (value.tag == .null_val) return;
    const info = findPropInfo(schema, key);
    let result = PropValue.fromNull();

    if (value.tag == .number) {
        if (std.math.isNan(value.num_val)) return;
        result = PropValue.fromNumber(value.num_val);
    } else if (value.tag == .boolean) {
        result = PropValue.fromBool(value.bool_val);
    } else if (value.tag == .str) {
        if (info.is_space_separated) {
            const toks = try parseTokensOwned(alloc, value.str_val, false);
            result = PropValue.fromList(toks);
        } else if (info.is_comma_separated) {
            const toks = try parseTokensOwned(alloc, value.str_val, true);
            result = PropValue.fromList(toks);
        } else {
            result = parsePrimitive(info, info.property, value.str_val);
        }
    } else if (value.tag == .list) {
        let dup = try alloc.alloc([]const u8, value.list_val.len);
        for (i of 0..value.list_val.len) dup[i] = value.list_val[i];
        result = PropValue.fromList(dup);
    } else if (value.tag == .style) {
        if (strEq(info.property, "style")) {
            const css = try serializeStyle(alloc, value.style_entries);
            result = PropValue.fromOwnedStr(css);
        } else {
            result = PropValue.fromStr("");
        }
    }

    // Merge className with classes already parsed from the selector.
    if (strEq(info.property, "className")) {
        if (existing := node.getProperty("className")) {
            if (existing.tag == .list) {
                if (result.tag == .list) {
                    const merged = try mergeClassNames(alloc, existing.list_val, result.list_val);
                    result.deinit(alloc);
                    result = PropValue.fromList(merged);
                } else if (result.tag == .str) {
                    const single: [1][]const u8 = [result.str_val];
                    const merged = try mergeClassNames(alloc, existing.list_val, single[0..]);
                    result.deinit(alloc);
                    result = PropValue.fromList(merged);
                }
            }
        }
    }

    try node.setProperty(info.property, result);
}

pub fn addChild(alloc: std.mem.Allocator, children: *std.ArrayList(HastNode), child: ChildInput): void! {
    if (child.tag == .null_val) {
        return;
    } else if (child.tag == .text) {
        try children.append(alloc, HastNode.initText(alloc, child.text_val, false));
    } else if (child.tag == .number) {
        const num_str = try std.fmt.allocPrint(alloc, "{d}", .{child.num_val});
        try children.append(alloc, HastNode.initText(alloc, num_str, true));
    } else if (child.tag == .node) {
        if (n := child.node_val) {
            if (n.node_type == .root) {
                let mut_n = n;
                for (i of 0..mut_n.children.items.len) {
                    try children.append(alloc, mut_n.children.items[i]);
                }
                mut_n.children.clearRetainingCapacity();
                mut_n.deinit();
            } else {
                try children.append(alloc, n);
            }
        }
    }
}

pub struct HastFactory {
    pub schema: Schema,

    pub fn h(
        alloc: std.mem.Allocator,
        selector: ([]const u8)?,
        props: []const PropInput,
        children_in: []const ChildInput,
    ): HastNode! {
        let node: HastNode = undefined;
        if (sel := selector) {
            let parsed = try parseSelector(alloc, sel, _.schema.default_tag_name);
            defer parsed.deinit();
            const adj = try adjustTagName(alloc, parsed.tag_name, _.schema.case_sensitive);
            node = HastNode.initElement(alloc, adj.name, adj.owned);
            errdefer node.deinit();

            if (id_val := parsed.properties.id) {
                try node.setProperty("id", PropValue.fromStr(id_val));
            }
            if (parsed.properties.class_name.len > 0) {
                let cls_dup = try alloc.alloc([]const u8, parsed.properties.class_name.len);
                for (i of 0..parsed.properties.class_name.len) cls_dup[i] = parsed.properties.class_name[i];
                try node.setProperty("className", PropValue.fromList(cls_dup));
            }
            for (i of 0..props.len) {
                try addProperty(alloc, _.schema, &node, props[i].key, props[i].value);
            }
        } else {
            node = HastNode.initRoot(alloc);
            errdefer node.deinit();
        }

        for (i of 0..children_in.len) {
            try addChild(alloc, &node.children, children_in[i]);
        }

        if (node.node_type == .element && strEq(node.tag_name, "template") && _.schema.space == .html) {
            let content_ptr = try alloc.create(HastNode);
            content_ptr.* = HastNode.initRoot(alloc);
            content_ptr.children = node.children;
            node.children = .empty;
            node.content = content_ptr;
        }

        return node;
    }
}

pub struct AutomaticRuntime {
    pub factory: HastFactory,

    pub fn jsx(
        alloc: std.mem.Allocator,
        tag_type: ([]const u8)?,
        props: []const PropInput,
        children_in: []const ChildInput,
    ): HastNode! {
        if (tag_type == null) {
            const empty_props: [0]PropInput = [];
            return _.factory.h(alloc, null, empty_props[0..], children_in);
        }
        return _.factory.h(alloc, tag_type, props, children_in);
    }

    pub fn jsxs(
        alloc: std.mem.Allocator,
        tag_type: ([]const u8)?,
        props: []const PropInput,
        children_in: []const ChildInput,
    ): HastNode! {
        return _.jsx(alloc, tag_type, props, children_in);
    }

    pub fn jsxDEV(
        alloc: std.mem.Allocator,
        tag_type: ([]const u8)?,
        props: []const PropInput,
        children_in: []const ChildInput,
    ): HastNode! {
        return _.jsx(alloc, tag_type, props, children_in);
    }
}

pub fn createH(schema: Schema): HastFactory {
    return HastFactory { schema: schema };
}

pub fn createAutomaticRuntime(factory: HastFactory): AutomaticRuntime {
    return AutomaticRuntime { factory: factory };
}

pub fn h(
    alloc: std.mem.Allocator,
    selector: ([]const u8)?,
    props: []const PropInput,
    children_in: []const ChildInput,
): HastNode! {
    const factory = createH(HTML_SCHEMA);
    return factory.h(alloc, selector, props, children_in);
}

pub fn s(
    alloc: std.mem.Allocator,
    selector: ([]const u8)?,
    props: []const PropInput,
    children_in: []const ChildInput,
): HastNode! {
    const factory = createH(SVG_SCHEMA);
    return factory.h(alloc, selector, props, children_in);
}
