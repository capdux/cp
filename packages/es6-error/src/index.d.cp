// Type definitions for CP

export class ExtendableError {
    name: &[]u8,
    message: &[]u8,
    stack: (&[]u8)?,
    cause: (&ExtendableError)?,
    fn init(message: &[]u8): ExtendableError;
    fn initNamed(name: &[]u8, message: &[]u8): ExtendableError;
    fn initWithStack(name: &[]u8, message: &[]u8, stack: &[]u8): ExtendableError;
    fn withCause(cause_err: &ExtendableError): ExtendableError;
    fn withStack(stack_str: &[]u8): ExtendableError;
    fn isInstanceOf(expected_name: &[]u8): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn formatWithStack(allocator: std.mem.Allocator): ![]u8;
}

