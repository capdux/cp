// Fluent XMLBuilder implementation matching xmlbuilder2 `XMLBuilderImpl.js` & `BuilderFunctions.js`.

const std = @import("std");
import {
    XmlBuilderError,
    BuilderOptions,
    WriterOptions,
    SerializeFormat,
    validateBuilderOptions,
    trimSpaces,
} from "./constants.cp";
import { XmlDom, DomNode, NodeId, NodeKind, NULL_NODE } from "./dom.cp";
import { XMLReader } from "./xml_reader.cp";
import { ObjValue, ObjectReader, JSONReader, YAMLReader } from "./json_yaml_reader.cp";
import { XMLWriter, CanonicalXmlWriter } from "./xml_writer.cp";
import { ObjectWriter, MapWriter, XmlMap } from "./object_writer.cp";
import { JSONWriter, YAMLWriter } from "./json_yaml_writer.cp";

pub type NodePredicateFn = fn (dom: *const XmlDom, node_id: NodeId) bool;
pub type NodeVisitorFn = fn (dom: *const XmlDom, node_id: NodeId, index: usize, level: usize) void;

/// Fluent, chainable XML/JSON/YAML tree builder matching `xmlbuilder2`'s `XMLBuilder`.
pub struct XMLBuilder {
    dom: XmlDom,
    current: NodeId = 0,

    pub static fn create(alloc: std.mem.Allocator, opts: BuilderOptions): XMLBuilder ! XmlBuilderError {
        try validateBuilderOptions(opts);
        const dom = try XmlDom.init(alloc, false, opts);
        return XMLBuilder{ .dom = dom, .current = dom.root_id };
    }

    pub static fn createFromXml(alloc: std.mem.Allocator, xml: []const u8, opts: BuilderOptions): XMLBuilder ! XmlBuilderError {
        let b = try XMLBuilder.create(alloc, opts);
        errdefer b.deinit();
        try XMLReader.parseInto(&b.dom, b.dom.root_id, xml);
        if (root_elem := b.dom.documentElement()) b.current = root_elem;
        return b;
    }

    pub static fn createFromJson(alloc: std.mem.Allocator, json_str: []const u8, opts: BuilderOptions): XMLBuilder ! XmlBuilderError {
        let b = try XMLBuilder.create(alloc, opts);
        errdefer b.deinit();
        try JSONReader.parseInto(&b.dom, b.dom.root_id, json_str);
        if (root_elem := b.dom.documentElement()) b.current = root_elem;
        return b;
    }

    pub static fn createFromYaml(alloc: std.mem.Allocator, yaml_str: []const u8, opts: BuilderOptions): XMLBuilder ! XmlBuilderError {
        let b = try XMLBuilder.create(alloc, opts);
        errdefer b.deinit();
        try YAMLReader.parseInto(&b.dom, b.dom.root_id, yaml_str);
        if (root_elem := b.dom.documentElement()) b.current = root_elem;
        return b;
    }

    pub static fn createFromObject(alloc: std.mem.Allocator, obj: *const ObjValue, opts: BuilderOptions): XMLBuilder ! XmlBuilderError {
        let b = try XMLBuilder.create(alloc, opts);
        errdefer b.deinit();
        try ObjectReader.readInto(&b.dom, b.dom.root_id, obj);
        if (root_elem := b.dom.documentElement()) b.current = root_elem;
        return b;
    }

    pub static fn fragment(alloc: std.mem.Allocator, opts: BuilderOptions): XMLBuilder ! XmlBuilderError {
        try validateBuilderOptions(opts);
        const dom = try XmlDom.init(alloc, true, opts);
        return XMLBuilder{ .dom = dom, .current = dom.root_id };
    }

    pub static fn fragmentFromXml(alloc: std.mem.Allocator, xml: []const u8, opts: BuilderOptions): XMLBuilder ! XmlBuilderError {
        let b = try XMLBuilder.fragment(alloc, opts);
        errdefer b.deinit();
        try XMLReader.parseInto(&b.dom, b.dom.root_id, xml);
        return b;
    }

    pub fn deinit(*_) {
        _.dom.deinit();
    }

    // --- Creation & Mutation (chainable) ---

    pub fn ele(*_, name: []const u8): (*XMLBuilder) ! XmlBuilderError {
        const id = try _.dom.createElement(_.current, name, null);
        _.current = id;
        return _;
    }

    pub fn eleNS(*_, ns_uri: []const u8, name: []const u8): (*XMLBuilder) ! XmlBuilderError {
        const id = try _.dom.createElement(_.current, name, ns_uri);
        _.current = id;
        return _;
    }

