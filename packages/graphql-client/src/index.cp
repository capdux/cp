// Source: crates.io/graphql_client@0.16.1 (https://github.com/graphql-rust/graphql-client, Apache-2.0 OR MIT) | Upstream LOC: 440 -> CP LOC: 423 (96.1%)
// Typed GraphQL request/response wire types: `QueryBody`, `Location`, `PathFragment`, `Error`, `Response`, and JSON codec.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import * as json from "cap:json";

pub const GraphQLError = error{
    InvalidJson,
    MissingField,
    InvalidResponse,
    InvalidQueryBody,
    SerializationFailed,
    OutOfMemory,
};

/// Represents a location inside a GraphQL query string (1-based line and column).
pub struct Location {
    pub line: i32,
    pub column: i32,

    pub static fn init(line: i32, column: i32): Location {
        return Location{ .line = line, .column = column };
    }

    pub static fn default(): Location {
        return Location{ .line = 0, .column = 0 };
    }

    pub fn eql(other: Location): bool {
        return _.line == other.line and _.column == other.column;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(allocator, "{d}:{d}", .{ _.line, _.column });
    }
}

/// Part of a path in a GraphQL error: either an object field key or an array index.
pub enum PathFragmentKind {
    Key,
    Index,
}

pub struct PathFragment {
    pub kind: PathFragmentKind,
    pub key: []const u8,
    pub index: i32,

    pub static fn fromKey(k: []const u8): PathFragment {
        return PathFragment{ .kind = PathFragmentKind.Key, .key = k, .index = 0 };
    }

    pub static fn fromIndex(idx: i32): PathFragment {
        return PathFragment{ .kind = PathFragmentKind.Index, .key = "", .index = idx };
    }

    pub fn isKey(): bool {
        return _.kind == PathFragmentKind.Key;
    }

    pub fn isIndex(): bool {
        return _.kind == PathFragmentKind.Index;
    }

    pub fn eql(other: PathFragment): bool {
        if (_.kind != other.kind) return false;
        return switch (_.kind) {
            .Key => std.mem.eql(u8, _.key, other.key),
            .Index => _.index == other.index,
        };
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return switch (_.kind) {
            .Key => unsafe { allocator.dupe(u8, _.key) },
            .Index => std.fmt.allocPrint(allocator, "{d}", .{_.index}),
        };
    }
}

/// Key-value extension entry attached to a GraphQL `Error` or `Response`.
pub struct ExtensionEntry {
    pub key: []const u8,
    pub value_json: []const u8,

    pub static fn init(key: []const u8, value_json: []const u8): ExtensionEntry {
        return ExtensionEntry{ .key = key, .value_json = value_json };
    }

    pub fn eql(other: ExtensionEntry): bool {
        return std.mem.eql(u8, _.key, other.key) and std.mem.eql(u8, _.value_json, other.value_json);
    }
}

/// An element in the top-level `errors` array of a GraphQL response body.
pub struct Error {
    pub message: []const u8,
    pub locations: ([]const Location)?,
    pub path: ([]const PathFragment)?,
    pub extensions: ([]const ExtensionEntry)?,

    pub static fn init(message: []const u8): Error {
        return Error{
            .message = message,
            .locations = null,
            .path = null,
            .extensions = null,
        };
    }

    pub static fn withDetails(
        message: []const u8,
        locations: ([]const Location)?,
        path: ([]const PathFragment)?,
        extensions: ([]const ExtensionEntry)?,
    ): Error {
        return Error{
            .message = message,
            .locations = locations,
            .path = path,
            .extensions = extensions,
        };
    }

    pub fn firstLocation(): Location {
        if (locs := _.locations) {
            if (locs.len > 0) return locs[0];
        }
        return Location.default();
    }

    /// Format the error path using `/` as a separator like JSON Pointer, or `"<query>"` if absent.
    pub fn formatPath(allocator: std.mem.Allocator): ![]u8 {
        if (fragments := _.path) {
            let out = OwnedBytes.init(allocator);
            let i: usize = 0;
            while (i < fragments.len) {
                if (i > 0) try out.appendByte('/');
                const seg = try fragments[i].format(allocator);
                defer { unsafe { allocator.free(seg); } }
                try out.appendSlice(seg);
                i += 1;
            }
            return out.toOwnedSlice();
        }
        return unsafe { allocator.dupe(u8, "<query>") };
    }

