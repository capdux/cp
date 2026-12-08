// Type definitions for CP

import { strEq } from "cap:ascii";
import { JsonKind, JsonValue, JsonEntry, SchemaLocation, parseJsonValue } from "./value.cp";
import { RoundingMode, SerializerOptions, CivilDateTime, epochMsToUtc, Serializer } from "./serializer.cp";
import { SchemaType, SchemaFormat, SchemaProperty, PatternProperty, SchemaDef, SchemaNode, ExternalSchemaEntry, RefResolver, parseSchemaFromValue, parseSchemaJson, mergeSchemas } from "./schema.cp";
import { ValidationErrorInfo, ValidationResult, simplePatternMatch, validateAgainstSchema, validateMetaSchema } from "./validator.cp";
import { ProjectionPlan, isProjectableSchema, analyzeProjection, projectValue, emitStandaloneCode } from "./projection.cp";
import { validateRawSchemaJson, escapeRefForAjv, checkFormatHostname, checkFormatIpv6 } from "./formats.cp";
import { CompiledPlan, compileSchemaPlan, formatPlanDebug } from "./codegen.cp";
import { StandaloneOptions, buildStandaloneModule } from "./standalone.cp";
export enum ObjectMechanism {
    codegen,
    native_projection
}

export class BuildOptions {
    rounding: RoundingMode,
    large_array_size: usize,
    debug_mode: bool,
    object_mechanism: ObjectMechanism,
    external_schemas: &[]ExternalSchemaEntry,
}

export class CompiledStringifier {
    root: &SchemaNode,
    serializer: Serializer,
    resolver: RefResolver,
    options: BuildOptions,
    projection_plan: ProjectionPlan,
    fn build(root: &SchemaNode, opts: BuildOptions): CompiledStringifier;
    fn buildFromJson(alloc: std.mem.Allocator, schema_json: &[]u8, opts: BuildOptions): !CompiledStringifier;
    fn validateSchema(alloc: std.mem.Allocator): !ValidationResult;
    fn toStandaloneCode(alloc: std.mem.Allocator): ![]u8;
    fn compilePlan(alloc: std.mem.Allocator): !CompiledPlan;
    fn stringify(alloc: std.mem.Allocator, value: JsonValue): ![]u8;
    fn stringifyInto(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), value: JsonValue): !void;
    fn stringifyMultiType(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), val: JsonValue, schema: &SchemaNode): !void;
    fn stringifyString(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), val: JsonValue, fmt: SchemaFormat): !void;
    fn stringifyArray(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), val: JsonValue, schema: &SchemaNode, depth: usize): !void;
    fn stringifyObject(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), val: JsonValue, schema: &SchemaNode, depth: usize): !void;
    fn stringifyNode(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), val: JsonValue, schema: &SchemaNode, depth: usize): !void;
}

export fn fastJsonStringify(alloc: std.mem.Allocator, schema_json: &[]u8, value: JsonValue, opts: BuildOptions): ![]u8;
