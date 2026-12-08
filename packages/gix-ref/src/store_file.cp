// Loose & overlay file reference store, lookup, peeling, and sorted iterators.
// 1:1 port of `gix-ref/src/store/file/{mod,find,packed,overlay_iter,raw_ext}.rs`,
// `loose/iter.rs`, and `store/general/**`.

const std = @import("std");
import { Kind as HashKind, ObjectId, Ordering, compareBytes } from "gix-hash";
import { ObjectKind, TagRefIter, MemoryObjectStore } from "gix-object";
import { SignatureRef } from "gix-actor";
import {
    ByteBuf,
    RefList,
    SharedPermissions,
    DirEntryInfo,
    appendSlice,
    isRegularFile,
    isDirectory,
    fileMtimeNanos,
    readFileToBuf,
    readDirEntries,
} from "./buf.cp";
import {
    CategoryKind,
    PartialNameRef,
    isPseudoRef,
    validateReferenceNamePartial,
    isWindowsDeviceComponent,
} from "./name.cp";
import { FullName, FullNameRef } from "./fullname.cp";
import { Namespace } from "./namespace.cp";
import { Kind, Target, decodeLooseTarget } from "./target.cp";
import { Reference, LooseReference } from "./raw.cp";
import {
    PackedBuffer,
    PackedIter,
    PackedReferenceResult,
    transformFullNameForLookup,
} from "./store_packed.cp";
import {
    WriteReflog,
    ReflogError,
    ForwardLogIter,
    ReverseLogIter,
    openForwardLogIter,
    openReverseLogIter,
    createOrAppendReflog,
} from "./store_log.cp";

/// Maximum symbolic reference indirection depth before aborting.
pub const MAX_REF_DEPTH: usize = 5;

/// Default mmap threshold for packed-refs (32 KiB).
pub const DEFAULT_PACKED_MMAP_THRESHOLD: u64 = 32 * 1024;

/// Options for initializing a `FileStore` (`gix_ref::store::init::Options`).
pub struct InitOptions {
    pub write_reflog: WriteReflog = WriteReflog.Normal;
    pub precompose_unicode: bool = false;
    pub prohibit_windows_device_names: bool = false;
    pub object_hash: HashKind = HashKind.Sha1;
    pub shared_repository_permissions: SharedPermissions = SharedPermissions.umask();

    pub static fn default(): InitOptions { return InitOptions {}; }
}

/// Error kind for `FileStore` operations.
pub enum StoreErrorKind {
    None,
    NotFound,
    InvalidRefName,
    ReferenceDecode,
    SymbolicCycle,
    DepthLimitExceeded,
    ObjectNotFound,
    TagDecodeError,
    ReservedWindowsDeviceName,
    PackedError,
    IoError,
    OutOfMemory,
}

/// Detailed error from `FileStore` lookup, follow, peel, or iteration.
pub struct StoreError {
    pub kind: StoreErrorKind = StoreErrorKind.None;
    pub message: []const u8 = "";

    pub static fn ok(): StoreError { return StoreError {}; }
    pub static fn make(kind: StoreErrorKind, msg: []const u8): StoreError {
        return StoreError { kind: kind, message: msg };
    }
    pub static fn notFound(): StoreError {
        return StoreError { kind: StoreErrorKind.NotFound, message: "Reference not found" };
    }

    pub fn isOk(): bool { return _.kind == StoreErrorKind.None; }
    pub fn isErr(): bool { return _.kind != StoreErrorKind.None; }
    pub fn isNotFound(): bool { return _.kind == StoreErrorKind.NotFound; }
}

/// Result of finding a `Reference`.
pub struct FindResult {
    pub ok: bool = false;
    pub found: bool = false;
    pub value: Reference = Reference {},
    pub err: StoreError = StoreError {},

    pub static fn some(r: Reference): FindResult {
        return FindResult { ok: true, found: true, value: r, err: StoreError.ok() };
    }
    pub static fn none(): FindResult {
        return FindResult { ok: true, found: false, value: Reference {}, err: StoreError.ok() };
    }
    pub static fn failure(e: StoreError): FindResult {
        return FindResult { ok: false, found: false, value: Reference {}, err: e };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
    pub fn deinit(*_) { if (_.ok && _.found) _.value.deinit(); }
}

/// Result of finding a `LooseReference`.
pub struct LooseFindResult {
    pub ok: bool = false;
    pub found: bool = false;
    pub value: LooseReference = LooseReference {},
    pub err: StoreError = StoreError {},

    pub static fn some(r: LooseReference): LooseFindResult {
        return LooseFindResult { ok: true, found: true, value: r, err: StoreError.ok() };
    }
    pub static fn none(): LooseFindResult {
        return LooseFindResult { ok: true, found: false, value: LooseReference {}, err: StoreError.ok() };
    }
    pub static fn failure(e: StoreError): LooseFindResult {
        return LooseFindResult { ok: false, found: false, value: LooseReference {}, err: e };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
    pub fn deinit(*_) { if (_.ok && _.found) _.value.deinit(); }
}

/// Result of following or peeling a reference to an `ObjectId`.
pub struct PeelResult {
    pub ok: bool = false;
    pub value: ObjectId = ObjectId.nullSha1(),
    pub err: StoreError = StoreError {},

