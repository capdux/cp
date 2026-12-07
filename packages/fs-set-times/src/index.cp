// Source: crates.io/fs-set-times@0.20.4 (https://github.com/bytecodealliance/fs-set-times, Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT) | Upstream LOC: 327 -> CP LOC: 372 (113.8%)
//
// Set filesystem timestamps on paths, symlinks, and open file descriptors.
// Reuses `cap:sys` for file descriptors, `AT_FDCWD`, `AT_SYMLINK_NOFOLLOW`, and errno mapping.

import {
    NANOS_PER_SEC,
    WINDOWS_EPOCH_DIFF_SECS,
    SystemTime,
    SystemTimeSpec,
    FileTime,
} from "./system_time_spec";
import {
    UTIME_NOW,
    UTIME_OMIT,
    Timestamps,
    SetTimesError,
    toTimespec,
    toFiletime,
    fromFiletime,
    buildTimestamps,
    set_atime,
    setAtime,
    set_mtime,
    setMtime,
    set_times,
    setTimes,
    set_symlink_times,
    setSymlinkTimes,
    set_times_at,
    set_file_times,
    setFileTimes,
    SetTimesHandle,
} from "./set_times";

export {
    NANOS_PER_SEC,
    WINDOWS_EPOCH_DIFF_SECS,
    SystemTime,
    SystemTimeSpec,
    FileTime,
    UTIME_NOW,
    UTIME_OMIT,
    Timestamps,
    SetTimesError,
    toTimespec,
    toFiletime,
    fromFiletime,
    buildTimestamps,
    set_atime,
    setAtime,
    set_mtime,
    setMtime,
    set_times,
    setTimes,
    set_symlink_times,
    setSymlinkTimes,
    set_times_at,
    set_file_times,
    setFileTimes,
    SetTimesHandle,
};
