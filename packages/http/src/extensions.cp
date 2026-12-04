// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::extensions — Protocol extension type map (`Extensions`, `IdHasher`, `AnyClone`)
// 1:1 parity port of crates.io `http` v1.5.0 `src/extensions.rs`.

const FEATURE_STD: bool = true;

/// Maximum number of typed extension entries stored in an `Extensions` map.
pub const EXTENSIONS_MAX_ENTRIES: usize = 32;

/// Maximum inline payload size per extension entry in bytes.
pub const EXTENSION_MAX_BYTES: usize = 64;

/// Identity hasher for `TypeId` keys (mirrors `IdHasher` in `src/extensions.rs`).
///
/// With `TypeId`s as keys, there is no need to re-hash them because they are
/// already compiler-derived 64-bit hashes.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IdHasher {
    /// Stored 64-bit type identifier hash.
    pub state: u64,

    /// Construct a zero-initialized `IdHasher`.
    pub static fn default(): IdHasher {
        return IdHasher { state: 0 as u64 };
    }

    /// Record a `u64` type id hash directly.
    pub fn writeU64(*_, id: u64) {
        _.state = id;
    }

    /// Return the stored hash value.
    pub fn finish(): u64 {
        return _.state;
    }
}

/// Trait mirroring Rust `AnyClone` in `src/extensions.rs`.
pub trait AnyClone {
    /// Return the stable 64-bit type identifier for this extension value.
    fn extensionTypeId(): u64;
    /// Return the human-readable type name (used in `Debug` formatting).
    fn extensionTypeName(): string;
}

/// A typed, cloneable extension value stored inside `Extensions`.
///
/// Supports arbitrary user-defined scalar, integer, string, or raw byte payloads
/// keyed by a 64-bit `type_id` (derived via `typeIdOfName`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct ExtensionEntry {
    /// Whether this slot is currently occupied.
    pub occupied: bool,
    /// 64-bit type identifier key.
    pub type_id: u64,
    /// Human-readable type name for `Debug` formatting.
    pub type_name: string,
    /// Inline byte payload.
    pub payload: [64]u8,
    /// Valid payload length in bytes.
    pub payload_len: u16,
    /// Optional numeric tag / value for fast scalar storage.
    pub scalar: u64,

    /// Construct an empty, unoccupied extension slot.
    pub static fn empty(): ExtensionEntry {
        return ExtensionEntry {
            occupied: false,
            type_id: 0 as u64,
            type_name: "",
            payload: [0 as u8; 64],
            payload_len: 0 as u16,
            scalar: 0 as u64,
        };
    }

    /// Construct an occupied extension slot carrying a byte payload.
    pub static fn fromBytes(type_id: u64, type_name: string, bytes: []const u8): ExtensionEntry {
        let buf: [64]u8 = [0 as u8; 64];
        const n = if (bytes.len < EXTENSION_MAX_BYTES) bytes.len else EXTENSION_MAX_BYTES;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            buf[i] = bytes[i];
        }
        return ExtensionEntry {
            occupied: true,
            type_id: type_id,
            type_name: type_name,
            payload: buf,
            payload_len: n as u16,
            scalar: 0 as u64,
        };
    }

    /// Construct an occupied extension slot carrying a `u64` scalar value.
    pub static fn fromScalar(type_id: u64, type_name: string, val: u64): ExtensionEntry {
        return ExtensionEntry {
            occupied: true,
            type_id: type_id,
            type_name: type_name,
            payload: [0 as u8; 64],
            payload_len: 0 as u16,
            scalar: val,
        };
    }

    /// Return the valid byte slice of this entry's payload.
    pub fn asBytes(): []const u8 {
        return _.payload[0..(_.payload_len as usize)];
    }

    /// Return the valid string slice of this entry's payload.
    pub fn asStr(): string {
        return _.payload[0..(_.payload_len as usize)];
    }
}

impl AnyClone for ExtensionEntry {
    fn extensionTypeId(): u64 {
        return _.type_id;
    }

    fn extensionTypeName(): string {
        return _.type_name;
    }
}

/// Compute a deterministic 64-bit `TypeId` hash from a canonical type name string.
pub fn typeIdOfName(name: string): u64 {
    let h: u64 = 14695981039346656037 as u64;
    let i: usize = 0;
    while (i < name.len) : (i += 1) {
        h = (h ^ (name[i] as u64)) *% (1099511628211 as u64);
    }
    return h;
}

/// A type map of protocol extensions.
///
/// `Extensions` can be used by `Request` and `Response` to store
/// extra data derived from the underlying protocol.
@[Clone, Debug]
pub struct Extensions {
    /// Fixed-capacity open-indexed table of extension entries.
    pub entries: [32]ExtensionEntry,
    /// Number of occupied entries currently stored.
    pub count: usize,

    /// Create an empty `Extensions`.
    pub static fn new(): Extensions {
        return Extensions {
            entries: [ExtensionEntry.empty(); 32],
            count: 0,
        };
    }

    /// Create an empty `Extensions` (parity with `Default`).
    pub static fn default(): Extensions {
        return Extensions.new();
    }

    /// Insert an `ExtensionEntry` into this `Extensions`.
    ///
    /// If an extension with the same `type_id` already existed, it will be
    /// returned and replaced with the new one.
    pub fn insertEntry(*_, entry: ExtensionEntry): ExtensionEntry? {
        let free_slot: usize = EXTENSIONS_MAX_ENTRIES;
        let i: usize = 0;
        while (i < EXTENSIONS_MAX_ENTRIES) : (i += 1) {
            if (_.entries[i].occupied) {
                if (_.entries[i].type_id == entry.type_id) {
                    const prev = _.entries[i];
                    _.entries[i] = entry;
                    return prev;
                }
            } else if (free_slot == EXTENSIONS_MAX_ENTRIES) {
                free_slot = i;
            }
        }
        if (free_slot < EXTENSIONS_MAX_ENTRIES) {
            _.entries[free_slot] = entry;
            _.count += 1;
        }
        return null;
    }