    pub fn att(*_, name: []const u8, value: []const u8): (*XMLBuilder) ! XmlBuilderError {
        try _.dom.setAttribute(_.current, name, value, "");
        return _;
    }

    pub fn attNS(*_, ns_uri: []const u8, name: []const u8, value: []const u8): (*XMLBuilder) ! XmlBuilderError {
        try _.dom.setAttribute(_.current, name, value, ns_uri);
        return _;
    }

    pub fn removeAtt(*_, name: []const u8): *XMLBuilder {
        * = _.dom.removeAttribute(_.current, name);
        return _;
    }

    pub fn txt(*_, content: []const u8): (*XMLBuilder) ! XmlBuilderError {
        * = try _.dom.createText(_.current, content);
        return _;
    }

    pub fn dat(*_, content: []const u8): (*XMLBuilder) ! XmlBuilderError {
        * = try _.dom.createCData(_.current, content);
        return _;
    }

    pub fn com(*_, content: []const u8): (*XMLBuilder) ! XmlBuilderError {
        * = try _.dom.createComment(_.current, content);
        return _;
    }

    pub fn ins(*_, target: []const u8, content: []const u8): (*XMLBuilder) ! XmlBuilderError {
        * = try _.dom.createPI(_.current, target, content);
        return _;
    }

    pub fn dec(*_, version: []const u8, encoding: ([]const u8)?, standalone: bool?): (*XMLBuilder) ! XmlBuilderError {
        try _.dom.setDeclaration(version, encoding, standalone);
        return _;
    }

    pub fn dtd(*_, name: []const u8, pub_id: []const u8, sys_id: []const u8): (*XMLBuilder) ! XmlBuilderError {
        * = try _.dom.createDocType(name, pub_id, sys_id);
        return _;
    }

    pub fn importDoc(*_, other: *const XMLBuilder): (*XMLBuilder) ! XmlBuilderError {
        * = try _.dom.importSubtree(&other.dom, other.current, _.current);
        return _;
    }

    pub fn remove(*_): *XMLBuilder {
        const cur = _.dom.getNode(_.current);
        if (cur.parent != NULL_NODE) {
            const p = cur.parent;
            * = _.dom.removeChild(p, _.current);
            _.current = p;
        }
        return _;
    }

    // --- Navigation (chainable) ---

    pub fn up(*_): *XMLBuilder {
        const cur = _.dom.getNode(_.current);
        if (cur.parent != NULL_NODE) _.current = cur.parent;
        return _;
    }

    pub fn doc(*_): *XMLBuilder {
        _.current = _.dom.root_id;
        return _;
    }

    pub fn root(*_): *XMLBuilder {
        if (re := _.dom.documentElement()) {
            _.current = re;
        } else {
            _.current = _.dom.root_id;
        }
        return _;
    }

    pub fn first(*_): *XMLBuilder {
        if (fc := _.dom.firstChild(_.current)) _.current = fc;
        return _;
    }

    pub fn last(*_): *XMLBuilder {
        if (lc := _.dom.lastChild(_.current)) _.current = lc;
        return _;
    }

    pub fn prev(*_): *XMLBuilder {
        if (ps := _.dom.prevSibling(_.current)) _.current = ps;
        return _;
    }

    pub fn next(*_): *XMLBuilder {
        if (ns := _.dom.nextSibling(_.current)) _.current = ns;
        return _;
    }

    pub fn currentNode(): *const DomNode {
        return _.dom.getNode(_.current);
    }

    pub fn currentId(): NodeId {
        return _.current;
    }

    // --- Traversal & Querying ---

    pub fn find(*_, pred: NodePredicateFn, recursive: bool): NodeId? {
        return findRec(&_.dom, _.current, pred, recursive);
    }

    pub fn filter(*_, alloc: std.mem.Allocator, pred: NodePredicateFn, recursive: bool): ([]NodeId) ! XmlBuilderError {
        let out = std.ArrayList(NodeId).empty;
        errdefer out.deinit(alloc);
        try filterRec(alloc, &_.dom, _.current, pred, recursive, &out);
        return out.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
    }

    pub fn each(*_, visitor: NodeVisitorFn, recursive: bool) {
        eachRec(&_.dom, _.current, visitor, recursive, 0);
    }

    pub fn toArray(alloc: std.mem.Allocator): ([]NodeId) ! XmlBuilderError {
        const cur = _.dom.getNode(_.current);
        return unsafe { alloc.dupe(NodeId, cur.children.items) } catch return XmlBuilderError.OutOfMemory;
    }