    pub static fn success(oid_in: ObjectId): PeelResult {
        return PeelResult { ok: true, value: oid_in, err: StoreError.ok() };
    }
    pub static fn failure(e: StoreError): PeelResult {
        return PeelResult { ok: false, value: ObjectId.nullSha1(), err: e };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
}

/// Resolved base directory and relative reference name pair.
pub struct BaseAndRelativeName {
    pub base_dir: ByteBuf = ByteBuf.new(),
    pub relative_name: ByteBuf = ByteBuf.new(),

    pub fn deinit(*_) {
        _.base_dir.deinit();
        _.relative_name.deinit();
    }
}

/// A loose-ref file path and validated name discovered during sorted traversal.
pub struct LooseEntry {
    pub path: ByteBuf = ByteBuf.new(),
    pub name: FullName = FullName {},

    pub fn deinit(*_) {
        _.path.deinit();
        _.name.deinit();
    }
}

/// A collected, lexicographically sorted walk over loose references in a directory tree.
pub struct SortedLoosePaths {
    pub entries: RefList<LooseEntry> = RefList<LooseEntry>.new(),
    pub cursor: usize = 0;

    pub static fn collect(
        start_dir: []const u8,
        base_dir: []const u8,
        prefix: ([]const u8)?,
        suffix: ([]const u8)?,
        skip_worktree_private: bool,
    ): SortedLoosePaths {
        let out = SortedLoosePaths {
            entries: RefList<LooseEntry>.new(),
            cursor: 0,
        };
        if (!isDirectory(start_dir)) {
            return out;
        }
        let rel_prefix = ByteBuf.new();
        defer rel_prefix.deinit();
        if (start_dir.len > base_dir.len && std.mem.startsWith(u8, start_dir, base_dir)) {
            let tail = start_dir[base_dir.len..start_dir.len];
            while (tail.len > 0 && tail[0] == '/') {
                tail = tail[1..tail.len];
            }
            appendSlice(&rel_prefix, tail);
            if (rel_prefix.len > 0 && rel_prefix.asSlice()[rel_prefix.len - 1] != '/') {
                rel_prefix.push('/');
            }
        }

        walkLooseDir(
            start_dir,
            rel_prefix.asSlice(),
            prefix,
            suffix,
            skip_worktree_private,
            &out.entries,
        );
        sortLooseEntries(&out.entries);
        return out;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (e := _.entries.getPtr(i)) e.deinit();
            i += 1;
        }
        _.entries.deinit();
    }

    pub fn peekName(*_): FullNameRef? {
        if (_.cursor >= _.entries.len) return null;
        if (e := _.entries.getPtr(_.cursor)) {
            return e.name.asRef();
        }
        return null;
    }

    pub fn peekEntry(*_): (*LooseEntry)? {
        if (_.cursor >= _.entries.len) return null;
        return _.entries.getPtr(_.cursor);
    }

    pub fn advance(*_) {
        if (_.cursor < _.entries.len) _.cursor += 1;
    }

    pub fn remaining(): usize {
        if (_.cursor >= _.entries.len) return 0;
        return _.entries.len - _.cursor;
    }
}

fn walkLooseDir(
    dir_path: []const u8,
    rel_prefix: []const u8,
    prefix: ([]const u8)?,
    suffix: ([]const u8)?,
    skip_worktree_private: bool,
    out: *RefList<LooseEntry>,
) {
    let listing = RefList<DirEntryInfo>.new();
    defer {
        let k: usize = 0;
        while (k < listing.len) {
            if (item := listing.getPtr(k)) item.deinit();
            k += 1;
        }
        listing.deinit();
    }
    if (!readDirEntries(dir_path, &listing)) return;

    let i: usize = 0;
    while (i < listing.len) {
        const entry = listing.getPtr(i).?;
        if (entry.isDir()) {
            if (suffix != null) {
                i += 1;
                continue;
            }
            let next_rel = ByteBuf.fromSlice(rel_prefix);
            defer next_rel.deinit();
            next_rel.pushSlice(entry.name.asSlice());
            next_rel.push('/');
            walkLooseDir(
                entry.full_path.asSlice(),
                next_rel.asSlice(),
                prefix,
                suffix,
                skip_worktree_private,
                out,
            );
        } else if (entry.isFile()) {
            let ref_name_buf = ByteBuf.fromSlice(rel_prefix);
            ref_name_buf.pushSlice(entry.name.asSlice());
            const name_slice = ref_name_buf.asSlice();

            if (pfx := prefix) {
                if (!std.mem.startsWith(u8, name_slice, pfx)) {
                    ref_name_buf.deinit();
                    i += 1;
                    continue;
                }
            }
            if (sfx := suffix) {
                if (!std.mem.endsWith(u8, name_slice, sfx)) {
                    ref_name_buf.deinit();
                    i += 1;
                    continue;
                }
            }
            const valid = validateReferenceNamePartial(name_slice);
            if (!valid.ok) {
                ref_name_buf.deinit();
                i += 1;
                continue;
            }
            if (skip_worktree_private) {
                const fnr = FullNameRef.newUnchecked(name_slice);
                if (cat := fnr.category()) {
                    if (cat.isWorktreePrivate()) {
                        ref_name_buf.deinit();
                        i += 1;
                        continue;
                    }
                }
            }

            out.push(LooseEntry {
                path: ByteBuf.fromSlice(entry.full_path.asSlice()),
                name: FullName { inner: ref_name_buf },
            });
        }
        i += 1;
    }
}

fn sortLooseEntries(entries: *RefList<LooseEntry>) {
    if (entries.len <= 1) return;
    let i: usize = 1;
    while (i < entries.len) {
        let j = i;
        while (j > 0) {
            const a = entries.get(j - 1).?;
            const b = entries.get(j).?;
            if (compareBytes(a.name.asBstr(), b.name.asBstr()) == Ordering.Greater) {
                entries.set(j - 1, b);
                entries.set(j, a);
                j -= 1;
            } else {
                break;
            }
        }
        i += 1;
    }
}

/// Overlay iterator merging loose references and packed references in sorted order.
pub struct LooseThenPacked {
    pub object_hash: HashKind = HashKind.Sha1;
    pub namespace: Namespace? = null;
    pub iter_git_dir: SortedLoosePaths = SortedLoosePaths {},
    pub has_common_dir: bool = false;
    pub iter_common_dir: SortedLoosePaths = SortedLoosePaths {},
    pub has_packed: bool = false;
    pub iter_packed: PackedIter = PackedIter {},
    pub next_packed: PackedReferenceResult? = null;
    pub scratch_buf: ByteBuf = ByteBuf.new(),

