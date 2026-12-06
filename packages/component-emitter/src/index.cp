// Source: npm/component-emitter@2.0.0 (https://github.com/sindresorhus/component-emitter, MIT) | Upstream LOC: 106 -> CP LOC: 252 (237.7%)

const std = @import("std");

/// Callback function signature invoked when an event is emitted.
/// Receives an optional user context pointer and the event payload slice.
pub type ListenerFn = *const fn (*anyopaque?, []const u8) void;

/// A registered listener entry storing the callback, optional user context,
/// and whether it was registered via `once` (automatically removed on first fire).
pub struct ListenerEntry {
    pub callback: ListenerFn,
    pub ctx: *anyopaque? = null,
    pub is_once: bool = false,
}

/// Internal bucket associating an event name with its ordered list of listeners.
pub struct EventBucket {
    pub event: []u8,
    pub callbacks: std.ArrayListUnmanaged(ListenerEntry),
}

/// Lightweight event emitter modeled 1:1 after npm `component-emitter@2.0.0`.
///
/// Supports:
/// - `on` / `addEventListener`
/// - `once` (auto-removes before invoking; removable via `off(event, listener)`)
/// - `off` / `removeListener` / `removeEventListener` / `removeAllListeners`
/// - `emit` (iterates over a snapshot copy so mutations during emit are safe)
/// - `listeners`, `listenerCount`, `hasListeners`
/// - `mixin` helper to initialize an `Emitter` value in-place
pub struct Emitter {
    allocator: std.mem.Allocator,
    buckets: std.ArrayListUnmanaged(EventBucket),

    /// Initialize a new `Emitter` backed by `allocator`.
    pub static fn init(allocator: std.mem.Allocator) -> Emitter {
        return Emitter{
            .allocator = allocator,
            .buckets = .{},
        };
    }

    /// Mixin-style constructor mirroring `Emitter(object)` / `mixin(object)`.
    /// Initializes an `Emitter` ready to be embedded in another struct.
    pub static fn mixin(allocator: std.mem.Allocator) -> Emitter {
        return Emitter.init(allocator);
    }

    /// Release all internal memory owned by this `Emitter`.
    pub fn deinit(*_) {
        _.clearAll();
        _.buckets.deinit(_.allocator);
    }

