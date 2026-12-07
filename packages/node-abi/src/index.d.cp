// Type definitions for CP

import { exists as fsExists, readFileSync as fsReadFile } from "cap:fs";
import { JSON, JsonValue } from "cap:json";
import { lt as semverLt, lte as semverLte, gte as semverGte } from "../../semver/src/index.cp";
import { AbiTarget, getNextTarget } from "./getNextTarget.cp";
export class TargetRegistry {
    supported: std.ArrayList(AbiTarget),
    additional: std.ArrayList(AbiTarget),
    future: std.ArrayList(AbiTarget),
    all: std.ArrayList(AbiTarget),
    allocator: std.mem.Allocator,
    fn load(allocator: std.mem.Allocator, registry_path: (&[]u8)?): !TargetRegistry;
    fn fromJson(allocator: std.mem.Allocator, json_src: &[]u8): !TargetRegistry;
    fn deinit(_: auto);
    fn getAbi(target_opt: (&[]u8)?, runtime_opt: (&[]u8)?): !&[]u8;
    fn getTarget(abi_opt: (&[]u8)?, runtime_opt: (&[]u8)?): !&[]u8;
}

export fn isNumericString(s: &[]u8): bool;
export fn sortByTargetLt(_: void, a: AbiTarget, b: AbiTarget): bool;
export fn getStrField(obj: JsonValue, key: &[]u8): (&[]u8)?;
export fn getBoolField(obj: JsonValue, key: &[]u8): bool;
export fn getLtsActive(obj: JsonValue): bool;
