// Implements OpenAPI Paths, PathItem, Operation, Parameter, and Callback Object types
// mirroring `crates.io/utoipa@6.0.0/src/openapi/path.rs`.

const std = @import("std");
import { JsonValue } from "cap:json";
import {
    Extensions,
    Deprecated,
    Required,
    HttpMethod,
    ParameterIn,
    ParameterStyle,
    JsonWriter,
} from "./extensions.cp";
import { ExternalDocs } from "./external_docs.cp";
import { Server } from "./server.cp";
import { SecurityRequirement } from "./security.cp";
import { Ref, RefOrSchema } from "./schema_types.cp";
import { writeRefOrSchemaJson } from "./schema_composed.cp";
import { RefOrContent, NamedContentEntry } from "./content.cp";
import { RequestBody, RefOrRequestBody } from "./request_body.cp";
import { RefOrResponse, Responses } from "./response.cp";

// ============================================================================
// Parameter & ParameterBuilder
// ============================================================================

/// OpenAPI Parameter Object for an `Operation` or `PathItem`.
pub struct Parameter {
    /// Name of the parameter.
    pub name: []const u8 = "",
    /// Parameter location (`in`: query, path, header, cookie, querystring).
    pub parameter_in: ParameterIn = ParameterIn.Path,
    /// Markdown-supported description of the parameter.
    pub description: ([]const u8)? = null,
    /// Declares whether the parameter is required (always `Required.True` for `ParameterIn.Path`).
    pub required: Required = Required.False,
    /// Declares the parameter deprecated status.
    pub deprecated: Deprecated? = null,
    /// Schema of the parameter.
    pub schema: RefOrSchema? = null,
    /// Map of media type representations for the parameter.
    pub content: std.ArrayListUnmanaged(NamedContentEntry) = .empty,
    /// Describes how `Parameter` is serialized.
    pub style: ParameterStyle? = null,
    /// Whether array/object parameters generate separate values.
    pub explode: bool? = null,
    /// Whether RFC 3986 reserved characters are allowed without percent-encoding.
    pub allow_reserved: bool? = null,
    /// Example of `Parameter`'s potential value.
    pub example: JsonValue? = null,
    /// Optional extensions `"x-something"`.
    pub extensions: Extensions? = null,

