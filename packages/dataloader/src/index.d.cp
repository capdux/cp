// Type definitions for CP

export fn LoadResult(comptime V: type): type;
export fn LoadCell(comptime V: type): type;
export class LoaderStats {
    batches_dispatched: usize,
    keys_loaded: usize,
    cache_hits: usize,
    cache_misses: usize,
    failed_batches: usize,
}

export fn Options(comptime K: type): type;
export fn getValidMaxBatchSize(comptime K: type, opts: Options(K)): !usize;
export fn getValidName(comptime K: type, opts: Options(K)): (&[]u8)?;
export fn KeyMapType(comptime K: type, comptime V: type): type;
export fn CacheHitEntry(comptime V: type): type;
export fn Batch(comptime K: type, comptime V: type): type;
export fn BatchLoadFn(comptime K: type, comptime V: type): type;
export fn DataLoader(comptime K: type, comptime V: type): type;
export fn StringDataLoader(comptime V: type): type;
export fn IntDataLoader(comptime V: type): type;
