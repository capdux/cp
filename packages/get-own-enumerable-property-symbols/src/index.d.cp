// Type definitions for CP

export class SymbolProperty {
    id: u64,
    description: &[]u8,
    enumerable: bool,
}

export fn getOwnEnumerablePropertySymbols(allocator: std.mem.Allocator, props: &[]SymbolProperty): ![]SymbolProperty;
