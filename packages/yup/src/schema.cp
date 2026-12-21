// Core Schema engine, Condition (when), TestRule, TransformStep, casting, validation, and describe for yup.
import { isSpace, strEq, eqIgnoreCase } from "cap:ascii";
import { YupValue, YupEntry, YupDate, printValue, cloneValue, parseJsonValue, getPathValue, deepHasPath } from "./value.cp";
import { LocaleParams, MessageTemplate, ValidationError, ValidationFailure, StandardIssue, defaultLocale, formatErrorMessage, issuesFromValidationError } from "./locale.cp";
import { Reference, MaybeRef, ReferenceSet, EdgePair, FieldDeps, sortFields, sortErrorsByKeyOrder } from "./ref.cp";
import { parseDateStruct, parseIsoDate, isValidEmail, isValidUrl, isValidUuid, isValidIsoDateTime, regexSearch, toLowerString, toUpperString, isLowerString, isUpperString, toCamelCase, toSnakeCase, toConstantCase } from "./validators.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub enum SchemaKind { Mixed, String, Number, Boolean, Date, Array, Object, Tuple, Lazy }

pub fn schemaKindName(kind: SchemaKind): string {
    switch (kind) {
        .Mixed => return "mixed",
        .String => return "string",
        .Number => return "number",
        .Boolean => return "boolean",
        .Date => return "date",
        .Array => return "array",
        .Object => return "object",
        .Tuple => return "tuple",
        .Lazy => return "lazy",
    }
}

pub struct MetaEntry { key: string, value: YupValue }
pub struct MatchesOptions { message: string? = null, name: string = "matches", exclude_empty_string: bool = false, case_insensitive: bool = false }
pub struct DateTimeOptions { message: string? = null, allow_offset: bool = false, precision: usize? = null }

pub type DefaultValueFn = fn (std.mem.Allocator, ValidateOptions) YupValue;
pub type CustomTypeCheckFn = fn (YupValue) bool;
pub type TransformFn = fn (std.mem.Allocator, YupValue, YupValue) YupValue;
pub type TestFn = fn (YupValue, *const TestContext) bool;
pub type CompactRejectorFn = fn (YupValue, usize) bool;
pub type KeyTransformFn = fn (std.mem.Allocator, string) string ! anyerror;
pub type SchemaPtr = *Schema;
pub type LazyBuilderFn = fn (std.mem.Allocator, YupValue, ValidateOptions) SchemaPtr ! anyerror;
pub type ConditionCheckFn = fn ([]const YupValue) bool;
pub type ConditionBranchFn = fn (std.mem.Allocator, *Schema) SchemaPtr ! anyerror;
pub type ConditionBuilderFn = fn (std.mem.Allocator, []const YupValue, *Schema, ValidateOptions) SchemaPtr ! anyerror;

pub struct ValidateOptions {
    strict: bool? = null,
    abort_early: bool? = null,
    recursive: bool? = null,
    strip_unknown: bool? = null,
    disable_stack_trace: bool? = null,
    context: YupValue = YupValue.undef(),
    parent: YupValue = YupValue.undef(),
    value: YupValue = YupValue.undef(),
    original_value: YupValue = YupValue.undef(),
    path: string = "",
    sync: bool = true,
    is_validating: bool = false,

    fn copy(): ValidateOptions {
        return ValidateOptions{
            strict: _.strict, abort_early: _.abort_early, recursive: _.recursive,
            strip_unknown: _.strip_unknown, disable_stack_trace: _.disable_stack_trace,
            context: _.context, parent: _.parent, value: _.value,
            original_value: _.original_value, path: _.path, sync: _.sync, is_validating: _.is_validating,
        };
    }
}

pub struct TestContext {
    allocator: std.mem.Allocator,
    path: string = "",
    parent: YupValue = YupValue.undef(),
    context: YupValue = YupValue.undef(),
    original_value: YupValue = YupValue.undef(),
    test_type: string = "",
    schema: *const Schema,

    fn resolve(item: MaybeRef, value: YupValue): YupValue {
        return item.resolve(_.allocator, value, _.parent, _.context);
    }
}

pub enum TestKind {
    Custom, RequiredString, StringLength, StringMin, StringMax, StringMatches,
    StringEmail, StringUrl, StringUuid, StringDateTime, StringDateTimeOffset,
    StringDateTimePrecision, StringTrim, StringLowercase, StringUppercase,
    NumberMin, NumberMax, NumberLessThan, NumberMoreThan, NumberInteger,
    BoolIsTrue, BoolIsFalse, DateMin, DateMax, ArrayLength, ArrayMin, ArrayMax,
    ObjectNoUnknown, ObjectExact,
}

pub struct TestRule {
    kind: TestKind,
    name: string = "",
    exclusive: bool = false,
    skip_absent: bool = true,
    message: MessageTemplate = MessageTemplate{},
    param_ref: MaybeRef = MaybeRef.fromValue(YupValue.undef()),
    pattern: string = "",
    case_insensitive: bool = false,
    exclude_empty: bool = false,
    allow_offset: bool = false,
    precision: usize? = null,
    bool_flag: bool = true,
    custom_fn: TestFn? = null,
}

pub enum RoundMode { Round, Ceil, Floor, Trunc }
pub enum KeyCaseMode { Camel, Snake, Constant, Custom }
pub enum TransformKind {
    Custom, CoerceString, CoerceNumber, CoerceBoolean, CoerceDate,
    StringTrim, StringLowercase, StringUppercase, StringEnsure,
    NumberTruncate, NumberRound, ArrayEnsure, ArrayCompact,
    ObjectFrom, ObjectJson, ArrayJson, ObjectTransformKeys,
}

pub struct TransformStep {
    kind: TransformKind,
    custom_fn: TransformFn? = null,
    round_mode: RoundMode = .Round,
    compact_fn: CompactRejectorFn? = null,
    from_key: string = "",
    to_key: string = "",
    from_alias: bool = false,
    key_case_mode: KeyCaseMode = .Camel,
    key_transform_fn: KeyTransformFn? = null,
}

pub struct Condition {
    refs: []const Reference = [],
    is_val: YupValue? = null,
    is_fn: ConditionCheckFn? = null,
    then_fn: ConditionBranchFn? = null,
    otherwise_fn: ConditionBranchFn? = null,
    builder_fn: ConditionBuilderFn? = null,

    static fn fromValue(refs: []const Reference, expected: YupValue, then_fn: ConditionBranchFn?, otherwise_fn: ConditionBranchFn?): Condition {
        return Condition{ refs: refs, is_val: expected, then_fn: then_fn, otherwise_fn: otherwise_fn };
    }
    static fn fromPredicate(refs: []const Reference, pred: ConditionCheckFn, then_fn: ConditionBranchFn?, otherwise_fn: ConditionBranchFn?): Condition {
        return Condition{ refs: refs, is_fn: pred, then_fn: then_fn, otherwise_fn: otherwise_fn };
    }
    static fn fromBuilder(refs: []const Reference, builder: ConditionBuilderFn): Condition {
        return Condition{ refs: refs, builder_fn: builder };
    }

    fn resolve(allocator: std.mem.Allocator, base: *Schema, options: ValidateOptions): (*Schema)! {
        let values = try unsafe { allocator.alloc(YupValue, _.refs.len) };
        let i: usize = 0;
        while (i < _.refs.len) : (i += 1) {
            values[i] = _.refs[i].getValue(allocator, options.value, options.parent, options.context);
        }
        let next_schema: *Schema = base;
        if (bfn := _.builder_fn) {
            next_schema = try bfn(allocator, values, base, options);
        } else {
            let matched = false;
            if (pfn := _.is_fn) {
                matched = pfn(values);
            } else if (expected := _.is_val) {
                matched = true;
                for (v of values) { if (!v.equals(expected)) { matched = false; break; } }
            }
            if (matched) {
                if (tfn := _.then_fn) next_schema = try tfn(allocator, base);
            } else {
                if (ofn := _.otherwise_fn) next_schema = try ofn(allocator, base);
            }
        }
        if (next_schema == base) return base;
        return try next_schema.resolve(allocator, options);
    }
}

pub struct ObjectField {
    key: string,
    is_ref: bool = false,
    schema: (*Schema)? = null,
    ref_val: Reference = Reference{ key: "" },

    static fn fromSchema(key: string, s: *Schema): ObjectField { return ObjectField{ key: key, is_ref: false, schema: s }; }
    static fn fromRef(key: string, r: Reference): ObjectField { return ObjectField{ key: key, is_ref: true, schema: null, ref_val: r }; }
}

pub struct SchemaSpec {
    strip: bool = false,
    strict: bool = false,
    abort_early: bool = true,
    recursive: bool = true,
    disable_stack_trace: bool = false,
    nullable: bool = false,
    optional: bool = true,
    coerce: bool = true,
    no_unknown: bool = false,
    label: string = "",
    meta: std.ArrayList(MetaEntry) = std.ArrayList(MetaEntry).empty,
    has_default: bool = false,
    default_val: YupValue = YupValue.undef(),
    default_fn: DefaultValueFn? = null,
}

