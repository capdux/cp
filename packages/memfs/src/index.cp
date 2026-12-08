// Source: npm/memfs@4.80.1 (https://github.com/streamich/memfs, Apache-2.0) | Upstream LOC: 7185 -> CP LOC: 7175 (99.9%)
// Unified entry point for pure-CP in-memory POSIX filesystem (memfs@4.80.1)

const std = @import("std");

export {
    VERSION,
    SEP,
    SEP_STR,
    MAX_SYMLINK_HOPS,
    DEFAULT_FILE_MODE,
    DEFAULT_DIR_MODE,
    DEFAULT_UMASK,
    DEFAULT_BLOCK_SIZE,
    DEFAULT_MAX_FILES,
    DEFAULT_FD_START,
    RAMFS_MAGIC,
    F_OK,
    R_OK,
    W_OK,
    X_OK,
    O_RDONLY,
    O_WRONLY,
    O_RDWR,
    O_ACCMODE,
    O_CREAT,
    O_EXCL,
    O_NOCTTY,
    O_TRUNC,
    O_APPEND,
    O_NONBLOCK,
    O_DIRECT,
    O_DIRECTORY,
    O_NOFOLLOW,
    O_NOATIME,
    O_SYNC,
    O_SYMLINK,
    S_IFMT,
    S_IFIFO,
    S_IFCHR,
    S_IFDIR,
    S_IFBLK,
    S_IFREG,
    S_IFLNK,
    S_IFSOCK,
    S_IRWXU,
    S_IRUSR,
    S_IWUSR,
    S_IXUSR,
    S_IRWXG,
    S_IRGRP,
    S_IWGRP,
    S_IXGRP,
    S_IRWXO,
    S_IROTH,
    S_IWOTH,
    S_IXOTH,
    S_ISUID,
    S_ISGID,
    S_ISVTX,
    S_PERM_MASK,
    UV_FS_SYMLINK_DIR,
    UV_FS_SYMLINK_JUNCTION,
    UV_FS_COPYFILE_EXCL,
    UV_FS_COPYFILE_FICLONE,
    UV_FS_COPYFILE_FICLONE_FORCE,
    COPYFILE_EXCL,
    COPYFILE_FICLONE,
    COPYFILE_FICLONE_FORCE,
    FLAG_R,
    FLAG_R_PLUS,
    FLAG_RS,
    FLAG_RS_PLUS,
    FLAG_W,
    FLAG_WX,
    FLAG_W_PLUS,
    FLAG_WX_PLUS,
    FLAG_A,
    FLAG_AX,
    FLAG_A_PLUS,
    FLAG_AX_PLUS,
    FsConstants,
    constants,
    Encoding,
    flagsToNumber,
    flagsCanRead,
    flagsCanWrite,
    flagsHasCreate,
    flagsHasExcl,
    flagsHasTrunc,
    flagsHasAppend,
    flagsHasDirectory,
    flagsHasNoFollow,
    modeFileType,
    modePermissions,
    modeIsReg,
    modeIsDir,
    modeIsLnk,
    modeIsChr,
    modeIsBlk,
    modeIsFifo,
    modeIsSock,
} from "./constants.cp";

export {
    FsError,
    ErrorCode,
    SystemErrorInfo,
    formatErrorMessage,
    createWatchErrorInfo,
    createStatErrorInfo,
    fsErrorToErrorCode,
} from "./errors.cp";

export {
    isAbsolute,
    validatePath,
    endsWithSep,
    stripTrailingSlashes,
    normalizePath,
    resolvePath,
    joinPaths,
    dirname,
    basename,
    extname,
    splitSteps,
    splitOwnedSteps,
    freeOwnedSteps,
    joinSteps,
    relativePath,
    isSubpath,
    globMatchSegment,
    matchGlobSteps,
    toUnixTimestampMs,
    fromUnixTimestampMs,
    encodeBytes,
    decodeBytes,
} from "./path_util.cp";

export { Node } from "./node.cp";
export { Link, sortStringSlices } from "./link.cp";
export { Stats, StatFs } from "./stats.cp";
export { Dirent, Dir, freeDirentList } from "./dirent.cp";
export { FsEventType, FsEventRecord, EventBus } from "./events.cp";
export { File } from "./fd.cp";
export { Superblock, SuperblockOptions, ParentResolution } from "./superblock.cp";

export {
    StatOptions,
    ReaddirOptions,
    ReadFileOptions,
    OpendirOptions,
    GlobOptions,
} from "./volume_read.cp";

export {
    MkdirOptions,
    RmdirOptions,
    RmOptions,
    WriteFileOptions,
    CpOptions,
} from "./volume_write.cp";

export { MountEntry } from "./volume_meta.cp";
export { JsonFileEntry, DirectoryJson, FlatJsonPair } from "./volume_json.cp";
export { ReadStream, ReadStreamOptions, WriteStream, WriteStreamOptions } from "./streams.cp";
export { FSWatcher, WatchOptions, StatWatcher, StatWatchOptions, StatChange, freeEventList } from "./watcher.cp";
export { FileHandle, FsPromises } from "./promises.cp";

export {
    Volume,
    MemFs,
    MemFsInstance,
    createFsFromVolume,
    memfs,
    memfsFromJsonString,
} from "./volume.cp";
