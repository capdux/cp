// BuildKit FileSync directory walker, stat model, .dockerignore filtering,
// follow-paths, hardlink tracking, and file/byte safety limits.
// Mirrors the walk/stat half of `crates.io/bollard@0.22.0/src/grpc/filesync.rs`.

const std = @import("std");
import { GrpcError } from "./error.cp";
import { FileMode, isTransferableXattr } from "./fsutil.cp";
import { PatternMatcher, matchComponent } from "./patternmatcher.cp";

/// BuildKit `fsutil.types.Stat` metadata for a walked filesystem entry.
pub struct FsStat {
    pub path: []u8,
    pub mode: FileMode,
    pub uid: u32 = 0,
    pub gid: u32 = 0,
    pub size: i64 = 0,
    pub mod_time_ns: i64 = 0,
    pub link_name: ([]u8)? = null,
    pub dev_major: i64 = 0,
    pub dev_minor: i64 = 0,
    pub xattrs: std.ArrayList(XattrPair),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) unsafe { alloc.free(_.path); }
        if (ln := _.link_name) unsafe { alloc.free(ln); }
        let i: usize = 0;
        while (i < _.xattrs.items.len) {
            unsafe { alloc.free(_.xattrs.items[i].name); }
            unsafe { alloc.free(_.xattrs.items[i].value); }
            i += 1;
        }
        _.xattrs.deinit(alloc);
        _.path = [];
        _.link_name = null;
    }
}

/// Transferable extended attribute (`user.*`).
pub struct XattrPair {
    pub name: []u8,
    pub value: []u8,
}

/// Walked entry pairing wire `FsStat` with its host absolute path for reading file bytes.
pub struct WalkEntry {
    pub id: u32,
    pub stat: FsStat,
    pub host_path: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stat.deinit(alloc);
        if (_.host_path.len > 0) unsafe { alloc.free(_.host_path); }
        _.host_path = [];
    }
}

/// Optional safety limits enforced during FileSync directory walks.
pub struct WalkLimits {
    pub max_files: u64? = null,
    pub max_bytes: u64? = null,

    pub static fn unlimited(): WalkLimits {
        return WalkLimits {};
    }

    pub static fn init(max_files: u64?, max_bytes: u64?): WalkLimits {
        return WalkLimits {
            max_files: max_files,
            max_bytes: max_bytes,
        };
    }
}

/// Running counters updated while walking a build context.
pub struct WalkCounters {
    pub files_seen: u64 = 0,
    pub dirs_seen: u64 = 0,
    pub symlinks_seen: u64 = 0,
    pub total_bytes: u64 = 0,

    pub fn checkLimits(limits: WalkLimits): GrpcError {
        if (mf := limits.max_files) {
            if (_.files_seen > mf) {
                return GrpcError.limitExceeded("FileSync walk exceeded max_files limit");
            }
        }
        if (mb := limits.max_bytes) {
            if (_.total_bytes > mb) {
                return GrpcError.limitExceeded("FileSync walk exceeded max_bytes limit");
            }
        }
        return GrpcError.ok();
    }
}

/// Filter options for a FileSync walk (matching `moby.filesync.v1.FileSync` gRPC metadata headers).
pub struct WalkOptions {
    pub include_patterns: []const []const u8 = [],
    pub exclude_patterns: []const []const u8 = [],
    pub follow_paths: []const []const u8 = [],
    pub limits: WalkLimits = WalkLimits.unlimited(),
    pub load_dockerignore: bool = true,
    pub dockerignore_filename: []const u8 = ".dockerignore",

    pub static fn defaultOptions(): WalkOptions {
        return WalkOptions {};
    }
}

/// Result of walking a local build context root directory.
pub struct WalkResult {
    pub ok: bool,
    pub entries: std.ArrayList(WalkEntry),
    pub counters: WalkCounters,
    pub err: GrpcError,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(alloc);
            i += 1;
        }
        _.entries.deinit(alloc);
    }

    pub fn findByPath(rel_path: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].stat.path, rel_path)) {
                return i;
            }
            i += 1;
        }
        return null;
    }
}

