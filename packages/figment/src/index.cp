// Source: crates.io/figment@0.10.19 (https://github.com/SergioBenitez/Figment, MIT OR Apache-2.0) | Upstream LOC: 8352 -> CP LOC: 7515 (90.0%)
//
// Figment is a hierarchical, provenance-tracked configuration library combining
// files (TOML, JSON, YAML, YAML Extended), environment variables, and serialized
// values with profiles, merge/join/admerge/adjoin coalescing, magic types, and
// Jail sandboxing.

// Uncased case-insensitive strings
export {
    CaseOrder,
    uncasedEq,
    uncasedCmp,
    uncasedStartsWith,
    uncasedEndsWith,
    uncasedHash,
    toLowerAlloc,
    toUpperAlloc,
    UncasedStr,
    Uncased,
} from "./uncased.cp";

// Profiles
export {
    ProfileTag,
    Profile,
} from "./profile.cp";

// Metadata & Sources
export {
    SourceLocation,
    SourceKind,
    Source,
    InterpolaterFn,
    InterpolaterKind,
    defaultInterpolater,
    envInterpolater,
    Metadata,
} from "./metadata.cp";

// Provenance Tags & TagMap
export {
    Tag,
    TagMapEntry,
    TagMap,
} from "./value/tag.cp";

// String Escape utilities
export {
    EscapeErrorKind,
    EscapeError,
    EscapeResult,
    escape,
    quoteString,
    needsEscaping,
} from "./value/escape.cp";

// Errors
export {
    ActualKind,
    Actual,
    OneOf,
    ErrorKindTag,
    Kind,
    FigmentDiagnostic,
    FigmentError,
    ErrorIter,
    Error,
} from "./error.cp";

// Core Values
export {
    Empty,
    NumKind,
    Num,
    DictEntry,
    Dict,
    ProfileMapEntry,
    ProfileMap,
    ValueKind,
    Value,
} from "./value/value.cp";

// Value Parser (for Env & inline values)
export {
    ValueParser,
    parseValue,
    parseValueStrict,
} from "./value/parse.cp";

// Magic Values
export {
    MagicSourceLocation,
    RelativePathBuf,
    Tagged,
    EitherKind,
    Either,
    SelectedProfile,
} from "./value/magic.cp";

// Deserializer & Interpreters
export {
    InterpreterMode,
    TaggedValue,
    MetadataMap,
    ExtractResult,
    DefaultInterpreter,
    LossyInterpreter,
    ConfiguredValueDe,
} from "./value/de.cp";

// Serializer & Builders
export {
    SeqSerializer,
    MapSerializer,
    ValueSerializer,
} from "./value/ser.cp";

// Conflict Resolution & Coalescing
export {
    Order,
    coalesceProfile,
    coalesceValue,
    coalesceDict,
    coalesceProfileMap,
    mergeDict,
    joinDict,
    admergeDict,
    adjoinDict,
} from "./coalesce.cp";

// Utilities
export {
    nest,
    KeyValuePair,
    dictFromPairs,
    dictToTuples,
    tuplesToDict,
    boolFromStrOrInt,
    diffPaths,
    relativePath,
    dedotPath,
    splitDotPath,
    joinDotPath,
} from "./util.cp";

// Provider Contracts
export {
    ProviderData,
    ProviderBundle,
    Provider,
    PairProvider,
} from "./provider.cp";

// Built-in Providers: Serialized, Env, Data / Format (Json, Toml, Yaml, YamlExtended)
export {
    Serialized,
} from "./providers/serialized.cp";

export {
    EnvEntry,
    EnvOverlayEntry,
    activateEnvOverlay,
    deactivateEnvOverlay,
    clearEnvOverlay,
    setEnvOverlay,
    removeEnvOverlay,
    isEnvOverlayActive,
    envOverlayCount,
    EnvFilterFn,
    EnvMapFn,
    EnvFilterMapFn,
    EnvStepKind,
    EnvStep,
    Env,
} from "./providers/env.cp";

export {
    FormatKind,
    DataSourceKind,
    jsonToFigmentValue,
    tomlTableToDict,
    tomlToFigmentValue,
    yamlToFigmentValue,
    searchFileUpward,
    searchFileFromCwd,
    Data,
    Json,
    Toml,
    Yaml,
    YamlExtended,
} from "./providers/data.cp";

// Core Figment Combiner
export {
    ZippedValue,
    Figment,
} from "./figment.cp";

// Sandboxed Test Environment
export {
    Jail,
} from "./jail.cp";
