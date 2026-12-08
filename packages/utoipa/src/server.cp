// Implements OpenAPI Server Object and Server Variable Object types
// mirroring `crates.io/utoipa@6.0.0/src/openapi/server.rs`.

const std = @import("std");
import { Extensions, JsonWriter, optStrEql, optExtensionsEql } from "./extensions.cp";

// ============================================================================
// ServerVariable & ServerVariableBuilder
// ============================================================================

/// OpenAPI Server Variable Object used to substitute `{variable}` placeholders in `Server.url`.
pub struct ServerVariable {
    /// Default value used to substitute parameter if no other value is provided.
    pub default_value: []const u8 = "",
    /// Optional description describing the variable of substitution (supports markdown).
    pub description: ([]const u8)? = null,
    /// Optional enumeration of allowed substitution values (`default_value` must be one of them).
    pub enum_values: std.ArrayListUnmanaged([]const u8) = .empty,
    /// Whether `enum_values` was explicitly set.
    pub has_enum_values: bool = false,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new `ServerVariable` with default value.
    pub static fn new(default_val: []const u8): ServerVariable {
        return ServerVariable {
            default_value: default_val,
        };
    }

    /// Construct an empty default `ServerVariable`.
    pub static fn defaultValue(): ServerVariable {
        return ServerVariable {};
    }

    /// Release any owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.enum_values.deinit(alloc);
        if (_.extensions != null) {
            _.extensions.?.deinit(alloc);
        }
        _.extensions = null;
    }

    /// Equality comparison against another `ServerVariable`.
    pub fn eql(other: ServerVariable): bool {
        if (!std.mem.eql(u8, _.default_value, other.default_value)) return false;
        if (!optStrEql(_.description, other.description)) return false;
        if (_.has_enum_values != other.has_enum_values) return false;
        if (_.has_enum_values) {
            if (_.enum_values.items.len != other.enum_values.items.len) return false;
            let i: usize = 0;
            while (i < _.enum_values.items.len) {
                if (!std.mem.eql(u8, _.enum_values.items[i], other.enum_values.items[i])) return false;
                i += 1;
            }
        }
        return optExtensionsEql(_.extensions, other.extensions);
    }

    /// Write this `ServerVariable` into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "default");
        try w.writeString(_.default_value);
        try w.writeOptStringField(&first, "description", _.description);
        if (_.has_enum_values) {
            try w.writeFieldKey(&first, "enum");
            try w.writeStringSlice(_.enum_values.items);
        }
        if (ext := _.extensions) {
            try ext.writeFlattenedJson(w, &first);
        }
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

/// Builder for constructing `ServerVariable`.
pub struct ServerVariableBuilder {
    pub inner: ServerVariable = .{},

    /// Construct a new `ServerVariableBuilder`.
    pub static fn new(): ServerVariableBuilder {
        return ServerVariableBuilder {};
    }

    /// Set default value for substitution.
    pub fn defaultValue(val: []const u8): ServerVariableBuilder {
        let next = ServerVariableBuilder { inner: _.inner };
        next.inner.default_value = val;
        return next;
    }

    /// Set description of substituted parameter.
    pub fn description(desc: ([]const u8)?): ServerVariableBuilder {
        let next = ServerVariableBuilder { inner: _.inner };
        next.inner.description = desc;
        return next;
    }

    /// Set possible enum values used to substitute the parameter.
    pub fn enumValues(alloc: std.mem.Allocator, values: ([]const []const u8)?): !ServerVariableBuilder {
        let next = ServerVariableBuilder { inner: _.inner };
        next.inner.enum_values.clearRetainingCapacity();
        if (vals := values) {
            next.inner.has_enum_values = true;
            for (v of vals) {
                try next.inner.enum_values.append(alloc, v);
            }
        } else {
            next.inner.has_enum_values = false;
        }
        return next;
    }

    /// Append a single enum value.
    pub fn addEnumValue(alloc: std.mem.Allocator, val: []const u8): !ServerVariableBuilder {
        let next = ServerVariableBuilder { inner: _.inner };
        next.inner.has_enum_values = true;
        try next.inner.enum_values.append(alloc, val);
        return next;
    }

