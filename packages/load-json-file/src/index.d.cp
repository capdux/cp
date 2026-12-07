// Type definitions for CP

import { readFileSync, exists } from "cap:fs";
import { JSON, JsonValue } from "cap:json";
import { stripUtf8Bom } from "strip-bom";
export class LoadJsonOptions {
    beforeParse: (&(&[]u8) => &[]u8)?,
}

export fn parseJsonBuffer(allocator: std.mem.Allocator, raw: &[]u8, options: LoadJsonOptions): !JsonValue;
export fn loadJsonFileSync(allocator: std.mem.Allocator, filePath: &[]u8, options: LoadJsonOptions): !JsonValue;
export fn loadJsonFile(allocator: std.mem.Allocator, filePath: &[]u8, options: LoadJsonOptions): !JsonValue;