    pub fn deinit(*_) {
        _.iter_git_dir.deinit();
        if (_.has_common_dir) _.iter_common_dir.deinit();
        if (_.namespace != null) {
            _.namespace.?.deinit();
            _.namespace = null;
        }
        _.scratch_buf.deinit();
    }

    fn readLooseEntry(*_, entry: *LooseEntry): FindResult {
        if (!readFileToBuf(entry.path.asSlice(), &_.scratch_buf)) {
            return FindResult.failure(StoreError.make(StoreErrorKind.IoError, "Could not read loose reference"));
        }
        const decoded = decodeLooseTarget(_.scratch_buf.asSlice(), _.object_hash);
        if (!decoded.ok) {
            return FindResult.failure(
                StoreError.make(StoreErrorKind.ReferenceDecode, decoded.err.message),
            );
        }
        let r = Reference {
            name: entry.name.clone(),
            target: decoded.value,
            peeled: null,
        };
        if (ns := _.namespace) {
            r.stripNamespace(ns);
        }
        return FindResult.some(r);
    }

    fn takePacked(*_): FindResult {
        const cur_opt = _.next_packed;
        _.next_packed = if (_.has_packed) _.iter_packed.next() else null;
        const cur = cur_opt ?? return FindResult.none();
        if (!cur.ok) {
            return FindResult.failure(StoreError.make(StoreErrorKind.PackedError, cur.err.message));
        }
        let r = cur.value.toReference();
        if (ns := _.namespace) {
            r.stripNamespace(ns);
        }
        return FindResult.some(r);
    }

    pub fn next(*_): FindResult? {
        const git_name = _.iter_git_dir.peekName();
        const common_name: FullNameRef? = if (_.has_common_dir) _.iter_common_dir.peekName() else null;

        let loose_name: FullNameRef? = null;
        let loose_source: u8 = 0;
        if (gn := git_name) {
            if (cn := common_name) {
                const ord = compareBytes(gn.asBstr(), cn.asBstr());
                if (ord == Ordering.Less) {
                    loose_name = gn;
                    loose_source = 1;
                } else if (ord == Ordering.Equal) {
                    loose_name = gn;
                    loose_source = 3;
                } else {
                    loose_name = cn;
                    loose_source = 2;
                }
            } else {
                loose_name = gn;
                loose_source = 1;
            }
        } else if (cn := common_name) {
            loose_name = cn;
            loose_source = 2;
        }

        if (_.next_packed == null && loose_name == null) {
            return null;
        }

        if (np := _.next_packed) {
            if (!np.ok) {
                return _.takePacked();
            }
            if (ln := loose_name) {
                const ord = compareBytes(ln.asBstr(), np.value.name.asBstr());
                if (ord == Ordering.Less) {
                    return _.consumeLoose(loose_source);
                } else if (ord == Ordering.Equal) {
                    _.next_packed = if (_.has_packed) _.iter_packed.next() else null;
                    return _.consumeLoose(loose_source);
                } else {
                    return _.takePacked();
                }
            } else {
                return _.takePacked();
            }
        }

        return _.consumeLoose(loose_source);
    }

    fn consumeLoose(*_, source: u8): FindResult {
        if (source == 3) {
            const entry = _.iter_git_dir.peekEntry().?;
            const res = _.readLooseEntry(entry);
            _.iter_git_dir.advance();
            _.iter_common_dir.advance();
            return res;
        }
        if (source == 1) {
            const entry = _.iter_git_dir.peekEntry().?;
            const res = _.readLooseEntry(entry);
            _.iter_git_dir.advance();
            return res;
        }
        const entry = _.iter_common_dir.peekEntry().?;
        const res = _.readLooseEntry(entry);
        _.iter_common_dir.advance();
        return res;
    }
}

/// File-backed Git reference store (`gix_ref::file::Store`).
pub struct FileStore {
    pub alloc: std.mem.Allocator = std.heap.page_allocator;
    pub git_dir: ByteBuf = ByteBuf.new(),
    pub common_dir: ByteBuf = ByteBuf.new(),
    pub has_common_dir: bool = false;
    pub object_hash: HashKind = HashKind.Sha1;
    pub packed_buffer_mmap_threshold: u64 = DEFAULT_PACKED_MMAP_THRESHOLD;
    pub write_reflog: WriteReflog = WriteReflog.Normal;
    pub shared_repository_permissions: SharedPermissions = SharedPermissions.umask();
    pub namespace: Namespace? = null;
    pub prohibit_windows_device_names: bool = false;
    pub precompose_unicode: bool = false;
    pub cached_packed: PackedBuffer? = null;
    pub cached_packed_mtime: i128 = 0;

