// Source: crates.io/built@0.9.0 (https://github.com/lukaslueg/built, MIT) | Upstream LOC: 1791 -> CP LOC: 1561 (87.2%)
// Provides a crate with information from the time it was built.
// Pure CP port of crates.io/built@0.9.0.

const std = @import("std");
import { writeFile } from "cap:sys";

export {
    CIPlatform,
    CiEnvMapping,
    CI_ENV_MAPPINGS,
    GENERIC_CI_KEYS,
    EnvLookupFn,
    EnvPair,
    detectCiWithLookup,
    detectCiFromPairs,
    getOsEnv,
    detectCi,
} from "./ci.cp";

export {
    SOURCE_DATE_EPOCH,
    BUILT_OVERRIDE_PREFIX,
    BUILT_OVERRIDE_NONE,
    BuiltError,
    NameVersion,
    ParsedDependencyVersion,
    parseVersions,
    appendEscapedDefault,
    escapeDefaultAlloc,
    fmtOptionStr,
    fmtOptionBool,
    writeVariable,
    writeStrVariable,
    fmtStrArray,
    fmtTupleArray,
    parseEnvBool,
    parseEnvI64,
    parseEnvU8,
    parseEnvOptionStr,
    parseEnvStrList,
    sortStrings,
} from "./util.cp";

export {
    ZonedDateTime,
    Timestamp,
    strptime,
    getSourceDateEpochFromEnv,
    writeTime,
} from "./build_time.cp";

export {
    EnvironmentValueState,
    EnvironmentEntry,
    EnvironmentMap,
} from "./environment.cp";

export {
    LockfilePackage,
    Dependencies,
} from "./dependencies.cp";

export {
    SHORT_HASH_LENGTH,
    GitHeadInfo,
    findGitDir,
    getRepoHead,
    writeGitVersion,
} from "./git.cp";

import { EnvironmentMap } from "./environment.cp";
import { Dependencies } from "./dependencies.cp";
import { GitHeadInfo, getRepoHead, writeGitVersion } from "./git.cp";
import { writeTime } from "./build_time.cp";
import { SOURCE_DATE_EPOCH, fmtStrArray, writeVariable } from "./util.cp";

/// Options controlling what sections `writeBuiltToBuffer` / `writeBuiltFileWithOpts` emit.
pub struct BuiltOptions {
    manifest_dir: ([]const u8)?,
    lockfile_content: ([]const u8)?,
    include_git: bool,
    include_time: bool,

    pub static fn default(): BuiltOptions {
        return BuiltOptions {
            manifest_dir: null,
            lockfile_content: null,
            include_git: true,
            include_time: true,
        };
    }
}

/// Generate the complete `built.rs` metadata file contents into an owned buffer.
pub fn writeBuiltToBuffer(
    alloc: std.mem.Allocator,
    envmap: *EnvironmentMap,
    opts: BuiltOptions,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    try out.appendSlice(alloc, "//\n// EVERYTHING BELOW THIS POINT WAS AUTO-GENERATED DURING COMPILATION. DO NOT MODIFY.\n//\n");
    try envmap.writeCi(alloc, &out);
    try envmap.writeEnv(alloc, &out);
    try envmap.writeFeatures(alloc, &out);
    try envmap.writeCompilerVersion(alloc, &out);
    try envmap.writeCfg(alloc, &out);

    if (opts.include_git) {
        if (mdir := opts.manifest_dir) {
            let ginfo = try getRepoHead(alloc, mdir);
            defer ginfo.deinit(alloc);
            try writeGitVersion(alloc, &out, envmap, ginfo);
        }
    }

    if (lock_txt := opts.lockfile_content) {
        let deps = try Dependencies.parseLockfileContent(alloc, lock_txt);
        defer deps.deinit(alloc);
        const root_pkg = envmap.get("CARGO_PKG_NAME");
        try deps.writeDependencies(alloc, &out, root_pkg);
    }

    if (opts.include_time) {
        const ov_time = try envmap.getOverrideStr(alloc, "BUILT_TIME_UTC");
        const sde = envmap.get(SOURCE_DATE_EPOCH);
        try writeTime(alloc, &out, ov_time, sde);
    }

    const used_ov = try envmap.usedOverrideVars(alloc);
    defer { unsafe { alloc.free(used_ov); } }
    const ov_type = try std.fmt.allocPrint(alloc, "[&str; {d}]", .{used_ov.len});
    defer { unsafe { alloc.free(ov_type); } }
    const ov_val = try fmtStrArray(alloc, used_ov);
    defer { unsafe { alloc.free(ov_val); } }
    try writeVariable(alloc, &out, "OVERRIDE_VARIABLES_USED", ov_type, ov_val, "The override-variables that were used during compilation.");
    try out.appendSlice(alloc, "//\n// EVERYTHING ABOVE THIS POINT WAS AUTO-GENERATED DURING COMPILATION. DO NOT MODIFY.\n//\n");
    return out.toOwnedSlice(alloc);
}

/// Generate and write `built.rs` to `dst_path`.
pub fn writeBuiltFileWithOpts(
    alloc: std.mem.Allocator,
    envmap: *EnvironmentMap,
    opts: BuiltOptions,
    dst_path: []const u8,
): !void {
    const content = try writeBuiltToBuffer(alloc, envmap, opts);
    defer { unsafe { alloc.free(content); } }
    try writeFile(dst_path, content, 0o644);
}
