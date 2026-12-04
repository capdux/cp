// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// gRPC MetadataMap multi-value header container, Entry API, Iterators,
// and IntoMetadataKey / AsMetadataKey / AsEncodingAgnosticMetadataKey traits.

import {
    Ascii,
    Binary,
    InvalidMetadataKey,
    MetadataKey,
    bytesEqual,
    bytesEqualIgnoreAsciiCase,
    isBinaryKey,
} from "./metadata_encoding.cp";
import {
    AsciiMetadataValue,
    BinaryMetadataValue,
    MetadataValue,
} from "./metadata_value.cp";

const FEATURE_TRANSPORT: bool = true;
const FEATURE_SERVER: bool = true;
const FEATURE_CHANNEL: bool = true;
const FEATURE_CODEGEN: bool = true;

/// Maximum number of metadata entries stored in a single `MetadataMap`.
pub const MAX_METADATA_ENTRIES: usize = 64;

/// Sealed helper trait for converting a type into a `MetadataKey`.
pub trait IntoMetadataKeySealed {
    /// Converts this key representation into a validated `MetadataKey`.
    fn intoMetadataKey(): MetadataKey?;
}

/// A marker trait used to identify values that can be used as insert keys to a `MetadataMap`.
pub trait IntoMetadataKey {
    /// Converts into an ASCII or Binary `MetadataKey`.
    fn toMetadataKey(): MetadataKey?;
}

/// Sealed helper trait for borrowing a type as a `MetadataKey`.
pub trait AsMetadataKeySealed {
    /// Returns the raw key string representation.
    fn asKeyStr(): string;
}

/// A marker trait used to identify values that can be used as search keys to a `MetadataMap`.
pub trait AsMetadataKey {
    /// Returns the key string used for lookup.
    fn lookupKeyStr(): string;
}

/// Sealed helper trait for encoding-agnostic key lookup.
pub trait AsEncodingAgnosticMetadataKeySealed {
    /// Returns the encoding-agnostic key string.
    fn agnosticKeyStr(): string;
}

/// A marker trait used to identify values that can be used as encoding-agnostic search keys
/// (e.g. `containsKey`).
pub trait AsEncodingAgnosticMetadataKey {
    /// Returns the key string without restricting ASCII vs Binary encoding.
    fn asAgnosticStr(): string;
}

impl IntoMetadataKeySealed for MetadataKey {
    fn intoMetadataKey(): MetadataKey? {
        return _;
    }
}

impl IntoMetadataKey for MetadataKey {
    fn toMetadataKey(): MetadataKey? {
        return _;
    }
}

impl AsMetadataKeySealed for MetadataKey {
    fn asKeyStr(): string {
        return _.asStr();
    }
}

impl AsMetadataKey for MetadataKey {
    fn lookupKeyStr(): string {
        return _.asStr();
    }
}

impl AsEncodingAgnosticMetadataKeySealed for MetadataKey {
    fn agnosticKeyStr(): string {
        return _.asStr();
    }
}

impl AsEncodingAgnosticMetadataKey for MetadataKey {
    fn asAgnosticStr(): string {
        return _.asStr();
    }
}

/// Internal storage slot for a single `(MetadataKey, MetadataValue)` entry in `MetadataMap`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct MetadataEntrySlot {
    /// Whether this slot is currently occupied.
    pub occupied: bool,
    /// The normalized metadata key.
    pub key: MetadataKey,
    /// The associated metadata value.
    pub value: MetadataValue,

    /// Creates an empty unoccupied slot.
    pub static fn empty(): MetadataEntrySlot {
        const empty_kbuf: [256]u8 = [0; 256];
        const empty_vbuf: [1024]u8 = [0; 1024];
        return MetadataEntrySlot {
            occupied: false,
            key: MetadataKey { buf: empty_kbuf, len: 0, is_binary: false },
            value: MetadataValue { buf: empty_vbuf, len: 0, is_binary: false, sensitive: false },
        };
    }
}

/// Reference to a key in a `MetadataMap` (either ASCII or Binary `*-bin`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub enum KeyRef {
    Ascii(MetadataKey),
    Binary(MetadataKey),
}

/// Reference to a value in a `MetadataMap` (either ASCII or Binary `*-bin`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub enum ValueRef {
    Ascii(MetadataValue),
    Binary(MetadataValue),
}

/// A paired metadata key and value.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct MetadataPair {
    pub key: MetadataKey,
    pub value: MetadataValue,
}