    pub static fn at(alloc: std.mem.Allocator, git_dir: []const u8, opts: InitOptions): FileStore {
        return FileStore {
            alloc: alloc,
            git_dir: ByteBuf.fromSlice(git_dir),
            common_dir: ByteBuf.new(),
            has_common_dir: false,
            object_hash: opts.object_hash,
            packed_buffer_mmap_threshold: DEFAULT_PACKED_MMAP_THRESHOLD,
            write_reflog: opts.write_reflog,
            shared_repository_permissions: opts.shared_repository_permissions,
            namespace: null,
            prohibit_windows_device_names: opts.prohibit_windows_device_names,
            precompose_unicode: opts.precompose_unicode,
            cached_packed: null,
            cached_packed_mtime: 0,
        };
    }

    pub static fn atLinkedWorktree(
        alloc: std.mem.Allocator,
        git_dir: []const u8,
        common_dir: []const u8,
        opts: InitOptions,
    ): FileStore {
        let store = FileStore.at(alloc, git_dir, opts);
        store.common_dir.pushSlice(common_dir);
        store.has_common_dir = true;
        return store;
    }

    pub fn deinit(*_) {
        _.git_dir.deinit();
        _.common_dir.deinit();
        if (_.namespace != null) {
            _.namespace.?.deinit();
            _.namespace = null;
        }
        if (_.cached_packed != null) {
            _.cached_packed.?.deinit();
            _.cached_packed = null;
        }
    }

    pub fn setNamespace(*_, ns: Namespace?) {
        if (_.namespace != null) {
            _.namespace.?.deinit();
            _.namespace = null;
        }
        _.namespace = ns;
    }

    pub fn gitDir(): []const u8 { return _.git_dir.asSlice(); }

    pub fn commonDir(): ([]const u8)? {
        if (_.has_common_dir) return _.common_dir.asSlice();
        return null;
    }

    pub fn commonDirResolved(): []const u8 {
        if (_.has_common_dir) return _.common_dir.asSlice();
        return _.git_dir.asSlice();
    }

    pub fn setPackedBufferMmapThreshold(*_, bytes: u64): u64 {
        const prev = _.packed_buffer_mmap_threshold;
        _.packed_buffer_mmap_threshold = bytes;
        return prev;
    }

    pub fn packedRefsPath(): ByteBuf {
        let out = ByteBuf.fromSlice(_.commonDirResolved());
        if (out.len > 0 && out.asSlice()[out.len - 1] != '/') {
            out.push('/');
        }
        out.pushSlice("packed-refs");
        return out;
    }

    pub fn refreshPackedBuffer(*_): StoreError {
        let ppath = _.packedRefsPath();
        defer ppath.deinit();

        if (!isRegularFile(ppath.asSlice())) {
            if (_.cached_packed != null) {
                _.cached_packed.?.deinit();
                _.cached_packed = null;
            }
            _.cached_packed_mtime = 0;
            return StoreError.ok();
        }

        const mtime = fileMtimeNanos(ppath.asSlice()) ?? 0;
        if (_.cached_packed != null && mtime == _.cached_packed_mtime && mtime != 0) {
            return StoreError.ok();
        }

        const opened = PackedBuffer.open(ppath.asSlice(), _.object_hash);
        if (!opened.ok) {
            return StoreError.make(StoreErrorKind.PackedError, opened.err.message);
        }
        if (_.cached_packed != null) {
            _.cached_packed.?.deinit();
            _.cached_packed = null;
        }
        _.cached_packed = opened.value;
        _.cached_packed_mtime = mtime;
        return StoreError.ok();
    }

    pub fn cachedPackedBuffer(): (*const PackedBuffer)? {
        if (_.cached_packed != null) {
            return &_.cached_packed.?;
        }
        return null;
    }

    pub fn toBaseDirAndRelativeName(name: FullNameRef, is_reflog: bool): BaseAndRelativeName {
        const commondir = _.commonDirResolved();
        let out = BaseAndRelativeName {};
        const cs_opt = name.categoryAndShortName();
        if (cs_opt == null) {
            out.base_dir.pushSlice(commondir);
            out.relative_name.pushSlice(name.asBstr());
            return out;
        }
        const cs = cs_opt.?;
        switch (cs.category.kind) {
            CategoryKind.LinkedPseudoRef => {
                if (is_reflog) {
                    out.base_dir.pushSlice(commondir);
                    out.base_dir.pushSlice("/worktrees/");
                    out.base_dir.pushSlice(cs.category.worktree_name);
                    out.relative_name.pushSlice(cs.short_name);
                } else {
                    out.base_dir.pushSlice(commondir);
                    out.relative_name.pushSlice(name.asBstr());
                }
            },
            CategoryKind.Tag,
            CategoryKind.LocalBranch,
            CategoryKind.RemoteBranch,
            CategoryKind.Note => {
                out.base_dir.pushSlice(commondir);
                out.relative_name.pushSlice(name.asBstr());
            },
            CategoryKind.MainRef, CategoryKind.MainPseudoRef => {
                out.base_dir.pushSlice(commondir);
                out.relative_name.pushSlice(cs.short_name);
            },
            CategoryKind.LinkedRef => {
                const sn_ref = FullNameRef.newUnchecked(cs.short_name);
                let is_private = false;
                if (sn_cat := sn_ref.category()) {
                    is_private = sn_cat.isWorktreePrivate();
                }
                if (is_private) {
                    if (is_reflog) {
                        out.base_dir.pushSlice(commondir);
                        out.base_dir.pushSlice("/worktrees/");
                        out.base_dir.pushSlice(cs.category.worktree_name);
                        out.relative_name.pushSlice(cs.short_name);
                    } else {
                        out.base_dir.pushSlice(commondir);
                        out.relative_name.pushSlice(name.asBstr());
                    }
                } else {
                    out.base_dir.pushSlice(commondir);
                    out.relative_name.pushSlice(cs.short_name);
                }
            },
            CategoryKind.PseudoRef,
            CategoryKind.Bisect,
            CategoryKind.Rewritten,
            CategoryKind.WorktreePrivate => {
                out.base_dir.pushSlice(_.git_dir.asSlice());
                out.relative_name.pushSlice(name.asBstr());
            },
        }
        return out;
    }

