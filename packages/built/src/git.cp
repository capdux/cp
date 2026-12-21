// built/src/git.cp — Git repository HEAD, commit hash, and description metadata
const std = @import("std");
import { readFile } from "cap:sys";
import { BuiltError, fmtOptionStr, fmtOptionBool, writeVariable } from "./util.cp";
import { EnvironmentMap } from "./environment.cp";

pub const SHORT_HASH_LENGTH: usize = 8;

/// Resolved Git HEAD reference and commit hash pair.
pub struct GitHeadInfo {
    head_ref: ([]u8)?,
    commit_hash: ([]u8)?,
    commit_hash_short: ([]u8)?,
    version_desc: ([]u8)?,
    dirty: bool?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (r := _.head_ref) unsafe { alloc.free(r); }
        if (h := _.commit_hash) unsafe { alloc.free(h); }
        if (s := _.commit_hash_short) unsafe { alloc.free(s); }
        if (v := _.version_desc) unsafe { alloc.free(v); }
        _.head_ref = null;
        _.commit_hash = null;
        _.commit_hash_short = null;
        _.version_desc = null;
        _.dirty = null;
    }
}

/// Resolve a `.git` directory path by walking upward from `start_dir`.
pub fn findGitDir(alloc: std.mem.Allocator, start_dir: []const u8): !([]u8)? {
    let cur = try unsafe { alloc.dupe(u8, start_dir) };
    defer { unsafe { alloc.free(cur); } }
    let depth: usize = 0;
    while (depth < 64) {
        const head_path = try std.fmt.allocPrint(alloc, "{s}/.git/HEAD", .{cur});
        defer { unsafe { alloc.free(head_path); } }
        const content_opt = readFile(alloc, head_path) catch null;
        if (content := content_opt) {
            unsafe { alloc.free(content); }
            return try std.fmt.allocPrint(alloc, "{s}/.git", .{cur});
        }
        const slash = std.mem.lastIndexOfScalar(u8, cur, '/') orelse return null;
        if (slash == 0) return null;
        const parent = try unsafe { alloc.dupe(u8, cur[0..slash]) };
        unsafe { alloc.free(cur); }
        cur = parent;
        depth += 1;
    }
    return null;
}

/// Read `HEAD` and resolve symbolic references (loose ref or `packed-refs`) in `git_dir`.
pub fn getRepoHead(alloc: std.mem.Allocator, repo_root: []const u8): !GitHeadInfo {
    const git_dir_opt = try findGitDir(alloc, repo_root);
    const git_dir = git_dir_opt orelse {
        return GitHeadInfo {
            head_ref: null,
            commit_hash: null,
            commit_hash_short: null,
            version_desc: null,
            dirty: null,
        };
    };
    defer { unsafe { alloc.free(git_dir); } }

    const head_path = try std.fmt.allocPrint(alloc, "{s}/HEAD", .{git_dir});
    defer { unsafe { alloc.free(head_path); } }
    const head_raw = readFile(alloc, head_path) catch return BuiltError.GitInvalidHead;
    defer { unsafe { alloc.free(head_raw); } }
    const head_trimmed = std.mem.trim(u8, head_raw, " \t\r\n");

    let head_ref: ([]u8)? = null;
    let commit_hash: ([]u8)? = null;
    errdefer {
        if (r := head_ref) unsafe { alloc.free(r); }
        if (h := commit_hash) unsafe { alloc.free(h); }
    }

    if (std.mem.startsWith(u8, head_trimmed, "ref: ")) {
        const ref_name = std.mem.trim(u8, head_trimmed[5..], " \t\r\n");
        head_ref = try unsafe { alloc.dupe(u8, ref_name) };
        const loose_path = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ git_dir, ref_name });
        defer { unsafe { alloc.free(loose_path); } }
        const loose_opt = readFile(alloc, loose_path) catch null;
        if (loose := loose_opt) {
            defer { unsafe { alloc.free(loose); } }
            const hash_str = std.mem.trim(u8, loose, " \t\r\n");
            if (hash_str.len >= SHORT_HASH_LENGTH) {
                commit_hash = try unsafe { alloc.dupe(u8, hash_str) };
            }
        } else {
            const packed_path = try std.fmt.allocPrint(alloc, "{s}/packed-refs", .{git_dir});
            defer { unsafe { alloc.free(packed_path); } }
            const packed_opt = readFile(alloc, packed_path) catch null;
            if (packed_buf := packed_opt) {
                defer { unsafe { alloc.free(packed_buf); } }
                if (found := lookupPackedRef(packed_buf, ref_name)) {
                    commit_hash = try unsafe { alloc.dupe(u8, found) };
                }
            }
        }
    } else if (head_trimmed.len >= SHORT_HASH_LENGTH) {
        commit_hash = try unsafe { alloc.dupe(u8, head_trimmed) };
    }

    let short_hash: ([]u8)? = null;
    let ver_desc: ([]u8)? = null;
    if (h := commit_hash) {
        const slen = if (h.len >= SHORT_HASH_LENGTH) SHORT_HASH_LENGTH else h.len;
        short_hash = try unsafe { alloc.dupe(u8, h[0..slen]) };
        ver_desc = try unsafe { alloc.dupe(u8, h[0..slen]) };
    }

    return GitHeadInfo {
        head_ref: head_ref,
        commit_hash: commit_hash,
        commit_hash_short: short_hash,
        version_desc: ver_desc,
        dirty: false,
    };
}

