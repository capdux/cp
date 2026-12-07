// Type definitions for CP

export class PanicInfo {
    message: &[]u8,
    file: (&[]u8)?,
    line: u32?,
    column: u32?,
    stack: (&[]u8)?,
    fn init(message: &[]u8): PanicInfo;
    fn withLocation(message: &[]u8, file: &[]u8, line: u32, column: u32): PanicInfo;
}

export fn setSink(sink: HookSink?);
export fn setStackTraceLimit(limit: u32);
export fn getStackTraceLimit(): u32;
export fn isInstalled(): bool;
export fn invocationCount(): usize;
export fn resetForTest();
export fn formatPanicMessage(allocator: std.mem.Allocator, info: PanicInfo): ![]u8;
export fn hook(info: PanicInfo);
export fn setOnce(): bool;
