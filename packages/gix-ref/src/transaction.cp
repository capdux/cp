// Reference transactions: edit specifications, preprocessing, prepare (lock & CAS), and commit.
// 1:1 port of `gix-ref/src/transaction/{mod,ext}.rs` and `gix-ref/src/store/file/transaction/{mod,prepare,commit}.rs`.

const std = @import("std");
import { ObjectId } from "gix-hash";
import { MemoryObjectStore } from "gix-object";
import { SignatureRef } from "gix-actor";
import {
    ByteBuf,
    RefList,
    LockFail,
    RefLockFile,
    RefLockMarker,
    appendSlice,
    parentPath,
    isDirectory,
    removeEmptyUpward,
    removeDirTree,
    deleteFileIfExists,
} from "./buf.cp";
import { FullName, FullNameRef } from "./fullname.cp";
import { Kind, Target, TargetRef } from "./target.cp";
import { Reference, LooseReference } from "./raw.cp";
import {
    PackedBuffer,
    PackedEdit,
    PackedTransaction,
} from "./store_packed.cp";
import { FileStore, MAX_REF_DEPTH } from "./store_file.cp";

/// The way to deal with the reflog during updates or deletions (`gix_ref::transaction::RefLog`).
pub enum RefLog {
    AndReference,
    Only,
}

/// Configuration for the reflog side of a reference update (`gix_ref::transaction::LogChange`).
pub struct LogChange {
    pub mode: RefLog = RefLog.AndReference;
    pub force_create_reflog: bool = false;
    pub message: ByteBuf = ByteBuf.new(),

    pub static fn default(): LogChange {
        return LogChange {
            mode: RefLog.AndReference,
            force_create_reflog: false,
            message: ByteBuf.new(),
        };
    }

    pub static fn withMessage(msg: []const u8): LogChange {
        return LogChange {
            mode: RefLog.AndReference,
            force_create_reflog: false,
            message: ByteBuf.fromSlice(msg),
        };
    }

    pub fn deinit(*_) { _.message.deinit(); }

    pub fn clone(): LogChange {
        return LogChange {
            mode: _.mode,
            force_create_reflog: _.force_create_reflog,
            message: _.message.clone(),
        };
    }

    pub fn messageBytes(): []const u8 { return _.message.asSlice(); }
}

/// Discriminant for `PreviousValue`.
pub enum PreviousValueKind {
    Any,
    MustExist,
    MustNotExist,
    MustExistAndMatch,
    ExistingMustMatch,
}

/// The desired previous value of a reference for CAS checking (`gix_ref::transaction::PreviousValue`).
pub struct PreviousValue {
    pub kind: PreviousValueKind = PreviousValueKind.Any;
    pub target: Target = Target {},

    pub static fn any(): PreviousValue { return PreviousValue { kind: PreviousValueKind.Any, target: Target {} }; }
    pub static fn mustExist(): PreviousValue { return PreviousValue { kind: PreviousValueKind.MustExist, target: Target {} }; }
    pub static fn mustNotExist(): PreviousValue { return PreviousValue { kind: PreviousValueKind.MustNotExist, target: Target {} }; }
    pub static fn mustExistAndMatch(expected: Target): PreviousValue {
        return PreviousValue { kind: PreviousValueKind.MustExistAndMatch, target: expected };
    }
    pub static fn existingMustMatch(expected: Target): PreviousValue {
        return PreviousValue { kind: PreviousValueKind.ExistingMustMatch, target: expected };
    }

    pub fn deinit(*_) {
        if (_.kind == PreviousValueKind.MustExistAndMatch || _.kind == PreviousValueKind.ExistingMustMatch) {
            _.target.deinit();
        }
    }

    pub fn clone(): PreviousValue {
        if (_.kind == PreviousValueKind.MustExistAndMatch || _.kind == PreviousValueKind.ExistingMustMatch) {
            return PreviousValue { kind: _.kind, target: _.target.clone() };
        }
        return PreviousValue { kind: _.kind, target: Target {} };
    }

