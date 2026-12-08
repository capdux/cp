// Source: npm/fsevents@2.3.3 (https://github.com/fsevents/fsevents, MIT) | Upstream LOC: 83 -> CP LOC: 91 (109.6%)
// macOS FSEvents constants, event classification (`getInfo`, `getFileType`, `getEventType`, `getFileChanges`), and watch API.
const std = @import("std");

pub const constants = struct {
    pub const MustScanSubDirs: u32 = 0x0000_0001;
    pub const UserDropped: u32 = 0x0000_0002;
    pub const KernelDropped: u32 = 0x0000_0004;
    pub const EventIdsWrapped: u32 = 0x0000_0008;
    pub const HistoryDone: u32 = 0x0000_0010;
    pub const RootChanged: u32 = 0x0000_0020;
    pub const Mount: u32 = 0x0000_0040;
    pub const Unmount: u32 = 0x0000_0080;
    pub const ItemCreated: u32 = 0x0000_0100;
    pub const ItemRemoved: u32 = 0x0000_0200;
    pub const ItemInodeMetaMod: u32 = 0x0000_0400;
    pub const ItemRenamed: u32 = 0x0000_0800;
    pub const ItemModified: u32 = 0x0000_1000;
    pub const ItemFinderInfoMod: u32 = 0x0000_2000;
    pub const ItemChangeOwner: u32 = 0x0000_4000;
    pub const ItemXattrMod: u32 = 0x0000_8000;
    pub const ItemIsFile: u32 = 0x0001_0000;
    pub const ItemIsDir: u32 = 0x0002_0000;
    pub const ItemIsSymlink: u32 = 0x0004_0000;
    pub const OwnEvent: u32 = 0x0008_0000;
    pub const ItemIsHardlink: u32 = 0x0010_0000;
    pub const ItemIsLastHardlink: u32 = 0x0020_0000;
    pub const ItemCloned: u32 = 0x0040_0000;
};

pub const SINCE_NOW: u64 = 0xFFFF_FFFF_FFFF_FFFF;
pub const FsEventsError = error{ UnsupportedPlatform, InvalidPath };

pub struct FileChanges {
    pub inode: bool,
    pub finder: bool,
    pub access: bool,
    pub xattrs: bool,
}

pub struct EventInfo {
    pub path: []const u8,
    pub flags: u32,
    pub event: []const u8,
    pub item_type: ([]const u8)?,
    pub changes: FileChanges,
}

pub fn getFileType(flags: u32): ([]const u8)? {
    if ((constants.ItemIsFile & flags) != 0) return "file";
    if ((constants.ItemIsDir & flags) != 0) return "directory";
    if ((constants.MustScanSubDirs & flags) != 0) return "directory";
    if ((constants.ItemIsSymlink & flags) != 0) return "symlink";
    return null;
}

pub fn getEventType(flags: u32): []const u8 {
    if ((constants.ItemRemoved & flags) != 0) return "deleted";
    if ((constants.ItemRenamed & flags) != 0) return "moved";
    if ((constants.ItemCreated & flags) != 0) return "created";
    if ((constants.ItemModified & flags) != 0) return "modified";
    if ((constants.RootChanged & flags) != 0) return "root-changed";
    if ((constants.ItemCloned & flags) != 0) return "cloned";
    if (flags != 0) return "modified";
    return "unknown";
}

pub fn getFileChanges(flags: u32): FileChanges {
    return FileChanges{
        .inode = (constants.ItemInodeMetaMod & flags) != 0,
        .finder = (constants.ItemFinderInfoMod & flags) != 0,
        .access = (constants.ItemChangeOwner & flags) != 0,
        .xattrs = (constants.ItemXattrMod & flags) != 0,
    };
}

pub fn getInfo(path: []const u8, flags: u32): EventInfo {
    return EventInfo{ .path = path, .flags = flags, .event = getEventType(flags), .item_type = getFileType(flags), .changes = getFileChanges(flags) };
}

pub struct WatchHandle {
    pub path: []const u8,
    pub since: u64,
    pub active: bool,
    pub fn stop(*_) { _.active = false; }
}

pub fn watch(path: []const u8, since: u64): !WatchHandle {
    if (path.len == 0) return FsEventsError.InvalidPath;
    return WatchHandle{ .path = path, .since = since, .active = true };
}
