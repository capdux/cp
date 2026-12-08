// Implements OpenAPI Example Object types
// mirroring `crates.io/utoipa@6.0.0/src/openapi/example.rs`.

const std = @import("std");
import { JsonValue } from "cap:json";
import { JsonWriter, optStrEql, jsonValueEql } from "./extensions.cp";
import { Ref } from "./schema_types.cp";

/// OpenAPI Example Object describing possible request/response/parameter examples.
pub struct Example {
    /// Short description for the `Example`.
    pub summary: []const u8 = "",
    /// Long description for the `Example` (supports markdown syntax).
    pub description: []const u8 = "",
    /// Embedded literal example value (mutually exclusive with `external_value`).
    pub value: JsonValue? = null,
    /// Embedded example value in the same form as data validated by a schema (OpenAPI 3.2).
    pub data_value: JsonValue? = null,
    /// String representation of the example value after serialization (OpenAPI 3.2).
    pub serialized_value: ([]const u8)? = null,
    /// URI pointing to a literal example value (mutually exclusive with `value`).
    pub external_value: []const u8 = "",

    /// Construct a new empty `Example`.
    pub static fn new(): Example {
        return Example {};
    }

    /// Equality comparison against another `Example`.
    pub fn eql(other: Example): bool {
        if (!std.mem.eql(u8, _.summary, other.summary)) return false;
        if (!std.mem.eql(u8, _.description, other.description)) return false;
        if (!optStrEql(_.serialized_value, other.serialized_value)) return false;
        if (!std.mem.eql(u8, _.external_value, other.external_value)) return false;
        if (_.value == null and other.value != null) return false;
        if (_.value != null and other.value == null) return false;
        if (_.value != null and !jsonValueEql(_.value.?, other.value.?)) return false;
        if (_.data_value == null and other.data_value != null) return false;
        if (_.data_value != null and other.data_value == null) return false;
        if (_.data_value != null and !jsonValueEql(_.data_value.?, other.data_value.?)) return false;
        return true;
    }

    /// Write this `Example` into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeNonEmptyStringField(&first, "summary", _.summary);
        try w.writeNonEmptyStringField(&first, "description", _.description);
        try w.writeOptJsonValueField(&first, "value", _.value);
        try w.writeOptJsonValueField(&first, "dataValue", _.data_value);
        try w.writeOptStringField(&first, "serializedValue", _.serialized_value);
        try w.writeNonEmptyStringField(&first, "externalValue", _.external_value);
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

/// Fluent builder for constructing `Example`.
pub struct ExampleBuilder {
    pub inner: Example = .{},

    pub static fn new(): ExampleBuilder {
        return ExampleBuilder {};
    }

    pub fn summary(val: []const u8): ExampleBuilder {
        let next = ExampleBuilder { inner: _.inner };
        next.inner.summary = val;
        return next;
    }

    pub fn description(val: []const u8): ExampleBuilder {
        let next = ExampleBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    pub fn value(val: JsonValue?): ExampleBuilder {
        let next = ExampleBuilder { inner: _.inner };
        next.inner.value = val;
        return next;
    }

    pub fn dataValue(val: JsonValue?): ExampleBuilder {
        let next = ExampleBuilder { inner: _.inner };
        next.inner.data_value = val;
        return next;
    }

    pub fn serializedValue(val: ([]const u8)?): ExampleBuilder {
        let next = ExampleBuilder { inner: _.inner };
        next.inner.serialized_value = val;
        return next;
    }

    pub fn externalValue(val: []const u8): ExampleBuilder {
        let next = ExampleBuilder { inner: _.inner };
        next.inner.external_value = val;
        return next;
    }

    pub fn build(): Example {
        return _.inner;
    }

    pub fn toRefOr(): RefOrExample {
        return RefOrExample.fromExample(_.inner);
    }
}

/// Discriminant for `RefOrExample`.
pub enum RefOrExampleKind {
    Ref,
    T,
}

/// Either a `$ref` (`Ref`) or an inline `Example`.
pub struct RefOrExample {
    pub kind: RefOrExampleKind = RefOrExampleKind.T,
    pub ref_val: Ref = .{},
    pub example_val: Example = .{},

    pub static fn fromRef(r: Ref): RefOrExample {
        return RefOrExample { kind: RefOrExampleKind.Ref, ref_val: r };
    }

    pub static fn fromExample(e: Example): RefOrExample {
        return RefOrExample { kind: RefOrExampleKind.T, example_val: e };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == RefOrExampleKind.Ref) {
            _.ref_val.deinit(alloc);
        }
    }

    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Ref => try _.ref_val.writeJson(w),
            .T => try _.example_val.writeJson(w),
        }
    }
}
