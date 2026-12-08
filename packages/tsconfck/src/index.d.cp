// Type definitions for CP

import { exists, isDirectory, readFileSync } from "cap:fs";
import { isAbsolutePosix, joinPosix } from "cap:path";
import { JSON, JsonValue, JsonField } from "cap:json";
import { strEq, startsWith, endsWith } from "cap:ascii";
import { toJson } from "./to_json.cp";
import { GLOB_ALL_PATTERN, isInNodeModules, normalizeTsPath, resolve2posix, relativeTsPath, hasTsExtension, isGlobMatch, getJsonField, hasJsonField, setJsonField, cloneJsonValue, replaceConfigDirTokens } from "./util.cp";
export fn getGlobalIo(): std.Io;
export class CachedParseEntry {
    tsconfig_file: (&[]u8)?,
    tsconfig: JsonValue,
    extended_files: []&[]u8,
    referenced_files: []&[]u8,
    is_root_file: bool,
}

export class OptPath {
    path: ([]u8)?,
}

export class TSConfckCache {
    config_paths: std.StringHashMap(OptPath),
    parsed: std.StringHashMap(CachedParseEntry),
    fn init(allocator: std.mem.Allocator): TSConfckCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn makeConfigKey(buf: []u8, dir: &[]u8, config_name: &[]u8): &[]u8;
    fn hasConfigPath(dir: &[]u8, config_name: &[]u8): bool;
    fn getConfigPath(dir: &[]u8, config_name: &[]u8): (&[]u8)?;
    fn setConfigPath(_: auto, allocator: std.mem.Allocator, dir: &[]u8, config_path: (&[]u8)?, config_name: &[]u8): !void;
    fn hasParseResult(file: &[]u8): bool;
    fn getParseResult(file: &[]u8): CachedParseEntry?;
    fn setParseResult(_: auto, allocator: std.mem.Allocator, file: &[]u8, entry: CachedParseEntry): !void;
}

export class TSConfckFindOptions {
    root: (&[]u8)?,
    config_name: &[]u8,
    ignore_node_modules: bool,
    cache: CachePtr?,
}

export fn findTsConfig(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckFindOptions): !OptPath;
export fn find(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckFindOptions): !OptPath;
export fn findNative(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckFindOptions): !OptPath;
export class TSConfckFindAllOptions {
    config_names: &[]&[]u8,
    skip: SkipDirFn?,
}

export fn matchesConfigName(name: &[]u8, config_names: &[]&[]u8): bool;
export fn walkDir(allocator: std.mem.Allocator, dir_path: &[]u8, options: TSConfckFindAllOptions, files: &mut std.ArrayList([]u8)): !void;
export fn findAll(allocator: std.mem.Allocator, dir: &[]u8, options: TSConfckFindAllOptions): ![][]u8;
export class TSConfckParseOptions {
    root: (&[]u8)?,
    config_name: &[]u8,
    ignore_node_modules: bool,
    cache: CachePtr?,
    resolve_solution: bool,
}

export class TSConfckExtendedEntry {
    tsconfig_file: &[]u8,
    tsconfig: JsonValue,
}

export class TSConfckParseResult {
    tsconfig_file: (&[]u8)?,
    tsconfig: JsonValue,
    extended: []TSConfckExtendedEntry,
    referenced: []TSConfckParseResult,
    solution_file: (&[]u8)?,
}

export fn emptyObject(): JsonValue;
export fn isInList(list: &[]&[]u8, key: &[]u8): bool;
export fn isJSConfig(config_file: &[]u8): bool;
export fn applyJsConfigDefaults(allocator: std.mem.Allocator, tsconfig: JsonValue, config_file: &[]u8): !JsonValue;
export fn normalizeTSConfig(allocator: std.mem.Allocator, tsconfig: JsonValue, dir: &[]u8): !JsonValue;
export fn rebasePath(allocator: std.mem.Allocator, value: &[]u8, prepend_path: &[]u8): !&[]u8;
export fn rebaseValue(allocator: std.mem.Allocator, key: &[]u8, value: JsonValue, prepend_path: &[]u8): !JsonValue;
export fn extendTSConfig(allocator: std.mem.Allocator, extending_file: &[]u8, extending_cfg: JsonValue, extended_file: &[]u8, extended_cfg: JsonValue): !JsonValue;
export fn checkCandidateFile(allocator: std.mem.Allocator, candidate: &[]u8): !OptPath;
export fn resolveExtends(allocator: std.mem.Allocator, raw_extended: &[]u8, from_file: &[]u8): ![]u8;
export fn parseFileRaw(allocator: std.mem.Allocator, tsconfig_file: &[]u8): !TSConfckExtendedEntry;
export fn resolveExtendsList(allocator: std.mem.Allocator, ext_val: JsonValue, from_file: &[]u8): ![][]u8;
export fn containsPath(paths: &[]&[]u8, target: &[]u8): bool;
export fn parseExtends(allocator: std.mem.Allocator, result: &mut TSConfckParseResult): !void;
export fn resolveReferencedTSConfigFiles(allocator: std.mem.Allocator, result: TSConfckParseResult, config_name: &[]u8): ![][]u8;
export fn collectStringArray(allocator: std.mem.Allocator, val: JsonValue?): ![]&[]u8;
export fn isIncluded(allocator: std.mem.Allocator, filename: &[]u8, result: TSConfckParseResult): !bool;
export fn resolveSolutionTSConfig(allocator: std.mem.Allocator, filename: &[]u8, result: TSConfckParseResult): !TSConfckParseResult;
export fn parseReferences(allocator: std.mem.Allocator, result: &mut TSConfckParseResult, options: TSConfckParseOptions): !void;
export fn parseTsConfig(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckParseOptions): !TSConfckParseResult;
export fn parse(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckParseOptions): !TSConfckParseResult;
export fn parseNative(allocator: std.mem.Allocator, filename: &[]u8, options: TSConfckParseOptions): !TSConfckParseResult;