    pub fn targetRef(): TargetRef? {
        if (_.kind == PreviousValueKind.MustExistAndMatch || _.kind == PreviousValueKind.ExistingMustMatch) {
            return _.target.toRef();
        }
        return null;
    }

    pub fn eql(other: PreviousValue): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == PreviousValueKind.MustExistAndMatch || _.kind == PreviousValueKind.ExistingMustMatch) {
            return _.target.eql(other.target);
        }
        return true;
    }
}

/// Discriminant for `Change`.
pub enum ChangeKind {
    Update,
    Delete,
}

/// A description of an edit to perform on a reference (`gix_ref::transaction::Change`).
pub struct Change {
    pub kind: ChangeKind = ChangeKind.Update;
    pub log: LogChange = LogChange.default();
    pub expected: PreviousValue = PreviousValue.any();
    pub new_target: Target = Target {},
    pub delete_log: RefLog = RefLog.AndReference;

    pub static fn update(log: LogChange, expected: PreviousValue, new_target: Target): Change {
        return Change {
            kind: ChangeKind.Update,
            log: log,
            expected: expected,
            new_target: new_target,
            delete_log: RefLog.AndReference,
        };
    }

    pub static fn delete(expected: PreviousValue, log: RefLog): Change {
        return Change {
            kind: ChangeKind.Delete,
            log: LogChange.default(),
            expected: expected,
            new_target: Target {},
            delete_log: log,
        };
    }

    pub fn deinit(*_) {
        _.log.deinit();
        _.expected.deinit();
        if (_.kind == ChangeKind.Update) _.new_target.deinit();
    }

    pub fn clone(): Change {
        return Change {
            kind: _.kind,
            log: _.log.clone(),
            expected: _.expected.clone(),
            new_target: if (_.kind == ChangeKind.Update) _.new_target.clone() else Target {},
            delete_log: _.delete_log,
        };
    }

    pub fn newValue(): TargetRef? {
        if (_.kind == ChangeKind.Update) return _.new_target.toRef();
        return null;
    }

    pub fn previousValue(): TargetRef? { return _.expected.targetRef(); }
}

/// A reference edit to be applied in a transaction (`gix_ref::transaction::RefEdit`).
pub struct RefEdit {
    pub change: Change = Change {},
    pub name: FullName = FullName {},
    pub deref: bool = false;

    pub static fn new(name: FullName, change: Change): RefEdit {
        return RefEdit { change: change, name: name, deref: false };
    }

    pub static fn update(
        name: FullName,
        new_target: Target,
        expected: PreviousValue,
        reflog_message: []const u8,
    ): RefEdit {
        return RefEdit.updateWithLog(name, new_target, expected, LogChange.withMessage(reflog_message));
    }

    pub static fn updateWithLog(
        name: FullName,
        new_target: Target,
        expected: PreviousValue,
        log: LogChange,
    ): RefEdit {
        return RefEdit.new(name, Change.update(log, expected, new_target));
    }

    pub static fn delete(name: FullName, expected: PreviousValue): RefEdit {
        return RefEdit.deleteWithLog(name, expected, RefLog.AndReference);
    }

    pub static fn deleteWithLog(name: FullName, expected: PreviousValue, log: RefLog): RefEdit {
        return RefEdit.new(name, Change.delete(expected, log));
    }

    pub fn withDeref(deref_flag: bool): RefEdit {
        return RefEdit {
            change: _.change,
            name: _.name,
            deref: deref_flag,
        };
    }

    pub fn deinit(*_) {
        _.change.deinit();
        _.name.deinit();
    }

    pub fn clone(): RefEdit {
        return RefEdit {
            change: _.change.clone(),
            name: _.name.clone(),
            deref: _.deref,
        };
    }
}

/// How to handle packed-refs during a `FileTransaction`.
pub enum PackedRefsMode {
    DeletionsOnly,
    DeletionsAndNonSymbolicUpdates,
    DeletionsAndNonSymbolicUpdatesRemoveLooseSourceReference,
}

