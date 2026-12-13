// Type definitions for CP

export enum ValueKind {
    Undefined,
    Null,
    Boolean,
    Number,
    String,
    Date,
    Array,
    Object
}

export class DateValue {
    timestamp_ms: i64,
    valid: bool,
    fn invalid(): DateValue;
    fn fromMs(ms: i64): DateValue;
    fn fromYmd(year: i64, month: i64, day: i64): DateValue;
    fn isValid(): bool;
    fn getTime(): i64;
    fn toIsoString(allocator: std.mem.Allocator): !string;
}

export fn isLeapYear(year: i64): bool;
export fn daysInMonth(year: i64, month: i64): i64;
export fn civilToDays(year: i64, month: i64, day: i64): i64;
export class ObjectEntry {
    key: string,
    value: Value,
}

export class Value {
    kind: ValueKind,
    bool_val: bool,
    num_val: f64,
    str_val: string,
    date_val: DateValue,
    arr_val: &[]Value,
    obj_val: &[]ObjectEntry,
    type_name: string,
    fn undef(): Value;
    fn nil(): Value;
    fn fromBool(b: bool): Value;
    fn fromNumber(n: f64): Value;
    fn fromInt(n: i64): Value;
    fn fromString(s: string): Value;
    fn fromDate(d: DateValue): Value;
    fn fromArray(items: &[]Value): Value;
    fn fromObject(entries: &[]ObjectEntry): Value;
    fn fromInstance(class_name: string, entries: &[]ObjectEntry): Value;
    fn isUndefined(): bool;
    fn isNull(): bool;
    fn isNullOrUndefined(): bool;
    fn isBool(): bool;
    fn isNumber(): bool;
    fn isRawNumber(): bool;
    fn isString(): bool;
    fn isDate(): bool;
    fn isValidDate(): bool;
    fn isArray(): bool;
    fn isObject(): bool;
    fn getTypeName(): string;
    fn getField(key: string): Value?;
    fn getFieldOrUndefined(key: string): Value;
    fn hasField(key: string): bool;
    fn getIndex(idx: usize): Value?;
    fn equals(other: Value): bool;
    fn toString(allocator: std.mem.Allocator): !string;
}

export fn convertToArray(allocator: std.mem.Allocator, val: Value): !&[]Value;
export fn stripObjectFields(allocator: std.mem.Allocator, obj: Value, keep_keys: &[]string): !Value;
export fn parseUintRange(s: string, start: usize, end: usize): i64?;
export fn parseFloatStrict(s: string): f64?;
export class ValidationTypes {
    fn isValid(t: string): bool;
}

export class ContextEntry {
    key: string,
    value: Value,
}

export class ValidationArguments {
    value: Value,
    constraints: &[]Value,
    targetName: string,
    object: Value,
    property: string,
}

export class ValidationOptions {
    each: bool,
    message: string?,
    message_fn: DefaultMessageFn?,
    groups: &[]string,
    always: bool?,
    context: &[]ContextEntry,
}

export class ValidatorOptions {
    enableDebugMessages: bool,
    skipUndefinedProperties: bool,
    skipNullProperties: bool,
    skipMissingProperties: bool,
    whitelist: bool,
    forbidNonWhitelisted: bool,
    groups: &[]string,
    always: bool,
    strictGroups: bool,
    dismissDefaultMessages: bool,
    validationErrorTarget: bool,
    validationErrorValue: bool,
    forbidUnknownValues: bool,
    stopAtFirstError: bool,
}

export class ValidatorConstraintInterface {
    name: string,
    async_flag: bool,
    validate_fn: ValidatorConstraintFn,
    default_message_fn: DefaultMessageFn?,
    default_message: string,
    fn validate(value: Value, args: ValidationArguments): bool;
    fn defaultMessage(allocator: std.mem.Allocator, args: ValidationArguments): string ! AnyErr;
}

export class ConstraintMetadata {
    target: string,
    name: string,
    async_flag: bool,
    instance: ValidatorConstraintInterface,
}

export class ValidationMetadataArgs {
    type_name: string,
    target: string,
    propertyName: string,
    constraintCls: string,
    constraints: &[]Value,
    validationOptions: ValidationOptions,
    validateIf: ConditionalFn?,
}

export class ValidationMetadata {
    type_name: string,
    target: string,
    propertyName: string,
    constraintCls: string,
    constraints: &[]Value,
    message: string?,
    message_fn: DefaultMessageFn?,
    groups: &[]string,
    always: bool?,
    each: bool,
    context: &[]ContextEntry,
    validateIf: ConditionalFn?,
    fn fromArgs(args: ValidationMetadataArgs): ValidationMetadata;
}

