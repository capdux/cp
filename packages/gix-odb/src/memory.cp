// In-memory Git object storage (`MemoryStorage`, `MemoryStore`) and write-overlay `Proxy` (crates.io/gix-odb@0.88.0)
const std = @import("std");
import {
    HashKind,
    ObjectId,
    Prefix,
    Ordering,
    ObjectKind,
    computeObjectId,
    OdbList,
    OdbError,
    OdbErrorKind,
    Header,
    Data,
    FindResult,
    HeaderResult,
    WriteResult,
    dupBytes,
    freeBytes,
} from "./types.cp";
import {
    LooseStore,
    LoosePrefixOutcome,
} from "./loose.cp";

/// A single stored object entry inside `MemoryStorage`.
pub struct MemoryEntry {
    pub id: ObjectId,
    pub kind: ObjectKind,
    pub data: []u8,

    pub static fn create(id: ObjectId, kind: ObjectKind, payload: []const u8): MemoryEntry {
        return MemoryEntry{
            id: id,
            kind: kind,
            data: dupBytes(payload),
        };
    }

    pub fn clone(): MemoryEntry {
        return MemoryEntry{
            id: _.id,
            kind: _.kind,
            data: dupBytes(_.data),
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.data);
        _.data = dupBytes("");
    }
}

/// Mapping between `ObjectId` and `(ObjectKind, []u8)` stored entirely in memory
/// (mirrors `gix_odb::memory::Storage`).
pub struct MemoryStorage {
    pub entries: OdbList<MemoryEntry>,
    pub total_bytes: usize,

    pub static fn new(): MemoryStorage {
        return MemoryStorage{
            entries: OdbList<MemoryEntry>.new(),
            total_bytes: 0,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.len) {
            _.entries.ptr[i].deinit();
            i += 1;
        }
        _.entries.deinit();
        _.total_bytes = 0;
    }

    pub fn clone(): MemoryStorage {
        let out = MemoryStorage{
            entries: OdbList<MemoryEntry>.withCapacity(_.entries.len),
            total_bytes: _.total_bytes,
        };
        let i: usize = 0;
        while (i < _.entries.len) {
            out.entries.push(_.entries.ptr[i].clone());
            i += 1;
        }
        return out;
    }

    pub fn len(): usize {
        return _.entries.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.len == 0;
    }

    pub fn totalBytes(): usize {
        return _.total_bytes;
    }

    /// Find the internal slot index for `id`, or `null` if absent.
    pub fn findIndex(id: ObjectId): usize? {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries.ptr[i].id.eql(id)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn contains(id: ObjectId): bool {
        return _.findIndex(id) != null;
    }

    pub fn get(id: ObjectId): MemoryEntry? {
        if (idx := _.findIndex(id)) {
            return _.entries.ptr[idx];
        }
        return null;
    }

    /// Insert `(id, kind, payload)` if `id` is not already present (Git objects are content-addressed).
    /// Returns true if inserted, false if already present.
    pub fn insertIfAbsent(*_, id: ObjectId, kind: ObjectKind, payload: []const u8): bool {
        if (_.findIndex(id) != null) {
            return false;
        }
        _.entries.push(MemoryEntry.create(id, kind, payload));
        _.total_bytes += payload.len;
        return true;
    }

    /// Remove an object by `id`; returns true if removed.
    pub fn remove(*_, id: ObjectId): bool {
        if (idx := _.findIndex(id)) {
            const removed_len = _.entries.ptr[idx].data.len;
            _.entries.ptr[idx].deinit();
            * = _.entries.swapRemove(idx);
            if (_.total_bytes >= removed_len) {
                _.total_bytes -= removed_len;
            } else {
                _.total_bytes = 0;
            }
            return true;
        }
        return false;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.entries.len) {
            _.entries.ptr[i].deinit();
            i += 1;
        }
        _.entries.clear();
        _.total_bytes = 0;
    }

    /// Collect all stored `ObjectId`s into a fresh `MemoryIter`.
    pub fn iter(): MemoryIter {
        let ids = OdbList<ObjectId>.withCapacity(_.entries.len);
        let i: usize = 0;
        while (i < _.entries.len) {
            ids.push(_.entries.ptr[i].id);
            i += 1;
        }
        return MemoryIter{ ids: ids, pos: 0 };
    }