    /// Format as `<path>:<line>:<column>: <message>` matching upstream `Display for Error`.
    pub fn display(allocator: std.mem.Allocator): ![]u8 {
        const p = try _.formatPath(allocator);
        defer { unsafe { allocator.free(p); } }
        const loc = _.firstLocation();
        return std.fmt.allocPrint(allocator, "{s}:{d}:{d}: {s}", .{ p, loc.line, loc.column, _.message });
    }

    /// Look up an extension value (raw JSON slice) by key.
    pub fn getExtension(key: []const u8): ([]const u8)? {
        if (exts := _.extensions) {
            let i: usize = 0;
            while (i < exts.len) {
                if (std.mem.eql(u8, exts[i].key, key)) return exts[i].value_json;
                i += 1;
            }
        }
        return null;
    }

    pub fn eql(other: Error): bool {
        if (!std.mem.eql(u8, _.message, other.message)) return false;
        const locs_ok = blk: {
            if (a := _.locations) {
                if (b := other.locations) {
                    if (a.len != b.len) break :blk false;
                    let i: usize = 0;
                    while (i < a.len) {
                        if (!a[i].eql(b[i])) break :blk false;
                        i += 1;
                    }
                    break :blk true;
                }
                break :blk false;
            } else {
                break :blk other.locations == null;
            }
        };
        if (!locs_ok) return false;
        const path_ok = blk: {
            if (a := _.path) {
                if (b := other.path) {
                    if (a.len != b.len) break :blk false;
                    let i: usize = 0;
                    while (i < a.len) {
                        if (!a[i].eql(b[i])) break :blk false;
                        i += 1;
                    }
                    break :blk true;
                }
                break :blk false;
            } else {
                break :blk other.path == null;
            }
        };
        return path_ok;
    }
}

/// The form in which GraphQL queries are sent over HTTP (`variables`, `query`, `operationName`).
pub struct QueryBody {
    pub variables_json: []const u8,
    pub query: []const u8,
    pub operation_name: []const u8,

    pub static fn init(operation_name: []const u8, query: []const u8, variables_json: []const u8): QueryBody {
        return QueryBody{
            .variables_json = variables_json,
            .query = query,
            .operation_name = operation_name,
        };
    }

    pub static fn withoutVariables(operation_name: []const u8, query: []const u8): QueryBody {
        return QueryBody{
            .variables_json = "{}",
            .query = query,
            .operation_name = operation_name,
        };
    }

    /// Serialize this `QueryBody` into a valid GraphQL HTTP JSON request body.
    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        if (_.query.len == 0) return GraphQLError.InvalidQueryBody;
        const vars = if (_.variables_json.len == 0) "null" else _.variables_json;
        if (!json.validateJsonStrict(vars)) return GraphQLError.InvalidJson;

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "{\"operationName\":");
        try appendJsonString(allocator, &out, _.operation_name);
        try out.appendSlice(allocator, ",\"query\":");
        try appendJsonString(allocator, &out, _.query);
        try out.appendSlice(allocator, ",\"variables\":");
        try out.appendSlice(allocator, vars);
        try out.append(allocator, '}');
        return out.toOwnedSlice(allocator);
    }
}

/// Generic GraphQL response envelope (`data`, `errors`, `extensions`).
pub fn Response(comptime Data: type): type {
    return struct {
        pub data: Data?,
        pub errors: ([]const Error)?,
        pub extensions: ([]const ExtensionEntry)?,

        pub static fn ok(data: Data): @This() {
            return @This(){
                .data = data,
                .errors = null,
                .extensions = null,
            };
        }

        pub static fn withErrors(errors: []const Error): @This() {
            return @This(){
                .data = null,
                .errors = errors,
                .extensions = null,
            };
        }

        pub fn hasData(): bool {
            return _.data != null;
        }

        pub fn hasErrors(): bool {
            if (errs := _.errors) {
                return errs.len > 0;
            }
            return false;
        }

        pub fn errorCount(): usize {
            if (errs := _.errors) return errs.len;
            return 0;
        }

        pub fn isOk(): bool {
            return _.hasData() and !_.hasErrors();
        }
    };
}

