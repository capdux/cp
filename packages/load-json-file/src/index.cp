// Source: npm/load-json-file@7.0.1 (https://github.com/sindresorhus/load-json-file, MIT) | Upstream LOC: 24 -> CP LOC: 27 (112.5%)
const std = @import("std");
import { readFileSync, exists } from "cap:fs";
import { JSON, JsonValue } from "cap:json";
import { stripUtf8Bom } from "strip-bom";

pub struct LoadJsonOptions {
    pub beforeParse: (*const fn ([]const u8) []const u8)? = null,
}

pub fn parseJsonBuffer(allocator: std.mem.Allocator, raw: []const u8, options: LoadJsonOptions): JsonValue! {
    let data = stripUtf8Bom(raw);
    if (hook := options.beforeParse) {
        data = hook(data);
    }
    return JSON.parse(allocator, data);
}

pub fn loadJsonFileSync(allocator: std.mem.Allocator, filePath: []const u8, options: LoadJsonOptions): JsonValue! {
    if (!exists(filePath)) return error.FileNotFound;
    const raw = readFileSync(filePath);
    return parseJsonBuffer(allocator, raw, options);
}

pub fn loadJsonFile(allocator: std.mem.Allocator, filePath: []const u8, options: LoadJsonOptions): JsonValue! {
    return loadJsonFileSync(allocator, filePath, options);
}