    /// Look up objects matching `prefix` inside this memory storage.
    pub fn lookupPrefix(prefix: Prefix, candidates: (*OdbList<ObjectId>)?): LoosePrefixOutcome {
        let candidate: ObjectId? = null;
        let i: usize = 0;
        while (i < _.entries.len) {
            const oid = _.entries.ptr[i].id;
            if (prefix.cmpObjectId(oid) == Ordering.Equal) {
                if (cands := candidates) {
                    let exists_cand = false;
                    let j: usize = 0;
                    while (j < cands.len) {
                        if (cands.ptr[j].eql(oid)) {
                            exists_cand = true;
                            break;
                        }
                        j += 1;
                    }
                    if (!exists_cand) {
                        cands.push(oid);
                    }
                } else {
                    if (candidate != null) {
                        return LoosePrefixOutcome.ambiguous();
                    }
                    candidate = oid;
                }
            }
            i += 1;
        }
        if (cands := candidates) {
            if (cands.len == 0) return LoosePrefixOutcome.notFound();
            if (cands.len == 1) return LoosePrefixOutcome.unique(cands.ptr[0]);
            return LoosePrefixOutcome.ambiguous();
        }
        if (oid := candidate) {
            return LoosePrefixOutcome.unique(oid);
        }
        return LoosePrefixOutcome.notFound();
    }
}

/// Iterator over `ObjectId`s stored in a `MemoryStorage` / `MemoryStore` / `Proxy`.
pub struct MemoryIter {
    pub ids: OdbList<ObjectId>,
    pub pos: usize,

    pub static fn empty(): MemoryIter {
        return MemoryIter{
            ids: OdbList<ObjectId>.new(),
            pos: 0,
        };
    }

    pub fn deinit(*_) {
        _.ids.deinit();
        _.pos = 0;
    }

    pub fn next(*_): ObjectId? {
        if (_.pos >= _.ids.len) {
            return null;
        }
        const oid = _.ids.ptr[_.pos];
        _.pos += 1;
        return oid;
    }

    pub fn count(): usize {
        return _.ids.len;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.ids.len) return 0;
        return _.ids.len - _.pos;
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// Standalone in-memory Git object store supporting write, find, header, contains, iter,
/// prefix lookup, snapshot cloning, and persistence to a `LooseStore`.
pub struct MemoryStore {
    pub object_hash: HashKind,
    pub storage: MemoryStorage,

    pub static fn new(object_hash: HashKind): MemoryStore {
        return MemoryStore{
            object_hash: object_hash,
            storage: MemoryStorage.new(),
        };
    }

    pub fn deinit(*_) {
        _.storage.deinit();
    }

    pub fn len(): usize {
        return _.storage.len();
    }

    pub fn isEmpty(): bool {
        return _.storage.isEmpty();
    }

    pub fn totalBytes(): usize {
        return _.storage.totalBytes();
    }

    pub fn clear(*_) {
        _.storage.clear();
    }

    pub fn contains(id: ObjectId): bool {
        return _.storage.contains(id);
    }

    pub fn exists(id: ObjectId): bool {
        return _.storage.contains(id);
    }

    /// Write `(kind, payload)` into memory, computing its content-addressed `ObjectId`.
    pub fn writeBuf(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        const id = computeObjectId(_.object_hash, kind, payload);
        * = _.storage.insertIfAbsent(id, kind, payload);
        return WriteResult.success(id);
    }

    /// Alias for `writeBuf`.
    pub fn write(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        return _.writeBuf(kind, payload);
    }

    /// Write `(kind, payload)` using a precomputed `ObjectId`.
    pub fn writeBufWithKnownId(*_, kind: ObjectKind, payload: []const u8, id: ObjectId): WriteResult {
        * = _.storage.insertIfAbsent(id, kind, payload);
        return WriteResult.success(id);
    }

    /// Look up object `id`, copying its bytes into `out_buf`.
    pub fn tryFind(id: ObjectId, out_buf: *OdbList<u8>): FindResult {
        if (entry := _.storage.get(id)) {
            out_buf.clear();
            out_buf.pushSlice(entry.data);
            return FindResult.hit(Data.new(entry.kind, id.kind(), out_buf.asSlice()), null);
        }
        return FindResult.miss();
    }

    /// Like `tryFind`, returning `NotFound` error if missing.
    pub fn find(id: ObjectId, out_buf: *OdbList<u8>): FindResult {
        const res = _.tryFind(id, out_buf);
        if (!res.found) {
            return FindResult.failure(OdbError.fail(OdbErrorKind.NotFound, "Object not found in memory store"));
        }
        return res;
    }

    /// Read header metadata of `id` without copying payload.
    pub fn tryHeader(id: ObjectId): HeaderResult {
        if (entry := _.storage.get(id)) {
            return HeaderResult.hit(Header.fromLoose(entry.kind, @as(u64, entry.data.len)));
        }
        return HeaderResult.miss();
    }

