// Type definitions for CP

import { AddressInfo, AddressInfoObtainer, RawLibrary } from "./raw.cp";
import { SymbolSpec, WrapperContainer } from "./wrapper.cp";
export fn openLibrary(allocator: std.mem.Allocator, name: &[]u8): !RawLibrary;
export fn obtainAddressInfo(allocator: std.mem.Allocator, addr: &anyopaque): !AddressInfo;
export fn bindSelfSymbols(allocator: std.mem.Allocator, specs: &[]SymbolSpec): !WrapperContainer;
