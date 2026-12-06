// Type definitions for CP

export class PropEntry {
    key: &[]u8,
    value: PropValue,
    enumerable: bool,
    configurable: bool,
    fn init(key: &[]u8, value: PropValue): PropEntry;
}

export class Extensions {
    entries: std.ArrayListUnmanaged(PropEntry),
    fn init(): Extensions;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: PropValue): !void;
    fn get(key: &[]u8): PropValue?;
    fn has(key: &[]u8): bool;
    fn count(): usize;
}

export class CodedError {
    name: &[]u8,
    message: &[]u8,
    stack: (&[]u8)?,
    code: (&[]u8)?,
    frozen: bool,
    cloned_from_frozen: bool,
    props: Extensions,
    fn init(message: &[]u8): CodedError;
    fn initFull(name: &[]u8, message: &[]u8, stack: (&[]u8)?): CodedError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn freeze(_: auto);
    fn getProp(key: &[]u8): PropValue?;
    fn hasProp(key: &[]u8): bool;
}

export fn assign(allocator: std.mem.Allocator, obj: &mut CodedError, props: &[]PropEntry): &mut CodedError ! ErrCodeError;
export fn createError(allocator: std.mem.Allocator, errOpt: (&mut CodedError)?, code: (&[]u8)?, props: &[]PropEntry): CodedError ! ErrCodeError;
export fn createErrorWithCode(allocator: std.mem.Allocator, errOpt: (&mut CodedError)?, code: &[]u8): CodedError ! ErrCodeError;
export fn createErrorWithProps(allocator: std.mem.Allocator, errOpt: (&mut CodedError)?, props: &[]PropEntry): CodedError ! ErrCodeError;
export fn rejectStringError(raw: &[]u8): ErrCodeError;
