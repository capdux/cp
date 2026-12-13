// Type definitions for CP

export error MicroMapError { CapacityExceeded, KeyNotFound, DuplicateDisjointKey, IndexOutOfBounds, OutOfMemory }

export fn KeyValue(comptime K: type, comptime V: type): type;
export fn KeyValueRef(comptime K: type, comptime V: type): type;
export fn KeyValueMut(comptime K: type, comptime V: type): type;
export fn keyEql(comptime K: type, a: K, b: K): bool;
export fn valEql(comptime V: type, a: V, b: V): bool;
export fn appendDisplayValue(comptime T: type, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), value: T): !void;
export fn appendDebugValue(comptime T: type, alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), value: T): !void;
export fn appendEscapedQuoted(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export class SizeHint {
    lower: usize,
    upper: usize?,
}

export fn MapIter(comptime K: type, comptime V: type, comptime N: usize): type;
export fn MapIterMut(comptime K: type, comptime V: type, comptime N: usize): type;
export fn MapIntoIter(comptime K: type, comptime V: type, comptime N: usize): type;
export fn MapKeysIter(comptime K: type, comptime V: type, comptime N: usize): type;
export fn MapIntoKeysIter(comptime K: type, comptime V: type, comptime N: usize): type;
export fn MapValuesIter(comptime K: type, comptime V: type, comptime N: usize): type;
export fn MapValuesMutIter(comptime K: type, comptime V: type, comptime N: usize): type;
export fn MapIntoValuesIter(comptime K: type, comptime V: type, comptime N: usize): type;
export fn MapDrainIter(comptime K: type, comptime V: type, comptime N: usize): type;
export fn OccupiedEntry(comptime K: type, comptime V: type, comptime N: usize): type;
export fn VacantEntry(comptime K: type, comptime V: type, comptime N: usize): type;
export enum EntryKind {
    Occupied,
    Vacant
}

export fn MapEntry(comptime K: type, comptime V: type, comptime N: usize): type;
export fn Map(comptime K: type, comptime V: type, comptime N: usize): type;
export fn SetIter(comptime T: type, comptime N: usize): type;
export fn SetIntoIter(comptime T: type, comptime N: usize): type;
export fn SetDrainIter(comptime T: type, comptime N: usize): type;
export fn SetDifferenceIter(comptime T: type, comptime N: usize, comptime M: usize): type;
export fn SetIntersectionIter(comptime T: type, comptime N: usize, comptime M: usize): type;
export fn SetUnionIter(comptime T: type, comptime N: usize, comptime M: usize): type;
export fn SetSymmetricDifferenceIter(comptime T: type, comptime N: usize, comptime M: usize): type;
export fn Set(comptime T: type, comptime N: usize): type;
export error MicroMapSerdeError { UnexpectedEof, ExpectedObjectStart, ExpectedArrayStart, ExpectedColon, ExpectedCommaOrEnd, ExpectedString, InvalidNumber, InvalidBool, InvalidEscape, CapacityExceeded, OutOfMemory }

export fn serializeMapJson(comptime K: type, comptime V: type, comptime N: usize, alloc: std.mem.Allocator, m: &map_mod.Map(K, V, N)): ![]u8;
export fn serializeSetJson(comptime T: type, comptime N: usize, alloc: std.mem.Allocator, s: &set_mod.Set(T, N)): ![]u8;
export fn deserializeStrIntMapJson(comptime IntV: type, comptime N: usize, json: &[]u8): map_mod.Map([]const u8, IntV, N) ! MicroMapSerdeError;
export fn deserializeStrStrMapJson(comptime N: usize, json: &[]u8): map_mod.Map([]const u8, []const u8, N) ! MicroMapSerdeError;
export fn deserializeIntSetJson(comptime IntT: type, comptime N: usize, json: &[]u8): set_mod.Set(IntT, N) ! MicroMapSerdeError;
export fn deserializeStrSetJson(comptime N: usize, json: &[]u8): set_mod.Set([]const u8, N) ! MicroMapSerdeError;
export fn deserializeBoolSetJson(comptime N: usize, json: &[]u8): set_mod.Set(bool, N) ! MicroMapSerdeError;
export fn deserializeStrBoolMapJson(comptime N: usize, json: &[]u8): map_mod.Map([]const u8, bool, N) ! MicroMapSerdeError;
export fn deserializeIntIntMapJson(comptime IntK: type, comptime IntV: type, comptime N: usize, json: &[]u8): map_mod.Map(IntK, IntV, N) ! MicroMapSerdeError;
export fn deserializeOwnedStrIntMapJson(comptime IntV: type, comptime N: usize, alloc: std.mem.Allocator, json: &[]u8): map_mod.Map([]u8, IntV, N) ! MicroMapSerdeError;
