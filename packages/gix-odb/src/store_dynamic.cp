// Dynamic Git object database (`Store` & `Handle`): multi-slot pack/MIDX management, alternates chain, loose + pack lookup, refresh modes, prefix disambiguation, metrics, structure, and integrity verification (crates.io/gix-odb@0.88.0)
const std = @import("std");
import { exists as fsExists, isDirectory as fsIsDirectory, statSize as fsStatSize } from "cap:fs";
import {
    HashKind,
    ObjectId,
    Prefix,
    Ordering,
    ObjectKind,
    computeObjectId,
    MAX_PACK_INDICES,
    DEFAULT_MAX_RECURSION_DEPTH,
    OdbList,
    OdbError,
    OdbErrorKind,
    CompressionLevel,
    SharedPermissions,
    Header,
    Data,
    Location,
    RefreshMode,
    Slots,
    InitOptions,
    LooseOptions,
    PackId,
    SlotIndexMarker,
    OnDiskFileState,
    IndexState,
    StructureRecord,
    Metrics,
    Replacement,
    LooseIntegrityStats,
    PackTraverseStats,
    IndexIntegrityStats,
    IntegrityOutcome,
    FindResult,
    HeaderResult,
    WriteResult,
    sortReplacements,
    resolveReplacement,
    dupBytes,
    freeBytes,
    freeStringList,
    listDirEntries,
    currentWorkingDir,
} from "./types.cp";
import {
    resolveAlternates,
} from "./alternate.cp";
import {
    LooseStore,
    LoosePrefixStatus,
} from "./loose.cp";
import {
    ObjectCache,
    PackCache,
    CacheStats,
} from "./cache.cp";
import {
    DisambiguationStatus,
    DisambiguationResult,
    PrefixCandidate,
    IndexFile,
    MultiIndexFile,
    PackDataFile,
    PackSlot,
    PackSlotKind,
    idxPathToPackPath,
    pushUniqueOid,
} from "./pack_slot.cp";

/// Discovered pack index entry on disk prior to slot reconciliation.
struct DiscoveredIndex {
    pub path: []u8,
    pub pack_path: []u8,
    pub is_multi: bool,
    pub size_bytes: u64,
    pub mtime_ns: i128,

    pub fn deinit(*_) {
        freeBytes(_.path);
        freeBytes(_.pack_path);
        _.path = dupBytes("");
        _.pack_path = dupBytes("");
    }
}

/// Sort discovered pack indices descending by file size (largest packs searched first, matching git/gix-odb).
fn sortDiscoveredDesc(items: []DiscoveredIndex) {
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].size_bytes < key.size_bytes) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

/// Build `<objects_dir>/pack` path.
fn packDirPath(objects_dir: []const u8): []u8 {
    let buf = OdbList<u8>.withCapacity(objects_dir.len + 6);
    buf.pushSlice(objects_dir);
    if (objects_dir.len > 0 && objects_dir[objects_dir.len - 1] != '/') {
        buf.push('/');
    }
    buf.pushSlice("pack");
    const out = dupBytes(buf.asSlice());
    buf.deinit();
    return out;
}

/// Join `<dir>/<name>`.
fn joinDirEntry(dir: []const u8, name: []const u8): []u8 {
    let buf = OdbList<u8>.withCapacity(dir.len + name.len + 2);
    buf.pushSlice(dir);
    if (dir.len > 0 && dir[dir.len - 1] != '/') {
        buf.push('/');
    }
    buf.pushSlice(name);
    const out = dupBytes(buf.asSlice());
    buf.deinit();
    return out;
}

/// Scan `pack/` directories across `db_paths` for `multi-pack-index` and `*.idx` files.
fn collectIndicesOnDisk(db_paths: []const []u8, use_multi_pack_index: bool): OdbList<DiscoveredIndex> {
    let found = OdbList<DiscoveredIndex>.new();
    let di: usize = 0;
    while (di < db_paths.len) {
        const pdir = packDirPath(db_paths[di]);
        if (entries_val := listDirEntries(pdir)) {
            let entries = entries_val;
            let ei: usize = 0;
            while (ei < entries.len) {
                const name = entries.ptr[ei];
                ei += 1;
                const full = joinDirEntry(pdir, name);
                if (fsExists(full) && fsIsDirectory(full)) {
                    freeBytes(full);
                    continue;
                }
                const sz_i32 = fsStatSize(full);
                const sz_u64: u64 = if (sz_i32 > 0) @as(u64, @intCast(sz_i32)) else 0;
                if (use_multi_pack_index && std.mem.eql(u8, name, "multi-pack-index")) {
                    found.push(DiscoveredIndex{
                        path: full,
                        pack_path: dupBytes(""),
                        is_multi: true,
                        size_bytes: sz_u64,
                        mtime_ns: @as(i128, sz_u64) + 1,
                    });
                } else if (std.mem.endsWith(u8, name, ".idx")) {
                    const ppath = idxPathToPackPath(full);
                    found.push(DiscoveredIndex{
                        path: full,
                        pack_path: ppath,
                        is_multi: false,
                        size_bytes: sz_u64,
                        mtime_ns: @as(i128, sz_u64) + 1,
                    });
                } else {
                    freeBytes(full);
                }
            }
            freeStringList(&entries);
        }
        freeBytes(pdir);
        di += 1;
    }
    sortDiscoveredDesc(found.asMutSlice());
    return found;
}

/// Iterator over all `ObjectId`s in a dynamic `Store` across loaded packs and loose databases.
pub struct DynamicIter {
    pub ids: OdbList<ObjectId>,
    pub pos: usize,

    pub static fn empty(): DynamicIter {
        return DynamicIter{
            ids: OdbList<ObjectId>.new(),
            pos: 0,
        };
    }

    pub fn deinit(*_) {
        _.ids.deinit();
        _.pos = 0;
    }

