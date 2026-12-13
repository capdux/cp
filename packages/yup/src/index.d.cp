// Type definitions for CP

export enum YupType {
    Undefined,
    Null,
    Boolean,
    Number,
    String,
    Date,
    Array,
    Object
}

export class YupDate {
    timestamp_ms: i64,
    valid: bool,
    fn invalid(): YupDate;
    fn fromMs(ms: i64): YupDate;
    fn isValid(): bool;
    fn getTime(): i64;
    fn toIsoString(allocator: std.mem.Allocator): !string;
}

export class YupEntry {
    key: string,
    value: YupValue,
}

export class YupValue {
    kind: YupType,
    bool_val: bool,
    num_val: f64,
    str_val: string,
    date_val: YupDate,
    arr_val: &[]YupValue,
    obj_val: &[]YupEntry,
    fn undef(): YupValue;
    fn nil(): YupValue;
    fn fromBool(b: bool): YupValue;
    fn fromNumber(n: f64): YupValue;
    fn fromInt(n: i64): YupValue;
    fn fromString(s: string): YupValue;
    fn fromDate(d: YupDate): YupValue;
    fn fromArray(items: &[]YupValue): YupValue;
    fn fromObject(entries: &[]YupEntry): YupValue;
    fn isUndefined(): bool;
    fn isNull(): bool;
    fn isAbsent(): bool;
    fn isBool(): bool;
    fn isNumber(): bool;
    fn isNaN(): bool;
    fn isString(): bool;
    fn isDate(): bool;
    fn isValidDate(): bool;
    fn isArray(): bool;
    fn isObject(): bool;
    fn isTruthy(): bool;
    fn getField(key: string): YupValue?;
    fn hasField(key: string): bool;
    fn getIndex(idx: usize): YupValue?;
    fn equals(other: YupValue): bool;
}

export fn printNumber(allocator: std.mem.Allocator, val: f64): !string;
export fn printSimpleValue(allocator: std.mem.Allocator, val: YupValue, quote_strings: bool): !string?;
export fn printValue(allocator: std.mem.Allocator, val: YupValue, quote_strings: bool): !string;
export fn cloneValue(allocator: std.mem.Allocator, val: YupValue): !YupValue;
export fn parseJsonValue(allocator: std.mem.Allocator, input: string): YupValue?;
export class PathPart {
    name: string,
    is_bracket: bool,
    is_array: bool,
}

export fn splitPath(allocator: std.mem.Allocator, path: string): ![]PathPart;
export fn getPathValue(allocator: std.mem.Allocator, root: YupValue, path: string): YupValue;
export fn deepHasPath(allocator: std.mem.Allocator, root: YupValue, path: string): bool;
export fn createStandardPath(allocator: std.mem.Allocator, path: string): ([]string)?;
export class LocaleParams {
    path: string,
    original_path: string,
    label: string,
    type_name: string,
    value: YupValue,
    original_value: YupValue,
    min: YupValue,
    max: YupValue,
    less: YupValue,
    more: YupValue,
    length: YupValue,
    values: string,
    regex: string,
    unknown: string,
    properties: string,
    precision: YupValue,
    expected_len: usize,
    actual_len: usize,
    is_array_value: bool,
    fn copy(): LocaleParams;
}

export class MessageTemplate {
    text: string,
    formatter: MessageFormatFn?,
    fn fromString(s: string): MessageTemplate;
    fn fromFn(f: MessageFormatFn): MessageTemplate;
    fn isEmpty(): bool;
}

export class MixedLocale {
    default_msg: MessageTemplate,
    required: MessageTemplate,
    defined: MessageTemplate,
    not_null: MessageTemplate,
    one_of: MessageTemplate,
    not_one_of: MessageTemplate,
    not_type: MessageTemplate,
}

