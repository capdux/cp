// Schema factories (mixed, stringSchema, number, boolean, date, object, array, tuple, lazy),
// reach, getIn, validateAtPath, and addMethod registry for yup.
import { strEq } from "cap:ascii";
import { YupValue, YupDate, splitPath } from "./value.cp";
import {
    Schema,
    SchemaPtr,
    SchemaKind,
    ObjectField,
    ValidateOptions,
    ValidateResult,
    CustomTypeCheckFn,
    TransformStep,
    LazyBuilderFn,
} from "./schema.cp";
const std = @import("std");

// Type aliases matching yup's named schema classes
pub type MixedSchema = Schema;
pub type StringSchema = Schema;
pub type NumberSchema = Schema;
pub type BooleanSchema = Schema;
pub type DateSchema = Schema;
pub type ObjectSchema = Schema;
pub type ArraySchema = Schema;
pub type TupleSchema = Schema;
pub type LazySchema = Schema;

pub const INVALID_DATE: YupDate = YupDate.invalid();

// ============================================================================
// Schema factory functions
// ============================================================================

pub fn mixed(allocator: std.mem.Allocator): SchemaPtr! {
    return try Schema.create(allocator, .Mixed);
}

pub fn mixedWithCheck(allocator: std.mem.Allocator, check: CustomTypeCheckFn): SchemaPtr! {
    let s = try Schema.create(allocator, .Mixed);
    s.custom_check = check;
    return s;
}

pub fn stringSchema(allocator: std.mem.Allocator): SchemaPtr! {
    let s = try Schema.create(allocator, .String);
    try s.transforms.append(allocator, TransformStep{ kind: .CoerceString });
    return s;
}

pub fn number(allocator: std.mem.Allocator): SchemaPtr! {
    let s = try Schema.create(allocator, .Number);
    try s.transforms.append(allocator, TransformStep{ kind: .CoerceNumber });
    return s;
}

pub fn boolean(allocator: std.mem.Allocator): SchemaPtr! {
    let s = try Schema.create(allocator, .Boolean);
    try s.transforms.append(allocator, TransformStep{ kind: .CoerceBoolean });
    return s;
}

pub fn boolSchema(allocator: std.mem.Allocator): SchemaPtr! {
    return try boolean(allocator);
}

pub fn date(allocator: std.mem.Allocator): SchemaPtr! {
    let s = try Schema.create(allocator, .Date);
    try s.transforms.append(allocator, TransformStep{ kind: .CoerceDate });
    return s;
}

pub fn object(allocator: std.mem.Allocator): SchemaPtr! {
    return try Schema.create(allocator, .Object);
}

pub fn objectWithShape(allocator: std.mem.Allocator, fields: []const ObjectField): SchemaPtr! {
    let s = try Schema.create(allocator, .Object);
    if (fields.len == 0) return s;
    return try s.shape(allocator, fields, []);
}

pub fn array(allocator: std.mem.Allocator): SchemaPtr! {
    return try Schema.create(allocator, .Array);
}

pub fn arrayOf(allocator: std.mem.Allocator, elem: *Schema): SchemaPtr! {
    let s = try Schema.create(allocator, .Array);
    s.inner_type = elem;
    return s;
}

pub fn tuple(allocator: std.mem.Allocator, schemas: []const (*Schema)): SchemaPtr! {
    let s = try Schema.create(allocator, .Tuple);
    s.tuple_types = try unsafe { allocator.dupe(*Schema, schemas) };
    return s;
}

pub fn lazy(allocator: std.mem.Allocator, builder: LazyBuilderFn): SchemaPtr! {
    let s = try Schema.create(allocator, .Lazy);
    s.lazy_builder = builder;
    s.spec.optional = false;
    return s;
}

// ============================================================================
// getIn, reach, validateAtPath
// ============================================================================

pub struct GetInResult {
    schema: *Schema,
    parent: YupValue = YupValue.undef(),
    parent_path: string = "",
    value: YupValue = YupValue.undef(),
}

