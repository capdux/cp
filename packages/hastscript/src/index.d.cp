// Type definitions for CP

import { parseSelector } from "../../hast-util-parse-selector/src/index.cp";
import { findHtmlProp, PropInfo } from "../../property-information/src/index.cp";
import { parseSpaceTokens, parseCommaTokens } from "../../space-separated-tokens/src/index.cp";
import { toLower, eqIgnoreCase, strEq } from "cap:ascii";
export enum SchemaSpace {
    html,
    svg
}

export class Schema {
    space: SchemaSpace,
    default_tag_name: &[]u8,
    case_sensitive: &[]&[]u8,
}

export class StyleEntry {
    key: &[]u8,
    value: &[]u8,
}

export enum PropValueTag {
    null_val,
    boolean,
    number,
    str,
    list,
    style
}

export class PropValue {
    tag: PropValueTag,
    bool_val: bool,
    num_val: f64,
    str_val: &[]u8,
    owned_str: bool,
    list_val: []&[]u8,
    style_entries: &[]StyleEntry,
    fn fromNull(): PropValue;
    fn fromBool(v: bool): PropValue;
    fn fromNumber(v: f64): PropValue;
    fn fromStr(s: &[]u8): PropValue;
    fn fromOwnedStr(s: []u8): PropValue;
    fn fromList(items: []&[]u8): PropValue;
    fn fromStyle(entries: &[]StyleEntry): PropValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PropInput {
    key: &[]u8,
    value: PropValue,
}

export class PropertyEntry {
    key: &[]u8,
    value: PropValue,
}

export enum HastNodeType {
    root,
    element,
    text
}

export enum ChildTag {
    null_val,
    text,
    number,
    node
}

export class ChildInput {
    tag: ChildTag,
    text_val: &[]u8,
    num_val: f64,
    node_val: HastNode?,
    fn fromNull(): ChildInput;
    fn fromText(s: &[]u8): ChildInput;
    fn fromNumber(n: f64): ChildInput;
    fn fromNode(n: HastNode): ChildInput;
}

export class HastNode {
    node_type: HastNodeType,
    tag_name: &[]u8,
    owned_tag: bool,
    text_value: &[]u8,
    owned_text: bool,
    properties: std.ArrayList(PropertyEntry),
    children: std.ArrayList(HastNode),
    content: (&mut HastNode)?,
    alloc: std.mem.Allocator,
    fn initRoot(alloc: std.mem.Allocator): HastNode;
    fn initText(alloc: std.mem.Allocator, text: &[]u8, owned: bool): HastNode;
    fn initElement(alloc: std.mem.Allocator, tag: &[]u8, owned_tag: bool): HastNode;
    fn deinit(_: auto);
    fn getProperty(key: &[]u8): PropValue?;
    fn hasClass(cls: &[]u8): bool;
    fn setProperty(_: auto, key: &[]u8, val: PropValue): !void;
}

export fn serializeStyle(alloc: std.mem.Allocator, entries: &[]StyleEntry): ![]u8;
export fn adjustTagName(alloc: std.mem.Allocator, raw_tag: &[]u8, case_sensitive: &[]&[]u8): !struct { name: []const u8, owned: bool };
export fn parseF64Slice(raw: &[]u8): f64?;
export fn parsePrimitive(info: PropInfo, name: &[]u8, value: &[]u8): PropValue;
export fn parseTokensOwned(alloc: std.mem.Allocator, value: &[]u8, comma: bool): ![]&[]u8;
export fn mergeClassNames(alloc: std.mem.Allocator, existing: &[]&[]u8, added: &[]&[]u8): ![]&[]u8;
export fn findPropInfo(schema: Schema, key: &[]u8): PropInfo;
export fn addProperty(alloc: std.mem.Allocator, schema: Schema, node: &mut HastNode, key: &[]u8, value: PropValue): !void;
export fn addChild(alloc: std.mem.Allocator, children: &mut std.ArrayList(HastNode), child: ChildInput): !void;
export class HastFactory {
    schema: Schema,
    fn h(alloc: std.mem.Allocator, selector: (&[]u8)?, props: &[]PropInput, children_in: &[]ChildInput): !HastNode;
}

export class AutomaticRuntime {
    factory: HastFactory,
    fn jsx(alloc: std.mem.Allocator, tag_type: (&[]u8)?, props: &[]PropInput, children_in: &[]ChildInput): !HastNode;
    fn jsxs(alloc: std.mem.Allocator, tag_type: (&[]u8)?, props: &[]PropInput, children_in: &[]ChildInput): !HastNode;
    fn jsxDEV(alloc: std.mem.Allocator, tag_type: (&[]u8)?, props: &[]PropInput, children_in: &[]ChildInput): !HastNode;
}

export fn createH(schema: Schema): HastFactory;
export fn createAutomaticRuntime(factory: HastFactory): AutomaticRuntime;
export fn h(alloc: std.mem.Allocator, selector: (&[]u8)?, props: &[]PropInput, children_in: &[]ChildInput): !HastNode;
export fn s(alloc: std.mem.Allocator, selector: (&[]u8)?, props: &[]PropInput, children_in: &[]ChildInput): !HastNode;
