// Source: crates.io/referencing@0.64.1 (https://github.com/Stranger6667/jsonschema, MIT) | Upstream LOC: 6301 -> CP LOC: 7301 (115.9%)
// Pure CP port of `referencing@0.64.1` — implementation-agnostic JSON Schema reference resolver.

export {
    UriErrorKind,
    UriError,
    RefErrorKind,
    RefError,
    VoidResult,
} from "./error.cp";

export {
    DEFAULT_ROOT_URI,
    FragmentSplit,
    splitFragment,
    trimTrailingHash,
    stripFragmentStr,
    UriRef,
    UriRefResult,
    UriStringResult,
    parseUriRef,
    parseUri,
    normalizeUri,
    resolveAgainst,
    fromStr,
    percentDecodeUtf8,
    percentEncodeFragment,
    percentEncodePath,
    percentEncode,
    percentDecodeAlloc,
} from "./uri.cp";

export {
    SegmentKind,
    Segment,
    SegmentIter,
    Segments,
} from "./segments.cp";

export {
    LocationSegmentKind,
    LocationSegment,
    JsonPointerSegment,
    Location,
    JsonPointerNode,
    firstEscape,
    writeEscapedStr,
    writeIndex,
    escapePathSegment,
} from "./path.cp";

export {
    parseIndex,
    unescapeSegment,
    escapeSegment,
    keyEqualsEscapedToken,
    ParsedPointerSegmentKind,
    ParsedPointerSegment,
    JsonPointer,
    ParsedPointer,
    pointerResolve,
    resolvePointerOnValue,
} from "./pointer.cp";

export {
    ListIter,
    List,
} from "./list.cp";

export {
    SmallMapEntry,
    SmallMap,
} from "./small_map.cp";

export {
    CachedUriResult,
    UriCache,
    SharedUriCache,
} from "./cache.cp";

export {
    VOCAB_2020_12_CORE,
    VOCAB_2020_12_APPLICATOR,
    VOCAB_2020_12_UNEVALUATED,
    VOCAB_2020_12_VALIDATION,
    VOCAB_2020_12_META_DATA,
    VOCAB_2020_12_FORMAT_ANNOTATION,
    VOCAB_2020_12_FORMAT_ASSERTION,
    VOCAB_2020_12_CONTENT,
    VOCAB_2019_09_CORE,
    VOCAB_2019_09_APPLICATOR,
    VOCAB_2019_09_VALIDATION,
    VOCAB_2019_09_META_DATA,
    VOCAB_2019_09_FORMAT,
    VOCAB_2019_09_CONTENT,
    VOCAB_BIT_CORE,
    VOCAB_BIT_APPLICATOR,
    VOCAB_BIT_UNEVALUATED,
    VOCAB_BIT_VALIDATION,
    VOCAB_BIT_METADATA,
    VOCAB_BIT_FORMAT,
    VOCAB_BIT_FORMAT_ANNOTATION,
    VOCAB_BIT_CONTENT,
    VOCAB_BIT_FORMAT_ASSERTION,
    DRAFT_2020_12_VOCABULARIES,
    DRAFT_2019_09_VOCABULARIES,
    VocabularyKind,
    Vocabulary,
    VocabularyResult,
    VocabularySet,
    VocabularyFindResult,
    findVocabularies,
} from "./vocabularies.cp";

export {
    DRAFT4,
    DRAFT4_HTTPS,
    DRAFT4_NO_HASH,
    DRAFT6,
    DRAFT6_HTTPS,
    DRAFT6_NO_HASH,
    DRAFT7,
    DRAFT7_HTTPS,
    DRAFT7_NO_HASH,
    DRAFT201909,
    DRAFT201909_HTTP,
    DRAFT201909_CORE,
    DRAFT201909_APPLICATOR,
    DRAFT201909_VALIDATION,
    DRAFT201909_META_DATA,
    DRAFT201909_FORMAT,
    DRAFT201909_CONTENT,
    DRAFT202012,
    DRAFT202012_HTTP,
    DRAFT202012_CORE,
    DRAFT202012_APPLICATOR,
    DRAFT202012_UNEVALUATED,
    DRAFT202012_VALIDATION,
    DRAFT202012_META_DATA,
    DRAFT202012_FORMAT_ANNOTATION,
    DRAFT202012_FORMAT_ASSERTION,
    DRAFT202012_CONTENT,
    VERSIONLESS_SCHEMA,
    VERSIONLESS_SCHEMA_HTTP,
    dollarId,
    legacyDollarId,
    legacyId,
} from "./spec/ids.cp";