pub fn getIn(
    allocator: std.mem.Allocator,
    root_schema: *Schema,
    path: string,
    root_value: YupValue,
    context: YupValue,
): GetInResult! {
    if (path.len == 0) {
        return GetInResult{ schema: root_schema, parent: YupValue.undef(), parent_path: "", value: root_value };
    }
    let parts = try splitPath(allocator, path);
    let schema: *Schema = root_schema;
    let value = root_value;
    let parent = YupValue.undef();
    let last_part: string = "";

    for (p of parts) {
        schema = try schema.resolve(allocator, ValidateOptions{ context: context, parent: parent, value: value });
        let is_tuple = schema.kind == .Tuple;
        let idx: usize = if (p.is_array) (std.fmt.parseInt(usize, p.name, 10) catch return err.InvalidPathIndex) else 0;

        if (schema.inner_type != null || is_tuple) {
            if (is_tuple && !p.is_array) return err.TupleRequiresIndex;
            if (value.isArray() && idx >= value.arr_val.len) return err.ArrayIndexOutOfBounds;
            parent = value;
            value = if (value.isArray()) (value.getIndex(idx) ?? YupValue.undef()) else YupValue.undef();
            if (is_tuple) {
                if (idx >= schema.tuple_types.len) return err.TupleIndexOutOfBounds;
                schema = schema.tuple_types[idx];
            } else if (inner := schema.inner_type) {
                schema = inner;
            }
        }

        if (!p.is_array) {
            if (field := schema.findField(p.name)) {
                parent = value;
                value = if (value.isObject()) (value.getField(p.name) ?? YupValue.undef()) else YupValue.undef();
                if (fs := field.schema) schema = fs else return err.SchemaPathNotFound;
            } else return err.SchemaPathNotFound;
        }
        last_part = p.name;
    }

    return GetInResult{ schema: schema, parent: parent, parent_path: last_part, value: value };
}

pub fn reach(
    allocator: std.mem.Allocator,
    root_schema: *Schema,
    path: string,
    root_value: YupValue,
    context: YupValue,
): SchemaPtr! {
    let res = try getIn(allocator, root_schema, path, root_value, context);
    return res.schema;
}

pub fn validateAtPath(
    allocator: std.mem.Allocator,
    root_schema: *Schema,
    path: string,
    value: YupValue,
    opts: ValidateOptions,
): ValidateResult {
    let ctx = if (opts.context.isUndefined()) value else opts.context;
    let info = getIn(allocator, root_schema, path, value, ctx) catch return ValidateResult{ ok: false, value: value };
    let next_opts = opts.copy();
    next_opts.parent = info.parent;
    next_opts.path = path;
    return info.schema.validateSync(allocator, info.value, next_opts);
}

// ============================================================================
// addMethod dynamic method registry per SchemaKind
// ============================================================================

pub type CustomMethodFn = fn (std.mem.Allocator, *Schema, YupValue) SchemaPtr ! anyerror;

struct RegisteredMethod {
    kind: SchemaKind,
    name: string,
    func: CustomMethodFn,
}

const MAX_CUSTOM_METHODS: usize = 64;
let g_custom_methods: [MAX_CUSTOM_METHODS]RegisteredMethod = undefined;
let g_custom_method_count: usize = 0;

pub fn addMethod(kind: SchemaKind, name: string, func: CustomMethodFn)! {
    if (name.len == 0) return err.EmptyMethodName;
    let i: usize = 0;
    while (i < g_custom_method_count) : (i += 1) {
        if (g_custom_methods[i].kind == kind && strEq(g_custom_methods[i].name, name)) {
            g_custom_methods[i].func = func;
            return;
        }
    }
    if (g_custom_method_count >= MAX_CUSTOM_METHODS) return err.MethodRegistryFull;
    g_custom_methods[g_custom_method_count] = RegisteredMethod{ kind: kind, name: name, func: func };
    g_custom_method_count += 1;
}

pub fn invokeMethod(allocator: std.mem.Allocator, schema: *Schema, name: string, arg: YupValue): SchemaPtr! {
    let i: usize = 0;
    while (i < g_custom_method_count) : (i += 1) {
        if (g_custom_methods[i].kind == schema.kind && strEq(g_custom_methods[i].name, name)) {
            return try g_custom_methods[i].func(allocator, schema, arg);
        }
    }
    i = 0;
    while (i < g_custom_method_count) : (i += 1) {
        if (g_custom_methods[i].kind == .Mixed && strEq(g_custom_methods[i].name, name)) {
            return try g_custom_methods[i].func(allocator, schema, arg);
        }
    }
    return err.MethodNotFound;
}
