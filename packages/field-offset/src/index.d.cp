// Type definitions for CP

export class AllowPin {
    _marker: u0,
}

export class NotPinned {
    _marker: u0,
}

export fn isPinAllowed(comptime PinFlag: type): bool;
export fn CombinedPinFlag(comptime PinA: type, comptime PinB: type): type;
export fn Pin(comptime Ptr: type): type;
export fn validateFieldBounds(comptime T: type, comptime U: type, offset: usize): bool;
export fn FieldType(comptime T: type, comptime field_name: &[]u8): type;
export fn FieldOffset(comptime T: type, comptime U: type, comptime PinFlag: type): type;
export fn UnpinnedOffset(comptime T: type, comptime U: type): type;
export fn PinnedOffset(comptime T: type, comptime U: type): type;
export fn offsetOf(comptime T: type, comptime field_name: &[]u8): FieldOffset(T, @FieldType(T, field_name), NotPinned);
export fn offsetOfPinned(comptime T: type, comptime field_name: &[]u8): FieldOffset(T, @FieldType(T, field_name), AllowPin);
export fn offsetOfNested(comptime T: type, comptime outer_field: &[]u8, comptime inner_field: &[]u8): FieldOffset(T, @FieldType(@FieldType(T, outer_field), inner_field), NotPinned);
export fn offsetOfNestedPinned(comptime T: type, comptime outer_field: &[]u8, comptime inner_field: &[]u8): FieldOffset(T, @FieldType(@FieldType(T, outer_field), inner_field), AllowPin);