    /// Like `tryHeader`, returning `NotFound` error if missing.
    pub fn header(id: ObjectId): HeaderResult {
        const res = _.tryHeader(id);
        if (!res.found) {
            return HeaderResult.failure(OdbError.fail(OdbErrorKind.NotFound, "Object header not found in memory store"));
        }
        return res;
    }

    pub fn iter(): MemoryIter {
        return _.storage.iter();
    }

    pub fn lookupPrefix(prefix: Prefix, candidates: (*OdbList<ObjectId>)?): LoosePrefixOutcome {
        return _.storage.lookupPrefix(prefix, candidates);
    }

    /// Return a deep-cloned snapshot of all currently stored in-memory objects.
    pub fn takeSnapshot(): MemoryStorage {
        return _.storage.clone();
    }

    /// Persist all in-memory objects to a `LooseStore`. Returns number of objects written or error.
    pub fn persistToLoose(dest: *LooseStore): OdbError {
        let i: usize = 0;
        while (i < _.storage.entries.len) {
            const e = _.storage.entries.ptr[i];
            const res = dest.writeBufWithKnownId(e.kind, e.data, e.id);
            if (!res.ok) {
                return res.err;
            }
            i += 1;
        }
        return OdbError.ok();
    }
}

/// An object database overlay that reads from an inner store (`LooseStore`) while redirecting
/// writes into an in-memory storage layer (mirrors `gix_odb::memory::Proxy`).
///
/// Previously written objects are served from memory before consulting the backing store.
/// Object memory can be detached (`takeObjectMemory` / `withWritePassthrough`) to make the
/// proxy transparent, or snapshotted (`takeSnapshot`) for inspection and selective persistence.
pub struct Proxy {
    pub inner: LooseStore?,
    pub object_hash: HashKind,
    pub memory_enabled: bool,
    pub storage: MemoryStorage,

    /// Create a new `Proxy` wrapping `inner` with an active, empty in-memory overlay.
    pub static fn new(inner: LooseStore?, object_hash: HashKind): Proxy {
        return Proxy{
            inner: inner,
            object_hash: object_hash,
            memory_enabled: true,
            storage: MemoryStorage.new(),
        };
    }

    /// Create a standalone in-memory `Proxy` with no backing disk store.
    pub static fn standalone(object_hash: HashKind): Proxy {
        return Proxy.new(null, object_hash);
    }

    pub fn deinit(*_) {
        _.storage.deinit();
        if (backing := _.inner) {
            let b = backing;
            b.deinit();
            _.inner = null;
        }
    }

    /// Disable in-memory storage so writes pass directly through to the inner store.
    pub fn withWritePassthrough(*_) {
        _.storage.clear();
        _.memory_enabled = false;
    }

    /// Enable in-memory storage if currently disabled.
    pub fn enableObjectMemory(*_) {
        _.memory_enabled = true;
    }

    /// Extract all in-memory objects and disable memory mode (switching to passthrough).
    pub fn takeObjectMemory(*_): MemoryStorage? {
        if (!_.memory_enabled) {
            return null;
        }
        const taken = _.storage;
        _.storage = MemoryStorage.new();
        _.memory_enabled = false;
        return taken;
    }

    /// Replace the in-memory storage with `new_storage` (enabling memory mode) and return previous storage.
    pub fn setObjectMemory(*_, new_storage: MemoryStorage): MemoryStorage? {
        const had = _.memory_enabled;
        const prev = _.storage;
        _.storage = new_storage;
        _.memory_enabled = true;
        if (had) {
            return prev;
        }
        let p = prev;
        p.deinit();
        return null;
    }

    /// Reset internal memory storage to empty while keeping memory mode enabled,
    /// returning the previous storage if memory mode was active.
    pub fn resetObjectMemory(*_): MemoryStorage? {
        if (!_.memory_enabled) {
            return null;
        }
        const prev = _.storage;
        _.storage = MemoryStorage.new();
        return prev;
    }

    /// Return a deep-cloned snapshot of the in-memory overlay without modifying or disabling it.
    pub fn takeSnapshot(): MemoryStorage {
        return _.storage.clone();
    }

    /// Return the number of objects currently stored in the in-memory overlay.
    pub fn numObjectsInMemory(): usize {
        if (!_.memory_enabled) return 0;
        return _.storage.len();
    }

    /// Return true if `id` exists in the memory overlay or the backing store.
    pub fn contains(id: ObjectId): bool {
        if (_.memory_enabled && _.storage.contains(id)) {
            return true;
        }
        if (backing := _.inner) {
            return backing.contains(id);
        }
        return false;
    }

