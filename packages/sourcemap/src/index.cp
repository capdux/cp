// Source: crates.io/sourcemap@9.3.2 (https://github.com/getsentry/rust-sourcemap, BSD-3-Clause) | Upstream LOC: 4481 -> CP LOC: 3621 (80.8%)
// Sentry SourceMap v3 library: VLQ codec, token lookup, SourceMapBuilder, index maps, Hermes, RAM bundles.

export {
    NO_ID,
    SourceMapError,
    errorMessage,
    DebugId,
} from "./errors.cp";

export {
    decodeBase64Digit,
    encodeVlq,
    encodeVlqSegment,
    parseVlqSegmentInto,
    parseVlqSegment,
    parseUnsignedVlqList,
    encodeUnsignedVlqList,
} from "./vlq.cp";

export {
    stripJunkHeader,
    isAbsPath,
    findCommonPrefix,
    stripMatchingPrefix,
    joinSourceRoot,
    isJsIdentifierStart,
    isJsIdentifierContinue,
    extractJsIdentifier,
    compareLineCol,
    resolveRelativeUrl,
} from "./utils.cp";

export {
    SourceView,
} from "./sourceview.cp";

export {
    RawToken,
    Token,
    RewriteOptions,
    SourceMap,
    SourceMapSection,
    SourceMapIndex,
    HermesScopeOffset,
    HermesFunctionMap,
    SourceMapHermes,
    DecodedMap,
} from "./types.cp";

export {
    SourceMapBuilder,
} from "./builder.cp";

export {
    decodeSlice,
    decodeRegularSlice,
    decodeIndexSlice,
    decodeDataUrl,
    encodeSourceMap,
    encodeDataUrl,
    encodeSourceMapIndex,
    serializeMappings,
    SourceMapRef,
    locateSourceMapReferenceSlice,
    isSourceMapSlice,
} from "./codec.cp";

export {
    RAM_BUNDLE_MAGIC,
    RAM_BUNDLE_HEADER_SIZE,
    RAM_BUNDLE_TOC_ENTRY_SIZE,
    RamBundleType,
    RamBundleTocEntry,
    RamBundleModule,
    isRamBundleSlice,
    RamBundle,
    buildIndexedRamBundle,
} from "./ram_bundle.cp";

export {
    TokenIter,
    LineTokenIter,
    SourceIter,
    NameIter,
    SourceContentsIter,
    SectionIter,
    ReverseLookupIndex,
} from "./iter.cp";

export {
    RawSectionOffset,
    SourceMapKind,
    SourceMapSummary,
    ValidationReport,
    inspectSourceMapJson,
    validateSourceMapJson,
} from "./jsontypes.cp";

export {
    StackFrame,
    ResolvedFrame,
    symbolicateFrame,
    symbolicateTrace,
    BundleChunk,
    mergeSourceMaps,
    stripSourceMapComments,
    appendInlineSourceMapComment,
} from "./symbolicate.cp";

export {
    SourceMapStats,
    SourceMapDiff,
    RamBundleResolver,
    filterIgnoredTokens,
    LineSpan,
    generatedSpanForSource,
} from "./stats.cp";
