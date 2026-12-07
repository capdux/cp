// Type definitions for CP

export class Options {
    exact: bool,
    include_boundaries: bool,
}

export fn bnd(options: Options): &[]u8;
export fn ipPattern(allocator: std.mem.Allocator, options: Options): ![]u8;
export fn v4Pattern(allocator: std.mem.Allocator, options: Options): ![]u8;
export fn v6Pattern(allocator: std.mem.Allocator, options: Options): ![]u8;
