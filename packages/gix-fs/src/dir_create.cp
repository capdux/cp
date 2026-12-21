// packages/gix-fs/src/dir_create.cp — Resilient recursive directory creation (mirrors gix_fs::dir::create)

const std = @import("std");
import { isDirectory } from "cap:fs";
import { CpVec } from "cap:col";
import {
    FsErrorKind,
    SharedPermissions,
    setSharedRepositoryPermissions,
    mapErrno,
    parentPath,
} from "./permissions.cp";

/// Retry budgets for resilient directory creation (`gix_fs::dir::create::Retries`).
pub struct Retries {
    pub to_create_entire_directory: usize = 5;
    pub on_create_directory_failure: usize = 25;
    pub on_interrupt: usize = 10;

    pub static fn default(): Retries {
        return Retries {
            to_create_entire_directory: 5,
            on_create_directory_failure: 25,
            on_interrupt: 10,
        };
    }

    pub fn eql(other: Retries): bool {
        return _.to_create_entire_directory == other.to_create_entire_directory and
            _.on_create_directory_failure == other.on_create_directory_failure and
            _.on_interrupt == other.on_interrupt;
    }
}

/// Outcome category for each step of `DirCreateIter`.
pub enum DirCreateStepKind {
    Created,
    Intermediate,
    Permanent,
}

/// Step yielded by `DirCreateIter`.
pub struct DirCreateStep {
    pub kind: DirCreateStepKind = DirCreateStepKind.Created;
    pub dir: string = "";
    pub err: FsErrorKind = FsErrorKind.None;
    pub retries_left: Retries = Retries {};
    pub retries_original: Retries = Retries {};
}

enum CreateState {
    CurrentlyCreatingDirectories,
    SearchingUpwardsForExistingDirectory,
}

fn saturatingSub(val: usize, delta: usize): usize {
    return if (val > delta) val - delta else 0;
}

fn posixMkdir(alloc: std.mem.Allocator, dir: string): FsErrorKind {
    const zdir = alloc.dupeSentinel(u8, dir, 0) catch return FsErrorKind.Other;
    defer { unsafe { alloc.free(zdir); } }
    const rc = std.posix.system.mkdir(zdir.ptr, 0o777);
    if (rc != 0) return mapErrno(std.posix.errno(rc));
    return FsErrorKind.None;
}

/// Step-wise resilient directory creation iterator (`gix_fs::dir::create::Iter`).
pub struct DirCreateIter {
    alloc: std.mem.Allocator = std.heap.page_allocator;
    cursors: CpVec<string> = CpVec<string>.new();
    retries: Retries = Retries {};
    original_retries: Retries = Retries {};
    state: CreateState = CreateState.SearchingUpwardsForExistingDirectory;
    shared_permissions: SharedPermissions = SharedPermissions {};

    pub static fn new(alloc: std.mem.Allocator, target: string, shared_perms: SharedPermissions): DirCreateIter {
        let cursors: CpVec<string> = CpVec<string>.new();
        cursors.push(target);
        return DirCreateIter {
            alloc: alloc,
            cursors: cursors,
            retries: Retries.default(),
            original_retries: Retries.default(),
            state: CreateState.SearchingUpwardsForExistingDirectory,
            shared_permissions: shared_perms,
        };
    }

    pub fn withRetries(*_, r: Retries) {
        _.retries = r;
        _.original_retries = r;
    }

    pub fn deinit(*_) {
        _.cursors.deinit();
    }

    fn permanentFailure(*_, dir: string, kind: FsErrorKind): DirCreateStep {
        _.cursors.clear();
        return DirCreateStep {
            kind: DirCreateStepKind.Permanent,
            dir: dir,
            err: kind,
            retries_left: _.retries,
            retries_original: _.original_retries,
        };
    }

    fn intermediateFailure(dir: string, kind: FsErrorKind): DirCreateStep {
        return DirCreateStep {
            kind: DirCreateStepKind.Intermediate,
            dir: dir,
            err: kind,
            retries_left: _.retries,
            retries_original: _.original_retries,
        };
    }

    pub fn next(*_): DirCreateStep? {
        const dir = _.cursors.pop() orelse return null;
        const rc = posixMkdir(_.alloc, dir);
        if (rc == FsErrorKind.None) {
            const perm_err = setSharedRepositoryPermissions(_.alloc, dir, _.shared_permissions);
            if (perm_err != FsErrorKind.None) {
                return _.permanentFailure(dir, perm_err);
            }
            _.state = CreateState.CurrentlyCreatingDirectories;
            return DirCreateStep { kind: DirCreateStepKind.Created, dir: dir };
        }
        if (rc == FsErrorKind.AlreadyExists) {
            if (isDirectory(dir)) {
                _.state = CreateState.CurrentlyCreatingDirectories;
                return DirCreateStep { kind: DirCreateStepKind.Created, dir: dir };
            }
            return _.permanentFailure(dir, FsErrorKind.NotADirectory);
        }
        if (rc == FsErrorKind.NotFound) {
            _.retries.on_create_directory_failure = saturatingSub(_.retries.on_create_directory_failure, 1);
            if (_.state == CreateState.CurrentlyCreatingDirectories) {
                _.state = CreateState.SearchingUpwardsForExistingDirectory;
                _.retries.to_create_entire_directory = saturatingSub(_.retries.to_create_entire_directory, 1);
                if (_.retries.to_create_entire_directory < 1) {
                    return _.permanentFailure(dir, FsErrorKind.NotFound);
                }
                _.retries.on_create_directory_failure = _.original_retries.on_create_directory_failure;
            }
            if (_.retries.on_create_directory_failure < 1) {
                return _.permanentFailure(dir, FsErrorKind.NotFound);
            }
            _.cursors.push(dir);
            if (parent := parentPath(dir)) {
                _.cursors.push(parent);
            } else {
                return _.permanentFailure(dir, FsErrorKind.InvalidInput);
            }
            return _.intermediateFailure(dir, rc);
        }
        if (rc == FsErrorKind.Interrupted) {
            _.retries.on_interrupt = saturatingSub(_.retries.on_interrupt, 1);
            if (_.retries.on_interrupt <= 1) {
                return _.permanentFailure(dir, FsErrorKind.Interrupted);
            }
            _.cursors.push(dir);
            return _.intermediateFailure(dir, rc);
        }
        return _.permanentFailure(dir, rc);
    }
}

/// Create all directories leading to `dir` including `dir` itself (`gix_fs::dir::create::all`).
pub fn dirCreateAll(alloc: std.mem.Allocator, dir: string, retries: Retries, shared_perms: SharedPermissions): FsErrorKind {
    let it = DirCreateIter.new(alloc, dir, shared_perms);
    defer it.deinit();
    it.withRetries(retries);
    while (step := it.next()) {
        if (step.kind == DirCreateStepKind.Permanent) {
            return step.err;
        }
    }
    return FsErrorKind.None;
}
