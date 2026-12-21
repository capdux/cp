// Default locale messages, setLocale, template interpolation, and ValidationError for yup.
import { isSpace, isAlnum, strEq } from "cap:ascii";
import { YupValue, printValue, createStandardPath } from "./value.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct LocaleParams {
    path: string = "",
    original_path: string = "",
    label: string = "",
    type_name: string = "",
    value: YupValue = YupValue.undef(),
    original_value: YupValue = YupValue.undef(),
    min: YupValue = YupValue.undef(),
    max: YupValue = YupValue.undef(),
    less: YupValue = YupValue.undef(),
    more: YupValue = YupValue.undef(),
    length: YupValue = YupValue.undef(),
    values: string = "",
    regex: string = "",
    unknown: string = "",
    properties: string = "",
    precision: YupValue = YupValue.undef(),
    expected_len: usize = 0,
    actual_len: usize = 0,
    is_array_value: bool = false,

    fn copy(): LocaleParams {
        return LocaleParams{
            path: _.path, original_path: _.original_path, label: _.label, type_name: _.type_name,
            value: _.value, original_value: _.original_value, min: _.min, max: _.max,
            less: _.less, more: _.more, length: _.length, values: _.values, regex: _.regex,
            unknown: _.unknown, properties: _.properties, precision: _.precision,
            expected_len: _.expected_len, actual_len: _.actual_len, is_array_value: _.is_array_value,
        };
    }
}

pub type MessageFormatFn = fn (std.mem.Allocator, LocaleParams) string ! anyerror;

pub struct MessageTemplate {
    text: string = "",
    formatter: MessageFormatFn? = null,

    static fn fromString(s: string): MessageTemplate { return MessageTemplate{ text: s, formatter: null }; }
    static fn fromFn(f: MessageFormatFn): MessageTemplate { return MessageTemplate{ text: "", formatter: f }; }
    fn isEmpty(): bool { return _.text.len == 0 && _.formatter == null; }
}

pub fn formatNotType(allocator: std.mem.Allocator, params: LocaleParams): string! {
    let eff_path = if (params.label.len > 0) params.label else if (params.path.len > 0) params.path else "this";
    let val_str = try printValue(allocator, params.value, true);
    let cast_msg: string = ".";
    if (!params.original_value.isAbsent() && !params.original_value.equals(params.value)) {
        let orig_str = try printValue(allocator, params.original_value, true);
        cast_msg = try std.fmt.allocPrint(allocator, " (cast from the value `{s}`).", .{orig_str});
    }
    if (!strEq(params.type_name, "mixed")) {
        return try std.fmt.allocPrint(allocator, "{s} must be a `{s}` type, but the final value was: `{s}`{s}", .{ eff_path, params.type_name, val_str, cast_msg });
    }
    return try std.fmt.allocPrint(allocator, "{s} must match the configured type. The validated value was: `{s}`{s}", .{ eff_path, val_str, cast_msg });
}

pub fn formatTupleNotType(allocator: std.mem.Allocator, params: LocaleParams): string! {
    let eff_path = if (params.label.len > 0) params.label else if (params.path.len > 0) params.path else "this";
    if (params.is_array_value) {
        let val_str = try printValue(allocator, params.value, true);
        if (params.actual_len < params.expected_len) {
            return try std.fmt.allocPrint(allocator, "{s} tuple value has too few items, expected a length of {d} but got {d} for value: `{s}`", .{ eff_path, params.expected_len, params.actual_len, val_str });
        }
        if (params.actual_len > params.expected_len) {
            return try std.fmt.allocPrint(allocator, "{s} tuple value has too many items, expected a length of {d} but got {d} for value: `{s}`", .{ eff_path, params.expected_len, params.actual_len, val_str });
        }
    }
    return try formatNotType(allocator, params);
}

pub struct MixedLocale {
    default_msg: MessageTemplate = MessageTemplate.fromString("${path} is invalid"),
    required: MessageTemplate = MessageTemplate.fromString("${path} is a required field"),
    defined: MessageTemplate = MessageTemplate.fromString("${path} must be defined"),
    not_null: MessageTemplate = MessageTemplate.fromString("${path} cannot be null"),
    one_of: MessageTemplate = MessageTemplate.fromString("${path} must be one of the following values: ${values}"),
    not_one_of: MessageTemplate = MessageTemplate.fromString("${path} must not be one of the following values: ${values}"),
    not_type: MessageTemplate = MessageTemplate.fromFn(formatNotType),
}

