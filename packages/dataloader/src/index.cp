// Source: npm/dataloader@2.2.3 (https://github.com/graphql/dataloader, MIT) | Upstream LOC: 440 -> CP LOC: 502 (114.1%)
//
// A generic utility to be used as part of an application's data fetching layer
// to provide a simplified and consistent API over various remote data sources
// such as databases or web services via batching and caching.
const std = @import("std");

/// Errors returned by `DataLoader` configuration, loading, and batch dispatch.
pub const DataLoaderError = error {
    InvalidMaxBatchSize,
    InvalidKey,
    BatchLengthMismatch,
    BatchLoadFailed,
    NotDispatched,
    KeyLoadError,
    OutOfMemory,
};

/// Result state of a single loaded key, mirroring a Promise that resolves to a
/// value `V` or rejects with an error message.
pub fn LoadResult(comptime V: type): type {
    return union(enum) {
        pending,
        value: V,
        err: []const u8,

        pub fn isPending(): bool {
            return switch (_) {
                .pending => true,
                else => false,
            };
        }

        pub fn isOk(): bool {
            return switch (_) {
                .value => true,
                else => false,
            };
        }

        pub fn isErr(): bool {
            return switch (_) {
                .err => true,
                else => false,
            };
        }

        pub fn unwrap(): !V {
            return switch (_) {
                .value => |v| v,
                .err => DataLoaderError.KeyLoadError,
                .pending => DataLoaderError.NotDispatched,
            };
        }

        pub fn errorMessage(): ([]const u8)? {
            return switch (_) {
                .err => |msg| msg,
                else => null,
            };
        }
    };
}

/// A heap-allocated future cell returned by `load(key)` and `loadMany(keys)`.
/// Remains valid until `DataLoader.deinit()` is called.
pub fn LoadCell(comptime V: type): type {
    return struct {
        state: LoadResult(V) = .pending,
        forwarded_from: (*LoadCell(V))? = null,

        pub fn resolve(*_, val: V) {
            _.state = .{ .value = val };
        }

        pub fn reject(*_, msg: []const u8) {
            _.state = .{ .err = msg };
        }

        pub fn isResolved(): bool {
            if (src := _.forwarded_from) {
                return src.isResolved();
            }
            return !_.state.isPending();
        }

        pub fn result(): LoadResult(V) {
            if (src := _.forwarded_from) {
                return src.result();
            }
            return _.state;
        }

        pub fn unwrap(): !V {
            return _.result().unwrap();
        }

        pub fn errorMessage(): ([]const u8)? {
            return _.result().errorMessage();
        }
    };
}

/// Statistics tracked by a `DataLoader` instance for observability/APM.
pub struct LoaderStats {
    pub batches_dispatched: usize = 0,
    pub keys_loaded: usize = 0,
    pub cache_hits: usize = 0,
    pub cache_misses: usize = 0,
    pub failed_batches: usize = 0,
}

/// Optional opaque context pointer passed to callbacks.
pub const AnyCtx = (*anyopaque)?;

/// Configuration options for `DataLoader`.
pub fn Options(comptime K: type): type {
    return struct {
        /// Whether to batch multiple `load` calls together (default: `true`).
        /// When `false`, `max_batch_size` is coerced to `1`.
        batch: bool = true,
        /// Maximum number of keys in a single batch (default: unlimited).
        /// Must be >= 1 when `batch` is `true`.
        max_batch_size: usize = std.math.maxInt(usize),
        /// Whether to memoize results per key (default: `true`).
        cache: bool = true,
        /// Optional cache key normalization function `fn (K) K`.
        cache_key_fn: (*const fn (K) K)? = null,
        /// Optional custom batch scheduler hook invoked when a new batch is created.
        /// Receives the user context pointer. If null, batches dispatch on `dispatch()`/`flush()`.
        batch_schedule_fn: (*const fn (AnyCtx) void)? = null,
        /// Optional name for this DataLoader instance (useful for APM tools).
        name: ([]const u8)? = null,

        pub static fn default(): Options(K) {
            return .{};
        }
    };
}

