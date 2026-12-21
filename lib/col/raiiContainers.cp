// lib/col/raiiContainers.cp
// Allocator-injectable, zero-leak RAII containers for Safe CP (`cap:col`).
// Provides `OwnedBytes` (aliased as `OwnedStr`), `ManagedVec<T>`, `ManagedStringMap<V>`,
// and `ManagedAutoMap<K, V>` with deterministic, idempotent `~init()` cleanup so callers
// never write manual `alloc.free`, `std.ArrayListUnmanaged`, or `errdefer`.

import std from "std";

pub err RaiiColError {
    OutOfMemory,
    IndexOutOfBounds,
}

const SLOT_EMPTY: u8 = 0;
const SLOT_OCCUPIED: u8 = 1;
const SLOT_TOMBSTONE: u8 = 2;

fn fnv1aBytes(data: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= data[i] as u64;
        h *%= 0x100000001b3;
    }
    return h;
}

/// Allocator-aware, growable owned byte buffer with deterministic `~init()` RAII cleanup.
pub struct OwnedBytes {
    pub alloc: std.mem.Allocator,
    pub buf: []u8 = &.{},
    pub len: usize = 0,
    pub items: []u8 = &.{},

    pub static fn init(alloc: std.mem.Allocator): OwnedBytes {
        return OwnedBytes{
            alloc: alloc,
            buf: &.{},
            len: 0,
            items: &.{},
        };
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, src: []const u8): RaiiColError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        if (src.len > 0) {
            out.appendSlice(src)?;
        }
        return out;
    }

    pub fn asSlice(): []const u8 {
        if (_.len == 0) return &.{};
        return _.buf[0.._.len];
    }

    pub fn asMutSlice(*_): []u8 {
        if (_.len == 0) return _.buf[0..0];
        return _.buf[0.._.len];
    }

    pub fn length(): usize {
        return _.len;
    }

    pub fn capacity(): usize {
        return _.buf.len;
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn ensureUnusedCapacity(*_, additional: usize): RaiiColError!void {
        _.reserve(additional)?;
    }

    pub fn reserve(*_, additional: usize): RaiiColError!void {
        const needed = std.math.add(usize, _.len, additional) catch return RaiiColError.OutOfMemory;
        if (needed <= _.buf.len) return;

        let new_cap: usize = if (_.buf.len == 0) 8 else _.buf.len;
        while (new_cap < needed) {
            new_cap = std.math.mul(usize, new_cap, 2) catch {
                new_cap = needed;
                break;
            };
        }

        const new_buf = unsafe { _.alloc.alloc(u8, new_cap) } catch return RaiiColError.OutOfMemory;

        if (_.len > 0) {
            @memcpy(new_buf[0.._.len], _.buf[0.._.len]);
        }
        if (_.buf.len > 0) {
            unsafe {
                _.alloc.free(_.buf);
            }
        }
        _.buf = new_buf;
        _.items = if (_.len == 0) _.buf[0..0] else _.buf[0.._.len];
    }

    pub fn appendByte(*_, b: u8): RaiiColError!void {
        if (_.len >= _.buf.len) {
            _.reserve(1)?;
        }
        _.buf[_.len] = b;
        _.len += 1;
        _.items = _.buf[0.._.len];
    }

    pub fn appendSlice(*_, data: []const u8): RaiiColError!void {
        if (data.len == 0) return;
        _.reserve(data.len)?;
        @memcpy(_.buf[_.len .. _.len + data.len], data);
        _.len += data.len;
        _.items = _.buf[0.._.len];
    }

    /// Formats `args` using `fmt` and appends the resulting bytes with zero leaks on OOM.
    pub fn appendFmt(*_, comptime fmt: []const u8, args: auto): RaiiColError!void {
        const tmp = unsafe { std.fmt.allocPrint(_.alloc, fmt, args) } catch return RaiiColError.OutOfMemory;
        defer {
            unsafe {
                _.alloc.free(tmp);
            }
        }
        _.appendSlice(tmp)?;
    }

    /// Alias for `appendFmt` (drop-in compatibility with Zig `ArrayList.print(alloc, fmt, args)`).
    pub fn print(*_, alloc: std.mem.Allocator, comptime fmt: []const u8, args: auto): RaiiColError!void {
        * = alloc;
        _.appendFmt(fmt, args)?;
    }

    pub fn clear(*_) {
        _.len = 0;
        _.items = _.buf[0..0];
    }

    pub fn clearRetainingCapacity(*_) {
        _.len = 0;
        _.items = _.buf[0..0];
    }

    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.len) {
            _.len = new_len;
            _.items = _.buf[0.._.len];
        }
    }

    /// Transfers an exact-length owned slice to the caller and resets `self` to empty.
    pub fn toOwnedSlice(*_): RaiiColError![]u8 {
        if (_.len == 0) {
            if (_.buf.len > 0) {
                unsafe {
                    _.alloc.free(_.buf);
                }
                _.buf = _.buf[0..0];
            }
            _.items = _.buf[0..0];
            return unsafe { _.alloc.alloc(u8, 0) } catch return RaiiColError.OutOfMemory;
        }
        const out = unsafe { _.alloc.alloc(u8, _.len) } catch return RaiiColError.OutOfMemory;
        @memcpy(out[0.._.len], _.buf[0.._.len]);
        if (_.buf.len > 0) {
            unsafe {
                _.alloc.free(_.buf);
            }
            _.buf = _.buf[0..0];
        }
        _.len = 0;
        _.items = _.buf[0..0];
        return out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.buf.len > 0) {
            unsafe {
                _.alloc.free(_.buf);
            }
            _.buf = _.buf[0..0];
        }
        _.len = 0;
        _.items = _.buf[0..0];
    }
}