pub struct TestDescription { name: string, param: YupValue = YupValue.undef() }
pub struct FieldDescription { key: string, is_ref: bool = false, ref_key: string = "", schema_desc: (*SchemaDescription)? = null }

pub struct SchemaDescription {
    schema_type: string = "mixed",
    label: string = "",
    optional: bool = true,
    nullable: bool = false,
    has_default: bool = false,
    default_val: YupValue = YupValue.undef(),
    one_of: []const MaybeRef = [],
    not_one_of: []const MaybeRef = [],
    tests: []const TestDescription = [],
    meta: []const MetaEntry = [],
    fields: []const FieldDescription = [],
    inner_type: (*SchemaDescription)? = null,
    tuple_types: []const SchemaDescription = [],
}

pub struct ValidateResult { ok: bool = true, value: YupValue = YupValue.undef(), err: ValidationError? = null }
pub struct StandardResult { ok: bool = true, value: YupValue = YupValue.undef(), issues: []const StandardIssue = [] }

fn defaultEmptyArray(allocator: std.mem.Allocator, opts: ValidateOptions): YupValue {
    * = allocator;
    * = opts;
    return YupValue.fromArray([]);
}

pub struct Schema {
    kind: SchemaKind = .Mixed,
    spec: SchemaSpec = SchemaSpec{},
    custom_check: CustomTypeCheckFn? = null,
    type_error_msg: MessageTemplate = MessageTemplate{},
    nullable_msg: MessageTemplate = MessageTemplate{},
    optionality_msg: MessageTemplate = MessageTemplate{},
    has_whitelist: bool = false,
    whitelist: ReferenceSet = ReferenceSet.empty(),
    whitelist_msg: MessageTemplate = MessageTemplate{},
    has_blacklist: bool = false,
    blacklist: ReferenceSet = ReferenceSet.empty(),
    blacklist_msg: MessageTemplate = MessageTemplate{},
    deps: std.ArrayList(string) = std.ArrayList(string).empty,
    conditions: std.ArrayList(Condition) = std.ArrayList(Condition).empty,
    tests: std.ArrayList(TestRule) = std.ArrayList(TestRule).empty,
    transforms: std.ArrayList(TransformStep) = std.ArrayList(TransformStep).empty,
    inner_type: (*Schema)? = null,
    fields: std.ArrayList(ObjectField) = std.ArrayList(ObjectField).empty,
    nodes: []const string = [],
    excluded_edges: std.ArrayList(EdgePair) = std.ArrayList(EdgePair).empty,
    tuple_types: []const (*Schema) = [],
    lazy_builder: LazyBuilderFn? = null,

    static fn create(allocator: std.mem.Allocator, kind: SchemaKind): (*Schema)! {
        let s = try unsafe { allocator.create(Schema) };
        s.* = Schema{
            kind: kind,
            type_error_msg: if (kind == .Tuple) defaultLocale().tuple.not_type else defaultLocale().mixed.not_type,
            nullable_msg: defaultLocale().mixed.not_null,
            optionality_msg: defaultLocale().mixed.defined,
        };
        return s;
    }

    fn typeName(): string { return schemaKindName(_.kind); }

    fn clone(allocator: std.mem.Allocator): (*Schema)! {
        let next = try unsafe { allocator.create(Schema) };
        let meta_copy = ManagedVec<MetaEntry>.init(allocator);
        for (m of _.spec.meta.items) try meta_copy.push(m);
        let spec_copy = _.spec;
        spec_copy.meta = meta_copy;
        if (spec_copy.has_default) spec_copy.default_val = try cloneValue(allocator, spec_copy.default_val);

        let deps_copy = ManagedVec<string>.init(allocator);
        for (d of _.deps.items) try deps_copy.push(d);
        let conds_copy = ManagedVec<Condition>.init(allocator);
        for (c of _.conditions.items) try conds_copy.push(c);
        let tests_copy = ManagedVec<TestRule>.init(allocator);
        for (t of _.tests.items) try tests_copy.push(t);
        let transforms_copy = ManagedVec<TransformStep>.init(allocator);
        for (tr of _.transforms.items) try transforms_copy.push(tr);
        let fields_copy = ManagedVec<ObjectField>.init(allocator);
        for (f of _.fields.items) try fields_copy.push(f);
        let edges_copy = ManagedVec<EdgePair>.init(allocator);
        for (e of _.excluded_edges.items) try edges_copy.push(e);

        next.* = Schema{
            kind: _.kind, spec: spec_copy, custom_check: _.custom_check,
            type_error_msg: _.type_error_msg, nullable_msg: _.nullable_msg, optionality_msg: _.optionality_msg,
            has_whitelist: _.has_whitelist, whitelist: try _.whitelist.clone(allocator), whitelist_msg: _.whitelist_msg,
            has_blacklist: _.has_blacklist, blacklist: try _.blacklist.clone(allocator), blacklist_msg: _.blacklist_msg,
            deps: deps_copy, conditions: conds_copy, tests: tests_copy, transforms: transforms_copy,
            inner_type: _.inner_type, fields: fields_copy, nodes: _.nodes,
            excluded_edges: edges_copy, tuple_types: _.tuple_types, lazy_builder: _.lazy_builder,
        };
        return next;
    }

    fn label(allocator: std.mem.Allocator, lbl: string): (*Schema)! {
        let next = try _.clone(allocator);
        next.spec.label = lbl;
        return next;
    }

    fn meta(allocator: std.mem.Allocator, key: string, val: YupValue): (*Schema)! {
        let next = try _.clone(allocator);
        let i: usize = 0;
        while (i < next.spec.meta.items.len) : (i += 1) {
            if (strEq(next.spec.meta.items[i].key, key)) { next.spec.meta.items[i].value = val; return next; }
        }
        try next.spec.meta.append(allocator, MetaEntry{ key: key, value: val });
        return next;
    }

    fn getMeta(key: string): YupValue? {
        for (m of _.spec.meta.items) { if (strEq(m.key, key)) return m.value; }
        return null;
    }

    fn strict(allocator: std.mem.Allocator, is_strict: bool): (*Schema)! {
        let next = try _.clone(allocator);
        next.spec.strict = is_strict;
        return next;
    }

    fn strip(allocator: std.mem.Allocator, do_strip: bool): (*Schema)! {
        let next = try _.clone(allocator);
        next.spec.strip = do_strip;
        return next;
    }

    fn nullable(allocator: std.mem.Allocator): (*Schema)! {
        let next = try _.clone(allocator);
        next.spec.nullable = true;
        return next;
    }

    fn nonNullable(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        let next = try _.clone(allocator);
        next.spec.nullable = false;
        next.nullable_msg = if (m := msg) MessageTemplate.fromString(m) else defaultLocale().mixed.not_null;
        return next;
    }

    fn optional(allocator: std.mem.Allocator): (*Schema)! {
        let next = try _.clone(allocator);
        next.spec.optional = true;
        return next;
    }

    fn defined(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        let next = try _.clone(allocator);
        next.spec.optional = false;
        next.optionality_msg = if (m := msg) MessageTemplate.fromString(m) else defaultLocale().mixed.defined;
        return next;
    }

    fn required(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        let next = try _.clone(allocator);
        let tmpl = if (m := msg) MessageTemplate.fromString(m) else defaultLocale().mixed.required;
        next.spec.nullable = false;
        next.spec.optional = false;
        next.nullable_msg = tmpl;
        next.optionality_msg = tmpl;
        if (next.kind == .String) {
            try next.addTestRuleInPlace(allocator, TestRule{ kind: .RequiredString, name: "required", exclusive: true, skip_absent: true, message: tmpl });
        }
        return next;
    }

    fn notRequired(allocator: std.mem.Allocator): (*Schema)! {
        let next = try _.clone(allocator);
        next.spec.nullable = true;
        next.spec.optional = true;
        if (next.kind == .String) {
            let i: usize = 0;
            while (i < next.tests.items.len) {
                if (strEq(next.tests.items[i].name, "required")) { * = next.tests.orderedRemove(i); } else i += 1;
            }
        }
        return next;
    }

    fn defaultVal(allocator: std.mem.Allocator, val: YupValue): (*Schema)! {
        let next = try _.clone(allocator);
        next.spec.has_default = true;
        next.spec.default_val = val;
        next.spec.default_fn = null;
        return next;
    }

    fn defaultFn(allocator: std.mem.Allocator, f: DefaultValueFn): (*Schema)! {
        let next = try _.clone(allocator);
        next.spec.has_default = true;
        next.spec.default_fn = f;
        return next;
    }

    fn typeError(allocator: std.mem.Allocator, msg: string): (*Schema)! {
        let next = try _.clone(allocator);
        next.type_error_msg = MessageTemplate.fromString(msg);
        return next;
    }

