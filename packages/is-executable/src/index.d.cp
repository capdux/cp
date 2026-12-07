// Type definitions for CP

import { eqIgnoreCase, rfindByte } from "cap:ascii";
import { exists } from "cap:fs";
export fn is_executable(path: &[]u8): bool;
export fn isExecutable(path: &[]u8): bool;
export trait IsExecutable {
    fn is_executable(): bool;
}

export class PathRef {
    path: &[]u8,
    fn new(path: &[]u8): PathRef;
    fn is_executable(): bool;
}

export fn unixIsExecutable(path: &[]u8): bool;
export fn pathExtension(path: &[]u8): (&[]u8)?;
export fn matchesPathext(path: &[]u8, pathext: &[]u8): bool;
export fn isValidWindowsBinaryType(binary_type: u32): bool;
export fn windowsIsExecutable(path: &[]u8): bool;
export fn wasmIsExecutable(_path: &[]u8): bool;