/// Reference to a key and associated value in a `MetadataMap`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub enum KeyAndValueRef {
    Ascii(MetadataPair),
    Binary(MetadataPair),
}

/// Status of an entry lookup in `MetadataMap.entry()`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub enum EntryKind {
    Occupied,
    Vacant,
}

/// A view into a single entry in a `MetadataMap`, which may either be vacant or occupied.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct MetadataMapEntry {
    /// Whether the entry is occupied or vacant.
    pub kind: EntryKind,
    /// The normalized key for this entry.
    pub key: MetadataKey,
    /// Index of the first matching slot if occupied, or `MAX_METADATA_ENTRIES` if vacant.
    pub first_index: usize,

    /// Returns true if this entry is occupied.
    pub fn isOccupied(): bool {
        return _.kind == EntryKind.Occupied;
    }

    /// Returns true if this entry is vacant.
    pub fn isVacant(): bool {
        return _.kind == EntryKind.Vacant;
    }

    /// Returns the key associated with this entry.
    pub fn entryKey(): MetadataKey {
        return _.key;
    }
}

/// Returns true if `key` is a reserved gRPC or HTTP/2 pseudo/transport header that must be
/// sanitized before copying user metadata into HTTP responses.
pub fn isReservedGrpcHeader(key: string): bool {
    if (key.len > 0 && key[0] == 58) {
        return true; // HTTP/2 pseudo-header (:method, :path, :scheme, :authority, :status)
    }
    if (bytesEqualIgnoreAsciiCase(key, "grpc-status")) {
        return true;
    }
    if (bytesEqualIgnoreAsciiCase(key, "grpc-message")) {
        return true;
    }
    if (bytesEqualIgnoreAsciiCase(key, "grpc-status-details-bin")) {
        return true;
    }
    if (bytesEqualIgnoreAsciiCase(key, "content-type")) {
        return true;
    }
    if (bytesEqualIgnoreAsciiCase(key, "te")) {
        return true;
    }
    return false;
}

/// A set of gRPC custom metadata entries (multi-map of normalized HTTP/2 header names
/// to one or more ASCII or Base64-encoded Binary values).
///
/// Mirrors `tonic::metadata::MetadataMap`.
@[Clone, Debug]
pub struct MetadataMap {
    /// Fixed-capacity inline entry table (zero-allocation by default).
    pub slots: [64]MetadataEntrySlot,
    /// Total number of stored values (including duplicates for the same key).
    pub count: usize,

    /// Creates an empty `MetadataMap`.
    pub static fn new(): MetadataMap {
        let slots: [64]MetadataEntrySlot = [MetadataEntrySlot.empty(); 64];
        return MetadataMap {
            slots: slots,
            count: 0,
        };
    }

    /// Creates an empty `MetadataMap` with the specified initial capacity hint.
    pub static fn withCapacity(cap: usize): MetadataMap {
        * = cap;
        return MetadataMap.new();
    }