    fn oneOf(allocator: std.mem.Allocator, items: []const MaybeRef, msg: string?): (*Schema)! {
        let next = try _.clone(allocator);
        for (item of items) { try next.whitelist.add(allocator, item); next.blacklist.delete(item); }
        next.has_whitelist = true;
        next.whitelist_msg = if (m := msg) MessageTemplate.fromString(m) else defaultLocale().mixed.one_of;
        return next;
    }

    fn notOneOf(allocator: std.mem.Allocator, items: []const MaybeRef, msg: string?): (*Schema)! {
        let next = try _.clone(allocator);
        for (item of items) { try next.blacklist.add(allocator, item); next.whitelist.delete(item); }
        next.has_blacklist = true;
        next.blacklist_msg = if (m := msg) MessageTemplate.fromString(m) else defaultLocale().mixed.not_one_of;
        return next;
    }

    fn addTransformStep(allocator: std.mem.Allocator, step: TransformStep): (*Schema)! {
        let next = try _.clone(allocator);
        try next.transforms.append(allocator, step);
        return next;
    }

    fn transform(allocator: std.mem.Allocator, f: TransformFn): (*Schema)! {
        return try _.addTransformStep(allocator, TransformStep{ kind: .Custom, custom_fn: f });
    }

    fn addTestRuleInPlace(*_, allocator: std.mem.Allocator, rule: TestRule)! {
        let has_excl = false;
        if (rule.name.len > 0) {
            for (existing of _.tests.items) {
                if (strEq(existing.name, rule.name) && existing.exclusive) { has_excl = true; break; }
            }
        }
        if ((rule.exclusive || has_excl) && rule.name.len > 0) {
            let i: usize = 0;
            while (i < _.tests.items.len) {
                if (strEq(_.tests.items[i].name, rule.name)) { * = _.tests.orderedRemove(i); } else i += 1;
            }
        }
        try _.tests.append(allocator, rule);
    }

    fn addTestRule(allocator: std.mem.Allocator, rule: TestRule): (*Schema)! {
        let next = try _.clone(allocator);
        try next.addTestRuleInPlace(allocator, rule);
        return next;
    }

    fn testFn(allocator: std.mem.Allocator, name: string, msg: string?, f: TestFn): (*Schema)! {
        let tmpl = if (m := msg) MessageTemplate.fromString(m) else defaultLocale().mixed.default_msg;
        return try _.addTestRule(allocator, TestRule{ kind: .Custom, name: name, skip_absent: false, message: tmpl, custom_fn: f });
    }

    fn when(allocator: std.mem.Allocator, cond: Condition): (*Schema)! {
        let next = try _.clone(allocator);
        for (r of cond.refs) { if (r.is_sibling) try next.deps.append(allocator, r.key); }
        try next.conditions.append(allocator, cond);
        return next;
    }

    // ---- Polymorphic String / Number / Array / Date / Boolean / Object fluent methods ----

    fn length(allocator: std.mem.Allocator, limit: usize, msg: string?): (*Schema)! {
        return try _.lengthRef(allocator, MaybeRef.fromValue(YupValue.fromInt(i64(limit))), msg);
    }

    fn lengthRef(allocator: std.mem.Allocator, limit: MaybeRef, msg: string?): (*Schema)! {
        let is_arr = _.kind == .Array;
        let tmpl = if (m := msg) MessageTemplate.fromString(m) else if (is_arr) defaultLocale().array.length else defaultLocale().string.length;
        return try _.addTestRule(allocator, TestRule{ kind: if (is_arr) .ArrayLength else .StringLength, name: "length", exclusive: true, message: tmpl, param_ref: limit });
    }

    fn min(allocator: std.mem.Allocator, limit: f64, msg: string?): (*Schema)! {
        return try _.minRef(allocator, MaybeRef.fromValue(YupValue.fromNumber(limit)), msg);
    }

    fn minRef(allocator: std.mem.Allocator, limit: MaybeRef, msg: string?): (*Schema)! {
        let kind: TestKind = switch (_.kind) { .String => .StringMin, .Array => .ArrayMin, .Date => .DateMin, else => .NumberMin };
        let def_t = switch (_.kind) { .String => defaultLocale().string.min, .Array => defaultLocale().array.min, .Date => defaultLocale().date.min, else => defaultLocale().number.min };
        let tmpl = if (m := msg) MessageTemplate.fromString(m) else def_t;
        return try _.addTestRule(allocator, TestRule{ kind: kind, name: "min", exclusive: true, message: tmpl, param_ref: limit });
    }

    fn max(allocator: std.mem.Allocator, limit: f64, msg: string?): (*Schema)! {
        return try _.maxRef(allocator, MaybeRef.fromValue(YupValue.fromNumber(limit)), msg);
    }

    fn maxRef(allocator: std.mem.Allocator, limit: MaybeRef, msg: string?): (*Schema)! {
        let kind: TestKind = switch (_.kind) { .String => .StringMax, .Array => .ArrayMax, .Date => .DateMax, else => .NumberMax };
        let def_t = switch (_.kind) { .String => defaultLocale().string.max, .Array => defaultLocale().array.max, .Date => defaultLocale().date.max, else => defaultLocale().number.max };
        let tmpl = if (m := msg) MessageTemplate.fromString(m) else def_t;
        return try _.addTestRule(allocator, TestRule{ kind: kind, name: "max", exclusive: true, message: tmpl, param_ref: limit });
    }

    fn matches(allocator: std.mem.Allocator, pattern: string, opts: MatchesOptions): (*Schema)! {
        let tmpl = if (m := opts.message) MessageTemplate.fromString(m) else defaultLocale().string.matches;
        return try _.addTestRule(allocator, TestRule{
            kind: .StringMatches, name: opts.name, message: tmpl, pattern: pattern,
            case_insensitive: opts.case_insensitive, exclude_empty: opts.exclude_empty_string,
        });
    }

    fn email(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        return try _.addTestRule(allocator, TestRule{ kind: .StringEmail, name: "email", message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().string.email });
    }

    fn url(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        return try _.addTestRule(allocator, TestRule{ kind: .StringUrl, name: "url", message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().string.url });
    }

    fn uuid(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        return try _.addTestRule(allocator, TestRule{ kind: .StringUuid, name: "uuid", message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().string.uuid });
    }

    fn datetime(allocator: std.mem.Allocator, opts: DateTimeOptions): (*Schema)! {
        let s1 = try _.addTestRule(allocator, TestRule{ kind: .StringDateTime, name: "datetime", message: if (m := opts.message) MessageTemplate.fromString(m) else defaultLocale().string.datetime });
        let s2 = try s1.addTestRule(allocator, TestRule{ kind: .StringDateTimeOffset, name: "datetime_offset", message: if (m := opts.message) MessageTemplate.fromString(m) else defaultLocale().string.datetime_offset, allow_offset: opts.allow_offset });
        return try s2.addTestRule(allocator, TestRule{ kind: .StringDateTimePrecision, name: "datetime_precision", message: if (m := opts.message) MessageTemplate.fromString(m) else defaultLocale().string.datetime_precision, precision: opts.precision });
    }

    fn trim(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        let s1 = try _.addTransformStep(allocator, TransformStep{ kind: .StringTrim });
        return try s1.addTestRule(allocator, TestRule{ kind: .StringTrim, name: "trim", message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().string.trim });
    }

    fn lowercase(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        let s1 = try _.addTransformStep(allocator, TransformStep{ kind: .StringLowercase });
        return try s1.addTestRule(allocator, TestRule{ kind: .StringLowercase, name: "string_case", exclusive: true, message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().string.lowercase });
    }

    fn uppercase(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        let s1 = try _.addTransformStep(allocator, TransformStep{ kind: .StringUppercase });
        return try s1.addTestRule(allocator, TestRule{ kind: .StringUppercase, name: "string_case", exclusive: true, message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().string.uppercase });
    }

    fn ensure(allocator: std.mem.Allocator): (*Schema)! {
        if (_.kind == .Array) {
            let s1 = try _.defaultFn(allocator, defaultEmptyArray);
            return try s1.addTransformStep(allocator, TransformStep{ kind: .ArrayEnsure });
        }
        let s1 = try _.defaultVal(allocator, YupValue.fromString(""));
        return try s1.addTransformStep(allocator, TransformStep{ kind: .StringEnsure });
    }

