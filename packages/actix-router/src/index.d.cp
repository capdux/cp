// Type definitions for CP

export class AsciiBitmap {
    array: [16]u8,
    fn default(): AsciiBitmap;
    fn setBit(_: auto, ch: u8);
    fn bitAt(ch: u8): bool;
}

export fn hexPairToChar(d1: u8, d2: u8): u8?;
export class Quoter {
    protected_table: AsciiBitmap,
    fn new(_unused: &[]u8, protected: &[]u8): Quoter;
    fn defaultUrl(): Quoter;
    fn full(): Quoter;
    fn decodeNext(val: &[]u8): NextEscape?;
    fn requoteInto(val: &[]u8, dst: []u8): usize?;
    fn requote(val: &[]u8): ([]u8)?;
}

export class Url {
    raw_uri: &[]u8,
    decoded_buf: [1024]u8,
    decoded_len: usize,
    has_decoded: bool,
    fn new(uri_path: &[]u8): Url;
    fn newWithQuoter(uri_path: &[]u8, quoter: Quoter): Url;
    fn uri(): &[]u8;
    fn path(): &[]u8;
    fn update(_: auto, uri_path: &[]u8);
    fn updateWithQuoter(_: auto, uri_path: &[]u8, quoter: Quoter);
}

export fn sliceEq(a: &[]u8, b: &[]u8): bool;
export fn startsWith(s: &[]u8, prefix: &[]u8): bool;
export fn endsWith(s: &[]u8, suffix: &[]u8): bool;
export fn findByte(haystack: &[]u8, needle: u8): usize?;
export fn fnv1aHash(data: &[]u8): u64;
export fn insertSlash(path: &[]u8, dst: []u8): &[]u8;
export enum PatternsKind {
    Single,
    List
}

export class Patterns {
    kind: PatternsKind,
    items: [32]&[]u8,
    count: usize,
    fn single(pat: &[]u8): Patterns;
    fn emptyList(): Patterns;
    fn fromSlice(pats: &[]&[]u8): Patterns;
    fn isEmpty(): bool;
    fn len(): usize;
    fn first(): (&[]u8)?;
    fn get(idx: usize): (&[]u8)?;
    fn iter(): PatternIter;
    fn eq(other: Patterns): bool;
    fn hash(): u64;
}

export class PatternIter {
    patterns: Patterns,
    idx: usize,
    fn next(_: auto): (&[]u8)?;
    fn remaining(): usize;
}

export trait ResourcePath {
    fn path(): &[]u8;
}

export enum PathItemKind {
    Static,
    Segment
}

export class PathItem {
    kind: PathItemKind,
    static_val: &[]u8,
    start: u16,
    end: u16,
    fn default(): PathItem;
    fn staticItem(val: &[]u8): PathItem;
    fn segment(start: u16, end: u16): PathItem;
}

export class PathSegment {
    name: &[]u8,
    item: PathItem,
    fn empty(): PathSegment;
}

export fn clampToCharBoundary(path: &[]u8, idx_in: u16): u16;
export class PathParam {
    name: &[]u8,
    value: &[]u8,
}

export class Path {
    raw_path: &[]u8,
    skip_pos: u16,
    segments: [32]PathSegment,
    seg_count: usize,
    fn new(path_str: &[]u8): Path;
    fn default(): Path;
    fn asStr(): &[]u8;
    fn unprocessed(): &[]u8;
    fn set(_: auto, new_path: &[]u8);
    fn reset(_: auto);
    fn skip(_: auto, n: u16);
    fn add(_: auto, name: &[]u8, item: PathItem);
    fn addStatic(_: auto, name: &[]u8, value: &[]u8);
    fn updateWithReindex(_: auto, new_path: &[]u8, reindex_fn: (u16) => u16);
    fn isEmpty(): bool;
    fn segmentCount(): usize;
    fn at(idx: usize): (&[]u8)?;
    fn nameAt(idx: usize): (&[]u8)?;
    fn get(name: &[]u8): (&[]u8)?;
    fn query(key: &[]u8): &[]u8;
    fn iter(): PathIter;
}

export class PathIter {
    path_ref: Path,
    idx: usize,
    fn next(_: auto): PathParam?;
}

export enum DeErrorKind {
    Ok,
    WrongParamCount,
    MissingParam,
    ParseError,
    UnsupportedType,
    BufferTooSmall
}

export class BoolDeResult {
    ok: bool,
    value: bool,
    err: DeErrorKind,
    fn success(v: bool): BoolDeResult;
    fn failure(e: DeErrorKind): BoolDeResult;
}

export class I64DeResult {
    ok: bool,
    value: i64,
    err: DeErrorKind,
    fn success(v: i64): I64DeResult;
    fn failure(e: DeErrorKind): I64DeResult;
}

export class U64DeResult {
    ok: bool,
    value: u64,
    err: DeErrorKind,
    fn success(v: u64): U64DeResult;
    fn failure(e: DeErrorKind): U64DeResult;
}

export class F64DeResult {
    ok: bool,
    value: f64,
    err: DeErrorKind,
    fn success(v: f64): F64DeResult;
    fn failure(e: DeErrorKind): F64DeResult;
}