pub type OwnedStr = OwnedBytes;

/// Generic allocator-aware growable vector with deterministic `~init()` RAII cleanup.
pub struct ManagedVec<T> {
    pub alloc: std.mem.Allocator,
    pub buf: []T = &.{},
    pub len: usize = 0,
    pub items: []T = &.{},

    pub static fn init(alloc: std.mem.Allocator): ManagedVec<T> {
        return ManagedVec<T>{
            alloc: alloc,
            buf: &.{},
            len: 0,
            items: &.{},
        };
    }

    pub fn length(): usize {
        return _.len;
    }

    pub fn capacity(): usize {
        return _.buf.len;
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn asSlice(): []const T {
        if (_.len == 0) return &.{};
        return _.buf[0.._.len];
    }

    pub fn asMutSlice(*_): []T {
        if (_.len == 0) return _.buf[0..0];
        return _.buf[0.._.len];
    }

    pub fn ensureUnusedCapacity(*_, additional: usize): RaiiColError!void {
        _.reserve(additional)?;
    }

    pub fn reserve(*_, additional: usize): RaiiColError!void {
        const needed = std.math.add(usize, _.len, additional) catch return RaiiColError.OutOfMemory;
        if (needed <= _.buf.len) return;

        let new_cap: usize = if (_.buf.len == 0) 8 else _.buf.len;
        while (new_cap < needed) {
            new_cap = std.math.mul(usize, new_cap, 2) catch {
                new_cap = needed;
                break;
            };
        }

        const new_buf = unsafe { _.alloc.alloc(T, new_cap) } catch return RaiiColError.OutOfMemory;

        if (_.len > 0) {
            @memcpy(new_buf[0.._.len], _.buf[0.._.len]);
        }
        if (_.buf.len > 0) {
            unsafe {
                _.alloc.free(_.buf);
            }
        }
        _.buf = new_buf;
        _.items = if (_.len == 0) _.buf[0..0] else _.buf[0.._.len];
    }

    pub fn push(*_, item: T): RaiiColError!void {
        if (_.len >= _.buf.len) {
            _.reserve(1)?;
        }
        _.buf[_.len] = item;
        _.len += 1;
        _.items = _.buf[0.._.len];
    }

    pub fn appendSlice(*_, data: []const T): RaiiColError!void {
        if (data.len == 0) return;
        _.reserve(data.len)?;
        @memcpy(_.buf[_.len .. _.len + data.len], data);
        _.len += data.len;
        _.items = _.buf[0.._.len];
    }

    pub fn appendAssumeCapacity(*_, item: T) {
        _.buf[_.len] = item;
        _.len += 1;
        _.items = _.buf[0.._.len];
    }

    pub fn pop(*_): T? {
        if (_.len == 0) return null;
        _.len -= 1;
        _.items = _.buf[0.._.len];
        return _.buf[_.len];
    }

    pub fn get(idx: usize): T? {
        if (idx >= _.len) return null;
        return _.buf[idx];
    }

    pub fn atMut(*_, idx: usize): (*T)? {
        if (idx >= _.len) return null;
        return &_.buf[idx];
    }

    pub fn swapRemove(*_, idx: usize): T? {
        if (idx >= _.len) return null;
        const removed = _.buf[idx];
        const last = _.len - 1;
        if (idx != last) {
            _.buf[idx] = _.buf[last];
        }
        _.len = last;
        _.items = _.buf[0.._.len];
        return removed;
    }

    pub fn orderedRemove(*_, idx: usize): T? {
        if (idx >= _.len) return null;
        const removed = _.buf[idx];
        let i: usize = idx;
        while (i + 1 < _.len) : (i += 1) {
            _.buf[i] = _.buf[i + 1];
        }
        _.len -= 1;
        _.items = _.buf[0.._.len];
        return removed;
    }

    pub fn insert(*_, idx: usize, item: T): RaiiColError!void {
        if (idx > _.len) return RaiiColError.IndexOutOfBounds;
        _.reserve(1)?;
        let i: usize = _.len;
        while (i > idx) {
            _.buf[i] = _.buf[i - 1];
            i -= 1;
        }
        _.buf[idx] = item;
        _.len += 1;
        _.items = _.buf[0.._.len];
    }

    pub fn clear(*_) {
        _.len = 0;
        _.items = _.buf[0..0];
    }

    pub fn clearRetainingCapacity(*_) {
        _.len = 0;
        _.items = _.buf[0..0];
    }

    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.len) {
            _.len = new_len;
            _.items = _.buf[0.._.len];
        }
    }

    /// Transfers an exact-length owned slice to the caller and resets `self` to empty.
    pub fn toOwnedSlice(*_): RaiiColError![]T {
        if (_.len == 0) {
            if (_.buf.len > 0) {
                unsafe {
                    _.alloc.free(_.buf);
                }
                _.buf = _.buf[0..0];
            }
            _.items = _.buf[0..0];
            return unsafe { _.alloc.alloc(T, 0) } catch return RaiiColError.OutOfMemory;
        }
        const out = unsafe { _.alloc.alloc(T, _.len) } catch return RaiiColError.OutOfMemory;
        @memcpy(out[0.._.len], _.buf[0.._.len]);
        if (_.buf.len > 0) {
            unsafe {
                _.alloc.free(_.buf);
            }
            _.buf = _.buf[0..0];
        }
        _.len = 0;
        _.items = _.buf[0..0];
        return out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.buf.len > 0) {
            unsafe {
                _.alloc.free(_.buf);
            }
            _.buf = _.buf[0..0];
        }
        _.len = 0;
        _.items = _.buf[0..0];
    }
}

