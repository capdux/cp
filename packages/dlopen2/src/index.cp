// Source: crates.io/dlopen2@0.9.0 (https://github.com/OpenByteDev/dlopen2, MIT) | Upstream LOC: 2272 -> CP LOC: 1985 (87.4%)
// Safe dynamic link library loading across three layers: `raw`, `symbor`, and `wrapper`.

const std = @import("std");
export * from "./err.cp";
export * from "./utils.cp";
export * from "./raw.cp";
export * from "./raw_unix.cp";
export * from "./raw_windows.cp";
export * from "./symbor.cp";
export * from "./symbor_types.cp";
export * from "./wrapper.cp";
export * from "./wrapper_multi.cp";

import { AddressInfo, AddressInfoObtainer, RawLibrary } from "./raw.cp";
import { SymbolSpec, WrapperContainer } from "./wrapper.cp";

/// Open a dynamic library by path or SONAME using default flags (`RTLD_LOCAL | RTLD_LAZY`).
pub fn openLibrary(allocator: std.mem.Allocator, name: []const u8): !RawLibrary {
    return RawLibrary.open(allocator, name);
}

/// Resolve dynamic library address metadata for `addr` via `dladdr(3)`.
pub fn obtainAddressInfo(allocator: std.mem.Allocator, addr: *const anyopaque): !AddressInfo {
    const obt = AddressInfoObtainer.init();
    return obt.obtain(allocator, addr);
}

/// Convenience helper: open the current process and bind a slice of `SymbolSpec` entries.
pub fn bindSelfSymbols(allocator: std.mem.Allocator, specs: []const SymbolSpec): !WrapperContainer {
    return WrapperContainer.loadSelf(allocator, specs);
}