export fn parseBool(s: &[]u8): BoolDeResult;
export fn parseU64(s: &[]u8): U64DeResult;
export fn parseI64(s: &[]u8): I64DeResult;
export fn parseF64(s: &[]u8): F64DeResult;
export class PathDeserializer {
    path: Path,
    fn new(path: Path): PathDeserializer;
    fn decodeValue(raw: &[]u8, dst: []u8): (&[]u8)?;
    fn deserializeBool(): BoolDeResult;
    fn deserializeBoolAt(idx: usize): BoolDeResult;
    fn deserializeBoolByName(name: &[]u8): BoolDeResult;
    fn deserializeI64(): I64DeResult;
    fn deserializeI64At(idx: usize): I64DeResult;
    fn deserializeI64ByName(name: &[]u8): I64DeResult;
    fn deserializeU64(): U64DeResult;
    fn deserializeU64At(idx: usize): U64DeResult;
    fn deserializeU64ByName(name: &[]u8): U64DeResult;
    fn deserializeF64(): F64DeResult;
    fn deserializeF64At(idx: usize): F64DeResult;
    fn deserializeF64ByName(name: &[]u8): F64DeResult;
    fn deserializeStringByName(name: &[]u8, dst: []u8): usize?;
    fn deserializeStringAt(idx: usize, dst: []u8): usize?;
}

export fn regexIsFullMatch(pattern: &[]u8, text: &[]u8): bool;
export fn regexFindCandidates(pattern: &[]u8, text: &[]u8, start: usize, out_ends: []usize): usize;
export enum PatternSegmentKind {
    Const,
    Var,
    Tail
}

export class PatternSegment {
    kind: PatternSegmentKind,
    text: &[]u8,
    regex_pat: &[]u8,
    fn empty(): PatternSegment;
    fn constSeg(val: &[]u8): PatternSegment;
    fn varSeg(name: &[]u8, regex_pat: &[]u8): PatternSegment;
    fn tailSeg(name: &[]u8): PatternSegment;
}

export class CompiledPattern {
    raw: &[]u8,
    is_static: bool,
    has_tail: bool,
    segments: [36]PatternSegment,
    seg_count: usize,
    dyn_count: usize,
    valid: bool,
    fn empty(): CompiledPattern;
    fn compile(pattern: &[]u8): CompiledPattern;
    fn staticMatch(path: &[]u8, is_prefix: bool): usize?;
    fn matchFrom(seg_idx: usize, path: &[]u8, pos: usize, is_prefix: bool, cap_names: &mut [16]&[]u8, cap_items: &mut [16]PathItem, cap_idx: usize): usize?;
}

export class ParamPair {
    key: &[]u8,
    val: &[]u8,
}

export class ResourceDef {
    id_val: u16,
    name_val: (&[]u8)?,
    patterns_val: Patterns,
    is_prefix_val: bool,
    compiled: [32]CompiledPattern,
    compiled_count: usize,
    owned_buf: [1024]u8,
    owned_len: usize,
    fn construct(pats: Patterns, is_prefix: bool): ResourceDef;
    fn new(path: &[]u8): ResourceDef;
    fn fromList(paths: &[]&[]u8): ResourceDef;
    fn prefix(path: &[]u8): ResourceDef;
    fn prefixList(paths: &[]&[]u8): ResourceDef;
    fn rootPrefix(path: &[]u8): ResourceDef;
    fn id(): u16;
    fn setId(_: auto, id_in: u16);
    fn name(): (&[]u8)?;
    fn setName(_: auto, name_in: &[]u8);
    fn isPrefix(): bool;
    fn pattern(): (&[]u8)?;
    fn patternIter(): PatternIter;
    fn join(other: ResourceDef): ResourceDef;
    fn isMatch(path: &[]u8): bool;
    fn findMatch(path: &[]u8): usize?;
    fn captureMatchInfo(path: &mut Path): bool;
    fn captureMatchInfoFn(path: &mut Path, check_fn: (Path) => bool): bool;
    fn resourcePathFromSlice(dst: []u8, values: &[]&[]u8): usize?;
    fn resourcePathFromPairs(dst: []u8, pairs: &[]ParamPair): usize?;
    fn eq(other: ResourceDef): bool;
    fn hash(): u64;
}

export class ResourceId {
    id: u16,
    fn new(id_val: u16): ResourceId;
    fn eq(other: ResourceId): bool;
}

export class RouteEntry {
    rdef: ResourceDef,
    value: T,
    context: U,
}

export class RouteMatch {
    value: T,
    resource_id: ResourceId,
    route_index: usize,
}

export class Router {
    routes: [128]RouteEntry<T, U>,
    count: usize,
    fn build(): RouterBuilder<T, U>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn recognize(path: &mut Path): RouteMatch<T>?;
    fn recognizeFn(path: &mut Path, check_fn: (Path, U) => bool): RouteMatch<T>?;
}

export class RouterBuilder {
    routes: [128]RouteEntry<T, U>,
    count: usize,
    fn new(): RouterBuilder<T, U>;
    fn push(_: auto, rdef: ResourceDef, val: T, ctx: U): usize?;
    fn path(_: auto, pat: &[]u8, val: T, ctx: U): usize?;
    fn prefix(_: auto, pfx: &[]u8, val: T, ctx: U): usize?;
    fn setRouteId(_: auto, idx: usize, id_val: u16);
    fn setRouteName(_: auto, idx: usize, name_val: &[]u8);
    fn finish(): Router<T, U>;
}

