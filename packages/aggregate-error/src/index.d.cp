// Type definitions for CP

import { indentString } from "indent-string";
import { cleanStack } from "clean-stack";
export class ErrorItem {
    name: &[]u8,
    message: &[]u8,
    stack: &[]u8,
}

export fn cleanInternalStack(alloc: std.mem.Allocator, stack: &[]u8): ![]u8;
export class AggregateError {
    name: &[]u8,
    message: []u8,
    items: []ErrorItem,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, input: &[]ErrorItem): !AggregateError;
    fn errors(): &[]ErrorItem;
    fn deinit(_: auto);
}

