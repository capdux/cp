// Type definitions for CP

export class TypedArrayView {
    buffer: []u8,
    byte_offset: usize,
    byte_length: usize,
}

export fn typedarrayToBuffer(view: TypedArrayView): []u8;
export fn sliceToBuffer(comptime T: type, arr: []T): []u8;
export fn constSliceToBuffer(comptime T: type, arr: &[]T): &[]u8;