export class ValidationSchemaRule {
    type_name: string,
    constraintCls: string,
    constraints: &[]Value,
    options: ValidationOptions,
}

export class ValidationSchemaProperty {
    property: string,
    rules: &[]ValidationSchemaRule,
}

export class ValidationSchema {
    name: string,
    properties: &[]ValidationSchemaProperty,
}

export class ValidationSchemaToMetadataTransformer {
    fn transform(allocator: std.mem.Allocator, schema: ValidationSchema): ![]ValidationMetadata;
}

export class PropertyMetadataGroup {
    propertyName: string,
    metadatas: &[]ValidationMetadata,
}

export class InheritanceEdge {
    child: string,
    parent: string,
}

export class MetadataStorage {
    validationMetadatas: std.ArrayList(ValidationMetadata),
    constraintMetadatas: std.ArrayList(ConstraintMetadata),
    inheritanceEdges: std.ArrayList(InheritanceEdge),
    fn hasValidationMetaData(): bool;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn registerInheritance(_: auto, allocator: std.mem.Allocator, child: string, parent: string): !void;
    fn isDescendantOf(child: string, ancestor: string): bool;
    fn addValidationSchema(_: auto, allocator: std.mem.Allocator, schema: ValidationSchema): !void;
    fn addValidationMetadata(_: auto, allocator: std.mem.Allocator, metadata: ValidationMetadata): !void;
    fn addConstraintMetadata(_: auto, allocator: std.mem.Allocator, metadata: ConstraintMetadata): !void;
    fn groupByPropertyName(allocator: std.mem.Allocator, metadatas: &[]ValidationMetadata): ![]PropertyMetadataGroup;
    fn getTargetValidationMetadatas(allocator: std.mem.Allocator, targetConstructor: string, targetSchema: string?, always: bool, strictGroups: bool, groups: &[]string): ![]ValidationMetadata;
    fn getTargetValidatorConstraints(allocator: std.mem.Allocator, target: string): ![]ConstraintMetadata;
}

export fn getMetadataStorage(): &mut MetadataStorage;
export fn resetMetadataStorage(allocator: std.mem.Allocator);
export class ValidationDecoratorOptions {
    target: string,
    propertyName: string,
    name: string,
    options: ValidationOptions,
    constraints: &[]Value,
    validator: ValidatorConstraintInterface,
    async_flag: bool,
}

export fn registerDecorator(allocator: std.mem.Allocator, opts: ValidationDecoratorOptions): !void;
export class ValidateByOptions {
    name: string,
    constraints: &[]Value,
    validator: ValidatorConstraintInterface,
    async_flag: bool,
}

export fn ValidateBy(allocator: std.mem.Allocator, target: string, propertyName: string, options: ValidateByOptions, validationOptions: ValidationOptions): !void;
export fn ValidatorConstraint(allocator: std.mem.Allocator, name: string, async_flag: bool, validate_fn: ValidatorConstraintFn, default_message_fn: DefaultMessageFn?): !void;
export fn registerRule(allocator: std.mem.Allocator, target: string, property: string, name: string, validate_fn: ValidatorConstraintFn, default_message: string, constraints: &[]Value, opts: ValidationOptions): !void;
export fn buildMessageText(allocator: std.mem.Allocator, template: string, each: bool): !string;
export fn constraintToString(allocator: std.mem.Allocator, constraint: Value): !string;
export class ValidationUtils {
    fn replaceAll(allocator: std.mem.Allocator, input: string, needle: string, replacement: string): !string;
    fn replaceMessageSpecialTokens(allocator: std.mem.Allocator, message: string?, message_fn: DefaultMessageFn?, args: ValidationArguments): !string;
}

export class ConstraintEntry {
    key: string,
    message: string,
}

export class ContextMapEntry {
    constraint_key: string,
    entries: &[]ContextEntry,
}

export class ValidationError {
    target_name: string,
    target: Value?,
    property: string,
    value: Value?,
    constraints: &[]ConstraintEntry,
    children: &[]ValidationError,
    contexts: &[]ContextMapEntry,
    fn hasConstraint(key: string): bool;
    fn getConstraint(key: string): string?;
    fn getContext(constraint_key: string): (&[]ContextEntry)?;
    fn toString(allocator: std.mem.Allocator, shouldDecorate: bool, hasParent: bool, parentPath: string, showConstraintMessages: bool): !string;
}

