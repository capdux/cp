// Source: crates.io/gix-fs@1.0.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1901 -> CP LOC: 1559 (82.0%)
// Gitoxide filesystem utilities: capabilities, dir create/remove, read_dir, walkdir, snapshot, stack, symlink, permissions.

const std = @import("std");
import { precomposePath } from "gix-utils";

export {
    FsErrorKind,
    ioErrIsNotFound,
    SharedPermissionsKind,
    SharedPermissions,
    adjustSharedRepositoryPermissions,
    setSharedRepositoryPermissions,
    isExecutableMode,
    isExecutablePath,
    mapErrno,
    joinPath,
    parentPath,
} from "./permissions.cp";
export { Capabilities } from "./capabilities.cp";
export { clearReadonlyAttribute, FileOrSymlinkKind, FileOrSymlink, openReadOnlyNoFollow } from "./file.cp";
export {
    symlinkCreate,
    symlinkCreateOrDelay,
    symlinkRemove,
    isSymlink,
    lstatExists,
    readLink,
    isCollisionError,
    ValidatedPathResult,
    validateRelativePath,
} from "./symlink.cp";
export {
    Retries,
    DirCreateStepKind,
    DirCreateStep,
    DirCreateIter,
    dirCreateAll,
} from "./dir_create.cp";
export {
    DirRemoveStep,
    DirRemoveIter,
    emptyUpwardUntilBoundary,
    emptyDepthFirst,
} from "./dir_remove.cp";
export { fileMtimeNanos, FileSnapshot, SharedFileSnapshotMut } from "./snapshot.cp";
export {
    NormalComponentsResult,
    toNormalPathComponents,
    endsWithSeparator,
    StackDelegate,
    Stack,
} from "./stack.cp";
export {
    EntryKind,
    DirEntry,
    DirEntries,
    gitCompareDirEntry,
    readDir,
    WalkDir,
} from "./read_dir.cp";

/// Return the current working directory, optionally precomposing Unicode (`gix_fs::current_dir`).
pub fn currentDir(alloc: std.mem.Allocator, precompose_unicode: bool): ([]const u8)? {
    let buf: [4096]u8 = undefined;
    if (std.c.getcwd(&buf, buf.len) == null) return null;
    const cwd = unsafe { alloc.dupe(u8, std.mem.sliceTo(&buf, 0)) } catch return null;
    if (!precompose_unicode) return cwd;
    let pc = precomposePath(alloc, cwd);
    defer pc.deinit();
    if (pc.owned) {
        const dup = unsafe { alloc.dupe(u8, pc.text) } catch return cwd;
        unsafe { alloc.free(cwd); }
        return dup;
    }
    return cwd;
}
