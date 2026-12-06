// Type definitions for CP

export enum RouteComparison {
    disjoint,
    equal,
    superset,
    subset,
    partial
}

export enum SegmentKind {
    static_seg,
    param_seg,
    wildcard_seg
}

export class FindOptions {
    params: bool,
    normalize: bool,
}

export class ParamEntry {
    key: []u8,
    value: []u8,
}

export class RouteParams {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ParamEntry),
    fn init(allocator: std.mem.Allocator): RouteParams;
    fn deinit(_: auto);
    fn get(name: &[]u8): (&[]u8)?;
    fn count(): usize;
    fn items(): &[]ParamEntry;
    fn set(_: auto, key: &[]u8, value: &[]u8, join_slash: bool): !void;
}

export class MatchedRoute {
    data: &[]u8,
    params: RouteParams?,
    fn deinit(_: auto);
}

export fn freeMatchedRoutes(allocator: std.mem.Allocator, list: []MatchedRoute);
export enum SegTokenKind {
    literal,
    param_any,
    param_digits,
    param_word,
    param_alpha,
    param_hex,
    param_charset,
    param_choices,
    star_any
}

export class SegToken {
    kind: SegTokenKind,
    name: []u8,
    pattern: []u8,
    optional: bool,
}

export class SegmentMatcher {
    source: []u8,
    tokens: std.ArrayListUnmanaged(SegToken),
    rank: f64,
    is_plain: bool,
    in_place: ([]u8)?,
    fn initEmpty(allocator: std.mem.Allocator): !SegmentMatcher;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn testSegment(segment: &[]u8): bool;
    fn extractParams(segment: &[]u8, params: &mut RouteParams, join_slash: bool): bool;
}