fn lookupPackedRef(packed_content: []const u8, ref_name: []const u8): ([]const u8)? {
    let lines = std.mem.splitScalar(u8, packed_content, '\n');
    while (raw := lines.next()) {
        const line = std.mem.trim(u8, raw, " \t\r");
        if (line.len == 0 || line[0] == '#' || line[0] == '^') continue;
        const sp = std.mem.indexOfScalar(u8, line, ' ') orelse continue;
        const hash = line[0..sp];
        const rname = std.mem.trimStart(u8, line[sp + 1..], " ");
        if (std.mem.eql(u8, rname, ref_name)) {
            return hash;
        }
    }
    return null;
}

/// Emit `GIT_VERSION`, `GIT_DIRTY`, `GIT_COMMIT_HASH`, `GIT_COMMIT_HASH_SHORT`, `GIT_HEAD_REF`.
pub fn writeGitVersion(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    envmap: *EnvironmentMap,
    info: GitHeadInfo,
): !void {
    let ver_opt: ([]const u8)? = info.version_desc;
    if (ov := try envmap.getOverrideOptionStr(alloc, "GIT_VERSION")) {
        ver_opt = ov;
    }
    const ver_fmt = try fmtOptionStr(alloc, ver_opt);
    defer { unsafe { alloc.free(ver_fmt); } }
    try writeVariable(alloc, out, "GIT_VERSION", "Option<&str>", ver_fmt, "If the crate was compiled from within a git-repository, `GIT_VERSION` contains HEAD's tag.");

    let dirty_opt: bool? = info.dirty;
    if (ov_dirty := try envmap.getOverrideBool(alloc, "GIT_DIRTY")) {
        dirty_opt = ov_dirty;
    }
    try writeVariable(alloc, out, "GIT_DIRTY", "Option<bool>", fmtOptionBool(dirty_opt), "If the repository had dirty/staged files.");

    let hash_opt: ([]const u8)? = info.commit_hash;
    if (ov_hash := try envmap.getOverrideOptionStr(alloc, "GIT_COMMIT_HASH")) {
        hash_opt = ov_hash;
    }
    const hash_fmt = try fmtOptionStr(alloc, hash_opt);
    defer { unsafe { alloc.free(hash_fmt); } }
    try writeVariable(alloc, out, "GIT_COMMIT_HASH", "Option<&str>", hash_fmt, "If the crate was compiled from within a git-repository, `GIT_COMMIT_HASH` contains HEAD's full commit SHA-1 hash.");

    let short_opt: ([]const u8)? = info.commit_hash_short;
    if (ov_short := try envmap.getOverrideOptionStr(alloc, "GIT_COMMIT_HASH_SHORT")) {
        short_opt = ov_short;
    }
    const short_fmt = try fmtOptionStr(alloc, short_opt);
    defer { unsafe { alloc.free(short_fmt); } }
    try writeVariable(alloc, out, "GIT_COMMIT_HASH_SHORT", "Option<&str>", short_fmt, "If the crate was compiled from within a git-repository, `GIT_COMMIT_HASH_SHORT` contains HEAD's short commit SHA-1 hash.");

    let ref_opt: ([]const u8)? = info.head_ref;
    if (ov_ref := try envmap.getOverrideOptionStr(alloc, "GIT_HEAD_REF")) {
        ref_opt = ov_ref;
    }
    const ref_fmt = try fmtOptionStr(alloc, ref_opt);
    defer { unsafe { alloc.free(ref_fmt); } }
    try writeVariable(alloc, out, "GIT_HEAD_REF", "Option<&str>", ref_fmt, "If the crate was compiled from within a git-repository, `GIT_HEAD_REF` contains full name to the reference pointed to by HEAD.");
}