    /// Construct a new required `Parameter` with the given name (defaults to `ParameterIn.Path`).
    pub static fn new(name: []const u8): Parameter {
        return Parameter {
            name: name,
            parameter_in: ParameterIn.Path,
            required: Required.True,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.schema != null) _.schema.?.deinit(alloc);
        let i: usize = 0;
        while (i < _.content.items.len) {
            _.content.items[i].content.deinit(alloc);
            i += 1;
        }
        _.content.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeFieldKey(&first, "name");
        try w.writeString(_.name);
        try w.writeFieldKey(&first, "in");
        try w.writeString(_.parameter_in.asStr());
        try w.writeOptStringField(&first, "description", _.description);
        try w.writeFieldKey(&first, "required");
        try w.writeBool(_.required.asBool());
        if (dep := _.deprecated) {
            try w.writeFieldKey(&first, "deprecated");
            try w.writeBool(dep.asBool());
        }
        if (s := _.schema) {
            try w.writeFieldKey(&first, "schema");
            try writeRefOrSchemaJson(w, s);
        }
        if (_.content.items.len > 0) {
            try w.writeFieldKey(&first, "content");
            try w.beginObject();
            let cf = true;
            for (c of _.content.items) {
                try w.writeFieldKey(&cf, c.content_type);
                try c.content.writeJson(w);
            }
            try w.endObject(!cf);
        }
        if (st := _.style) {
            try w.writeFieldKey(&first, "style");
            try w.writeString(st.asStr());
        }
        try w.writeOptBoolField(&first, "explode", _.explode);
        try w.writeOptBoolField(&first, "allowReserved", _.allow_reserved);
        try w.writeOptJsonValueField(&first, "example", _.example);
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

/// Fluent builder for constructing `Parameter`.
pub struct ParameterBuilder {
    pub inner: Parameter = .{},

    pub static fn new(): ParameterBuilder {
        return ParameterBuilder {};
    }

    pub fn name(val: []const u8): ParameterBuilder {
        let next = ParameterBuilder { inner: _.inner };
        next.inner.name = val;
        return next;
    }

    pub fn parameterIn(val: ParameterIn): ParameterBuilder {
        let next = ParameterBuilder { inner: _.inner };
        next.inner.parameter_in = val;
        return next;
    }

    /// Set `required`. If `parameter_in == ParameterIn.Path`, this is forced to `Required.True`.
    pub fn required(val: Required): ParameterBuilder {
        let next = ParameterBuilder { inner: _.inner };
        next.inner.required = val;
        if (next.inner.parameter_in == ParameterIn.Path) {
            next.inner.required = Required.True;
        }
        return next;
    }

    pub fn description(val: ([]const u8)?): ParameterBuilder {
        let next = ParameterBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    pub fn deprecated(val: Deprecated?): ParameterBuilder {
        let next = ParameterBuilder { inner: _.inner };
        next.inner.deprecated = val;
        return next;
    }

    pub fn schema(val: RefOrSchema?): ParameterBuilder {
        let next = ParameterBuilder { inner: _.inner };
        next.inner.schema = val;
        return next;
    }

    pub fn content(alloc: std.mem.Allocator, content_type: []const u8, c: RefOrContent): !ParameterBuilder {
        let next = ParameterBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.content.items.len) {
            if (std.mem.eql(u8, next.inner.content.items[i].content_type, content_type)) {
                next.inner.content.items[i].content = c;
                return next;
            }
            i += 1;
        }
        try next.inner.content.append(alloc, NamedContentEntry {
            content_type: content_type,
            content: c,
        });
        return next;
    }

    pub fn style(val: ParameterStyle?): ParameterBuilder {
        let next = ParameterBuilder { inner: _.inner };
        next.inner.style = val;
        return next;
    }

    pub fn explode(val: bool?): ParameterBuilder {
        let next = ParameterBuilder { inner: _.inner };
        next.inner.explode = val;
        return next;
    }

    pub fn allowReserved(val: bool?): ParameterBuilder {
        let next = ParameterBuilder { inner: _.inner };
        next.inner.allow_reserved = val;
        return next;
    }

    pub fn example(val: JsonValue?): ParameterBuilder {
        let next = ParameterBuilder { inner: _.inner };
        next.inner.example = val;
        return next;
    }

    pub fn extensions(ext: Extensions?): ParameterBuilder {
        let next = ParameterBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): Parameter {
        return _.inner;
    }

    pub fn toRefOr(): RefOrParameter {
        return RefOrParameter.fromParameter(_.inner);
    }
}

/// Discriminant for `RefOrParameter`.
pub enum RefOrParameterKind {
    Ref,
    T,
}

/// Either a `$ref` (`Ref`) or an inline `Parameter`.
pub struct RefOrParameter {
    pub kind: RefOrParameterKind = RefOrParameterKind.T,
    pub ref_val: Ref = .{},
    pub param_val: Parameter = .{},

    pub static fn fromRef(r: Ref): RefOrParameter {
        return RefOrParameter { kind: RefOrParameterKind.Ref, ref_val: r };
    }

    pub static fn fromParameter(p: Parameter): RefOrParameter {
        return RefOrParameter { kind: RefOrParameterKind.T, param_val: p };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Ref => _.ref_val.deinit(alloc),
            .T => _.param_val.deinit(alloc),
        }
    }

    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Ref => try _.ref_val.writeJson(w),
            .T => try _.param_val.writeJson(w),
        }
    }
}

// ============================================================================
// Callback, Operation & OperationBuilder
// ============================================================================

/// Single callback expression to `RefOrPathItem` entry inside a `Callback`.
pub struct CallbackPathEntry {
    pub expression: []const u8 = "",
    pub path_item: (*RefOrPathItem)? = null,
}

/// OpenAPI Callback Object mapping runtime expressions (e.g. `"{$request.body#/callbackUrl}"`)
/// to `RefOrPathItem`.
pub struct Callback {
    pub entries: std.ArrayListUnmanaged(CallbackPathEntry) = .empty,