export class ValidationExecutor {
    options: ValidatorOptions,
    ignoreAsyncValidations: bool,
    fn init(options: ValidatorOptions): ValidationExecutor;
    fn execute(allocator: std.mem.Allocator, storage: &mut MetadataStorage, object: Value, targetSchema: string?, errors: &mut std.ArrayList(MutableError)): !void;
    fn whitelist(allocator: std.mem.Allocator, object: Value, grouped: &[]PropertyMetadataGroup, errors: &mut std.ArrayList(MutableError)): !void;
    fn performValidations(allocator: std.mem.Allocator, storage: &mut MetadataStorage, object: Value, value: Value, propertyName: string, definedMetadatas: &[]ValidationMetadata, metadatas: &[]ValidationMetadata, errors: &mut std.ArrayList(MutableError)): !void;
    fn generateValidationError(object: Value, value: Value, propertyName: string): MutableError;
    fn conditionalValidations(object: Value, value: Value, metadatas: &[]ValidationMetadata): bool;
    fn customValidations(allocator: std.mem.Allocator, storage: &mut MetadataStorage, object: Value, value: Value, metadatas: &[]ValidationMetadata, err_item: &mut MutableError): !void;
    fn nestedValidations(allocator: std.mem.Allocator, storage: &mut MetadataStorage, value: Value, metadatas: &[]ValidationMetadata, err_item: &mut MutableError): !void;
    fn mapContexts(allocator: std.mem.Allocator, storage: &mut MetadataStorage, metadatas: &[]ValidationMetadata, err_item: &mut MutableError): !void;
    fn createValidationError(allocator: std.mem.Allocator, object: Value, value: Value, metadata: ValidationMetadata, customMeta: ConstraintMetadata?): !ConstraintEntry;
    fn getConstraintType(metadata: ValidationMetadata, customMeta: ConstraintMetadata?): string;
    fn stripEmptyErrors(allocator: std.mem.Allocator, raw: &[]MutableError): ![]ValidationError;
}

export class Validator {
    fn validate(allocator: std.mem.Allocator, object: Value, options: ValidatorOptions): ![]ValidationError;
    fn validateWithSchema(allocator: std.mem.Allocator, schemaName: string?, object: Value, options: ValidatorOptions): ![]ValidationError;
    fn validateSync(allocator: std.mem.Allocator, object: Value, options: ValidatorOptions): ![]ValidationError;
    fn validateSyncWithSchema(allocator: std.mem.Allocator, schemaName: string?, object: Value, options: ValidatorOptions): ![]ValidationError;
    fn validateOrReject(allocator: std.mem.Allocator, object: Value, options: ValidatorOptions): ![]ValidationError;
}

export fn getValidator(): &mut Validator;
export fn validate(allocator: std.mem.Allocator, object: Value, options: ValidatorOptions): ![]ValidationError;
export fn validateSchema(allocator: std.mem.Allocator, schemaName: string, object: Value, options: ValidatorOptions): ![]ValidationError;
export fn validateSync(allocator: std.mem.Allocator, object: Value, options: ValidatorOptions): ![]ValidationError;
export fn validateSyncSchema(allocator: std.mem.Allocator, schemaName: string, object: Value, options: ValidatorOptions): ![]ValidationError;
export fn validateOrReject(allocator: std.mem.Allocator, object: Value, options: ValidatorOptions): ![]ValidationError;
export fn registerSchema(allocator: std.mem.Allocator, schema: ValidationSchema): !void;
export fn isDefined(value: Value): bool;
export fn equals(value: Value, comparison: Value): bool;
export fn notEquals(value: Value, comparison: Value): bool;
export fn isEmpty(value: Value): bool;
export fn isNotEmpty(value: Value): bool;
export fn isIn(value: Value, possibleValues: &[]Value): bool;
export fn isNotIn(value: Value, possibleValues: &[]Value): bool;
export fn isLatitude(value: Value): bool;
export fn isLongitude(value: Value): bool;
export fn isLatLong(value: Value): bool;
export class IsNumberOptions {
    allowNaN: bool,
    allowInfinity: bool,
    maxDecimalPlaces: usize?,
}