/// Error kind for reference transactions.
pub enum TransactionErrorKind {
    None,
    DuplicateEdit,
    SymbolicCycle,
    NotFound,
    MustNotExist,
    ReferenceOutOfDate,
    ReservedWindowsDeviceName,
    LockAcquireFailed,
    LockCommitFailed,
    ReflogError,
    MissingCommitter,
    PackedTransactionError,
    IoError,
    InvalidConstraint,
}

/// Detailed error returned by transaction `prepare()` or `commit()`.
pub struct TransactionError {
    pub kind: TransactionErrorKind = TransactionErrorKind.None;
    pub message: []const u8 = "";

    pub static fn ok(): TransactionError { return TransactionError {}; }
    pub static fn make(kind: TransactionErrorKind, msg: []const u8): TransactionError {
        return TransactionError { kind: kind, message: msg };
    }

    pub fn isOk(): bool { return _.kind == TransactionErrorKind.None; }
    pub fn isErr(): bool { return _.kind != TransactionErrorKind.None; }
}

/// Internal per-edit state tracked during a `FileTransaction`.
pub struct TransactionEdit {
    pub update: RefEdit = RefEdit {},
    pub lock: RefLockMarker? = null;
    pub parent_index: usize? = null;
    pub leaf_referent_previous_oid: ObjectId? = null;

    pub fn deinit(*_) {
        _.update.deinit();
        if (_.lock != null) {
            _.lock.?.deinit();
            _.lock = null;
        }
    }
}

/// Result of `FileTransaction.commit()`.
pub struct CommitResult {
    pub ok: bool = false;
    pub edits: RefList<RefEdit> = RefList<RefEdit>.new(),
    pub err: TransactionError = TransactionError {},

    pub static fn success(edits: RefList<RefEdit>): CommitResult {
        return CommitResult { ok: true, edits: edits, err: TransactionError.ok() };
    }

    pub static fn failure(e: TransactionError): CommitResult {
        return CommitResult { ok: false, edits: RefList<RefEdit>.new(), err: e };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.edits.len) {
            if (e := _.edits.getPtr(i)) e.deinit();
            i += 1;
        }
        _.edits.deinit();
    }
}

/// Check that no two edits target the same reference name.
pub fn assureOneNameHasOneEdit(edits: *RefList<TransactionEdit>): TransactionError {
    if (edits.len <= 1) return TransactionError.ok();
    let i: usize = 0;
    while (i < edits.len) {
        const a = edits.getPtr(i).?;
        let j: usize = i + 1;
        while (j < edits.len) {
            const b = edits.getPtr(j).?;
            if (a.update.name.eql(b.update.name)) {
                return TransactionError.make(
                    TransactionErrorKind.DuplicateEdit,
                    "A reference has multiple edits in the same transaction",
                );
            }
            j += 1;
        }
        i += 1;
    }
    return TransactionError.ok();
}

/// Split symbolic ref edits with `deref = true` into reflog-only + dereferenced referent edits.
pub fn extendWithSplitsOfSymbolicRefs(
    store: *FileStore,
    edits: *RefList<TransactionEdit>,
): TransactionError {
    let first: usize = 0;
    let round: usize = 1;
    while (true) {
        let new_edits = RefList<TransactionEdit>.new();
        let eid: usize = first;
        while (eid < edits.len) {
            const entry = edits.getPtr(eid).?;
            if (!entry.update.deref) {
                eid += 1;
                continue;
            }
            entry.update.deref = false;

            let found_res = store.tryFindLoose(entry.update.name.asBstr());
            defer found_res.deinit();
            if (!found_res.ok || !found_res.found) {
                eid += 1;
                continue;
            }
            if (found_res.value.target.kind_val != Kind.Symbolic) {
                eid += 1;
                continue;
            }

            const referent = found_res.value.target.sym_val.clone();
            let split_edit = RefEdit {};
            if (entry.update.change.kind == ChangeKind.Delete) {
                const current_mode = entry.update.change.delete_log;
                entry.update.change.delete_log = RefLog.Only;
                split_edit = RefEdit.deleteWithLog(
                    referent,
                    entry.update.change.expected.clone(),
                    current_mode,
                ).withDeref(true);
            } else {
                const current_log = entry.update.change.log.clone();
                entry.update.change.log.mode = RefLog.Only;
                const next_expected = entry.update.change.expected;
                entry.update.change.expected = PreviousValue.any();
                split_edit = RefEdit.updateWithLog(
                    referent,
                    entry.update.change.new_target.clone(),
                    next_expected,
                    current_log,
                ).withDeref(true);
            }
            new_edits.push(TransactionEdit {
                update: split_edit,
                lock: null,
                parent_index: eid,
                leaf_referent_previous_oid: null,
            });
            eid += 1;
        }

        if (new_edits.len == 0) {
            new_edits.deinit();
            return TransactionError.ok();
        }
        if (round == MAX_REF_DEPTH) {
            let k: usize = 0;
            while (k < new_edits.len) {
                if (ne := new_edits.getPtr(k)) ne.deinit();
                k += 1;
            }
            new_edits.deinit();
            return TransactionError.make(
                TransactionErrorKind.SymbolicCycle,
                "Could not follow all splits after 5 rounds, assuming reference cycle",
            );
        }
        round += 1;
        first = edits.len;
        let k: usize = 0;
        while (k < new_edits.len) {
            edits.push(new_edits.get(k).?);
            k += 1;
        }
        new_edits.deinit();
    }
}

