// Type definitions for CP

export fn Element(comptime T: type): type;
export fn isSliceable(comptime T: type): bool;
export fn isMutSliceable(comptime T: type): bool;
export fn asSlice(value: auto): &[]Element(@TypeOf(value));
export fn asMutSlice(value: auto): []Element(@TypeOf(value));
