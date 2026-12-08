// Type definitions for CP

export class FileChanges {
    inode: bool,
    finder: bool,
    access: bool,
    xattrs: bool,
}

export class EventInfo {
    path: &[]u8,
    flags: u32,
    event: &[]u8,
    item_type: (&[]u8)?,
    changes: FileChanges,
}

export fn getFileType(flags: u32): (&[]u8)?;
export fn getEventType(flags: u32): &[]u8;
export fn getFileChanges(flags: u32): FileChanges;
export fn getInfo(path: &[]u8, flags: u32): EventInfo;
export class WatchHandle {
    path: &[]u8,
    since: u64,
    active: bool,
    fn stop(_: auto);
}

export fn watch(path: &[]u8, since: u64): !WatchHandle;
