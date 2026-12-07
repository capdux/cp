// Type definitions for CP

export enum StepType {
    object,
    array
}

export class PathStep {
    step_type: StepType,
    key: &[]u8,
    index: usize,
    next_type: StepType?,
    append: bool,
    last: bool,
}

export enum ValueKind {
    undef,
    scalar,
    array,
    object
}

export union FieldValue {
    undef: void,
    scalar: []u8,
    array: std.ArrayList(FieldValue),
    object: std.StringHashMapUnmanaged(FieldValue),
    fn initObject(): FieldValue;
    fn initArray(): FieldValue;
    fn initScalar(alloc: std.mem.Allocator, text: &[]u8): !FieldValue;
    fn kind(): ValueKind;
    fn getObject(key: &[]u8): (&mut FieldValue)?;
    fn getArray(idx: usize): (&mut FieldValue)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn valueType(val: &FieldValue): ValueKind;
export fn makeFailurePath(alloc: std.mem.Allocator, key: &[]u8): ![]PathStep;
export fn parsePath(alloc: std.mem.Allocator, key: &[]u8): ![]PathStep;
export fn ensureSlot(alloc: std.mem.Allocator, context: &mut FieldValue, step: PathStep): !&mut FieldValue;
export fn setLastValue(alloc: std.mem.Allocator, context: &mut FieldValue, step: PathStep, entry_value: &[]u8): !&mut FieldValue;
export fn setValue(alloc: std.mem.Allocator, context: &mut FieldValue, step: PathStep, entry_value: &[]u8): !&mut FieldValue;
export fn appendField(alloc: std.mem.Allocator, store: &mut FieldValue, key: &[]u8, value: &[]u8): !void;