    fn lessThan(allocator: std.mem.Allocator, limit: f64, msg: string?): (*Schema)! {
        return try _.lessThanRef(allocator, MaybeRef.fromValue(YupValue.fromNumber(limit)), msg);
    }
    fn lessThanRef(allocator: std.mem.Allocator, limit: MaybeRef, msg: string?): (*Schema)! {
        return try _.addTestRule(allocator, TestRule{ kind: .NumberLessThan, name: "max", exclusive: true, message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().number.less_than, param_ref: limit });
    }
    fn moreThan(allocator: std.mem.Allocator, limit: f64, msg: string?): (*Schema)! {
        return try _.moreThanRef(allocator, MaybeRef.fromValue(YupValue.fromNumber(limit)), msg);
    }
    fn moreThanRef(allocator: std.mem.Allocator, limit: MaybeRef, msg: string?): (*Schema)! {
        return try _.addTestRule(allocator, TestRule{ kind: .NumberMoreThan, name: "min", exclusive: true, message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().number.more_than, param_ref: limit });
    }
    fn positive(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        return try _.moreThan(allocator, 0.0, msg ?? defaultLocale().number.positive.text);
    }
    fn negative(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        return try _.lessThan(allocator, 0.0, msg ?? defaultLocale().number.negative.text);
    }
    fn integer(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        return try _.addTestRule(allocator, TestRule{ kind: .NumberInteger, name: "integer", message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().number.integer });
    }
    fn truncate(allocator: std.mem.Allocator): (*Schema)! {
        return try _.addTransformStep(allocator, TransformStep{ kind: .NumberTruncate });
    }
    fn round(allocator: std.mem.Allocator, method: string?): (*Schema)! {
        let m = method ?? "round";
        let mode: RoundMode = if (eqIgnoreCase(m, "ceil")) .Ceil else if (eqIgnoreCase(m, "floor")) .Floor else if (eqIgnoreCase(m, "trunc")) .Trunc else if (eqIgnoreCase(m, "round")) .Round else return err.InvalidRoundMethod;
        return try _.addTransformStep(allocator, TransformStep{ kind: .NumberRound, round_mode: mode });
    }

    fn isTrue(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        return try _.addTestRule(allocator, TestRule{ kind: .BoolIsTrue, name: "is-value", exclusive: true, message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().boolean.is_value });
    }
    fn isFalse(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        return try _.addTestRule(allocator, TestRule{ kind: .BoolIsFalse, name: "is-value", exclusive: true, message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().boolean.is_value });
    }

    fn minDate(allocator: std.mem.Allocator, limit: YupDate, msg: string?): (*Schema)! {
        return try _.minRef(allocator, MaybeRef.fromValue(YupValue.fromDate(limit)), msg);
    }
    fn minIso(allocator: std.mem.Allocator, iso: string, msg: string?): (*Schema)! {
        let d = parseIsoDate(iso);
        if (!d.isValid()) return err.InvalidDateParam;
        return try _.minDate(allocator, d, msg);
    }
    fn maxDate(allocator: std.mem.Allocator, limit: YupDate, msg: string?): (*Schema)! {
        return try _.maxRef(allocator, MaybeRef.fromValue(YupValue.fromDate(limit)), msg);
    }
    fn maxIso(allocator: std.mem.Allocator, iso: string, msg: string?): (*Schema)! {
        let d = parseIsoDate(iso);
        if (!d.isValid()) return err.InvalidDateParam;
        return try _.maxDate(allocator, d, msg);
    }

    fn of(allocator: std.mem.Allocator, elem: *Schema): (*Schema)! {
        let next = try _.clone(allocator);
        next.inner_type = elem;
        return next;
    }
    fn compact(allocator: std.mem.Allocator, rejector: CompactRejectorFn?): (*Schema)! {
        return try _.addTransformStep(allocator, TransformStep{ kind: .ArrayCompact, compact_fn: rejector });
    }
    fn json(allocator: std.mem.Allocator): (*Schema)! {
        return try _.addTransformStep(allocator, TransformStep{ kind: if (_.kind == .Array) .ArrayJson else .ObjectJson });
    }

    fn shape(allocator: std.mem.Allocator, additions: []const ObjectField, excludes: []const EdgePair): (*Schema)! {
        let next = try _.clone(allocator);
        for (add of additions) {
            let replaced = false;
            let i: usize = 0;
            while (i < next.fields.items.len) : (i += 1) {
                if (strEq(next.fields.items[i].key, add.key)) { next.fields.items[i] = add; replaced = true; break; }
            }
            if (!replaced) try next.fields.append(allocator, add);
        }
        for (ex of excludes) try next.excluded_edges.append(allocator, ex);
        try next.rebuildObjectNodes(allocator);
        return next;
    }

    fn partial(allocator: std.mem.Allocator): (*Schema)! {
        let next = try _.clone(allocator);
        let new_fields = ManagedVec<ObjectField>.init(allocator);
        for (f of next.fields.items) {
            if (f.is_ref) try new_fields.push(f)
            else if (fs := f.schema) try new_fields.push(ObjectField.fromSchema(f.key, try fs.optional(allocator)));
        }
        next.fields = new_fields;
        try next.rebuildObjectNodes(allocator);
        return next;
    }

    fn deepPartial(allocator: std.mem.Allocator): (*Schema)! {
        if (_.kind == .Object) {
            let next = try _.clone(allocator);
            let new_fields = ManagedVec<ObjectField>.init(allocator);
            for (f of _.fields.items) {
                if (f.is_ref) try new_fields.push(f)
                else if (fs := f.schema) try new_fields.push(ObjectField.fromSchema(f.key, try fs.deepPartial(allocator)));
            }
            next.fields = new_fields;
            try next.rebuildObjectNodes(allocator);
            return next;
        }
        if (_.kind == .Array) {
            let next = try _.optional(allocator);
            if (inner := next.inner_type) next.inner_type = try inner.deepPartial(allocator);
            return next;
        }
        if (_.kind == .Tuple) {
            let next = try _.optional(allocator);
            let new_types = try unsafe { allocator.alloc(*Schema, _.tuple_types.len) };
            let i: usize = 0;
            while (i < _.tuple_types.len) : (i += 1) new_types[i] = try _.tuple_types[i].deepPartial(allocator);
            next.tuple_types = new_types;
            return next;
        }
        return try _.optional(allocator);
    }

    fn pick(allocator: std.mem.Allocator, keys: []const string): (*Schema)! {
        let next = try _.clone(allocator);
        let picked = ManagedVec<ObjectField>.init(allocator);
        for (k of keys) { if (f := _.findField(k)) try picked.push(f); }
        let edges = ManagedVec<EdgePair>.init(allocator);
        for (e of _.excluded_edges.items) {
            let has_a = false;
            let has_b = false;
            for (k of keys) { if (strEq(k, e.from)) has_a = true; if (strEq(k, e.to)) has_b = true; }
            if (has_a && has_b) try edges.push(e);
        }
        next.fields = picked;
        next.excluded_edges = edges;
        try next.rebuildObjectNodes(allocator);
        return next;
    }

    fn omit(allocator: std.mem.Allocator, keys: []const string): (*Schema)! {
        let remaining = ManagedVec<string>.init(allocator);
        for (f of _.fields.items) {
            let drop_it = false;
            for (k of keys) { if (strEq(f.key, k)) { drop_it = true; break; } }
            if (!drop_it) try remaining.push(f.key);
        }
        return try _.pick(allocator, remaining.items);
    }

    fn from(allocator: std.mem.Allocator, from_key: string, to_key: string, alias: bool): (*Schema)! {
        return try _.addTransformStep(allocator, TransformStep{ kind: .ObjectFrom, from_key: from_key, to_key: to_key, from_alias: alias });
    }
    fn exact(allocator: std.mem.Allocator, msg: string?): (*Schema)! {
        return try _.addTestRule(allocator, TestRule{ kind: .ObjectExact, name: "exact", exclusive: true, skip_absent: false, message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().object.exact });
    }
    fn stripUnknown(allocator: std.mem.Allocator): (*Schema)! {
        let next = try _.clone(allocator);
        next.spec.no_unknown = true;
        return next;
    }
    fn noUnknown(allocator: std.mem.Allocator, no_allow: bool, msg: string?): (*Schema)! {
        let next = try _.addTestRule(allocator, TestRule{
            kind: .ObjectNoUnknown, name: "noUnknown", exclusive: true, skip_absent: false,
            message: if (m := msg) MessageTemplate.fromString(m) else defaultLocale().object.no_unknown, bool_flag: no_allow,
        });
        next.spec.no_unknown = no_allow;
        return next;
    }
    fn unknown(allocator: std.mem.Allocator, allow: bool, msg: string?): (*Schema)! {
        return try _.noUnknown(allocator, !allow, msg);
    }
    fn transformKeys(allocator: std.mem.Allocator, f: KeyTransformFn): (*Schema)! {
        return try _.addTransformStep(allocator, TransformStep{ kind: .ObjectTransformKeys, key_case_mode: .Custom, key_transform_fn: f });
    }
    fn camelCase(allocator: std.mem.Allocator): (*Schema)! {
        return try _.addTransformStep(allocator, TransformStep{ kind: .ObjectTransformKeys, key_case_mode: .Camel });
    }
    fn snakeCase(allocator: std.mem.Allocator): (*Schema)! {
        return try _.addTransformStep(allocator, TransformStep{ kind: .ObjectTransformKeys, key_case_mode: .Snake });
    }
    fn constantCase(allocator: std.mem.Allocator): (*Schema)! {
        return try _.addTransformStep(allocator, TransformStep{ kind: .ObjectTransformKeys, key_case_mode: .Constant });
    }

