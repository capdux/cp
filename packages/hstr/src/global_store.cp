// Global atom store (mirroring hstr/src/global_store.rs and thread-local GLOBAL_DATA in dynamic.rs).
const std = @import("std");
import { AtomStore } from "./store.cp";
import { Atom } from "./atom.cp";
import { Wtf8Atom } from "./wtf8_atom.cp";
import { Wtf8 } from "./wtf8.cp";

let global_store_opt: AtomStore? = null;
let global_alloc_backing: std.mem.Allocator = std.heap.page_allocator;

/// Configure the allocator used by the global atom store before first use.
/// Returns `false` if the global store has already been initialized.
pub fn initGlobalAtomStore(alloc: std.mem.Allocator): bool {
    if (global_store_opt != null) return false;
    global_alloc_backing = alloc;
    global_store_opt = AtomStore.init(alloc) catch return false;
    return true;
}

/// Ensures the global atom store is initialized and returns a mutable pointer to it.
pub fn getGlobalAtomStore(): !*AtomStore {
    if (global_store_opt == null) {
        global_store_opt = try AtomStore.init(global_alloc_backing);
    }
    return &global_store_opt.?;
}

/// Interns a UTF-8 string in the global atom store.
pub fn globalAtom(text: []const u8): !Atom {
    const store = try getGlobalAtomStore();
    return Atom.newIn(store, text);
}

/// Interns a WTF-8 slice in the global atom store.
pub fn globalWtf8Atom(w: Wtf8): !Wtf8Atom {
    const store = try getGlobalAtomStore();
    return Wtf8Atom.fromWtf8In(store, w);
}

/// Interns raw WTF-8 bytes in the global atom store (validating WTF-8).
pub fn globalWtf8AtomFromBytes(bytes: []const u8): !Wtf8Atom {
    const store = try getGlobalAtomStore();
    return Wtf8Atom.fromBytesIn(store, bytes);
}

/// Cleans up atoms in the global store that are no longer referenced anywhere else.
/// Returns the number of reclaimed entries.
pub fn globalAtomStoreGc(): !usize {
    if (global_store_opt == null) return 0;
    return global_store_opt.?.gc();
}

/// Removes every entry from the global store and releases the backing table.
/// Live atoms keep their own ref-counted `AtomEntry` and remain valid.
pub fn dropGlobalAtomStore() {
    if (global_store_opt != null) {
        global_store_opt.?.deinit();
        global_store_opt = null;
    }
}

/// Returns the number of dynamic entries currently interned in the global store.
pub fn globalAtomStoreLen(): usize {
    if (global_store_opt == null) return 0;
    return global_store_opt.?.len();
}

/// Returns true if `text` is currently interned in the global store.
pub fn globalAtomStoreContains(text: []const u8): bool {
    if (global_store_opt == null) return false;
    return global_store_opt.?.contains(text);
}

/// Statistics snapshot for an `AtomStore` (useful for telemetry and GC tuning).
pub struct StoreStats {
    pub entry_count: usize,
    pub slot_capacity: usize,
    pub load_factor_pct: u32,
}

/// Computes occupancy and load-factor statistics for `store`.
pub fn storeStats(store: *const AtomStore): StoreStats {
    const cap = store.capacity();
    const cnt = store.len();
    const pct: u32 = if (cap == 0) 0 else @intCast((cnt * 100) / cap);
    return StoreStats {
        entry_count: cnt,
        slot_capacity: cap,
        load_factor_pct: pct,
    };
}
