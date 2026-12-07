// Type definitions for CP

export class OpenerOptions {
    command: (&[]u8)?,
    platform_override: (&[]u8)?,
    os_release_override: (&[]u8)?,
}

export class OpenerCommand {
    program: []u8,
    args: std.ArrayList([]u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn detectPlatform(options: OpenerOptions): &[]u8;
export fn escapeWindowsArg(allocator: std.mem.Allocator, value: &[]u8): ![]u8;
export fn buildCommand(allocator: std.mem.Allocator, raw_args: &[]&[]u8, options: OpenerOptions): !OpenerCommand;
