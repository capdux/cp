// Type definitions for CP

export enum UriErrorKind {
    None,
    Parse,
    ParseReference,
    Resolve
}

export class UriError {
    kind: UriErrorKind,
    uri: &[]u8,
    base: &[]u8,
    detail: &[]u8,
    fn parse(uri: &[]u8, detail: &[]u8): UriError;
    fn parseReference(uri: &[]u8, detail: &[]u8): UriError;
    fn resolve(uri: &[]u8, base: &[]u8, detail: &[]u8): UriError;
    fn isReference(): bool;
    fn isResolve(): bool;
    fn isParse(): bool;
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
    fn equals(other: UriError): bool;
}

export enum RefErrorKind {
    None,
    Unretrievable,
    PointerToNowhere,
    InvalidPercentEncoding,
    InvalidArrayIndex,
    NoSuchAnchor,
    InvalidAnchor,
    InvalidUri,
    UnknownSpecification,
    CircularMetaschema,
    CannotDetermineSpecification,
    OutOfMemory
}

export class RefError {
    kind: RefErrorKind,
    uri: &[]u8,
    pointer: &[]u8,
    index: &[]u8,
    anchor: &[]u8,
    specification: &[]u8,
    detail: &[]u8,
    uri_err: UriError,
    fn none(): RefError;
    fn unretrievable(uri: &[]u8, source: &[]u8): RefError;
    fn pointerToNowhere(ptr: &[]u8): RefError;
    fn invalidPercentEncoding(ptr: &[]u8, detail: &[]u8): RefError;
    fn invalidArrayIndex(ptr: &[]u8, index: &[]u8, detail: &[]u8): RefError;
    fn noSuchAnchor(anchor_name: &[]u8): RefError;
    fn invalidAnchor(anchor_name: &[]u8): RefError;
    fn invalidUri(ue: UriError): RefError;
    fn uriParsingError(uri: &[]u8, detail: &[]u8): RefError;
    fn uriReferenceParsingError(uri: &[]u8, detail: &[]u8): RefError;
    fn uriResolvingError(uri: &[]u8, base: &[]u8, detail: &[]u8): RefError;
    fn unknownSpecification(spec_uri: &[]u8): RefError;
    fn circularMetaschema(uri: &[]u8): RefError;
    fn cannotDetermineSpecification(detail: &[]u8): RefError;
    fn outOfMemory(): RefError;
    fn isNone(): bool;
    fn isUnretrievable(): bool;
    fn isPointerToNowhere(): bool;
    fn isInvalidPercentEncoding(): bool;
    fn isInvalidArrayIndex(): bool;
    fn isNoSuchAnchor(): bool;
    fn isInvalidAnchor(): bool;
    fn isInvalidUri(): bool;
    fn isUnknownSpecification(): bool;
    fn isCircularMetaschema(): bool;
    fn isCannotDetermineSpecification(): bool;
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
    fn equals(other: RefError): bool;
}