    /// Returns the total number of metadata values stored in the map.
    /// This number represents the total number of **values** stored in the map,
    /// which may be greater than or equal to `keysLen()`.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns the number of unique keys stored in the map.
    pub fn keysLen(): usize {
        let unique: usize = 0;
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied) {
                let seen = false;
                let j: usize = 0;
                while (j < i) {
                    if (_.slots[j].occupied && _.slots[j].key.eqKey(_.slots[i].key)) {
                        seen = true;
                        break;
                    }
                    j += 1;
                }
                if (!seen) {
                    unique += 1;
                }
            }
            i += 1;
        }
        return unique;
    }

    /// Returns true if the map contains no elements.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Returns the maximum inline capacity of this map.
    pub fn capacity(): usize {
        return MAX_METADATA_ENTRIES;
    }

    /// Clears the map, removing all key-value pairs.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            _.slots[i].occupied = false;
            i += 1;
        }
        _.count = 0;
    }

    /// Reserves capacity for at least `additional` more elements (no-op for fixed inline storage).
    pub fn reserve(*_, additional: usize) {
        * = additional;
    }

    /// Returns true if the map contains a value for the specified key (ASCII or Binary).
    pub fn containsKey(key: string): bool {
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied && _.slots[i].key.eqStr(key)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Returns the first ASCII `MetadataValue` associated with `key`, or `null` if absent.
    pub fn get(key: string): AsciiMetadataValue? {
        if (isBinaryKey(key)) {
            return null;
        }
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied && !_.slots[i].key.is_binary && _.slots[i].key.eqStr(key)) {
                return _.slots[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Returns the first Binary `MetadataValue` associated with `key` (must end with `-bin`),
    /// or `null` if absent.
    pub fn getBin(key: string): BinaryMetadataValue? {
        if (!isBinaryKey(key)) {
            return null;
        }
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied && _.slots[i].key.is_binary && _.slots[i].key.eqStr(key)) {
                return _.slots[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Returns the first `MetadataValue` associated with `key` regardless of ASCII/Binary encoding.
    pub fn getAny(key: string): MetadataValue? {
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied && _.slots[i].key.eqStr(key)) {
                return _.slots[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Returns a pointer to the first mutable ASCII `MetadataValue` for `key`, or `null`.
    pub fn getMut(*_, key: string): (*MetadataValue)? {
        if (isBinaryKey(key)) {
            return null;
        }
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied && !_.slots[i].key.is_binary && _.slots[i].key.eqStr(key)) {
                return &_.slots[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Returns a pointer to the first mutable Binary `MetadataValue` for `key`, or `null`.
    pub fn getBinMut(*_, key: string): (*MetadataValue)? {
        if (!isBinaryKey(key)) {
            return null;
        }
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied && _.slots[i].key.is_binary && _.slots[i].key.eqStr(key)) {
                return &_.slots[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Counts how many values are associated with `key`.
    pub fn countValues(key: string): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied && _.slots[i].key.eqStr(key)) {
                n += 1;
            }
            i += 1;
        }
        return n;
    }

    /// Collects all ASCII values associated with `key` into `out`.
    /// Returns the number of matching values written.
    pub fn getAllInto(key: string, out: []MetadataValue): usize {
        if (isBinaryKey(key)) {
            return 0;
        }
        let n: usize = 0;
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES && n < out.len) {
            if (_.slots[i].occupied && !_.slots[i].key.is_binary && _.slots[i].key.eqStr(key)) {
                out[n] = _.slots[i].value;
                n += 1;
            }
            i += 1;
        }
        return n;
    }

    /// Collects all Binary values associated with `key` into `out`.
    /// Returns the number of matching values written.
    pub fn getAllBinInto(key: string, out: []MetadataValue): usize {
        if (!isBinaryKey(key)) {
            return 0;
        }
        let n: usize = 0;
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES && n < out.len) {
            if (_.slots[i].occupied && _.slots[i].key.is_binary && _.slots[i].key.eqStr(key)) {
                out[n] = _.slots[i].value;
                n += 1;
            }
            i += 1;
        }
        return n;
    }

    /// Inserts an ASCII key-value pair into the map, replacing any existing values for `key`.
    /// Returns the first replaced value if `key` was previously present.
    pub fn insert(*_, key: string, val: AsciiMetadataValue): AsciiMetadataValue? {
        const parsed = MetadataKey.fromAsciiBytes(key) ?? return null;
        return _.insertKey(parsed, val);
    }

    /// Inserts a Binary key-value pair (`-bin`) into the map, replacing any existing values for `key`.
    /// Returns the first replaced value if `key` was previously present.
    pub fn insertBin(*_, key: string, val: BinaryMetadataValue): BinaryMetadataValue? {
        const parsed = MetadataKey.fromBinaryBytes(key) ?? return null;
        return _.insertKey(parsed, val);
    }

    /// Inserts a validated `MetadataKey` and `MetadataValue`, replacing all existing values for that key.
    pub fn insertKey(*_, key: MetadataKey, val: MetadataValue): MetadataValue? {
        let prev: MetadataValue? = null;
        let first_slot: usize = MAX_METADATA_ENTRIES;
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied && _.slots[i].key.eqKey(key)) {
                if (prev == null) {
                    prev = _.slots[i].value;
                    first_slot = i;
                } else {
                    _.slots[i].occupied = false;
                    _.count -= 1;
                }
            }
            i += 1;
        }
        if (first_slot < MAX_METADATA_ENTRIES) {
            _.slots[first_slot].key = key;
            _.slots[first_slot].value = val;
            return prev;
        }
        let j: usize = 0;
        while (j < MAX_METADATA_ENTRIES) {
            if (!_.slots[j].occupied) {
                _.slots[j].occupied = true;
                _.slots[j].key = key;
                _.slots[j].value = val;
                _.count += 1;
                return null;
            }
            j += 1;
        }
        return null;
    }

    /// Appends an ASCII key-value pair to the map without removing existing values for `key`.
    /// Returns true if a previous value existed for `key`.
    pub fn append(*_, key: string, val: AsciiMetadataValue): bool {
        const parsed = MetadataKey.fromAsciiBytes(key) ?? return false;
        return _.appendKey(parsed, val);
    }

    /// Appends a Binary key-value pair (`-bin`) to the map without removing existing values for `key`.
    /// Returns true if a previous value existed for `key`.
    pub fn appendBin(*_, key: string, val: BinaryMetadataValue): bool {
        const parsed = MetadataKey.fromBinaryBytes(key) ?? return false;
        return _.appendKey(parsed, val);
    }

    /// Appends a validated `MetadataKey` and `MetadataValue` without removing existing values.
    pub fn appendKey(*_, key: MetadataKey, val: MetadataValue): bool {
        let existed = false;
        let free_slot: usize = MAX_METADATA_ENTRIES;
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied) {
                if (_.slots[i].key.eqKey(key)) {
                    existed = true;
                }
            } else if (free_slot == MAX_METADATA_ENTRIES) {
                free_slot = i;
            }
            i += 1;
        }
        if (free_slot < MAX_METADATA_ENTRIES) {
            _.slots[free_slot].occupied = true;
            _.slots[free_slot].key = key;
            _.slots[free_slot].value = val;
            _.count += 1;
        }
        return existed;
    }

    /// Removes an ASCII key from the map, returning the first associated value if present.
    pub fn remove(*_, key: string): AsciiMetadataValue? {
        if (isBinaryKey(key)) {
            return null;
        }
        return _.removeAny(key);
    }

    /// Removes a Binary key (`-bin`) from the map, returning the first associated value if present.
    pub fn removeBin(*_, key: string): BinaryMetadataValue? {
        if (!isBinaryKey(key)) {
            return null;
        }
        return _.removeAny(key);
    }

    /// Removes all values associated with `key` regardless of encoding, returning the first removed value.
    pub fn removeAny(*_, key: string): MetadataValue? {
        let first: MetadataValue? = null;
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied && _.slots[i].key.eqStr(key)) {
                if (first == null) {
                    first = _.slots[i].value;
                }
                _.slots[i].occupied = false;
                _.count -= 1;
            }
            i += 1;
        }
        return first;
    }

    /// Gets the given key's corresponding entry in the map for in-place inspection.
    pub fn entry(key: string): MetadataMapEntry? {
        const parsed = MetadataKey.fromStr(key) ?? return null;
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied && _.slots[i].key.eqKey(parsed)) {
                return MetadataMapEntry {
                    kind: EntryKind.Occupied,
                    key: parsed,
                    first_index: i,
                };
            }
            i += 1;
        }
        return MetadataMapEntry {
            kind: EntryKind.Vacant,
            key: parsed,
            first_index: MAX_METADATA_ENTRIES,
        };
    }

    /// Merges all entries from `other` into `self` by appending each key-value pair.
    pub fn merge(*_, other: MetadataMap) {
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (other.slots[i].occupied) {
                * = _.appendKey(other.slots[i].key, other.slots[i].value);
            }
            i += 1;
        }
    }

    /// Returns a sanitized copy of this `MetadataMap` with reserved gRPC/HTTP2 headers stripped.
    /// Mirrors `MetadataMap::into_sanitized_headers`.
    pub fn toSanitized(): MetadataMap {
        let out = MetadataMap.new();
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied) {
                const kstr = _.slots[i].key.asStr();
                if (!isReservedGrpcHeader(kstr)) {
                    * = out.appendKey(_.slots[i].key, _.slots[i].value);
                }
            }
            i += 1;
        }
        return out;
    }

    /// Creates a forward iterator over all `(key, value)` pairs in the map.
    pub fn iter(): MetadataIter {
        return MetadataIter { cursor: 0 };
    }

    /// Creates a forward iterator over all keys in the map.
    pub fn keys(): MetadataKeysIter {
        return MetadataKeysIter { cursor: 0 };
    }

    /// Creates a forward iterator over all values in the map.
    pub fn values(): MetadataValuesIter {
        return MetadataValuesIter { cursor: 0 };
    }

    /// Checks semantic equality of two `MetadataMap` instances.
    pub fn eqMap(other: MetadataMap): bool {
        if (_.count != other.count) {
            return false;
        }
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (_.slots[i].occupied) {
                const kstr = _.slots[i].key.asStr();
                const other_val = other.getAny(kstr) ?? return false;
                if (!_.slots[i].value.eqValue(other_val)) {
                    return false;
                }
            }
            i += 1;
        }
        return true;
    }
}