    // ---- concat / topo / typeCheck / resolve / cast / validate / describe ----

    fn concat(allocator: std.mem.Allocator, other: *const Schema): (*Schema)! {
        if (other.kind != _.kind && _.kind != .Mixed) return err.IncompatibleSchemaConcat;
        let combined = try other.clone(allocator);
        combined.whitelist = try _.whitelist.merge(allocator, other.whitelist, other.blacklist);
        combined.blacklist = try _.blacklist.merge(allocator, other.blacklist, other.whitelist);
        combined.has_whitelist = _.has_whitelist || other.has_whitelist;
        combined.has_blacklist = _.has_blacklist || other.has_blacklist;

        let merged_tests = ManagedVec<TestRule>.init(allocator);
        for (t of _.tests.items) try merged_tests.push(t);
        combined.tests = merged_tests;
        for (t of other.tests.items) try combined.addTestRuleInPlace(allocator, t);

        let merged_transforms = ManagedVec<TransformStep>.init(allocator);
        for (tr of _.transforms.items) try merged_transforms.push(tr);
        for (tr of other.transforms.items) try merged_transforms.push(tr);
        combined.transforms = merged_transforms;

        if (_.kind == .Object && other.kind == .Object) {
            for (bf of _.fields.items) {
                let found = false;
                for (of_f of combined.fields.items) { if (strEq(of_f.key, bf.key)) { found = true; break; } }
                if (!found) try combined.fields.append(allocator, bf);
            }
            for (be of _.excluded_edges.items) try combined.excluded_edges.append(allocator, be);
            try combined.rebuildObjectNodes(allocator);
        }
        if (_.kind == .Array && other.kind == .Array) {
            if (other_inner := other.inner_type) {
                combined.inner_type = if (base_inner := _.inner_type) try base_inner.concat(allocator, other_inner) else other_inner;
            } else combined.inner_type = _.inner_type;
        }
        return combined;
    }

    fn rebuildObjectNodes(*_, allocator: std.mem.Allocator)! {
        let deps_list = ManagedVec<FieldDeps>.init(allocator);
        for (f of _.fields.items) {
            if (f.is_ref && f.ref_val.is_sibling) {
                let single = try unsafe { allocator.alloc(string, 1) };
                single[0] = f.ref_val.path;
                try deps_list.push(FieldDeps{ key: f.key, deps: single });
            } else if (fs := f.schema) {
                try deps_list.push(FieldDeps{ key: f.key, deps: fs.deps.items });
            } else {
                try deps_list.push(FieldDeps{ key: f.key, deps: [] });
            }
        }
        _.nodes = try sortFields(allocator, deps_list.items, _.excluded_edges.items);
    }

    fn typeCheck(v: YupValue): bool {
        switch (_.kind) {
            .Mixed => {
                if (chk := _.custom_check) return chk(v);
                return true;
            },
            .String => return v.isString(),
            .Number => return v.isNumber(),
            .Boolean => return v.isBool(),
            .Date => return v.isValidDate(),
            .Array => return v.isArray(),
            .Object => return v.isObject(),
            .Tuple => return v.isArray() && v.arr_val.len == _.tuple_types.len,
            .Lazy => return true,
        }
    }

    fn isType(v: YupValue): bool {
        if (v.isNull()) return _.spec.nullable;
        if (v.isUndefined()) return _.spec.optional;
        return _.typeCheck(v);
    }

    fn resolve(allocator: std.mem.Allocator, options: ValidateOptions): (*Schema)! {
        if (_.kind == .Lazy) {
            if (bfn := _.lazy_builder) {
                let built = try bfn(allocator, options.value, options);
                if (_.spec.optional) built = try built.optional(allocator);
                return try built.resolve(allocator, options);
            }
        }
        if (_.conditions.items.len == 0) return try _.clone(allocator);
        let conds = _.conditions.items;
        let current = try _.clone(allocator);
        current.conditions = std.ArrayList(Condition).empty;
        for (cond of conds) current = try cond.resolve(allocator, current, options);
        return try current.resolve(allocator, options);
    }

    fn getDefault(allocator: std.mem.Allocator, options: ValidateOptions): YupValue {
        if (_.spec.has_default) {
            if (dfn := _.spec.default_fn) return dfn(allocator, options);
            return cloneValue(allocator, _.spec.default_val) catch _.spec.default_val;
        }
        if (_.kind == .Object && _.nodes.len > 0) {
            let entries = std.ArrayList(YupEntry).empty;
            for (key of _.nodes) {
                if (field := _.findField(key)) {
                    if (fs := field.schema) {
                        let inner_opts = options.copy();
                        if (options.value.isObject()) {
                            inner_opts.parent = options.value;
                            inner_opts.value = options.value.getField(key) ?? YupValue.undef();
                        }
                        entries.append(allocator, YupEntry{ key: key, value: fs.getDefault(allocator, inner_opts) }) catch {};
                    }
                }
            }
            return YupValue.fromObject(entries.toOwnedSlice(allocator) catch return YupValue.undef());
        }
        return YupValue.undef();
    }

    fn findField(key: string): ObjectField? {
        for (f of _.fields.items) { if (strEq(f.key, key)) return f; }
        return null;
    }

    fn applyTransform(allocator: std.mem.Allocator, step: TransformStep, cur: YupValue, raw: YupValue): YupValue {
        switch (step.kind) {
            .Custom => {
                if (f := step.custom_fn) return f(allocator, cur, raw);
                return cur;
            },
            .CoerceString => {
                if (!_.spec.coerce || _.isType(cur) || cur.isArray() || cur.isObject() || cur.isAbsent()) return cur;
                if (cur.isBool()) return YupValue.fromString(if (cur.bool_val) "true" else "false");
                if (cur.isNumber()) return YupValue.fromString(printValue(allocator, cur, false) catch return cur);
                if (cur.isDate()) return YupValue.fromString(cur.date_val.toIsoString(allocator) catch return cur);
                return cur;
            },
            .CoerceNumber => {
                if (!_.spec.coerce || cur.isNull() || cur.isNumber()) return cur;
                if (cur.isString()) {
                    let cleaned = OwnedBytes.init(allocator);
                    for (c of cur.str_val) { if (!isSpace(c)) cleaned.appendByte(c) catch return cur; }
                    if (cleaned.items.len == 0) return YupValue.fromNumber(std.math.nan(f64));
                    return YupValue.fromNumber(std.fmt.parseFloat(f64, cleaned.items) catch std.math.nan(f64));
                }
                if (cur.isBool()) return YupValue.fromNumber(if (cur.bool_val) 1.0 else 0.0);
                return YupValue.fromNumber(std.math.nan(f64));
            },
            .CoerceBoolean => {
                if (!_.spec.coerce || _.isType(cur)) return cur;
                if (cur.isString()) {
                    if (eqIgnoreCase(cur.str_val, "true") || strEq(cur.str_val, "1")) return YupValue.fromBool(true);
                    if (eqIgnoreCase(cur.str_val, "false") || strEq(cur.str_val, "0")) return YupValue.fromBool(false);
                }
                if (cur.isNumber()) {
                    if (cur.num_val == 1.0) return YupValue.fromBool(true);
                    if (cur.num_val == 0.0) return YupValue.fromBool(false);
                }
                return cur;
            },
            .CoerceDate => {
                if (!_.spec.coerce || _.isType(cur) || cur.isNull()) return cur;
                if (cur.isString()) return YupValue.fromDate(parseIsoDate(cur.str_val));
                if (cur.isNumber()) return YupValue.fromDate(YupDate.fromMs(@intFromFloat(cur.num_val)));
                return YupValue.fromDate(YupDate.invalid());
            },
            .StringTrim => return if (cur.isString()) YupValue.fromString(std.mem.trim(u8, cur.str_val, " \t\r\n")) else cur,
            .StringLowercase => return if (cur.isString()) YupValue.fromString(toLowerString(allocator, cur.str_val) catch return cur) else cur,
            .StringUppercase => return if (cur.isString()) YupValue.fromString(toUpperString(allocator, cur.str_val) catch return cur) else cur,
            .StringEnsure => return if (cur.isNull()) YupValue.fromString("") else cur,
            .NumberTruncate => return if (cur.isNumber()) YupValue.fromNumber(@trunc(cur.num_val)) else cur,
            .NumberRound => {
                if (!cur.isNumber()) return cur;
                switch (step.round_mode) {
                    .Round => return YupValue.fromNumber(@round(cur.num_val)),
                    .Ceil => return YupValue.fromNumber(@ceil(cur.num_val)),
                    .Floor => return YupValue.fromNumber(@floor(cur.num_val)),
                    .Trunc => return YupValue.fromNumber(@trunc(cur.num_val)),
                }
            },
            .ArrayEnsure => {
                if (cur.isArray()) return cur;
                if (raw.isAbsent()) return YupValue.fromArray([]);
                let single = unsafe { allocator.alloc(YupValue, 1) } catch return cur;
                single[0] = raw;
                return YupValue.fromArray(single);
            },
            .ArrayCompact => {
                if (!cur.isArray()) return cur;
                let kept = std.ArrayList(YupValue).empty;
                let idx: usize = 0;
                while (idx < cur.arr_val.len) : (idx += 1) {
                    let elem = cur.arr_val[idx];
                    if (if (rfn := step.compact_fn) !rfn(elem, idx) else elem.isTruthy()) kept.append(allocator, elem) catch return cur;
                }
                return YupValue.fromArray(kept.toOwnedSlice(allocator) catch return cur);
            },
            .ObjectFrom => {
                if (!cur.isObject() || !deepHasPath(allocator, cur, step.from_key)) return cur;
                let extracted = getPathValue(allocator, cur, step.from_key);
                let out = std.ArrayList(YupEntry).empty;
                let replaced = false;
                for (entry of cur.obj_val) {
                    if (!step.from_alias && strEq(entry.key, step.from_key)) continue;
                    if (strEq(entry.key, step.to_key)) { out.append(allocator, YupEntry{ key: step.to_key, value: extracted }) catch return cur; replaced = true; }
                    else out.append(allocator, entry) catch return cur;
                }
                if (!replaced) out.append(allocator, YupEntry{ key: step.to_key, value: extracted }) catch return cur;
                return YupValue.fromObject(out.toOwnedSlice(allocator) catch return cur);
            },
            .ObjectJson => {
                if (cur.isString()) { if (parsed := parseJsonValue(allocator, cur.str_val)) { if (parsed.isObject()) return parsed; } }
                return cur;
            },
            .ArrayJson => {
                if (cur.isString()) { if (parsed := parseJsonValue(allocator, cur.str_val)) { if (parsed.isArray()) return parsed; } }
                return cur;
            },
            .ObjectTransformKeys => {
                if (!cur.isObject()) return cur;
                let out = unsafe { allocator.alloc(YupEntry, cur.obj_val.len) } catch return cur;
                let i: usize = 0;
                while (i < cur.obj_val.len) : (i += 1) {
                    let k = cur.obj_val[i].key;
                    let nk = switch (step.key_case_mode) {
                        .Camel => toCamelCase(allocator, k) catch k,
                        .Snake => toSnakeCase(allocator, k) catch k,
                        .Constant => toConstantCase(allocator, k) catch k,
                        .Custom => custom_blk: {
                            if (kfn := step.key_transform_fn) break :custom_blk kfn(allocator, k) catch k;
                            break :custom_blk k;
                        },
                    };
                    out[i] = YupEntry{ key: nk, value: cur.obj_val[i].value };
                }
                return YupValue.fromObject(out);
            },
        }
    }