export class StringLocale {
    length: MessageTemplate,
    min: MessageTemplate,
    max: MessageTemplate,
    matches: MessageTemplate,
    email: MessageTemplate,
    url: MessageTemplate,
    uuid: MessageTemplate,
    datetime: MessageTemplate,
    datetime_precision: MessageTemplate,
    datetime_offset: MessageTemplate,
    trim: MessageTemplate,
    lowercase: MessageTemplate,
    uppercase: MessageTemplate,
}

export class NumberLocale {
    min: MessageTemplate,
    max: MessageTemplate,
    less_than: MessageTemplate,
    more_than: MessageTemplate,
    positive: MessageTemplate,
    negative: MessageTemplate,
    integer: MessageTemplate,
}

export class DateLocale {
    min: MessageTemplate,
    max: MessageTemplate,
}

export class BooleanLocale {
    is_value: MessageTemplate,
}

export class ObjectLocale {
    no_unknown: MessageTemplate,
    exact: MessageTemplate,
}

export class ArrayLocale {
    min: MessageTemplate,
    max: MessageTemplate,
    length: MessageTemplate,
}

export class TupleLocale {
    not_type: MessageTemplate,
}

export class LocaleMessages {
    mixed: MixedLocale,
    string: StringLocale,
    number: NumberLocale,
    date: DateLocale,
    boolean: BooleanLocale,
    object: ObjectLocale,
    array: ArrayLocale,
    tuple: TupleLocale,
}

export class LocaleOverride {
    mixed_default: string?,
    mixed_required: string?,
    mixed_defined: string?,
    mixed_not_null: string?,
    mixed_one_of: string?,
    mixed_not_one_of: string?,
    string_length: string?,
    string_min: string?,
    string_max: string?,
    string_matches: string?,
    string_email: string?,
    string_url: string?,
    string_uuid: string?,
    string_datetime: string?,
    string_datetime_precision: string?,
    string_datetime_offset: string?,
    string_trim: string?,
    string_lowercase: string?,
    string_uppercase: string?,
    number_min: string?,
    number_max: string?,
    number_less_than: string?,
    number_more_than: string?,
    number_positive: string?,
    number_negative: string?,
    number_integer: string?,
    date_min: string?,
    date_max: string?,
    boolean_is_value: string?,
    object_no_unknown: string?,
    object_exact: string?,
    array_min: string?,
    array_max: string?,
    array_length: string?,
}

export fn defaultLocale(): LocaleMessages;
export fn resetLocale();
export fn setLocale(c: LocaleOverride);
export fn formatErrorMessage(allocator: std.mem.Allocator, tmpl: MessageTemplate, raw_params: LocaleParams): !string;
export class StandardIssue {
    message: string,
    path: ([]string)?,
}

export class ValidationError {
    name: string,
    message: string,
    value: YupValue,
    path: string,
    error_type: string,
    errors: &[]string,
    inner: &[]ValidationError,
    params: LocaleParams?,
    fn formatError(allocator: std.mem.Allocator, tmpl: MessageTemplate, params: LocaleParams): !string;
    fn isError(err: ValidationError?): bool;
    fn initSingle(allocator: std.mem.Allocator, msg: string, value: YupValue, field_path: string, err_type: string, params: LocaleParams?): !ValidationFailure;
    fn fromErrors(allocator: std.mem.Allocator, list: &[]ValidationError, value: YupValue, field_path: string, err_type: string): !ValidationFailure;
}

export fn issuesFromValidationError(allocator: std.mem.Allocator, err: ValidationError, parent_path: string): ![]StandardIssue;
export class RefDescription {
    kind: string,
    key: string,
}

export class Reference {
    key: string,
    is_context: bool,
    is_value: bool,
    is_sibling: bool,
    path: string,
    map_fn: RefMapFn?,
    fn init(raw_key: string, map_fn: RefMapFn?): Reference;
    fn getValue(allocator: std.mem.Allocator, value: YupValue, parent: YupValue, context: YupValue): YupValue;
    fn cast(allocator: std.mem.Allocator, value: YupValue, parent: YupValue, context: YupValue): YupValue;
    fn describe(): RefDescription;
    fn toString(allocator: std.mem.Allocator): !string;
    fn equals(other: Reference): bool;
}

