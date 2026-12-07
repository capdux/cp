// Type definitions for CP

export class ArrayLikeObj {
    items: &[]FlatVal,
    has_callee: bool,
    callee_enumerable: bool,
    tag: &[]u8,
    spreadable: bool,
    custom_length: f64?,
    fn length(): f64;
}

export fn sliceEql(a: &[]FlatVal, b: &[]FlatVal): bool;
export fn objectToString(value: FlatVal): &[]u8;
export fn isLength(value: FlatVal): bool;
export fn isObject(value: FlatVal): bool;
export fn isObjectLike(value: FlatVal): bool;
export fn isFunction(value: FlatVal): bool;
export fn isArray(value: FlatVal): bool;
export fn getLengthVal(value: FlatVal): FlatVal;
export fn isArrayLike(value: FlatVal): bool;
export fn isArrayLikeObject(value: FlatVal): bool;
export fn isArguments(value: FlatVal): bool;
export fn isConcatSpreadable(value: FlatVal): bool;
export fn isFlattenable(value: FlatVal): bool;
export fn extractItems(value: FlatVal): &[]FlatVal;
export fn arrayPush(alloc: std.mem.Allocator, array: &mut std.ArrayListUnmanaged(FlatVal), values: &[]FlatVal): void ! FlattenError;
export fn baseFlattenInto(alloc: std.mem.Allocator, array: &[]FlatVal, depth: usize, predicate: &(FlatVal) => bool, is_strict: bool, result: &mut std.ArrayListUnmanaged(FlatVal)): void ! FlattenError;
export fn baseFlatten(alloc: std.mem.Allocator, array: &[]FlatVal, depth: usize, predicate: (&(FlatVal) => bool)?, is_strict: bool): []FlatVal ! FlattenError;
export fn flatten(alloc: std.mem.Allocator, array: &[]FlatVal): []FlatVal ! FlattenError;
export fn flattenDepth(alloc: std.mem.Allocator, array: &[]FlatVal, depth: usize): []FlatVal ! FlattenError;
export fn flattenDeep(alloc: std.mem.Allocator, array: &[]FlatVal): []FlatVal ! FlattenError;
export fn arrayPushTyped(comptime T: type, alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(T), values: &[]T): void ! FlattenError;
export fn flattenSlices(comptime T: type, alloc: std.mem.Allocator, slices: &[]&[]T): []T ! FlattenError;