    pub static fn new(): Callback {
        return Callback {};
    }

    pub fn addPathItem(*_, alloc: std.mem.Allocator, expression: []const u8, item: RefOrPathItem): !void {
        let ptr = try unsafe { alloc.create(RefOrPathItem) };
        ptr.* = item;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].expression, expression)) {
                if (old := _.entries.items[i].path_item) {
                    old.deinit(alloc);
                    unsafe { alloc.destroy(old); }
                }
                _.entries.items[i].path_item = ptr;
                return;
            }
            i += 1;
        }
        try _.entries.append(alloc, CallbackPathEntry {
            expression: expression,
            path_item: ptr,
        });
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (ptr := _.entries.items[i].path_item) {
                ptr.deinit(alloc);
                unsafe { alloc.destroy(ptr); }
            }
            i += 1;
        }
        _.entries.deinit(alloc);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        for (e of _.entries.items) {
            if (ptr := e.path_item) {
                try w.writeFieldKey(&first, e.expression);
                try ptr.writeJson(w);
            }
        }
        try w.endObject(!first);
    }
}

/// Discriminant for `RefOrCallback`.
pub enum RefOrCallbackKind {
    Ref,
    T,
}

/// Either a `$ref` (`Ref`) or an inline `Callback`.
pub struct RefOrCallback {
    pub kind: RefOrCallbackKind = RefOrCallbackKind.T,
    pub ref_val: Ref = .{},
    pub callback_val: Callback = .{},

    pub static fn fromRef(r: Ref): RefOrCallback {
        return RefOrCallback { kind: RefOrCallbackKind.Ref, ref_val: r };
    }

    pub static fn fromCallback(cb: Callback): RefOrCallback {
        return RefOrCallback { kind: RefOrCallbackKind.T, callback_val: cb };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Ref => _.ref_val.deinit(alloc),
            .T => _.callback_val.deinit(alloc),
        }
    }

    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Ref => try _.ref_val.writeJson(w),
            .T => try _.callback_val.writeJson(w),
        }
    }
}

/// Named callback entry on `Operation` and `Components`.
pub struct NamedCallbackEntry {
    pub name: []const u8 = "",
    pub callback: RefOrCallback = .{},
}

/// OpenAPI Operation Object describing a single API operation on a path.
pub struct Operation {
    pub tags: std.ArrayListUnmanaged([]const u8) = .empty,
    pub has_tags: bool = false,
    pub summary: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub operation_id: ([]const u8)? = null,
    pub external_docs: ExternalDocs? = null,
    pub parameters: std.ArrayListUnmanaged(RefOrParameter) = .empty,
    pub has_parameters: bool = false,
    pub request_body: RefOrRequestBody? = null,
    pub responses: Responses = .{},
    pub callbacks: std.ArrayListUnmanaged(NamedCallbackEntry) = .empty,
    pub deprecated: Deprecated? = null,
    pub security: std.ArrayListUnmanaged(SecurityRequirement) = .empty,
    pub has_security: bool = false,
    pub servers: std.ArrayListUnmanaged(Server) = .empty,
    pub has_servers: bool = false,
    pub extensions: Extensions? = null,

