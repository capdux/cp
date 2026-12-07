// Type definitions for CP

export class GetOptions {
    separator: &[]u8,
    join_char: (&[]u8)?,
    default_value: std.json.Value?,
    is_valid: IsValidFn?,
}

export fn isValidObject(v: std.json.Value): bool;
export fn isValidKey(key: &[]u8, target: std.json.Value, options: GetOptions): bool;
export fn lookupProp(target: std.json.Value, key: &[]u8): std.json.Value?;
export fn joinTwo(alloc: std.mem.Allocator, a: &[]u8, join_char: &[]u8, b: &[]u8): ![]u8;
export fn getValueSegments(alloc: std.mem.Allocator, target_in: std.json.Value, segs: &[]&[]u8, options: GetOptions): !std.json.Value?;
export fn getValue(alloc: std.mem.Allocator, target: std.json.Value, path: &[]u8, options: GetOptions): !std.json.Value?;
