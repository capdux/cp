// Source: crates.io/gix-tempfile@27.0.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1061 -> CP LOC: 1251 (117.9%)
// Git-style registered temporary files removed automatically on drop or termination signals.

const std = @import("std");

export {
    INVALID_FD,
    DEFAULT_TEMPFILE_MODE,
    TEMPFILE_PREFIX,
    MAX_RANDOM_ATTEMPTS,
    TempfileError,
    SharedPermissionsKind,
    SharedPermissions,
    Retries,
    ContainingDirectoryKind,
    ContainingDirectory,
    AutoRemoveKind,
    AutoRemove,
    HandleMode,
    SeekFrom,
    currentProcessId,
    parentPath,
    joinPath,
    createDirAll,
    removeEmptyUpwardUntil,
    TempPath,
    NamedTempFile,
    ForksafeTempfile,
} from "./forksafe.cp";

export {
    MAX_REGISTRY_SLOTS,
    nextHandleId,
    registerTempfile,
    unregisterTempfile,
    isRegistered,
    activeTempfileCount,
    totalRegisteredCount,
    cleanupTempfilesSignalSafe,
    cleanupTempfiles,
} from "./registry.cp";

export {
    SignalMode,
    TERM_SIGNALS,
    currentSignalMode,
    isSignalHandlerInstalled,
    resetSignalState,
    cleanupTempfilesNix,
    cleanupTempfilesWindows,
    setup,
} from "./signal.cp";

export {
    Writable,
    Closed,
    WritablePersistOutcome,
    ClosedPersistOutcome,
    ClosedHandle,
    WritableHandle,
} from "./handle.cp";

import {
    ContainingDirectory,
    AutoRemove,
} from "./forksafe.cp";
import { WritableHandle, ClosedHandle } from "./handle.cp";

pub fn new(
    alloc: std.mem.Allocator,
    containing_directory: []const u8,
    directory: ContainingDirectory,
    cleanup: AutoRemove,
): !WritableHandle {
    return WritableHandle.new(alloc, containing_directory, directory, cleanup);
}

pub fn newWithPermissions(
    alloc: std.mem.Allocator,
    containing_directory: []const u8,
    directory: ContainingDirectory,
    cleanup: AutoRemove,
    perm_mode: u32,
): !WritableHandle {
    return WritableHandle.newWithPermissions(alloc, containing_directory, directory, cleanup, perm_mode);
}

pub fn writableAt(
    alloc: std.mem.Allocator,
    path: []const u8,
    directory: ContainingDirectory,
    cleanup: AutoRemove,
): !WritableHandle {
    return WritableHandle.at(alloc, path, directory, cleanup);
}

pub fn writableAtWithPermissions(
    alloc: std.mem.Allocator,
    path: []const u8,
    directory: ContainingDirectory,
    cleanup: AutoRemove,
    perm_mode: u32,
): !WritableHandle {
    return WritableHandle.atWithPermissions(alloc, path, directory, cleanup, perm_mode);
}

pub fn markAt(
    alloc: std.mem.Allocator,
    path: []const u8,
    directory: ContainingDirectory,
    cleanup: AutoRemove,
): !ClosedHandle {
    return ClosedHandle.at(alloc, path, directory, cleanup);
}

pub fn markAtWithPermissions(
    alloc: std.mem.Allocator,
    path: []const u8,
    directory: ContainingDirectory,
    cleanup: AutoRemove,
    perm_mode: u32,
): !ClosedHandle {
    return ClosedHandle.atWithPermissions(alloc, path, directory, cleanup, perm_mode);
}