    pub fn next(*_): ObjectId? {
        if (_.pos >= _.ids.len) return null;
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

/// Result of `Store::structure()`.
pub struct StructureResult {
    pub ok: bool,
    pub records: OdbList<StructureRecord>,
    pub err: OdbError,

    pub static fn success(records: OdbList<StructureRecord>): StructureResult {
        return StructureResult{ ok: true, records: records, err: OdbError.ok() };
    }

    pub static fn failure(err: OdbError): StructureResult {
        return StructureResult{
            ok: false,
            records: OdbList<StructureRecord>.new(),
            err: err,
        };
    }

    pub fn deinit(*_) {
        _.records.deinit();
    }
}

/// Result of `Store::alternateDbPaths()`.
pub struct AlternatePathsResult {
    pub ok: bool,
    pub paths: OdbList<[]u8>,
    pub err: OdbError,

    pub static fn success(paths: OdbList<[]u8>): AlternatePathsResult {
        return AlternatePathsResult{ ok: true, paths: paths, err: OdbError.ok() };
    }

    pub static fn failure(err: OdbError): AlternatePathsResult {
        return AlternatePathsResult{
            ok: false,
            paths: OdbList<[]u8>.new(),
            err: err,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.paths.len) {
            freeBytes(_.paths.ptr[i]);
            i += 1;
        }
        _.paths.deinit();
    }
}

/// Result of opening a dynamic `Store`.
pub struct StoreInitResult {
    pub ok: bool,
    pub store: Store,
    pub err: OdbError,

    pub static fn success(store: Store): StoreInitResult {
        return StoreInitResult{ ok: true, store: store, err: OdbError.ok() };
    }

    pub static fn failure(err: OdbError): StoreInitResult {
        return StoreInitResult{
            ok: false,
            store: Store.emptyPlaceholder(),
            err: err,
        };
    }
}

/// The all-round dynamic Git object store supporting lazy pack/multi-pack index loading,
/// `objects/info/alternates` chaining, loose object reading/writing, object replacements,
/// automatic disk state consolidation, and runtime metrics (mirrors `gix_odb::Store`).
pub struct Store {
    pub path: []u8,
    pub current_dir: []u8,
    pub object_hash: HashKind,
    pub slots_config: Slots,
    pub use_multi_pack_index: bool,
    pub alloc_limit_bytes: usize?,
    pub loose_compression: CompressionLevel,
    pub shared_repository_permissions: SharedPermissions,

    pub replacements: OdbList<Replacement>,
    pub slots: OdbList<PackSlot>,
    pub active_slot_indices: OdbList<usize>,
    pub loose_dbs: OdbList<LooseStore>,

    pub generation: u32,
    pub state_id: u32,
    pub initialized: bool,
    pub next_index_to_load: usize,
    pub loaded_indices: usize,

    pub num_handles_stable: usize,
    pub num_handles_unstable: usize,
    pub num_disk_state_consolidation: usize,

    static fn emptyPlaceholder(): Store {
        return Store{
            path: dupBytes(""),
            current_dir: dupBytes(""),
            object_hash: HashKind.Sha1,
            slots_config: Slots.defaultSlots(),
            use_multi_pack_index: true,
            alloc_limit_bytes: null,
            loose_compression: CompressionLevel.Fast,
            shared_repository_permissions: SharedPermissions.Umask,
            replacements: OdbList<Replacement>.new(),
            slots: OdbList<PackSlot>.new(),
            active_slot_indices: OdbList<usize>.new(),
            loose_dbs: OdbList<LooseStore>.new(),
            generation: 0,
            state_id: 0,
            initialized: false,
            next_index_to_load: 0,
            loaded_indices: 0,
            num_handles_stable: 0,
            num_handles_unstable: 0,
            num_disk_state_consolidation: 0,
        };
    }

    /// Open a dynamic `Store` at `objects_dir` with default options and no replacements.
    pub static fn at(objects_dir: []const u8, object_hash: HashKind): StoreInitResult {
        const empty_rep: [0]Replacement = [];
        return Store.atOpts(objects_dir, object_hash, empty_rep[0..0], InitOptions.defaultOptions());
    }

    /// Open a dynamic `Store` at `objects_dir` with explicit replacements and `InitOptions`.
    pub static fn atOpts(
        objects_dir: []const u8,
        object_hash: HashKind,
        replacements_in: []const Replacement,
        options: InitOptions,
    ): StoreInitResult {
        // Verify objects_dir exists and is a directory.
        if (!fsExists(objects_dir) || !fsIsDirectory(objects_dir)) {
            return StoreInitResult.failure(
                OdbError.failWithPath(OdbErrorKind.NotADirectory, "Objects path does not exist or is not a directory", objects_dir),
            );
        }

        // Capture current working directory for consistent alternate path resolution.
        let cwd_owned: []u8 = dupBytes("");
        if (cdir := options.current_dir) {
            freeBytes(cwd_owned);
            cwd_owned = dupBytes(cdir);
        } else {
            freeBytes(cwd_owned);
            cwd_owned = currentWorkingDir();
        }

        // Compute initial slot count.
        let slot_count: usize = 0;
        if (options.slots.kind == .Given) {
            slot_count = @as(usize, options.slots.given_count);
        } else {
            let alt_res = resolveAlternates(objects_dir, cwd_owned);
            if (!alt_res.ok) {
                const err = alt_res.err;
                alt_res.deinit();
                freeBytes(cwd_owned);
                return StoreInitResult.failure(err);
            }
            let db_paths = OdbList<[]u8>.withCapacity(alt_res.paths.len + 1);
            db_paths.push(dupBytes(objects_dir));
            let ai: usize = 0;
            while (ai < alt_res.paths.len) {
                db_paths.push(dupBytes(alt_res.paths.ptr[ai]));
                ai += 1;
            }
            alt_res.deinit();

            let disc = collectIndicesOnDisk(db_paths.asSlice(), options.use_multi_pack_index);
            slot_count = options.slots.computeSlotCount(disc.len);

            let di: usize = 0;
            while (di < disc.len) {
                disc.ptr[di].deinit();
                di += 1;
            }
            disc.deinit();
            let pi: usize = 0;
            while (pi < db_paths.len) {
                freeBytes(db_paths.ptr[pi]);
                pi += 1;
            }
            db_paths.deinit();
        }

        if (slot_count > MAX_PACK_INDICES) {
            freeBytes(cwd_owned);
            return StoreInitResult.failure(
                OdbError.fail(OdbErrorKind.TooManySlots, "Cannot use more than 2^15-1 slots"),
            );
        }

        let store = Store{
            path: dupBytes(objects_dir),
            current_dir: cwd_owned,
            object_hash: object_hash,
            slots_config: options.slots,
            use_multi_pack_index: options.use_multi_pack_index,
            alloc_limit_bytes: options.alloc_limit_bytes,
            loose_compression: options.loose_compression,
            shared_repository_permissions: options.shared_repository_permissions,
            replacements: OdbList<Replacement>.withCapacity(replacements_in.len),
            slots: OdbList<PackSlot>.withCapacity(slot_count),
            active_slot_indices: OdbList<usize>.new(),
            loose_dbs: OdbList<LooseStore>.new(),
            generation: 0,
            state_id: 1,
            initialized: false,
            next_index_to_load: 0,
            loaded_indices: 0,
            num_handles_stable: 0,
            num_handles_unstable: 0,
            num_disk_state_consolidation: 0,
        };

        store.replacements.pushSlice(replacements_in);
        sortReplacements(store.replacements.asMutSlice());

        let si: usize = 0;
        while (si < slot_count) {
            store.slots.push(PackSlot.empty(si, object_hash));
            si += 1;
        }

        return StoreInitResult.success(store);
    }

    pub fn deinit(*_) {
        freeBytes(_.path);
        freeBytes(_.current_dir);
        _.path = dupBytes("");
        _.current_dir = dupBytes("");
        _.replacements.deinit();
        let si: usize = 0;
        while (si < _.slots.len) {
            _.slots.ptr[si].deinit();
            si += 1;
        }
        _.slots.deinit();
        _.active_slot_indices.deinit();
        let li: usize = 0;
        while (li < _.loose_dbs.len) {
            _.loose_dbs.ptr[li].deinit();
            li += 1;
        }
        _.loose_dbs.deinit();
    }

    pub fn getPath(): []const u8 {
        return _.path;
    }

    pub fn objectHash(): HashKind {
        return _.object_hash;
    }

    pub fn marker(): SlotIndexMarker {
        return SlotIndexMarker{
            generation: _.generation,
            state_id: _.state_id,
        };
    }

    /// Resolve `id` through sorted replacement mappings unless `ignore_replacements` is true.
    pub fn applyReplacement(id: ObjectId, ignore_replacements: bool): ObjectId {
        if (ignore_replacements || _.replacements.len == 0) {
            return id;
        }
        return resolveReplacement(_.replacements.asSlice(), id);
    }

    /// Re-read `info/alternates` and `pack/` directories from disk, reconciling loose DBs
    /// and pack index slots (mirrors `Store::consolidate_with_disk_state`).
    pub fn consolidateWithDiskState(*_, load_one_new_index: bool): OdbError {
        let alt_res = resolveAlternates(_.path, _.current_dir);
        if (!alt_res.ok) {
            const err = alt_res.err;
            alt_res.deinit();
            return err;
        }

        // Rebuild loose object database list: primary first, then alternates.
        let li: usize = 0;
        while (li < _.loose_dbs.len) {
            _.loose_dbs.ptr[li].deinit();
            li += 1;
        }
        _.loose_dbs.clear();

        const loose_opts = LooseOptions{
            alloc_limit_bytes: _.alloc_limit_bytes,
            compression: _.loose_compression,
            shared_repository_permissions: _.shared_repository_permissions,
        };
        _.loose_dbs.push(LooseStore.atOpts(_.path, _.object_hash, loose_opts));

        let db_paths = OdbList<[]u8>.withCapacity(alt_res.paths.len + 1);
        db_paths.push(dupBytes(_.path));
        let ai: usize = 0;
        while (ai < alt_res.paths.len) {
            _.loose_dbs.push(LooseStore.atOpts(alt_res.paths.ptr[ai], _.object_hash, loose_opts));
            db_paths.push(dupBytes(alt_res.paths.ptr[ai]));
            ai += 1;
        }
        alt_res.deinit();

        // Discover pack indices on disk across primary + alternates.
        let disc = collectIndicesOnDisk(db_paths.asSlice(), _.use_multi_pack_index);
        let pi: usize = 0;
        while (pi < db_paths.len) {
            freeBytes(db_paths.ptr[pi]);
            pi += 1;
        }
        db_paths.deinit();

        // Mark existing disk-backed slots as potentially stale unless matched below.
        let matched_slot = OdbList<bool>.withCapacity(_.slots.len);
        let si: usize = 0;
        while (si < _.slots.len) {
            matched_slot.push(false);
            si += 1;
        }

        _.active_slot_indices.clear();

        let di: usize = 0;
        while (di < disc.len) {
            const item = disc.ptr[di];
            // Search if already present in a slot with same path & mtime.
            let found_slot: usize? = null;
            si = 0;
            while (si < _.slots.len) {
                if (!_.slots.ptr[si].isEmpty() &&
                    std.mem.eql(u8, _.slots.ptr[si].index_path, item.path) &&
                    _.slots.ptr[si].mtime_ns == item.mtime_ns)
                {
                    found_slot = si;
                    break;
                }
                si += 1;
            }

            if (slot_idx := found_slot) {
                _.slots.ptr[slot_idx].putBack();
                matched_slot.ptr[slot_idx] = true;
                _.active_slot_indices.push(slot_idx);
            } else {
                // Find an empty slot, or grow if slots are dynamic.
                let free_slot: usize? = null;
                si = 0;
                while (si < _.slots.len) {
                    if (_.slots.ptr[si].isEmpty()) {
                        free_slot = si;
                        break;
                    }
                    si += 1;
                }
                let target_idx: usize = 0;
                if (fs_idx := free_slot) {
                    target_idx = fs_idx;
                } else {
                    if (_.slots.len >= MAX_PACK_INDICES) {
                        di += 1;
                        continue;
                    }
                    target_idx = _.slots.len;
                    _.slots.push(PackSlot.empty(target_idx, _.object_hash));
                    matched_slot.push(true);
                }
                _.slots.ptr[target_idx].deinit();
                if (item.is_multi) {
                    _.slots.ptr[target_idx] = PackSlot.fromMultiIndexPath(target_idx, item.path, _.object_hash, item.mtime_ns);
                } else {
                    _.slots.ptr[target_idx] = PackSlot.fromIndexPath(target_idx, item.path, item.pack_path, _.object_hash, item.mtime_ns);
                }
                _.slots.ptr[target_idx].generation = _.generation;
                matched_slot.ptr[target_idx] = true;
                _.active_slot_indices.push(target_idx);
            }
            di += 1;
        }

        // Preserve programmatically registered in-memory slots (mtime_ns == 0 && loaded),
        // trash vanished on-disk slots.
        si = 0;
        while (si < _.slots.len) {
            if (!_.slots.ptr[si].isEmpty() && !matched_slot.ptr[si]) {
                if (_.slots.ptr[si].mtime_ns == 0 && _.slots.ptr[si].isIndexLoaded()) {
                    _.active_slot_indices.push(si);
                } else {
                    _.slots.ptr[si].trash();
                }
            }
            si += 1;
        }

        matched_slot.deinit();
        di = 0;
        while (di < disc.len) {
            disc.ptr[di].deinit();
            di += 1;
        }
        disc.deinit();

        _.initialized = true;
        _.num_disk_state_consolidation += 1;
        _.state_id += 1;

        if (load_one_new_index) {
            * = _.loadOneIndex();
        }
        return OdbError.ok();
    }

    /// Programmatically register an already-loaded `IndexFile` (and optional `PackDataFile`) into a slot.
    pub fn registerPackSlot(*_, idx: IndexFile, pack: PackDataFile?): usize {
        let free_slot: usize? = null;
        let si: usize = 0;
        while (si < _.slots.len) {
            if (_.slots.ptr[si].isEmpty()) {
                free_slot = si;
                break;
            }
            si += 1;
        }
        let target: usize = 0;
        if (fs := free_slot) {
            target = fs;
            _.slots.ptr[target].deinit();
            _.slots.ptr[target] = PackSlot.fromLoadedIndex(target, idx, pack);
        } else {
            target = _.slots.len;
            _.slots.push(PackSlot.fromLoadedIndex(target, idx, pack));
        }
        _.slots.ptr[target].generation = _.generation;
        _.active_slot_indices.push(target);
        _.loaded_indices += 1;
        _.state_id += 1;
        return target;
    }

    /// Lazily load the next unloaded active pack index slot; returns true if a slot was loaded.
    pub fn loadOneIndex(*_): bool {
        let i: usize = 0;
        while (i < _.active_slot_indices.len) {
            const sidx = _.active_slot_indices.ptr[i];
            if (!_.slots.ptr[sidx].isIndexLoaded() && !_.slots.ptr[sidx].isDisposable()) {
                const ok = _.slots.ptr[sidx].ensureIndexLoaded();
                _.next_index_to_load += 1;
                if (ok) {
                    _.loaded_indices += 1;
                    _.state_id += 1;
                    return true;
                }
            }
            i += 1;
        }
        return false;
    }

    /// Ensure disk state is initialized and all active pack indices are loaded.
    pub fn loadAllIndices(*_): OdbError {
        if (!_.initialized) {
            const err = _.consolidateWithDiskState(false);
            if (err.isErr()) return err;
        }
        while (_.loadOneIndex()) {}
        return OdbError.ok();
    }

    /// Create a new `Handle` referencing this `Store` (mirrors `Store::to_handle`).
    pub fn toHandle(*_): Handle {
        return _.toHandleWithMode(RefreshMode.AfterAllIndicesLoaded);
    }

    /// Create a new `Handle` with a specific initial `RefreshMode`.
    pub fn toHandleWithMode(*_, refresh: RefreshMode): Handle {
        _.num_handles_unstable += 1;
        return Handle{
            store: _,
            refresh: refresh,
            max_recursion_depth: DEFAULT_MAX_RECURSION_DEPTH,
            ignore_replacements: false,
            loose_compression: _.loose_compression,
            shared_repository_permissions: _.shared_repository_permissions,
            object_cache_enabled: false,
            pack_cache_enabled: false,
            object_cache: ObjectCache.new(0, 0),
            pack_cache: PackCache.new(0, 0),
            cached_packed_object_count: null,
        };
    }

    /// Search active loaded pack slots for `id`.
    fn findInLoadedPacks(*_, id: ObjectId, out_buf: *OdbList<u8>, max_depth: usize): FindResult {
        let i: usize = 0;
        while (i < _.active_slot_indices.len) {
            const sidx = _.active_slot_indices.ptr[i];
            if (_.slots.ptr[sidx].isIndexLoaded()) {
                if (idx := _.slots.ptr[sidx].single_index) {
                    if (entry_idx := idx.lookup(id)) {
                        const off = idx.packOffsetAtIndex(entry_idx);
                        if (_.slots.ptr[sidx].ensurePackLoaded()) {
                            if (pk := _.slots.ptr[sidx].pack_data) {
                                let idx_copy = idx;
                                const pid = PackId.single(sidx).toIntrinsicPackId();
                                const res = pk.decodeObjectAt(off, out_buf, &idx_copy, pid, max_depth);
                                if (res.ok && res.found) {
                                    // Promote MRU pack slot to front for temporal locality.
                                    if (i > 0) {
                                        const tmp = _.active_slot_indices.ptr[0];
                                        _.active_slot_indices.ptr[0] = sidx;
                                        _.active_slot_indices.ptr[i] = tmp;
                                    }
                                    return res;
                                }
                            }
                        }
                    }
                }
            }
            i += 1;
        }
        return FindResult.miss();
    }

    /// Search active loaded pack slots for header of `id`.
    fn headerInLoadedPacks(*_, id: ObjectId): HeaderResult {
        let i: usize = 0;
        while (i < _.active_slot_indices.len) {
            const sidx = _.active_slot_indices.ptr[i];
            if (_.slots.ptr[sidx].isIndexLoaded()) {
                if (idx := _.slots.ptr[sidx].single_index) {
                    if (entry_idx := idx.lookup(id)) {
                        const off = idx.packOffsetAtIndex(entry_idx);
                        if (_.slots.ptr[sidx].ensurePackLoaded()) {
                            if (pk := _.slots.ptr[sidx].pack_data) {
                                let idx_copy = idx;
                                return pk.tryHeaderAt(off, &idx_copy);
                            }
                        }
                    }
                }
            }
            i += 1;
        }
        return HeaderResult.miss();
    }

    /// Check if `id` exists in any loaded pack or loose DB (with optional refresh on miss).
    pub fn containsWithOpts(*_, id: ObjectId, refresh: RefreshMode, ignore_replacements: bool): bool {
        const eff_id = _.applyReplacement(id, ignore_replacements);
        if (!_.initialized) {
            * = _.consolidateWithDiskState(false);
        }
        // Check loaded packs first.
        let i: usize = 0;
        while (i < _.active_slot_indices.len) {
            const sidx = _.active_slot_indices.ptr[i];
            if (_.slots.ptr[sidx].isIndexLoaded() && _.slots.ptr[sidx].contains(eff_id)) {
                return true;
            }
            i += 1;
        }
        // Check loose DBs (primary + alternates).
        i = 0;
        while (i < _.loose_dbs.len) {
            if (_.loose_dbs.ptr[i].contains(eff_id)) {
                return true;
            }
            i += 1;
        }
        // Load remaining unloaded pack indices lazily.
        while (_.loadOneIndex()) {
            i = 0;
            while (i < _.active_slot_indices.len) {
                const sidx = _.active_slot_indices.ptr[i];
                if (_.slots.ptr[sidx].isIndexLoaded() && _.slots.ptr[sidx].contains(eff_id)) {
                    return true;
                }
                i += 1;
            }
        }
        // Refresh from disk once if configured.
        if (refresh.shouldRefresh()) {
            const err = _.consolidateWithDiskState(false);
            if (err.isOk()) {
                while (_.loadOneIndex()) {}
                i = 0;
                while (i < _.active_slot_indices.len) {
                    const sidx = _.active_slot_indices.ptr[i];
                    if (_.slots.ptr[sidx].isIndexLoaded() && _.slots.ptr[sidx].contains(eff_id)) {
                        return true;
                    }
                    i += 1;
                }
                i = 0;
                while (i < _.loose_dbs.len) {
                    if (_.loose_dbs.ptr[i].contains(eff_id)) {
                        return true;
                    }
                    i += 1;
                }
            }
        }
        return false;
    }

    /// Find `id` across packs (MRU order) and loose DBs (primary + alternates), refreshing if needed.
    pub fn tryFindWithOpts(
        *_,
        id: ObjectId,
        out_buf: *OdbList<u8>,
        refresh: RefreshMode,
        ignore_replacements: bool,
        max_depth: usize,
    ): FindResult {
        const eff_id = _.applyReplacement(id, ignore_replacements);
        if (!_.initialized) {
            const init_err = _.consolidateWithDiskState(false);
            if (init_err.isErr()) return FindResult.failure(init_err);
        }

        // 1. Search already-loaded packs.
        const pack_res = _.findInLoadedPacks(eff_id, out_buf, max_depth);
        if (!pack_res.ok || pack_res.found) return pack_res;

        // 2. Search loose DBs (primary + alternates).
        let li: usize = 0;
        while (li < _.loose_dbs.len) {
            const lres = _.loose_dbs.ptr[li].tryFind(eff_id, out_buf);
            if (!lres.ok || lres.found) return lres;
            li += 1;
        }

        // 3. Load remaining pack indices lazily and retry.
        while (_.loadOneIndex()) {
            const retry_pack = _.findInLoadedPacks(eff_id, out_buf, max_depth);
            if (!retry_pack.ok || retry_pack.found) return retry_pack;
        }

        // 4. Refresh disk state once if RefreshMode allows.
        if (refresh.shouldRefresh()) {
            const ref_err = _.consolidateWithDiskState(false);
            if (ref_err.isErr()) return FindResult.failure(ref_err);
            while (_.loadOneIndex()) {}
            const after_pack = _.findInLoadedPacks(eff_id, out_buf, max_depth);
            if (!after_pack.ok || after_pack.found) return after_pack;
            li = 0;
            while (li < _.loose_dbs.len) {
                const lres = _.loose_dbs.ptr[li].tryFind(eff_id, out_buf);
                if (!lres.ok || lres.found) return lres;
                li += 1;
            }
        }

        return FindResult.miss();
    }

    /// Read header metadata of `id` across packs and loose DBs.
    pub fn tryHeaderWithOpts(*_, id: ObjectId, refresh: RefreshMode, ignore_replacements: bool): HeaderResult {
        const eff_id = _.applyReplacement(id, ignore_replacements);
        if (!_.initialized) {
            const init_err = _.consolidateWithDiskState(false);
            if (init_err.isErr()) return HeaderResult.failure(init_err);
        }

        const ph = _.headerInLoadedPacks(eff_id);
        if (!ph.ok || ph.found) return ph;

        let li: usize = 0;
        while (li < _.loose_dbs.len) {
            const lh = _.loose_dbs.ptr[li].tryHeader(eff_id);
            if (!lh.ok || lh.found) return lh;
            li += 1;
        }

        while (_.loadOneIndex()) {
            const ph2 = _.headerInLoadedPacks(eff_id);
            if (!ph2.ok || ph2.found) return ph2;
        }

        if (refresh.shouldRefresh()) {
            const ref_err = _.consolidateWithDiskState(false);
            if (ref_err.isErr()) return HeaderResult.failure(ref_err);
            while (_.loadOneIndex()) {}
            const ph3 = _.headerInLoadedPacks(eff_id);
            if (!ph3.ok || ph3.found) return ph3;
            li = 0;
            while (li < _.loose_dbs.len) {
                const lh = _.loose_dbs.ptr[li].tryHeader(eff_id);
                if (!lh.ok || lh.found) return lh;
                li += 1;
            }
        }

        return HeaderResult.miss();
    }

    /// Write an object to the primary loose object database.
    pub fn writeBuf(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        if (!_.initialized) {
            const err = _.consolidateWithDiskState(false);
            if (err.isErr()) return WriteResult.failure(err);
        }
        if (_.loose_dbs.len == 0) {
            return WriteResult.failure(OdbError.fail(OdbErrorKind.Io, "Primary loose object database not initialized"));
        }
        return _.loose_dbs.ptr[0].writeBuf(kind, payload);
    }

    pub fn write(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        return _.writeBuf(kind, payload);
    }

    pub fn writeBufWithKnownId(*_, kind: ObjectKind, payload: []const u8, id: ObjectId): WriteResult {
        if (!_.initialized) {
            const err = _.consolidateWithDiskState(false);
            if (err.isErr()) return WriteResult.failure(err);
        }
        if (_.loose_dbs.len == 0) {
            return WriteResult.failure(OdbError.fail(OdbErrorKind.Io, "Primary loose object database not initialized"));
        }
        return _.loose_dbs.ptr[0].writeBufWithKnownId(kind, payload, id);
    }

    /// Iterate all deduplicated `ObjectId`s across all loaded pack indices and loose DBs.
    pub fn iter(*_): DynamicIter {
        * = _.loadAllIndices();
        let out = DynamicIter.empty();

        // Pack entries first
        let i: usize = 0;
        while (i < _.active_slot_indices.len) {
            const sidx = _.active_slot_indices.ptr[i];
            if (idx := _.slots.ptr[sidx].single_index) {
                let ei: usize = 0;
                while (ei < idx.entries.len) {
                    pushUniqueOid(&out.ids, idx.entries.ptr[ei].oid);
                    ei += 1;
                }
            } else if (midx := _.slots.ptr[sidx].multi_index) {
                let ei: usize = 0;
                while (ei < midx.entries.len) {
                    pushUniqueOid(&out.ids, midx.entries.ptr[ei].oid);
                    ei += 1;
                }
            }
            i += 1;
        }

        // Loose DB entries
        let li: usize = 0;
        while (li < _.loose_dbs.len) {
            let lit = _.loose_dbs.ptr[li].iter();
            while (oid := lit.next()) {
                pushUniqueOid(&out.ids, oid);
            }
            lit.deinit();
            li += 1;
        }
        return out;
    }

    /// Return the total number of packed objects across all active pack indices.
    pub fn packedObjectCount(*_): u64 {
        * = _.loadAllIndices();
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.active_slot_indices.len) {
            const sidx = _.active_slot_indices.ptr[i];
            total += @as(u64, _.slots.ptr[sidx].numObjects());
            i += 1;
        }
        return total;
    }

    /// Look up `prefix` across all pack indices and loose DBs (primary + alternates).
    pub fn lookupPrefix(*_, prefix: Prefix, candidates: (*OdbList<ObjectId>)?, refresh: RefreshMode): DisambiguationResult {
        if (!_.initialized || refresh.shouldRefresh()) {
            const err = _.consolidateWithDiskState(false);
            if (err.isErr()) return DisambiguationResult.failure(err);
        }
        while (_.loadOneIndex()) {}

        let unique_cand: ObjectId? = null;

        // 1. Search all active pack slots
        let i: usize = 0;
        while (i < _.active_slot_indices.len) {
            const sidx = _.active_slot_indices.ptr[i];
            const res = _.slots.ptr[sidx].lookupPrefix(prefix, candidates);
            if (candidates == null) {
                if (res.status == DisambiguationStatus.Ambiguous) {
                    return DisambiguationResult.ambiguous();
                }
                if (res.status == DisambiguationStatus.Unique) {
                    if (prev := unique_cand) {
                        if (!prev.eql(res.id)) {
                            return DisambiguationResult.ambiguous();
                        }
                    } else {
                        unique_cand = res.id;
                    }
                }
            }
            i += 1;
        }

        // 2. Search all loose DBs
        let li: usize = 0;
        while (li < _.loose_dbs.len) {
            const lres = _.loose_dbs.ptr[li].lookupPrefix(prefix, candidates);
            if (lres.status == LoosePrefixStatus.Error) {
                return DisambiguationResult.failure(lres.err);
            }
            if (candidates == null) {
                if (lres.status == LoosePrefixStatus.Ambiguous) {
                    return DisambiguationResult.ambiguous();
                }
                if (lres.status == LoosePrefixStatus.Unique) {
                    if (prev := unique_cand) {
                        if (!prev.eql(lres.id)) {
                            return DisambiguationResult.ambiguous();
                        }
                    } else {
                        unique_cand = lres.id;
                    }
                }
            }
            li += 1;
        }

        if (cands := candidates) {
            if (cands.len == 0) return DisambiguationResult.notFound();
            if (cands.len == 1) return DisambiguationResult.uniquePrefix(cands.ptr[0], prefix);
            return DisambiguationResult.ambiguous();
        }
        if (oid := unique_cand) {
            return DisambiguationResult.uniquePrefix(oid, prefix);
        }
        return DisambiguationResult.notFound();
    }

    /// Increment `candidate.hex_len` until it uniquely identifies a single object in the store
    /// (mirrors `Handle::disambiguate_prefix`).
    pub fn disambiguatePrefix(*_, candidate_in: PrefixCandidate, refresh: RefreshMode): DisambiguationResult {
        const oid_target = candidate_in.id;
        let cur_hex_len: usize = candidate_in.hexLen();
        const max_hex_len = oid_target.kind().lenInHex();
        if (cur_hex_len == max_hex_len) {
            if (_.containsWithOpts(oid_target, refresh, false)) {
                return DisambiguationResult.uniquePrefix(oid_target, Prefix.fromObjectId(oid_target));
            }
            return DisambiguationResult.notFound();
        }

        while (cur_hex_len < max_hex_len) {
            const pfx = Prefix.new(oid_target, cur_hex_len).value;
            const res = _.lookupPrefix(pfx, null, refresh);
            if (res.status == DisambiguationStatus.Unique) {
                return DisambiguationResult.uniquePrefix(res.id, pfx);
            }
            if (res.status == DisambiguationStatus.NotFound || res.status == DisambiguationStatus.Error) {
                return res;
            }
            cur_hex_len += 1;
        }
        return DisambiguationResult.uniquePrefix(oid_target, Prefix.fromObjectId(oid_target));
    }

    /// Collect runtime metrics snapshot of the store (mirrors `Store::metrics`).
    pub fn metrics(): Metrics {
        let m = Metrics.zero();
        m.num_handles = _.num_handles_stable + _.num_handles_unstable;
        m.num_refreshes = _.num_disk_state_consolidation;
        m.loose_dbs = _.loose_dbs.len;

        let i: usize = 0;
        while (i < _.active_slot_indices.len) {
            const sidx = _.active_slot_indices.ptr[i];
            const slot = _.slots.ptr[sidx];
            if (slot.kind == PackSlotKind.SingleIndex) {
                m.known_reachable_indices += 1;
                m.known_packs += 1;
                if (slot.isIndexLoaded()) m.open_reachable_indices += 1;
                if (slot.isPackLoaded()) m.open_reachable_packs += 1;
            } else if (slot.kind == PackSlotKind.MultiIndex) {
                m.known_reachable_indices += 1;
                if (slot.isIndexLoaded()) m.open_reachable_indices += 1;
                if (midx := slot.multi_index) {
                    m.known_packs += @as(usize, midx.numPacks());
                }
            }
            i += 1;
        }

        i = 0;
        while (i < _.slots.len) {
            const slot = _.slots.ptr[i];
            if (slot.isEmpty()) {
                m.unused_slots += 1;
            } else if (slot.isDisposable()) {
                m.unreachable_indices += 1;
                if (slot.isPackLoaded()) {
                    m.unreachable_packs += 1;
                }
            }
            i += 1;
        }
        return m;
    }

    /// Inspect structural elements (loose DBs and pack/multi-pack indices) of the store
    /// (mirrors `Store::structure`).
    pub fn structure(*_): StructureResult {
        if (!_.initialized) {
            const err = _.consolidateWithDiskState(false);
            if (err.isErr()) return StructureResult.failure(err);
        }
        let records = OdbList<StructureRecord>.new();

        let li: usize = 0;
        while (li < _.loose_dbs.len) {
            let lit = _.loose_dbs.ptr[li].iter();
            const cnt = lit.count();
            lit.deinit();
            records.push(StructureRecord.looseDb(_.loose_dbs.ptr[li].getPath(), cnt));
            li += 1;
        }

        let i: usize = 0;
        while (i < _.active_slot_indices.len) {
            const sidx = _.active_slot_indices.ptr[i];
            const slot = _.slots.ptr[sidx];
            const st = if (slot.isDisposable()) IndexState.Disposable else if (slot.isIndexLoaded()) IndexState.Loaded else IndexState.Unloaded;
            if (slot.kind == PackSlotKind.SingleIndex) {
                records.push(StructureRecord.packIndex(slot.index_path, st));
            } else if (slot.kind == PackSlotKind.MultiIndex) {
                records.push(StructureRecord.multiIndex(slot.index_path, st));
            } else {
                records.push(StructureRecord.emptySlot());
            }
            i += 1;
        }
        return StructureResult.success(records);
    }

    /// Return the paths of all resolved alternate object databases (excluding primary)
    /// (mirrors `Store::alternate_db_paths`).
    pub fn alternateDbPaths(*_): AlternatePathsResult {
        if (!_.initialized) {
            const err = _.consolidateWithDiskState(false);
            if (err.isErr()) return AlternatePathsResult.failure(err);
        }
        let out = OdbList<[]u8>.new();
        let i: usize = 1;
        while (i < _.loose_dbs.len) {
            out.push(dupBytes(_.loose_dbs.ptr[i].getPath()));
            i += 1;
        }
        return AlternatePathsResult.success(out);
    }

    /// Verify integrity of all loose object stores (including alternates) and all active pack indices
    /// (mirrors `Store::verify_integrity`).
    pub fn verifyIntegrity(*_): IntegrityOutcome {
        if (!_.initialized) {
            const err = _.consolidateWithDiskState(false);
            if (err.isErr()) return IntegrityOutcome.failure(err);
        }

        let loose_stats = OdbList<LooseIntegrityStats>.new();
        let index_stats = OdbList<IndexIntegrityStats>.new();

        // 1. Verify active pack indices & packs
        let i: usize = 0;
        while (i < _.active_slot_indices.len) {
            const sidx = _.active_slot_indices.ptr[i];
            const loaded = _.slots.ptr[sidx].ensureIndexLoaded();
            if (!loaded) {
                loose_stats.deinit();
                index_stats.deinit();
                return IntegrityOutcome.failure(
                    OdbError.fail(OdbErrorKind.CorruptPackIndex, "Could not load pack index for verification"),
                );
            }
            let pstats = PackTraverseStats.zero();
            if (idx := _.slots.ptr[sidx].single_index) {
                const has_pack = _.slots.ptr[sidx].ensurePackLoaded();
                if (has_pack) {
                    if (pk := _.slots.ptr[sidx].pack_data) {
                        let buf = OdbList<u8>.new();
                        let idx_copy = idx;
                        let ei: usize = 0;
                        while (ei < idx.entries.len) {
                            const ent = idx.entries.ptr[ei];
                            const decoded_obj = pk.decodeObjectAt(ent.pack_offset, &buf, &idx_copy, @as(u32, @truncate(sidx)), DEFAULT_MAX_RECURSION_DEPTH);
                            if (!decoded_obj.ok || !decoded_obj.found) {
                                buf.deinit();
                                loose_stats.deinit();
                                index_stats.deinit();
                                return IntegrityOutcome.failure(decoded_obj.err);
                            }
                            const actual = computeObjectId(_.object_hash, decoded_obj.data.kind, decoded_obj.data.data);
                            if (!actual.eql(ent.oid)) {
                                buf.deinit();
                                loose_stats.deinit();
                                index_stats.deinit();
                                return IntegrityOutcome.failure(
                                    OdbError.fail(OdbErrorKind.HashMismatch, "Packed object hash mismatch during verification"),
                                );
                            }
                            pstats.recordObject(decoded_obj.data.kind, @as(u64, decoded_obj.data.data.len), 0);
                            ei += 1;
                        }
                        buf.deinit();
                    }
                } else {
                    pstats.num_objects = idx.entries.len;
                }
                index_stats.push(IndexIntegrityStats.new(_.slots.ptr[sidx].index_path, false, pstats));
            } else if (midx := _.slots.ptr[sidx].multi_index) {
                pstats.num_objects = midx.entries.len;
                index_stats.push(IndexIntegrityStats.new(_.slots.ptr[sidx].index_path, true, pstats));
            }
            i += 1;
        }

        // 2. Verify all loose object stores (primary + alternates)
        let li: usize = 0;
        while (li < _.loose_dbs.len) {
            const vres = _.loose_dbs.ptr[li].verifyIntegrity();
            if (!vres.ok) {
                loose_stats.deinit();
                index_stats.deinit();
                return IntegrityOutcome.failure(vres.err);
            }
            loose_stats.push(vres.stats);
            li += 1;
        }

        return IntegrityOutcome.success(loose_stats, index_stats);
    }
}

/// Thread-local handle to a dynamic `Store` with configurable `RefreshMode`,
/// replacement toggle, and optional object/pack LRU caches
/// (mirrors `gix_odb::store::Handle` / `gix_odb::Handle`).
pub struct Handle {
    pub store: *Store,
    pub refresh: RefreshMode,
    pub max_recursion_depth: usize,
    pub ignore_replacements: bool,
    pub loose_compression: CompressionLevel,
    pub shared_repository_permissions: SharedPermissions,
    pub object_cache_enabled: bool,
    pub pack_cache_enabled: bool,
    pub object_cache: ObjectCache,
    pub pack_cache: PackCache,
    pub cached_packed_object_count: u64?,