export fn charMatchesCharset(c: u8, spec: &[]u8): bool;
export fn sliceMatchesToken(tok: SegToken, slice: &[]u8): bool;
export fn matchTokens(tokens: &[]SegToken, tok_idx: usize, seg: &[]u8, seg_pos: usize, params: (&mut RouteParams)?, join_slash: bool): bool;
export class ParamMapEntry {
    index: i64,
    name: []u8,
    matcher: SegmentMatcher?,
    optional: bool,
    empty_or_plain: bool,
    in_place: ([]u8)?,
    join_slash: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SuffixInfo {
    wildcard_index: usize,
    length: usize,
}

export class MethodData {
    data: []u8,
    params_map: std.ArrayListUnmanaged(ParamMapEntry),
    route: []u8,
    suffix: SuffixInfo?,
    variant_token: u64,
    rank: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hasRegexParam(): bool;
    fn matcherForIndex(seg_idx: usize): (&SegmentMatcher)?;
}

export class MethodBucket {
    method: []u8,
    entries: std.ArrayListUnmanaged(MethodData),
}

export class StaticChild {
    key: []u8,
    node: &mut Node,
}

export class Node {
    key: []u8,
    static_children: std.ArrayListUnmanaged(StaticChild),
    param: (&mut Node)?,
    wildcard: (&mut Node)?,
    suffix: (&mut Node)?,
    has_suffix: bool,
    has_regex_param: bool,
    methods: std.ArrayListUnmanaged(MethodBucket),
    fn create(allocator: std.mem.Allocator, key: &[]u8): !&mut Node;
    fn destroyRecursive(_: auto, allocator: std.mem.Allocator);
    fn getStaticChild(seg: &[]u8): (&mut Node)?;
    fn getOrCreateStaticChild(_: auto, allocator: std.mem.Allocator, seg: &[]u8): !&mut Node;
    fn removeStaticChild(_: auto, allocator: std.mem.Allocator, seg: &[]u8);
    fn getMethodEntries(method: &[]u8): (&[]MethodData)?;
    fn getMethodBucketMut(_: auto, method: &[]u8): (&mut MethodBucket)?;
    fn appendMethodEntry(_: auto, allocator: std.mem.Allocator, method: &[]u8, entry: MethodData): !void;
    fn isEmpty(): bool;
}

export class StaticMapEntry {
    path: []u8,
    node: &mut Node,
}

export class RouterContext {
    allocator: std.mem.Allocator,
    root: &mut Node,
    static_map: std.ArrayListUnmanaged(StaticMapEntry),
    next_variant_token: u64,
    fn init(allocator: std.mem.Allocator): !RouterContext;
    fn deinit(_: auto);
    fn allocVariantToken(_: auto): u64;
    fn getStaticNode(path: &[]u8): (&mut Node)?;
    fn setStaticNode(_: auto, path: &[]u8, node: &mut Node): !void;
    fn removeStaticNode(_: auto, path: &[]u8);
}

export fn createRouter(allocator: std.mem.Allocator): !RouterContext;
export fn isAlphaChar(c: u8): bool;
export fn isDigitChar(c: u8): bool;
export fn isWordChar(c: u8): bool;
export fn isHexChar(c: u8): bool;
export fn toUpperAscii(allocator: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toGroupName(allocator: std.mem.Allocator, name: &[]u8): ![]u8;
export fn fromGroupName(allocator: std.mem.Allocator, key: &[]u8): ![]u8;
export fn formatUnnamedIndex(allocator: std.mem.Allocator, index: usize): ![]u8;
export fn needsLiteralEncode(c: u8): bool;
export fn encodeLiteral(allocator: std.mem.Allocator, text: &[]u8): ![]u8;
export fn absolutePattern(allocator: std.mem.Allocator, path: &[]u8): ![]u8;
export fn normalizePath(allocator: std.mem.Allocator, path: &[]u8): ![]u8;
export fn splitPath(allocator: std.mem.Allocator, path: &[]u8): ![]&[]u8;
export fn splitRouteOwned(allocator: std.mem.Allocator, path: &[]u8): ![][]u8;
export fn freeStringSlice(allocator: std.mem.Allocator, list: [][]u8);
export fn encodeEscapes(allocator: std.mem.Allocator, path: &[]u8): ![]u8;
export fn decodeEscapes(allocator: std.mem.Allocator, segment: &[]u8, prefix: &[]u8): ![]u8;
export fn checkConstraints(route: &[]u8): !void;
export fn isDotSeg(seg: &[]u8): u8;
export fn isPlainTextSegment(seg: &[]u8): bool;
export fn dotSegments(allocator: std.mem.Allocator, path: &[]u8): ![]u8;
export fn classifySegment(segment: &[]u8): SegmentKind;
export fn isPlainParamSegment(segment: &[]u8): bool;
export fn isValidParamName(name: &[]u8): bool;
export fn compileSegmentMatcher(allocator: std.mem.Allocator, segment: &[]u8, unnamed_start: usize, next_unnamed_out: &mut usize): !SegmentMatcher;
export class ClassifiedConstraint {
    kind: SegTokenKind,
    pat: &[]u8,
}

export fn classifyConstraintBody(inner: &[]u8): ClassifiedConstraint;
export fn findClosingParen(s: &[]u8, open_idx: usize): usize?;
export fn expandFirstGroup(allocator: std.mem.Allocator, path: &[]u8): !([][]u8)?;
export fn rewriteStarGroups(allocator: std.mem.Allocator, path: &[]u8): ![]u8;
export fn expandSegmentModifiers(allocator: std.mem.Allocator, segments: &[][]u8): !([][]u8)?;
export fn joinSegmentsExcept(allocator: std.mem.Allocator, segments: &[][]u8, skip_idx: usize): ![]u8;
export fn joinSegmentsReplace(allocator: std.mem.Allocator, segments: &[][]u8, rep_idx: usize, replacement: &[]u8): ![]u8;
export fn joinSegmentsAll(allocator: std.mem.Allocator, segments: &[][]u8): ![]u8;
export fn addRoute(ctx: &mut RouterContext, method: &[]u8, path: &[]u8, data: &[]u8): !void;
export fn addExpanded(ctx: &mut RouterContext, method: &[]u8, path: &[]u8, data: &[]u8, route_id: &[]u8, variant_tok: &mut u64): !void;
export fn insertSegments(ctx: &mut RouterContext, method: &[]u8, segments: &[][]u8, data: &[]u8, route_id: &[]u8, variant_tok: u64): !void;
export fn buildEncodedStaticKey(allocator: std.mem.Allocator, segments: &[][]u8): ![]u8;
export fn hasName(names: &[]&[]u8, candidate: &[]u8): bool;
export fn entryMatchesZero(entry: &MethodData): bool;
export fn buildMatchParams(allocator: std.mem.Allocator, segments: &[]&[]u8, entry: &MethodData, trailing_slash: bool): !RouteParams;
export fn joinConstSegments(allocator: std.mem.Allocator, segs: &[]&[]u8): ![]u8;
export fn entryMatchesRegexes(entry: &MethodData, segments: &[]&[]u8): bool;
export fn computeEntryWeight(entry: &MethodData, segments: &[]&[]u8, optional_only: bool): f64;
export fn selectMatcher(node: &Node, method: &[]u8, segments: &[]&[]u8, optional_only: bool): (&MethodData)?;
export fn lookupTree(node: &Node, method: &[]u8, segments: &[]&[]u8, index: usize): (&MethodData)?;
export fn collectSuffixMatches(allocator: std.mem.Allocator, node: &Node, method: &[]u8, segments: &[]&[]u8, start: usize, pos: i64, out: &mut std.ArrayListUnmanaged(*const MethodData)): !void;
export fn suffixEntryMatches(entry: &MethodData, segments: &[]&[]u8, start: usize, end_pos: usize): bool;
export fn collectAllMatches(allocator: std.mem.Allocator, node: &Node, method: &[]u8, segments: &[]&[]u8, index: usize, out: &mut std.ArrayListUnmanaged(*const MethodData)): !void;
export fn appendNodeMethodMatches(allocator: std.mem.Allocator, node: &Node, method: &[]u8, segments: &[]&[]u8, optional_only: bool, out: &mut std.ArrayListUnmanaged(*const MethodData)): !void;
export fn findRoute(ctx: &RouterContext, method: &[]u8, path: &[]u8, opts: FindOptions): !MatchedRoute?;
export fn findAllRoutes(ctx: &RouterContext, method: &[]u8, path: &[]u8, opts: FindOptions): ![]MatchedRoute;
export fn containsU64(haystack: &[]u64, needle: u64): bool;
export fn removeRoute(ctx: &mut RouterContext, method: &[]u8, path: &[]u8): !void;
export fn removeExpanded(ctx: &mut RouterContext, method: &[]u8, path: &[]u8, route_id: &[]u8): !void;
export fn removeAtNode(ctx: &mut RouterContext, node: &mut Node, method: &[]u8, segments: &[][]u8, index: usize, route_id: &[]u8, static_key: &[]u8, is_static: bool): !void;
export fn removeAtSuffix(ctx: &mut RouterContext, node: &mut Node, method: &[]u8, segments: &[][]u8, index: usize, stop: usize, route_id: &[]u8): !void;
export enum ShapeAtomKind {
    static_lit,
    any_non_empty,
    any_segment,
    constrained
}

export class ShapeAtom {
    kind: ShapeAtomKind,
    text: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !ShapeAtom;
}

export class RouteShape {
    prefix: std.ArrayListUnmanaged(ShapeAtom),
    has_wildcard: bool,
    wildcard_min: usize,
    wildcard_allows_empty: bool,
    suffix: std.ArrayListUnmanaged(ShapeAtom),
    fn init(): RouteShape;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn minLength(): usize;
    fn maxLength(): usize?;
    fn atomAt(total_len: usize, pos: usize): ShapeAtom?;
}

export fn freeRouteShapes(allocator: std.mem.Allocator, shapes: []RouteShape);
export fn routeToShapes(allocator: std.mem.Allocator, pattern: &[]u8): ![]RouteShape;
export fn collectShapesFromNode(allocator: std.mem.Allocator, node: &Node, edges: &mut std.ArrayListUnmanaged(ShapeAtom), out: &mut std.ArrayListUnmanaged(RouteShape)): !void;
export fn collectSuffixShapes(allocator: std.mem.Allocator, node: &Node, prefix_edges: &[]ShapeAtom, suf_edges: &mut std.ArrayListUnmanaged(ShapeAtom), out: &mut std.ArrayListUnmanaged(RouteShape)): !void;
export fn computeShapeForEntry(allocator: std.mem.Allocator, prefix_edges: &[]ShapeAtom, entry: &MethodData, has_wc: bool, rev_suffix_edges: (&[]ShapeAtom)?): !RouteShape;
export fn atomsCanOverlap(a: ShapeAtom, b: ShapeAtom): bool;
export fn atomSubsumes(sup: ShapeAtom, sub: ShapeAtom): bool;
export fn shapesOverlap(a: &RouteShape, b: &RouteShape): bool;
export fn shapeSubsumes(sup: &RouteShape, sub: &RouteShape): bool;
export fn anyShapeOverlap(a_list: &[]RouteShape, b_list: &[]RouteShape): bool;
export fn shapeListCovers(sup_list: &[]RouteShape, sub_list: &[]RouteShape): bool;
export fn routesOverlap(allocator: std.mem.Allocator, pattern_a: &[]u8, pattern_b: &[]u8): !bool;
export fn compareRoutes(allocator: std.mem.Allocator, pattern_a: &[]u8, pattern_b: &[]u8): !RouteComparison;
export fn findOverlappingRoutes(ctx: &RouterContext, method: &[]u8, pattern: &[]u8): ![]MatchedRoute;
export fn collectOverlappingNode(allocator: std.mem.Allocator, node: &Node, method: &[]u8, query_shapes: &[]RouteShape, edges: &mut std.ArrayListUnmanaged(ShapeAtom), seen_tokens: &mut std.ArrayListUnmanaged(u64), out: &mut std.ArrayListUnmanaged(MatchedRoute)): !void;
export fn collectOverlappingSuffix(allocator: std.mem.Allocator, node: &Node, method: &[]u8, query_shapes: &[]RouteShape, prefix_edges: &[]ShapeAtom, suf_edges: &mut std.ArrayListUnmanaged(ShapeAtom), seen_tokens: &mut std.ArrayListUnmanaged(u64), out: &mut std.ArrayListUnmanaged(MatchedRoute)): !void;
export fn collectOverlappingEntries(allocator: std.mem.Allocator, node: &Node, method: &[]u8, query_shapes: &[]RouteShape, prefix_edges: &[]ShapeAtom, has_wc: bool, rev_suffix_edges: (&[]ShapeAtom)?, seen_tokens: &mut std.ArrayListUnmanaged(u64), out: &mut std.ArrayListUnmanaged(MatchedRoute)): !void;
export fn checkBucketOverlaps(allocator: std.mem.Allocator, list: &[]MethodData, query_shapes: &[]RouteShape, prefix_edges: &[]ShapeAtom, has_wc: bool, rev_suffix_edges: (&[]ShapeAtom)?, seen_tokens: &mut std.ArrayListUnmanaged(u64), out: &mut std.ArrayListUnmanaged(MatchedRoute)): !void;
export fn routeNodeKeys(allocator: std.mem.Allocator, pattern: &[]u8): ![][]u8;
export fn pushUniqueKey(allocator: std.mem.Allocator, keys: &mut std.ArrayListUnmanaged([]u8), key: &[]u8): !void;
export fn collectNodeKeys(allocator: std.mem.Allocator, node: &Node, prefix: &[]u8, param_count: usize, keys: &mut std.ArrayListUnmanaged([]u8)): !void;
export fn collectSuffixKeys(allocator: std.mem.Allocator, node: &Node, wc_prefix: &[]u8, suffix_acc: &[]u8, param_count: usize, keys: &mut std.ArrayListUnmanaged([]u8)): !void;
export fn freeRouteNodeKeys(allocator: std.mem.Allocator, keys: [][]u8);
export fn appendEscapedRegexLiteral(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), lit: &[]u8): !void;
export fn routeToRegExp(allocator: std.mem.Allocator, route: &[]u8): ![]u8;
export fn emitComplexSegmentRegex(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), seg: &[]u8, unnamed_idx: &mut usize): !void;
export fn regExpToRoute(allocator: std.mem.Allocator, regexp_src: &[]u8): ![]u8;