    /// Set OpenAPI extensions (`x-something`).
    pub fn extensions(ext: Extensions?): ServerVariableBuilder {
        let next = ServerVariableBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    /// Build and return the `ServerVariable`.
    pub fn build(): ServerVariable {
        return _.inner;
    }
}

// ============================================================================
// Server & ServerBuilder
// ============================================================================

/// Named server variable entry inside `Server.variables`.
pub struct ServerVariableEntry {
    pub name: []const u8 = "",
    pub variable: ServerVariable = .{},
}

/// Represents a target OpenAPI Server object.
pub struct Server {
    /// Target URL of the server (absolute URL or relative path, supports `{variable}` templates).
    pub url: []const u8 = "",
    /// Optional description of the target server URL (supports markdown syntax).
    pub description: ([]const u8)? = null,
    /// Optional name for the server (OpenAPI 3.2).
    pub name: ([]const u8)? = null,
    /// Optional map of variable name to `ServerVariable` used in `url`.
    pub variables: std.ArrayListUnmanaged(ServerVariableEntry) = .empty,
    /// Whether `variables` map is present.
    pub has_variables: bool = false,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new `Server` with the given URL.
    pub static fn new(url: []const u8): Server {
        return Server {
            url: url,
        };
    }

    /// Construct an empty default `Server`.
    pub static fn defaultValue(): Server {
        return Server {};
    }

    /// Release all owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.variables.items.len) {
            _.variables.items[i].variable.deinit(alloc);
            i += 1;
        }
        _.variables.deinit(alloc);
        if (_.extensions != null) {
            _.extensions.?.deinit(alloc);
        }
        _.extensions = null;
    }

    /// Look up a server variable by name.
    pub fn getVariable(var_name: []const u8): ServerVariable? {
        for (entry of _.variables.items) {
            if (std.mem.eql(u8, entry.name, var_name)) return entry.variable;
        }
        return null;
    }

    /// Insert or replace a server variable.
    pub fn setVariable(*_, alloc: std.mem.Allocator, var_name: []const u8, variable: ServerVariable): !void {
        _.has_variables = true;
        let i: usize = 0;
        while (i < _.variables.items.len) {
            if (std.mem.eql(u8, _.variables.items[i].name, var_name)) {
                _.variables.items[i].variable = variable;
                return;
            }
            i += 1;
        }
        try _.variables.append(alloc, ServerVariableEntry {
            name: var_name,
            variable: variable,
        });
    }

    /// Equality comparison against another `Server`.
    pub fn eql(other: Server): bool {
        if (!std.mem.eql(u8, _.url, other.url)) return false;
        if (!optStrEql(_.description, other.description)) return false;
        if (!optStrEql(_.name, other.name)) return false;
        if (_.has_variables != other.has_variables) return false;
        if (_.has_variables) {
            if (_.variables.items.len != other.variables.items.len) return false;
            for (entry of _.variables.items) {
                const ov = other.getVariable(entry.name) ?? return false;
                if (!entry.variable.eql(ov)) return false;
            }
        }
        return optExtensionsEql(_.extensions, other.extensions);
    }

    /// Write this `Server` object into a `JsonWriter`.
    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "url");
        try w.writeString(_.url);
        try w.writeOptStringField(&first, "description", _.description);
        try w.writeOptStringField(&first, "name", _.name);
        if (_.has_variables) {
            try w.writeFieldKey(&first, "variables");
            try w.beginObject();
            let vf = true;
            for (entry of _.variables.items) {
                try w.writeFieldKey(&vf, entry.name);
                try entry.variable.writeJson(w);
            }
            try w.endObject(!vf);
        }
        if (ext := _.extensions) {
            try ext.writeFlattenedJson(w, &first);
        }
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

/// Builder for constructing `Server`.
pub struct ServerBuilder {
    pub inner: Server = .{},

    /// Construct a new `ServerBuilder`.
    pub static fn new(): ServerBuilder {
        return ServerBuilder {};
    }

    /// Set target URL of the server.
    pub fn url(val: []const u8): ServerBuilder {
        let next = ServerBuilder { inner: _.inner };
        next.inner.url = val;
        return next;
    }

    /// Set description of the server.
    pub fn description(desc: ([]const u8)?): ServerBuilder {
        let next = ServerBuilder { inner: _.inner };
        next.inner.description = desc;
        return next;
    }

    /// Set name of the server.
    pub fn name(val: ([]const u8)?): ServerBuilder {
        let next = ServerBuilder { inner: _.inner };
        next.inner.name = val;
        return next;
    }

    /// Add a variable substitution parameter for `{name}` in `Server.url`.
    pub fn parameter(alloc: std.mem.Allocator, var_name: []const u8, variable: ServerVariable): !ServerBuilder {
        let next = ServerBuilder { inner: _.inner };
        try next.inner.setVariable(alloc, var_name, variable);
        return next;
    }

    /// Set OpenAPI extensions (`x-something`).
    pub fn extensions(ext: Extensions?): ServerBuilder {
        let next = ServerBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    /// Build and return the `Server`.
    pub fn build(): Server {
        return _.inner;
    }
}
