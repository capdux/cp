// Type definitions for CP

import { JSON, JsonValue, JsonTag } from "cap:json";
export enum BigArrayError {
    ExpectedArray,
    InvalidLength,
    InvalidElement,
    Overflow,
    OutOfMemory
}

export fn PartiallyInitialized(comptime T: type, comptime N: usize): type;
export fn writeJsonElement(comptime T: type, allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), val: T): !void;
export fn decodeJsonElement(comptime T: type, allocator: std.mem.Allocator, jv: JsonValue): !T;
export fn BigArray(comptime N: usize, comptime T: type): type;
export fn Array(comptime N: usize, comptime T: type): type;
export fn serializeBigArray(comptime N: usize, comptime T: type, allocator: std.mem.Allocator, arr: &[N]T): ![]u8;
export fn deserializeBigArray(comptime N: usize, comptime T: type, allocator: std.mem.Allocator, src: &[]u8): ![N]T;