pub struct StringLocale {
    length: MessageTemplate = MessageTemplate.fromString("${path} must be exactly ${length} characters"),
    min: MessageTemplate = MessageTemplate.fromString("${path} must be at least ${min} characters"),
    max: MessageTemplate = MessageTemplate.fromString("${path} must be at most ${max} characters"),
    matches: MessageTemplate = MessageTemplate.fromString("${path} must match the following: \"${regex}\""),
    email: MessageTemplate = MessageTemplate.fromString("${path} must be a valid email"),
    url: MessageTemplate = MessageTemplate.fromString("${path} must be a valid URL"),
    uuid: MessageTemplate = MessageTemplate.fromString("${path} must be a valid UUID"),
    datetime: MessageTemplate = MessageTemplate.fromString("${path} must be a valid ISO date-time"),
    datetime_precision: MessageTemplate = MessageTemplate.fromString("${path} must be a valid ISO date-time with a sub-second precision of exactly ${precision} digits"),
    datetime_offset: MessageTemplate = MessageTemplate.fromString("${path} must be a valid ISO date-time with UTC \"Z\" timezone"),
    trim: MessageTemplate = MessageTemplate.fromString("${path} must be a trimmed string"),
    lowercase: MessageTemplate = MessageTemplate.fromString("${path} must be a lowercase string"),
    uppercase: MessageTemplate = MessageTemplate.fromString("${path} must be a upper case string"),
}

pub struct NumberLocale {
    min: MessageTemplate = MessageTemplate.fromString("${path} must be greater than or equal to ${min}"),
    max: MessageTemplate = MessageTemplate.fromString("${path} must be less than or equal to ${max}"),
    less_than: MessageTemplate = MessageTemplate.fromString("${path} must be less than ${less}"),
    more_than: MessageTemplate = MessageTemplate.fromString("${path} must be greater than ${more}"),
    positive: MessageTemplate = MessageTemplate.fromString("${path} must be a positive number"),
    negative: MessageTemplate = MessageTemplate.fromString("${path} must be a negative number"),
    integer: MessageTemplate = MessageTemplate.fromString("${path} must be an integer"),
}

pub struct DateLocale {
    min: MessageTemplate = MessageTemplate.fromString("${path} field must be later than ${min}"),
    max: MessageTemplate = MessageTemplate.fromString("${path} field must be at earlier than ${max}"),
}

pub struct BooleanLocale {
    is_value: MessageTemplate = MessageTemplate.fromString("${path} field must be ${value}"),
}

pub struct ObjectLocale {
    no_unknown: MessageTemplate = MessageTemplate.fromString("${path} field has unspecified keys: ${unknown}"),
    exact: MessageTemplate = MessageTemplate.fromString("${path} object contains unknown properties: ${properties}"),
}

pub struct ArrayLocale {
    min: MessageTemplate = MessageTemplate.fromString("${path} field must have at least ${min} items"),
    max: MessageTemplate = MessageTemplate.fromString("${path} field must have less than or equal to ${max} items"),
    length: MessageTemplate = MessageTemplate.fromString("${path} must have ${length} items"),
}

pub struct TupleLocale {
    not_type: MessageTemplate = MessageTemplate.fromFn(formatTupleNotType),
}

pub struct LocaleMessages {
    mixed: MixedLocale = MixedLocale{},
    string: StringLocale = StringLocale{},
    number: NumberLocale = NumberLocale{},
    date: DateLocale = DateLocale{},
    boolean: BooleanLocale = BooleanLocale{},
    object: ObjectLocale = ObjectLocale{},
    array: ArrayLocale = ArrayLocale{},
    tuple: TupleLocale = TupleLocale{},
}

pub struct LocaleOverride {
    mixed_default: string? = null, mixed_required: string? = null, mixed_defined: string? = null,
    mixed_not_null: string? = null, mixed_one_of: string? = null, mixed_not_one_of: string? = null,
    string_length: string? = null, string_min: string? = null, string_max: string? = null,
    string_matches: string? = null, string_email: string? = null, string_url: string? = null,
    string_uuid: string? = null, string_datetime: string? = null, string_datetime_precision: string? = null,
    string_datetime_offset: string? = null, string_trim: string? = null, string_lowercase: string? = null,
    string_uppercase: string? = null, number_min: string? = null, number_max: string? = null,
    number_less_than: string? = null, number_more_than: string? = null, number_positive: string? = null,
    number_negative: string? = null, number_integer: string? = null, date_min: string? = null,
    date_max: string? = null, boolean_is_value: string? = null, object_no_unknown: string? = null,
    object_exact: string? = null, array_min: string? = null, array_max: string? = null, array_length: string? = null,
}

let g_locale: LocaleMessages = LocaleMessages{};

pub fn defaultLocale(): LocaleMessages { return g_locale; }
pub fn resetLocale() { g_locale = LocaleMessages{}; }