    /// Insert a typed scalar value keyed by `type_id` and `type_name`.
    pub fn insertScalar(*_, type_id: u64, type_name: string, val: u64): u64? {
        const entry = ExtensionEntry.fromScalar(type_id, type_name, val);
        if (prev := _.insertEntry(entry)) {
            return prev.scalar;
        }
        return null;
    }

    /// Insert a typed byte slice keyed by `type_id` and `type_name`.
    pub fn insertBytes(*_, type_id: u64, type_name: string, data: []const u8): ExtensionEntry? {
        const entry = ExtensionEntry.fromBytes(type_id, type_name, data);
        return _.insertEntry(entry);
    }

    /// Insert a typed string value keyed by `type_name`.
    pub fn insertStr(*_, type_name: string, value: string): ExtensionEntry? {
        const tid = typeIdOfName(type_name);
        return _.insertBytes(tid, type_name, value);
    }

    /// Get a copy of an extension entry previously inserted with `type_id`.
    pub fn getEntry(type_id: u64): ExtensionEntry? {
        let i: usize = 0;
        while (i < EXTENSIONS_MAX_ENTRIES) : (i += 1) {
            if (_.entries[i].occupied && _.entries[i].type_id == type_id) {
                return _.entries[i];
            }
        }
        return null;
    }

    /// Get a scalar value previously inserted with `type_id`.
    pub fn getScalar(type_id: u64): u64? {
        if (e := _.getEntry(type_id)) {
            return e.scalar;
        }
        return null;
    }

    /// Get the index of an extension entry by `type_id` for in-place mutation.
    pub fn findIndex(type_id: u64): usize? {
        let i: usize = 0;
        while (i < EXTENSIONS_MAX_ENTRIES) : (i += 1) {
            if (_.entries[i].occupied && _.entries[i].type_id == type_id) {
                return i;
            }
        }
        return null;
    }

    /// Get a scalar value by `type_id`, inserting `default_val` if absent
    /// (mirrors `Extensions::get_or_insert`).
    pub fn getOrInsertScalar(*_, type_id: u64, type_name: string, default_val: u64): u64 {
        if (idx := _.findIndex(type_id)) {
            return _.entries[idx].scalar;
        }
        * = _.insertScalar(type_id, type_name, default_val);
        return default_val;
    }

    /// Get a scalar value by `type_id`, inserting `0` if absent
    /// (mirrors `Extensions::get_or_insert_default`).
    pub fn getOrInsertDefaultScalar(*_, type_id: u64, type_name: string): u64 {
        return _.getOrInsertScalar(type_id, type_name, 0 as u64);
    }

    /// Check whether an extension with `type_id` is currently stored.
    pub fn contains(type_id: u64): bool {
        if (_ := _.findIndex(type_id)) {
            return true;
        }
        return false;
    }

    /// Remove an extension entry by `type_id`, returning it if present.
    pub fn removeEntry(*_, type_id: u64): ExtensionEntry? {
        let i: usize = 0;
        while (i < EXTENSIONS_MAX_ENTRIES) : (i += 1) {
            if (_.entries[i].occupied && _.entries[i].type_id == type_id) {
                const prev = _.entries[i];
                _.entries[i] = ExtensionEntry.empty();
                if (_.count > 0) {
                    _.count -= 1;
                }
                return prev;
            }
        }
        return null;
    }

    /// Remove a scalar extension by `type_id`, returning its previous value.
    pub fn removeScalar(*_, type_id: u64): u64? {
        if (prev := _.removeEntry(type_id)) {
            return prev.scalar;
        }
        return null;
    }

    /// Clear the `Extensions` of all inserted extensions.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < EXTENSIONS_MAX_ENTRIES) : (i += 1) {
            _.entries[i] = ExtensionEntry.empty();
        }
        _.count = 0;
    }

    /// Check whether the extension set is empty or not.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Get the number of extensions available.
    pub fn len(): usize {
        return _.count;
    }

    /// Extends `self` with another `Extensions`.
    ///
    /// If an instance of a specific type exists in both, the one in `self`
    /// is overwritten with the one from `other`.
    pub fn extend(*_, other: Extensions) {
        let i: usize = 0;
        while (i < EXTENSIONS_MAX_ENTRIES) : (i += 1) {
            if (other.entries[i].occupied) {
                * = _.insertEntry(other.entries[i]);
            }
        }
    }

    /// Format the set of stored type names as `"{T1, T2}"` into `out`
    /// (mirrors `fmt::Debug for Extensions`).
    @cfg(FEATURE_STD)
    pub fn debugFmt(out: []u8): usize {
        let pos: usize = 0;
        if (pos < out.len) {
            out[pos] = 123 as u8; // '{'
            pos += 1;
        }
        let first: bool = true;
        let i: usize = 0;
        while (i < EXTENSIONS_MAX_ENTRIES) : (i += 1) {
            if (_.entries[i].occupied) {
                if (!first) {
                    if (pos < out.len) { out[pos] = 44 as u8; pos += 1; } // ','
                    if (pos < out.len) { out[pos] = 32 as u8; pos += 1; } // ' '
                }
                first = false;
                const name = _.entries[i].type_name;
                let j: usize = 0;
                while (j < name.len && pos < out.len) : (j += 1) {
                    out[pos] = name[j];
                    pos += 1;
                }
            }
        }
        if (pos < out.len) {
            out[pos] = 125 as u8; // '}'
            pos += 1;
        }
        return pos;
    }
}
