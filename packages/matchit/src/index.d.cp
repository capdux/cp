// Type definitions for CP

import { strEq } from "cap:ascii";
export fn writeByte(out: []u8, pos: usize, b: u8): usize;
export fn writeSlice(out: []u8, pos: usize, s: string): usize;
export fn writeBytes(out: []u8, pos: usize, src: &[]u8): usize;
export fn bytesEq(a: &[]u8, b: &[]u8): bool;
export fn bytesEndsWith(haystack: &[]u8, suffix: &[]u8): bool;
export fn strEndsWith(haystack: string, suffix: string): bool;
export trait Default {
    fn defaultValue(): Self;
}

export trait Display {
    fn fmtDisplay(out: []u8): usize;
}

export trait ErrorTrait {
    fn errorDescription(): string;
}

export trait DebugFmt {
    fn fmtDebug(out: []u8): usize;
}

export trait ByteSliceDeref {
    fn derefLen(): usize;
    fn derefByte(idx: usize): u8;
}

export trait ParamIterator {
    fn nextParam(_: auto): RouteParam?;
}

export trait ExactSizeIter {
    fn remainingLen(): usize;
}

export class RouteParam {
    key: string,
    value: string,
    fn empty(): RouteParam;
    fn keyStr(): string;
    fn valueStr(): string;
}

export class RouteMatch {
    matched: bool,
    handler_id: u32,
    params: [MAX_PARAMS]RouteParam,
    param_count: usize,
    fn param(key: string): string?;
}

export fn emptyParam(): RouteParam;
export fn noMatch(): RouteMatch;
export enum InsertErrorKind {
    Conflict = 0,
    InvalidParamSegment = 1,
    InvalidParam = 2,
    InvalidCatchAll = 3,
    CapacityExceeded = 4
}

export class InsertError {
    kind: InsertErrorKind,
    with_buf: [MAX_ROUTE_LEN]u8,
    with_len: usize,
    fn conflictBytes(bytes: &[]u8): InsertError;
    fn invalidParamSegment(): InsertError;
    fn invalidParam(): InsertError;
    fn invalidCatchAll(): InsertError;
    fn capacityExceeded(): InsertError;
    fn copyConflictWith(out: []u8): usize;
}

export enum MatchError {
    NotFound = 0
}

export class UnescapedRoute {
    inner: [MAX_ROUTE_LEN]u8,
    len: usize,
    escaped: [MAX_ESCAPED]usize,
    escaped_len: usize,
    fn empty(): UnescapedRoute;
    fn fromStr(raw: string): UnescapedRoute;
    fn isEmpty(): bool;
    fn byteLen(): usize;
    fn isEscaped(idx: usize): bool;
    fn splice(_: auto, start: usize, end: usize, replace: &[]u8);
    fn append(_: auto, other: UnescapedRoute);
    fn truncate(_: auto, to: usize);
    fn eqBytes(other: UnescapedRoute): bool;
    fn endsWithRoute(other: UnescapedRoute): bool;
    fn asRef(): UnescapedRef;
    fn sliceOwned(start: usize, end: usize): UnescapedRoute;
}

export class UnescapedRef {
    route: UnescapedRoute,
    start: usize,
    end: usize,
    fn byteLen(): usize;
    fn isEmpty(): bool;
    fn byteAt(idx: usize): u8;
    fn isEscaped(idx: usize): bool;
    fn sliceOff(offset: usize): UnescapedRef;
    fn sliceUntil(limit: usize): UnescapedRef;
    fn toOwned(): UnescapedRoute;
    fn eqRoute(other: UnescapedRoute): bool;
}

export class Params {
    items: [MAX_RADIX_PARAMS]RouteParam,
    count: usize,
    fn new(): Params;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isSmall(): bool;
    fn truncate(_: auto, n: usize);
    fn get(key: string): string?;
    fn push(_: auto, key: string, value: string);
    fn iter(): ParamsIter;
}

export class ParamsIter {
    params: Params,
    index: usize,
}

export class ParamName {
    buf: [MAX_PARAM_NAME]u8,
    len: usize,
    fn empty(): ParamName;
    fn fromBytes(src: &[]u8): ParamName;
    fn eqName(other: ParamName): bool;
}

export class ParamRemapping {
    names: [MAX_RADIX_PARAMS]ParamName,
    count: usize,
    fn new(): ParamRemapping;
    fn push(_: auto, name: ParamName);
    fn eqRemapping(other: ParamRemapping): bool;
}

