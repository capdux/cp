// Type definitions for CP

export fn realpath(path: [*:0]&u8!, resolved_path: [*]u8!?): [*:0]u8!?;
export fn free(ptr: (&mut anyopaque)?);
export fn getEnvSlice(key: [*:0]&u8!): (&[]u8)?;
export fn trimTrailingSlashes(path: &[]u8): &[]u8;
export fn osTmpdir(allocator: std.mem.Allocator): ![]u8;
export fn resolveRealpath(allocator: std.mem.Allocator, path: &[]u8): ![]u8;
export fn temporaryDirectory(allocator: std.mem.Allocator): ![]u8;