    fn castInternal(allocator: std.mem.Allocator, raw_value: YupValue, options: ValidateOptions): YupValue {
        let value = raw_value;
        if (!raw_value.isUndefined()) {
            for (step of _.transforms.items) value = _.applyTransform(allocator, step, value, raw_value);
        }
        if (value.isUndefined()) value = _.getDefault(allocator, options);

        if (_.kind == .Object && value.isObject()) {
            let strip_unk = options.strip_unknown ?? _.spec.no_unknown;
            let out_entries = std.ArrayList(YupEntry).empty;
            let processed = ManagedVec<string>.init(allocator);
            for (prop of _.nodes) {
                processed.push(prop) catch {};
                let input_val = value.getField(prop) ?? YupValue.undef();
                if (field := _.findField(prop)) {
                    let cur_obj = YupValue.fromObject(out_entries.items);
                    let child_path = if (options.path.len > 0) (std.fmt.allocPrint(allocator, "{s}.{s}", .{ options.path, prop }) catch prop) else prop;
                    if (field.is_ref) {
                        let rv = field.ref_val.cast(allocator, input_val, cur_obj, options.context);
                        if (!rv.isUndefined()) out_entries.append(allocator, YupEntry{ key: prop, value: rv }) catch {};
                    } else if (fs := field.schema) {
                        let inner_opts = options.copy();
                        inner_opts.path = child_path;
                        inner_opts.parent = cur_obj;
                        inner_opts.value = input_val;
                        let rf = fs.resolve(allocator, inner_opts) catch fs;
                        if (rf.spec.strip) continue;
                        let fv = if (!options.is_validating || !rf.spec.strict) rf.castInternal(allocator, input_val, inner_opts) else input_val;
                        if (!fv.isUndefined()) out_entries.append(allocator, YupEntry{ key: prop, value: fv }) catch {};
                    }
                }
            }
            if (!strip_unk) {
                for (entry of value.obj_val) {
                    let seen = false;
                    for (pk of processed.items) { if (strEq(pk, entry.key)) { seen = true; break; } }
                    if (!seen) out_entries.append(allocator, entry) catch {};
                }
            }
            return YupValue.fromObject(out_entries.toOwnedSlice(allocator) catch return value);
        }

        if (_.kind == .Array && value.isArray()) {
            if (inner := _.inner_type) {
                let cast_arr = unsafe { allocator.alloc(YupValue, value.arr_val.len) } catch return value;
                let idx: usize = 0;
                while (idx < value.arr_val.len) : (idx += 1) {
                    let elem = value.arr_val[idx];
                    let io = options.copy();
                    io.path = std.fmt.allocPrint(allocator, "{s}[{d}]", .{ options.path, idx }) catch "";
                    io.parent = value;
                    io.value = elem;
                    io.original_value = elem;
                    let ri = inner.resolve(allocator, io) catch inner;
                    cast_arr[idx] = ri.castInternal(allocator, elem, io);
                }
                return YupValue.fromArray(cast_arr);
            }
        }

        if (_.kind == .Tuple && _.typeCheck(value)) {
            let cast_arr = unsafe { allocator.alloc(YupValue, _.tuple_types.len) } catch return value;
            let idx: usize = 0;
            while (idx < _.tuple_types.len) : (idx += 1) {
                let elem = value.arr_val[idx];
                let io = options.copy();
                io.path = std.fmt.allocPrint(allocator, "{s}[{d}]", .{ options.path, idx }) catch "";
                io.parent = value;
                io.value = elem;
                io.original_value = elem;
                let rt = _.tuple_types[idx].resolve(allocator, io) catch _.tuple_types[idx];
                cast_arr[idx] = rt.castInternal(allocator, elem, io);
            }
            return YupValue.fromArray(cast_arr);
        }
        return value;
    }

    fn cast(allocator: std.mem.Allocator, value: YupValue, options: ValidateOptions): YupValue! {
        let ro = options.copy();
        ro.value = value;
        let resolved = try _.resolve(allocator, ro);
        let result = resolved.castInternal(allocator, value, ro);
        if (!resolved.isType(result)) return err.CastTypeError;
        return result;
    }

    fn makeError(allocator: std.mem.Allocator, tmpl: MessageTemplate, err_type: string, value: YupValue, params: LocaleParams): ValidationFailure! {
        return try ValidationError.initSingle(allocator, try formatErrorMessage(allocator, tmpl, params), value, params.path, err_type, params);
    }

