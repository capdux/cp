// Type definitions for CP

export class ObjectProp {
    key: &[]u8,
    value: &mut CopyValue,
    enumerable: bool,
}

export enum CopyKind {
    null_val,
    bool_val,
    int_val,
    float_val,
    string_val,
    array_val,
    object_val,
    opaque_val
}

export class CopyValue {
    kind: CopyKind,
    bool_v: bool,
    int_v: i64,
    float_v: f64,
    str_v: &[]u8,
    items: std.ArrayListUnmanaged(*CopyValue),
    props: std.ArrayListUnmanaged(ObjectProp),
    opaque_ptr: usize,
}

export class CopyOptions {
    props: (&[]&[]u8)?,
    nonenumerable: bool,
}

export fn isPlainObject(val: &CopyValue): bool;
export fn containsKey(keys: &[]&[]u8, key: &[]u8): bool;
export fn cloneRef(alloc: std.mem.Allocator, val: &mut CopyValue, clones: &mut std.AutoHashMapUnmanaged(usize, *CopyValue), sources: &mut std.ArrayListUnmanaged(*CopyValue), dests: &mut std.ArrayListUnmanaged(*CopyValue)): &mut CopyValue ! CopyError;
export fn copy(alloc: std.mem.Allocator, target: &mut CopyValue, options: CopyOptions): &mut CopyValue ! CopyError;
export fn freeCopyValue(alloc: std.mem.Allocator, root: &mut CopyValue);