/// Allocator-injectable RAII string-keyed hash map with owned key copies and automatic `~init()`.
/// Replaces `std.StringHashMapUnmanaged(V)` in Safe CP with 0 leaks under `FailingAllocator`.
pub struct ManagedStringMap<V> {
    pub alloc: std.mem.Allocator,
    states: []u8 = &.{},
    keys: [][]u8 = &.{},
    vals: []V = &.{},
    len: usize = 0,
    used: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): ManagedStringMap<V> {
        return ManagedStringMap<V>{
            alloc: alloc,
            states: &.{},
            keys: &.{},
            vals: &.{},
            len: 0,
            used: 0,
        };
    }

    pub fn count(): usize {
        return _.len;
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn capacity(): usize {
        return _.states.len;
    }

    fn findSlot(key: []const u8): usize? {
        if (_.states.len == 0) return null;
        const mask = _.states.len - 1;
        let idx = (fnv1aBytes(key) as usize) & mask;
        let probes: usize = 0;
        while (probes < _.states.len) : (probes += 1) {
            const st = _.states[idx];
            if (st == SLOT_EMPTY) return null;
            if (st == SLOT_OCCUPIED && std.mem.eql(u8, _.keys[idx], key)) {
                return idx;
            }
            idx = (idx + 1) & mask;
        }
        return null;
    }

    fn grow(*_, min_cap: usize): RaiiColError!void {
        let new_cap: usize = if (_.states.len == 0) 16 else _.states.len * 2;
        while (new_cap < min_cap) {
            new_cap = std.math.mul(usize, new_cap, 2) catch return RaiiColError.OutOfMemory;
        }

        let new_states = unsafe { _.alloc.alloc(u8, new_cap) } catch return RaiiColError.OutOfMemory;
        errdefer {
            unsafe {
                _.alloc.free(new_states);
            }
        }
        let new_keys = unsafe { _.alloc.alloc([]u8, new_cap) } catch return RaiiColError.OutOfMemory;
        errdefer {
            unsafe {
                _.alloc.free(new_keys);
            }
        }
        let new_vals = unsafe { _.alloc.alloc(V, new_cap) } catch return RaiiColError.OutOfMemory;

        @memset(new_states, SLOT_EMPTY);
        const mask = new_cap - 1;

        let i: usize = 0;
        while (i < _.states.len) : (i += 1) {
            if (_.states[i] == SLOT_OCCUPIED) {
                let dst = (fnv1aBytes(_.keys[i]) as usize) & mask;
                while (new_states[dst] == SLOT_OCCUPIED) {
                    dst = (dst + 1) & mask;
                }
                new_states[dst] = SLOT_OCCUPIED;
                new_keys[dst] = _.keys[i];
                new_vals[dst] = _.vals[i];
            }
        }

        if (_.states.len > 0) {
            unsafe {
                _.alloc.free(_.states);
                _.alloc.free(_.keys);
                _.alloc.free(_.vals);
            }
        }
        _.states = new_states;
        _.keys = new_keys;
        _.vals = new_vals;
        _.used = _.len;
    }

    pub fn contains(key: []const u8): bool {
        return _.findSlot(key) != null;
    }

    pub fn get(key: []const u8): V? {
        if (idx := _.findSlot(key)) {
            return _.vals[idx];
        }
        return null;
    }

    pub fn getPtr(*_, key: []const u8): (*V)? {
        if (idx := _.findSlot(key)) {
            return &_.vals[idx];
        }
        return null;
    }

    pub fn put(*_, key: []const u8, val: V): RaiiColError!void {
        if (_.states.len == 0 || (_.used + 1) * 10 >= _.states.len * 7) {
            _.grow(if (_.states.len == 0) 16 else _.states.len * 2)?;
        }
        const mask = _.states.len - 1;
        let idx = (fnv1aBytes(key) as usize) & mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.states.len) : (probes += 1) {
            const st = _.states[idx];
            if (st == SLOT_EMPTY) {
                const target = first_tombstone orelse idx;
                const key_copy = unsafe { _.alloc.dupe(u8, key) } catch return RaiiColError.OutOfMemory;
                if (_.states[target] == SLOT_EMPTY) {
                    _.used += 1;
                }
                _.states[target] = SLOT_OCCUPIED;
                _.keys[target] = key_copy;
                _.vals[target] = val;
                _.len += 1;
                return;
            }
            if (st == SLOT_OCCUPIED && std.mem.eql(u8, _.keys[idx], key)) {
                _.vals[idx] = val;
                return;
            }
            if (st == SLOT_TOMBSTONE && first_tombstone == null) {
                first_tombstone = idx;
            }
            idx = (idx + 1) & mask;
        }
        return RaiiColError.OutOfMemory;
    }

    pub fn fetchRemove(*_, key: []const u8): V? {
        if (idx := _.findSlot(key)) {
            const val = _.vals[idx];
            unsafe {
                _.alloc.free(_.keys[idx]);
            }
            _.states[idx] = SLOT_TOMBSTONE;
            _.len -= 1;
            return val;
        }
        return null;
    }

    pub fn remove(*_, key: []const u8): bool {
        return _.fetchRemove(key) != null;
    }

    pub fn clearRetainingCapacity(*_) {
        let i: usize = 0;
        while (i < _.states.len) : (i += 1) {
            if (_.states[i] == SLOT_OCCUPIED) {
                unsafe {
                    _.alloc.free(_.keys[i]);
                }
            }
            _.states[i] = SLOT_EMPTY;
        }
        _.len = 0;
        _.used = 0;
    }

    pub fn slotCount(): usize {
        return _.states.len;
    }

    pub fn isOccupied(slot: usize): bool {
        return slot < _.states.len && _.states[slot] == SLOT_OCCUPIED;
    }

    pub fn keyAt(slot: usize): []const u8 {
        return _.keys[slot];
    }

    pub fn valueAt(slot: usize): V {
        return _.vals[slot];
    }

    pub fn valuePtrAt(*_, slot: usize): *V {
        return &_.vals[slot];
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.states.len > 0) {
            let i: usize = 0;
            while (i < _.states.len) : (i += 1) {
                if (_.states[i] == SLOT_OCCUPIED) {
                    unsafe {
                        _.alloc.free(_.keys[i]);
                    }
                }
            }
            unsafe {
                _.alloc.free(_.states);
                _.alloc.free(_.keys);
                _.alloc.free(_.vals);
            }
            _.states = _.states[0..0];
            _.keys = _.keys[0..0];
            _.vals = _.vals[0..0];
        }
        _.len = 0;
        _.used = 0;
    }
}

