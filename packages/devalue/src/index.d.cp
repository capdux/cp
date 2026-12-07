// Type definitions for CP

import { UNDEFINED, HOLE, NAN, POSITIVE_INFINITY, NEGATIVE_INFINITY, NEGATIVE_ZERO, SPARSE, MAX_ARRAY_LEN, MAX_ARRAY_INDEX } from "./constants.cp";
import { Base64Err, encode64, decode64, encodeNative, decodeNative, encodeBuffer, decodeBuffer, encodeLegacy, decodeLegacy } from "./base64.cp";
import { BoxedKind, DateVal, RegExpVal, TemporalVal, BoxedVal, ArrayEntry, ArrayVal, SetVal, MapEntry, MapVal, ObjectProp, ObjectVal, ArrayBufferVal, TypedArrayVal, DataViewVal, CustomVal, Value, ValueArena, isPrimitive, typeOfValue, getTypeTag, bytesPerElementForTag, isTypedArrayTag, isTemporalTag, isNegativeZero } from "./value.cp";
import { MAX_CACHED_KEY_LENGTH, DevalueErr, DevalueError, PathSegment, formatPath, isReservedName, getName, stringifySparseArray, isValidIdentifier, stringifyKey, stringifyString, safeKey, safeProp, KeyCache, isValidArrayIndex, isValidArrayLen, isValidArrayIndexString, arrayIndexCut, filterArrayIndices, decimalDigits } from "./utils.cp";
import { TemplateValue, JavaScriptSource, JavaScriptFragment, js, decodeAsciiUnicodeEscapes } from "./javascript_source.cp";
import { ObjectShapeKind, ObjectShape, ViewInfo, RegExpInfo, StringifyOperations, defaultStringifyOperations, ParseOperations, defaultParseOperations } from "./operations.cp";
import { ReducerEntry, StringifyOptions, stringifyPrimitive, formatJsNumber, stringify, stringifyAsync } from "./stringify.cp";
import { JsonProp, JsonVal, parseJson, ReviverEntry, ParseOptions, parse, unflatten } from "./parse.cp";
import { unevalPrimitive, uneval } from "./uneval.cp";
