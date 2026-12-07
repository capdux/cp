// Defaults parsing from GIT_*_PATHSPECS environment variables (gix-pathspec/src/defaults.rs)
const std = @import("std");
import { Defaults, MagicSignature, SearchMode, PathspecError } from "./index.cp";

pub struct PathspecEnv {
    pub git_glob_pathspecs: ([]const u8)? = null,
    pub git_noglob_pathspecs: ([]const u8)? = null,
    pub git_literal_pathspecs: ([]const u8)? = null,
    pub git_icase_pathspecs: ([]const u8)? = null,

    pub static fn fromProcess() -> PathspecEnv {
        return PathspecEnv {
            git_glob_pathspecs: getEnv("GIT_GLOB_PATHSPECS"),
            git_noglob_pathspecs: getEnv("GIT_NOGLOB_PATHSPECS"),
            git_literal_pathspecs: getEnv("GIT_LITERAL_PATHSPECS"),
            git_icase_pathspecs: getEnv("GIT_ICASE_PATHSPECS"),
        };
    }
}

fn getEnv(name: [*:0]const u8) -> ([]const u8)? {
    return if (ptr := std.c.getenv(name)) std.mem.span(ptr) else null;
}

pub fn parseGitBool(raw: []const u8) -> PathspecError!bool {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (trimmed.len == 0) return false;
    if (std.ascii.eqlIgnoreCase(trimmed, "true") or std.ascii.eqlIgnoreCase(trimmed, "yes") or std.ascii.eqlIgnoreCase(trimmed, "on") or std.mem.eql(u8, trimmed, "1")) return true;
    if (std.ascii.eqlIgnoreCase(trimmed, "false") or std.ascii.eqlIgnoreCase(trimmed, "no") or std.ascii.eqlIgnoreCase(trimmed, "off") or std.mem.eql(u8, trimmed, "0")) return false;
    const parsed = std.fmt.parseInt(i64, trimmed, 10) catch return PathspecError.InvalidEnvBoolean;
    return parsed != 0;
}

fn evalEnvBool(raw_opt: ([]const u8)?) -> PathspecError!bool? {
    return if (raw := raw_opt) try parseGitBool(raw) else null;
}

pub fn defaultsFromEnvironment(env: PathspecEnv) -> PathspecError!Defaults {
    const literal = (try evalEnvBool(env.git_literal_pathspecs)) orelse false;
    let signature = MagicSignature.empty();
    if (icase := try evalEnvBool(env.git_icase_pathspecs)) { if (icase) signature.insert(MagicSignature.ICASE); }
    if (literal) return Defaults { signature: signature, search_mode: SearchMode.Literal, literal: true };

    const glob_opt = try evalEnvBool(env.git_glob_pathspecs);
    let search_mode = SearchMode.ShellGlob;
    if (glob_val := glob_opt) { if (glob_val) search_mode = SearchMode.PathAwareGlob; }

    if (no_glob := try evalEnvBool(env.git_noglob_pathspecs)) {
        if ((glob_opt orelse false) and no_glob) return PathspecError.ConflictingGlobEnv;
        search_mode = SearchMode.Literal;
    }
    return Defaults { signature: signature, search_mode: search_mode, literal: false };
}

pub fn defaultsFromProcessEnv() -> PathspecError!Defaults {
    return defaultsFromEnvironment(PathspecEnv.fromProcess());
}
