// Type definitions for CP

export class FieldStorage {
    limbs: [8]u32,
}

export class AffineStorage {
    x: FieldStorage,
    y: FieldStorage,
}

export fn generateTo(allocator: std.mem.Allocator, entries: &[]AffineStorage): ![]u8;
