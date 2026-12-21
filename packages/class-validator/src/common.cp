// Common, typechecker, number, date, array, and object validators & decorator registrars.
import { strEq } from "cap:ascii";
import { Value, DateValue, parseFloatStrict } from "./value.cp";
import {
    ValidationTypes,
    ValidationOptions,
    ValidationArguments,
    ConditionalFn,
    ValidatorConstraintInterface,
    ValidationMetadata,
    ValidationMetadataArgs,
    ConstraintMetadata,
    registerRule,
    getMetadataStorage,
} from "./metadata.cp";
const std = @import("std");

// ===========================================================================
// Common Validators
// ===========================================================================

pub const IS_DEFINED: string = "isDefined";
pub const EQUALS: string = "equals";
pub const NOT_EQUALS: string = "notEquals";
pub const IS_EMPTY: string = "isEmpty";
pub const IS_NOT_EMPTY: string = "isNotEmpty";
pub const IS_IN: string = "isIn";
pub const IS_NOT_IN: string = "isNotIn";
pub const IS_LATITUDE: string = "isLatitude";
pub const IS_LONGITUDE: string = "isLongitude";
pub const IS_LATLONG: string = "isLatLong";

pub fn isDefined(value: Value): bool {
    return value.kind != .Undefined && value.kind != .Null;
}

pub fn equals(value: Value, comparison: Value): bool {
    return value.equals(comparison);
}

pub fn notEquals(value: Value, comparison: Value): bool {
    return !value.equals(comparison);
}

pub fn isEmpty(value: Value): bool {
    if (value.kind == .Undefined || value.kind == .Null) return true;
    if (value.kind == .String && value.str_val.len == 0) return true;
    return false;
}

pub fn isNotEmpty(value: Value): bool {
    return !isEmpty(value);
}

pub fn isIn(value: Value, possibleValues: []const Value): bool {
    for (item of possibleValues) {
        if (value.equals(item)) return true;
    }
    return false;
}

pub fn isNotIn(value: Value, possibleValues: []const Value): bool {
    return !isIn(value, possibleValues);
}

pub fn isLatitude(value: Value): bool {
    if (value.kind == .Number) {
        return !std.math.isNan(value.num_val) && value.num_val >= -90.0 && value.num_val <= 90.0;
    }
    if (value.kind == .String) {
        if (n := parseFloatStrict(value.str_val)) {
            return !std.math.isNan(n) && n >= -90.0 && n <= 90.0;
        }
    }
    return false;
}

pub fn isLongitude(value: Value): bool {
    if (value.kind == .Number) {
        return !std.math.isNan(value.num_val) && value.num_val >= -180.0 && value.num_val <= 180.0;
    }
    if (value.kind == .String) {
        if (n := parseFloatStrict(value.str_val)) {
            return !std.math.isNan(n) && n >= -180.0 && n <= 180.0;
        }
    }
    return false;
}

pub fn isLatLong(value: Value): bool {
    if (value.kind != .String) return false;
    let s = value.str_val;
    let comma_idx: usize? = null;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == ',') {
            if (comma_idx != null) return false;
            comma_idx = i;
        }
    }
    if (idx := comma_idx) {
        let lat_str = s[0..idx];
        let lon_str = s[idx + 1 .. s.len];
        return isLatitude(Value.fromString(lat_str)) && isLongitude(Value.fromString(lon_str));
    }
    return false;
}

// ===========================================================================
// Typechecker Validators
// ===========================================================================

pub const IS_BOOLEAN: string = "isBoolean";
pub const IS_DATE: string = "isDate";
pub const IS_STRING: string = "isString";
pub const IS_NUMBER: string = "isNumber";
pub const IS_INT: string = "isInt";
pub const IS_ARRAY: string = "isArray";
pub const IS_ENUM: string = "isEnum";
pub const IS_OBJECT: string = "isObject";

pub struct IsNumberOptions {
    allowNaN: bool = false,
    allowInfinity: bool = false,
    maxDecimalPlaces: usize? = null,
}

pub fn isBoolean(value: Value): bool {
    return value.kind == .Boolean;
}