    pub static fn new(): Operation {
        return Operation {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.tags.deinit(alloc);
        if (_.external_docs != null) _.external_docs.?.deinit(alloc);
        let i: usize = 0;
        while (i < _.parameters.items.len) {
            _.parameters.items[i].deinit(alloc);
            i += 1;
        }
        _.parameters.deinit(alloc);
        if (_.request_body != null) _.request_body.?.deinit(alloc);
        _.responses.deinit(alloc);
        i = 0;
        while (i < _.callbacks.items.len) {
            _.callbacks.items[i].callback.deinit(alloc);
            i += 1;
        }
        _.callbacks.deinit(alloc);
        i = 0;
        while (i < _.security.items.len) {
            _.security.items[i].deinit(alloc);
            i += 1;
        }
        _.security.deinit(alloc);
        i = 0;
        while (i < _.servers.items.len) {
            _.servers.items[i].deinit(alloc);
            i += 1;
        }
        _.servers.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        if (_.has_tags) {
            try w.writeFieldKey(&first, "tags");
            try w.writeStringSlice(_.tags.items);
        }
        try w.writeOptStringField(&first, "summary", _.summary);
        try w.writeOptStringField(&first, "description", _.description);
        try w.writeOptStringField(&first, "operationId", _.operation_id);
        if (ed := _.external_docs) {
            try w.writeFieldKey(&first, "externalDocs");
            try ed.writeJson(w);
        }
        if (_.has_parameters) {
            try w.writeFieldKey(&first, "parameters");
            try w.beginArray();
            let pf = true;
            for (p of _.parameters.items) {
                try w.writeArraySep(&pf);
                try p.writeJson(w);
            }
            try w.endArray(!pf);
        }
        if (rb := _.request_body) {
            try w.writeFieldKey(&first, "requestBody");
            try rb.writeJson(w);
        }
        try w.writeFieldKey(&first, "responses");
        try _.responses.writeJson(w);
        if (_.callbacks.items.len > 0) {
            try w.writeFieldKey(&first, "callbacks");
            try w.beginObject();
            let cbf = true;
            for (cb of _.callbacks.items) {
                try w.writeFieldKey(&cbf, cb.name);
                try cb.callback.writeJson(w);
            }
            try w.endObject(!cbf);
        }
        if (dep := _.deprecated) {
            try w.writeFieldKey(&first, "deprecated");
            try w.writeBool(dep.asBool());
        }
        if (_.has_security) {
            try w.writeFieldKey(&first, "security");
            try w.beginArray();
            let sf = true;
            for (sec of _.security.items) {
                try w.writeArraySep(&sf);
                try sec.writeJson(w);
            }
            try w.endArray(!sf);
        }
        if (_.has_servers) {
            try w.writeFieldKey(&first, "servers");
            try w.beginArray();
            let srvf = true;
            for (srv of _.servers.items) {
                try w.writeArraySep(&srvf);
                try srv.writeJson(w);
            }
            try w.endArray(!srvf);
        }
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

/// Fluent builder for constructing `Operation`.
pub struct OperationBuilder {
    pub inner: Operation = .{},

    pub static fn new(): OperationBuilder {
        return OperationBuilder {};
    }

    pub fn tags(alloc: std.mem.Allocator, tag_slice: ([]const []const u8)?): !OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.tags.clearRetainingCapacity();
        if (ts := tag_slice) {
            next.inner.has_tags = true;
            for (t of ts) {
                try next.inner.tags.append(alloc, t);
            }
        } else {
            next.inner.has_tags = false;
        }
        return next;
    }

    pub fn tag(alloc: std.mem.Allocator, t: []const u8): !OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.has_tags = true;
        try next.inner.tags.append(alloc, t);
        return next;
    }

    pub fn summary(val: ([]const u8)?): OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.summary = val;
        return next;
    }

    pub fn description(val: ([]const u8)?): OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    pub fn operationId(val: ([]const u8)?): OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.operation_id = val;
        return next;
    }

    pub fn externalDocs(ed: ExternalDocs?): OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.external_docs = ed;
        return next;
    }

    pub fn parameter(alloc: std.mem.Allocator, p: Parameter): !OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.has_parameters = true;
        try next.inner.parameters.append(alloc, RefOrParameter.fromParameter(p));
        return next;
    }

    pub fn parameterRef(alloc: std.mem.Allocator, r: Ref): !OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.has_parameters = true;
        try next.inner.parameters.append(alloc, RefOrParameter.fromRef(r));
        return next;
    }

    pub fn requestBody(rb: RequestBody?): OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        if (b := rb) {
            next.inner.request_body = RefOrRequestBody.fromRequestBody(b);
        } else {
            next.inner.request_body = null;
        }
        return next;
    }

    pub fn requestBodyRef(r: Ref?): OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        if (rv := r) {
            next.inner.request_body = RefOrRequestBody.fromRef(rv);
        } else {
            next.inner.request_body = null;
        }
        return next;
    }

    pub fn responses(resps: Responses): OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.responses = resps;
        return next;
    }

    pub fn response(alloc: std.mem.Allocator, code: []const u8, resp: RefOrResponse): !OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        try next.inner.responses.insert(alloc, code, resp);
        return next;
    }

    pub fn callback(alloc: std.mem.Allocator, name: []const u8, cb: RefOrCallback): !OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.callbacks.items.len) {
            if (std.mem.eql(u8, next.inner.callbacks.items[i].name, name)) {
                next.inner.callbacks.items[i].callback = cb;
                return next;
            }
            i += 1;
        }
        try next.inner.callbacks.append(alloc, NamedCallbackEntry { name: name, callback: cb });
        return next;
    }

    pub fn deprecated(val: Deprecated?): OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.deprecated = val;
        return next;
    }

    pub fn security(alloc: std.mem.Allocator, sec: SecurityRequirement): !OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.has_security = true;
        try next.inner.security.append(alloc, sec);
        return next;
    }

    pub fn server(alloc: std.mem.Allocator, srv: Server): !OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.has_servers = true;
        try next.inner.servers.append(alloc, srv);
        return next;
    }

    pub fn extensions(ext: Extensions?): OperationBuilder {
        let next = OperationBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): Operation {
        return _.inner;
    }
}

