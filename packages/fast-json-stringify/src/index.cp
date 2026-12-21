// Source: npm/fast-json-stringify@7.4.1 (https://github.com/fastify/fast-json-stringify, MIT) | Upstream LOC: 3061 -> CP LOC: 2482 (81.1%)
import { strEq } from "cap:ascii";
import { JsonKind, JsonValue, JsonEntry, SchemaLocation, parseJsonValue } from "./value.cp";
import { RoundingMode, SerializerOptions, CivilDateTime, epochMsToUtc, Serializer } from "./serializer.cp";
import {
    SchemaType,
    SchemaFormat,
    SchemaProperty,
    PatternProperty,
    SchemaDef,
    SchemaNode,
    ExternalSchemaEntry,
    RefResolver,
    parseSchemaFromValue,
    parseSchemaJson,
    mergeSchemas,
} from "./schema.cp";
import {
    ValidationErrorInfo,
    ValidationResult,
    simplePatternMatch,
    validateAgainstSchema,
    validateMetaSchema,
} from "./validator.cp";
import {
    ProjectionPlan,
    isProjectableSchema,
    analyzeProjection,
    projectValue,
    emitStandaloneCode,
} from "./projection.cp";
import {
    validateRawSchemaJson,
    escapeRefForAjv,
    checkFormatHostname,
    checkFormatIpv6,
} from "./formats.cp";
import {
    CompiledPlan,
    compileSchemaPlan,
    formatPlanDebug,
} from "./codegen.cp";
import {
    StandaloneOptions,
    buildStandaloneModule,
} from "./standalone.cp";
const std = @import("std");

pub const FjsJsonKind = JsonKind;
pub const FjsJsonValue = JsonValue;
pub const FjsJsonEntry = JsonEntry;
pub const FjsSchemaLocation = SchemaLocation;
pub const FjsRoundingMode = RoundingMode;
pub const FjsSerializer = Serializer;
pub const FjsSchemaType = SchemaType;
pub const FjsSchemaFormat = SchemaFormat;
pub const FjsSchemaNode = SchemaNode;
pub const FjsExternalSchema = ExternalSchemaEntry;
pub const FjsProjectionPlan = ProjectionPlan;

pub enum ObjectMechanism {
    codegen,
    native_projection,
}

pub struct BuildOptions {
    pub rounding: RoundingMode = RoundingMode.trunc,
    pub large_array_size: usize = 20000,
    pub debug_mode: bool = false,
    pub object_mechanism: ObjectMechanism = ObjectMechanism.codegen,
    pub external_schemas: []const ExternalSchemaEntry = &.{},
}

pub struct CompiledStringifier {
    pub root: *const SchemaNode,
    pub serializer: Serializer,
    pub resolver: RefResolver,
    pub options: BuildOptions,
    pub projection_plan: ProjectionPlan,

    pub static fn build(root: *const SchemaNode, opts: BuildOptions): CompiledStringifier {
        const res = RefResolver.init(root, opts.external_schemas);
        const plan = analyzeProjection(root, res);
        return CompiledStringifier{
            .root = root,
            .serializer = Serializer.init(SerializerOptions{
                .rounding = opts.rounding,
                .large_array_size = opts.large_array_size,
            }),
            .resolver = res,
            .options = opts,
            .projection_plan = plan,
        };
    }

    pub static fn buildFromJson(alloc: std.mem.Allocator, schema_json: []const u8, opts: BuildOptions): !CompiledStringifier {
        const root = try parseSchemaJson(alloc, schema_json);
        return CompiledStringifier.build(root, opts);
    }

    pub fn validateSchema(alloc: std.mem.Allocator): !ValidationResult {
        return validateMetaSchema(alloc, _.root, _.resolver);
    }

    pub fn toStandaloneCode(alloc: std.mem.Allocator): ![]u8 {
        return buildStandaloneModule(alloc, _.root, _.resolver, StandaloneOptions{});
    }

    pub fn compilePlan(alloc: std.mem.Allocator): !CompiledPlan {
        return compileSchemaPlan(alloc, _.root, _.resolver);
    }

