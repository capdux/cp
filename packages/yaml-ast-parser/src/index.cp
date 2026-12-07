// Source: npm/yaml-ast-parser@0.0.43 (https://github.com/mulesoft-labs/yaml-ast-parser, Apache-2.0) | Upstream LOC: 4460 -> CP LOC: 3617 (81.1%)
// YAML 1.2 AST parser with source offsets, scalar/mapping/sequence/anchor/alias nodes, scalar inference, schemas, visitor, and dumper.

const std = @import("std");
import { Mark, YAMLException, repeatChar } from "./mark.cp";
import { Kind, YAMLNode, newScalar, newMapping, newMap, newSeq, newItems, newAnchorRef, newIncludeRef } from "./ast.cp";
import {
    ScalarType, determineScalarType, parseYamlBoolean, parseYamlInteger, parseYamlFloat,
    isYamlNullStr, isYamlTrueStr, isYamlFalseStr,
} from "./scalar_inference.cp";
import {
    SchemaKind, YamlTagKind, YamlTimestamp,
    resolveYamlNull, resolveYamlBool, resolveYamlInt, constructYamlInt,
    resolveYamlFloat, constructYamlFloat, parseTimestamp, resolveYamlTimestamp,
    resolveYamlBinary, decodeBase64, encodeBase64,
    resolveYamlMerge, validateOmap, validatePairs, validateSet,
    resolveTagKind, schemaSupportsTag,
} from "./types.cp";
import {
    TypeNodeKind, YamlTypeDef, ParsedRegExp, Schema,
    resolveJsUndefined, resolveJsRegExp, constructJsRegExp, resolveJsFunction,
} from "./schema.cp";
import { LoadOptions, LoaderState } from "./scanner.cp";
import { load, safeLoad, loadAll, safeLoadAll } from "./loader.cp";
import { DumpOptions, ScalarStyle, chooseScalarStyle, dump, safeDump } from "./dumper.cp";
import {
    IntFormatStyle, FloatFormatStyle,
    formatIntInStyle, formatFloatInStyle, formatTimestampIso,
    formatBinaryWrapped, foldLine, indentBlock, dumpDocuments,
} from "./dumper_ext.cp";
import {
    NodeLocation, findNodeAtOffset, findAllByKind, flattenAst,
    countNodes, getByPath, cloneNode, astEquals, validateAstOffsets, expandMergeKeys,
} from "./visitor.cp";
import { JsonFormatOptions, toJson, toPrettyJson, formatAstErrors } from "./json_convert.cp";

pub const NodeKind = Kind;
pub const Node = YAMLNode;
pub const SourceMark = Mark;
pub const Exception = YAMLException;
pub const InferredScalarType = ScalarType;
pub const YamlSchema = SchemaKind;
pub const TagKind = YamlTagKind;
pub const Timestamp = YamlTimestamp;
pub const SchemaRegistry = Schema;
pub const LoaderOpts = LoadOptions;
pub const DumperOpts = DumpOptions;
pub const IntStyle = IntFormatStyle;
pub const FloatStyle = FloatFormatStyle;

pub fn parse(allocator: std.mem.Allocator, input: []const u8): !((*YAMLNode)?) {
    return load(allocator, input, LoadOptions.defaults());
}

pub fn parseSafe(allocator: std.mem.Allocator, input: []const u8): !((*YAMLNode)?) {
    return safeLoad(allocator, input, LoadOptions.defaults());
}

pub fn parseAll(allocator: std.mem.Allocator, input: []const u8): ![]*YAMLNode {
    return loadAll(allocator, input, LoadOptions.defaults());
}

pub fn parseSafeAll(allocator: std.mem.Allocator, input: []const u8): ![]*YAMLNode {
    return safeLoadAll(allocator, input, LoadOptions.defaults());
}

pub fn stringify(allocator: std.mem.Allocator, node: &YAMLNode): ![]u8 {
    return dump(allocator, node, DumpOptions.defaults());
}

pub fn stringifySafe(allocator: std.mem.Allocator, node: &YAMLNode): ![]u8 {
    return safeDump(allocator, node, DumpOptions.defaults());
}

pub fn stringifyAll(allocator: std.mem.Allocator, docs: []const *YAMLNode): ![]u8 {
    return dumpDocuments(allocator, docs, DumpOptions.defaults());
}

pub fn inferScalarType(node: (*YAMLNode)?): ScalarType { return determineScalarType(node); }
pub fn parseBool(s: []const u8): !bool { return parseYamlBoolean(s); }
pub fn parseInt(s: []const u8): !i64 { return parseYamlInteger(s); }
pub fn parseFloat(s: []const u8): !f64 { return parseYamlFloat(s); }
pub fn parseIsoTimestamp(s: []const u8): !YamlTimestamp { return parseTimestamp(s); }
pub fn decodeYamlBinary(allocator: std.mem.Allocator, s: []const u8): ![]u8 { return decodeBase64(allocator, s); }
pub fn encodeYamlBinary(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 { return encodeBase64(allocator, bytes); }
pub fn nodeAtOffset(root: *YAMLNode, offset: i64): (*YAMLNode)? { return findNodeAtOffset(root, offset); }
pub fn lookupByPath(root: *YAMLNode, path: []const []const u8): (*YAMLNode)? { return getByPath(root, path); }
pub fn cloneAst(allocator: std.mem.Allocator, src: &YAMLNode): !*YAMLNode { return cloneNode(allocator, src); }
pub fn equalAst(a: &YAMLNode, b: &YAMLNode): bool { return astEquals(a, b); }
pub fn checkOffsets(root: &YAMLNode, input_len: usize): bool { return validateAstOffsets(root, input_len); }
pub fn mergeKeys(allocator: std.mem.Allocator, map_node: &YAMLNode): !*YAMLNode { return expandMergeKeys(allocator, map_node); }
pub fn parseRegExp(data: []const u8): !ParsedRegExp { return constructJsRegExp(data); }
pub fn formatInt(allocator: std.mem.Allocator, val: i64, style: IntFormatStyle): ![]u8 { return formatIntInStyle(allocator, val, style); }
pub fn formatTimestamp(allocator: std.mem.Allocator, ts: YamlTimestamp): ![]u8 { return formatTimestampIso(allocator, ts); }
pub fn astToJson(allocator: std.mem.Allocator, root: *YAMLNode): ![]u8 { return toJson(allocator, root); }
pub fn astToPrettyJson(allocator: std.mem.Allocator, root: *YAMLNode, indent_spaces: usize): ![]u8 { return toPrettyJson(allocator, root, indent_spaces); }
pub fn formatDiagnostics(allocator: std.mem.Allocator, root: &YAMLNode, compact: bool): ![]u8 { return formatAstErrors(allocator, root, compact); }
