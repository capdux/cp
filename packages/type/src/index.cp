// Source: npm/type@2.7.3 (https://github.com/medikoo/type, ISC) | Upstream LOC: 1127 -> CP LOC: 1267 (112.4%)
// Unified public exports for npm/type runtime validation and coercion library.

export {
    MAX_SAFE_INTEGER, MIN_SAFE_INTEGER, MAX_TIME_VALUE, INVALID_ITEMS_LIMIT,
    JsKind, JsEntry, JsValue, OptString, TypeErrorDetail, EnsureItemFn, EnsureOptions, EnsureResult,
    formatNumberString, safeToString, toShortString, resolveErrorMessage, resolveException,
    ensureMin, ensureMax, trimWhitespace, containsKey,
} from "./value.cp";

export {
    isValue, ensureValue, isObject, coerceString, ensureString,
    coerceNumber, ensureNumber, coerceFinite, ensureFinite,
    coerceInteger, ensureInteger, coerceSafeInteger, ensureSafeInteger,
    coerceNaturalNumber, ensureNaturalNumber, coerceArrayLength, ensureArrayLength,
    coerceBigInt, ensureBigInt, coerceTimeValue, ensureTimeValue,
} from "./coerce.cp";

export {
    ensureObject, isPrototype, isPlainObject, ensurePlainObject,
    isArray, ensureArray, isArrayLike, ensureArrayLike,
    isIterable, ensureIterable, isFunction, ensureFunction,
    isPlainFunction, ensurePlainFunction, isConstructor, ensureConstructor,
    isDate, ensureDate, isError, ensureError, isRegExp, ensureRegExp,
    isMap, ensureMap, isSet, ensureSet, isPromise, ensurePromise,
    isThenable, ensureThenable,
} from "./predicates.cp";

export { ValidationDatum, EnsureBatchResult, ensure } from "./ensure.cp";