    pub fn stringify(alloc: std.mem.Allocator, value: JsonValue): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        try _.stringifyNode(alloc, &out, value, _.root, 0);
        return out.toOwnedSlice(alloc);
    }

    pub fn stringifyInto(alloc: std.mem.Allocator, out: *std.ArrayList(u8), value: JsonValue): !void {
        try _.stringifyNode(alloc, out, value, _.root, 0);
    }

    fn stringifyMultiType(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue, schema: *const SchemaNode): !void {
        if (val.kind == JsonKind.null_val or val.kind == JsonKind.undef_val) {
            for (mt of schema.multi_types) {
                if (mt == SchemaType.null_type) {
                    try out.appendSlice(alloc, "null");
                    return;
                }
            }
        }
        for (mt of schema.multi_types) {
            if (mt == SchemaType.string_type and (val.kind == JsonKind.str_val or val.kind == JsonKind.date_val)) {
                try _.stringifyString(alloc, out, val, schema.format);
                return;
            }
            if (mt == SchemaType.integer_type and val.kind == JsonKind.int_val) {
                try _.serializer.writeInteger(alloc, out, val);
                return;
            }
            if (mt == SchemaType.number_type and (val.kind == JsonKind.int_val or val.kind == JsonKind.float_val)) {
                try _.serializer.writeNumber(alloc, out, val);
                return;
            }
            if (mt == SchemaType.boolean_type and val.kind == JsonKind.bool_val) {
                try _.serializer.writeBoolean(alloc, out, val);
                return;
            }
            if (mt == SchemaType.array_type and val.kind == JsonKind.array_val) {
                try _.stringifyArray(alloc, out, val, schema, 0);
                return;
            }
            if (mt == SchemaType.object_type and val.kind == JsonKind.object_val) {
                try _.stringifyObject(alloc, out, val, schema, 0);
                return;
            }
        }
        try _.serializer.writeGenericValue(alloc, out, val);
    }

    fn stringifyString(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue, fmt: SchemaFormat): !void {
        switch (fmt) {
            .date_time => try _.serializer.writeDateTime(alloc, out, val),
            .date => try _.serializer.writeDate(alloc, out, val),
            .time => try _.serializer.writeTime(alloc, out, val),
            .unsafe_str => {
                if (val.kind == JsonKind.str_val) {
                    try _.serializer.writeUnsafeString(alloc, out, val.str_v);
                } else {
                    try _.serializer.writeString(alloc, out, val);
                }
            },
            else => try _.serializer.writeString(alloc, out, val),
        }
    }

    fn stringifyArray(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue, schema: *const SchemaNode, depth: usize): !void {
        if (val.kind != JsonKind.array_val) {
            try out.appendSlice(alloc, "[]");
            return;
        }
        try out.append(alloc, '[');
        for (i of 0..val.arr_v.len) {
            const ui: usize = @intCast(i);
            if (ui > 0) try out.append(alloc, ',');
            if (schema.tuple_items.len > 0) {
                if (ui < schema.tuple_items.len) {
                    try _.stringifyNode(alloc, out, val.arr_v[ui], schema.tuple_items[ui], depth + 1);
                } else if (schema.allow_additional_items) {
                    try _.serializer.writeGenericValue(alloc, out, val.arr_v[ui]);
                } else {
                    break;
                }
            } else if (schema.items != null) {
                try _.stringifyNode(alloc, out, val.arr_v[ui], schema.items.?, depth + 1);
            } else {
                try _.serializer.writeGenericValue(alloc, out, val.arr_v[ui]);
            }
        }
        try out.append(alloc, ']');
    }

    fn stringifyObject(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue, schema: *const SchemaNode, depth: usize): !void {
        if (val.kind != JsonKind.object_val) {
            try out.appendSlice(alloc, "{}");
            return;
        }

        let effective = schema;
        if (schema.if_schema != null) {
            if (validateAgainstSchema(val, schema.if_schema.?, _.resolver, depth)) {
                if (schema.then_schema != null) {
                    effective = try mergeSchemas(alloc, schema, schema.then_schema.?);
                }
            } else {
                if (schema.else_schema != null) {
                    effective = try mergeSchemas(alloc, schema, schema.else_schema.?);
                }
            }
        }

        try out.append(alloc, '{');
        let first = true;

        for (p of effective.properties) {
            const field_opt = val.getField(p.name);
            let field_val: JsonValue = JsonValue.undef();
            if (field_opt != null and field_opt.?.kind != JsonKind.undef_val) {
                field_val = field_opt.?;
            } else if (p.schema.default_val != null) {
                field_val = p.schema.default_val.?;
            } else if (effective.isRequired(p.name)) {
                return error.MissingRequiredProperty;
            } else {
                continue;
            }

            if (!first) try out.append(alloc, ',');
            first = false;
            try _.serializer.writeEscapedString(alloc, out, p.name);
            try out.append(alloc, ':');
            try _.stringifyNode(alloc, out, field_val, p.schema, depth + 1);
        }

        if (effective.pattern_properties.len > 0 or effective.allow_additional_properties) {
            for (e of val.obj_v) {
                if (e.value.kind == JsonKind.undef_val) continue;
                if (effective.findProperty(e.key) != null) continue;

                let matched_pat: (*const SchemaNode)? = null;
                for (pp of effective.pattern_properties) {
                    if (simplePatternMatch(pp.pattern, e.key)) {
                        matched_pat = pp.schema;
                        break;
                    }
                }
                if (matched_pat != null) {
                    if (!first) try out.append(alloc, ',');
                    first = false;
                    try _.serializer.writeEscapedString(alloc, out, e.key);
                    try out.append(alloc, ':');
                    try _.stringifyNode(alloc, out, e.value, matched_pat.?, depth + 1);
                } else if (effective.allow_additional_properties) {
                    if (!first) try out.append(alloc, ',');
                    first = false;
                    try _.serializer.writeEscapedString(alloc, out, e.key);
                    try out.append(alloc, ':');
                    if (effective.additional_properties_schema != null) {
                        try _.stringifyNode(alloc, out, e.value, effective.additional_properties_schema.?, depth + 1);
                    } else {
                        try _.serializer.writeGenericValue(alloc, out, e.value);
                    }
                }
            }
        }

        try out.append(alloc, '}');
    }

    fn stringifyNode(alloc: std.mem.Allocator, out: *std.ArrayList(u8), val: JsonValue, schema: *const SchemaNode, depth: usize): !void {
        if (depth > 48) return error.MaxDepthExceeded;

        if (schema.ref.len > 0) {
            const target = _.resolver.resolve(schema.ref) orelse return error.UnresolvedRef;
            return _.stringifyNode(alloc, out, val, target, depth + 1);
        }

        if (val.kind == JsonKind.null_val and schema.nullable) {
            try out.appendSlice(alloc, "null");
            return;
        }

        if (schema.const_val != null) {
            try _.serializer.writeGenericValue(alloc, out, schema.const_val.?);
            return;
        }

        if (schema.all_of.len > 0) {
            let merged = schema;
            for (sub of schema.all_of) {
                merged = try mergeSchemas(alloc, merged, sub);
            }
            let flat = try unsafe { alloc.create(SchemaNode) };
            flat.* = merged.*;
            flat.all_of = &.{};
            return _.stringifyNode(alloc, out, val, flat, depth + 1);
        }

        if (schema.any_of.len > 0) {
            for (sub of schema.any_of) {
                if (validateAgainstSchema(val, sub, _.resolver, depth)) {
                    return _.stringifyNode(alloc, out, val, sub, depth + 1);
                }
            }
            return error.NoMatchingAnyOfBranch;
        }

        if (schema.one_of.len > 0) {
            let chosen: (*const SchemaNode)? = null;
            for (sub of schema.one_of) {
                if (validateAgainstSchema(val, sub, _.resolver, depth)) {
                    if (chosen != null) return error.MultipleMatchingOneOfBranches;
                    chosen = sub;
                }
            }
            if (chosen == null) return error.NoMatchingOneOfBranch;
            return _.stringifyNode(alloc, out, val, chosen.?, depth + 1);
        }

        switch (schema.kind) {
            .null_type => try out.appendSlice(alloc, "null"),
            .boolean_type => try _.serializer.writeBoolean(alloc, out, val),
            .integer_type => try _.serializer.writeInteger(alloc, out, val),
            .number_type => try _.serializer.writeNumber(alloc, out, val),
            .string_type => try _.stringifyString(alloc, out, val, schema.format),
            .array_type => try _.stringifyArray(alloc, out, val, schema, depth),
            .object_type => try _.stringifyObject(alloc, out, val, schema, depth),
            .multi_type => try _.stringifyMultiType(alloc, out, val, schema),
            .any_type => try _.serializer.writeGenericValue(alloc, out, val),
        }
    }
}

pub fn fastJsonStringify(alloc: std.mem.Allocator, schema_json: []const u8, value: JsonValue, opts: BuildOptions): ![]u8 {
    const compiled = try CompiledStringifier.buildFromJson(alloc, schema_json, opts);
    return compiled.stringify(alloc, value);
}
