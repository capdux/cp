// Type definitions for CP

import {  } from "cap:json";
export class Location {
    line: i32,
    column: i32,
    fn init(line: i32, column: i32): Location;
    fn default(): Location;
    fn eql(other: Location): bool;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export enum PathFragmentKind {
    Key,
    Index
}

export class PathFragment {
    kind: PathFragmentKind,
    key: &[]u8,
    index: i32,
    fn fromKey(k: &[]u8): PathFragment;
    fn fromIndex(idx: i32): PathFragment;
    fn isKey(): bool;
    fn isIndex(): bool;
    fn eql(other: PathFragment): bool;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export class ExtensionEntry {
    key: &[]u8,
    value_json: &[]u8,
    fn init(key: &[]u8, value_json: &[]u8): ExtensionEntry;
    fn eql(other: ExtensionEntry): bool;
}

export class Error {
    message: &[]u8,
    locations: (&[]Location)?,
    path: (&[]PathFragment)?,
    extensions: (&[]ExtensionEntry)?,
    fn init(message: &[]u8): Error;
    fn withDetails(message: &[]u8, locations: (&[]Location)?, path: (&[]PathFragment)?, extensions: (&[]ExtensionEntry)?): Error;
    fn firstLocation(): Location;
    fn formatPath(allocator: std.mem.Allocator): ![]u8;
    fn display(allocator: std.mem.Allocator): ![]u8;
    fn getExtension(key: &[]u8): (&[]u8)?;
    fn eql(other: Error): bool;
}

export class QueryBody {
    variables_json: &[]u8,
    query: &[]u8,
    operation_name: &[]u8,
    fn init(operation_name: &[]u8, query: &[]u8, variables_json: &[]u8): QueryBody;
    fn withoutVariables(operation_name: &[]u8, query: &[]u8): QueryBody;
    fn toJson(allocator: std.mem.Allocator): ![]u8;
}

export fn Response(comptime Data: type): type;
export class QuerySpec {
    operation_name: &[]u8,
    query: &[]u8,
    fn init(operation_name: &[]u8, query: &[]u8): QuerySpec;
    fn buildQuery(variables_json: &[]u8): QueryBody;
}

export class HttpGraphQLRequest {
    url: &[]u8,
    content_type: &[]u8,
    body_json: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn buildPostRequest(allocator: std.mem.Allocator, url: &[]u8, spec: QuerySpec, variables_json: &[]u8): !HttpGraphQLRequest;
export fn errorToJson(allocator: std.mem.Allocator, err_val: Error): ![]u8;
export fn validateResponseJson(raw_json: &[]u8): bool;
export fn appendJsonString(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