pub fn isDate(value: Value): bool {
    return value.kind == .Date && value.date_val.valid;
}

pub fn isString(value: Value): bool {
    return value.kind == .String;
}

pub fn isNumber(value: Value, options: IsNumberOptions): bool {
    if (value.kind != .Number) return false;
    let n = value.num_val;
    if (std.math.isNan(n)) return options.allowNaN;
    if (std.math.isInf(n)) return options.allowInfinity;
    if (max_dp := options.maxDecimalPlaces) {
        let abs_n = @abs(n);
        let scale: f64 = std.math.pow(f64, 10.0, @floatFromInt(max_dp));
        let scaled = abs_n * scale;
        let rounded = @round(scaled);
        if (@abs(scaled - rounded) > 1e-9) return false;
    }
    return true;
}

pub fn isInt(value: Value): bool {
    if (value.kind != .Number) return false;
    let n = value.num_val;
    if (std.math.isNan(n) || std.math.isInf(n)) return false;
    return @floor(n) == n;
}

pub fn isArray(value: Value): bool {
    return value.kind == .Array;
}

pub fn isEnum(value: Value, enumValues: []const Value): bool {
    for (ev of enumValues) {
        if (value.equals(ev)) return true;
    }
    return false;
}

pub fn isObject(value: Value): bool {
    return value.kind == .Object;
}

// ===========================================================================
// Number Validators
// ===========================================================================

pub const IS_DIVISIBLE_BY: string = "isDivisibleBy";
pub const IS_POSITIVE: string = "isPositive";
pub const IS_NEGATIVE: string = "isNegative";
pub const MIN: string = "min";
pub const MAX: string = "max";

pub fn isDivisibleBy(value: Value, divisor: f64): bool {
    if (!value.isNumber()) return false;
    if (divisor == 0.0 || std.math.isNan(divisor) || std.math.isInf(divisor)) return false;
    let rem = @mod(value.num_val, divisor);
    return @abs(rem) < 1e-9 || @abs(rem - @abs(divisor)) < 1e-9;
}

pub fn isPositive(value: Value): bool {
    return value.isNumber() && value.num_val > 0.0;
}

pub fn isNegative(value: Value): bool {
    return value.isNumber() && value.num_val < 0.0;
}

pub fn min(value: Value, minValue: f64): bool {
    return value.isNumber() && value.num_val >= minValue;
}

pub fn max(value: Value, maxValue: f64): bool {
    return value.isNumber() && value.num_val <= maxValue;
}

// ===========================================================================
// Date Validators
// ===========================================================================

pub const MIN_DATE: string = "minDate";
pub const MAX_DATE: string = "maxDate";

pub fn minDate(value: Value, minVal: DateValue): bool {
    if (!isDate(value) || !minVal.valid) return false;
    return value.date_val.timestamp_ms >= minVal.timestamp_ms;
}

pub fn maxDate(value: Value, maxVal: DateValue): bool {
    if (!isDate(value) || !maxVal.valid) return false;
    return value.date_val.timestamp_ms <= maxVal.timestamp_ms;
}

// ===========================================================================
// Array Validators
// ===========================================================================

pub const ARRAY_CONTAINS: string = "arrayContains";
pub const ARRAY_NOT_CONTAINS: string = "arrayNotContains";
pub const ARRAY_NOT_EMPTY: string = "arrayNotEmpty";
pub const ARRAY_MIN_SIZE: string = "arrayMinSize";
pub const ARRAY_MAX_SIZE: string = "arrayMaxSize";
pub const ARRAY_UNIQUE: string = "arrayUnique";

pub fn arrayContains(value: Value, requiredValues: []const Value): bool {
    if (value.kind != .Array) return false;
    for (req of requiredValues) {
        let found = false;
        for (item of value.arr_val) {
            if (item.equals(req)) {
                found = true;
                break;
            }
        }
        if (!found) return false;
    }
    return true;
}

pub fn arrayNotContains(value: Value, forbiddenValues: []const Value): bool {
    if (value.kind != .Array) return false;
    for (forb of forbiddenValues) {
        for (item of value.arr_val) {
            if (item.equals(forb)) return false;
        }
    }
    return true;
}