/// Validate and compute the effective `max_batch_size` from `Options`.
pub fn getValidMaxBatchSize(comptime K: type, opts: Options(K)): !usize {
    if (!opts.batch) {
        return 1;
    }
    if (opts.max_batch_size < 1) {
        return DataLoaderError.InvalidMaxBatchSize;
    }
    return opts.max_batch_size;
}

/// Return the normalized loader name (null if unset or empty).
pub fn getValidName(comptime K: type, opts: Options(K)): ([]const u8)? {
    if (n := opts.name) {
        if (n.len > 0) return n;
    }
    return null;
}

/// Default key hash/equality context supporting `[]const u8` and scalar/struct keys.
fn KeyMapType(comptime K: type, comptime V: type): type {
    if (K == []const u8) {
        return std.StringHashMapUnmanaged(V);
    }
    return std.AutoHashMapUnmanaged(K, V);
}

fn allocPtrSlice(comptime T: type, allocator: std.mem.Allocator, n: usize): ![]*T {
    return unsafe { allocator.alloc(*T, n) };
}

fn KeyPtrMapType(comptime K: type, comptime V: type): type {
    if (K == []const u8) {
        return std.StringHashMapUnmanaged(*V);
    }
    return std.AutoHashMapUnmanaged(K, *V);
}

/// A deferred cache hit entry resolved in the same tick as freshly loaded values.
fn CacheHitEntry(comptime V: type): type {
    return struct {
        target: *LoadCell(V),
        source: *LoadCell(V),
    };
}

/// Internal batch of queued keys and callback cells.
fn Batch(comptime K: type, comptime V: type): type {
    return struct {
        has_dispatched: bool = false,
        keys: std.ArrayListUnmanaged(K) = .empty,
        callbacks: std.ArrayListUnmanaged(*LoadCell(V)) = .empty,
        cache_hits: std.ArrayListUnmanaged(CacheHitEntry(V)) = .empty,

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            _.keys.deinit(alloc);
            _.callbacks.deinit(alloc);
            _.cache_hits.deinit(alloc);
        }
    };
}

/// Batch loading function signature:
/// Given a slice of keys, populates `out_results` (same length as `keys`) or
/// returns an error to fail the entire batch.
pub fn BatchLoadFn(comptime K: type, comptime V: type): type {
    return *const fn (
        alloc: std.mem.Allocator,
        keys: []const K,
        out_results: *std.ArrayListUnmanaged(LoadResult(V)),
        ctx: AnyCtx,
    ) anyerror!void;
}