    fn runSingleTestRule(allocator: std.mem.Allocator, rule: TestRule, value: YupValue, original_value: YupValue, options: ValidateOptions): ValidationError?! {
        if (rule.skip_absent && value.isAbsent()) return null;
        let bp = LocaleParams{ path: options.path, original_path: options.path, label: _.spec.label, type_name: _.typeName(), value: value, original_value: original_value };
        let ctx = TestContext{ allocator: allocator, path: options.path, parent: options.parent, context: options.context, original_value: original_value, test_type: rule.name, schema: _ };
        let lim = rule.param_ref.resolve(allocator, value, options.parent, options.context);

        switch (rule.kind) {
            .Custom => { if (f := rule.custom_fn) { if (!f(value, &ctx)) return try _.makeError(allocator, rule.message, rule.name, value, bp); } },
            .RequiredString => { if (value.isString() && value.str_val.len == 0) return try _.makeError(allocator, rule.message, "required", value, bp); },
            .StringLength => { if (value.isString() && lim.isNumber() && value.str_val.len != @as(usize, @intFromFloat(lim.num_val))) { bp.length = lim; return try _.makeError(allocator, rule.message, "length", value, bp); } },
            .StringMin => { if (value.isString() && lim.isNumber() && value.str_val.len < @as(usize, @intFromFloat(lim.num_val))) { bp.min = lim; return try _.makeError(allocator, rule.message, "min", value, bp); } },
            .StringMax => { if (value.isString() && lim.isNumber() && value.str_val.len > @as(usize, @intFromFloat(lim.num_val))) { bp.max = lim; return try _.makeError(allocator, rule.message, "max", value, bp); } },
            .StringMatches => {
                if (value.isString() && !(value.str_val.len == 0 && rule.exclude_empty) && !regexSearch(rule.pattern, value.str_val, rule.case_insensitive)) {
                    bp.regex = rule.pattern;
                    return try _.makeError(allocator, rule.message, rule.name, value, bp);
                }
            },
            .StringEmail => { if (value.isString() && !isValidEmail(value.str_val)) return try _.makeError(allocator, rule.message, "email", value, bp); },
            .StringUrl => { if (value.isString() && !isValidUrl(value.str_val)) return try _.makeError(allocator, rule.message, "url", value, bp); },
            .StringUuid => { if (value.isString() && !isValidUuid(value.str_val)) return try _.makeError(allocator, rule.message, "uuid", value, bp); },
            .StringDateTime => { if (value.isString() && value.str_val.len > 0 && !isValidIsoDateTime(value.str_val, true, null)) return try _.makeError(allocator, rule.message, "datetime", value, bp); },
            .StringDateTimeOffset => {
                if (value.isString() && value.str_val.len > 0 && !rule.allow_offset) {
                    let ok = if (st := parseDateStruct(value.str_val)) st.has_z else false;
                    if (!ok) return try _.makeError(allocator, rule.message, "datetime_offset", value, bp);
                }
            },
            .StringDateTimePrecision => {
                if (value.isString() && value.str_val.len > 0) {
                    if (req_p := rule.precision) {
                        let ok = false;
                        if (st := parseDateStruct(value.str_val)) { if (ap := st.precision) ok = ap == req_p; }
                        if (!ok) { bp.precision = YupValue.fromInt(i64(req_p)); return try _.makeError(allocator, rule.message, "datetime_precision", value, bp); }
                    }
                }
            },
            .StringTrim => { if (value.isString() && !strEq(value.str_val, std.mem.trim(u8, value.str_val, " \t\r\n"))) return try _.makeError(allocator, rule.message, "trim", value, bp); },
            .StringLowercase => { if (value.isString() && !isLowerString(value.str_val)) return try _.makeError(allocator, rule.message, "string_case", value, bp); },
            .StringUppercase => { if (value.isString() && !isUpperString(value.str_val)) return try _.makeError(allocator, rule.message, "string_case", value, bp); },
            .NumberMin => { if (value.isNumber() && lim.isNumber() && value.num_val < lim.num_val) { bp.min = lim; return try _.makeError(allocator, rule.message, "min", value, bp); } },
            .NumberMax => { if (value.isNumber() && lim.isNumber() && value.num_val > lim.num_val) { bp.max = lim; return try _.makeError(allocator, rule.message, "max", value, bp); } },
            .NumberLessThan => { if (value.isNumber() && lim.isNumber() && !(value.num_val < lim.num_val)) { bp.less = lim; return try _.makeError(allocator, rule.message, "max", value, bp); } },
            .NumberMoreThan => { if (value.isNumber() && lim.isNumber() && !(value.num_val > lim.num_val)) { bp.more = lim; return try _.makeError(allocator, rule.message, "min", value, bp); } },
            .NumberInteger => { if (value.isNumber() && @trunc(value.num_val) != value.num_val) return try _.makeError(allocator, rule.message, "integer", value, bp); },
            .BoolIsTrue => { if (!value.isAbsent() && (!value.isBool() || !value.bool_val)) { bp.value = YupValue.fromString("true"); return try _.makeError(allocator, rule.message, "is-value", value, bp); } },
            .BoolIsFalse => { if (!value.isAbsent() && (!value.isBool() || value.bool_val)) { bp.value = YupValue.fromString("false"); return try _.makeError(allocator, rule.message, "is-value", value, bp); } },
            .DateMin => { if (value.isValidDate() && lim.isValidDate() && value.date_val.timestamp_ms < lim.date_val.timestamp_ms) { bp.min = lim; return try _.makeError(allocator, rule.message, "min", value, bp); } },
            .DateMax => { if (value.isValidDate() && lim.isValidDate() && value.date_val.timestamp_ms > lim.date_val.timestamp_ms) { bp.max = lim; return try _.makeError(allocator, rule.message, "max", value, bp); } },
            .ArrayLength => { if (value.isArray() && lim.isNumber() && value.arr_val.len != @as(usize, @intFromFloat(lim.num_val))) { bp.length = lim; return try _.makeError(allocator, rule.message, "length", value, bp); } },
            .ArrayMin => { if (value.isArray() && lim.isNumber() && value.arr_val.len < @as(usize, @intFromFloat(lim.num_val))) { bp.min = lim; return try _.makeError(allocator, rule.message, "min", value, bp); } },
            .ArrayMax => { if (value.isArray() && lim.isNumber() && value.arr_val.len > @as(usize, @intFromFloat(lim.num_val))) { bp.max = lim; return try _.makeError(allocator, rule.message, "max", value, bp); } },
            .ObjectNoUnknown => {
                if (rule.bool_flag && !value.isAbsent() && value.isObject()) {
                    let unk = try _.collectUnknownKeys(allocator, value);
                    if (unk.len > 0) { bp.unknown = unk; return try _.makeError(allocator, rule.message, "noUnknown", value, bp); }
                }
            },
            .ObjectExact => {
                if (!value.isAbsent() && value.isObject()) {
                    let unk = try _.collectUnknownKeys(allocator, value);
                    if (unk.len > 0) { bp.properties = unk; return try _.makeError(allocator, rule.message, "exact", value, bp); }
                }
            },
        }
        return null;
    }

    fn collectUnknownKeys(allocator: std.mem.Allocator, value: YupValue): string! {
        let out = OwnedBytes.init(allocator);
        let count: usize = 0;
        for (entry of value.obj_val) {
            if (_.findField(entry.key) == null) {
                if (count > 0) try out.appendSlice(", ");
                try out.appendSlice(entry.key);
                count += 1;
            }
        }
        return try out.toOwnedSlice();
    }