pub fn arrayNotEmpty(value: Value): bool {
    return value.kind == .Array && value.arr_val.len > 0;
}

pub fn arrayMinSize(value: Value, minSize: usize): bool {
    return value.kind == .Array && value.arr_val.len >= minSize;
}

pub fn arrayMaxSize(value: Value, maxSize: usize): bool {
    return value.kind == .Array && value.arr_val.len <= maxSize;
}

pub type ArrayUniqueIdentifierFn = fn (item: Value) Value;

pub fn arrayUnique(value: Value, identifier: ArrayUniqueIdentifierFn?): bool {
    if (value.kind != .Array) return false;
    let items = value.arr_val;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        let vi = items[i];
        if (id_fn := identifier) { vi = id_fn(items[i]); }
        let j: usize = i + 1;
        while (j < items.len) : (j += 1) {
            let vj = items[j];
            if (id_fn := identifier) { vj = id_fn(items[j]); }
            if (vi.equals(vj)) return false;
        }
    }
    return true;
}

// ===========================================================================
// Object Validators
// ===========================================================================

pub const IS_NOT_EMPTY_OBJECT: string = "isNotEmptyObject";
pub const IS_INSTANCE: string = "isInstance";

pub struct IsNotEmptyObjectOptions {
    nullable: bool = false,
}

pub fn isNotEmptyObject(value: Value, options: IsNotEmptyObjectOptions): bool {
    if (value.kind != .Object) return false;
    if (value.obj_val.len == 0) return false;
    if (options.nullable) return true;
    for (entry of value.obj_val) {
        if (!entry.value.isNullOrUndefined()) return true;
    }
    return false;
}

pub fn isInstance(value: Value, targetClassName: string): bool {
    if (targetClassName.len == 0) return false;
    if (strEq(value.getTypeName(), targetClassName)) return true;
    if (value.kind == .Object && value.type_name.len > 0) {
        return getMetadataStorage().isDescendantOf(value.type_name, targetClassName);
    }
    return false;
}

// ===========================================================================
// Decorator Registrars (Common, Typechecker, Number, Date, Array, Object)
// ===========================================================================

fn isDefinedValidate(v: Value, args: ValidationArguments): bool { * = args; return isDefined(v); }

pub fn IsDefined(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    let storage = getMetadataStorage();
    try storage.addConstraintMetadata(allocator, ConstraintMetadata{
        target: IS_DEFINED,
        name: IS_DEFINED,
        instance: ValidatorConstraintInterface{
            name: IS_DEFINED,
            validate_fn: isDefinedValidate,
            default_message: "$property should not be null or undefined",
        },
    });
    try storage.addValidationMetadata(allocator, ValidationMetadata.fromArgs(ValidationMetadataArgs{
        type_name: ValidationTypes.IS_DEFINED,
        target: target,
        propertyName: property,
        constraintCls: IS_DEFINED,
        validationOptions: opts,
    }));
}

fn isOptionalCond(object: Value, value: Value): bool { * = object; return value.kind != .Null && value.kind != .Undefined; }

pub fn IsOptional(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try getMetadataStorage().addValidationMetadata(allocator, ValidationMetadata.fromArgs(ValidationMetadataArgs{
        type_name: ValidationTypes.CONDITIONAL_VALIDATION, target: target, propertyName: property, validationOptions: opts, validateIf: isOptionalCond,
    }));
}

pub fn Allow(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try getMetadataStorage().addValidationMetadata(allocator, ValidationMetadata.fromArgs(ValidationMetadataArgs{
        type_name: ValidationTypes.WHITELIST, target: target, propertyName: property, validationOptions: opts,
    }));
}

pub fn ValidateIf(allocator: std.mem.Allocator, target: string, property: string, condition: ConditionalFn, opts: ValidationOptions)! {
    try getMetadataStorage().addValidationMetadata(allocator, ValidationMetadata.fromArgs(ValidationMetadataArgs{
        type_name: ValidationTypes.CONDITIONAL_VALIDATION, target: target, propertyName: property, validationOptions: opts, validateIf: condition,
    }));
}

