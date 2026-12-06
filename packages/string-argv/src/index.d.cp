// Type definitions for CP

export class ArgvResult {
    items: [][]u8,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
    fn len(): usize;
    fn get(idx: usize): (&[]u8)?;
}

export fn isWhitespaceByte(ch: u8): bool;
export fn parseArgsStringToArgv(alloc: std.mem.Allocator, value: &[]u8, env: (&[]u8)?, file: (&[]u8)?): !ArgvResult;
export fn stringArgv(alloc: std.mem.Allocator, value: &[]u8): !ArgvResult;
export fn parseArgsStringToArgvWithEscapes(alloc: std.mem.Allocator, value: &[]u8, env: (&[]u8)?, file: (&[]u8)?): !ArgvResult;
