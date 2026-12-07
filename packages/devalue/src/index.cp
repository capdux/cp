// Source: npm/devalue@6.0.4 (https://github.com/sveltejs/devalue, MIT) | Upstream LOC: 2045 -> CP LOC: 3324 (162.5%)
//
// 1:1 pure CP port of devalue@6.0.4 (https://github.com/sveltejs/devalue).
// Gets the job done when JSON.stringify can't: cyclical & repeated references,
// Dates, RegExps, Maps, Sets, BigInts, TypedArrays, DataView, ArrayBuffer,
// sparse arrays, undefined, NaN, Infinity, -Infinity, -0, URLs, URLSearchParams,
// Temporal types, boxed primitives, null-prototype objects, custom reducers/revivers,
// and executable JS generation via `uneval`.

pub import {
    UNDEFINED,
    HOLE,
    NAN,
    POSITIVE_INFINITY,
    NEGATIVE_INFINITY,
    NEGATIVE_ZERO,
    SPARSE,
    MAX_ARRAY_LEN,
    MAX_ARRAY_INDEX,
} from "./constants.cp";

pub import {
    Base64Err,
    encode64,
    decode64,
    encodeNative,
    decodeNative,
    encodeBuffer,
    decodeBuffer,
    encodeLegacy,
    decodeLegacy,
} from "./base64.cp";

pub import {
    BoxedKind,
    DateVal,
    RegExpVal,
    TemporalVal,
    BoxedVal,
    ArrayEntry,
    ArrayVal,
    SetVal,
    MapEntry,
    MapVal,
    ObjectProp,
    ObjectVal,
    ArrayBufferVal,
    TypedArrayVal,
    DataViewVal,
    CustomVal,
    Value,
    ValueArena,
    isPrimitive,
    typeOfValue,
    getTypeTag,
    bytesPerElementForTag,
    isTypedArrayTag,
    isTemporalTag,
    isNegativeZero,
} from "./value.cp";

pub import {
    MAX_CACHED_KEY_LENGTH,
    DevalueErr,
    DevalueError,
    PathSegment,
    formatPath,
    isReservedName,
    getName,
    stringifySparseArray,
    isValidIdentifier,
    stringifyKey,
    stringifyString,
    safeKey,
    safeProp,
    KeyCache,
    isValidArrayIndex,
    isValidArrayLen,
    isValidArrayIndexString,
    arrayIndexCut,
    filterArrayIndices,
    decimalDigits,
} from "./utils.cp";

pub import {
    TemplateValue,
    JavaScriptSource,
    JavaScriptFragment,
    js,
    decodeAsciiUnicodeEscapes,
} from "./javascript_source.cp";

pub import {
    ObjectShapeKind,
    ObjectShape,
    ViewInfo,
    RegExpInfo,
    StringifyOperations,
    defaultStringifyOperations,
    ParseOperations,
    defaultParseOperations,
} from "./operations.cp";

pub import {
    ReducerEntry,
    StringifyOptions,
    stringifyPrimitive,
    formatJsNumber,
    stringify,
    stringifyAsync,
} from "./stringify.cp";

pub import {
    JsonProp,
    JsonVal,
    parseJson,
    ReviverEntry,
    ParseOptions,
    parse,
    unflatten,
} from "./parse.cp";

pub import {
    unevalPrimitive,
    uneval,
} from "./uneval.cp";