/// Allocator-injectable RAII value-keyed hash map with automatic `~init()`.
/// Replaces `std.AutoHashMapUnmanaged(K, V)` in Safe CP with 0 leaks under `FailingAllocator`.
pub struct ManagedAutoMap<K, V> {
    pub alloc: std.mem.Allocator,
    states: []u8 = &.{},
    keys: []K = &.{},
    vals: []V = &.{},
    len: usize = 0,
    used: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): ManagedAutoMap<K, V> {
        return ManagedAutoMap<K, V>{
            alloc: alloc,
            states: &.{},
            keys: &.{},
            vals: &.{},
            len: 0,
            used: 0,
        };
    }

    pub fn count(): usize {
        return _.len;
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn capacity(): usize {
        return _.states.len;
    }

    static fn hashKey(key: K): u64 {
        return fnv1aBytes(std.mem.asBytes(&key));
    }

    static fn keysEqual(a: K, b: K): bool {
        return std.mem.eql(u8, std.mem.asBytes(&a), std.mem.asBytes(&b));
    }

    fn findSlot(key: K): usize? {
        if (_.states.len == 0) return null;
        const mask = _.states.len - 1;
        let idx = (ManagedAutoMap<K, V>.hashKey(key) as usize) & mask;
        let probes: usize = 0;
        while (probes < _.states.len) : (probes += 1) {
            const st = _.states[idx];
            if (st == SLOT_EMPTY) return null;
            if (st == SLOT_OCCUPIED && ManagedAutoMap<K, V>.keysEqual(_.keys[idx], key)) {
                return idx;
            }
            idx = (idx + 1) & mask;
        }
        return null;
    }

    fn grow(*_, min_cap: usize): RaiiColError!void {
        let new_cap: usize = if (_.states.len == 0) 16 else _.states.len * 2;
        while (new_cap < min_cap) {
            new_cap = std.math.mul(usize, new_cap, 2) catch return RaiiColError.OutOfMemory;
        }

        let new_states = unsafe { _.alloc.alloc(u8, new_cap) } catch return RaiiColError.OutOfMemory;
        errdefer {
            unsafe {
                _.alloc.free(new_states);
            }
        }
        let new_keys = unsafe { _.alloc.alloc(K, new_cap) } catch return RaiiColError.OutOfMemory;
        errdefer {
            unsafe {
                _.alloc.free(new_keys);
            }
        }
        let new_vals = unsafe { _.alloc.alloc(V, new_cap) } catch return RaiiColError.OutOfMemory;

        @memset(new_states, SLOT_EMPTY);
        const mask = new_cap - 1;

        let i: usize = 0;
        while (i < _.states.len) : (i += 1) {
            if (_.states[i] == SLOT_OCCUPIED) {
                let dst = (ManagedAutoMap<K, V>.hashKey(_.keys[i]) as usize) & mask;
                while (new_states[dst] == SLOT_OCCUPIED) {
                    dst = (dst + 1) & mask;
                }
                new_states[dst] = SLOT_OCCUPIED;
                new_keys[dst] = _.keys[i];
                new_vals[dst] = _.vals[i];
            }
        }

        if (_.states.len > 0) {
            unsafe {
                _.alloc.free(_.states);
                _.alloc.free(_.keys);
                _.alloc.free(_.vals);
            }
        }
        _.states = new_states;
        _.keys = new_keys;
        _.vals = new_vals;
        _.used = _.len;
    }

    pub fn contains(key: K): bool {
        return _.findSlot(key) != null;
    }

    pub fn get(key: K): V? {
        if (idx := _.findSlot(key)) {
            return _.vals[idx];
        }
        return null;
    }

    pub fn getPtr(*_, key: K): (*V)? {
        if (idx := _.findSlot(key)) {
            return &_.vals[idx];
        }
        return null;
    }

    pub fn put(*_, key: K, val: V): RaiiColError!void {
        if (_.states.len == 0 || (_.used + 1) * 10 >= _.states.len * 7) {
            _.grow(if (_.states.len == 0) 16 else _.states.len * 2)?;
        }
        const mask = _.states.len - 1;
        let idx = (ManagedAutoMap<K, V>.hashKey(key) as usize) & mask;
        let first_tombstone: usize? = null;
        let probes: usize = 0;
        while (probes < _.states.len) : (probes += 1) {
            const st = _.states[idx];
            if (st == SLOT_EMPTY) {
                const target = first_tombstone orelse idx;
                if (_.states[target] == SLOT_EMPTY) {
                    _.used += 1;
                }
                _.states[target] = SLOT_OCCUPIED;
                _.keys[target] = key;
                _.vals[target] = val;
                _.len += 1;
                return;
            }
            if (st == SLOT_OCCUPIED && ManagedAutoMap<K, V>.keysEqual(_.keys[idx], key)) {
                _.vals[idx] = val;
                return;
            }
            if (st == SLOT_TOMBSTONE && first_tombstone == null) {
                first_tombstone = idx;
            }
            idx = (idx + 1) & mask;
        }
        return RaiiColError.OutOfMemory;
    }

    pub fn fetchRemove(*_, key: K): V? {
        if (idx := _.findSlot(key)) {
            const val = _.vals[idx];
            _.states[idx] = SLOT_TOMBSTONE;
            _.len -= 1;
            return val;
        }
        return null;
    }

    pub fn remove(*_, key: K): bool {
        return _.fetchRemove(key) != null;
    }

    pub fn clearRetainingCapacity(*_) {
        @memset(_.states, SLOT_EMPTY);
        _.len = 0;
        _.used = 0;
    }

    pub fn slotCount(): usize {
        return _.states.len;
    }

    pub fn isOccupied(slot: usize): bool {
        return slot < _.states.len && _.states[slot] == SLOT_OCCUPIED;
    }

    pub fn keyAt(slot: usize): K {
        return _.keys[slot];
    }

    pub fn valueAt(slot: usize): V {
        return _.vals[slot];
    }

    pub fn valuePtrAt(*_, slot: usize): *V {
        return &_.vals[slot];
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.states.len > 0) {
            unsafe {
                _.alloc.free(_.states);
                _.alloc.free(_.keys);
                _.alloc.free(_.vals);
            }
            _.states = _.states[0..0];
            _.keys = _.keys[0..0];
            _.vals = _.vals[0..0];
        }
        _.len = 0;
        _.used = 0;
    }
}
