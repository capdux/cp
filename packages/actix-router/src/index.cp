// Source: crates.io/actix-router@0.5.6 (https://github.com/actix/actix-web, MIT OR Apache-2.0) | Upstream LOC: 2565 -> CP LOC: 2349 (91.6%)
//
// Pure-CP 1:1 port of `actix-router` 0.5.6: dynamic URL resource path matching
// and routing with `{param}`, `{param:regex}`, `{tail}*` wildcard segments,
// prefix matching, `Quoter` partial percent-decoding, `Url`, `Path`,
// `PathDeserializer`, and `Router` / `RouterBuilder`.

export {
    AsciiBitmap,
    hexPairToChar,
    Quoter,
    Url,
} from "./quoter.cp";

export {
    MAX_PATTERNS,
    sliceEq,
    startsWith,
    endsWith,
    findByte,
    fnv1aHash,
    insertSlash,
    PatternsKind,
    Patterns,
    PatternIter,
} from "./pattern.cp";

export {
    MAX_PATH_SEGMENTS,
    ResourcePath,
    PathItemKind,
    PathItem,
    PathSegment,
    clampToCharBoundary,
    PathParam,
    Path,
    PathIter,
} from "./path.cp";

export {
    DeErrorKind,
    BoolDeResult,
    I64DeResult,
    U64DeResult,
    F64DeResult,
    parseBool,
    parseU64,
    parseI64,
    parseF64,
    PathDeserializer,
} from "./de.cp";

export {
    MAX_CANDIDATES,
    regexIsFullMatch,
    regexFindCandidates,
} from "./matcher.cp";

export {
    MAX_DYNAMIC_SEGMENTS,
    MAX_PATTERN_TOKENS,
    DEFAULT_SEGMENT_PATTERN,
    DEFAULT_TAIL_PATTERN,
    PatternSegmentKind,
    PatternSegment,
    CompiledPattern,
    ParamPair,
    ResourceDef,
} from "./resource.cp";

export {
    MAX_ROUTES,
    ResourceId,
    RouteEntry,
    RouteMatch,
    Router,
    RouterBuilder,
} from "./router.cp";
