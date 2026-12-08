// Type definitions for CP

import { exists, readFileSync, writeFileSync } from "cap:fs";
import { joinPosix } from "cap:path";
import { JSON, JsonValue, JsonField, minifyJsonc } from "cap:json";
import { strEq, startsWith, endsWith, trim } from "cap:ascii";
import { DotenvOptions, EnvMap, loadDotenv } from "./dotenv.cp";
export fn isGigetSource(source: &[]u8): bool;
export fn emptyConfigObject(): JsonValue;
export fn getJsonField(val: JsonValue, key: &[]u8): JsonValue?;
export fn mergeConfigValues(allocator: std.mem.Allocator, primary: JsonValue, defaults: JsonValue): !JsonValue;
export fn parseConfigJsonc(allocator: std.mem.Allocator, raw: &[]u8): !JsonValue;
export fn parseRcSource(allocator: std.mem.Allocator, raw: &[]u8): !JsonValue;
export fn omitKey(allocator: std.mem.Allocator, obj: JsonValue, drop_key: &[]u8): !JsonValue;
export fn omitDollarKeys(allocator: std.mem.Allocator, obj: JsonValue): !JsonValue;
export fn applyEnvConfig(allocator: std.mem.Allocator, config: JsonValue, env_names: &[]&[]u8): !JsonValue;
export fn joinTwo(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn joinThree(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8, c: &[]u8): ![]u8;
export fn resolveConfigFileCandidate(allocator: std.mem.Allocator, cwd: &[]u8, base_name: &[]u8): !([]u8)?;
export class ConfigLayer {
    config: JsonValue,
    config_file: (&[]u8)?,
    cwd: (&[]u8)?,
    meta: JsonValue?,
}

export class LoadConfigOptions {
    cwd: &[]u8,
    name: &[]u8,
    config_file: (&[]u8)?,
    rc_file: (&[]u8)?,
    rc_enabled: bool,
    package_json_key: (&[]u8)?,
    env_names: &[]&[]u8,
    overrides: JsonValue?,
    default_config: JsonValue?,
    defaults: JsonValue?,
    extend_enabled: bool,
    extend_key: &[]u8,
    dedupe_layers: bool,
    omit_dollar_keys: bool,
    config_file_required: bool,
    dotenv: DotenvOptions?,
}

export class ResolvedConfig {
    config: JsonValue,
    cwd: &[]u8,
    config_file: ([]u8)?,
    layers: []ConfigLayer,
    meta: JsonValue?,
    dotenv: EnvMap?,
}

export fn hasSeen(seen: &[]&[]u8, path: &[]u8): bool;
export fn loadLayerFromDir(allocator: std.mem.Allocator, dir: &[]u8, cfg_name: &[]u8, opts: LoadConfigOptions, seen: &mut std.ArrayList([]const u8)): !ConfigLayer?;
export fn collectExtendedLayers(allocator: std.mem.Allocator, config: &mut JsonValue, base_dir: &[]u8, cfg_name: &[]u8, opts: LoadConfigOptions, seen: &mut std.ArrayList([]const u8), layers_out: &mut std.ArrayList(ConfigLayer)): !void;
export fn loadConfig(allocator: std.mem.Allocator, opts: LoadConfigOptions): !ResolvedConfig;
export enum WatchEventKind {
    created,
    updated,
    removed
}

export fn mergeEventType(prev: WatchEventKind?, next: WatchEventKind): WatchEventKind?;
export class UpdateConfigOptions {
    cwd: &[]u8,
    config_file: &[]u8,
    create_extension: &[]u8,
    initial_content: &[]u8,
}

export class UpdateConfigResult {
    config_file: []u8,
    created: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn updateConfigFile(allocator: std.mem.Allocator, opts: UpdateConfigOptions, new_content: &[]u8): !UpdateConfigResult;
