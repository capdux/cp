// Source: crates.io/gix-config@0.63.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 8004 -> CP LOC: 9291 (116.1%)
// High-performance git-config file parser, reader, writer, formatter, and conditional include resolver.

export {
    Boolean,
    Integer,
    Color,
    Path,
    InterpolateContext,
    homeForUser,
} from "gix-config-value";

export {
    OptBytes,
    EnvVarFn,
    Source,
    SourceKind,
    defaultProcessEnvVar,
    installationConfigIsSystem,
    GLOBAL_SOURCE_KINDS,
    ALL_SOURCES,
} from "./source.cp";

export {
    KeyRef,
    Key,
    SectionKeyRef,
} from "./key.cp";

export {
    LookupErrorKind,
    LookupError,
    Metadata,
    MetadataResult,
    MetadataFilterFn,
    acceptAllMeta,
    acceptFullTrustMeta,
    Index,
    Size,
    SectionId,
} from "./lookup.cp";

export {
    gitIsSpace,
    containsAnyByte,
    NormalizedValue,
    normalizeCow,
    normalize,
    needsQuoting,
    escapeValue,
    writeEscapedSubsection,
    isValidSubsection,
    isValidSectionName,
    isValidHeaderSectionName,
    isValidValueName,
    cmpIgnoreAsciiCase,
    hashIgnoreAsciiCase,
    toAsciiLowerOwned,
    SectionName,
    SectionNameResult,
    ValueName,
    ValueNameResult,
} from "./value.cp";

export {
    MAX_SPAN_SIZE,
    Span,
    MaybeDecoded,
    Comment,
    HeaderData,
    HeaderDataResult,
    EventKind,
    ParseEvent,
    EventRef,
    EventFilterFn,
    ParsedSectionData,
    ParseNode,
    ParseErrorKind,
    ParseError,
} from "./parse_event.cp";

export {
    bomLen,
    isSectionChar,
    SectionParseRef,
    Events,
    EventsResult,
} from "./parse_bytes.cp";

export {
    IndentKind,
    Indent,
    Newline,
    FormatOptions,
    FormatResult,
    detectNewline,
    normalizeEvents,
    formatNormalize,
    ParseIndentationKind,
    ParseIndentation,
    ParseFormatOptions,
    parseFormatNormalize,
} from "./format.cp";

export {
    EventRange,
    KeyAndValueRange,
    ImplicitValueResult,
    KeyValuePair,
    containsSubstr,
    isAllAsciiWhitespace,
    endsWithNewline,
    extractNewline,
    platformNewline,
    BodyData,
    HeaderRef,
    BodyRefIter,
    BodyRef,
    FileSectionData,
    FileSectionDataResult,
    SectionRef,
    Section,
    SectionResult,
    SubsectionBucket,
    SectionLookup,
} from "./file_section.cp";

export {
    Whitespace,
    LookupMut,
    OptionalBytesResult,
    BytesResult,
    BytesListResult,
    SectionMut,
    ValueMut,
    EntryData,
    SectionOffsets,
    SectionSlotRef,
    MultiValueMut,
} from "./file_mutable.cp";

export {
    SectionFilterFn,
    acceptAllSections,
    PostMatterEntry,
    SectionSlot,
    SectionIdsResult,
    FileStorage,
} from "./file_storage.cp";

export {
    ValueWithSection,
    ValueWithSectionResult,
    ValuesWithSectionsResult,
    SectionRefResult,
    OptionalBoolResult,
    OptionalI64Result,
    OptionalI64ListResult,
    OptionalColorResult,
    OwnedConfigPath,
} from "./file_access.cp";

export {
    SectionMutResult,
    ValueMutResult,
    MultiValueMutResult,
} from "./file_mutate.cp";

export {
    ConditionalContext,
    IncludeOptions,
    InitOptions,
    discardNonessentialEvents,
    IncludeObserverFn,
    ConditionMatchResult,
    ResolvedPathResult,
    resolveIncludePath,
    onbranchMatches,
    gitdirMatches,
    hasconfigMatches,
    includeConditionMatch,
    resolveIncludes,
    resolveIncludesWithObserver,
} from "./file_includes.cp";

export {
    StorageInitResult,
} from "./file_init.cp";

export {
    FileResult,
    File,
} from "./file.cp";