/// Forward iterator cursor over `MetadataMap` entries.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct MetadataIter {
    pub cursor: usize,

    /// Advances the iterator and returns the next `KeyAndValueRef`, or `null` when exhausted.
    pub fn next(*_, map: MetadataMap): KeyAndValueRef? {
        while (_.cursor < MAX_METADATA_ENTRIES) {
            const idx = _.cursor;
            _.cursor += 1;
            if (map.slots[idx].occupied) {
                const pair = MetadataPair { key: map.slots[idx].key, value: map.slots[idx].value };
                if (map.slots[idx].key.is_binary) {
                    return KeyAndValueRef.Binary(pair);
                }
                return KeyAndValueRef.Ascii(pair);
            }
        }
        return null;
    }
}

/// Forward iterator cursor over unique `MetadataMap` keys.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct MetadataKeysIter {
    pub cursor: usize,

    /// Advances the iterator and returns the next unique `KeyRef`, or `null` when exhausted.
    pub fn next(*_, map: MetadataMap): KeyRef? {
        while (_.cursor < MAX_METADATA_ENTRIES) {
            const idx = _.cursor;
            _.cursor += 1;
            if (map.slots[idx].occupied) {
                let dup = false;
                let j: usize = 0;
                while (j < idx) {
                    if (map.slots[j].occupied && map.slots[j].key.eqKey(map.slots[idx].key)) {
                        dup = true;
                        break;
                    }
                    j += 1;
                }
                if (!dup) {
                    if (map.slots[idx].key.is_binary) {
                        return KeyRef.Binary(map.slots[idx].key);
                    }
                    return KeyRef.Ascii(map.slots[idx].key);
                }
            }
        }
        return null;
    }
}