    pub fn referencePath(name: FullNameRef): ByteBuf {
        let br = _.toBaseDirAndRelativeName(name, false);
        defer br.deinit();
        let out = ByteBuf.fromSlice(br.base_dir.asSlice());
        if (out.len > 0 && out.asSlice()[out.len - 1] != '/') {
            out.push('/');
        }
        if (ns := _.namespace) {
            out.pushSlice(ns.asBstr());
        }
        out.pushSlice(br.relative_name.asSlice());
        return out;
    }

    pub fn reflogBaseAndRelativePath(name: FullNameRef): BaseAndRelativeName {
        let br = _.toBaseDirAndRelativeName(name, true);
        let logs_base = ByteBuf.fromSlice(br.base_dir.asSlice());
        if (logs_base.len > 0 && logs_base.asSlice()[logs_base.len - 1] != '/') {
            logs_base.push('/');
        }
        logs_base.pushSlice("logs");

        let rel = ByteBuf.new();
        if (ns := _.namespace) {
            rel.pushSlice(ns.asBstr());
        }
        rel.pushSlice(br.relative_name.asSlice());
        br.deinit();

        return BaseAndRelativeName {
            base_dir: logs_base,
            relative_name: rel,
        };
    }

    pub fn reflogPath(name: FullNameRef): ByteBuf {
        let br = _.reflogBaseAndRelativePath(name);
        defer br.deinit();
        let out = ByteBuf.fromSlice(br.base_dir.asSlice());
        out.push('/');
        out.pushSlice(br.relative_name.asSlice());
        return out;
    }

    pub fn checkWindowsDeviceName(name: FullNameRef): StoreError {
        if (!_.prohibit_windows_device_names) return StoreError.ok();
        let br = _.toBaseDirAndRelativeName(name, false);
        defer br.deinit();
        const rel = br.relative_name.asSlice();
        let start: usize = 0;
        let i: usize = 0;
        while (i <= rel.len) {
            if (i == rel.len || rel[i] == '/') {
                const comp = rel[start..i];
                if (comp.len > 0 && isWindowsDeviceComponent(comp)) {
                    return StoreError.make(
                        StoreErrorKind.ReservedWindowsDeviceName,
                        "Illegal use of reserved Windows device name in reference",
                    );
                }
                start = i + 1;
            }
            i += 1;
        }
        return StoreError.ok();
    }

    pub fn refContents(name: FullNameRef, out: *ByteBuf): StoreError {
        const win_err = _.checkWindowsDeviceName(name);
        if (win_err.isErr()) return win_err;

        let rpath = _.referencePath(name);
        defer rpath.deinit();

        if (isDirectory(rpath.asSlice())) {
            out.clear();
            return StoreError.notFound();
        }
        if (!readFileToBuf(rpath.asSlice(), out)) {
            out.clear();
            return StoreError.notFound();
        }
        return StoreError.ok();
    }

    fn findInner(
        inbetween: []const u8,
        partial_name: PartialNameRef,
        packed_buf: (*const PackedBuffer)?,
        path_buf: *ByteBuf,
        consider_pseudo_ref: bool,
    ): FindResult {
        const constructed = partial_name.constructFullNameBytes(inbetween, path_buf, consider_pseudo_ref);
        const full_name = FullNameRef.newUnchecked(constructed);

        let content = ByteBuf.new();
        defer content.deinit();
        const read_err = _.refContents(full_name, &content);
        if (read_err.isErr() && !read_err.isNotFound()) {
            return FindResult.failure(read_err);
        }

        if (read_err.isNotFound()) {
            if (pbuf := packed_buf) {
                if (lookup_name := transformFullNameForLookup(full_name)) {
                    let ns_name_owned: FullName? = null;
                    defer {
                        if (ns_name_owned != null) ns_name_owned.?.deinit();
                    }
                    let effective_name = lookup_name;
                    if (ns := _.namespace) {
                        ns_name_owned = ns.intoNamespacedName(lookup_name);
                        effective_name = ns_name_owned.?.asRef();
                    }
                    if (p_res := pbuf.tryFindFullName(effective_name)) {
                        if (!p_res.ok) {
                            return FindResult.failure(
                                StoreError.make(StoreErrorKind.PackedError, p_res.err.message),
                            );
                        }
                        let r = p_res.value.toReference();
                        if (ns := _.namespace) {
                            r.stripNamespace(ns);
                        }
                        return FindResult.some(r);
                    }
                }
            }
            return FindResult.none();
        }

        const decoded = LooseReference.tryFromPath(full_name.toOwned(), content.asSlice(), _.object_hash);
        if (!decoded.ok) {
            return FindResult.failure(
                StoreError.make(StoreErrorKind.ReferenceDecode, decoded.err.message),
            );
        }
        let loose_ref = decoded.value;
        let r = loose_ref.intoReference();
        if (ns := _.namespace) {
            r.stripNamespace(ns);
        }
        return FindResult.some(r);
    }

