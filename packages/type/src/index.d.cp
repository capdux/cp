// Type definitions for CP

export enum JsKind {
    Undefined,
    Null,
    Boolean,
    Number,
    BigInt,
    String,
    Symbol,
    Function,
    PlainFunction,
    Constructor,
    Array,
    ArrayLike,
    Date,
    RegExp,
    Error,
    Map,
    Set,
    Promise,
    Thenable,
    PlainObject,
    Object,
    Prototype,
    Iterable
}

export class JsEntry {
    key: string,
    value: JsValue,
}

export class JsValue {
    kind: JsKind,
    bool_val: bool,
    num_val: f64,
    bigint_val: i128,
    str_val: string,
    items: &[]JsValue,
    entries: &[]JsEntry,
    date_ms: f64,
    non_coercible: bool,
    has_custom_to_string: bool,
    custom_to_string: string,
    has_length: bool,
    length_val: f64,
    is_iterable_flag: bool,
    is_thenable_flag: bool,
    error_name: string,
    regex_flags: string,
    fn undefinedVal(): JsValue;
    fn nullVal(): JsValue;
    fn fromBool(v: bool): JsValue;
    fn fromNumber(v: f64): JsValue;
    fn fromInt(v: i64): JsValue;
    fn fromBigInt(v: i128): JsValue;
    fn fromString(s: string): JsValue;
    fn fromSymbol(desc: string): JsValue;
    fn fromFunction(source: string): JsValue;
    fn fromPlainFunction(source: string): JsValue;
    fn fromConstructor(source: string): JsValue;
    fn fromArray(items: &[]JsValue): JsValue;
    fn fromArrayLike(items: &[]JsValue, length_val: f64): JsValue;
    fn fromDate(ms: f64): JsValue;
    fn fromRegExp(pattern: string, flags: string): JsValue;
    fn fromError(name: string, message: string): JsValue;
    fn fromMap(entries: &[]JsEntry): JsValue;
    fn fromSet(items: &[]JsValue): JsValue;
    fn fromPromise(): JsValue;
    fn fromThenable(): JsValue;
    fn fromPlainObject(entries: &[]JsEntry): JsValue;
    fn fromObject(entries: &[]JsEntry): JsValue;
    fn fromPrototype(): JsValue;
    fn fromIterable(items: &[]JsValue): JsValue;
    fn nonCoercibleObject(): JsValue;
    fn withCustomToString(s: string): JsValue;
}

export class TypeErrorDetail {
    message: string,
    code: string,
    error_name: string,
}

export class EnsureOptions {
    name: string,
    error_message: string,
    error_code: string,
    error_name: string,
    is_optional: bool,
    has_default: bool,
    default_val: JsValue,
    has_min: bool,
    min_val: f64,
    has_max: bool,
    max_val: f64,
    allow_string: bool,
    deny_empty: bool,
    allowed_keys: &[]string,
    has_allowed_keys: bool,
    ensure_item: EnsureItemFn?,
    ensure_property_value: EnsureItemFn?,
}

export class EnsureResult {
    ok: bool,
    value: JsValue,
    err_detail: TypeErrorDetail,
    fn success(val: JsValue): EnsureResult;
    fn failure(detail: TypeErrorDetail): EnsureResult;
}

export fn formatNumberString(allocator: std.mem.Allocator, num: f64): string ! AnyErr;
export class OptString {
    has_value: bool,
    value: string,
    fn some(v: string): OptString;
    fn none(): OptString;
}

export fn safeToString(allocator: std.mem.Allocator, value: JsValue): OptString ! AnyErr;
export fn toShortString(allocator: std.mem.Allocator, value: JsValue): string ! AnyErr;
export fn resolveErrorMessage(allocator: std.mem.Allocator, default_message: string, value: JsValue, options: EnsureOptions): string ! AnyErr;
export fn resolveException(allocator: std.mem.Allocator, value: JsValue, default_message: string, options: EnsureOptions): EnsureResult ! AnyErr;
export fn ensureMin(allocator: std.mem.Allocator, raw_value: JsValue, coerced: f64, options: EnsureOptions): EnsureResult ! AnyErr;
export fn ensureMax(allocator: std.mem.Allocator, raw_value: JsValue, coerced: f64, options: EnsureOptions): EnsureResult ! AnyErr;
export fn trimWhitespace(s: string): string;
export fn containsKey(keys: &[]string, target: string): bool;
export fn isValue(value: JsValue): bool;
export fn ensureValue(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isObject(value: JsValue): bool;
export fn coerceString(allocator: std.mem.Allocator, value: JsValue): OptString ! AnyErr;
export fn ensureString(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn coerceNumber(value: JsValue): f64?;
export fn ensureNumber(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn coerceFinite(value: JsValue): f64?;
export fn ensureFinite(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn coerceInteger(value: JsValue): f64?;
export fn ensureInteger(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn coerceSafeInteger(value: JsValue): i64?;
export fn ensureSafeInteger(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn coerceNaturalNumber(value: JsValue): f64?;
export fn ensureNaturalNumber(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn coerceArrayLength(value: JsValue): u64?;
export fn ensureArrayLength(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn coerceBigInt(value: JsValue): i128?;
export fn ensureBigInt(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn coerceTimeValue(value: JsValue): i64?;
export fn ensureTimeValue(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn ensureObject(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isPrototype(value: JsValue): bool;
export fn isPlainObject(value: JsValue): bool;
export fn ensurePlainObject(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isArray(value: JsValue): bool;
export fn ensureArray(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isArrayLike(value: JsValue, options: EnsureOptions): bool;
export fn ensureArrayLike(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isIterable(value: JsValue, options: EnsureOptions): bool;
export fn ensureIterable(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isFunction(value: JsValue): bool;
export fn ensureFunction(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isPlainFunction(value: JsValue): bool;
export fn ensurePlainFunction(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isConstructor(value: JsValue): bool;
export fn ensureConstructor(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isDate(value: JsValue): bool;
export fn ensureDate(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isError(value: JsValue): bool;
export fn ensureError(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isRegExp(value: JsValue): bool;
export fn ensureRegExp(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isMap(value: JsValue): bool;
export fn ensureMap(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isSet(value: JsValue): bool;
export fn ensureSet(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isPromise(value: JsValue): bool;
export fn ensurePromise(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export fn isThenable(value: JsValue): bool;
export fn ensureThenable(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! AnyErr;
export class ValidationDatum {
    name: string,
    value: JsValue,
    validator: EnsureItemFn,
    options: EnsureOptions?,
}

export class EnsureBatchResult {
    ok: bool,
    values: []JsValue,
    err_detail: TypeErrorDetail,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn ensure(allocator: std.mem.Allocator, data: &[]ValidationDatum, global_options: EnsureOptions?): EnsureBatchResult ! AnyErr;