fn readExistingRef(
    store: *FileStore,
    name: FullNameRef,
    packed_buf: (*const PackedBuffer)?,
): Reference? {
    let buf = ByteBuf.new();
    defer buf.deinit();
    const err = store.refContents(name, &buf);
    if (err.isOk()) {
        const decoded = LooseReference.tryFromPath(name.toOwned(), buf.asSlice(), store.object_hash);
        if (decoded.ok) {
            let lr = decoded.value;
            return lr.intoReference();
        }
    }
    if (pb := packed_buf) {
        if (p_res := pb.tryFindFullName(name)) {
            if (p_res.ok) return p_res.value.toReference();
        }
    }
    return null;
}

fn targetWouldChange(new_t: Target, existing: Target): bool {
    return !new_t.eql(existing);
}

fn lockRefAndApplyChange(
    store: *FileStore,
    _lock_fail_mode: LockFail,
    packed_buf: (*const PackedBuffer)?,
    change: *TransactionEdit,
    direct_to_packed_refs: bool,
): TransactionError {
    * = _lock_fail_mode;
    const win_err = store.checkWindowsDeviceName(change.update.name.asRef());
    if (win_err.isErr()) {
        return TransactionError.make(TransactionErrorKind.ReservedWindowsDeviceName, win_err.message);
    }

    let ref_path = store.referencePath(change.update.name.asRef());
    defer ref_path.deinit();

    let br = store.toBaseDirAndRelativeName(change.update.name.asRef(), false);
    defer br.deinit();
    const lock_boundary = br.base_dir.asSlice();

    if (change.update.change.kind == ChangeKind.Delete) {
        let marker_opt = RefLockMarker.acquireToHoldResource(ref_path.asSlice(), lock_boundary);
        if (marker_opt == null) {
            return TransactionError.make(
                TransactionErrorKind.LockAcquireFailed,
                "Could not acquire lock for reference deletion",
            );
        }
        let marker = marker_opt.?;

        let existing_opt = readExistingRef(store, change.update.name.asRef(), packed_buf);
        defer {
            if (existing_opt != null) existing_opt.?.deinit();
        }

        const exp_kind = change.update.change.expected.kind;
        if (exp_kind == PreviousValueKind.MustNotExist) {
            marker.deinit();
            return TransactionError.make(
                TransactionErrorKind.InvalidConstraint,
                "MustNotExist constraint makes no sense for reference deletion",
            );
        }

        if (existing := existing_opt) {
            if (exp_kind == PreviousValueKind.MustExistAndMatch || exp_kind == PreviousValueKind.ExistingMustMatch) {
                if (!change.update.change.expected.target.eql(existing.target)) {
                    marker.deinit();
                    return TransactionError.make(
                        TransactionErrorKind.ReferenceOutOfDate,
                        "Reference content did not match expected value during deletion",
                    );
                }
            }
            const actual_clone = existing.target.clone();
            change.update.change.expected.deinit();
            change.update.change.expected = PreviousValue.mustExistAndMatch(actual_clone);
        } else {
            if (exp_kind == PreviousValueKind.MustExist || exp_kind == PreviousValueKind.MustExistAndMatch) {
                marker.deinit();
                return TransactionError.make(
                    TransactionErrorKind.NotFound,
                    "The reference to delete must exist",
                );
            }
        }

        change.lock = marker;
        return TransactionError.ok();
    }

    // ChangeKind.Update
    let lock_file_opt = RefLockFile.acquireToUpdateResource(ref_path.asSlice(), lock_boundary);
    if (lock_file_opt == null) {
        return TransactionError.make(
            TransactionErrorKind.LockAcquireFailed,
            "Could not acquire lock for reference update",
        );
    }
    let lock_file = lock_file_opt.?;

    let existing_opt = readExistingRef(store, change.update.name.asRef(), packed_buf);
    defer {
        if (existing_opt != null) existing_opt.?.deinit();
    }

    const exp_kind = change.update.change.expected.kind;
    if (existing := existing_opt) {
        if (exp_kind == PreviousValueKind.MustNotExist) {
            if (!existing.target.eql(change.update.change.new_target)) {
                lock_file.deinit();
                return TransactionError.make(
                    TransactionErrorKind.MustNotExist,
                    "Expected the reference not to exist when writing",
                );
            }
        } else if (exp_kind == PreviousValueKind.MustExistAndMatch || exp_kind == PreviousValueKind.ExistingMustMatch) {
            if (!change.update.change.expected.target.eql(existing.target)) {
                lock_file.deinit();
                return TransactionError.make(
                    TransactionErrorKind.ReferenceOutOfDate,
                    "Reference content did not match expected value during update",
                );
            }
        }
    } else {
        if (exp_kind == PreviousValueKind.MustExist || exp_kind == PreviousValueKind.MustExistAndMatch) {
            lock_file.deinit();
            return TransactionError.make(
                TransactionErrorKind.NotFound,
                "The reference to update must exist",
            );
        }
    }

    let is_effective = true;
    const is_symbolic = change.update.change.new_target.kind_val == Kind.Symbolic;
    if (existing := existing_opt) {
        is_effective = targetWouldChange(change.update.change.new_target, existing.target);
        const actual_clone = existing.target.clone();
        change.update.change.expected.deinit();
        change.update.change.expected = PreviousValue.mustExistAndMatch(actual_clone);
    }

    const keep_lock_for_loose_delete = direct_to_packed_refs && !is_symbolic;
    if ((is_effective && !direct_to_packed_refs) || is_symbolic) {
        let content = ByteBuf.new();
        defer content.deinit();
        change.update.change.new_target.writeLooseFileLine(&content);
        if (!lock_file.writeAll(content.asSlice())) {
            lock_file.deinit();
            return TransactionError.make(TransactionErrorKind.IoError, "Could not write loose reference");
        }
        change.lock = lock_file.close();
    } else if (keep_lock_for_loose_delete) {
        change.lock = lock_file.close();
    } else {
        lock_file.deinit();
        change.lock = null;
    }

    return TransactionError.ok();
}