    pub fn exists(id: ObjectId): bool {
        return _.contains(id);
    }

    pub fn existsWithoutRefresh(id: ObjectId): bool {
        return _.contains(id);
    }

    /// Look up `id` in the memory overlay first, falling back to `inner`.
    pub fn tryFind(id: ObjectId, out_buf: *OdbList<u8>): FindResult {
        if (_.memory_enabled) {
            if (entry := _.storage.get(id)) {
                out_buf.clear();
                out_buf.pushSlice(entry.data);
                return FindResult.hit(Data.new(entry.kind, id.kind(), out_buf.asSlice()), null);
            }
        }
        if (backing := _.inner) {
            return backing.tryFind(id, out_buf);
        }
        return FindResult.miss();
    }

    pub fn find(id: ObjectId, out_buf: *OdbList<u8>): FindResult {
        const res = _.tryFind(id, out_buf);
        if (!res.ok) return res;
        if (!res.found) {
            return FindResult.failure(OdbError.fail(OdbErrorKind.NotFound, "Object not found in proxy store"));
        }
        return res;
    }

    /// Look up header metadata for `id` in memory first, then `inner`.
    pub fn tryHeader(id: ObjectId): HeaderResult {
        if (_.memory_enabled) {
            if (entry := _.storage.get(id)) {
                return HeaderResult.hit(Header.fromLoose(entry.kind, @as(u64, entry.data.len)));
            }
        }
        if (backing := _.inner) {
            return backing.tryHeader(id);
        }
        return HeaderResult.miss();
    }

    pub fn header(id: ObjectId): HeaderResult {
        const res = _.tryHeader(id);
        if (!res.ok) return res;
        if (!res.found) {
            return HeaderResult.failure(OdbError.fail(OdbErrorKind.NotFound, "Object header not found in proxy store"));
        }
        return res;
    }

    /// Write an object to memory if enabled, or pass through to `inner` if disabled.
    pub fn writeBuf(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        if (_.memory_enabled) {
            const id = computeObjectId(_.object_hash, kind, payload);
            * = _.storage.insertIfAbsent(id, kind, payload);
            return WriteResult.success(id);
        }
        if (backing := _.inner) {
            let b = backing;
            const res = b.writeBuf(kind, payload);
            _.inner = b;
            return res;
        }
        return WriteResult.failure(OdbError.fail(OdbErrorKind.Io, "Proxy has neither memory enabled nor inner store"));
    }

    pub fn write(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        return _.writeBuf(kind, payload);
    }

    pub fn writeBufWithKnownId(*_, kind: ObjectKind, payload: []const u8, id: ObjectId): WriteResult {
        if (_.memory_enabled) {
            * = _.storage.insertIfAbsent(id, kind, payload);
            return WriteResult.success(id);
        }
        if (backing := _.inner) {
            let b = backing;
            const res = b.writeBufWithKnownId(kind, payload, id);
            _.inner = b;
            return res;
        }
        return WriteResult.failure(OdbError.fail(OdbErrorKind.Io, "Proxy has neither memory enabled nor inner store"));
    }

    /// Iterate all deduplicated object IDs across the memory overlay and backing store.
    pub fn iter(): MemoryIter {
        let ids = OdbList<ObjectId>.new();
        if (_.memory_enabled) {
            let i: usize = 0;
            while (i < _.storage.entries.len) {
                ids.push(_.storage.entries.ptr[i].id);
                i += 1;
            }
        }
        if (backing := _.inner) {
            let bit = backing.iter();
            while (oid := bit.next()) {
                if (!_.memory_enabled || !_.storage.contains(oid)) {
                    ids.push(oid);
                }
            }
            bit.deinit();
        }
        return MemoryIter{ ids: ids, pos: 0 };
    }

    /// Flush all in-memory objects into the backing `inner` store (if present).
    pub fn persistMemoryToInner(*_): OdbError {
        if (!_.memory_enabled) {
            return OdbError.ok();
        }
        if (backing := _.inner) {
            let b = backing;
            let i: usize = 0;
            while (i < _.storage.entries.len) {
                const e = _.storage.entries.ptr[i];
                const res = b.writeBufWithKnownId(e.kind, e.data, e.id);
                if (!res.ok) {
                    _.inner = b;
                    return res.err;
                }
                i += 1;
            }
            _.inner = b;
            return OdbError.ok();
        }
        return OdbError.fail(OdbErrorKind.Io, "Proxy has no inner store to persist to");
    }
}