pub fn setLocale(c: LocaleOverride) {
    if (v := c.mixed_default) g_locale.mixed.default_msg = MessageTemplate.fromString(v);
    if (v := c.mixed_required) g_locale.mixed.required = MessageTemplate.fromString(v);
    if (v := c.mixed_defined) g_locale.mixed.defined = MessageTemplate.fromString(v);
    if (v := c.mixed_not_null) g_locale.mixed.not_null = MessageTemplate.fromString(v);
    if (v := c.mixed_one_of) g_locale.mixed.one_of = MessageTemplate.fromString(v);
    if (v := c.mixed_not_one_of) g_locale.mixed.not_one_of = MessageTemplate.fromString(v);
    if (v := c.string_length) g_locale.string.length = MessageTemplate.fromString(v);
    if (v := c.string_min) g_locale.string.min = MessageTemplate.fromString(v);
    if (v := c.string_max) g_locale.string.max = MessageTemplate.fromString(v);
    if (v := c.string_matches) g_locale.string.matches = MessageTemplate.fromString(v);
    if (v := c.string_email) g_locale.string.email = MessageTemplate.fromString(v);
    if (v := c.string_url) g_locale.string.url = MessageTemplate.fromString(v);
    if (v := c.string_uuid) g_locale.string.uuid = MessageTemplate.fromString(v);
    if (v := c.string_datetime) g_locale.string.datetime = MessageTemplate.fromString(v);
    if (v := c.string_datetime_precision) g_locale.string.datetime_precision = MessageTemplate.fromString(v);
    if (v := c.string_datetime_offset) g_locale.string.datetime_offset = MessageTemplate.fromString(v);
    if (v := c.string_trim) g_locale.string.trim = MessageTemplate.fromString(v);
    if (v := c.string_lowercase) g_locale.string.lowercase = MessageTemplate.fromString(v);
    if (v := c.string_uppercase) g_locale.string.uppercase = MessageTemplate.fromString(v);
    if (v := c.number_min) g_locale.number.min = MessageTemplate.fromString(v);
    if (v := c.number_max) g_locale.number.max = MessageTemplate.fromString(v);
    if (v := c.number_less_than) g_locale.number.less_than = MessageTemplate.fromString(v);
    if (v := c.number_more_than) g_locale.number.more_than = MessageTemplate.fromString(v);
    if (v := c.number_positive) g_locale.number.positive = MessageTemplate.fromString(v);
    if (v := c.number_negative) g_locale.number.negative = MessageTemplate.fromString(v);
    if (v := c.number_integer) g_locale.number.integer = MessageTemplate.fromString(v);
    if (v := c.date_min) g_locale.date.min = MessageTemplate.fromString(v);
    if (v := c.date_max) g_locale.date.max = MessageTemplate.fromString(v);
    if (v := c.boolean_is_value) g_locale.boolean.is_value = MessageTemplate.fromString(v);
    if (v := c.object_no_unknown) g_locale.object.no_unknown = MessageTemplate.fromString(v);
    if (v := c.object_exact) g_locale.object.exact = MessageTemplate.fromString(v);
    if (v := c.array_min) g_locale.array.min = MessageTemplate.fromString(v);
    if (v := c.array_max) g_locale.array.max = MessageTemplate.fromString(v);
    if (v := c.array_length) g_locale.array.length = MessageTemplate.fromString(v);
}

fn lookupParam(allocator: std.mem.Allocator, key: string, params: LocaleParams): string! {
    let eff_path = if (params.label.len > 0) params.label else if (params.path.len > 0) params.path else "this";
    if (strEq(key, "path")) return try unsafe { allocator.dupe(u8, eff_path) };
    if (strEq(key, "originalPath")) return try unsafe { allocator.dupe(u8, params.original_path) };
    if (strEq(key, "label")) return try unsafe { allocator.dupe(u8, if (params.label.len > 0) params.label else "undefined") };
    if (strEq(key, "type")) return try unsafe { allocator.dupe(u8, params.type_name) };
    if (strEq(key, "value")) return try printValue(allocator, params.value, false);
    if (strEq(key, "originalValue")) return try printValue(allocator, params.original_value, false);
    if (strEq(key, "min")) return try printValue(allocator, params.min, false);
    if (strEq(key, "max")) return try printValue(allocator, params.max, false);
    if (strEq(key, "less")) return try printValue(allocator, params.less, false);
    if (strEq(key, "more")) return try printValue(allocator, params.more, false);
    if (strEq(key, "length")) return try printValue(allocator, params.length, false);
    if (strEq(key, "values")) return try unsafe { allocator.dupe(u8, params.values) };
    if (strEq(key, "regex")) return try unsafe { allocator.dupe(u8, params.regex) };
    if (strEq(key, "unknown")) return try unsafe { allocator.dupe(u8, params.unknown) };
    if (strEq(key, "properties")) return try unsafe { allocator.dupe(u8, params.properties) };
    if (strEq(key, "precision")) return try printValue(allocator, params.precision, false);
    return try unsafe { allocator.dupe(u8, "undefined") };
}

