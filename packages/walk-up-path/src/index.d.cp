// Type definitions for CP

export fn isPathSeparator(ch: u8): bool;
export fn isAsciiAlpha(ch: u8): bool;
export fn hasWindowsDrive(p: &[]u8): bool;
export fn isAbsolutePath(p: &[]u8): bool;
export fn dirnamePath(p: &[]u8): &[]u8;
export fn resolvePathWithBase(allocator: std.mem.Allocator, base_dir: &[]u8, input_path: &[]u8): ![]u8;
export fn resolvePath(allocator: std.mem.Allocator, input_path: &[]u8): ![]u8;
export class WalkUpIterator {
    allocator: std.mem.Allocator,
    resolved: []u8,
    current: (&[]u8)?,
    done: bool,
    fn initWithBase(allocator: std.mem.Allocator, base_dir: &[]u8, input_path: &[]u8): !WalkUpIterator;
    fn init(allocator: std.mem.Allocator, input_path: &[]u8): !WalkUpIterator;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn next(_: auto): (&[]u8)?;
}

export fn walkUp(allocator: std.mem.Allocator, input_path: &[]u8): !WalkUpIterator;
export fn walkUpFrom(allocator: std.mem.Allocator, base_dir: &[]u8, input_path: &[]u8): !WalkUpIterator;
export fn walkUpAll(allocator: std.mem.Allocator, input_path: &[]u8): ![][]u8;
export fn freeWalkUpPaths(allocator: std.mem.Allocator, paths: [][]u8);