// ============================================================================
// PathItem, PathItemBuilder & RefOrPathItem
// ============================================================================

/// Custom HTTP method operation entry for `PathItem.additional_operations` (OpenAPI 3.2).
pub struct AdditionalOperationEntry {
    pub method: []const u8 = "",
    pub operation: Operation = .{},
}

/// OpenAPI Path Item Object describing operations available on a single path.
pub struct PathItem {
    pub ref_path: ([]const u8)? = null,
    pub summary: ([]const u8)? = null,
    pub description: ([]const u8)? = null,
    pub servers: std.ArrayListUnmanaged(Server) = .empty,
    pub has_servers: bool = false,
    pub parameters: std.ArrayListUnmanaged(RefOrParameter) = .empty,
    pub has_parameters: bool = false,
    pub get: Operation? = null,
    pub put: Operation? = null,
    pub post: Operation? = null,
    pub delete: Operation? = null,
    pub options: Operation? = null,
    pub head: Operation? = null,
    pub patch: Operation? = null,
    pub trace: Operation? = null,
    pub query: Operation? = null,
    pub additional_operations: std.ArrayListUnmanaged(AdditionalOperationEntry) = .empty,
    pub extensions: Extensions? = null,

    /// Construct a new `PathItem` with an `Operation` mapped to the given `HttpMethod`.
    pub static fn new(method: HttpMethod, op: Operation): PathItem {
        let item = PathItem {};
        item.setOperation(method, op);
        return item;
    }

    /// Construct a new `PathItem` with the given `Operation` mapped to multiple `HttpMethod`s.
    pub static fn fromHttpMethods(methods: []const HttpMethod, op: Operation): PathItem {
        let item = PathItem {};
        for (m of methods) {
            item.setOperation(m, op);
        }
        return item;
    }

    /// Set the `Operation` for a specific `HttpMethod`.
    pub fn setOperation(*_, method: HttpMethod, op: Operation) {
        switch (method) {
            .Get => _.get = op,
            .Put => _.put = op,
            .Post => _.post = op,
            .Delete => _.delete = op,
            .Options => _.options = op,
            .Head => _.head = op,
            .Patch => _.patch = op,
            .Trace => _.trace = op,
        }
    }

    /// Look up the `Operation` for a specific `HttpMethod`.
    pub fn getOperation(method: HttpMethod): Operation? {
        return switch (method) {
            .Get => _.get,
            .Put => _.put,
            .Post => _.post,
            .Delete => _.delete,
            .Options => _.options,
            .Head => _.head,
            .Patch => _.patch,
            .Trace => _.trace,
        };
    }