/// Forward iterator cursor over all `MetadataMap` values.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct MetadataValuesIter {
    pub cursor: usize,

    /// Advances the iterator and returns the next `ValueRef`, or `null` when exhausted.
    pub fn next(*_, map: MetadataMap): ValueRef? {
        while (_.cursor < MAX_METADATA_ENTRIES) {
            const idx = _.cursor;
            _.cursor += 1;
            if (map.slots[idx].occupied) {
                if (map.slots[idx].key.is_binary) {
                    return ValueRef.Binary(map.slots[idx].value);
                }
                return ValueRef.Ascii(map.slots[idx].value);
            }
        }
        return null;
    }
}

/// A view into an occupied entry in a `MetadataMap` (`tonic::metadata::OccupiedEntry`).
/// Supports inspecting, mutating, replacing, appending, and draining all values for the key.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct OccupiedEntry {
    /// The normalized metadata key.
    pub entry_key: MetadataKey,
    /// Slot index of the first value associated with this key.
    pub first_slot: usize,

    /// Returns the key of this occupied entry.
    pub fn key(): MetadataKey {
        return _.entry_key;
    }

    /// Gets the first value stored under this occupied entry from `map`.
    pub fn get(map: MetadataMap): MetadataValue? {
        if (_.first_slot < MAX_METADATA_ENTRIES && map.slots[_.first_slot].occupied) {
            return map.slots[_.first_slot].value;
        }
        return null;
    }

    /// Gets a mutable pointer to the first value stored under this occupied entry.
    pub fn getMut(map: *MetadataMap): (*MetadataValue)? {
        if (_.first_slot < MAX_METADATA_ENTRIES && map.slots[_.first_slot].occupied) {
            return &map.slots[_.first_slot].value;
        }
        return null;
    }

    /// Replaces all values for this key with `val`, returning the previous first value.
    pub fn insert(map: *MetadataMap, val: MetadataValue): MetadataValue? {
        return map.insertKey(_.entry_key, val);
    }

    /// Appends an additional value to this key without removing existing values.
    pub fn append(map: *MetadataMap, val: MetadataValue): bool {
        return map.appendKey(_.entry_key, val);
    }

    /// Removes all values associated with this key, returning the first removed value.
    pub fn remove(map: *MetadataMap): MetadataValue? {
        return map.removeAny(_.entry_key.asStr());
    }

    /// Counts how many values are currently stored for this occupied key.
    pub fn valueCount(map: MetadataMap): usize {
        return map.countValues(_.entry_key.asStr());
    }
}