export fn createRef(key: string): Reference;
export fn refWithMap(key: string, map_fn: RefMapFn): Reference;
export class MaybeRef {
    is_ref: bool,
    literal: YupValue,
    reference: Reference,
    fn fromValue(val: YupValue): MaybeRef;
    fn fromRef(r: Reference): MaybeRef;
    fn resolve(allocator: std.mem.Allocator, value: YupValue, parent: YupValue, context: YupValue): YupValue;
    fn equals(other: MaybeRef): bool;
}

export fn resolveMaybeRef(allocator: std.mem.Allocator, item: MaybeRef, value: YupValue, parent: YupValue, context: YupValue): YupValue;
export class ReferenceSet {
    items: std.ArrayList(MaybeRef),
    fn empty(): ReferenceSet;
    fn len(): usize;
    fn has(item: MaybeRef): bool;
    fn add(_: auto, allocator: std.mem.Allocator, item: MaybeRef): !void;
    fn delete(_: auto, item: MaybeRef);
    fn clone(allocator: std.mem.Allocator): !ReferenceSet;
    fn merge(allocator: std.mem.Allocator, new_items: ReferenceSet, remove_items: ReferenceSet): !ReferenceSet;
    fn resolveAll(allocator: std.mem.Allocator, value: YupValue, parent: YupValue, context: YupValue): ![]YupValue;
    fn formatValues(allocator: std.mem.Allocator): !string;
    fn describe(allocator: std.mem.Allocator): ![]MaybeRef;
}

export class EdgePair {
    from: string,
    to: string,
}

export class FieldDeps {
    key: string,
    deps: &[]string,
}

export fn sortFields(allocator: std.mem.Allocator, field_deps: &[]FieldDeps, excluded_edges: &[]EdgePair): ![]string;
export fn sortErrorsByKeyOrder(keys: &[]string, errs: []ValidationError);
export class IsoDateStruct {
    year: i32,
    month: i32,
    day: i32,
    hour: i32,
    minute: i32,
    second: i32,
    millisecond: i32,
    precision: usize?,
    has_z: bool,
    plus_minus: u8,
    hour_offset: i32,
    minute_offset: i32,
}

export fn parseDateStruct(s: string): IsoDateStruct?;
export fn parseIsoDate(s: string): YupDate;
export fn isValidIsoDateTime(s: string, allow_offset: bool, precision: usize?): bool;
export fn isValidEmail(s: string): bool;
export fn isValidUrl(s: string): bool;
export fn isValidUuid(s: string): bool;
export fn regexSearch(pattern: string, text: string, ci: bool): bool;
export fn toLowerString(allocator: std.mem.Allocator, s: string): !string;
export fn toUpperString(allocator: std.mem.Allocator, s: string): !string;
export fn isLowerString(s: string): bool;
export fn isUpperString(s: string): bool;
export fn toCamelCase(allocator: std.mem.Allocator, s: string): !string;
export fn toSnakeCase(allocator: std.mem.Allocator, s: string): !string;
export fn toConstantCase(allocator: std.mem.Allocator, s: string): !string;
export enum SchemaKind {
    Mixed,
    String,
    Number,
    Boolean,
    Date,
    Array,
    Object,
    Tuple,
    Lazy
}

export fn schemaKindName(kind: SchemaKind): string;
export class MetaEntry {
    key: string,
    value: YupValue,
}

export class MatchesOptions {
    message: string?,
    name: string,
    exclude_empty_string: bool,
    case_insensitive: bool,
}

export class DateTimeOptions {
    message: string?,
    allow_offset: bool,
    precision: usize?,
}

export class ValidateOptions {
    strict: bool?,
    abort_early: bool?,
    recursive: bool?,
    strip_unknown: bool?,
    disable_stack_trace: bool?,
    context: YupValue,
    parent: YupValue,
    value: YupValue,
    original_value: YupValue,
    path: string,
    sync: bool,
    is_validating: bool,
    fn copy(): ValidateOptions;
}

