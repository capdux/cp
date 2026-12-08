// Type definitions for CP

import { ContainingDirectory, AutoRemove } from "./forksafe.cp";
import { WritableHandle, ClosedHandle } from "./handle.cp";
export fn new(alloc: std.mem.Allocator, containing_directory: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove): !WritableHandle;
export fn newWithPermissions(alloc: std.mem.Allocator, containing_directory: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove, perm_mode: u32): !WritableHandle;
export fn writableAt(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove): !WritableHandle;
export fn writableAtWithPermissions(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove, perm_mode: u32): !WritableHandle;
export fn markAt(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove): !ClosedHandle;
export fn markAtWithPermissions(alloc: std.mem.Allocator, path: &[]u8, directory: ContainingDirectory, cleanup: AutoRemove, perm_mode: u32): !ClosedHandle;
