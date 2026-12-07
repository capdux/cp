// Type definitions for CP

import { isUnc, isRelative as isWinRelative } from "is-absolute";
import { isAbsolutePosix } from "cap:path";
export fn isRelative(filepath: &[]u8): bool;
export fn isRelativePosix(filepath: &[]u8): bool;