    pub fn deinit(*_) {
        if (_.store.num_handles_unstable > 0) {
            _.store.num_handles_unstable -= 1;
        }
        _.object_cache.deinit();
        _.pack_cache.deinit();
    }

    pub fn refreshMode(): RefreshMode {
        return _.refresh;
    }

    pub fn setRefreshMode(*_, mode: RefreshMode) {
        _.refresh = mode;
    }

    pub fn refreshNever(*_) {
        _.refresh = RefreshMode.Never;
    }

    pub fn setObjectCache(*_, max_bytes: usize, max_entries: usize) {
        _.object_cache.deinit();
        _.object_cache = ObjectCache.new(max_bytes, max_entries);
        _.object_cache_enabled = true;
    }

    pub fn setPackCache(*_, max_bytes: usize, max_entries: usize) {
        _.pack_cache.deinit();
        _.pack_cache = PackCache.new(max_bytes, max_entries);
        _.pack_cache_enabled = true;
    }

    pub fn unsetObjectCache(*_) {
        _.object_cache.clear();
        _.object_cache_enabled = false;
    }

    pub fn unsetPackCache(*_) {
        _.pack_cache.clear();
        _.pack_cache_enabled = false;
    }

    pub fn hasObjectCache(): bool {
        return _.object_cache_enabled;
    }

