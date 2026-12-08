// Type definitions for CP

export enum CppStdlib {
    LibStdCpp,
    LibCpp,
    PlatformDefault,
    Nothing
}

export fn resolveSelection(libstdcxx: bool, libcxx: bool, nothing: bool): CppStdlib;
export fn isConflictingRequest(libstdcxx: bool, libcxx: bool, nothing: bool): bool;
export fn defaultForHost(): &[]u8;