/// A view into a vacant entry in a `MetadataMap` (`tonic::metadata::VacantEntry`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct VacantEntry {
    /// The normalized key to be inserted.
    pub entry_key: MetadataKey,

    /// Returns the key that would be used when inserting through this `VacantEntry`.
    pub fn key(): MetadataKey {
        return _.entry_key;
    }

    /// Inserts `val` into `map` under this vacant key.
    pub fn insert(map: *MetadataMap, val: MetadataValue): bool {
        * = map.insertKey(_.entry_key, val);
        return true;
    }

    /// Inserts `val` and returns an `OccupiedEntry` pointing to the newly inserted slot.
    pub fn insertEntry(map: *MetadataMap, val: MetadataValue): OccupiedEntry? {
        * = map.insertKey(_.entry_key, val);
        let i: usize = 0;
        while (i < MAX_METADATA_ENTRIES) {
            if (map.slots[i].occupied && map.slots[i].key.eqKey(_.entry_key)) {
                return OccupiedEntry { entry_key: _.entry_key, first_slot: i };
            }
            i += 1;
        }
        return null;
    }
}

/// Iterator over all values associated with a single key in `MetadataMap` (`tonic::metadata::GetAll`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct GetAll {
    /// Target normalized key.
    pub target_key: MetadataKey,
    /// Current scan index.
    pub cursor: usize,

    /// Creates a `GetAll` iterator for `key`.
    pub static fn new(key: MetadataKey): GetAll {
        return GetAll { target_key: key, cursor: 0 };
    }

    /// Returns the next `MetadataValue` associated with `target_key`, or `null` when exhausted.
    pub fn next(*_, map: MetadataMap): MetadataValue? {
        while (_.cursor < MAX_METADATA_ENTRIES) {
            const idx = _.cursor;
            _.cursor += 1;
            if (map.slots[idx].occupied && map.slots[idx].key.eqKey(_.target_key)) {
                return map.slots[idx].value;
            }
        }
        return null;
    }

    /// Counts remaining matching values in `map` without consuming them.
    pub fn remainingCount(map: MetadataMap): usize {
        let n: usize = 0;
        let i = _.cursor;
        while (i < MAX_METADATA_ENTRIES) {
            if (map.slots[i].occupied && map.slots[i].key.eqKey(_.target_key)) {
                n += 1;
            }
            i += 1;
        }
        return n;
    }
}

/// Draining iterator removing and yielding all values for a single key (`tonic::metadata::ValueDrain`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ValueDrain {
    /// Target normalized key being drained.
    pub target_key: MetadataKey,
    /// Current scan index.
    pub cursor: usize,

    /// Creates a `ValueDrain` iterator for `key`.
    pub static fn new(key: MetadataKey): ValueDrain {
        return ValueDrain { target_key: key, cursor: 0 };
    }

    /// Removes and returns the next value matching `target_key`, or `null` when drained.
    pub fn next(*_, map: *MetadataMap): MetadataValue? {
        while (_.cursor < MAX_METADATA_ENTRIES) {
            const idx = _.cursor;
            _.cursor += 1;
            if (map.slots[idx].occupied && map.slots[idx].key.eqKey(_.target_key)) {
                const val = map.slots[idx].value;
                map.slots[idx].occupied = false;
                if (map.count > 0) {
                    map.count -= 1;
                }
                return val;
            }
        }
        return null;
    }
}

/// Draining iterator removing and yielding every `(key, value)` pair from a `MetadataMap`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct MetadataDrain {
    pub cursor: usize,

    /// Creates a new `MetadataDrain` cursor.
    pub static fn new(): MetadataDrain {
        return MetadataDrain { cursor: 0 };
    }

    /// Removes and returns the next `KeyAndValueRef`, or `null` when empty.
    pub fn next(*_, map: *MetadataMap): KeyAndValueRef? {
        while (_.cursor < MAX_METADATA_ENTRIES) {
            const idx = _.cursor;
            _.cursor += 1;
            if (map.slots[idx].occupied) {
                const pair = MetadataPair { key: map.slots[idx].key, value: map.slots[idx].value };
                map.slots[idx].occupied = false;
                if (map.count > 0) {
                    map.count -= 1;
                }
                if (pair.key.is_binary) {
                    return KeyAndValueRef.Binary(pair);
                }
                return KeyAndValueRef.Ascii(pair);
            }
        }
        return null;
    }
}