    pub fn hasPackCache(): bool {
        return _.pack_cache_enabled;
    }

    pub fn objectCacheStats(): CacheStats {
        return _.object_cache.stats();
    }

    pub fn packCacheStats(): CacheStats {
        return _.pack_cache.stats();
    }

    pub fn contains(*_, id: ObjectId): bool {
        if (_.object_cache_enabled && _.object_cache.contains(id)) {
            return true;
        }
        return _.store.containsWithOpts(id, _.refresh, _.ignore_replacements);
    }

    pub fn exists(*_, id: ObjectId): bool {
        return _.contains(id);
    }

    pub fn existsWithoutRefresh(*_, id: ObjectId): bool {
        if (_.object_cache_enabled && _.object_cache.contains(id)) {
            return true;
        }
        return _.store.containsWithOpts(id, RefreshMode.Never, _.ignore_replacements);
    }

    pub fn tryFind(*_, id: ObjectId, out_buf: *OdbList<u8>): FindResult {
        if (_.object_cache_enabled) {
            if (cached_kind := _.object_cache.get(id, out_buf)) {
                return FindResult.hit(Data.new(cached_kind, id.kind(), out_buf.asSlice()), null);
            }
        }
        const res = _.store.tryFindWithOpts(id, out_buf, _.refresh, _.ignore_replacements, _.max_recursion_depth);
        if (res.ok && res.found && _.object_cache_enabled) {
            _.object_cache.put(id, res.data.kind, res.data.data);
        }
        return res;
    }

