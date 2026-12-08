// Implements OpenAPI Xml Object types
// mirroring `crates.io/utoipa@6.0.0/src/openapi/xml.rs`.

const std = @import("std");
import { JsonWriter, optStrEql } from "./extensions.cp";

/// OpenAPI Xml Object used to modify XML output format of a specific Schema Object.
pub struct Xml {
    /// Replaces the name of the attribute or type used in schema property.
    pub name: ([]const u8)? = null,
    /// Valid URI definition of namespace used in XML.
    pub namespace: ([]const u8)? = null,
    /// Prefix for XML element `name`.
    pub prefix: ([]const u8)? = null,
    /// XML node type for this schema (OpenAPI 3.2).
    pub node_type: ([]const u8)? = null,
    /// Decides whether this property translates to an XML attribute instead of an element.
    pub attribute: bool? = null,
    /// Signifies whether an array is wrapped (`<pets><pet/></pets>`) or unwrapped (`<pet/>`).
    pub wrapped: bool? = null,

    /// Construct a new empty `Xml` object.
    pub static fn new(): Xml {
        return Xml {};
    }

    /// Equality comparison against another `Xml`.
    pub fn eql(other: Xml): bool {
        return optStrEql(_.name, other.name) and
            optStrEql(_.namespace, other.namespace) and
            optStrEql(_.prefix, other.prefix) and
            optStrEql(_.node_type, other.node_type) and
            _.attribute == other.attribute and
            _.wrapped == other.wrapped;
    }

    /// Write this `Xml` object into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeOptStringField(&first, "name", _.name);
        try w.writeOptStringField(&first, "namespace", _.namespace);
        try w.writeOptStringField(&first, "prefix", _.prefix);
        try w.writeOptStringField(&first, "nodeType", _.node_type);
        try w.writeOptBoolField(&first, "attribute", _.attribute);
        try w.writeOptBoolField(&first, "wrapped", _.wrapped);
        try w.endObject(!first);
    }

    /// Serialize to compact JSON.
    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    /// Serialize to pretty-printed JSON.
    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

/// Builder for constructing `Xml`.
pub struct XmlBuilder {
    pub inner: Xml = .{},

    /// Construct a new `XmlBuilder`.
    pub static fn new(): XmlBuilder {
        return XmlBuilder {};
    }

    /// Set `Xml.name`.
    pub fn name(val: ([]const u8)?): XmlBuilder {
        let next = XmlBuilder { inner: _.inner };
        next.inner.name = val;
        return next;
    }

    /// Set `Xml.namespace`.
    pub fn namespace(val: ([]const u8)?): XmlBuilder {
        let next = XmlBuilder { inner: _.inner };
        next.inner.namespace = val;
        return next;
    }

    /// Set `Xml.prefix`.
    pub fn prefix(val: ([]const u8)?): XmlBuilder {
        let next = XmlBuilder { inner: _.inner };
        next.inner.prefix = val;
        return next;
    }

    /// Set `Xml.node_type`.
    pub fn nodeType(val: ([]const u8)?): XmlBuilder {
        let next = XmlBuilder { inner: _.inner };
        next.inner.node_type = val;
        return next;
    }

    /// Set `Xml.attribute`.
    pub fn attribute(val: bool?): XmlBuilder {
        let next = XmlBuilder { inner: _.inner };
        next.inner.attribute = val;
        return next;
    }

    /// Set `Xml.wrapped`.
    pub fn wrapped(val: bool?): XmlBuilder {
        let next = XmlBuilder { inner: _.inner };
        next.inner.wrapped = val;
        return next;
    }

    /// Build and return the `Xml` object.
    pub fn build(): Xml {
        return _.inner;
    }
}
