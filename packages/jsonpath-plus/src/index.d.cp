// Type definitions for CP

import { SafeScriptError, EvalVal, EvalContext, evalSafeScript, isBlockedProperty, getSafeProperty } from "./safe_script.cp";
import { PathParseError, PathStep, UnionItem, SliceSpec, TypeSelectorKind, parsePathSteps, toPathString as fmtPathString, toPointer as fmtPointer, fromPointer as parsePointer } from "./path_parser.cp";
import { ValueType, toStringTag, isScalar, isInteger, isFiniteNumber, isNonFinite, isJsonReference, classifyValueType, stringifyJsonValue, jsonValuesEqual } from "./types.cp";
export class MatchEntry {
    value: std.json.Value,
    path: &[]u8,
    pointer: &[]u8,
    parent: (&std.json.Value)?,
    parent_property: (&[]u8)?,
    is_property_name: bool,
}

export class JSONPathOptions {
    path: &[]u8,
    result_type: ResultType,
    flatten: bool,
    wrap: bool,
    ignore_eval_errors: bool,
    prevent_eval: bool,
    sandbox: (&std.StringHashMapUnmanaged(std.json.Value))?,
    fn forPath(path: &[]u8): JSONPathOptions;
}

export class JSONPathResult {
    matches: &[]MatchEntry,
    arena: std.heap.ArenaAllocator,
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn valueAt(idx: usize): std.json.Value;
    fn pathAt(idx: usize): &[]u8;
    fn pointerAt(idx: usize): &[]u8;
    fn values(alloc: std.mem.Allocator): ![]std.json.Value;
    fn paths(alloc: std.mem.Allocator): ![]&[]u8;
    fn pointers(alloc: std.mem.Allocator): ![]&[]u8;
}

export fn cloneAppendSeg(arena: std.mem.Allocator, base: &[]&[]u8, seg: &[]u8): !&[]&[]u8;
export fn cloneAppendParent(arena: std.mem.Allocator, base: &[]&std.json.Value, p: &std.json.Value): !&[]&std.json.Value;
export fn cloneJsonIntoArena(arena: std.mem.Allocator, jv: std.json.Value): !std.json.Value;
export class JSONPath {
    fn query(allocator: std.mem.Allocator, json_val: std.json.Value, options: JSONPathOptions): !JSONPathResult;
    fn queryJsonString(allocator: std.mem.Allocator, json_str: &[]u8, options: JSONPathOptions): !JSONPathResult;
    fn eval(allocator: std.mem.Allocator, path: &[]u8, json_str: &[]u8): !JSONPathResult;
    fn toPathString(allocator: std.mem.Allocator, segs: &[]&[]u8): ![]u8;
    fn toPointer(allocator: std.mem.Allocator, segs: &[]&[]u8): ![]u8;
    fn fromPointer(allocator: std.mem.Allocator, pointer: &[]u8): ![][]u8;
}

