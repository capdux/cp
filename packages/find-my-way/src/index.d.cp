// Type definitions for CP

import { HTTP_METHODS, isValidHttpMethod } from "./http_methods.cp";
import { safeDecodeURI, safeDecodeParam, normalizeLookupPath, collapseDuplicateSlashes, lowercasePath } from "./url_sanitizer.cp";
import { ConstraintStrategy } from "./strategies.cp";
import { ConstraintPair, Constrainer } from "./constrainer.cp";
import { RouteHandler, RouteHandlerFn, StorageError } from "./handler_storage.cp";
import { Node, NodeKind, SegmentSpec } from "./node.cp";
import { PrettyPrintOptions, prettyPrintTree, prettyPrintFlat } from "./pretty_print.cp";
import { CompilerStats, CompiledRouter } from "./compiler.cp";
export class RouterOptions {
    ignore_trailing_slash: bool,
    ignore_duplicate_slashes: bool,
    case_sensitive: bool,
    max_param_length: usize,
    use_semicolon_delimiter: bool,
    allow_unsafe_regex: bool,
    default_handler_id: usize?,
}

export class RouteOptions {
    constraints: &[]ConstraintPair,
    store: (&mut anyopaque)?,
    meta_label: (&[]u8)?,
}

export class ParamEntry {
    key: []u8,
    value: []u8,
}

export class FindResult {
    alloc: std.mem.Allocator,
    handler_id: usize,
    handler_fn: RouteHandlerFn?,
    store: (&mut anyopaque)?,
    route_path: &[]u8,
    method: &[]u8,
    querystring: []u8,
    params: std.ArrayList(ParamEntry),
    fn deinit(_: auto);
    fn getParam(key: &[]u8): (&[]u8)?;
    fn paramCount(): usize;
}

export class ParsedParamSegment {
    param_names: std.ArrayList([]u8),
    spec: SegmentSpec,
    label: []u8,
    consumed_len: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn commonPrefixLen(a: &[]u8, b: &[]u8): usize;
export fn isParamNameChar(c: u8): bool;
export fn parseParametricSegment(alloc: std.mem.Allocator, seg: &[]u8): !ParsedParamSegment;
export class Router {
    alloc: std.mem.Allocator,
    opts: RouterOptions,
    trees: std.StringHashMap(*Node),
    routes: std.ArrayList(*RouteHandler),
    constrainer: Constrainer,
    compiled: CompiledRouter,
    fn init(alloc: std.mem.Allocator, opts: RouterOptions): !Router;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn routeCount(): usize;
    fn addConstraintStrategy(_: auto, strategy: ConstraintStrategy): !void;
    fn hasConstraintStrategy(name: &[]u8): bool;
    fn getOrCreateRoot(_: auto, method: &[]u8): !&mut Node;
    fn on(_: auto, method: &[]u8, path: &[]u8, handler_id: usize, handler_fn: RouteHandlerFn?, route_opts: RouteOptions): !void;
    fn registerNormalized(_: auto, method: &[]u8, raw_path: &[]u8, handler_id: usize, handler_fn: RouteHandlerFn?, route_opts: RouteOptions): !void;
    fn insertRoute(_: auto, method: &[]u8, path: &[]u8, handler_id: usize, handler_fn: RouteHandlerFn?, route_opts: RouteOptions): !void;
    fn onMethods(_: auto, methods: &[]&[]u8, path: &[]u8, handler_id: usize, handler_fn: RouteHandlerFn?, route_opts: RouteOptions): !void;
    fn get(_: auto, path: &[]u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void;
    fn post(_: auto, path: &[]u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void;
    fn put(_: auto, path: &[]u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void;
    fn delete(_: auto, path: &[]u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void;
    fn patch(_: auto, path: &[]u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void;
    fn head(_: auto, path: &[]u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void;
    fn options(_: auto, path: &[]u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void;
    fn all(_: auto, path: &[]u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void;
    fn off(_: auto, method: &[]u8, path: &[]u8, constraints: &[]ConstraintPair): !bool;
    fn compile(_: auto): !CompilerStats;
    fn find(_: auto, method: &[]u8, raw_url: &[]u8, constraints: &[]ConstraintPair): !FindResult?;
    fn searchNode(_: auto, node: &mut Node, path: &[]u8, pos: usize, constraints: &[]ConstraintPair, captured: &mut std.ArrayList([]const u8)): !(&mut RouteHandler)?;
    fn hasRoute(_: auto, method: &[]u8, path: &[]u8, constraints: &[]ConstraintPair): bool;
    fn prettyPrint(alloc: std.mem.Allocator, opts: PrettyPrintOptions): ![]u8;
}

export fn insertStaticChunk(alloc: std.mem.Allocator, parent: &mut Node, chunk: &[]u8): !&mut Node;
export fn lowercaseStaticPortions(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export fn removeRouteInTree(node: &mut Node, path: &[]u8, constraints: &[]ConstraintPair, constrainer: &Constrainer, removed_any: &mut bool): !void;
