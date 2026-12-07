// Type definitions for CP

import { joinPosix, resolvePosix, longestCommonPathPosix } from "cap:path";
import { exists } from "cap:fs";
export class FindCacheDirOptions {
    name: &[]u8,
    cwd: (&[]u8)?,
    files: (&[]&[]u8)?,
    create: bool,
    cache_dir_env: (&[]u8)?,
}

export fn isIgnoredEnvVal(val: &[]u8): bool;
export fn isWritable(path: &[]u8): bool;
export fn useDirectory(dir: &[]u8, create_dir: bool): &[]u8;
export fn findPkgDir(start: &[]u8, out: []u8): (&[]u8)?;
export fn getNodeModuleDirectory(directory: &[]u8, buf: []u8): (&[]u8)?;
export fn findCacheDirectory(opts: FindCacheDirOptions, out: []u8): (&[]u8)?;
