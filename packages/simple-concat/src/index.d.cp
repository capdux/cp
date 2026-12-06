// Type definitions for CP

export class ConcatOutcome {
    err_msg: (&[]u8)?,
    buffer: ([]u8)?,
    callback_calls: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn concatChunks(allocator: std.mem.Allocator, chunks: &[]&[]u8): []u8 ! SimpleConcatError;
export class SimpleConcatStream {
    chunks: std.ArrayListUnmanaged([]u8),
    done: bool,
    outcome: ConcatOutcome,
    fn init(): SimpleConcatStream;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn onData(_: auto, allocator: std.mem.Allocator, chunk: &[]u8): void ! SimpleConcatError;
    fn emitEnd(_: auto, allocator: std.mem.Allocator): void ! SimpleConcatError;
    fn emitError(_: auto, errMsg: &[]u8);
    fn isSettled(): bool;
    fn result(): ConcatOutcome;
}

export fn concat(allocator: std.mem.Allocator, chunks: &[]&[]u8): []u8 ! SimpleConcatError;