    /// Merge all defined operations from `other` into `self` where `self` has no operation.
    pub fn mergeOperations(*_, alloc: std.mem.Allocator, other: PathItem): !void {
        if (other.get != null and _.get == null) _.get = other.get;
        if (other.put != null and _.put == null) _.put = other.put;
        if (other.post != null and _.post == null) _.post = other.post;
        if (other.delete != null and _.delete == null) _.delete = other.delete;
        if (other.options != null and _.options == null) _.options = other.options;
        if (other.head != null and _.head == null) _.head = other.head;
        if (other.patch != null and _.patch == null) _.patch = other.patch;
        if (other.trace != null and _.trace == null) _.trace = other.trace;
        if (other.query != null and _.query == null) _.query = other.query;
        for (ao of other.additional_operations.items) {
            let exists = false;
            for (cur of _.additional_operations.items) {
                if (std.mem.eql(u8, cur.method, ao.method)) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                try _.additional_operations.append(alloc, ao);
            }
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.servers.items.len) {
            _.servers.items[i].deinit(alloc);
            i += 1;
        }
        _.servers.deinit(alloc);
        i = 0;
        while (i < _.parameters.items.len) {
            _.parameters.items[i].deinit(alloc);
            i += 1;
        }
        _.parameters.deinit(alloc);
        if (_.get != null) _.get.?.deinit(alloc);
        if (_.put != null) _.put.?.deinit(alloc);
        if (_.post != null) _.post.?.deinit(alloc);
        if (_.delete != null) _.delete.?.deinit(alloc);
        if (_.options != null) _.options.?.deinit(alloc);
        if (_.head != null) _.head.?.deinit(alloc);
        if (_.patch != null) _.patch.?.deinit(alloc);
        if (_.trace != null) _.trace.?.deinit(alloc);
        if (_.query != null) _.query.?.deinit(alloc);
        i = 0;
        while (i < _.additional_operations.items.len) {
            _.additional_operations.items[i].operation.deinit(alloc);
            i += 1;
        }
        _.additional_operations.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        try w.writeOptStringField(&first, "$ref", _.ref_path);
        try w.writeOptStringField(&first, "summary", _.summary);
        try w.writeOptStringField(&first, "description", _.description);
        if (_.has_servers) {
            try w.writeFieldKey(&first, "servers");
            try w.beginArray();
            let sf = true;
            for (srv of _.servers.items) {
                try w.writeArraySep(&sf);
                try srv.writeJson(w);
            }
            try w.endArray(!sf);
        }
        if (_.has_parameters) {
            try w.writeFieldKey(&first, "parameters");
            try w.beginArray();
            let pf = true;
            for (p of _.parameters.items) {
                try w.writeArraySep(&pf);
                try p.writeJson(w);
            }
            try w.endArray(!pf);
        }
        if (op := _.get) {
            try w.writeFieldKey(&first, "get");
            try op.writeJson(w);
        }
        if (op := _.put) {
            try w.writeFieldKey(&first, "put");
            try op.writeJson(w);
        }
        if (op := _.post) {
            try w.writeFieldKey(&first, "post");
            try op.writeJson(w);
        }
        if (op := _.delete) {
            try w.writeFieldKey(&first, "delete");
            try op.writeJson(w);
        }
        if (op := _.options) {
            try w.writeFieldKey(&first, "options");
            try op.writeJson(w);
        }
        if (op := _.head) {
            try w.writeFieldKey(&first, "head");
            try op.writeJson(w);
        }
        if (op := _.patch) {
            try w.writeFieldKey(&first, "patch");
            try op.writeJson(w);
        }
        if (op := _.trace) {
            try w.writeFieldKey(&first, "trace");
            try op.writeJson(w);
        }
        if (op := _.query) {
            try w.writeFieldKey(&first, "query");
            try op.writeJson(w);
        }
        if (_.additional_operations.items.len > 0) {
            try w.writeFieldKey(&first, "additionalOperations");
            try w.beginObject();
            let af = true;
            for (ao of _.additional_operations.items) {
                try w.writeFieldKey(&af, ao.method);
                try ao.operation.writeJson(w);
            }
            try w.endObject(!af);
        }
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

/// Fluent builder for constructing `PathItem`.
pub struct PathItemBuilder {
    pub inner: PathItem = .{},

    pub static fn new(): PathItemBuilder {
        return PathItemBuilder {};
    }

    pub fn refPath(val: ([]const u8)?): PathItemBuilder {
        let next = PathItemBuilder { inner: _.inner };
        next.inner.ref_path = val;
        return next;
    }

    pub fn operation(method: HttpMethod, op: Operation): PathItemBuilder {
        let next = PathItemBuilder { inner: _.inner };
        next.inner.setOperation(method, op);
        return next;
    }

    pub fn query(op: Operation?): PathItemBuilder {
        let next = PathItemBuilder { inner: _.inner };
        next.inner.query = op;
        return next;
    }

    pub fn additionalOperation(alloc: std.mem.Allocator, method: []const u8, op: Operation): !PathItemBuilder {
        let next = PathItemBuilder { inner: _.inner };
        let i: usize = 0;
        while (i < next.inner.additional_operations.items.len) {
            if (std.mem.eql(u8, next.inner.additional_operations.items[i].method, method)) {
                next.inner.additional_operations.items[i].operation = op;
                return next;
            }
            i += 1;
        }
        try next.inner.additional_operations.append(alloc, AdditionalOperationEntry {
            method: method,
            operation: op,
        });
        return next;
    }

    pub fn summary(val: ([]const u8)?): PathItemBuilder {
        let next = PathItemBuilder { inner: _.inner };
        next.inner.summary = val;
        return next;
    }

    pub fn description(val: ([]const u8)?): PathItemBuilder {
        let next = PathItemBuilder { inner: _.inner };
        next.inner.description = val;
        return next;
    }

    pub fn server(alloc: std.mem.Allocator, srv: Server): !PathItemBuilder {
        let next = PathItemBuilder { inner: _.inner };
        next.inner.has_servers = true;
        try next.inner.servers.append(alloc, srv);
        return next;
    }

    pub fn parameter(alloc: std.mem.Allocator, p: Parameter): !PathItemBuilder {
        let next = PathItemBuilder { inner: _.inner };
        next.inner.has_parameters = true;
        try next.inner.parameters.append(alloc, RefOrParameter.fromParameter(p));
        return next;
    }

    pub fn parameterRef(alloc: std.mem.Allocator, r: Ref): !PathItemBuilder {
        let next = PathItemBuilder { inner: _.inner };
        next.inner.has_parameters = true;
        try next.inner.parameters.append(alloc, RefOrParameter.fromRef(r));
        return next;
    }

    pub fn extensions(ext: Extensions?): PathItemBuilder {
        let next = PathItemBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): PathItem {
        return _.inner;
    }

    pub fn toRefOr(): RefOrPathItem {
        return RefOrPathItem.fromPathItem(_.inner);
    }
}

/// Discriminant for `RefOrPathItem`.
pub enum RefOrPathItemKind {
    Ref,
    T,
}

/// Either a `$ref` (`Ref`) or an inline `PathItem`.
pub struct RefOrPathItem {
    pub kind: RefOrPathItemKind = RefOrPathItemKind.T,
    pub ref_val: Ref = .{},
    pub path_item_val: PathItem = .{},

    pub static fn fromRef(r: Ref): RefOrPathItem {
        return RefOrPathItem { kind: RefOrPathItemKind.Ref, ref_val: r };
    }

    pub static fn fromPathItem(p: PathItem): RefOrPathItem {
        return RefOrPathItem { kind: RefOrPathItemKind.T, path_item_val: p };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Ref => _.ref_val.deinit(alloc),
            .T => _.path_item_val.deinit(alloc),
        }
    }

    pub fn writeJson(w: *JsonWriter): !void {
        switch (_.kind) {
            .Ref => try _.ref_val.writeJson(w),
            .T => try _.path_item_val.writeJson(w),
        }
    }
}

// ============================================================================
// Paths & PathsBuilder
// ============================================================================

/// Single relative path to `PathItem` entry inside `Paths`.
pub struct PathEntry {
    pub path: []const u8 = "",
    pub owned_path: bool = false,
    pub item: PathItem = .{},
}

/// OpenAPI Paths Object mapping relative paths to `PathItem` objects.
pub struct Paths {
    pub paths: std.ArrayListUnmanaged(PathEntry) = .empty,
    pub extensions: Extensions? = null,

