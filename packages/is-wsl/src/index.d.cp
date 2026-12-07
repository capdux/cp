// Type definitions for CP

import { readFile } from "cap:sys";
import { isDocker } from "is-docker";
export fn containsMicrosoft(text: &[]u8): bool;
export fn getOsRelease(alloc: std.mem.Allocator): ![]u8;
export fn procVersionIncludesMicrosoft(): bool;
export fn isWslFrom(is_linux: bool, os_release: (&[]u8)?, proc_version: (&[]u8)?, in_docker: bool): bool;
export fn isWsl(): bool;
export fn computeIsWsl(): bool;