pub fn formatErrorMessage(allocator: std.mem.Allocator, tmpl: MessageTemplate, raw_params: LocaleParams): string! {
    let params = raw_params.copy();
    params.original_path = raw_params.path;
    if (f := tmpl.formatter) return try f(allocator, params);
    let out = OwnedBytes.init(allocator);
    let s = tmpl.text;
    let i: usize = 0;
    while (i < s.len) {
        if (i + 2 < s.len && s[i] == '$' && s[i + 1] == '{') {
            let j = i + 2;
            while (j < s.len && isSpace(s[j])) j += 1;
            let k_start = j;
            while (j < s.len && (isAlnum(s[j]) || s[j] == '_')) j += 1;
            let k_end = j;
            while (j < s.len && isSpace(s[j])) j += 1;
            if (j < s.len && s[j] == '}' && k_end > k_start) {
                try out.appendSlice(try lookupParam(allocator, s[k_start..k_end], params));
                i = j + 1;
                continue;
            }
        }
        try out.appendByte(s[i]);
        i += 1;
    }
    return try out.toOwnedSlice();
}

pub struct StandardIssue {
    message: string,
    path: ([]string)? = null,
}

pub type ValidationFailure = ValidationError;

pub struct ValidationError {
    name: string = "ValidationError",
    message: string = "",
    value: YupValue = YupValue.undef(),
    path: string = "",
    error_type: string = "",
    errors: []const string = [],
    inner: []const ValidationError = [],
    params: LocaleParams? = null,

    static fn formatError(allocator: std.mem.Allocator, tmpl: MessageTemplate, params: LocaleParams): string! {
        return try formatErrorMessage(allocator, tmpl, params);
    }

    static fn isError(err: ValidationError?): bool {
        if (e := err) return strEq(e.name, "ValidationError");
        return false;
    }

    static fn initSingle(allocator: std.mem.Allocator, msg: string, value: YupValue, field_path: string, err_type: string, params: LocaleParams?): ValidationFailure! {
        let errs = try unsafe { allocator.alloc(string, 1) };
        errs[0] = msg;
        return ValidationError{ message: msg, value: value, path: field_path, error_type: err_type, errors: errs, params: params };
    }

    static fn fromErrors(allocator: std.mem.Allocator, list: []const ValidationError, value: YupValue, field_path: string, err_type: string): ValidationFailure! {
        let flat_msgs = std.ArrayList(string).empty;
        let flat_inner = std.ArrayList(ValidationError).empty;
        for (item of list) {
            for (m of item.errors) try flat_msgs.append(allocator, m);
            if (item.inner.len > 0) {
                for (sub of item.inner) try flat_inner.append(allocator, sub);
            } else {
                try flat_inner.append(allocator, item);
            }
        }
        let msgs_slice = try flat_msgs.toOwnedSlice(allocator);
        let inner_slice = try flat_inner.toOwnedSlice(allocator);
        let summary = if (msgs_slice.len > 1)
            try std.fmt.allocPrint(allocator, "{d} errors occurred", .{msgs_slice.len})
        else if (msgs_slice.len == 1) msgs_slice[0] else "";
        return ValidationError{ message: summary, value: value, path: field_path, error_type: err_type, errors: msgs_slice, inner: inner_slice };
    }
}

pub fn issuesFromValidationError(allocator: std.mem.Allocator, err: ValidationError, parent_path: string): ([]StandardIssue)! {
    let out = std.ArrayList(StandardIssue).empty;
    let combined_path = if (parent_path.len > 0 && err.path.len > 0)
        try std.fmt.allocPrint(allocator, "{s}.{s}", .{ parent_path, err.path })
    else if (parent_path.len > 0) parent_path else err.path;

    if (err.inner.len == 0 && err.errors.len > 0) {
        let std_path = createStandardPath(allocator, combined_path);
        for (m of err.errors) try out.append(allocator, StandardIssue{ message: m, path: std_path });
        return try out.toOwnedSlice(allocator);
    }
    for (sub of err.inner) {
        for (si of try issuesFromValidationError(allocator, sub, combined_path)) try out.append(allocator, si);
    }
    return try out.toOwnedSlice(allocator);
}
