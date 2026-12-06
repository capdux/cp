// Source: crates.io/yaml-rust2@0.13.2 (https://github.com/Ethiraric/yaml-rust2, MIT OR Apache-2.0) | Upstream LOC: 5204 -> CP LOC: 5047 (97.0%)
//
// A fully YAML 1.2 compliant YAML scanner, event parser, DOM loader, and emitter in pure CP.
// Ported 1:1 from `yaml-rust2@0.13.2` (`src/lib.rs`, `src/char_traits.rs`, `src/scanner.rs`,
// `src/parser.rs`, `src/yaml.rs`, `src/emitter.rs`).

export {
    UNICODE_BOM,
    UNICODE_NEL,
    UNICODE_NBSP,
    UNICODE_LS,
    UNICODE_PS,
    UNICODE_REPLACEMENT,
    isZ,
    isBreak,
    isBreakz,
    isBlank,
    isBlankOrBreakz,
    isDigit,
    isAsciiLetter,
    isAlpha,
    isHex,
    asHex,
    isFlow,
    isBom,
    isYamlNonBreak,
    isYamlNonSpace,
    isAnchorChar,
    isWordChar,
    isUriChar,
    isTagChar,
    isLiteralBlockScalarChar,
    isValidLiteralBlockScalar,
    DecodedChar,
    decodeUtf8At,
    EncodedUtf8,
    encodeUtf8,
    bytesEq,
    bytesStartsWith,
} from "./char_traits.cp";

export {
    MAX_STRING_POOL,
    MAX_TOKEN_QUEUE,
    MAX_INDENT_DEPTH,
    TEncoding,
    TScalarStyle,
    Chomping,
    SkipTabs,
    Marker,
    ScanError,
    TokenTypeKind,
    StringSpan,
    Token,
    SimpleKey,
    Indent,
    StringArena,
} from "./scanner_types.cp";

export {
    ScanTokenResult,
    ScanNumberResult,
    ScanSpanResult,
    BlockBreaksResult,
    ScannerCore,
} from "./scanner_core.cp";

export {
    Scanner,
} from "./scanner.cp";

export {
    MAX_PARSER_STATES,
    MAX_ANCHORS,
    MAX_TAG_DIRECTIVES,
    ParserState,
    EventKind,
    Tag,
    Event,
    MarkedEvent,
    ParseEventResult,
    AnchorEntry,
    TagDirectiveEntry,
    Parser,
} from "./parser.cp";

export {
    MAX_YAML_NODES,
    MAX_YAML_DOCS,
    MAX_ARRAY_ITEMS,
    MAX_HASH_ENTRIES,
    MAX_LOADER_DEPTH,
    MAX_LOADER_ANCHORS,
    BAD_NODE_ID,
    YamlKind,
    HashEntry,
    ArrayItem,
    YamlNode,
    LoadErrorKind,
    LoadError,
    ParseIntResult,
    ParseFloatResult,
    isNullScalar,
    parseBoolScalar,
    parseIntScalar,
    parseFloatScalar,
    YamlDoc,
    YamlLoadResult,
    YamlLoader,
    YamlIter,
} from "./yaml.cp";

export {
    EmitErrorKind,
    EmitError,
    needQuotes,
    YamlEmitter,
} from "./emitter.cp";