    pub static fn new(): Paths {
        return Paths {};
    }

    pub fn len(): usize {
        return _.paths.items.len;
    }

    pub fn isEmpty(): bool {
        return _.paths.items.len == 0;
    }

    /// Look up a `PathItem` by relative path string.
    pub fn getPathItem(path_str: []const u8): PathItem? {
        for (e of _.paths.items) {
            if (std.mem.eql(u8, e.path, path_str)) return e.item;
        }
        return null;
    }

    /// Look up an `Operation` by relative path and `HttpMethod`.
    pub fn getPathOperation(path_str: []const u8, method: HttpMethod): Operation? {
        const item = _.getPathItem(path_str) ?? return null;
        return item.getOperation(method);
    }

    /// Add or merge a `PathItem` at `path_str`.
    pub fn addPathItem(*_, alloc: std.mem.Allocator, path_str: []const u8, owned_path: bool, item: PathItem): !void {
        let i: usize = 0;
        while (i < _.paths.items.len) {
            if (std.mem.eql(u8, _.paths.items[i].path, path_str)) {
                if (owned_path) unsafe { alloc.free(path_str); }
                try _.paths.items[i].item.mergeOperations(alloc, item);
                return;
            }
            i += 1;
        }
        try _.paths.append(alloc, PathEntry {
            path: path_str,
            owned_path: owned_path,
            item: item,
        });
    }