    pub fn tryFindPacked(partial_bytes: []const u8, packed_buf: (*const PackedBuffer)?): FindResult {
        const partial_res = PartialNameRef.tryFrom(partial_bytes);
        if (!partial_res.ok) {
            return FindResult.failure(
                StoreError.make(StoreErrorKind.InvalidRefName, "The ref name or path is not a valid ref name"),
            );
        }
        const partial = partial_res.value;
        let buf = ByteBuf.new();
        defer buf.deinit();

        const inbetweens: [4][]const u8 = [ "", "tags", "heads", "remotes" ];
        const pseudo_flags: [2]bool = [ true, false ];
        for (consider_pseudo of pseudo_flags) {
            if (!consider_pseudo && !isPseudoRef(partial.asBstr())) {
                break;
            }
            for (inb of inbetweens) {
                const res = _.findInner(inb, partial, packed_buf, &buf, consider_pseudo);
                if (!res.ok) return res;
                if (res.found) return res;
                if (consider_pseudo && isPseudoRef(partial.asBstr())) {
                    break;
                }
            }
        }

        if (!std.mem.eql(u8, partial.asBstr(), "HEAD")) {
            let owned = partial.toOwned();
            defer owned.deinit();
            const joined = owned.join("HEAD");
            if (joined.ok) {
                let mut_joined = joined;
                defer mut_joined.deinit();
                return _.findInner("remotes", mut_joined.value.asRef(), null, &buf, true);
            }
        }
        return FindResult.none();
    }

    pub fn tryFind(*_, partial_bytes: []const u8): FindResult {
        const refresh_err = _.refreshPackedBuffer();
        if (refresh_err.isErr()) return FindResult.failure(refresh_err);
        return _.tryFindPacked(partial_bytes, _.cachedPackedBuffer());
    }

    pub fn find(*_, partial_bytes: []const u8): FindResult {
        const res = _.tryFind(partial_bytes);
        if (!res.ok) return res;
        if (!res.found) return FindResult.failure(StoreError.notFound());
        return res;
    }

    pub fn findPacked(partial_bytes: []const u8, packed_buf: (*const PackedBuffer)?): FindResult {
        const res = _.tryFindPacked(partial_bytes, packed_buf);
        if (!res.ok) return res;
        if (!res.found) return FindResult.failure(StoreError.notFound());
        return res;
    }

    pub fn tryFindLoose(partial_bytes: []const u8): LooseFindResult {
        let res = _.tryFindPacked(partial_bytes, null);
        if (!res.ok) return LooseFindResult.failure(res.err);
        if (!res.found) return LooseFindResult.none();
        return LooseFindResult.some(res.value.intoLoose());
    }

    pub fn findLoose(partial_bytes: []const u8): LooseFindResult {
        const res = _.tryFindLoose(partial_bytes);
        if (!res.ok) return res;
        if (!res.found) return LooseFindResult.failure(StoreError.notFound());
        return res;
    }

    pub fn followPacked(ref_val: Reference, packed_buf: (*const PackedBuffer)?): FindResult {
        if (ref_val.target.kind_val == Kind.Object) {
            return FindResult.none();
        }
        const target_name = ref_val.target.sym_val.asBstr();
        const res = _.tryFindPacked(target_name, packed_buf);
        if (!res.ok) return res;
        if (!res.found) return FindResult.failure(StoreError.notFound());
        return res;
    }

    pub fn follow(*_, ref_val: Reference): FindResult {
        const refresh_err = _.refreshPackedBuffer();
        if (refresh_err.isErr()) return FindResult.failure(refresh_err);
        return _.followPacked(ref_val, _.cachedPackedBuffer());
    }

    pub fn followToObjectPacked(
        ref_ptr: *Reference,
        packed_buf: (*const PackedBuffer)?,
    ): PeelResult {
        if (ref_ptr.target.kind_val == Kind.Object) {
            return PeelResult.success(ref_ptr.target.oid_val);
        }

        let seen = RefList<FullName>.new();
        defer {
            let k: usize = 0;
            while (k < seen.len) {
                if (s := seen.getPtr(k)) s.deinit();
                k += 1;
            }
            seen.deinit();
        }

        while (ref_ptr.target.kind_val == Kind.Symbolic) {
            const next_res = _.followPacked(ref_ptr.*, packed_buf);
            if (!next_res.ok) return PeelResult.failure(next_res.err);
            if (!next_res.found) break;

            let next_ref = next_res.value;
            let k: usize = 0;
            while (k < seen.len) {
                const prev = seen.getPtr(k).?;
                if (prev.eql(next_ref.name)) {
                    next_ref.deinit();
                    return PeelResult.failure(
                        StoreError.make(StoreErrorKind.SymbolicCycle, "Aborting symbolic reference cycle"),
                    );
                }
                k += 1;
            }
            const next_name_copy = next_ref.name.clone();
            ref_ptr.deinit();
            ref_ptr.* = next_ref;
            seen.push(next_name_copy);

            if (seen.len >= MAX_REF_DEPTH && ref_ptr.target.kind_val == Kind.Symbolic) {
                return PeelResult.failure(
                    StoreError.make(StoreErrorKind.DepthLimitExceeded, "Symbolic reference depth limit exceeded"),
                );
            }
        }

        if (oid_val := ref_ptr.target.tryId()) {
            return PeelResult.success(oid_val);
        }
        return PeelResult.failure(
            StoreError.make(StoreErrorKind.NotFound, "Could not resolve symbolic reference to object id"),
        );
    }

