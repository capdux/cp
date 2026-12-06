// Type definitions for CP

export class Violation {
    name: string,
    message: string,
    framesToPop: u32,
    owned: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn setProduction(prod: bool);
export fn isProduction(): bool;
export fn formatMessage(allocator: std.mem.Allocator, format: string, args: &[]string): ![]u8;
export fn formatMessageBuf(buf: []u8, format: string, args: &[]string): usize;
export fn checkWithEnv(allocator: std.mem.Allocator, condition: bool, format: string?, args: &[]string, is_prod: bool): !Violation?;
export fn check(allocator: std.mem.Allocator, condition: bool, format: string?, args: &[]string): !Violation?;
export fn invariant(condition: bool, format: string?, args: &[]string): !void;
export fn check6(allocator: std.mem.Allocator, condition: bool, format: string?, a: string?, b: string?, c: string?, d: string?, e: string?, f: string?): !Violation?;
