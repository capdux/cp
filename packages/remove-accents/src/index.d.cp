// Type definitions for CP

export class AccentEntry {
    accented: &[]u8,
    plain: &[]u8,
}

export fn findMatch(slice: &[]u8): AccentEntry?;
export fn removeAccents(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn remove(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn hasAccents(input: &[]u8): bool;
export fn has(input: &[]u8): bool;