/// An atomic multi-reference transaction on a `FileStore` (`gix_ref::file::Transaction`).
pub struct FileTransaction {
    pub store: *FileStore;
    pub packed_refs_mode: PackedRefsMode = PackedRefsMode.DeletionsOnly;
    pub objects: (*MemoryObjectStore)? = null;
    pub packed_tx: PackedTransaction? = null;
    pub updates: RefList<TransactionEdit> = RefList<TransactionEdit>.new(),
    pub prepared: bool = false;

    pub static fn init(store: *FileStore): FileTransaction {
        return FileTransaction {
            store: store,
            packed_refs_mode: PackedRefsMode.DeletionsOnly,
            objects: null,
            packed_tx: null,
            updates: RefList<TransactionEdit>.new(),
            prepared: false,
        };
    }

    pub fn withPackedRefs(mode: PackedRefsMode, objects: (*MemoryObjectStore)?): FileTransaction {
        return FileTransaction {
            store: _.store,
            packed_refs_mode: mode,
            objects: objects,
            packed_tx: _.packed_tx,
            updates: _.updates,
            prepared: _.prepared,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.updates.len) {
            if (u := _.updates.getPtr(i)) u.deinit();
            i += 1;
        }
        _.updates.deinit();
        if (_.packed_tx != null) {
            _.packed_tx.?.deinit();
            _.packed_tx = null;
        }
    }