    pub fn find(*_, id: ObjectId, out_buf: *OdbList<u8>): FindResult {
        const res = _.tryFind(id, out_buf);
        if (!res.ok) return res;
        if (!res.found) {
            return FindResult.failure(OdbError.fail(OdbErrorKind.NotFound, "Object not found in dynamic store"));
        }
        return res;
    }

    pub fn tryHeader(*_, id: ObjectId): HeaderResult {
        return _.store.tryHeaderWithOpts(id, _.refresh, _.ignore_replacements);
    }

    pub fn header(*_, id: ObjectId): HeaderResult {
        const res = _.tryHeader(id);
        if (!res.ok) return res;
        if (!res.found) {
            return HeaderResult.failure(OdbError.fail(OdbErrorKind.NotFound, "Object header not found in dynamic store"));
        }
        return res;
    }

    pub fn writeBuf(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        return _.store.writeBuf(kind, payload);
    }

    pub fn write(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        return _.store.write(kind, payload);
    }

    pub fn writeBufWithKnownId(*_, kind: ObjectKind, payload: []const u8, id: ObjectId): WriteResult {
        return _.store.writeBufWithKnownId(kind, payload, id);
    }

    pub fn iter(*_): DynamicIter {
        return _.store.iter();
    }

    pub fn lookupPrefix(*_, prefix: Prefix, candidates: (*OdbList<ObjectId>)?): DisambiguationResult {
        return _.store.lookupPrefix(prefix, candidates, _.refresh);
    }

