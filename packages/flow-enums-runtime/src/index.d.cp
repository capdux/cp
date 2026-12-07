// Type definitions for CP

export class EnumEntry {
    name: &[]u8,
    value: &[]u8,
}

export class FlowEnum {
    allocator: std.mem.Allocator,
    mirrored: bool,
    names: std.ArrayList([]const u8),
    values: std.ArrayList([]const u8),
    forward_map: std.StringHashMap([]const u8),
    reverse_map: std.StringHashMap([]const u8),
    fn init(allocator: std.mem.Allocator, entries: &[]EnumEntry): !FlowEnum;
    fn mirroredInit(allocator: std.mem.Allocator, member_names: &[]&[]u8): !FlowEnum;
    fn deinit(_: auto);
    fn get(name: &[]u8): (&[]u8)?;
    fn isValid(x: &[]u8): bool;
    fn cast(x: &[]u8): (&[]u8)?;
    fn members(): &[]&[]u8;
    fn getName(value: &[]u8): (&[]u8)?;
}

export fn createEnum(allocator: std.mem.Allocator, entries: &[]EnumEntry): !FlowEnum;
export fn Mirrored(allocator: std.mem.Allocator, member_names: &[]&[]u8): !FlowEnum;