    // --- Serialization & Conversion ---

    pub fn end(*_, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        if (opts.format == SerializeFormat.Json) {
            return JSONWriter.serialize(_.dom.alloc, &_.dom, opts);
        }
        if (opts.format == SerializeFormat.Yaml) {
            return YAMLWriter.serialize(_.dom.alloc, &_.dom, opts);
        }
        return XMLWriter.serialize(_.dom.alloc, &_.dom, opts);
    }

    pub fn toString(*_, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        return XMLWriter.serializeNode(_.dom.alloc, &_.dom, _.current, opts);
    }

    pub fn toCanonicalXml(*_, with_comments: bool): ([]u8) ! XmlBuilderError {
        return CanonicalXmlWriter.serialize(_.dom.alloc, &_.dom, with_comments);
    }

    pub fn toObject(*_, opts: WriterOptions): ObjValue ! XmlBuilderError {
        return ObjectWriter.serialize(_.dom.alloc, &_.dom, opts);
    }

    pub fn toMap(*_, opts: WriterOptions): XmlMap ! XmlBuilderError {
        return MapWriter.serialize(_.dom.alloc, &_.dom, opts);
    }

    pub fn toJson(*_, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        return JSONWriter.serialize(_.dom.alloc, &_.dom, opts);
    }

    pub fn toYaml(*_, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        return YAMLWriter.serialize(_.dom.alloc, &_.dom, opts);
    }

    pub fn nodeCount(): usize {
        return _.dom.nodeCount();
    }
}

fn findRec(dom: *const XmlDom, parent_id: NodeId, pred: NodePredicateFn, recursive: bool): NodeId? {
    const p = dom.getNode(parent_id);
    let i: usize = 0;
    while (i < p.children.items.len) {
        const cid = p.children.items[i];
        if (pred(dom, cid)) return cid;
        if (recursive) {
            if (found := findRec(dom, cid, pred, true)) return found;
        }
        i += 1;
    }
    return null;
}

fn filterRec(
    alloc: std.mem.Allocator,
    dom: *const XmlDom,
    parent_id: NodeId,
    pred: NodePredicateFn,
    recursive: bool,
    out: *std.ArrayList(NodeId),
): void ! XmlBuilderError {
    const p = dom.getNode(parent_id);
    let i: usize = 0;
    while (i < p.children.items.len) {
        const cid = p.children.items[i];
        if (pred(dom, cid)) out.append(alloc, cid) catch return XmlBuilderError.OutOfMemory;
        if (recursive) try filterRec(alloc, dom, cid, pred, true, out);
        i += 1;
    }
}

fn eachRec(dom: *const XmlDom, parent_id: NodeId, visitor: NodeVisitorFn, recursive: bool, level: usize) {
    const p = dom.getNode(parent_id);
    let i: usize = 0;
    while (i < p.children.items.len) {
        const cid = p.children.items[i];
        visitor(dom, cid, i, level);
        if (recursive) eachRec(dom, cid, visitor, true, level + 1);
        i += 1;
    }
}

/// Top-level `create()` helper matching `xmlbuilder2.create()`.
pub fn create(alloc: std.mem.Allocator, opts: BuilderOptions): XMLBuilder ! XmlBuilderError {
    return XMLBuilder.create(alloc, opts);
}

/// Top-level `fragment()` helper matching `xmlbuilder2.fragment()`.
pub fn fragment(alloc: std.mem.Allocator, opts: BuilderOptions): XMLBuilder ! XmlBuilderError {
    return XMLBuilder.fragment(alloc, opts);
}

/// Top-level `convert()` helper converting XML/JSON/YAML input string directly into target format.
pub fn convert(
    alloc: std.mem.Allocator,
    input: []const u8,
    builder_opts: BuilderOptions,
    writer_opts: WriterOptions,
): ([]u8) ! XmlBuilderError {
    const trimmed = trimSpaces(input);
    let b: XMLBuilder = undefined;
    if (trimmed.len > 0 and trimmed[0] == '<') {
        b = try XMLBuilder.createFromXml(alloc, input, builder_opts);
    } else if (trimmed.len > 0 and (trimmed[0] == '{' or trimmed[0] == '[')) {
        b = try XMLBuilder.createFromJson(alloc, input, builder_opts);
    } else {
        b = try XMLBuilder.createFromYaml(alloc, input, builder_opts);
    }
    defer b.deinit();
    return b.end(writer_opts);
}