export class TestContext {
    allocator: std.mem.Allocator,
    path: string,
    parent: YupValue,
    context: YupValue,
    original_value: YupValue,
    test_type: string,
    schema: &Schema,
    fn resolve(item: MaybeRef, value: YupValue): YupValue;
}

export enum TestKind {
    Custom,
    RequiredString,
    StringLength,
    StringMin,
    StringMax,
    StringMatches,
    StringEmail,
    StringUrl,
    StringUuid,
    StringDateTime,
    StringDateTimeOffset,
    StringDateTimePrecision,
    StringTrim,
    StringLowercase,
    StringUppercase,
    NumberMin,
    NumberMax,
    NumberLessThan,
    NumberMoreThan,
    NumberInteger,
    BoolIsTrue,
    BoolIsFalse,
    DateMin,
    DateMax,
    ArrayLength,
    ArrayMin,
    ArrayMax,
    ObjectNoUnknown,
    ObjectExact
}

export class TestRule {
    kind: TestKind,
    name: string,
    exclusive: bool,
    skip_absent: bool,
    message: MessageTemplate,
    param_ref: MaybeRef,
    pattern: string,
    case_insensitive: bool,
    exclude_empty: bool,
    allow_offset: bool,
    precision: usize?,
    bool_flag: bool,
    custom_fn: TestFn?,
}

export enum RoundMode {
    Round,
    Ceil,
    Floor,
    Trunc
}

export enum KeyCaseMode {
    Camel,
    Snake,
    Constant,
    Custom
}

export enum TransformKind {
    Custom,
    CoerceString,
    CoerceNumber,
    CoerceBoolean,
    CoerceDate,
    StringTrim,
    StringLowercase,
    StringUppercase,
    StringEnsure,
    NumberTruncate,
    NumberRound,
    ArrayEnsure,
    ArrayCompact,
    ObjectFrom,
    ObjectJson,
    ArrayJson,
    ObjectTransformKeys
}

export class TransformStep {
    kind: TransformKind,
    custom_fn: TransformFn?,
    round_mode: RoundMode,
    compact_fn: CompactRejectorFn?,
    from_key: string,
    to_key: string,
    from_alias: bool,
    key_case_mode: KeyCaseMode,
    key_transform_fn: KeyTransformFn?,
}

export class Condition {
    refs: &[]Reference,
    is_val: YupValue?,
    is_fn: ConditionCheckFn?,
    then_fn: ConditionBranchFn?,
    otherwise_fn: ConditionBranchFn?,
    builder_fn: ConditionBuilderFn?,
    fn fromValue(refs: &[]Reference, expected: YupValue, then_fn: ConditionBranchFn?, otherwise_fn: ConditionBranchFn?): Condition;
    fn fromPredicate(refs: &[]Reference, pred: ConditionCheckFn, then_fn: ConditionBranchFn?, otherwise_fn: ConditionBranchFn?): Condition;
    fn fromBuilder(refs: &[]Reference, builder: ConditionBuilderFn): Condition;
    fn resolve(allocator: std.mem.Allocator, base: &mut Schema, options: ValidateOptions): !&mut Schema;
}

export class ObjectField {
    key: string,
    is_ref: bool,
    schema: (&mut Schema)?,
    ref_val: Reference,
    fn fromSchema(key: string, s: &mut Schema): ObjectField;
    fn fromRef(key: string, r: Reference): ObjectField;
}

export class SchemaSpec {
    strip: bool,
    strict: bool,
    abort_early: bool,
    recursive: bool,
    disable_stack_trace: bool,
    nullable: bool,
    optional: bool,
    coerce: bool,
    no_unknown: bool,
    label: string,
    meta: std.ArrayList(MetaEntry),
    has_default: bool,
    default_val: YupValue,
    default_fn: DefaultValueFn?,
}

