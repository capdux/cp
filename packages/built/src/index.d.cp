// Type definitions for CP

import { writeFile } from "cap:sys";
import { EnvironmentMap } from "./environment.cp";
import { Dependencies } from "./dependencies.cp";
import { GitHeadInfo, getRepoHead, writeGitVersion } from "./git.cp";
import { writeTime } from "./build_time.cp";
import { SOURCE_DATE_EPOCH, fmtStrArray, writeVariable } from "./util.cp";
export class BuiltOptions {
    manifest_dir: (&[]u8)?,
    lockfile_content: (&[]u8)?,
    include_git: bool,
    include_time: bool,
    fn default(): BuiltOptions;
}

export fn writeBuiltToBuffer(alloc: std.mem.Allocator, envmap: &mut EnvironmentMap, opts: BuiltOptions): ![]u8;
export fn writeBuiltFileWithOpts(alloc: std.mem.Allocator, envmap: &mut EnvironmentMap, opts: BuiltOptions, dst_path: &[]u8): !void;