pub fn ValidateNested(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try getMetadataStorage().addValidationMetadata(allocator, ValidationMetadata.fromArgs(ValidationMetadataArgs{
        type_name: ValidationTypes.NESTED_VALIDATION, target: target, propertyName: property, validationOptions: opts,
    }));
}

pub fn ValidatePromise(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try getMetadataStorage().addValidationMetadata(allocator, ValidationMetadata.fromArgs(ValidationMetadataArgs{
        type_name: ValidationTypes.PROMISE_VALIDATION, target: target, propertyName: property, validationOptions: opts,
    }));
}

pub fn Validate(allocator: std.mem.Allocator, target: string, property: string, constraintName: string, constraints: []const Value, opts: ValidationOptions)! {
    try getMetadataStorage().addValidationMetadata(allocator, ValidationMetadata.fromArgs(ValidationMetadataArgs{
        type_name: ValidationTypes.CUSTOM_VALIDATION, target: target, propertyName: property, constraintCls: constraintName, constraints: constraints, validationOptions: opts,
    }));
}

fn equalsVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && equals(v, args.constraints[0]); }
pub fn Equals(allocator: std.mem.Allocator, target: string, property: string, comparison: Value, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = comparison;
    try registerRule(allocator, target, property, EQUALS, equalsVal, "$property must be equal to $constraint1", cs, opts);
}

fn notEqualsVal(v: Value, args: ValidationArguments): bool { return args.constraints.len == 0 || notEquals(v, args.constraints[0]); }
pub fn NotEquals(allocator: std.mem.Allocator, target: string, property: string, comparison: Value, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = comparison;
    try registerRule(allocator, target, property, NOT_EQUALS, notEqualsVal, "$property should not be equal to $constraint1", cs, opts);
}

fn isEmptyVal(v: Value, args: ValidationArguments): bool { * = args; return isEmpty(v); }
pub fn IsEmpty(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_EMPTY, isEmptyVal, "$property must be empty", [], opts);
}

fn isNotEmptyVal(v: Value, args: ValidationArguments): bool { * = args; return isNotEmpty(v); }
pub fn IsNotEmpty(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_NOT_EMPTY, isNotEmptyVal, "$property should not be empty", [], opts);
}

fn isInVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].kind == .Array && isIn(v, args.constraints[0].arr_val); }
pub fn IsIn(allocator: std.mem.Allocator, target: string, property: string, values: []const Value, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromArray(values);
    try registerRule(allocator, target, property, IS_IN, isInVal, "$property must be one of the following values: $constraint1", cs, opts);
}

fn isNotInVal(v: Value, args: ValidationArguments): bool { return args.constraints.len == 0 || args.constraints[0].kind != .Array || isNotIn(v, args.constraints[0].arr_val); }
pub fn IsNotIn(allocator: std.mem.Allocator, target: string, property: string, values: []const Value, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromArray(values);
    try registerRule(allocator, target, property, IS_NOT_IN, isNotInVal, "$property should not be one of the following values: $constraint1", cs, opts);
}

fn isLatVal(v: Value, args: ValidationArguments): bool { * = args; return isLatitude(v); }
pub fn IsLatitude(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_LATITUDE, isLatVal, "$property must be a latitude string or number", [], opts);
}

fn isLonVal(v: Value, args: ValidationArguments): bool { * = args; return isLongitude(v); }
pub fn IsLongitude(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_LONGITUDE, isLonVal, "$property must be a longitude string or number", [], opts);
}

fn isLatLongVal(v: Value, args: ValidationArguments): bool { * = args; return isLatLong(v); }
pub fn IsLatLong(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_LATLONG, isLatLongVal, "$property must be a latitude,longitude string", [], opts);
}

fn isBoolVal(v: Value, args: ValidationArguments): bool { * = args; return isBoolean(v); }
pub fn IsBoolean(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_BOOLEAN, isBoolVal, "$property must be a boolean value", [], opts);
}