export class TestDescription {
    name: string,
    param: YupValue,
}

export class FieldDescription {
    key: string,
    is_ref: bool,
    ref_key: string,
    schema_desc: (&mut SchemaDescription)?,
}

export class SchemaDescription {
    schema_type: string,
    label: string,
    optional: bool,
    nullable: bool,
    has_default: bool,
    default_val: YupValue,
    one_of: &[]MaybeRef,
    not_one_of: &[]MaybeRef,
    tests: &[]TestDescription,
    meta: &[]MetaEntry,
    fields: &[]FieldDescription,
    inner_type: (&mut SchemaDescription)?,
    tuple_types: &[]SchemaDescription,
}

export class ValidateResult {
    ok: bool,
    value: YupValue,
    err: ValidationError?,
}

export class StandardResult {
    ok: bool,
    value: YupValue,
    issues: &[]StandardIssue,
}

export class Schema {
    kind: SchemaKind,
    spec: SchemaSpec,
    custom_check: CustomTypeCheckFn?,
    type_error_msg: MessageTemplate,
    nullable_msg: MessageTemplate,
    optionality_msg: MessageTemplate,
    has_whitelist: bool,
    whitelist: ReferenceSet,
    whitelist_msg: MessageTemplate,
    has_blacklist: bool,
    blacklist: ReferenceSet,
    blacklist_msg: MessageTemplate,
    deps: std.ArrayList(string),
    conditions: std.ArrayList(Condition),
    tests: std.ArrayList(TestRule),
    transforms: std.ArrayList(TransformStep),
    inner_type: (&mut Schema)?,
    fields: std.ArrayList(ObjectField),
    nodes: &[]string,
    excluded_edges: std.ArrayList(EdgePair),
    tuple_types: &[]&mut Schema,
    lazy_builder: LazyBuilderFn?,
    fn create(allocator: std.mem.Allocator, kind: SchemaKind): !&mut Schema;
    fn typeName(): string;
    fn clone(allocator: std.mem.Allocator): !&mut Schema;
    fn label(allocator: std.mem.Allocator, lbl: string): !&mut Schema;
    fn meta(allocator: std.mem.Allocator, key: string, val: YupValue): !&mut Schema;
    fn getMeta(key: string): YupValue?;
    fn strict(allocator: std.mem.Allocator, is_strict: bool): !&mut Schema;
    fn strip(allocator: std.mem.Allocator, do_strip: bool): !&mut Schema;
    fn nullable(allocator: std.mem.Allocator): !&mut Schema;
    fn nonNullable(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn optional(allocator: std.mem.Allocator): !&mut Schema;
    fn defined(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn required(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn notRequired(allocator: std.mem.Allocator): !&mut Schema;
    fn defaultVal(allocator: std.mem.Allocator, val: YupValue): !&mut Schema;
    fn defaultFn(allocator: std.mem.Allocator, f: DefaultValueFn): !&mut Schema;
    fn typeError(allocator: std.mem.Allocator, msg: string): !&mut Schema;
    fn oneOf(allocator: std.mem.Allocator, items: &[]MaybeRef, msg: string?): !&mut Schema;
    fn notOneOf(allocator: std.mem.Allocator, items: &[]MaybeRef, msg: string?): !&mut Schema;
    fn addTransformStep(allocator: std.mem.Allocator, step: TransformStep): !&mut Schema;
    fn transform(allocator: std.mem.Allocator, f: TransformFn): !&mut Schema;
    fn addTestRuleInPlace(_: auto, allocator: std.mem.Allocator, rule: TestRule): !void;
    fn addTestRule(allocator: std.mem.Allocator, rule: TestRule): !&mut Schema;
    fn testFn(allocator: std.mem.Allocator, name: string, msg: string?, f: TestFn): !&mut Schema;
    fn when(allocator: std.mem.Allocator, cond: Condition): !&mut Schema;
    fn length(allocator: std.mem.Allocator, limit: usize, msg: string?): !&mut Schema;
    fn lengthRef(allocator: std.mem.Allocator, limit: MaybeRef, msg: string?): !&mut Schema;
    fn min(allocator: std.mem.Allocator, limit: f64, msg: string?): !&mut Schema;
    fn minRef(allocator: std.mem.Allocator, limit: MaybeRef, msg: string?): !&mut Schema;
    fn max(allocator: std.mem.Allocator, limit: f64, msg: string?): !&mut Schema;
    fn maxRef(allocator: std.mem.Allocator, limit: MaybeRef, msg: string?): !&mut Schema;
    fn matches(allocator: std.mem.Allocator, pattern: string, opts: MatchesOptions): !&mut Schema;
    fn email(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn url(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn uuid(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn datetime(allocator: std.mem.Allocator, opts: DateTimeOptions): !&mut Schema;
    fn trim(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn lowercase(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn uppercase(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn ensure(allocator: std.mem.Allocator): !&mut Schema;
    fn lessThan(allocator: std.mem.Allocator, limit: f64, msg: string?): !&mut Schema;
    fn lessThanRef(allocator: std.mem.Allocator, limit: MaybeRef, msg: string?): !&mut Schema;
    fn moreThan(allocator: std.mem.Allocator, limit: f64, msg: string?): !&mut Schema;
    fn moreThanRef(allocator: std.mem.Allocator, limit: MaybeRef, msg: string?): !&mut Schema;
    fn positive(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn negative(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn integer(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn truncate(allocator: std.mem.Allocator): !&mut Schema;
    fn round(allocator: std.mem.Allocator, method: string?): !&mut Schema;
    fn isTrue(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn isFalse(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn minDate(allocator: std.mem.Allocator, limit: YupDate, msg: string?): !&mut Schema;
    fn minIso(allocator: std.mem.Allocator, iso: string, msg: string?): !&mut Schema;
    fn maxDate(allocator: std.mem.Allocator, limit: YupDate, msg: string?): !&mut Schema;
    fn maxIso(allocator: std.mem.Allocator, iso: string, msg: string?): !&mut Schema;
    fn of(allocator: std.mem.Allocator, elem: &mut Schema): !&mut Schema;
    fn compact(allocator: std.mem.Allocator, rejector: CompactRejectorFn?): !&mut Schema;
    fn json(allocator: std.mem.Allocator): !&mut Schema;
    fn shape(allocator: std.mem.Allocator, additions: &[]ObjectField, excludes: &[]EdgePair): !&mut Schema;
    fn partial(allocator: std.mem.Allocator): !&mut Schema;
    fn deepPartial(allocator: std.mem.Allocator): !&mut Schema;
    fn pick(allocator: std.mem.Allocator, keys: &[]string): !&mut Schema;
    fn omit(allocator: std.mem.Allocator, keys: &[]string): !&mut Schema;
    fn from(allocator: std.mem.Allocator, from_key: string, to_key: string, alias: bool): !&mut Schema;
    fn exact(allocator: std.mem.Allocator, msg: string?): !&mut Schema;
    fn stripUnknown(allocator: std.mem.Allocator): !&mut Schema;
    fn noUnknown(allocator: std.mem.Allocator, no_allow: bool, msg: string?): !&mut Schema;
    fn unknown(allocator: std.mem.Allocator, allow: bool, msg: string?): !&mut Schema;
    fn transformKeys(allocator: std.mem.Allocator, f: KeyTransformFn): !&mut Schema;
    fn camelCase(allocator: std.mem.Allocator): !&mut Schema;
    fn snakeCase(allocator: std.mem.Allocator): !&mut Schema;
    fn constantCase(allocator: std.mem.Allocator): !&mut Schema;
    fn concat(allocator: std.mem.Allocator, other: &Schema): !&mut Schema;
    fn rebuildObjectNodes(_: auto, allocator: std.mem.Allocator): !void;
    fn typeCheck(v: YupValue): bool;
    fn isType(v: YupValue): bool;
    fn resolve(allocator: std.mem.Allocator, options: ValidateOptions): !&mut Schema;
    fn getDefault(allocator: std.mem.Allocator, options: ValidateOptions): YupValue;
    fn findField(key: string): ObjectField?;
    fn applyTransform(allocator: std.mem.Allocator, step: TransformStep, cur: YupValue, raw: YupValue): YupValue;
    fn castInternal(allocator: std.mem.Allocator, raw_value: YupValue, options: ValidateOptions): YupValue;
    fn cast(allocator: std.mem.Allocator, value: YupValue, options: ValidateOptions): !YupValue;
    fn makeError(allocator: std.mem.Allocator, tmpl: MessageTemplate, err_type: string, value: YupValue, params: LocaleParams): !ValidationFailure;
    fn runSingleTestRule(allocator: std.mem.Allocator, rule: TestRule, value: YupValue, original_value: YupValue, options: ValidateOptions): !ValidationError?;
    fn collectUnknownKeys(allocator: std.mem.Allocator, value: YupValue): !string;
    fn validateInternal(allocator: std.mem.Allocator, raw_value: YupValue, options: ValidateOptions, out_errors: &mut std.ArrayList(ValidationError)): !YupValue;
    fn validateSync(allocator: std.mem.Allocator, value: YupValue, options: ValidateOptions): ValidateResult;
    fn validate(allocator: std.mem.Allocator, value: YupValue, options: ValidateOptions): ValidateResult;
    fn isValidSync(allocator: std.mem.Allocator, value: YupValue, options: ValidateOptions): bool;
    fn isValid(allocator: std.mem.Allocator, value: YupValue, options: ValidateOptions): bool;
    fn validateStandard(allocator: std.mem.Allocator, value: YupValue): StandardResult;
    fn describe(allocator: std.mem.Allocator, options: ValidateOptions?): !SchemaDescription;
}

export fn isSchema(s: (&mut Schema)?): bool;
export fn mixed(allocator: std.mem.Allocator): !SchemaPtr;
export fn mixedWithCheck(allocator: std.mem.Allocator, check: CustomTypeCheckFn): !SchemaPtr;
export fn stringSchema(allocator: std.mem.Allocator): !SchemaPtr;
export fn number(allocator: std.mem.Allocator): !SchemaPtr;
export fn boolean(allocator: std.mem.Allocator): !SchemaPtr;
export fn boolSchema(allocator: std.mem.Allocator): !SchemaPtr;
export fn date(allocator: std.mem.Allocator): !SchemaPtr;
export fn object(allocator: std.mem.Allocator): !SchemaPtr;
export fn objectWithShape(allocator: std.mem.Allocator, fields: &[]ObjectField): !SchemaPtr;
export fn array(allocator: std.mem.Allocator): !SchemaPtr;
export fn arrayOf(allocator: std.mem.Allocator, elem: &mut Schema): !SchemaPtr;
export fn tuple(allocator: std.mem.Allocator, schemas: &[]&mut Schema): !SchemaPtr;
export fn lazy(allocator: std.mem.Allocator, builder: LazyBuilderFn): !SchemaPtr;
export class GetInResult {
    schema: &mut Schema,
    parent: YupValue,
    parent_path: string,
    value: YupValue,
}

export fn getIn(allocator: std.mem.Allocator, root_schema: &mut Schema, path: string, root_value: YupValue, context: YupValue): !GetInResult;
export fn reach(allocator: std.mem.Allocator, root_schema: &mut Schema, path: string, root_value: YupValue, context: YupValue): !SchemaPtr;
export fn validateAtPath(allocator: std.mem.Allocator, root_schema: &mut Schema, path: string, value: YupValue, opts: ValidateOptions): ValidateResult;
export fn addMethod(kind: SchemaKind, name: string, func: CustomMethodFn): !void;
export fn invokeMethod(allocator: std.mem.Allocator, schema: &mut Schema, name: string, arg: YupValue): !SchemaPtr;