/// Raw `(name, value)` HTTP/2 header pair for interop with HTTP/2 header maps.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RawHeaderPair {
    pub name_buf: [256]u8,
    pub name_len: usize,
    pub val_buf: [1024]u8,
    pub val_len: usize,

    /// Creates an empty `RawHeaderPair`.
    pub static fn empty(): RawHeaderPair {
        const nb: [256]u8 = [0; 256];
        const vb: [1024]u8 = [0; 1024];
        return RawHeaderPair { name_buf: nb, name_len: 0, val_buf: vb, val_len: 0 };
    }

    /// Creates a `RawHeaderPair` from `hdr_name` and `val` byte slices.
    pub static fn new(hdr_name: []const u8, val: []const u8): RawHeaderPair {
        let nb: [256]u8 = [0; 256];
        let nlim = hdr_name.len;
        if (nlim > 256) { nlim = 256; }
        let i: usize = 0;
        while (i < nlim) {
            nb[i] = hdr_name[i];
            i += 1;
        }
        let vb: [1024]u8 = [0; 1024];
        let vlim = val.len;
        if (vlim > 1024) { vlim = 1024; }
        let j: usize = 0;
        while (j < vlim) {
            vb[j] = val[j];
            j += 1;
        }
        return RawHeaderPair { name_buf: nb, name_len: nlim, val_buf: vb, val_len: vlim };
    }

    /// Returns the raw header name slice.
    pub fn name(): []const u8 { return _.name_buf[0.._.name_len]; }

    /// Returns the raw header value slice.
    pub fn value(): []const u8 { return _.val_buf[0.._.val_len]; }
}

/// Converts a slice of `RawHeaderPair`s into a `MetadataMap` (`MetadataMap::from_headers`).
pub fn metadataMapFromHeaders(headers: []const RawHeaderPair): MetadataMap {
    let out = MetadataMap.new();
    let i: usize = 0;
    while (i < headers.len) {
        if (k := MetadataKey.fromBytes(headers[i].name())) {
            const v = MetadataValue.fromRawUnchecked(headers[i].value(), k.is_binary);
            * = out.appendKey(k, v);
        }
        i += 1;
    }
    return out;
}

/// Exports all entries in `map` into a slice of `RawHeaderPair`s (`MetadataMap::into_headers`).
/// Returns the number of headers written.
pub fn metadataMapToHeaders(map: MetadataMap, out: []RawHeaderPair): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < MAX_METADATA_ENTRIES && n < out.len) {
        if (map.slots[i].occupied) {
            out[n] = RawHeaderPair.new(map.slots[i].key.asBytes(), map.slots[i].value.asEncodedBytes());
            n += 1;
        }
        i += 1;
    }
    return n;
}

/// Counts ASCII-only entries in `map`.
pub fn countAsciiMetadata(map: MetadataMap): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < MAX_METADATA_ENTRIES) {
        if (map.slots[i].occupied && !map.slots[i].key.is_binary) {
            n += 1;
        }
        i += 1;
    }
    return n;
}

/// Counts Binary (`-bin`) entries in `map`.
pub fn countBinaryMetadata(map: MetadataMap): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < MAX_METADATA_ENTRIES) {
        if (map.slots[i].occupied && map.slots[i].key.is_binary) {
            n += 1;
        }
        i += 1;
    }
    return n;
}

/// Filters `map`, returning a new `MetadataMap` containing only ASCII entries.
pub fn filterAsciiMetadata(map: MetadataMap): MetadataMap {
    let out = MetadataMap.new();
    let i: usize = 0;
    while (i < MAX_METADATA_ENTRIES) {
        if (map.slots[i].occupied && !map.slots[i].key.is_binary) {
            * = out.appendKey(map.slots[i].key, map.slots[i].value);
        }
        i += 1;
    }
    return out;
}

/// Filters `map`, returning a new `MetadataMap` containing only Binary (`-bin`) entries.
pub fn filterBinaryMetadata(map: MetadataMap): MetadataMap {
    let out = MetadataMap.new();
    let i: usize = 0;
    while (i < MAX_METADATA_ENTRIES) {
        if (map.slots[i].occupied && map.slots[i].key.is_binary) {
            * = out.appendKey(map.slots[i].key, map.slots[i].value);
        }
        i += 1;
    }
    return out;
}
