// Type definitions for CP

export fn isIdentChar(c: u8): bool;
export class ParsedFnHeader {
    prefix_attrs: &[]u8,
    name: &[]u8,
}

export fn parseFnAttrsAndName(item: &[]u8): !ParsedFnHeader;
export fn fnName(item: &[]u8): !&[]u8;
export class PartitionedAttrs {
    interpolate_attrs: []&[]u8,
    other_attrs: []&[]u8,
    fn_body_without_attrs: &[]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn partitionFnAttributes(allocator: std.mem.Allocator, item: &[]u8): !PartitionedAttrs;
export fn interpolateName(allocator: std.mem.Allocator, attr: &[]u8, item: &[]u8): ![]u8;
export fn interpolateTest(allocator: std.mem.Allocator, attr: &[]u8, item: &[]u8): ![]u8;