/// A `DataLoader` creates a public API for loading data from a particular data
/// back-end with unique keys, providing request-scoped batching and memoization.
pub fn DataLoader(comptime K: type, comptime V: type): type {
    const Cell = LoadCell(V);
    const BatchT = Batch(K, V);
    const CacheMap = KeyPtrMapType(K, Cell);
    const LoadFn = BatchLoadFn(K, V);

    return struct {
        const Self = @This();

        allocator: std.mem.Allocator,
        batch_load_fn: LoadFn,
        ctx: (*anyopaque)?,
        max_batch_size: usize,
        cache_enabled: bool,
        cache_key_fn: (*const fn (K) K)?,
        batch_schedule_fn: (*const fn (AnyCtx) void)?,
        cache_map: CacheMap,
        batches: std.ArrayListUnmanaged(*BatchT),
        current_batch: (*BatchT)?,
        all_cells: std.ArrayListUnmanaged(*Cell),
        name: ([]const u8)?,
        stats: LoaderStats,

        /// Construct a new `DataLoader` with a batch loading function and options.
        pub static fn init(
            allocator: std.mem.Allocator,
            batch_load_fn: LoadFn,
            ctx: (*anyopaque)?,
            options: Options(K),
        ): !Self {
            const valid_max = try getValidMaxBatchSize(K, options);
            return Self {
                allocator: allocator,
                batch_load_fn: batch_load_fn,
                ctx: ctx,
                max_batch_size: valid_max,
                cache_enabled: options.cache,
                cache_key_fn: options.cache_key_fn,
                batch_schedule_fn: options.batch_schedule_fn,
                cache_map: .{},
                batches: .empty,
                current_batch: null,
                all_cells: .empty,
                name: getValidName(K, options),
                stats: LoaderStats {},
            };
        }

        /// Release all batches, cells, and cache map memory owned by this loader.
        pub fn deinit(*_) {
            for (b of _.batches.items) {
                b.deinit(_.allocator);
                unsafe { _.allocator.destroy(b); }
            }
            _.batches.deinit(_.allocator);
            for (c of _.all_cells.items) {
                unsafe { _.allocator.destroy(c); }
            }
            _.all_cells.deinit(_.allocator);
            _.cache_map.deinit(_.allocator);
            _.current_batch = null;
        }

        /// Return the name given to this `DataLoader` instance, or `null`.
        pub fn getName(): ([]const u8)? {
            return _.name;
        }

        /// Compute the cache key using `cache_key_fn` if configured.
        fn computeCacheKey(key: K): K {
            if (f := _.cache_key_fn) {
                return f(key);
            }
            return key;
        }

        /// Allocate and track a new `LoadCell(V)` owned by this loader.
        fn allocCell(*_): !*Cell {
            let cell = try unsafe { _.allocator.create(Cell) };
            cell.* = Cell {};
            try _.all_cells.append(_.allocator, cell);
            return cell;
        }

        /// Either returns the current undispatched batch (if within `max_batch_size`),
        /// or creates and schedules a new batch.
        fn getCurrentBatch(*_): !*BatchT {
            if (existing := _.current_batch) {
                if (!existing.has_dispatched and existing.keys.items.len < _.max_batch_size) {
                    return existing;
                }
            }
            let new_batch = try unsafe { _.allocator.create(BatchT) };
            new_batch.* = BatchT {};
            try _.batches.append(_.allocator, new_batch);
            _.current_batch = new_batch;
            if (sched := _.batch_schedule_fn) {
                sched(_.ctx);
            }
            return new_batch;
        }

        /// Loads a key, returning a `*LoadCell(V)` representing the pending or
        /// cached value for `key`. Call `dispatch()` (or `flush()`) to execute
        /// scheduled batches.
        pub fn load(*_, key: K): !*Cell {
            let batch = try _.getCurrentBatch();
            const cache_key = _.computeCacheKey(key);

            if (_.cache_enabled) {
                if (cached_cell := _.cache_map.get(cache_key)) {
                    _.stats.cache_hits += 1;
                    let wrapper = try _.allocCell();
                    try batch.cache_hits.append(_.allocator, CacheHitEntry(V) {
                        target: wrapper,
                        source: cached_cell,
                    });
                    return wrapper;
                }
            }

            _.stats.cache_misses += 1;
            let cell = try _.allocCell();
            try batch.keys.append(_.allocator, key);
            try batch.callbacks.append(_.allocator, cell);

            if (_.cache_enabled) {
                try _.cache_map.put(_.allocator, cache_key, cell);
            }

            return cell;
        }

        /// Loads multiple keys, returning a caller-owned slice of `*LoadCell(V)`.
        /// Unlike throwing on the first failure, every entry resolves to either a
        /// value or a per-key error when `dispatch()` runs.
        pub fn loadMany(*_, keys: []const K): ![]*Cell {
            let cells = try allocPtrSlice(Cell, _.allocator, keys.len);
            errdefer { unsafe { _.allocator.free(cells); } }
            for (i of 0..keys.len) {
                cells[i] = try _.load(keys[i]);
            }
            return cells;
        }

        /// Clears the value at `key` from the cache, if it exists.
        /// Returns `*Self` for method chaining.
        pub fn clear(*_, key: K): *Self {
            if (_.cache_enabled) {
                const cache_key = _.computeCacheKey(key);
                * = _.cache_map.remove(cache_key);
            }
            return _;
        }

        /// Clears the entire cache. Returns `*Self` for method chaining.
        pub fn clearAll(*_): *Self {
            if (_.cache_enabled) {
                _.cache_map.clearRetainingCapacity();
            }
            return _;
        }

        /// Adds the provided key and value to the cache if the key does not
        /// already exist. Returns `*Self` for method chaining.
        pub fn prime(*_, key: K, value: V): !*Self {
            if (_.cache_enabled) {
                const cache_key = _.computeCacheKey(key);
                if (!_.cache_map.contains(cache_key)) {
                    let cell = try _.allocCell();
                    cell.resolve(value);
                    try _.cache_map.put(_.allocator, cache_key, cell);
                }
            }
            return _;
        }

        /// Primes the cache with an error for `key` if the key does not already
        /// exist, matching `prime(key, new Error(...))`.
        pub fn primeError(*_, key: K, err_msg: []const u8): !*Self {
            if (_.cache_enabled) {
                const cache_key = _.computeCacheKey(key);
                if (!_.cache_map.contains(cache_key)) {
                    let cell = try _.allocCell();
                    cell.reject(err_msg);
                    try _.cache_map.put(_.allocator, cache_key, cell);
                }
            }
            return _;
        }

        /// Resolve all deferred cache hits recorded in `batch`.
        fn resolveCacheHits(batch: *BatchT) {
            for (hit of batch.cache_hits.items) {
                hit.target.forwarded_from = hit.source;
            }
        }

        /// Handle a failed batch dispatch: resolve cache hits, evict failed keys
        /// from the cache so subsequent loads can retry, and reject all callbacks.
        fn failedDispatch(*_, batch: *BatchT, err_msg: []const u8) {
            _.stats.failed_batches += 1;
            _.resolveCacheHits(batch);
            for (i of 0..batch.keys.items.len) {
                * = _.clear(batch.keys.items[i]);
                batch.callbacks.items[i].reject(err_msg);
            }
        }

        /// Dispatch a single batch immediately.
        fn dispatchSingleBatch(*_, batch: *BatchT) {
            if (batch.has_dispatched) return;
            batch.has_dispatched = true;

            if (batch.keys.items.len == 0) {
                _.resolveCacheHits(batch);
                return;
            }

            _.stats.batches_dispatched += 1;
            _.stats.keys_loaded += batch.keys.items.len;

            const ResList = std.ArrayListUnmanaged(LoadResult(V));
            let results: ResList = .empty;
            defer results.deinit(_.allocator);

            _.batch_load_fn(_.allocator, batch.keys.items, &results, _.ctx) catch {
                _.failedDispatch(batch, "DataLoader batchLoadFn failed");
                return;
            };

            if (results.items.len != batch.keys.items.len) {
                _.failedDispatch(
                    batch,
                    "DataLoader batchLoadFn did not return an array of the same length as keys",
                );
                return;
            }

            _.resolveCacheHits(batch);

            for (i of 0..batch.callbacks.items.len) {
                const res = results.items[i];
                switch (res) {
                    .value => |v| batch.callbacks.items[i].resolve(v),
                    .err => |msg| batch.callbacks.items[i].reject(msg),
                    .pending => batch.callbacks.items[i].reject("DataLoader returned unresolved entry"),
                }
            }
        }

        /// Dispatch all pending undispatched batches in FIFO order.
        pub fn dispatch(*_) {
            for (batch of _.batches.items) {
                if (!batch.has_dispatched) {
                    _.dispatchSingleBatch(batch);
                }
            }
        }

        /// Alias for `dispatch()`.
        pub fn flush(*_) {
            _.dispatch();
        }

        /// Convenience method: load a single key, dispatch immediately, and unwrap.
        pub fn loadSync(*_, key: K): !V {
            const cell = try _.load(key);
            _.dispatch();
            return cell.unwrap();
        }

        /// Return the number of currently cached entries.
        pub fn cacheSize(): usize {
            return _.cache_map.count();
        }

        /// Return the number of pending undispatched batches.
        pub fn pendingBatchCount(): usize {
            let count: usize = 0;
            for (b of _.batches.items) {
                if (!b.has_dispatched) count += 1;
            }
            return count;
        }
    };
}

/// Convenience alias for string-keyed DataLoaders.
pub fn StringDataLoader(comptime V: type): type {
    return DataLoader([]const u8, V);
}

/// Convenience alias for integer-keyed DataLoaders.
pub fn IntDataLoader(comptime V: type): type {
    return DataLoader(i64, V);
}
