// Type definitions for CP

import { isAbsolutePosix, isAbsoluteWindows, isDriveLetter, isSeparatorWindows } from "cap:path";
export fn posix(fp: &[]u8): bool;
export fn isUnc(fp: &[]u8): bool;
export fn isRelative(fp: &[]u8): bool;
export fn isRelativePosix(fp: &[]u8): bool;
export fn win32(fp: &[]u8): bool;
export fn isAbsolute(fp: &[]u8): bool;