    pub fn prepare(
        *_,
        edits: []const RefEdit,
        ref_lock_mode: LockFail,
        packed_lock_mode: LockFail,
    ): TransactionError {
        if (_.prepared) {
            @panic("BUG: Must not call FileTransaction.prepare() multiple times");
        }

        for (e of edits) {
            _.updates.push(TransactionEdit {
                update: e.clone(),
                lock: null,
                parent_index: null,
                leaf_referent_previous_oid: null,
            });
        }

        const split_err = extendWithSplitsOfSymbolicRefs(_.store, &_.updates);
        if (split_err.isErr()) return split_err;

        const dup_err = assureOneNameHasOneEdit(&_.updates);
        if (dup_err.isErr()) return dup_err;

        const refresh_err = _.store.refreshPackedBuffer();
        if (refresh_err.isErr()) {
            return TransactionError.make(TransactionErrorKind.PackedTransactionError, refresh_err.message);
        }

        let needs_packed = false;
        const direct_to_packed = _.packed_refs_mode == PackedRefsMode.DeletionsAndNonSymbolicUpdatesRemoveLooseSourceReference;
        const include_packed_updates = _.packed_refs_mode == PackedRefsMode.DeletionsAndNonSymbolicUpdates || direct_to_packed;

        let ui: usize = 0;
        while (ui < _.updates.len) {
            const u = _.updates.getPtr(ui).?;
            if (u.update.change.kind == ChangeKind.Delete && u.update.change.delete_log == RefLog.AndReference) {
                if (_.store.cachedPackedBuffer() != null) needs_packed = true;
            } else if (u.update.change.kind == ChangeKind.Update && include_packed_updates) {
                if (u.update.change.new_target.kind_val == Kind.Object && u.update.change.log.mode == RefLog.AndReference) {
                    needs_packed = true;
                }
            }
            ui += 1;
        }

        if (needs_packed) {
            let ppath = _.store.packedRefsPath();
            defer ppath.deinit();
            const ptx_res = PackedTransaction.init(
                ppath.asSlice(),
                _.store.cachedPackedBuffer(),
                packed_lock_mode,
                _.store.shared_repository_permissions,
                _.store.precompose_unicode,
                _.store.namespace,
            );
            if (!ptx_res.ok) {
                return TransactionError.make(TransactionErrorKind.PackedTransactionError, ptx_res.err.message);
            }
            _.packed_tx = ptx_res.value;
        }

        const packed_buf = _.store.cachedPackedBuffer();

        let li: usize = 0;
        while (li < _.updates.len) {
            const entry = _.updates.getPtr(li).?;
            const is_reflog_only = (entry.update.change.kind == ChangeKind.Update && entry.update.change.log.mode == RefLog.Only)
                || (entry.update.change.kind == ChangeKind.Delete && entry.update.change.delete_log == RefLog.Only);
            if (!is_reflog_only) {
                const lock_err = lockRefAndApplyChange(
                    _.store,
                    ref_lock_mode,
                    packed_buf,
                    entry,
                    direct_to_packed,
                );
                if (lock_err.isErr()) {
                    _.rollbackAllLocks();
                    return lock_err;
                }
            }
            li += 1;
        }

        let idx: usize = _.updates.len;
        while (idx > 0) {
            idx -= 1;
            const child = _.updates.getPtr(idx).?;
            if (p_idx := child.parent_index) {
                let leaf_oid: ObjectId? = child.leaf_referent_previous_oid;
                if (leaf_oid == null) {
                    if (prev_ref := child.update.change.previousValue()) {
                        leaf_oid = prev_ref.tryId();
                    }
                }
                if (lo := leaf_oid) {
                    if (parent := _.updates.getPtr(p_idx)) {
                        parent.leaf_referent_previous_oid = lo;
                    }
                }
            }
        }

        if (_.packed_tx != null) {
            let packed_edits = RefList<PackedEdit>.new();
            defer {
                let pk: usize = 0;
                while (pk < packed_edits.len) {
                    if (pe := packed_edits.getPtr(pk)) pe.deinit();
                    pk += 1;
                }
                packed_edits.deinit();
            }

            let pi: usize = 0;
            while (pi < _.updates.len) {
                const u = _.updates.getPtr(pi).?;
                if (u.update.change.kind == ChangeKind.Delete && u.update.change.delete_log == RefLog.AndReference) {
                    packed_edits.push(PackedEdit.delete(u.update.name.clone()));
                } else if (u.update.change.kind == ChangeKind.Update && include_packed_updates) {
                    if (u.update.change.new_target.kind_val == Kind.Object && u.update.change.log.mode == RefLog.AndReference) {
                        packed_edits.push(PackedEdit.update(
                            u.update.name.clone(),
                            u.update.change.new_target.oid_val,
                            null,
                        ));
                    }
                }
                pi += 1;
            }

            const prep_err = _.packed_tx.?.prepare(packed_edits.asSlice(), _.objects);
            if (prep_err.isErr()) {
                _.rollbackAllLocks();
                return TransactionError.make(TransactionErrorKind.PackedTransactionError, prep_err.message);
            }
        }

        _.prepared = true;
        return TransactionError.ok();
    }

