// Type definitions for CP

import { exists as fsExists, readFileSync as fsReadFile } from "cap:fs";
import { LoaderLoadingError } from "./loaderLoadingError.cp";
import { LoaderValueKind, LoaderValue, LoaderExecResult, LoaderObject, LoaderRegistry, loadLoader } from "./loadLoader.cp";
export fn utf8BufferToString(buf: &[]u8): &[]u8;
export fn escapeHash(allocator: std.mem.Allocator, str: &[]u8): ![]u8;
export class ParsedIdentifier {
    path: []u8,
    query: []u8,
    fragment: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseIdentifier(allocator: std.mem.Allocator, identifier: &[]u8): !ParsedIdentifier;
export fn dirname(path: &[]u8): &[]u8;
export fn getContext(allocator: std.mem.Allocator, resource: &[]u8): ![]u8;
export class LoaderSpec {
    request_str: (&[]u8)?,
    loader: (&[]u8)?,
    fragment: (&[]u8)?,
    loader_type: (&[]u8)?,
    options_str: (&[]u8)?,
    ident: (&[]u8)?,
    fn fromString(req: &[]u8): LoaderSpec;
}

export fn createLoaderObject(allocator: std.mem.Allocator, spec: LoaderSpec): !LoaderObject;
export fn formatLoaderRequest(allocator: std.mem.Allocator, obj: &LoaderObject): ![]u8;
export fn convertArgs(val: &mut LoaderValue, raw: bool);
export class LoaderContext {
    allocator: std.mem.Allocator,
    context: (&[]u8)?,
    loaderIndex: isize,
    loaders: []LoaderObject,
    resourcePath: &[]u8,
    resourceQuery: &[]u8,
    resourceFragment: &[]u8,
    requestCacheable: bool,
    fileDependencies: std.ArrayList([]const u8),
    contextDependencies: std.ArrayList([]const u8),
    missingDependencies: std.ArrayList([]const u8),
    fn init(allocator: std.mem.Allocator): LoaderContext;
    fn deinit(_: auto);
    fn cacheable(_: auto, flag: bool);
    fn addDependency(_: auto, file: &[]u8);
    fn dependency(_: auto, file: &[]u8);
    fn addContextDependency(_: auto, ctx: &[]u8);
    fn addMissingDependency(_: auto, ctx: &[]u8);
    fn getDependencies(): &[]&[]u8;
    fn getContextDependencies(): &[]&[]u8;
    fn getMissingDependencies(): &[]&[]u8;
    fn clearDependencies(_: auto);
    fn getResource(allocator: std.mem.Allocator): ![]u8;
    fn getRequest(allocator: std.mem.Allocator): ![]u8;
    fn getRemainingRequest(allocator: std.mem.Allocator): ![]u8;
    fn getCurrentRequest(allocator: std.mem.Allocator): ![]u8;
    fn getPreviousRequest(allocator: std.mem.Allocator): ![]u8;
    fn getQuery(): &[]u8;
}

export fn joinRequests(allocator: std.mem.Allocator, loaders: &[]LoaderObject, start: usize, end: usize, resource: &[]u8): ![]u8;
export class RunLoadersOptions {
    resource: &[]u8,
    loaders: &[]LoaderSpec,
    registry: &LoaderRegistry,
    readResource: ReadResourceFn?,
}

export class RunLoadersResult {
    result: LoaderValue,
    resourceBuffer: (&[]u8)?,
    cacheable: bool,
    fileDependencies: std.ArrayList([]const u8),
    contextDependencies: std.ArrayList([]const u8),
    missingDependencies: std.ArrayList([]const u8),
    err_msg: (&[]u8)?,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
}

export fn iterateNormalLoaders(ctx: &mut LoaderContext, initial: LoaderValue): LoaderExecResult;
export fn defaultReadResource(path: &[]u8): (&[]u8)?;
export fn runLoaders(allocator: std.mem.Allocator, options: RunLoadersOptions): !RunLoadersResult;
