// Type definitions for CP

export fn typeIdOf(comptime T: type): TypeId;
export class FxTypeIdContext {
    fn hash(key: TypeId): u64;
    fn eql(a: TypeId, b: TypeId): bool;
}

export class BoxedAny {
    ptr: &mut anyopaque,
    type_id: TypeId,
    destroy_fn: &(std.mem.Allocator, &mut anyopaque) => void,
    fn create(allocator: std.mem.Allocator, comptime T: type, value: T): BoxedAny ! std.mem.Allocator.Error;
    fn is(comptime T: type): bool;
    fn downcastRef(comptime T: type): (&T)?;
    fn downcastMut(_: auto, comptime T: type): (&mut T)?;
    fn downcast(_: auto, allocator: std.mem.Allocator, comptime T: type): T?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class KvPair {
    key: TypeId,
    value: BoxedAny,
    fn new(allocator: std.mem.Allocator, comptime T: type, value: T): KvPair ! std.mem.Allocator.Error;
    fn extract(_: auto, allocator: std.mem.Allocator, comptime T: type): T?;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn OccupiedEntry(comptime T: type): type;
export fn VacantEntry(comptime T: type): type;
export fn Entry(comptime T: type): type;
export class TypeMap {
    allocator: std.mem.Allocator,
    map: InnerMap?,
    fn new(allocator: std.mem.Allocator): TypeMap;
    fn ensureMap(_: auto): &mut InnerMap;
    fn insertKvPair(_: auto, pair: KvPair): KvPair? ! std.mem.Allocator.Error;
    fn insert(_: auto, comptime T: type, val: T): T? ! std.mem.Allocator.Error;
    fn contains(comptime T: type): bool;
    fn get(comptime T: type): (&T)?;
    fn getMut(_: auto, comptime T: type): (&mut T)?;
    fn remove(_: auto, comptime T: type): T?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn deinit(_: auto);
    fn entry(_: auto, comptime T: type): Entry(T);
}

export class ConcurrentTypeMap {
    inner: RootTypeMap,
    lock_state: std.atomic.Value(u32),
    fn new(allocator: std.mem.Allocator): ConcurrentTypeMap;
    fn acquire(_: auto);
    fn release(_: auto);
    fn insert(_: auto, comptime T: type, val: T): T? ! std.mem.Allocator.Error;
    fn insertKvPair(_: auto, pair: RootKvPair): RootKvPair? ! std.mem.Allocator.Error;
    fn contains(_: auto, comptime T: type): bool;
    fn get(_: auto, comptime T: type): (&T)?;
    fn getMut(_: auto, comptime T: type): (&mut T)?;
    fn remove(_: auto, comptime T: type): T?;
    fn clear(_: auto);
    fn deinit(_: auto);
}