/// Walk a host directory tree according to BuildKit FileSync rules:
/// - Applies `.dockerignore` and explicit `exclude_patterns` / `include_patterns`
/// - Sorts entries in deterministic lexicographic order (as required by BuildKit `DiffCopy`)
/// - Enforces `max_files` and `max_bytes` limits
/// - Assigns sequential 0-based `id` indices for `REQ_DATA` / `DATA` packets
pub fn walkDirectory(
    alloc: std.mem.Allocator,
    root_dir: []const u8,
    options: WalkOptions,
): !WalkResult {
    let entries = std.ArrayList(WalkEntry).empty;
    let counters = WalkCounters {};

    // Compile exclude matcher (explicit excludes + optional .dockerignore)
    let exclude_matcher: PatternMatcher? = null;
    defer {
        if (exclude_matcher != null) {
            exclude_matcher.?.deinit(alloc);
        }
    }

    if (options.exclude_patterns.len > 0) {
        let res = try PatternMatcher.init(alloc, options.exclude_patterns);
        if (!res.ok) {
            return WalkResult {
                ok: false,
                entries: entries,
                counters: counters,
                err: GrpcError.fileSyncError(res.error_msg),
            };
        }
        if (res.has_matcher) exclude_matcher = res.matcher;
    } else if (options.load_dockerignore) {
        const ignore_path = try std.fs.path.join(alloc, &.{ root_dir, options.dockerignore_filename });
        defer { unsafe { alloc.free(ignore_path); } }
        if (content := std.fs.cwd().readFileAlloc(alloc, ignore_path, 4 * 1024 * 1024) catch null) {
            defer { unsafe { alloc.free(content); } }
            let res = try PatternMatcher.fromDockerignoreText(alloc, content);
            if (!res.ok) {
                return WalkResult {
                    ok: false,
                    entries: entries,
                    counters: counters,
                    err: GrpcError.fileSyncError(res.error_msg),
                };
            }
            if (res.has_matcher) exclude_matcher = res.matcher;
        }
    }

    // Compile include matcher if provided
    let include_matcher: PatternMatcher? = null;
    defer {
        if (include_matcher != null) {
            include_matcher.?.deinit(alloc);
        }
    }
    if (options.include_patterns.len > 0) {
        let res = try PatternMatcher.init(alloc, options.include_patterns);
        if (!res.ok) {
            return WalkResult {
                ok: false,
                entries: entries,
                counters: counters,
                err: GrpcError.fileSyncError(res.error_msg),
            };
        }
        if (res.has_matcher) include_matcher = res.matcher;
    }

    const walk_err = try walkRecursive(
        alloc,
        root_dir,
        "",
        options,
        if (em := exclude_matcher) &em else null,
        if (im := include_matcher) &im else null,
        &entries,
        &counters,
    );
    if (walk_err.isErr()) {
        let i: usize = 0;
        while (i < entries.items.len) {
            entries.items[i].deinit(alloc);
            i += 1;
        }
        entries.deinit(alloc);
        return WalkResult {
            ok: false,
            entries: std.ArrayList(WalkEntry).empty,
            counters: counters,
            err: walk_err,
        };
    }

    // Deterministic lexicographic sort by relative path (required by BuildKit DiffCopy)
    sortWalkEntries(entries.items);

    // Assign sequential entry IDs
    let idx: usize = 0;
    while (idx < entries.items.len) {
        entries.items[idx].id = u32(idx);
        idx += 1;
    }

    return WalkResult {
        ok: true,
        entries: entries,
        counters: counters,
        err: GrpcError.ok(),
    };
}