    /// Append an `Operation` under `path_str` for one or more `HttpMethod`s.
    pub fn addPathOperation(*_, alloc: std.mem.Allocator, path_str: []const u8, methods: []const HttpMethod, op: Operation): !void {
        let i: usize = 0;
        while (i < _.paths.items.len) {
            if (std.mem.eql(u8, _.paths.items[i].path, path_str)) {
                for (m of methods) {
                    _.paths.items[i].item.setOperation(m, op);
                }
                return;
            }
            i += 1;
        }
        try _.paths.append(alloc, PathEntry {
            path: path_str,
            owned_path: false,
            item: PathItem.fromHttpMethods(methods, op),
        });
    }

    /// Merge `other` `Paths` into `self` (merging operations on conflicting paths and extensions).
    pub fn merge(*_, alloc: std.mem.Allocator, other: Paths): !void {
        for (e of other.paths.items) {
            try _.addPathItem(alloc, e.path, e.owned_path, e.item);
        }
        if (other_ext := other.extensions) {
            if (_.extensions == null) {
                _.extensions = Extensions.new();
            }
            try _.extensions.?.merge(alloc, other_ext);
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.paths.items.len) {
            if (_.paths.items[i].owned_path) {
                unsafe { alloc.free(_.paths.items[i].path); }
            }
            _.paths.items[i].item.deinit(alloc);
            i += 1;
        }
        _.paths.deinit(alloc);
        if (_.extensions != null) _.extensions.?.deinit(alloc);
    }

    pub fn writeJson(w: *JsonWriter): !void {
        try w.beginObject();
        let first = true;
        for (e of _.paths.items) {
            try w.writeFieldKey(&first, e.path);
            try e.item.writeJson(w);
        }
        if (ext := _.extensions) try ext.writeFlattenedJson(w, &first);
        try w.endObject(!first);
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.init(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }

    pub fn toPrettyJson(alloc: std.mem.Allocator): ![]u8 {
        let w = JsonWriter.initPretty(alloc);
        errdefer w.deinit();
        try _.writeJson(&w);
        return w.toOwnedSlice();
    }
}

/// Fluent builder for constructing `Paths`.
pub struct PathsBuilder {
    pub inner: Paths = .{},

    pub static fn new(): PathsBuilder {
        return PathsBuilder {};
    }

    /// Append a `PathItem` for `path_str` (merging operations if path already exists).
    pub fn path(alloc: std.mem.Allocator, path_str: []const u8, item: PathItem): !PathsBuilder {
        let next = PathsBuilder { inner: _.inner };
        try next.inner.addPathItem(alloc, path_str, false, item);
        return next;
    }

    pub fn extensions(ext: Extensions?): PathsBuilder {
        let next = PathsBuilder { inner: _.inner };
        next.inner.extensions = ext;
        return next;
    }

    pub fn build(): Paths {
        return _.inner;
    }
}