/// Untyped raw-JSON GraphQL response envelope.
pub const RawResponse = Response([]const u8);

/// GraphQL operation descriptor matching upstream `GraphQLQuery` trait metadata.
pub struct QuerySpec {
    pub operation_name: []const u8,
    pub query: []const u8,

    pub static fn init(operation_name: []const u8, query: []const u8): QuerySpec {
        return QuerySpec{ .operation_name = operation_name, .query = query };
    }

    pub fn buildQuery(variables_json: []const u8): QueryBody {
        return QueryBody.init(_.operation_name, _.query, variables_json);
    }
}

/// HTTP request payload descriptor produced for transport clients (equivalent to `graphql_client::reqwest`).
pub struct HttpGraphQLRequest {
    pub url: []const u8,
    pub content_type: []const u8,
    pub body_json: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.body_json); }
        _.body_json = "";
    }
}

/// Build an HTTP POST JSON payload for a GraphQL `QuerySpec` and variables JSON.
pub fn buildPostRequest(
    allocator: std.mem.Allocator,
    url: []const u8,
    spec: QuerySpec,
    variables_json: []const u8,
): !HttpGraphQLRequest {
    const body = spec.buildQuery(variables_json);
    const payload = try body.toJson(allocator);
    return HttpGraphQLRequest{
        .url = url,
        .content_type = "application/json",
        .body_json = payload,
    };
}

/// Serialize a GraphQL `Error` into compact JSON.
pub fn errorToJson(allocator: std.mem.Allocator, err_val: Error): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "{\"message\":");
    try appendJsonString(allocator, &out, err_val.message);
    if (locs := err_val.locations) {
        try out.appendSlice(allocator, ",\"locations\":[");
        let i: usize = 0;
        while (i < locs.len) {
            if (i > 0) try out.append(allocator, ',');
            const loc_s = try std.fmt.allocPrint(allocator, "{{\"line\":{d},\"column\":{d}}}", .{ locs[i].line, locs[i].column });
            defer { unsafe { allocator.free(loc_s); } }
            try out.appendSlice(allocator, loc_s);
            i += 1;
        }
        try out.append(allocator, ']');
    }
    if (path := err_val.path) {
        try out.appendSlice(allocator, ",\"path\":[");
        let i: usize = 0;
        while (i < path.len) {
            if (i > 0) try out.append(allocator, ',');
            switch (path[i].kind) {
                .Key => try appendJsonString(allocator, &out, path[i].key),
                .Index => {
                    const idx_s = try std.fmt.allocPrint(allocator, "{d}", .{path[i].index});
                    defer { unsafe { allocator.free(idx_s); } }
                    try out.appendSlice(allocator, idx_s);
                },
            }
            i += 1;
        }
        try out.append(allocator, ']');
    }
    if (exts := err_val.extensions) {
        try out.appendSlice(allocator, ",\"extensions\":{");
        let i: usize = 0;
        while (i < exts.len) {
            if (i > 0) try out.append(allocator, ',');
            try appendJsonString(allocator, &out, exts[i].key);
            try out.append(allocator, ':');
            try out.appendSlice(allocator, exts[i].value_json);
            i += 1;
        }
        try out.append(allocator, '}');
    }
    try out.append(allocator, '}');
    return out.toOwnedSlice(allocator);
}

/// Validate a raw JSON string as a syntactically well-formed GraphQL response document.
pub fn validateResponseJson(raw_json: []const u8): bool {
    if (!json.validateJsonStrict(raw_json)) return false;
    return std.mem.indexOf(u8, raw_json, "\"data\"") != null or
        std.mem.indexOf(u8, raw_json, "\"errors\"") != null;
}

/// Append a JSON-escaped string literal (with surrounding quotes) to `out`.
fn appendJsonString(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        switch (ch) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\t' => try out.appendSlice(allocator, "\\t"),
            else => {
                if (ch < 0x20) {
                    const esc = try std.fmt.allocPrint(allocator, "\\u{x:0>4}", .{ch});
                    defer { unsafe { allocator.free(esc); } }
                    try out.appendSlice(allocator, esc);
                } else {
                    try out.append(allocator, ch);
                }
            },
        }
        i += 1;
    }
    try out.append(allocator, '"');
}