    pub fn followToObject(*_, ref_ptr: *Reference): PeelResult {
        const refresh_err = _.refreshPackedBuffer();
        if (refresh_err.isErr()) return PeelResult.failure(refresh_err);
        return _.followToObjectPacked(ref_ptr, _.cachedPackedBuffer());
    }

    pub fn peelToIdPacked(
        ref_ptr: *Reference,
        objects: *MemoryObjectStore,
        packed_buf: (*const PackedBuffer)?,
    ): PeelResult {
        if (peeled := ref_ptr.peeled) {
            ref_ptr.target.deinit();
            ref_ptr.target = Target.object(peeled);
            return PeelResult.success(peeled);
        }

        const follow_res = _.followToObjectPacked(ref_ptr, packed_buf);
        if (!follow_res.ok) return follow_res;

        let cur_id = follow_res.value;
        while (true) {
            const found_obj = objects.find(cur_id);
            if (!found_obj.ok) {
                return PeelResult.failure(
                    StoreError.make(
                        StoreErrorKind.ObjectNotFound,
                        "Could not peel reference to an object: object could not be found",
                    ),
                );
            }
            if (found_obj.data.kind == ObjectKind.Tag) {
                let tag_iter = TagRefIter.fromBytes(found_obj.data.data);
                const tid_opt = tag_iter.targetId();
                const tid = tid_opt ?? return PeelResult.failure(
                    StoreError.make(StoreErrorKind.TagDecodeError, "Could not decode tag target id"),
                );
                cur_id = tid;
            } else {
                break;
            }
        }

        ref_ptr.peeled = cur_id;
        ref_ptr.target.deinit();
        ref_ptr.target = Target.object(cur_id);
        return PeelResult.success(cur_id);
    }

    pub fn peelToId(*_, ref_ptr: *Reference, objects: *MemoryObjectStore): PeelResult {
        const refresh_err = _.refreshPackedBuffer();
        if (refresh_err.isErr()) return PeelResult.failure(refresh_err);
        return _.peelToIdPacked(ref_ptr, objects, _.cachedPackedBuffer());
    }

    pub fn isPristine(default_ref: FullNameRef): bool? {
        let head_res = _.findLoose("HEAD");
        defer head_res.deinit();
        if (!head_res.ok || !head_res.found) return null;

        if (head_res.value.target.kind_val != Kind.Symbolic) return false;
        if (!head_res.value.target.sym_val.eqlRef(default_ref)) return false;

        let loose = _.looseIter();
        defer loose.deinit();
        if (first := loose.next()) {
            let mut_first = first;
            mut_first.deinit();
            return false;
        }

        let ppath = _.packedRefsPath();
        defer ppath.deinit();
        if (isRegularFile(ppath.asSlice())) return false;

        return true;
    }

    pub fn reflogExists(name: FullNameRef): bool {
        let lpath = _.reflogPath(name);
        defer lpath.deinit();
        return isRegularFile(lpath.asSlice());
    }

    pub fn reflogIter(name: FullNameRef, buf: *ByteBuf): ForwardLogIter? {
        let lpath = _.reflogPath(name);
        defer lpath.deinit();
        return openForwardLogIter(lpath.asSlice(), buf);
    }

    pub fn reflogIterRev(name: FullNameRef, buf: *ByteBuf): ReverseLogIter? {
        let lpath = _.reflogPath(name);
        defer lpath.deinit();
        return openReverseLogIter(lpath.asSlice(), buf);
    }

    pub fn reflogCreateOrAppend(
        name: FullNameRef,
        previous_oid: ObjectId?,
        new_oid: ObjectId,
        committer: SignatureRef?,
        message: []const u8,
        force_create_reflog: bool,
    ): ReflogError {
        let br = _.reflogBaseAndRelativePath(name);
        defer br.deinit();
        let lpath = ByteBuf.fromSlice(br.base_dir.asSlice());
        defer lpath.deinit();
        lpath.push('/');
        lpath.pushSlice(br.relative_name.asSlice());

        return createOrAppendReflog(
            lpath.asSlice(),
            br.relative_name.asSlice(),
            _.write_reflog,
            _.shared_repository_permissions,
            previous_oid,
            new_oid,
            committer,
            message,
            force_create_reflog,
        );
    }

    pub fn looseIter(): LooseThenPacked { return _.iterPacked(null); }
    pub fn looseIterPrefixed(prefix: []const u8): LooseThenPacked { return _.iterPrefixedPacked(prefix, null); }

    pub fn iterAll(*_): LooseThenPacked {
        * = _.refreshPackedBuffer();
        return _.iterPacked(_.cachedPackedBuffer());
    }

    pub fn iterPrefixed(*_, prefix: []const u8): LooseThenPacked {
        * = _.refreshPackedBuffer();
        return _.iterPrefixedPacked(prefix, _.cachedPackedBuffer());
    }

    pub fn iterPseudo(): LooseThenPacked {
        const loose_git = SortedLoosePaths.collect(
            _.git_dir.asSlice(),
            _.git_dir.asSlice(),
            null,
            "HEAD",
            false,
        );
        return LooseThenPacked {
            object_hash: _.object_hash,
            namespace: null,
            iter_git_dir: loose_git,
            has_common_dir: false,
            iter_common_dir: SortedLoosePaths {},
            has_packed: false,
            iter_packed: PackedIter {},
            next_packed: null,
            scratch_buf: ByteBuf.new(),
        };
    }