fn isDateVal(v: Value, args: ValidationArguments): bool { * = args; return isDate(v); }
pub fn IsDate(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_DATE, isDateVal, "$property must be a Date instance", [], opts);
}

fn isStringVal(v: Value, args: ValidationArguments): bool { * = args; return isString(v); }
pub fn IsString(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_STRING, isStringVal, "$property must be a string", [], opts);
}

fn isNumberVal(v: Value, args: ValidationArguments): bool {
    let allow_nan = args.constraints.len > 0 && args.constraints[0].bool_val;
    let allow_inf = args.constraints.len > 1 && args.constraints[1].bool_val;
    let max_dp: usize? = if (args.constraints.len > 2 && args.constraints[2].isNumber()) @intFromFloat(args.constraints[2].num_val) else null;
    return isNumber(v, IsNumberOptions{ allowNaN: allow_nan, allowInfinity: allow_inf, maxDecimalPlaces: max_dp });
}
pub fn IsNumber(allocator: std.mem.Allocator, target: string, property: string, numOpts: IsNumberOptions, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 3) };
    cs[0] = Value.fromBool(numOpts.allowNaN);
    cs[1] = Value.fromBool(numOpts.allowInfinity);
    cs[2] = if (dp := numOpts.maxDecimalPlaces) Value.fromInt(@intCast(dp)) else Value.undef();
    try registerRule(allocator, target, property, IS_NUMBER, isNumberVal, "$property must be a number conforming to the specified constraints", cs, opts);
}

fn isIntVal(v: Value, args: ValidationArguments): bool { * = args; return isInt(v); }
pub fn IsInt(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_INT, isIntVal, "$property must be an integer number", [], opts);
}

fn isArrayVal(v: Value, args: ValidationArguments): bool { * = args; return isArray(v); }
pub fn IsArray(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_ARRAY, isArrayVal, "$property must be an array", [], opts);
}

fn isEnumVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].kind == .Array && isEnum(v, args.constraints[0].arr_val); }
pub fn IsEnum(allocator: std.mem.Allocator, target: string, property: string, enumValues: []const Value, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromArray(enumValues);
    try registerRule(allocator, target, property, IS_ENUM, isEnumVal, "$property must be one of the following values: $constraint1", cs, opts);
}

fn isObjectVal(v: Value, args: ValidationArguments): bool { * = args; return isObject(v); }
pub fn IsObject(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_OBJECT, isObjectVal, "$property must be an object", [], opts);
}

fn isDivisibleByVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].isNumber() && isDivisibleBy(v, args.constraints[0].num_val); }
pub fn IsDivisibleBy(allocator: std.mem.Allocator, target: string, property: string, num: f64, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromNumber(num);
    try registerRule(allocator, target, property, IS_DIVISIBLE_BY, isDivisibleByVal, "$property must be divisible by $constraint1", cs, opts);
}

fn isPositiveVal(v: Value, args: ValidationArguments): bool { * = args; return isPositive(v); }
pub fn IsPositive(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_POSITIVE, isPositiveVal, "$property must be a positive number", [], opts);
}

fn isNegativeVal(v: Value, args: ValidationArguments): bool { * = args; return isNegative(v); }
pub fn IsNegative(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, IS_NEGATIVE, isNegativeVal, "$property must be a negative number", [], opts);
}

fn minVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].isNumber() && min(v, args.constraints[0].num_val); }
pub fn Min(allocator: std.mem.Allocator, target: string, property: string, minV: f64, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromNumber(minV);
    try registerRule(allocator, target, property, MIN, minVal, "$property must not be less than $constraint1", cs, opts);
}

fn maxVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].isNumber() && max(v, args.constraints[0].num_val); }
pub fn Max(allocator: std.mem.Allocator, target: string, property: string, maxV: f64, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromNumber(maxV);
    try registerRule(allocator, target, property, MAX, maxVal, "$property must not be greater than $constraint1", cs, opts);
}

fn minDateVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].kind == .Date && minDate(v, args.constraints[0].date_val); }
pub fn MinDate(allocator: std.mem.Allocator, target: string, property: string, d: DateValue, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromDate(d);
    try registerRule(allocator, target, property, MIN_DATE, minDateVal, "minimal allowed date for $property is $constraint1", cs, opts);
}