    fn rollbackAllLocks(*_) {
        let i: usize = 0;
        while (i < _.updates.len) {
            if (u := _.updates.getPtr(i)) {
                if (u.lock != null) {
                    u.lock.?.deinit();
                    u.lock = null;
                }
            }
            i += 1;
        }
        if (_.packed_tx != null) {
            _.packed_tx.?.deinit();
            _.packed_tx = null;
        }
    }

    pub fn commit(*_, committer: SignatureRef?): CommitResult {
        if (!_.prepared) {
            @panic("BUG: must call FileTransaction.prepare() before commit()");
        }
        const delete_loose_refs = _.packed_refs_mode == PackedRefsMode.DeletionsAndNonSymbolicUpdatesRemoveLooseSourceReference;

        // 1. Apply updates: reflog first, then commit loose reference lockfile.
        let idx1: usize = 0;
        while (idx1 < _.updates.len) {
            let change = _.updates.getPtr(idx1).?;
            if (change.update.change.kind != ChangeKind.Update) {
                idx1 += 1;
                continue;
            }

            const update_ref = change.update.change.log.mode == RefLog.AndReference;
            let prev_oid: ObjectId? = null;
            let new_oid_opt: ObjectId? = null;
            if (change.update.change.new_target.kind_val == Kind.Symbolic) {
                if (change.update.change.expected.kind == PreviousValueKind.ExistingMustMatch) {
                    if (oid_val := change.update.change.expected.target.tryId()) {
                        prev_oid = ObjectId.nullId(oid_val.kind());
                        new_oid_opt = oid_val;
                    }
                }
            } else {
                new_oid_opt = change.update.change.new_target.oid_val;
                if (change.update.change.expected.kind == PreviousValueKind.MustExistAndMatch) {
                    prev_oid = change.update.change.expected.target.tryId();
                }
                if (prev_oid == null) prev_oid = change.leaf_referent_previous_oid;
            }

            if (new_oid := new_oid_opt) {
                let do_update = true;
                if (p := prev_oid) {
                    if (p.eql(new_oid)) do_update = false;
                }
                if (do_update) {
                    const log_err = _.store.reflogCreateOrAppend(
                        change.update.name.asRef(),
                        prev_oid,
                        new_oid,
                        committer,
                        change.update.change.log.messageBytes(),
                        change.update.change.log.force_create_reflog,
                    );
                    if (log_err.isErr()) {
                        const kind = if (log_err.kind == .MissingCommitter)
                            TransactionErrorKind.MissingCommitter
                        else
                            TransactionErrorKind.ReflogError;
                        return CommitResult.failure(TransactionError.make(kind, log_err.message));
                    }
                }
            }

            if (delete_loose_refs && change.update.change.new_target.kind_val == Kind.Object) {
                idx1 += 1;
                continue;
            }

            if (update_ref) {
                if (change.lock != null) {
                    let marker = change.lock.?;
                    change.lock = null;
                    if (!marker.commit()) {
                        const res_path = marker.resourcePath();
                        if (isDirectory(res_path)) {
                            * = removeDirTree(res_path);
                            if (!marker.commit()) {
                                marker.deinit();
                                return CommitResult.failure(
                                    TransactionError.make(
                                        TransactionErrorKind.LockCommitFailed,
                                        "Could not commit reference over directory",
                                    ),
                                );
                            }
                        } else {
                            marker.deinit();
                            return CommitResult.failure(
                                TransactionError.make(
                                    TransactionErrorKind.LockCommitFailed,
                                    "Could not commit reference lock file",
                                ),
                            );
                        }
                    }
                    marker.deinit();
                }
            }
            idx1 += 1;
        }

        // 2. Delete reflogs for deleted references.
        let idx2: usize = 0;
        while (idx2 < _.updates.len) {
            let change = _.updates.getPtr(idx2).?;
            if (change.update.change.kind == ChangeKind.Delete) {
                let br = _.store.reflogBaseAndRelativePath(change.update.name.asRef());
                defer br.deinit();
                let log_path = ByteBuf.fromSlice(br.base_dir.asSlice());
                defer log_path.deinit();
                log_path.push('/');
                log_path.pushSlice(br.relative_name.asSlice());

                if (!deleteFileIfExists(log_path.asSlice())) {
                    return CommitResult.failure(
                        TransactionError.make(TransactionErrorKind.ReflogError, "Could not delete reflog"),
                    );
                }
                const pdir = parentPath(log_path.asSlice());
                if (pdir.len > 0) {
                    removeEmptyUpward(pdir, br.base_dir.asSlice());
                }
            }
            idx2 += 1;
        }

        // 3. Commit packed-refs transaction if present and refresh cache.
        if (_.packed_tx != null) {
            const p_err = _.packed_tx.?.commit();
            _.packed_tx.?.deinit();
            _.packed_tx = null;
            if (p_err.isErr()) {
                return CommitResult.failure(
                    TransactionError.make(TransactionErrorKind.PackedTransactionError, p_err.message),
                );
            }
            * = _.store.refreshPackedBuffer();
        }

        // 4. Delete loose reference files for deletions or remove-loose-source updates.
        let idx4: usize = 0;
        while (idx4 < _.updates.len) {
            let change = _.updates.getPtr(idx4).?;
            let should_delete = false;
            if (change.update.change.kind == ChangeKind.Delete) {
                should_delete = change.update.change.delete_log == RefLog.AndReference;
            } else {
                should_delete = delete_loose_refs
                    && change.update.change.log.mode == RefLog.AndReference
                    && change.update.change.new_target.kind_val == Kind.Object;
            }

            if (should_delete) {
                let rpath = _.store.referencePath(change.update.name.asRef());
                defer rpath.deinit();
                if (!deleteFileIfExists(rpath.asSlice())) {
                    return CommitResult.failure(
                        TransactionError.make(TransactionErrorKind.IoError, "Could not delete reference"),
                    );
                }
                if (change.lock != null) {
                    change.lock.?.deinit();
                    change.lock = null;
                }
            }
            idx4 += 1;
        }

        // 5. Return the final list of applied RefEdits.
        let out_edits = RefList<RefEdit>.new();
        let idx5: usize = 0;
        while (idx5 < _.updates.len) {
            let change = _.updates.getPtr(idx5).?;
            out_edits.push(change.update.clone());
            idx5 += 1;
        }
        return CommitResult.success(out_edits);
    }
}