export fn isBoolean(value: Value): bool;
export fn isDate(value: Value): bool;
export fn isString(value: Value): bool;
export fn isNumber(value: Value, options: IsNumberOptions): bool;
export fn isInt(value: Value): bool;
export fn isArray(value: Value): bool;
export fn isEnum(value: Value, enumValues: &[]Value): bool;
export fn isObject(value: Value): bool;
export fn isDivisibleBy(value: Value, divisor: f64): bool;
export fn isPositive(value: Value): bool;
export fn isNegative(value: Value): bool;
export fn min(value: Value, minValue: f64): bool;
export fn max(value: Value, maxValue: f64): bool;
export fn minDate(value: Value, minVal: DateValue): bool;
export fn maxDate(value: Value, maxVal: DateValue): bool;
export fn arrayContains(value: Value, requiredValues: &[]Value): bool;
export fn arrayNotContains(value: Value, forbiddenValues: &[]Value): bool;
export fn arrayNotEmpty(value: Value): bool;
export fn arrayMinSize(value: Value, minSize: usize): bool;
export fn arrayMaxSize(value: Value, maxSize: usize): bool;
export fn arrayUnique(value: Value, identifier: ArrayUniqueIdentifierFn?): bool;
export class IsNotEmptyObjectOptions {
    nullable: bool,
}

