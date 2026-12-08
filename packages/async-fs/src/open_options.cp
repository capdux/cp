// async-fs/src/open_options.cp — OpenOptions builder and SeekFrom
const std = @import("std");
import {
    O_RDONLY,
    O_WRONLY,
    O_RDWR,
    O_CREAT,
    O_EXCL,
    O_TRUNC,
    O_APPEND,
    O_CLOEXEC,
    SEEK_SET,
    SEEK_CUR,
    SEEK_END,
} from "cap:sys";
import { AsyncFsError } from "./metadata.cp";

/// Seek anchor mirroring `std::io::SeekFrom`.
pub enum SeekWhence {
    Start,
    End,
    Current,

    pub fn toPosix(): i32 {
        return switch (_) {
            .Start => SEEK_SET,
            .Current => SEEK_CUR,
            .End => SEEK_END,
        };
    }
}

pub struct SeekFrom {
    whence: SeekWhence,
    offset: i64,

    pub static fn start(pos: u64): SeekFrom {
        return SeekFrom { whence: SeekWhence.Start, offset: @intCast(pos) };
    }

    pub static fn end(off: i64): SeekFrom {
        return SeekFrom { whence: SeekWhence.End, offset: off };
    }

    pub static fn current(off: i64): SeekFrom {
        return SeekFrom { whence: SeekWhence.Current, offset: off };
    }
}

/// Configures options and flags for opening a `File` (mirroring `async_fs::OpenOptions` + `unix::OpenOptionsExt`).
pub struct OpenOptions {
    opt_read: bool,
    opt_write: bool,
    opt_append: bool,
    opt_truncate: bool,
    opt_create: bool,
    opt_create_new: bool,
    opt_mode: u32,
    opt_custom_flags: i32,

    pub static fn new(): OpenOptions {
        return OpenOptions {
            opt_read: false,
            opt_write: false,
            opt_append: false,
            opt_truncate: false,
            opt_create: false,
            opt_create_new: false,
            opt_mode: 0o666,
            opt_custom_flags: 0,
        };
    }

    pub fn read(*_, val: bool): *OpenOptions {
        _.opt_read = val;
        return _;
    }

    pub fn write(*_, val: bool): *OpenOptions {
        _.opt_write = val;
        return _;
    }

    pub fn append(*_, val: bool): *OpenOptions {
        _.opt_append = val;
        return _;
    }

    pub fn truncate(*_, val: bool): *OpenOptions {
        _.opt_truncate = val;
        return _;
    }

    pub fn create(*_, val: bool): *OpenOptions {
        _.opt_create = val;
        return _;
    }

    pub fn createNew(*_, val: bool): *OpenOptions {
        _.opt_create_new = val;
        return _;
    }

    /// Unix `OpenOptionsExt::mode`: sets the permission bits used when creating a new file.
    pub fn mode(*_, m: u32): *OpenOptions {
        _.opt_mode = m;
        return _;
    }

    /// Unix `OpenOptionsExt::custom_flags`: passes additional `O_*` flags to `open()`.
    pub fn customFlags(*_, flags: i32): *OpenOptions {
        _.opt_custom_flags = flags;
        return _;
    }

    pub fn creationMode(): u32 {
        return _.opt_mode;
    }

    /// Validate option combinations and compute the POSIX `open(2)` flags bitmask.
    pub fn toPosixFlags(): !i32 {
        const eff_write = _.opt_write || _.opt_append;
        if (!_.opt_read && !eff_write) {
            return AsyncFsError.InvalidInput;
        }
        if ((_.opt_truncate || _.opt_create || _.opt_create_new) && !eff_write) {
            return AsyncFsError.InvalidInput;
        }
        let access_flag: i32 = O_RDONLY;
        if (_.opt_read && eff_write) {
            access_flag = O_RDWR;
        } else if (eff_write) {
            access_flag = O_WRONLY;
        }
        let flags: i32 = access_flag | O_CLOEXEC | _.opt_custom_flags;
        if (_.opt_append) flags |= O_APPEND;
        if (_.opt_truncate) flags |= O_TRUNC;
        if (_.opt_create_new) {
            flags |= O_CREAT | O_EXCL;
        } else if (_.opt_create) {
            flags |= O_CREAT;
        }
        return flags;
    }
}
