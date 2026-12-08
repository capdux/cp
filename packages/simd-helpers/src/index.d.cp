// Type definitions for CP

export fn coldForTargetArch(allocator: std.mem.Allocator, attr_raw: &[]u8, item: &[]u8): ![]u8;
export fn coldForTargetFeature(allocator: std.mem.Allocator, attr_raw: &[]u8, item: &[]u8): ![]u8;
export fn coldFor(allocator: std.mem.Allocator, cfg_key: &[]u8, attr_raw: &[]u8, item: &[]u8): ![]u8;
export fn parseStringList(allocator: std.mem.Allocator, attr_raw: &[]u8): !std.ArrayListUnmanaged([]const u8);
export fn isColdOnHostArch(arches: &[]&[]u8): bool;
export fn hostTargetArch(): &[]u8;
export fn markColdBranch();
export fn skipWs(s: &[]u8, start: usize): usize;
