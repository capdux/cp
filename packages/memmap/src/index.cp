// Source: crates.io/memmap@0.7.0 (https://github.com/danburkert/memmap-rs, MIT/Apache-2.0) | Upstream LOC: 1143 -> CP LOC: 940 (82.2%)
//
// Cross-platform memory-mapped file and anonymous I/O buffers ported to pure CP.

export {
    MmapError,
    Protection,
    MapMode,
    Advice,
    pageSize,
    pageOffset,
    alignDownToPage,
    alignUpToPage,
    validateRange,
} from "./error.cp";

export {
    RawFd,
    getFdSize,
    openReadOnly,
    openReadWrite,
    closeFd,
    MmapInner,
} from "./unix.cp";

export {
    PAGE_NOACCESS,
    PAGE_READONLY,
    PAGE_READWRITE,
    PAGE_WRITECOPY,
    PAGE_EXECUTE_READ,
    PAGE_EXECUTE_READWRITE,
    PAGE_EXECUTE_WRITECOPY,
    FILE_MAP_COPY,
    FILE_MAP_WRITE,
    FILE_MAP_READ,
    FILE_MAP_ALL_ACCESS,
    FILE_MAP_EXECUTE,
    WINDOWS_ALLOCATION_GRANULARITY,
    WindowsViewOffset,
    toWindowsPageProtect,
    toWindowsFileMapAccess,
    WindowsMappingSpec,
} from "./windows.cp";

export {
    Mmap,
    MmapMut,
    MmapOptions,
} from "./mmap.cp";