export fn isNotEmptyObject(value: Value, options: IsNotEmptyObjectOptions): bool;
export fn isInstance(value: Value, targetClassName: string): bool;
export fn IsDefined(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsOptional(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn Allow(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn ValidateIf(allocator: std.mem.Allocator, target: string, property: string, condition: ConditionalFn, opts: ValidationOptions): !void;
export fn ValidateNested(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn ValidatePromise(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn Validate(allocator: std.mem.Allocator, target: string, property: string, constraintName: string, constraints: &[]Value, opts: ValidationOptions): !void;
export fn Equals(allocator: std.mem.Allocator, target: string, property: string, comparison: Value, opts: ValidationOptions): !void;
export fn NotEquals(allocator: std.mem.Allocator, target: string, property: string, comparison: Value, opts: ValidationOptions): !void;
export fn IsEmpty(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsNotEmpty(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsIn(allocator: std.mem.Allocator, target: string, property: string, values: &[]Value, opts: ValidationOptions): !void;
export fn IsNotIn(allocator: std.mem.Allocator, target: string, property: string, values: &[]Value, opts: ValidationOptions): !void;
export fn IsLatitude(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsLongitude(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsLatLong(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsBoolean(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsDate(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsString(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsNumber(allocator: std.mem.Allocator, target: string, property: string, numOpts: IsNumberOptions, opts: ValidationOptions): !void;
export fn IsInt(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsArray(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsEnum(allocator: std.mem.Allocator, target: string, property: string, enumValues: &[]Value, opts: ValidationOptions): !void;
export fn IsObject(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsDivisibleBy(allocator: std.mem.Allocator, target: string, property: string, num: f64, opts: ValidationOptions): !void;
export fn IsPositive(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsNegative(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn Min(allocator: std.mem.Allocator, target: string, property: string, minV: f64, opts: ValidationOptions): !void;
export fn Max(allocator: std.mem.Allocator, target: string, property: string, maxV: f64, opts: ValidationOptions): !void;
export fn MinDate(allocator: std.mem.Allocator, target: string, property: string, d: DateValue, opts: ValidationOptions): !void;
export fn MaxDate(allocator: std.mem.Allocator, target: string, property: string, d: DateValue, opts: ValidationOptions): !void;
export fn ArrayContains(allocator: std.mem.Allocator, target: string, property: string, values: &[]Value, opts: ValidationOptions): !void;
export fn ArrayNotContains(allocator: std.mem.Allocator, target: string, property: string, values: &[]Value, opts: ValidationOptions): !void;
export fn ArrayNotEmpty(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn ArrayMinSize(allocator: std.mem.Allocator, target: string, property: string, minSize: usize, opts: ValidationOptions): !void;
export fn ArrayMaxSize(allocator: std.mem.Allocator, target: string, property: string, maxSize: usize, opts: ValidationOptions): !void;
export fn ArrayUnique(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsNotEmptyObject(allocator: std.mem.Allocator, target: string, property: string, objOpts: IsNotEmptyObjectOptions, opts: ValidationOptions): !void;
export fn IsInstance(allocator: std.mem.Allocator, target: string, property: string, targetClassName: string, opts: ValidationOptions): !void;
export fn contains(value: Value, seed: string): bool;
export fn notContains(value: Value, seed: string): bool;
export fn isAlpha(value: Value): bool;
export fn isAlphanumeric(value: Value): bool;
export fn isAscii(value: Value): bool;
export fn isBase32(value: Value, crockford: bool): bool;
export fn isBase58(value: Value): bool;
export fn isBase64(value: Value, urlSafe: bool): bool;
export fn isBooleanString(value: Value): bool;
export fn isNumberString(value: Value, noSymbols: bool): bool;
export class IsDecimalOptions {
    force_decimal: bool,
    decimal_digits_min: usize,
    decimal_digits_max: usize?,
}

export fn isDecimal(value: Value, opts: IsDecimalOptions): bool;
export fn isOctal(value: Value): bool;
export fn isHexadecimal(value: Value): bool;
export fn isByteLength(value: Value, minBytes: usize, maxBytes: usize?): bool;
export fn length(value: Value, minLen: usize, maxLen: usize?): bool;
export fn minLength(value: Value, minLen: usize): bool;
export fn maxLength(value: Value, maxLen: usize): bool;
export fn isLowercase(value: Value): bool;
export fn isUppercase(value: Value): bool;
export fn isFullWidth(value: Value): bool;
export fn isHalfWidth(value: Value): bool;
export fn isVariableWidth(value: Value): bool;
export fn isMultibyte(value: Value): bool;
export fn isSurrogatePair(value: Value): bool;
export fn isHexColor(value: Value): bool;
export fn isRgbColor(value: Value, includePercentValues: bool): bool;
export fn isHSL(value: Value): bool;
export fn matches(value: Value, pattern: string, modifiers: string): bool;
export fn Contains(allocator: std.mem.Allocator, target: string, property: string, seed: string, opts: ValidationOptions): !void;
export fn NotContains(allocator: std.mem.Allocator, target: string, property: string, seed: string, opts: ValidationOptions): !void;
export fn IsAlpha(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsAlphanumeric(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsAscii(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsBase32(allocator: std.mem.Allocator, target: string, property: string, crockford: bool, opts: ValidationOptions): !void;
export fn IsBase58(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsBase64(allocator: std.mem.Allocator, target: string, property: string, urlSafe: bool, opts: ValidationOptions): !void;
export fn IsBooleanString(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsNumberString(allocator: std.mem.Allocator, target: string, property: string, noSymbols: bool, opts: ValidationOptions): !void;
export fn IsDecimal(allocator: std.mem.Allocator, target: string, property: string, decOpts: IsDecimalOptions, opts: ValidationOptions): !void;
export fn IsOctal(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsHexadecimal(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsByteLength(allocator: std.mem.Allocator, target: string, property: string, minB: usize, maxB: usize?, opts: ValidationOptions): !void;
export fn Length(allocator: std.mem.Allocator, target: string, property: string, minL: usize, maxL: usize?, opts: ValidationOptions): !void;
export fn MinLength(allocator: std.mem.Allocator, target: string, property: string, minL: usize, opts: ValidationOptions): !void;
export fn MaxLength(allocator: std.mem.Allocator, target: string, property: string, maxL: usize, opts: ValidationOptions): !void;
export fn IsLowercase(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsUppercase(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsFullWidth(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsHalfWidth(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsVariableWidth(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsMultibyte(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsSurrogatePair(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsHexColor(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsRgbColor(allocator: std.mem.Allocator, target: string, property: string, includePercent: bool, opts: ValidationOptions): !void;
export fn IsHSL(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn Matches(allocator: std.mem.Allocator, target: string, property: string, pattern: string, modifiers: string, opts: ValidationOptions): !void;
export fn isFQDN(value: Value, requireTld: bool, allowUnderscores: bool): bool;
export fn isEmail(value: Value): bool;
export fn isUrl(value: Value, requireProtocol: bool): bool;
export fn isDataURI(value: Value): bool;
export fn isMagnetURI(value: Value): bool;
export fn isIP(value: Value, version: u8): bool;
export fn isPort(value: Value): bool;
export fn isMacAddress(value: Value, noSeparators: bool): bool;
export fn isUUID(value: Value, version: u8): bool;
export fn isMongoId(value: Value): bool;
export fn isFirebasePushId(value: Value): bool;
export fn isJSON(value: Value): bool;
export fn isJWT(value: Value): bool;
export fn isMimeType(value: Value): bool;
export fn isSemVer(value: Value): bool;
export fn isHash(value: Value, algorithm: string): bool;
export fn isBtcAddress(value: Value): bool;
export fn isEthereumAddress(value: Value): bool;
export fn isISO8601(value: Value, strict: bool): bool;
export fn isDateString(value: Value, strict: bool): bool;
export fn isRFC3339(value: Value): bool;
export fn isMilitaryTime(value: Value): bool;
export fn isTimeZone(value: Value): bool;
export class StrongPasswordOptions {
    minLength: usize,
    minLowercase: usize,
    minUppercase: usize,
    minNumbers: usize,
    minSymbols: usize,
}

export fn isStrongPassword(value: Value, opts: StrongPasswordOptions): bool;
export fn IsEmail(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsFQDN(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsUrl(allocator: std.mem.Allocator, target: string, property: string, requireProtocol: bool, opts: ValidationOptions): !void;
export fn IsDataURI(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsMagnetURI(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsIP(allocator: std.mem.Allocator, target: string, property: string, version: u8, opts: ValidationOptions): !void;
export fn IsPort(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsMacAddress(allocator: std.mem.Allocator, target: string, property: string, noSeparators: bool, opts: ValidationOptions): !void;
export fn IsUUID(allocator: std.mem.Allocator, target: string, property: string, version: u8, opts: ValidationOptions): !void;
export fn IsMongoId(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsFirebasePushId(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsJSON(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsJWT(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsMimeType(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsSemVer(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsHash(allocator: std.mem.Allocator, target: string, property: string, algorithm: string, opts: ValidationOptions): !void;
export fn IsBtcAddress(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsEthereumAddress(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsISO8601(allocator: std.mem.Allocator, target: string, property: string, strict: bool, opts: ValidationOptions): !void;
export fn IsDateString(allocator: std.mem.Allocator, target: string, property: string, strict: bool, opts: ValidationOptions): !void;
export fn IsRFC3339(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsMilitaryTime(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsTimeZone(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsStrongPassword(allocator: std.mem.Allocator, target: string, property: string, pwdOpts: StrongPasswordOptions, opts: ValidationOptions): !void;
export fn isCreditCard(value: Value): bool;
export fn isCurrency(value: Value): bool;
export fn isIBAN(value: Value): bool;
export fn isBIC(value: Value): bool;
export fn isEAN(value: Value): bool;
export fn isISBN(value: Value, version: u8): bool;
export fn isISIN(value: Value): bool;
export fn isISSN(value: Value, requireHyphen: bool): bool;
export fn isISRC(value: Value): bool;
export fn isISO31661Alpha2(value: Value): bool;
export fn isISO31661Alpha3(value: Value): bool;
export fn isISO31661Numeric(value: Value): bool;
export fn isISO4217CurrencyCode(value: Value): bool;
export fn isISO6391(value: Value): bool;
export fn isLocale(value: Value): bool;
export fn isMobilePhone(value: Value, locale: string): bool;
export fn isPhoneNumber(value: Value, region: string): bool;
export fn isPostalCode(value: Value, locale: string): bool;
export fn isPassportNumber(value: Value, countryCode: string): bool;
export fn isIdentityCard(value: Value, locale: string): bool;
export fn isTaxId(value: Value, locale: string): bool;
export fn IsCreditCard(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsCurrency(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsIBAN(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsBIC(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsEAN(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsISBN(allocator: std.mem.Allocator, target: string, property: string, version: u8, opts: ValidationOptions): !void;
export fn IsISIN(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsISSN(allocator: std.mem.Allocator, target: string, property: string, requireHyphen: bool, opts: ValidationOptions): !void;
export fn IsISRC(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsISO31661Alpha2(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsISO31661Alpha3(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsISO31661Numeric(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsISO4217CurrencyCode(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsISO6391(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsLocale(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions): !void;
export fn IsMobilePhone(allocator: std.mem.Allocator, target: string, property: string, locale: string, opts: ValidationOptions): !void;
export fn IsPhoneNumber(allocator: std.mem.Allocator, target: string, property: string, region: string, opts: ValidationOptions): !void;
export fn IsPostalCode(allocator: std.mem.Allocator, target: string, property: string, locale: string, opts: ValidationOptions): !void;
export fn IsPassportNumber(allocator: std.mem.Allocator, target: string, property: string, countryCode: string, opts: ValidationOptions): !void;
export fn IsIdentityCard(allocator: std.mem.Allocator, target: string, property: string, locale: string, opts: ValidationOptions): !void;
export fn IsTaxId(allocator: std.mem.Allocator, target: string, property: string, locale: string, opts: ValidationOptions): !void;
