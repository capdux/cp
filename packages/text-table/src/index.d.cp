// Type definitions for CP

export class Options {
    hsep: string,
    align: &[]u8,
    stringLength: StringLengthFn?,
}

export fn defaultStringLength(s: string): usize;
export fn dotindex(c: string): usize;
export fn containsDot(c: string): bool;
export fn measureLen(s: string, custom_fn: StringLengthFn?): usize;
export fn getAlign(align_spec: &[]u8, ix: usize): u8;
export fn isAsciiSpace(ch: u8): bool;
export fn appendSpaces(buf: &mut std.ArrayList(u8), allocator: std.mem.Allocator, count: usize): !void;
export fn table(allocator: std.mem.Allocator, rows: &[]&[]string, opts: Options): ![]u8;