    fn findBucketIndex(event: []const u8) -> usize? {
        let i: usize = 0;
        while (i < _.buckets.items.len) {
            if (std.mem.eql(u8, _.buckets.items[i].event, event)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    fn clearAll(*_) {
        let i: usize = 0;
        while (i < _.buckets.items.len) {
            _.allocator.free(_.buckets.items[i].event);
            _.buckets.items[i].callbacks.deinit(_.allocator);
            i += 1;
        }
        _.buckets.clearRetainingCapacity();
    }

    fn removeBucketAt(*_, idx: usize) {
        _.allocator.free(_.buckets.items[idx].event);
        _.buckets.items[idx].callbacks.deinit(_.allocator);
        * = _.buckets.orderedRemove(idx);
    }

    /// Register an event handler that listens to `event`.
    /// Returns `*Emitter` for method chaining.
    pub fn on(*_, event: []const u8, callback: ListenerFn, ctx: *anyopaque?) -> !*Emitter {
        const entry = ListenerEntry{
            .callback = callback,
            .ctx = ctx,
            .is_once = false,
        };
        const existing = _.findBucketIndex(event);
        if (existing != null) {
            try _.buckets.items[existing.?].callbacks.append(_.allocator, entry);
            return _;
        }
        const owned_name = try _.allocator.dupe(u8, event);
        errdefer _.allocator.free(owned_name);
        let list: std.ArrayListUnmanaged(ListenerEntry) = .{};
        errdefer list.deinit(_.allocator);
        try list.append(_.allocator, entry);
        try _.buckets.append(_.allocator, EventBucket{
            .event = owned_name,
            .callbacks = list,
        });
        return _;
    }

    /// Register a one-time event handler for `event`.
    /// The handler is removed right before it is invoked on the first matching `emit`.
    /// Returns `*Emitter` for method chaining.
    pub fn once(*_, event: []const u8, callback: ListenerFn, ctx: *anyopaque?) -> !*Emitter {
        const entry = ListenerEntry{
            .callback = callback,
            .ctx = ctx,
            .is_once = true,
        };
        const existing = _.findBucketIndex(event);
        if (existing != null) {
            try _.buckets.items[existing.?].callbacks.append(_.allocator, entry);
            return _;
        }
        const owned_name = try _.allocator.dupe(u8, event);
        errdefer _.allocator.free(owned_name);
        let list: std.ArrayListUnmanaged(ListenerEntry) = .{};
        errdefer list.deinit(_.allocator);
        try list.append(_.allocator, entry);
        try _.buckets.append(_.allocator, EventBucket{
            .event = owned_name,
            .callbacks = list,
        });
        return _;
    }

    /// Remove event handlers:
    /// - `off(null, null)`: remove all handlers for all events.
    /// - `off(event, null)`: remove all handlers for `event`.
    /// - `off(event, callback)`: remove the first matching handler (including `once` wrappers) for `event`.
    /// Returns `*Emitter` for method chaining.
    pub fn off(*_, event: []const u8?, callback: ListenerFn?) -> *Emitter {
        if (event == null && callback == null) {
            _.clearAll();
            return _;
        }
        if (event == null) {
            return _;
        }
        const ev = event.?;
        const idx_opt = _.findBucketIndex(ev);
        if (idx_opt == null) {
            return _;
        }
        const idx = idx_opt.?;

        if (callback == null) {
            _.removeBucketAt(idx);
            return _;
        }

        const target = callback.?;
        let cb_list = &_.buckets.items[idx].callbacks;
        let i: usize = 0;
        while (i < cb_list.items.len) {
            if (cb_list.items[i].callback == target) {
                * = cb_list.orderedRemove(i);
                break;
            }
            i += 1;
        }
        if (cb_list.items.len == 0) {
            _.removeBucketAt(idx);
        }
        return _;
    }

    /// Emit `event` with `payload`, invoking all registered handlers in registration order.
    /// Takes a snapshot copy of the callback list before iterating so handlers may safely
    /// call `on`, `once`, or `off` during emission.
    /// Returns `*Emitter` for method chaining.
    pub fn emit(*_, event: []const u8, payload: []const u8) -> !*Emitter {
        const idx_opt = _.findBucketIndex(event);
        if (idx_opt == null) {
            return _;
        }
        const idx = idx_opt.?;
        const snapshot = try _.allocator.dupe(ListenerEntry, _.buckets.items[idx].callbacks.items);
        defer _.allocator.free(snapshot);

        let i: usize = 0;
        while (i < snapshot.len) {
            const entry = snapshot[i];
            if (entry.is_once) {
                * = _.off(event, entry.callback);
            }
            entry.callback(entry.ctx, payload);
            i += 1;
        }
        return _;
    }

    /// Retrieve the slice of registered listener entries for `event`.
    /// Returns an empty slice if no listeners are registered.
    pub fn listeners(event: []const u8) -> []const ListenerEntry {
        const idx_opt = _.findBucketIndex(event);
        if (idx_opt == null) {
            const empty_list: std.ArrayListUnmanaged(ListenerEntry) = .{};
            return empty_list.items;
        }
        return _.buckets.items[idx_opt.?].callbacks.items;
    }

    /// Get the count of listeners for `event`, or total count across all events when `event == null`.
    pub fn listenerCount(event: []const u8?) -> usize {
        if (event != null) {
            return _.listeners(event.?).len;
        }
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.buckets.items.len) {
            total += _.buckets.items[i].callbacks.items.len;
            i += 1;
        }
        return total;
    }

    /// Check whether there are one or more handlers registered for `event`
    /// (or for any event when `event == null`).
    pub fn hasListeners(event: []const u8?) -> bool {
        return _.listenerCount(event) > 0;
    }

    // Aliases matching npm `component-emitter@2.0.0`

    /// Alias for `on`.
    pub fn addEventListener(*_, event: []const u8, callback: ListenerFn, ctx: *anyopaque?) -> !*Emitter {
        return _.on(event, callback, ctx);
    }

    /// Alias for `off`.
    pub fn removeListener(*_, event: []const u8?, callback: ListenerFn?) -> *Emitter {
        return _.off(event, callback);
    }

    /// Alias for `off`.
    pub fn removeEventListener(*_, event: []const u8?, callback: ListenerFn?) -> *Emitter {
        return _.off(event, callback);
    }

    /// Alias for `off`.
    pub fn removeAllListeners(*_, event: []const u8?) -> *Emitter {
        return _.off(event, null);
    }
}