    fn validateInternal(allocator: std.mem.Allocator, raw_value: YupValue, options: ValidateOptions, out_errors: *std.ArrayList(ValidationError)): YupValue! {
        let is_strict = options.strict ?? _.spec.strict;
        let abort_early = options.abort_early ?? _.spec.abort_early;
        let recursive = options.recursive ?? _.spec.recursive;
        let orig_val = if (options.original_value.isUndefined()) raw_value else options.original_value;
        let cast_opts = options.copy();
        cast_opts.is_validating = true;
        cast_opts.original_value = orig_val;
        let value = if (!is_strict) _.castInternal(allocator, raw_value, cast_opts) else raw_value;

        let init_errs = std.ArrayList(ValidationError).empty;
        let bp = LocaleParams{
            path: options.path, original_path: options.path, label: _.spec.label, type_name: _.typeName(),
            value: value, original_value: orig_val, expected_len: _.tuple_types.len,
            actual_len: if (value.isArray()) value.arr_val.len else 0, is_array_value: value.isArray(),
        };

        if (value.isNull() && !_.spec.nullable) {
            let e = try _.makeError(allocator, _.nullable_msg, "nullable", value, bp);
            try init_errs.append(allocator, e);
            if (abort_early) { try out_errors.append(allocator, e); return value; }
        }
        if (value.isUndefined() && !_.spec.optional) {
            let e = try _.makeError(allocator, _.optionality_msg, "optionality", value, bp);
            try init_errs.append(allocator, e);
            if (abort_early) { try out_errors.append(allocator, e); return value; }
        }
        if (!value.isAbsent() && !_.typeCheck(value)) {
            let e = try _.makeError(allocator, _.type_error_msg, "typeError", value, bp);
            try init_errs.append(allocator, e);
            if (abort_early) { try out_errors.append(allocator, e); return value; }
        }
        if (_.has_whitelist && !value.isAbsent()) {
            let resolved = try _.whitelist.resolveAll(allocator, value, options.parent, options.context);
            let found = false;
            for (rv of resolved) { if (rv.equals(value)) { found = true; break; } }
            if (!found) {
                let p = bp.copy();
                p.values = try _.whitelist.formatValues(allocator);
                let e = try _.makeError(allocator, _.whitelist_msg, "oneOf", value, p);
                try init_errs.append(allocator, e);
                if (abort_early) { try out_errors.append(allocator, e); return value; }
            }
        }
        if (_.has_blacklist) {
            let resolved = try _.blacklist.resolveAll(allocator, value, options.parent, options.context);
            let found = false;
            for (rv of resolved) { if (rv.equals(value)) { found = true; break; } }
            if (found) {
                let p = bp.copy();
                p.values = try _.blacklist.formatValues(allocator);
                let e = try _.makeError(allocator, _.blacklist_msg, "notOneOf", value, p);
                try init_errs.append(allocator, e);
                if (abort_early) { try out_errors.append(allocator, e); return value; }
            }
        }
        if (init_errs.items.len > 0) {
            for (ie of init_errs.items) try out_errors.append(allocator, ie);
            return value;
        }

        let own_errs = std.ArrayList(ValidationError).empty;
        for (rule of _.tests.items) {
            if (eo := try _.runSingleTestRule(allocator, rule, value, orig_val, options)) {
                try own_errs.append(allocator, eo);
                if (abort_early) { try out_errors.append(allocator, eo); return value; }
            }
        }

        let nested_errs = std.ArrayList(ValidationError).empty;
        if (_.kind == .Object && recursive && value.isObject()) {
            let orig_p = if (orig_val.isObject()) orig_val else value;
            for (key of _.nodes) {
                if (field := _.findField(key)) {
                    if (field.is_ref) continue;
                    if (fs := field.schema) {
                        let fv = value.getField(key) ?? YupValue.undef();
                        let ofv = orig_p.getField(key) ?? YupValue.undef();
                        let has_dot = std.mem.indexOfScalar(u8, key, '.') != null;
                        let cp = if (has_dot) try std.fmt.allocPrint(allocator, "{s}[\"{s}\"]", .{ options.path, key })
                            else if (options.path.len > 0) try std.fmt.allocPrint(allocator, "{s}.{s}", .{ options.path, key })
                            else key;
                        let co = options.copy();
                        co.strict = true;
                        co.parent = value;
                        co.value = fv;
                        co.original_value = ofv;
                        co.path = cp;
                        let rf = try fs.resolve(allocator, co);
                        * = try rf.validateInternal(allocator, fv, co, *nested_errs);
                        if (abort_early && nested_errs.items.len > 0) { try out_errors.append(allocator, nested_errs.items[0]); return value; }
                    }
                }
            }
            let decl_keys = try unsafe { allocator.alloc(string, _.fields.items.len) };
            let ki: usize = 0;
            while (ki < _.fields.items.len) : (ki += 1) decl_keys[ki] = _.fields.items[ki].key;
            sortErrorsByKeyOrder(decl_keys, nested_errs.items);
        } else if (_.kind == .Array && recursive && value.isArray()) {
            if (inner := _.inner_type) {
                let orig_a = if (orig_val.isArray()) orig_val else value;
                let idx: usize = 0;
                while (idx < value.arr_val.len) : (idx += 1) {
                    let elem = value.arr_val[idx];
                    let co = options.copy();
                    co.strict = true;
                    co.parent = value;
                    co.value = elem;
                    co.original_value = orig_a.getIndex(idx) ?? YupValue.undef();
                    co.path = try std.fmt.allocPrint(allocator, "{s}[{d}]", .{ options.path, idx });
                    let ri = try inner.resolve(allocator, co);
                    * = try ri.validateInternal(allocator, elem, co, *nested_errs);
                    if (abort_early && nested_errs.items.len > 0) { try out_errors.append(allocator, nested_errs.items[0]); return value; }
                }
            }
        } else if (_.kind == .Tuple && _.typeCheck(value)) {
            let orig_a = if (orig_val.isArray()) orig_val else value;
            let idx: usize = 0;
            while (idx < _.tuple_types.len) : (idx += 1) {
                let elem = value.arr_val[idx];
                let co = options.copy();
                co.strict = true;
                co.parent = value;
                co.value = elem;
                co.original_value = orig_a.getIndex(idx) ?? YupValue.undef();
                co.path = try std.fmt.allocPrint(allocator, "{s}[{d}]", .{ options.path, idx });
                let rt = try _.tuple_types[idx].resolve(allocator, co);
                * = try rt.validateInternal(allocator, elem, co, *nested_errs);
                if (abort_early && nested_errs.items.len > 0) { try out_errors.append(allocator, nested_errs.items[0]); return value; }
            }
        }

        for (ne of nested_errs.items) try out_errors.append(allocator, ne);
        for (oe of own_errs.items) try out_errors.append(allocator, oe);
        return value;
    }

    fn validateSync(allocator: std.mem.Allocator, value: YupValue, options: ValidateOptions): ValidateResult {
        let ro = options.copy();
        ro.value = value;
        let resolved = _.resolve(allocator, ro) catch return ValidateResult{ ok: false, value: value };
        let errs = std.ArrayList(ValidationError).empty;
        let validated = resolved.validateInternal(allocator, value, ro, *errs) catch return ValidateResult{ ok: false, value: value };
        if (errs.items.len == 0) return ValidateResult{ ok: true, value: validated };
        if (errs.items.len == 1 && (options.abort_early ?? resolved.spec.abort_early)) {
            let single = errs.items[0];
            single.value = validated;
            return ValidateResult{ ok: false, value: validated, err: single };
        }
        let combined = ValidationError.fromErrors(allocator, errs.items, validated, "", "") catch return ValidateResult{ ok: false, value: validated, err: errs.items[0] };
        return ValidateResult{ ok: false, value: validated, err: combined };
    }

    fn validate(allocator: std.mem.Allocator, value: YupValue, options: ValidateOptions): ValidateResult { return _.validateSync(allocator, value, options); }
    fn isValidSync(allocator: std.mem.Allocator, value: YupValue, options: ValidateOptions): bool { return _.validateSync(allocator, value, options).ok; }
    fn isValid(allocator: std.mem.Allocator, value: YupValue, options: ValidateOptions): bool { return _.isValidSync(allocator, value, options); }

    fn validateStandard(allocator: std.mem.Allocator, value: YupValue): StandardResult {
        let res = _.validateSync(allocator, value, ValidateOptions{ abort_early: false });
        if (res.ok) return StandardResult{ ok: true, value: res.value };
        if (e := res.err) return StandardResult{ ok: false, value: res.value, issues: issuesFromValidationError(allocator, e, "") catch [] };
        return StandardResult{ ok: false, value: res.value };
    }

    fn describe(allocator: std.mem.Allocator, options: ValidateOptions?): SchemaDescription! {
        if (_.kind == .Lazy) {
            if (opts := options) {
                let resolved = try _.resolve(allocator, opts);
                return try resolved.describe(allocator, opts);
            }
            return SchemaDescription{ schema_type: "lazy", label: _.spec.label, optional: _.spec.optional, nullable: _.spec.nullable, meta: try unsafe { allocator.dupe(MetaEntry, _.spec.meta.items) } };
        }
        let next = if (opts := options) try _.resolve(allocator, opts) else _;
        let def_val = next.getDefault(allocator, options ?? ValidateOptions{});
        let test_descs = std.ArrayList(TestDescription).empty;
        for (rule of next.tests.items) {
            let seen = false;
            for (td of test_descs.items) { if (strEq(td.name, rule.name)) { seen = true; break; } }
            if (!seen) {
                let pv = if (opts := options) rule.param_ref.resolve(allocator, opts.value, opts.parent, opts.context) else rule.param_ref.literal;
                try test_descs.append(allocator, TestDescription{ name: rule.name, param: pv });
            }
        }
        let desc = SchemaDescription{
            schema_type: next.typeName(), label: next.spec.label, optional: next.spec.optional, nullable: next.spec.nullable,
            has_default: next.spec.has_default || !def_val.isUndefined(), default_val: def_val,
            one_of: try next.whitelist.describe(allocator), not_one_of: try next.blacklist.describe(allocator),
            tests: try test_descs.toOwnedSlice(allocator), meta: try unsafe { allocator.dupe(MetaEntry, next.spec.meta.items) },
        };
        if (next.kind == .Object && next.fields.items.len > 0) {
            let fdescs = try unsafe { allocator.alloc(FieldDescription, next.fields.items.len) };
            let i: usize = 0;
            while (i < next.fields.items.len) : (i += 1) {
                let f = next.fields.items[i];
                if (f.is_ref) fdescs[i] = FieldDescription{ key: f.key, is_ref: true, ref_key: f.ref_val.key }
                else if (fs := f.schema) {
                    let sub_ptr = try unsafe { allocator.create(SchemaDescription) };
                    let co: ValidateOptions? = null;
                    if (opts := options) {
                        let tmp = opts.copy();
                        if (opts.value.isObject()) { tmp.parent = opts.value; tmp.value = opts.value.getField(f.key) ?? YupValue.undef(); }
                        co = tmp;
                    }
                    sub_ptr.* = try fs.describe(allocator, co);
                    fdescs[i] = FieldDescription{ key: f.key, schema_desc: sub_ptr };
                } else fdescs[i] = FieldDescription{ key: f.key };
            }
            desc.fields = fdescs;
        } else if (next.kind == .Array) {
            if (inner := next.inner_type) {
                let sub_ptr = try unsafe { allocator.create(SchemaDescription) };
                sub_ptr.* = try inner.describe(allocator, options);
                desc.inner_type = sub_ptr;
            }
        } else if (next.kind == .Tuple && next.tuple_types.len > 0) {
            let tdescs = try unsafe { allocator.alloc(SchemaDescription, next.tuple_types.len) };
            let i: usize = 0;
            while (i < next.tuple_types.len) : (i += 1) tdescs[i] = try next.tuple_types[i].describe(allocator, options);
            desc.tuple_types = tdescs;
        }
        return desc;
    }
}

pub fn isSchema(s: (*Schema)?): bool { return s != null; }