    pub fn iterPacked(packed_buf: (*const PackedBuffer)?): LooseThenPacked {
        let start_suffix = ByteBuf.new();
        defer start_suffix.deinit();
        if (ns := _.namespace) {
            start_suffix.pushSlice(ns.asBstr());
        }
        start_suffix.pushSlice("refs");

        let git_start = ByteBuf.fromSlice(_.git_dir.asSlice());
        defer git_start.deinit();
        git_start.push('/');
        git_start.pushSlice(start_suffix.asSlice());

        const loose_git = SortedLoosePaths.collect(
            git_start.asSlice(),
            _.git_dir.asSlice(),
            null,
            null,
            false,
        );

        let loose_common = SortedLoosePaths {};
        if (_.has_common_dir) {
            let common_start = ByteBuf.fromSlice(_.common_dir.asSlice());
            defer common_start.deinit();
            common_start.push('/');
            common_start.pushSlice(start_suffix.asSlice());
            loose_common = SortedLoosePaths.collect(
                common_start.asSlice(),
                _.common_dir.asSlice(),
                null,
                null,
                true,
            );
        }

        let has_packed = false;
        let p_iter = PackedIter {};
        let next_p: PackedReferenceResult? = null;
        if (pb := packed_buf) {
            const p_res = if (ns := _.namespace) pb.iterPrefixed(ns.asBstr()) else pb.iter();
            if (p_res.ok) {
                p_iter = p_res.value;
                has_packed = true;
                next_p = p_iter.next();
            }
        }

        let ns_clone: Namespace? = null;
        if (ns := _.namespace) ns_clone = ns.clone();

        return LooseThenPacked {
            object_hash: _.object_hash,
            namespace: ns_clone,
            iter_git_dir: loose_git,
            has_common_dir: _.has_common_dir,
            iter_common_dir: loose_common,
            has_packed: has_packed,
            iter_packed: p_iter,
            next_packed: next_p,
            scratch_buf: ByteBuf.new(),
        };
    }

    pub fn iterPrefixedPacked(prefix: []const u8, packed_buf: (*const PackedBuffer)?): LooseThenPacked {
        let full_prefix = ByteBuf.new();
        defer full_prefix.deinit();
        if (ns := _.namespace) full_prefix.pushSlice(ns.asBstr());
        full_prefix.pushSlice(prefix);
        const pfx_slice = full_prefix.asSlice();

        let walk_rel = pfx_slice;
        if (walk_rel.len > 0 && walk_rel[walk_rel.len - 1] != '/') {
            if (slash := std.mem.lastIndexOfScalar(u8, walk_rel, '/')) {
                walk_rel = walk_rel[0..slash];
            } else {
                walk_rel = "";
            }
        }

        let git_start = ByteBuf.fromSlice(_.git_dir.asSlice());
        defer git_start.deinit();
        if (walk_rel.len > 0) {
            git_start.push('/');
            git_start.pushSlice(walk_rel);
        }

        const loose_git = SortedLoosePaths.collect(
            git_start.asSlice(),
            _.git_dir.asSlice(),
            pfx_slice,
            null,
            false,
        );

        let loose_common = SortedLoosePaths {};
        if (_.has_common_dir) {
            let common_start = ByteBuf.fromSlice(_.common_dir.asSlice());
            defer common_start.deinit();
            if (walk_rel.len > 0) {
                common_start.push('/');
                common_start.pushSlice(walk_rel);
            }
            loose_common = SortedLoosePaths.collect(
                common_start.asSlice(),
                _.common_dir.asSlice(),
                pfx_slice,
                null,
                true,
            );
        }

        let has_packed = false;
        let p_iter = PackedIter {};
        let next_p: PackedReferenceResult? = null;
        if (pb := packed_buf) {
            const p_res = pb.iterPrefixed(pfx_slice);
            if (p_res.ok) {
                p_iter = p_res.value;
                has_packed = true;
                next_p = p_iter.next();
            }
        }

        let ns_clone: Namespace? = null;
        if (ns := _.namespace) ns_clone = ns.clone();

        return LooseThenPacked {
            object_hash: _.object_hash,
            namespace: ns_clone,
            iter_git_dir: loose_git,
            has_common_dir: _.has_common_dir,
            iter_common_dir: loose_common,
            has_packed: has_packed,
            iter_packed: p_iter,
            next_packed: next_p,
            scratch_buf: ByteBuf.new(),
        };
    }
}

/// General reference store wrapper (`gix_ref::Store`).
pub struct GeneralStore {
    pub file_store: FileStore = FileStore {},

    pub static fn at(alloc: std.mem.Allocator, git_dir: []const u8, opts: InitOptions): GeneralStore {
        return GeneralStore { file_store: FileStore.at(alloc, git_dir, opts) };
    }

    pub fn deinit(*_) { _.file_store.deinit(); }

    pub fn toHandle(*_): StoreHandle {
        return StoreHandle { store: &_.file_store };
    }
}

/// Handle for interacting with a `GeneralStore` (`gix_ref::store::Handle`).
pub struct StoreHandle {
    pub store: *FileStore;

    pub fn tryFind(partial: []const u8): FindResult { return _.store.tryFind(partial); }
    pub fn find(partial: []const u8): FindResult { return _.store.find(partial); }
}