fn maxDateVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].kind == .Date && maxDate(v, args.constraints[0].date_val); }
pub fn MaxDate(allocator: std.mem.Allocator, target: string, property: string, d: DateValue, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromDate(d);
    try registerRule(allocator, target, property, MAX_DATE, maxDateVal, "maximal allowed date for $property is $constraint1", cs, opts);
}

fn arrayContainsVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].kind == .Array && arrayContains(v, args.constraints[0].arr_val); }
pub fn ArrayContains(allocator: std.mem.Allocator, target: string, property: string, values: []const Value, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromArray(values);
    try registerRule(allocator, target, property, ARRAY_CONTAINS, arrayContainsVal, "$property must contain $constraint1 values", cs, opts);
}

fn arrayNotContainsVal(v: Value, args: ValidationArguments): bool { return args.constraints.len == 0 || args.constraints[0].kind != .Array || arrayNotContains(v, args.constraints[0].arr_val); }
pub fn ArrayNotContains(allocator: std.mem.Allocator, target: string, property: string, values: []const Value, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromArray(values);
    try registerRule(allocator, target, property, ARRAY_NOT_CONTAINS, arrayNotContainsVal, "$property should not contain $constraint1 values", cs, opts);
}

fn arrayNotEmptyVal(v: Value, args: ValidationArguments): bool { * = args; return arrayNotEmpty(v); }
pub fn ArrayNotEmpty(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, ARRAY_NOT_EMPTY, arrayNotEmptyVal, "$property should not be empty", [], opts);
}

fn arrayMinSizeVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].isNumber() && arrayMinSize(v, @intFromFloat(args.constraints[0].num_val)); }
pub fn ArrayMinSize(allocator: std.mem.Allocator, target: string, property: string, minSize: usize, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromInt(@intCast(minSize));
    try registerRule(allocator, target, property, ARRAY_MIN_SIZE, arrayMinSizeVal, "$property must contain at least $constraint1 elements", cs, opts);
}

fn arrayMaxSizeVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].isNumber() && arrayMaxSize(v, @intFromFloat(args.constraints[0].num_val)); }
pub fn ArrayMaxSize(allocator: std.mem.Allocator, target: string, property: string, maxSize: usize, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromInt(@intCast(maxSize));
    try registerRule(allocator, target, property, ARRAY_MAX_SIZE, arrayMaxSizeVal, "$property must contain no more than $constraint1 elements", cs, opts);
}

fn arrayUniqueVal(v: Value, args: ValidationArguments): bool { * = args; return arrayUnique(v, null); }
pub fn ArrayUnique(allocator: std.mem.Allocator, target: string, property: string, opts: ValidationOptions)! {
    try registerRule(allocator, target, property, ARRAY_UNIQUE, arrayUniqueVal, "All $property's elements must be unique", [], opts);
}

fn isNotEmptyObjVal(v: Value, args: ValidationArguments): bool { return isNotEmptyObject(v, IsNotEmptyObjectOptions{ nullable: args.constraints.len > 0 && args.constraints[0].bool_val }); }
pub fn IsNotEmptyObject(allocator: std.mem.Allocator, target: string, property: string, objOpts: IsNotEmptyObjectOptions, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromBool(objOpts.nullable);
    try registerRule(allocator, target, property, IS_NOT_EMPTY_OBJECT, isNotEmptyObjVal, "$property must be a non-empty object", cs, opts);
}

fn isInstanceVal(v: Value, args: ValidationArguments): bool { return args.constraints.len > 0 && args.constraints[0].isString() && isInstance(v, args.constraints[0].str_val); }
pub fn IsInstance(allocator: std.mem.Allocator, target: string, property: string, targetClassName: string, opts: ValidationOptions)! {
    let cs = try unsafe { allocator.alloc(Value, 1) }; cs[0] = Value.fromString(targetClassName);
    try registerRule(allocator, target, property, IS_INSTANCE, isInstanceVal, "$property must be an instance of $constraint1", cs, opts);
}