export class VoidResult {
    ok: bool,
    err: RefError,
    fn success(): VoidResult;
    fn failure(e: RefError): VoidResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class FragmentSplit {
    uri: &[]u8,
    fragment: &[]u8,
    has_fragment: bool,
}

export fn splitFragment(input: &[]u8): FragmentSplit;
export fn trimTrailingHash(input: &[]u8): &[]u8;
export fn stripFragmentStr(input: &[]u8): &[]u8;
export class UriRef {
    raw: &[]u8,
    scheme: &[]u8,
    authority: &[]u8,
    path: &[]u8,
    query: &[]u8,
    fragment: &[]u8,
    has_scheme: bool,
    has_authority: bool,
    has_query: bool,
    has_fragment: bool,
    fn parse(input: &[]u8): UriRefResult;
    fn hasScheme(): bool;
    fn isAbsolute(): bool;
    fn hasAuthority(): bool;
    fn hasQuery(): bool;
    fn hasFragment(): bool;
    fn asStr(): &[]u8;
    fn stripFragment(): UriRef;
    fn equals(other: UriRef): bool;
    fn recompose(allocator: std.mem.Allocator): ![]u8;
}

export class UriRefResult {
    ok: bool,
    value: UriRef,
    err: RefError,
    fn success(v: UriRef): UriRefResult;
    fn failure(e: RefError): UriRefResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class UriStringResult {
    ok: bool,
    value: []u8,
    err: RefError,
    fn success(v: []u8): UriStringResult;
    fn failure(e: RefError): UriStringResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn parseUriRef(input: &[]u8): UriRefResult;
export fn parseUri(input: &[]u8): UriRefResult;
export fn normalizeUri(allocator: std.mem.Allocator, input: &[]u8): UriStringResult;
export fn resolveAgainst(allocator: std.mem.Allocator, base_str: &[]u8, ref_str: &[]u8): UriStringResult;
export fn fromStr(allocator: std.mem.Allocator, input: &[]u8): UriStringResult;
export fn percentDecodeUtf8(allocator: std.mem.Allocator, original_pointer: &[]u8, input: &[]u8): UriStringResult;
export fn percentEncodeFragment(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn percentEncodePath(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn percentEncode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn percentDecodeAlloc(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export enum SegmentKind {
    Key,
    Index
}

export class Segment {
    kind: SegmentKind,
    key: &[]u8,
    index: usize,
    owned_key: bool,
    fn fromKey(k: &[]u8): Segment;
    fn fromOwnedKey(k: &[]u8): Segment;
    fn fromIndex(idx: usize): Segment;
    fn isKey(): bool;
    fn isIndex(): bool;
    fn asKey(): (&[]u8)?;
    fn asIndex(): usize?;
    fn equalsKey(k: &[]u8): bool;
    fn equals(other: Segment): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SegmentIter {
    items: &[]Segment,
    pos: usize,
    fn init(items: &[]Segment): SegmentIter;
    fn next(_: auto): Segment?;
    fn peek(): Segment?;
    fn remaining(): usize;
    fn hasNext(): bool;
    fn reset(_: auto);
}

export class Segments {
    allocator: std.mem.Allocator,
    items: std.ArrayList(Segment),
    fn init(allocator: std.mem.Allocator): Segments;
    fn deinit(_: auto);
    fn push(_: auto, seg: Segment): !void;
    fn pushKey(_: auto, key: &[]u8): !void;
    fn pushKeyCopy(_: auto, key: &[]u8): !void;
    fn pushIndex(_: auto, idx: usize): !void;
    fn pop(_: auto): Segment?;
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(idx: usize): Segment?;
    fn asSlice(): &[]Segment;
    fn iter(): SegmentIter;
    fn clone(allocator: std.mem.Allocator): !Segments;
    fn equals(other: Segments): bool;
}

export enum LocationSegmentKind {
    Key,
    Index
}

export class LocationSegment {
    kind: LocationSegmentKind,
    key: &[]u8,
    index: usize,
    owned_key: bool,
    fn fromKey(k: &[]u8): LocationSegment;
    fn fromOwnedKey(k: &[]u8): LocationSegment;
    fn fromIndex(idx: usize): LocationSegment;
    fn isKey(): bool;
    fn isIndex(): bool;
    fn asKey(): (&[]u8)?;
    fn asIndex(): usize?;
    fn equals(other: LocationSegment): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Location {
    allocator: std.mem.Allocator,
    segments: std.ArrayList(LocationSegment),
    fn init(allocator: std.mem.Allocator): Location;
    fn deinit(_: auto);
    fn push(_: auto, seg: LocationSegment): !void;
    fn pushKey(_: auto, key: &[]u8): !void;
    fn pushKeyBorrowed(_: auto, key: &[]u8): !void;
    fn pushIndex(_: auto, idx: usize): !void;
    fn pop(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(idx: usize): LocationSegment?;
    fn last(): LocationSegment?;
    fn asSlice(): &[]LocationSegment;
    fn toPointerString(allocator: std.mem.Allocator): ![]u8;
    fn toFragmentString(allocator: std.mem.Allocator): ![]u8;
    fn clone(allocator: std.mem.Allocator): !Location;
    fn equals(other: Location): bool;
}

export fn firstEscape(bytes: &[]u8): usize?;
export fn writeEscapedStr(allocator: std.mem.Allocator, buffer: &mut std.ArrayList(u8), value: &[]u8): !void;
export fn writeIndex(allocator: std.mem.Allocator, buffer: &mut std.ArrayList(u8), idx: usize): !void;
export fn escapePathSegment(allocator: std.mem.Allocator, value: &[]u8): ![]u8;
export fn parseIndex(s: &[]u8): usize?;
export fn unescapeSegment(allocator: std.mem.Allocator, segment: &[]u8): ![]u8;
export fn escapeSegment(allocator: std.mem.Allocator, segment: &[]u8): ![]u8;
export fn keyEqualsEscapedToken(key: &[]u8, token: &[]u8): bool;
export enum ParsedPointerSegmentKind {
    Key,
    Index
}

export class ParsedPointerSegment {
    kind: ParsedPointerSegmentKind,
    key: &[]u8,
    index: usize,
    owned_key: bool,
    fn fromKey(k: &[]u8): ParsedPointerSegment;
    fn fromOwnedKey(k: &[]u8): ParsedPointerSegment;
    fn fromIndex(idx: usize): ParsedPointerSegment;
    fn isKey(): bool;
    fn isIndex(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn step(target: JsonValue): JsonValue?;
    fn equals(other: ParsedPointerSegment): bool;
}

export class JsonPointer {
    allocator: std.mem.Allocator,
    segments: std.ArrayList(ParsedPointerSegment),
    fn init(allocator: std.mem.Allocator): JsonPointer;
    fn deinit(_: auto);
    fn fromJsonPointer(allocator: std.mem.Allocator, ptr: &[]u8): JsonPointer?;
    fn fromLocation(allocator: std.mem.Allocator, loc: Location): !JsonPointer;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(idx: usize): ParsedPointerSegment?;
    fn lookup(document: JsonValue): JsonValue?;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn clone(allocator: std.mem.Allocator): !JsonPointer;
    fn equals(other: JsonPointer): bool;
}

export fn pointerResolve(document: JsonValue, ptr: &[]u8): JsonValue?;
export fn resolvePointerOnValue(document: JsonValue, ptr: &[]u8): JsonValue?;
export class ListIter {
    items: &[]&[]u8,
    pos: usize,
    limit: usize,
    fn init(items: &[]&[]u8): ListIter;
    fn initTake(items: &[]&[]u8, count: usize): ListIter;
    fn next(_: auto): (&[]u8)?;
    fn peek(): (&[]u8)?;
    fn remaining(): usize;
    fn reset(_: auto);
}

export class List {
    allocator: std.mem.Allocator,
    items: []&[]u8,
    fn init(allocator: std.mem.Allocator): List;
    fn deinit(_: auto);
    fn isEmpty(): bool;
    fn len(): usize;
    fn head(): (&[]u8)?;
    fn get(idx: usize): (&[]u8)?;
    fn pushFront(value: &[]u8): !List;
    fn clone(): !List;
    fn iter(): ListIter;
    fn asSlice(): &[]&[]u8;
    fn contains(uri: &[]u8): bool;
    fn equals(other: List): bool;
    fn prefixBefore(tail: List): ListIter?;
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
}

export fn SmallMapEntry(comptime V: type): type;
export fn SmallMap(comptime V: type): type;
export class CachedUriResult {
    ok: bool,
    uri: &[]u8,
    err: RefError,
    fn success(u: &[]u8): CachedUriResult;
    fn failure(e: RefError): CachedUriResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class UriCache {
    allocator: std.mem.Allocator,
    entries: std.StringHashMap([]const u8),
    hits: usize,
    misses: usize,
    fn init(allocator: std.mem.Allocator): UriCache;
    fn withCapacity(allocator: std.mem.Allocator, capacity: usize): !UriCache;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn resolveAgainst(_: auto, base_uri: &[]u8, reference: &[]u8): CachedUriResult;
    fn get(base_uri: &[]u8, reference: &[]u8): (&[]u8)?;
    fn clone(allocator: std.mem.Allocator): !UriCache;
    fn intoShared(self_val: UriCache): SharedUriCache;
}

export class SharedUriCache {
    inner: UriCache,
    fn init(allocator: std.mem.Allocator): SharedUriCache;
    fn fromCache(cache: UriCache): SharedUriCache;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn hits(): usize;
    fn misses(): usize;
    fn resolveAgainstMut(_: auto, base_uri: &[]u8, reference: &[]u8): CachedUriResult;
    fn resolveAgainstAlloc(allocator: std.mem.Allocator, base_uri: &[]u8, reference: &[]u8): UriStringResult;
    fn clone(allocator: std.mem.Allocator): !SharedUriCache;
}

export enum VocabularyKind {
    Core,
    Applicator,
    Unevaluated,
    Validation,
    Metadata,
    Format,
    FormatAnnotation,
    FormatAssertion,
    Content,
    Custom
}

export class Vocabulary {
    kind: VocabularyKind,
    custom_uri: &[]u8,
    owned_uri: bool,
    fn core(): Vocabulary;
    fn applicator(): Vocabulary;
    fn unevaluated(): Vocabulary;
    fn validation(): Vocabulary;
    fn metadata(): Vocabulary;
    fn formatVocab(): Vocabulary;
    fn formatAnnotation(): Vocabulary;
    fn formatAssertion(): Vocabulary;
    fn content(): Vocabulary;
    fn custom(uri: &[]u8): Vocabulary;
    fn parse(allocator: std.mem.Allocator, s: &[]u8): VocabularyResult;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn name(): &[]u8;
    fn equals(other: Vocabulary): bool;
}

export class VocabularyResult {
    ok: bool,
    value: Vocabulary,
    err: RefError,
    fn success(v: Vocabulary): VocabularyResult;
    fn failure(e: RefError): VocabularyResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class VocabularySet {
    allocator: std.mem.Allocator,
    known: u16,
    custom: std.ArrayList([]const u8),
    fn init(allocator: std.mem.Allocator): VocabularySet;
    fn fromKnown(allocator: std.mem.Allocator, known: u16): VocabularySet;
    fn deinit(_: auto);
    fn add(_: auto, vocab: Vocabulary): !void;
    fn contains(vocab: Vocabulary): bool;
    fn containsKind(kind: VocabularyKind): bool;
    fn customUris(): &[]&[]u8;
    fn isEmpty(): bool;
    fn len(): usize;
    fn clone(allocator: std.mem.Allocator): !VocabularySet;
    fn equals(other: VocabularySet): bool;
    fn formatDebug(allocator: std.mem.Allocator): ![]u8;
}

export class VocabularyFindResult {
    ok: bool,
    has_value: bool,
    value: VocabularySet,
    err: RefError,
    fn some(v: VocabularySet): VocabularyFindResult;
    fn none(): VocabularyFindResult;
    fn failure(e: RefError): VocabularyFindResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn findVocabularies(allocator: std.mem.Allocator, document: JsonValue): VocabularyFindResult;
export fn dollarId(contents: JsonValue): (&[]u8)?;
export fn legacyDollarId(contents: JsonValue): (&[]u8)?;
export fn legacyId(contents: JsonValue): (&[]u8)?;
export enum Children {
    None,
    Single,
    Array,
    Object,
    ObjectOfObjects
}

export class ObjectAnalysis {
    id: (&[]u8)?,
    has_anchor: bool,
    dollar_ref: (&[]u8)?,
    meta_schema: (&[]u8)?,
}

export class ChildEntry {
    keyword: &[]u8,
    has_segment: bool,
    segment: LocationSegment,
    value: JsonValue,
}

export fn isIgnoredConditionalBranch(contents: JsonValue, key: &[]u8): bool;
export fn analyzeObjectModern(contents: JsonValue, dynamic_anchor: bool): ObjectAnalysis;
export fn analyzeObjectClassic(contents: JsonValue, id_key: &[]u8): ObjectAnalysis;
export fn strSliceContains(haystack: &[]&[]u8, needle: &[]u8): bool;
export fn isSubschemaWithItemsAndDependencies(segments: Segments, contents: JsonValue, in_value: &[]&[]u8, in_child: &[]&[]u8): bool;
export fn collectSubresources(allocator: std.mem.Allocator, contents: JsonValue, childrenFn: (&[]u8, JsonValue) => Children): ![]JsonValue;
export fn collectChildEntries(allocator: std.mem.Allocator, contents: JsonValue, childrenFn: (&[]u8, JsonValue) => Children): ![]ChildEntry;
export enum Draft {
    Draft4,
    Draft6,
    Draft7,
    Draft201909,
    Draft202012,
    Unknown
}

export enum AnchorKind {
    Default,
    Dynamic
}

export class Anchor {
    kind: AnchorKind,
    name: &[]u8,
    contents: JsonValue,
    draft: Draft,
    fn initDefault(name: &[]u8, contents: JsonValue, draft: Draft): Anchor;
    fn initDynamic(name: &[]u8, contents: JsonValue, draft: Draft): Anchor;
    fn isDefault(): bool;
    fn isDynamic(): bool;
    fn getName(): &[]u8;
    fn getContents(): JsonValue;
    fn getDraft(): Draft;
    fn equals(other: Anchor): bool;
}

export class DynamicAnchor {
    name: &[]u8,
    contents: JsonValue,
    draft: Draft,
    fn init(name: &[]u8, contents: JsonValue, draft: Draft): DynamicAnchor;
    fn toAnchor(): Anchor;
}

export class AnchorKey {
    uri: &[]u8,
    name: &[]u8,
    fn init(uri: &[]u8, name: &[]u8): AnchorKey;
    fn equals(other: AnchorKey): bool;
}

export class AnchorResult {
    ok: bool,
    value: Anchor,
    err: RefError,
    fn success(a: Anchor): AnchorResult;
    fn failure(e: RefError): AnchorResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class AnchorList {
    items: [2]Anchor,
    count: usize,
    pos: usize,
    fn empty(): AnchorList;
    fn one(a: Anchor): AnchorList;
    fn two(a: Anchor, b: Anchor): AnchorList;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(idx: usize): Anchor?;
    fn asSlice(): &[]Anchor;
    fn next(_: auto): Anchor?;
    fn reset(_: auto);
}

export fn isValidAnchorName(name: &[]u8): bool;
export fn anchor(draft: Draft, contents: JsonValue): AnchorList;
export fn anchor2019(draft: Draft, contents: JsonValue): AnchorList;
export fn legacyAnchorInDollarId(draft: Draft, contents: JsonValue): AnchorList;
export fn legacyAnchorInId(draft: Draft, contents: JsonValue): AnchorList;
export fn anchorsIn(draft: Draft, contents: JsonValue): AnchorList;
export class InnerResource {
    contents: JsonValue,
    draft: Draft,
    fn init(contents: JsonValue, draft: Draft): InnerResource;
    fn getContents(): JsonValue;
    fn getDraft(): Draft;
    fn id(): (&[]u8)?;
    fn equals(other: InnerResource): bool;
}

export class Resource {
    contents: JsonValue,
    draft: Draft,
    fn init(contents: JsonValue, draft: Draft): Resource;
    fn fromContents(contents: JsonValue): Resource;
    fn withDraft(contents: JsonValue, draft: Draft): Resource;
    fn getContents(): JsonValue;
    fn getDraft(): Draft;
    fn id(): (&[]u8)?;
    fn subresources(allocator: std.mem.Allocator): ![]JsonValue;
    fn anchors(): AnchorList;
    fn pointer(ptr: &[]u8): JsonValue?;
    fn asRef(): ResourceRef;
    fn intoInner(): InnerResource;
    fn equals(other: Resource): bool;
}

export class ResourceRef {
    contents: JsonValue,
    draft: Draft,
    fn init(contents: JsonValue, draft: Draft): ResourceRef;
    fn fromContents(contents: JsonValue): ResourceRef;
    fn withDraft(contents: JsonValue, draft: Draft): ResourceRef;
    fn getContents(): JsonValue;
    fn getDraft(): Draft;
    fn id(): (&[]u8)?;
    fn subresources(allocator: std.mem.Allocator): ![]JsonValue;
    fn anchors(): AnchorList;
    fn pointer(ptr: &[]u8): JsonValue?;
    fn toOwned(): Resource;
    fn equals(other: ResourceRef): bool;
}

export fn createResource(draft: Draft, contents: JsonValue): Resource;
export fn createResourceRef(draft: Draft, contents: JsonValue): ResourceRef;
export class RetrieveResult {
    ok: bool,
    value: JsonValue,
    err_msg: &[]u8,
    fn success(val: JsonValue): RetrieveResult;
    fn failure(msg: &[]u8): RetrieveResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class DefaultRetriever {
    fn init(): DefaultRetriever;
    fn retrieve(allocator: std.mem.Allocator, uri: &[]u8): RetrieveResult;
}

export class MapRetriever {
    allocator: std.mem.Allocator,
    values: std.StringHashMap(JsonValue),
    json_sources: std.StringHashMap([]const u8),
    fn init(allocator: std.mem.Allocator): MapRetriever;
    fn deinit(_: auto);
    fn insertValue(_: auto, uri: &[]u8, val: JsonValue): !void;
    fn insertJson(_: auto, uri: &[]u8, json_src: &[]u8): !void;
    fn contains(uri: &[]u8): bool;
    fn len(): usize;
    fn retrieve(allocator: std.mem.Allocator, uri: &[]u8): RetrieveResult;
}

export enum RetrieverKind {
    Default,
    Fn,
    CtxFn,
    Map
}

export class Retriever {
    kind: RetrieverKind,
    func: RetrieveFn?,
    ctx_func: RetrieveCtxFn?,
    ctx: usize,
    map_ptr: (&MapRetriever)?,
    fn defaultRetriever(): Retriever;
    fn fromFn(f: RetrieveFn): Retriever;
    fn fromCtxFn(ctx: usize, f: RetrieveCtxFn): Retriever;
    fn fromMap(m: &MapRetriever): Retriever;
    fn isDefault(): bool;
    fn retrieve(allocator: std.mem.Allocator, uri: &[]u8): RetrieveResult;
    fn retrieveOrErr(allocator: std.mem.Allocator, uri: &[]u8): RetrieveOrErrResult;
}

export class RetrieveOrErrResult {
    ok: bool,
    value: JsonValue,
    err: RefError,
    fn success(v: JsonValue): RetrieveOrErrResult;
    fn failure(e: RefError): RetrieveOrErrResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class MetaSchemaEntry {
    uri: &[]u8,
    draft: Draft,
    json_src: &[]u8,
}

export fn metasForDraft(draft: Draft): &[]MetaSchemaEntry;
export fn allMetaSchemas(): &[]MetaSchemaEntry;
export fn findMetaSchemaEntry(uri: &[]u8): MetaSchemaEntry?;
export fn parseMetaSchema(allocator: std.mem.Allocator, uri: &[]u8): JsonValue?;
export fn bundledMetaSchemaDraft(uri: &[]u8): Draft?;
export enum PendingResourceKind {
    Value,
    Resource,
    JsonText
}

export class PendingResource {
    kind: PendingResourceKind,
    uri: &[]u8,
    value: JsonValue,
    draft: Draft,
    has_explicit_draft: bool,
    json_text: &[]u8,
    fn fromValue(uri: &[]u8, val: JsonValue): PendingResource;
    fn fromResource(uri: &[]u8, res: Resource): PendingResource;
    fn fromResourceRef(uri: &[]u8, res: ResourceRef): PendingResource;
    fn fromJsonText(uri: &[]u8, json_src: &[]u8): PendingResource;
    fn fromJsonTextWithDraft(uri: &[]u8, json_src: &[]u8, draft: Draft): PendingResource;
}

export class ResourcePair {
    uri: &[]u8,
    resource: Resource,
    fn init(uri: &[]u8, resource: Resource): ResourcePair;
    fn fromValue(uri: &[]u8, val: JsonValue): ResourcePair;
}

export class RegistryOptions {
    draft: Draft?,
    skip_ignored_conditionals: bool,
    retrieve_known_draft_meta_schemas: bool,
    include_meta_schemas: bool,
    retriever: Retriever,
    fn defaultOptions(): RegistryOptions;
    fn withDraft(d: Draft): RegistryOptions;
    fn withMetaSchemas(): RegistryOptions;
    fn withRetriever(r: Retriever): RegistryOptions;
}

export class IndexedResource {
    contents: JsonValue,
    draft: Draft,
    fn init(contents: JsonValue, draft: Draft): IndexedResource;
    fn resolve(): ResourceRef;
}

export class IndexedAnchor {
    kind: AnchorKind,
    name: &[]u8,
    contents: JsonValue,
    draft: Draft,
    fn fromAnchor(a: Anchor, owned_name: &[]u8): IndexedAnchor;
    fn resolve(): Anchor;
}

export class AnchorBucket {
    entries: SmallMap(IndexedAnchor),
    fn init(allocator: std.mem.Allocator): AnchorBucket;
    fn deinit(_: auto);
    fn insert(_: auto, name: &[]u8, anchor_entry: IndexedAnchor): !void;
    fn get(name: &[]u8): IndexedAnchor?;
    fn len(): usize;
    fn keysAlloc(allocator: std.mem.Allocator): ![]&[]u8;
}

export class RegistryIndex {
    allocator: std.mem.Allocator,
    resources: SmallMap(IndexedResource),
    anchors: std.StringHashMap(AnchorBucket),
    nested_dialects: std.StringHashMap([]const u8),
    fn init(allocator: std.mem.Allocator): RegistryIndex;
    fn deinit(_: auto);
    fn registerDocument(_: auto, uri: &[]u8, contents: JsonValue, draft: Draft): !void;
    fn registerSubresource(_: auto, uri: &[]u8, draft: Draft, has_id: bool, contents: JsonValue): !void;
    fn registerNestedDialect(_: auto, schema_key: &[]u8, dialect_uri: &[]u8): !void;
    fn getResource(uri: &[]u8): ResourceRef?;
    fn getAnchor(uri: &[]u8, name: &[]u8): Anchor?;
    fn anchorNamesForUri(allocator: std.mem.Allocator, uri: &[]u8): ![]&[]u8;
    fn dynamicAnchorNamesForUri(allocator: std.mem.Allocator, uri: &[]u8): ![]&[]u8;
    fn resourceCount(): usize;
    fn anchorUriCount(): usize;
    fn containsResource(uri: &[]u8): bool;
    fn getNestedDialect(schema_key: &[]u8): (&[]u8)?;
}

export enum ReferenceKind {
    Ref,
    Schema
}

export class CrawlTask {
    uri: &[]u8,
    kind: ReferenceKind,
}

export class StoredDoc {
    uri: &[]u8,
    contents: JsonValue,
    draft: Draft,
}

export class BuildState {
    arena: std.mem.Allocator,
    scratch: std.mem.Allocator,
    known_resources: std.StringHashMap(void),
    external_queue: std.ArrayList(CrawlTask),
    custom_metaschemas: std.ArrayList([]const u8),
    injected_drafts: u8,
    index: RegistryIndex,
    cache: UriCache,
    default_draft: Draft?,
    retrieve_known_draft_meta_schemas: bool,
    skip_ignored_conditionals: bool,
    fn init(arena: std.mem.Allocator, scratch: std.mem.Allocator, default_draft: Draft?, retrieve_known_draft_meta_schemas: bool, skip_ignored_conditionals: bool): BuildState;
    fn deinitScratch(_: auto);
    fn isKnown(uri: &[]u8): bool;
    fn markKnown(_: auto, uri: &[]u8): !void;
    fn enqueueExternal(_: auto, uri: &[]u8, kind: ReferenceKind): !void;
    fn recordCustomMetaschema(_: auto, uri: &[]u8): !void;
    fn isDraftInjected(draft: Draft): bool;
    fn markDraftInjected(_: auto, draft: Draft);
}

export fn resolveSubresourceId(state: &mut BuildState, base_uri: &[]u8, raw_id: &[]u8): ResolvedIdResult;
export class ResolvedIdResult {
    ok: bool,
    uri: &[]u8,
    err: RefError,
    fn success(u: &[]u8): ResolvedIdResult;
    fn failure(e: RefError): ResolvedIdResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn crawlSchema(state: &mut BuildState, base_uri: &[]u8, contents: JsonValue, parent_draft: Draft, is_root: bool): VoidResult;
export fn injectBundledDraft(state: &mut BuildState, draft: Draft): VoidResult;
export fn injectAllMetaSchemas(state: &mut BuildState): VoidResult;
export fn fetchExternalResources(state: &mut BuildState, retriever: Retriever): VoidResult;
export fn validateCustomMetaschemas(state: &BuildState): VoidResult;
export fn indexResources(state: &mut BuildState, pending: &[]PendingResource, retriever: Retriever, include_meta_schemas: bool): VoidResult;
export class RegistryResult {
    ok: bool,
    value: Registry,
    err: RefError,
    fn success(reg: Registry): RegistryResult;
    fn failure(e: RefError): RegistryResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class RegistryBuilder {
    allocator: std.mem.Allocator,
    baseline: (&Registry)?,
    pending: std.ArrayList(PendingResource),
    options: RegistryOptions,
    fn init(allocator: std.mem.Allocator): RegistryBuilder;
    fn withOptions(allocator: std.mem.Allocator, opts: RegistryOptions): RegistryBuilder;
    fn fromRegistry(allocator: std.mem.Allocator, baseline: &Registry): RegistryBuilder;
    fn deinit(_: auto);
    fn draft(_: auto, d: Draft): &mut RegistryBuilder;
    fn skipIgnoredConditionals(_: auto): &mut RegistryBuilder;
    fn retrieveKnownDraftMetaSchemas(_: auto, retrieve: bool): &mut RegistryBuilder;
    fn withMetaSchemas(_: auto): &mut RegistryBuilder;
    fn withRetriever(_: auto, r: Retriever): &mut RegistryBuilder;
    fn withResource(_: auto, uri: &[]u8, resource: Resource): VoidResult;
    fn tryWithResource(_: auto, uri: &[]u8, resource: Resource): VoidResult;
    fn add(_: auto, uri: &[]u8, resource: Resource): VoidResult;
    fn addValue(_: auto, uri: &[]u8, value: JsonValue): VoidResult;
    fn addJson(_: auto, uri: &[]u8, json_src: &[]u8): VoidResult;
    fn addJsonWithDraft(_: auto, uri: &[]u8, json_src: &[]u8, d: Draft): VoidResult;
    fn withResources(_: auto, pairs: &[]ResourcePair): VoidResult;
    fn pendingLen(): usize;
    fn prepare(_: auto): RegistryResult;
}

export class Registry {
    parent_allocator: std.mem.Allocator,
    arena: &mut std.heap.ArenaAllocator,
    baseline: (&Registry)?,
    resolution_cache: SharedUriCache,
    index: RegistryIndex,
    fn new(allocator: std.mem.Allocator): RegistryBuilder;
    fn withOptions(allocator: std.mem.Allocator, opts: RegistryOptions): RegistryBuilder;
    fn fromMetaSchemas(allocator: std.mem.Allocator): RegistryResult;
    fn fromDraftMetaSchemas(allocator: std.mem.Allocator, d: Draft): RegistryResult;
    fn deinit(_: auto);
    fn extend(_: auto, allocator: std.mem.Allocator): RegistryBuilder;
    fn containsResource(allocator: std.mem.Allocator, uri: &[]u8): bool;
    fn resourceByUri(uri: &[]u8): ResourceRef?;
    fn anchor(allocator: std.mem.Allocator, uri: &[]u8, name: &[]u8): AnchorResult;
    fn anchorExact(uri: &[]u8, name: &[]u8): Anchor?;
    fn dynamicAnchorNames(allocator: std.mem.Allocator, uri: &[]u8): ![]&[]u8;
    fn collectDynamicAnchorsInto(allocator: std.mem.Allocator, uri: &[]u8, out: &mut std.ArrayList([]const u8)): !void;
    fn resolveUri(allocator: std.mem.Allocator, base_uri: &[]u8, uri: &[]u8): UriStringResult;
    fn findVocabulariesFor(allocator: std.mem.Allocator, draft: Draft, contents: JsonValue): VocabularySet;
    fn vocabulariesDeclared(allocator: std.mem.Allocator, draft: Draft, declared: (&[]u8)?): VocabularySet;
    fn resourceCount(): usize;
}

export enum TargetKind {
    Resolved,
    DynamicAnchor
}

export class Target {
    allocator: std.mem.Allocator,
    document: &[]u8,
    kind: TargetKind,
    contents: JsonValue,
    base_uri: &[]u8,
    draft: Draft,
    anchor_name: &[]u8,
    anchor_resource: ResourceRef,
    fn deinit(_: auto);
    fn getDocument(): &[]u8;
    fn isDynamicAnchor(): bool;
}

export class TargetResult {
    ok: bool,
    value: Target,
    err: RefError,
    fn success(t: Target): TargetResult;
    fn failure(e: RefError): TargetResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class Resolved {
    contents: JsonValue,
    resolver: Resolver,
    draft: Draft,
    fn init(contents: JsonValue, resolver: Resolver, draft: Draft): Resolved;
    fn deinit(_: auto);
    fn getContents(): JsonValue;
    fn getResolver(_: auto): &Resolver;
    fn getDraft(): Draft;
}

export class ResolvedResult {
    ok: bool,
    value: Resolved,
    err: RefError,
    fn success(r: Resolved): ResolvedResult;
    fn failure(e: RefError): ResolvedResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class ResolverResult {
    ok: bool,
    value: Resolver,
    err: RefError,
    fn success(r: Resolver): ResolverResult;
    fn failure(e: RefError): ResolverResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn hasRecursiveAnchor(contents: JsonValue): bool;
export class Resolver {
    allocator: std.mem.Allocator,
    registry: &Registry,
    base_uri: &[]u8,
    scopes: List,
    fn init(allocator: std.mem.Allocator, registry: &Registry, base_uri: &[]u8): ResolverResult;
    fn initRaw(allocator: std.mem.Allocator, registry: &Registry, owned_base_uri: &[]u8, scopes: List): Resolver;
    fn deinit(_: auto);
    fn clone(): !Resolver;
    fn equals(other: Resolver): bool;
    fn baseUri(): &[]u8;
    fn dynamicScope(): !List;
    fn dynamicScopeRef(_: auto): &List;
    fn lookup(reference: &[]u8): ResolvedResult;
    fn lookupDynamicRef(reference: &[]u8): ResolvedResult;
    fn lookupDynamicAnchor(name: &[]u8): ResolvedResult;
    fn lookupTarget(reference: &[]u8): TargetResult;
    fn enter(target: Target): ResolvedResult;
    fn enterDynamicRef(target: Target): ResolvedResult;
    fn lookupRecursiveRef(): ResolvedResult;
    fn inSubresource(subresource: ResourceRef): ResolverResult;
    fn descendInto(subresource: ResourceRef): ResolverResult;
    fn inDynamicScope(): !Resolver;
    fn dynamicRefLandsIn(landed_uri: &[]u8): !Resolver;
    fn addsDynamicAnchors(): bool;
    fn declaresDynamicAnchor(scope: List, name: &[]u8): bool;
    fn bindsDynamicAnchorsLike(outer: List): bool;
    fn evolve(next_base_uri: &[]u8): !Resolver;
    fn moved(next_base_uri: &[]u8, leaves: bool): !Resolver;
    fn resolveUri(base: &[]u8, uri: &[]u8): UriStringResult;
    fn findVocabularies(draft: Draft, contents: JsonValue): VocabularySet;
    fn pointerResolve(resource: ResourceRef, ptr: &[]u8): ResolvedResult;
    fn formatDebug(allocator: std.mem.Allocator): ![]u8;
}

export fn resolverWithBaseUri(allocator: std.mem.Allocator, registry: &Registry, base_uri: &[]u8): ResolverResult;
export fn resolverFor(allocator: std.mem.Allocator, registry: &Registry): ResolverResult;
