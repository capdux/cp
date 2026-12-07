// Type definitions for CP

import { NANOS_PER_SEC, WINDOWS_EPOCH_DIFF_SECS, SystemTime, SystemTimeSpec, FileTime } from "./system_time_spec";
import { UTIME_NOW, UTIME_OMIT, Timestamps, SetTimesError, toTimespec, toFiletime, fromFiletime, buildTimestamps, set_atime, setAtime, set_mtime, setMtime, set_times, setTimes, set_symlink_times, setSymlinkTimes, set_times_at, set_file_times, setFileTimes, SetTimesHandle } from "./set_times";
