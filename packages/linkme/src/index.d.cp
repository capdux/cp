// Type definitions for CP

export fn DistributedSlice(comptime T: type): type;
export fn SliceIterator(comptime T: type): type;
export fn StaticDistributedSlice(comptime T: type, comptime MAX_LEN: usize): type;
export fn LinkedSectionView(comptime T: type): type;
export class SectionMeta {
    name: &[]u8,
    element_size: usize,
    element_align: usize,
    count: usize,
}

export class SectionRegistry {
    allocator: std.mem.Allocator,
    sections: std.ArrayListUnmanaged(SectionMeta),
    fn init(allocator: std.mem.Allocator): SectionRegistry;
    fn deinit(_: auto);
    fn registerSection(_: auto, name: &[]u8, element_size: usize, element_align: usize, count: usize): !void;
    fn updateCount(_: auto, name: &[]u8, count: usize): !void;
    fn getSection(name: &[]u8): SectionMeta?;
    fn totalSections(): usize;
    fn totalElements(): usize;
}

export fn sectionByteSpan(comptime T: type, count: usize): usize;
export fn isValidSectionByteSize(comptime T: type, byte_len: usize): bool;
export fn isValidSectionName(name: &[]u8): bool;