fn walkRecursive(
    alloc: std.mem.Allocator,
    root_dir: []const u8,
    rel_prefix: []const u8,
    options: WalkOptions,
    exclude_matcher: (*const PatternMatcher)?,
    include_matcher: (*const PatternMatcher)?,
    entries: *std.ArrayList(WalkEntry),
    counters: *WalkCounters,
): !GrpcError {
    const cur_dir_path = if (rel_prefix.len == 0)
        try unsafe { alloc.dupe(u8, root_dir) }
    else
        try std.fs.path.join(alloc, &.{ root_dir, rel_prefix });
    defer { unsafe { alloc.free(cur_dir_path); } }

    let dir = std.fs.cwd().openDir(cur_dir_path, .{ .iterate = true }) catch {
        return GrpcError.fileSyncError("failed to open directory during FileSync walk");
    };
    defer dir.close();

    // Collect child names first for deterministic traversal order
    let names = std.ArrayList([]u8).empty;
    defer {
        let k: usize = 0;
        while (k < names.items.len) {
            unsafe { alloc.free(names.items[k]); }
            k += 1;
        }
        names.deinit(alloc);
    }

    let iter = dir.iterate();
    while (item := iter.next() catch null) {
        try names.append(alloc, try unsafe { alloc.dupe(u8, item.name) });
    }
    sortStrings(names.items);

    let i: usize = 0;
    while (i < names.items.len) {
        const name = names.items[i];
        i += 1;

        const rel_path = if (rel_prefix.len == 0)
            try unsafe { alloc.dupe(u8, name) }
        else
            try std.fmt.allocPrint(alloc, "{s}/{s}", .{ rel_prefix, name });

        const host_path = try std.fs.path.join(alloc, &.{ cur_dir_path, name });

        // Check exclusion rules
        if (em := exclude_matcher) {
            if (em.matchesOrParent(rel_path)) {
                // If there are no `!` exceptions, we can prune the whole subtree immediately.
                if (!em.hasExclusions()) {
                    unsafe { alloc.free(rel_path); }
                    unsafe { alloc.free(host_path); }
                    continue;
                }
            }
        }

        const st = dir.statFile(name) catch {
            unsafe { alloc.free(rel_path); }
            unsafe { alloc.free(host_path); }
            continue;
        };

        const is_dir = st.kind == .directory;
        const is_symlink = st.kind == .sym_link;

        // Check exclusion for non-directories or when directory itself is excluded without exceptions
        let excluded = false;
        if (em := exclude_matcher) {
            excluded = em.matchesOrParent(rel_path);
        }

        let included = true;
        if (im := include_matcher) {
            included = im.matchesOrParent(rel_path) || is_dir;
        }

        if (!excluded && included) {
            const mode_bits: u32 = if (is_dir)
                (FileMode.DIR | u32(st.mode & 0o777))
            else if (is_symlink)
                (FileMode.SYMLINK | 0o777)
            else
                u32(st.mode & 0o777);

            const file_size: i64 = if (is_dir) 0 else i64(st.size);
            if (is_dir) {
                counters.dirs_seen += 1;
            } else if (is_symlink) {
                counters.symlinks_seen += 1;
            } else {
                counters.files_seen += 1;
                counters.total_bytes += st.size;
            }

            const lim_err = counters.checkLimits(options.limits);
            if (lim_err.isErr()) {
                unsafe { alloc.free(rel_path); }
                unsafe { alloc.free(host_path); }
                return lim_err;
            }

            let link_target: ([]u8)? = null;
            if (is_symlink) {
                let lbuf: [1024]u8 = undefined;
                if (target := dir.readLink(name, &lbuf) catch null) {
                    link_target = try unsafe { alloc.dupe(u8, target) };
                }
            }

            try entries.append(alloc, WalkEntry {
                id: 0,
                stat: FsStat {
                    path: try unsafe { alloc.dupe(u8, rel_path) },
                    mode: FileMode.fromBits(mode_bits),
                    uid: 0,
                    gid: 0,
                    size: file_size,
                    mod_time_ns: i64(st.mtime),
                    link_name: link_target,
                    dev_major: 0,
                    dev_minor: 0,
                    xattrs: std.ArrayList(XattrPair).empty,
                },
                host_path: try unsafe { alloc.dupe(u8, host_path) },
            });
        }

        if (is_dir) {
            const sub_err = try walkRecursive(
                alloc,
                root_dir,
                rel_path,
                options,
                exclude_matcher,
                include_matcher,
                entries,
                counters,
            );
            unsafe { alloc.free(rel_path); }
            unsafe { alloc.free(host_path); }
            if (sub_err.isErr()) return sub_err;
        } else {
            unsafe { alloc.free(rel_path); }
            unsafe { alloc.free(host_path); }
        }
    }

    return GrpcError.ok();
}

/// Simple deterministic insertion sort for path strings.
fn sortStrings(items: [][]u8) {
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j = i;
        while (j > 0 && std.mem.order(u8, items[j - 1], key) == .gt) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

/// Deterministic sort of `WalkEntry` items by `stat.path` ascending.
fn sortWalkEntries(items: []WalkEntry) {
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j = i;
        while (j > 0 && std.mem.order(u8, items[j - 1].stat.path, key.stat.path) == .gt) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

/// Filter a list of raw xattr pairs, keeping only `user.*` attributes.
pub fn filterTransferableXattrsAlloc(alloc: std.mem.Allocator, raw: []const XattrPair): !std.ArrayList(XattrPair) {
    let out = std.ArrayList(XattrPair).empty;
    errdefer {
        let i: usize = 0;
        while (i < out.items.len) {
            unsafe { alloc.free(out.items[i].name); }
            unsafe { alloc.free(out.items[i].value); }
            i += 1;
        }
        out.deinit(alloc);
    }
    let i: usize = 0;
    while (i < raw.len) {
        if (isTransferableXattr(raw[i].name)) {
            try out.append(alloc, XattrPair {
                name: try unsafe { alloc.dupe(u8, raw[i].name) },
                value: try unsafe { alloc.dupe(u8, raw[i].value) },
            });
        }
        i += 1;
    }
    return out;
}