    pub fn disambiguatePrefix(*_, candidate: PrefixCandidate): DisambiguationResult {
        return _.store.disambiguatePrefix(candidate, _.refresh);
    }

    pub fn packedObjectCount(*_): u64 {
        if (cnt := _.cached_packed_object_count) {
            return cnt;
        }
        const cnt = _.store.packedObjectCount();
        _.cached_packed_object_count = cnt;
        return cnt;
    }

    pub fn metrics(): Metrics {
        return _.store.metrics();
    }

    pub fn structure(*_): StructureResult {
        return _.store.structure();
    }

    pub fn verifyIntegrity(*_): IntegrityOutcome {
        return _.store.verifyIntegrity();
    }
}

/// Open a dynamic Git object database `Store` at `objects_dir` with default options
/// (mirrors `gix_odb::at`).
pub fn at(objects_dir: []const u8, object_hash: HashKind): StoreInitResult {
    return Store.at(objects_dir, object_hash);
}

/// Open a dynamic Git object database `Store` at `objects_dir` with explicit replacements and options
/// (mirrors `gix_odb::at_opts`).
pub fn atOpts(
    objects_dir: []const u8,
    object_hash: HashKind,
    replacements: []const Replacement,
    options: InitOptions,
): StoreInitResult {
    return Store.atOpts(objects_dir, object_hash, replacements, options);
}
