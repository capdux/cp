// Internal atomic counter store and registry for countme (crates.io/countme@3.0.1)
const std = @import("std");

pub struct Counts {
    /// The total number of tokens created.
    total: usize = 0,
    /// The historical maximum of the `live` count.
    max_live: usize = 0,
    /// The number of tokens which were created, but are not destroyed yet.
    live: usize = 0,

    pub static fn default() -> Counts {
        return Counts {
            total: 0,
            max_live: 0,
            live: 0,
        };
    }

    pub fn eql(other: Counts) -> bool {
        return _.total == other.total and
            _.max_live == other.max_live and
            _.live == other.live;
    }

    pub fn isZero() -> bool {
        return _.total == 0 and _.max_live == 0 and _.live == 0;
    }
}

pub struct Entry {
    name: []const u8,
    counts: Counts,
}

const MAX_TYPES: usize = 256;

/// Atomic counters for a single tracked type.
pub struct Store {
    total: std.atomic.Value(usize) = std.atomic.Value(usize).init(0),
    max_live: std.atomic.Value(usize) = std.atomic.Value(usize).init(0),
    live: std.atomic.Value(usize) = std.atomic.Value(usize).init(0),
    name: []const u8 = "",

    pub fn inc(*_) {
        * = _.total.fetchAdd(1, .monotonic);
        const live = _.live.fetchAdd(1, .monotonic) + 1;
        * = _.max_live.fetchMax(live, .monotonic);
    }

    pub fn dec(*_) {
        // Guard against underflow if reset() was called while instances were live.
        let cur = _.live.load(.monotonic);
        while (cur > 0) {
            if (prev := _.live.cmpxchgWeak(cur, cur - 1, .monotonic, .monotonic)) {
                cur = prev;
            } else {
                return;
            }
        }
    }

    pub fn read() -> Counts {
        return Counts {
            total: _.total.load(.monotonic),
            max_live: _.max_live.load(.monotonic),
            live: _.live.load(.monotonic),
        };
    }

    pub fn resetStore(*_) {
        _.total.store(0, .monotonic);
        _.max_live.store(0, .monotonic);
        _.live.store(0, .monotonic);
    }

    pub fn typeName() -> []const u8 {
        return _.name;
    }
}

struct SpinMutex {
    locked: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    pub fn lock(*_) {
        while (_.locked.swap(true, .acquire)) { std.atomic.spinLoopHint(); }
    }
    pub fn unlock(*_) {
        _.locked.store(false, .release);
    }
}

let ENABLE: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);
let STORE_LOCK: SpinMutex = SpinMutex{};
let STORE_LEN: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);
let STORES: [MAX_TYPES]Store = undefined;

pub fn enable(yes: bool) {
    ENABLE.store(yes, .monotonic);
}

pub fn enabled() -> bool {
    return ENABLE.load(.monotonic);
}

fn findStoreLockFree(name: []const u8) -> (*Store)? {
    const count = STORE_LEN.load(.acquire);
    for (i of 0..count) {
        const existing = STORES[i].name;
        if (existing.ptr == name.ptr and existing.len == name.len) {
            return &STORES[i];
        }
        if (std.mem.eql(u8, existing, name)) {
            return &STORES[i];
        }
    }
    return null;
}

fn getOrCreateStore(name: []const u8) -> (*Store)? {
    if (store := findStoreLockFree(name)) {
        return store;
    }

    STORE_LOCK.lock();
    defer STORE_LOCK.unlock();

    const count = STORE_LEN.load(.acquire);
    for (i of 0..count) {
        if (std.mem.eql(u8, STORES[i].name, name)) {
            return &STORES[i];
        }
    }

    if (count >= MAX_TYPES) {
        return null;
    }

    STORES[count] = Store {
        total: std.atomic.Value(usize).init(0),
        max_live: std.atomic.Value(usize).init(0),
        live: std.atomic.Value(usize).init(0),
        name: name,
    };
    STORE_LEN.store(count + 1, .release);
    return &STORES[count];
}

pub fn doInc(name: []const u8) {
    if (store := getOrCreateStore(name)) {
        store.inc();
    }
}

pub fn doDec(name: []const u8) {
    if (store := findStoreLockFree(name)) {
        store.dec();
    }
}

pub fn inc(comptime T: type) {
    if (enabled()) {
        doInc(@typeName(T));
    }
}

pub fn dec(comptime T: type) {
    if (enabled()) {
        doDec(@typeName(T));
    }
}

pub fn getByName(name: []const u8) -> Counts {
    if (store := findStoreLockFree(name)) {
        return store.read();
    }
    return Counts.default();
}

pub fn get(comptime T: type) -> Counts {
    return getByName(@typeName(T));
}

pub fn resetByName(name: []const u8) {
    if (store := findStoreLockFree(name)) {
        store.resetStore();
    }
}

pub fn resetType(comptime T: type) {
    resetByName(@typeName(T));
}

pub fn resetAll() {
    STORE_LOCK.lock();
    defer STORE_LOCK.unlock();

    const count = STORE_LEN.load(.acquire);
    for (i of 0..count) {
        STORES[i].resetStore();
    }
}

pub fn clearRegistry() {
    STORE_LOCK.lock();
    defer STORE_LOCK.unlock();

    const count = STORE_LEN.load(.acquire);
    for (i of 0..count) {
        STORES[i] = Store {};
    }
    STORE_LEN.store(0, .release);
}

fn entryLessThan(_: void, a: Entry, b: Entry) -> bool {
    return std.mem.order(u8, a.name, b.name) == .lt;
}

pub fn collectAll(alloc: std.mem.Allocator) -> ![]Entry {
    const count = STORE_LEN.load(.acquire);
    let entries = try unsafe { alloc.alloc(Entry, count) };
    for (i of 0..count) {
        entries[i] = Entry {
            name: STORES[i].typeName(),
            counts: STORES[i].read(),
        };
    }
    std.mem.sort(Entry, entries, {}, entryLessThan);
    return entries;
}