export class WildcardResult {
    found: bool,
    has_err: bool,
    err: InsertError,
    start: usize,
    end: usize,
}

export fn findWildcard(path: UnescapedRef): WildcardResult;
export class NormalizeResult {
    has_err: bool,
    err: InsertError,
    route: UnescapedRoute,
    remapping: ParamRemapping,
}

export fn normalizeParams(input: UnescapedRoute): NormalizeResult;
export fn denormalizeParams(input: UnescapedRoute, params: ParamRemapping): UnescapedRoute;
export enum NodeType {
    Root = 0,
    Param = 1,
    CatchAll = 2,
    Static = 3
}

export class RadixNode {
    prefix: UnescapedRoute,
    priority: u32,
    wild_child: bool,
    indices: [MAX_CHILDREN]u8,
    indices_len: usize,
    node_type: NodeType,
    children: [MAX_CHILDREN]usize,
    children_len: usize,
    has_value: bool,
    value: u32,
    remapping: ParamRemapping,
    fn new(): RadixNode;
    fn addChild(_: auto, child_idx: usize): usize;
    fn pushIndex(_: auto, b: u8);
    fn findIndex(b: u8): usize?;
    fn removeChildSlot(_: auto, slot: usize): usize;
    fn removeIndexSlot(_: auto, slot: usize);
}

export class Skipped {
    node_idx: usize,
    path_offset: usize,
    params_len: usize,
}

export class Backtracker {
    stack: [MAX_BACKTRACK]Skipped,
    depth: usize,
    fn new(): Backtracker;
    fn pushSkipped(_: auto, node_idx: usize, path_offset: usize, params_len: usize);
    fn tryBacktrack(_: auto, full_path: string, current_offset: usize): Skipped?;
}

export class InsertResult {
    ok: bool,
    err: InsertError,
    fn success(): InsertResult;
    fn failure(err: InsertError): InsertResult;
}

export class Match {
    value: u32,
    params: Params,
}

export class MatchResult {
    ok: bool,
    matched: Match,
    err: MatchError,
    fn found(value: u32, params: Params): MatchResult;
    fn notFound(): MatchResult;
}

export class PriorityCheckResult {
    ok: bool,
    expected: u32,
    actual: u32,
}

export class RadixRouter {
    nodes: [MAX_RADIX_NODES]RadixNode,
    node_count: usize,
    route_count: usize,
    fn new(): RadixRouter;
    fn allocNode(_: auto): usize?;
    fn buildConflict(route: UnescapedRoute, prefix: UnescapedRef, current_idx: usize): InsertError;
    fn updateChildPriority(_: auto, parent_idx: usize, child_slot: usize): usize;
    fn insertRouteAt(_: auto, start_idx: usize, init_prefix: UnescapedRef, val: u32, remapping: ParamRemapping): InsertResult;
    fn insert(_: auto, route_str: string, val: u32): InsertResult;
    fn at(full_path: string): MatchResult;
    fn removeChildAt(_: auto, parent_idx: usize, slot: usize, remapping: ParamRemapping): u32?;
    fn remove(_: auto, route_str: string): u32?;
    fn len(): usize;
    fn checkNodePriorities(node_idx: usize): PriorityCheckResult;
    fn checkPriorities(): PriorityCheckResult;
    fn debugSummary(out: []u8): usize;
}

export enum SegKind {
    Static,
    Param,
    CatchAll
}

export class RouteSeg {
    kind: SegKind,
    text: string,
}

export class RouteEntry {
    active: bool,
    handler_id: u32,
    segs: [MAX_SEGS]RouteSeg,
    seg_count: usize,
}

export fn emptySeg(): RouteSeg;
export fn emptyEntry(): RouteEntry;
export fn segPriority(kind: SegKind): u8;
export fn parseRoutePattern(pattern: string, handler_id: u32): RouteEntry?;
export fn routesConflict(a: RouteEntry, b: RouteEntry): bool;
export fn routeBetterThan(cand: RouteEntry, best: RouteEntry): bool;
export fn matchEntry(entry: RouteEntry, path: string): RouteMatch?;
export class Router {
    routes: [MAX_ROUTES]RouteEntry,
    count: usize,
    fn init(): Router;
    fn new(): Router;
    fn insert(_: auto, pattern: string, handler_id: u32): bool;
    fn at(path: string): RouteMatch;
    fn remove(_: auto, pattern: string): u32?;
    fn routeCount(): usize;
}

