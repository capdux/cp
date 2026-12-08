// Core constants, metadata structures, error types, and worker exclusion list
// for metro-file-map@0.88.1 (port of constants.js, workerExclusionList.js, flow-types.js).

const std = @import("std");

pub const VERSION: []const u8 = "0.88.1";

pub const GENERIC_PLATFORM: []const u8 = "g";
pub const NATIVE_PLATFORM: []const u8 = "native";
pub const DEPENDENCY_DELIM: u8 = 0;

pub const META_ID: usize = 0;
pub const META_MTIME: usize = 1;
pub const META_SIZE: usize = 2;
pub const META_VISITED: usize = 3;
pub const META_DEPENDENCIES: usize = 4;
pub const META_SHA1: usize = 5;
pub const META_SYMLINK: usize = 6;

pub const MODULE_TYPE_MODULE: u8 = 0;
pub const MODULE_TYPE_PACKAGE: u8 = 1;

pub err FileMapError {
    DuplicateHasteCandidates,
    HasteConflicts,
    InvalidPath,
    PathOutsideRoot,
    SymlinkLoop,
    WatchmanUnavailable,
    CacheCorrupted,
    CrawlFailed,
    WatcherFailed,
    NotFound,
    OutOfMemory,
}

pub enum SymlinkKind {
    None = 0,
    Relative = 1,
    Absolute = 2,
}

/// Metadata stored per file entry in TreeFS (mirrors Metro's 7-tuple FileMetaData).
pub struct FileMetaData {
    pub id: []const u8 = "";
    pub mtime: i64 = 0;
    pub size: u64 = 0;
    pub visited: bool = false;
    pub dependencies: []const u8 = "";
    pub sha1: ([]const u8)? = null;
    pub symlink_target: ([]const u8)? = null;

    pub fn isSymlink(): bool {
        return _.symlink_target != null;
    }

    pub fn hasSha1(): bool {
        return _.sha1 != null;
    }

    pub fn hasId(): bool {
        return _.id.len > 0;
    }

    pub fn equals(other: FileMetaData): bool {
        if (_.mtime != other.mtime || _.size != other.size) return false;
        if (!std.mem.eql(u8, _.id, other.id)) return false;
        if (!std.mem.eql(u8, _.dependencies, other.dependencies)) return false;
        if (_.sha1 == null && other.sha1 != null) return false;
        if (_.sha1 != null && other.sha1 == null) return false;
        if (_.sha1 != null && other.sha1 != null && !std.mem.eql(u8, _.sha1.?, other.sha1.?)) return false;
        if (_.symlink_target == null && other.symlink_target != null) return false;
        if (_.symlink_target != null && other.symlink_target == null) return false;
        if (_.symlink_target != null && other.symlink_target != null && !std.mem.eql(u8, _.symlink_target.?, other.symlink_target.?)) return false;
        return true;
    }
}

pub enum ChangeEventType {
    Add = 0,
    Change = 1,
    Delete = 2,
}

pub struct RawFileChange {
    pub event: ChangeEventType = ChangeEventType.Change;
    pub relative_path: []const u8 = "";
    pub mtime: i64 = 0;
    pub size: u64 = 0;
    pub is_symlink: bool = false;
    pub symlink_target: ([]const u8)? = null;
}

pub struct FileEntry {
    pub path: []const u8 = "";
    pub meta: FileMetaData = FileMetaData{},
}

pub struct FileSystemDelta {
    pub added: []FileEntry = &.{};
    pub modified: []FileEntry = &.{};
    pub removed: [][]const u8 = &.{};

    pub fn isEmpty(): bool {
        return _.added.len == 0 && _.modified.len == 0 && _.removed.len == 0;
    }

    pub fn totalChanges(): usize {
        return _.added.len + _.modified.len + _.removed.len;
    }
}

/// Binary/media extensions excluded from worker JS/Haste/dependency scanning
/// (exact port of `src/workerExclusionList.js`).
pub const WORKER_EXCLUSION_LIST: [35][]const u8 = [
    ".json",
    ".map",
    ".snap",
    ".bmp",
    ".gif",
    ".ico",
    ".jpeg",
    ".jpg",
    ".png",
    ".svg",
    ".tiff",
    ".tif",
    ".webp",
    ".aac",
    ".avi",
    ".mp3",
    ".mp4",
    ".mpeg",
    ".mpg",
    ".ogg",
    ".wav",
    ".webm",
    ".wmv",
    ".eot",
    ".otf",
    ".ttf",
    ".woff",
    ".woff2",
    ".pdf",
    ".zip",
    ".gz",
    ".tar",
    ".tgz",
    ".jar",
    ".apk",
];

/// Return true if `file_path` ends with an extension in `WORKER_EXCLUSION_LIST` (case-insensitive).
pub fn isExcludedFromWorker(file_path: []const u8): bool {
    const dot = std.mem.lastIndexOfScalar(u8, file_path, '.') orelse return false;
    const ext = file_path[dot..];
    for (ex of WORKER_EXCLUSION_LIST) {
        if (std.ascii.eqlIgnoreCase(ext, ex)) return true;
    }
    return false;
}

/// Check if `file_path` matches any extension in `allowed_extensions` (entries without leading dot, e.g. `"js"`).
pub fn hasAllowedExtension(file_path: []const u8, allowed_extensions: []const []const u8): bool {
    if (allowed_extensions.len == 0) return true;
    const dot = std.mem.lastIndexOfScalar(u8, file_path, '.') orelse return false;
    const ext = file_path[dot + 1 ..];
    for (allowed of allowed_extensions) {
        if (std.ascii.eqlIgnoreCase(ext, allowed)) return true;
    }
    return false;
}