export {
    Children,
    ObjectAnalysis,
    ChildEntry,
    isIgnoredConditionalBranch,
    analyzeObjectModern,
    analyzeObjectClassic,
    strSliceContains,
    isSubschemaWithItemsAndDependencies,
    collectSubresources,
    collectChildEntries,
} from "./spec/mod.cp";

export { Draft } from "./draft.cp";

export {
    AnchorKind,
    Anchor,
    DynamicAnchor,
    AnchorKey,
    AnchorResult,
    AnchorList,
    isValidAnchorName,
    anchor,
    anchor2019,
    legacyAnchorInDollarId,
    legacyAnchorInId,
    anchorsIn,
} from "./anchor.cp";

export {
    InnerResource,
    Resource,
    ResourceRef,
    createResource,
    createResourceRef,
} from "./resource.cp";

export {
    RetrieveResult,
    RetrieveFn,
    RetrieveCtxFn,
    DefaultRetriever,
    MapRetriever,
    RetrieverKind,
    Retriever,
    RetrieveOrErrResult,
} from "./retriever.cp";

export {
    DRAFT4_JSON,
    DRAFT6_JSON,
    DRAFT7_JSON,
    DRAFT201909_JSON,
    DRAFT201909_CORE_JSON,
    DRAFT201909_APPLICATOR_JSON,
    DRAFT201909_VALIDATION_JSON,
    DRAFT201909_META_DATA_JSON,
    DRAFT201909_FORMAT_JSON,
    DRAFT201909_CONTENT_JSON,
    DRAFT202012_JSON,
    DRAFT202012_CORE_JSON,
    DRAFT202012_APPLICATOR_JSON,
    DRAFT202012_UNEVALUATED_JSON,
    DRAFT202012_VALIDATION_JSON,
    DRAFT202012_META_DATA_JSON,
    DRAFT202012_FORMAT_ANNOTATION_JSON,
    DRAFT202012_FORMAT_ASSERTION_JSON,
    DRAFT202012_CONTENT_JSON,
    MetaSchemaEntry,
    META_SCHEMAS_DRAFT4,
    META_SCHEMAS_DRAFT6,
    META_SCHEMAS_DRAFT7,
    META_SCHEMAS_DRAFT2019,
    META_SCHEMAS_DRAFT2020,
    META_SCHEMAS_ALL,
    metasForDraft,
    allMetaSchemas,
    findMetaSchemaEntry,
    parseMetaSchema,
    bundledMetaSchemaDraft,
} from "./meta.cp";

export {
    PendingResourceKind,
    PendingResource,
    ResourcePair,
    RegistryOptions,
} from "./registry/input.cp";

export {
    IndexedResource,
    IndexedAnchor,
    AnchorBucket,
    RegistryIndex,
} from "./registry/index.cp";

export {
    ReferenceKind,
    CrawlTask,
    StoredDoc,
    BuildState,
    ResolvedIdResult,
    resolveSubresourceId,
    crawlSchema,
    injectBundledDraft,
    injectAllMetaSchemas,
    fetchExternalResources,
    validateCustomMetaschemas,
    indexResources,
} from "./registry/build.cp";

export {
    RegistryResult,
    RegistryBuilder,
    Registry,
} from "./registry/mod.cp";

export {
    TargetKind,
    Target,
    TargetResult,
    Resolved,
    ResolvedResult,
    ResolverResult,
    hasRecursiveAnchor,
    Resolver,
    resolverWithBaseUri,
    resolverFor,
} from "./resolver.cp";
