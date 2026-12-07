// Type definitions for CP

import { FD, FileKind, kindFromMode, symlink as sysSymlink, symlinkat as sysSymlinkAt, unlink as sysUnlink, unlinkat as sysUnlinkAt, rmdir as sysRmdir, readlink as sysReadlink, readlinkat as sysReadlinkAt, lstat as sysLstat, stat as sysStat, lstatat as sysLstatAt } from "cap:sys";
import { SymlinkType, SymlinkError, ReparseDataHeader, FILE_SHARE_READ, FILE_SHARE_WRITE, FILE_SHARE_DELETE, OPEN_EXISTING, FILE_ATTRIBUTE_DIRECTORY, FILE_ATTRIBUTE_REPARSE_POINT, FILE_FLAG_BACKUP_SEMANTICS, FILE_FLAG_OPEN_REPARSE_POINT, MAXIMUM_REPARSE_DATA_BUFFER_SIZE, FSCTL_GET_REPARSE_POINT, IO_REPARSE_TAG_SYMLINK, IO_REPARSE_TAG_MOUNT_POINT, SYMBOLIC_LINK_FLAG_DIRECTORY, SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE, decodeReparseDataHeader, classifyWindowsReparsePoint, toWindowsUtf16Z, windowsSymlinkFlags } from "./windows";
export fn symlinkAuto(src: &[]u8, dst: &[]u8): !void;
export fn symlinkFile(src: &[]u8, dst: &[]u8): !void;
export fn symlinkDir(src: &[]u8, dst: &[]u8): !void;
export fn symlinkAt(src: &[]u8, dir_fd: FD, dst: &[]u8): !void;
export fn removeSymlinkFile(path: &[]u8): !void;
export fn removeSymlinkDir(path: &[]u8): !void;
export fn removeSymlinkAuto(path: &[]u8): !void;
export fn removeSymlinkAt(dir_fd: FD, path: &[]u8): !void;
export fn symlinkType(path: &[]u8): !SymlinkType;
export fn isSymlinkAt(dir_fd: FD, path: &[]u8): !bool;
export fn isSymlink(path: &[]u8): bool;
export fn readSymlinkTarget(path: &[]u8, buf: []u8): !&[]u8;
export fn readSymlinkTargetAt(dir_fd: FD, path: &[]u8, buf: []u8): !&[]u8;
