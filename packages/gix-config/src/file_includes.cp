// packages/gix-config/src/file_includes.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/file/includes/types.rs`, `src/file/includes/mod.rs`,
// and `src/file/init/types.rs`.

const std = @import("std");
import { strEq, startsWith, endsWith } from "cap:ascii";
import { ManagedVec, OwnedBytes } from "cap:col";
import { Path, InterpolateContext, homeForUser, ErrorKind } from "gix-config-value";
import { isAbsolute, parentDir, toUnixSeparatorsOnWindows } from "gix-path";
import { WildmatchMode, wildmatch } from "gix-glob";
import { LookupError, Metadata, SectionId } from "./lookup.cp";
import { EventKind, ParseEvent, EventRef, EventFilterFn, ParsedSectionData } from "./parse_event.cp";
import { Events } from "./parse_bytes.cp";
import { BodyData, FileSectionData } from "./file_section.cp";
import { FileStorage } from "./file_storage.cp";
import { sectionsByName } from "./file_access.cp";

/// Context for evaluating conditional `includeIf.<condition>.path` directives.
pub struct ConditionalContext {
    /// The location of the `.git` directory. Used for `gitdir:` and `gitdir/i:`.
    pub git_dir: ([]const u8)? = null,
    /// Full or short name of the currently checked-out branch (e.g. `refs/heads/main` or `main`).
    /// Used for `onbranch:`.
    pub branch_name: ([]const u8)? = null,

    pub static fn defaultCtx(): ConditionalContext {
        return ConditionalContext {};
    }
}

/// Options controlling `include.path` and `includeIf.<condition>.path` resolution.
pub struct IncludeOptions {
    /// Maximum allowed nesting depth (0 = never follow includes, Git default = 10).
    pub max_depth: u8 = 0,
    /// Return an error when `max_depth` is exceeded instead of silently stopping.
    pub err_on_max_depth_exceeded: bool = false,
    /// Fail if path interpolation fails (default false: skip include / match pattern unchanged).
    pub err_on_interpolation_failure: bool = false,
    /// Fail when resolving a relative include path from a config with no file path.
    pub err_on_missing_config_path: bool = false,
    /// Path interpolation context (`%(prefix)/`, `~/`, `~user/`).
    pub interpolate: InterpolateContext = InterpolateContext {},
    /// Context for `gitdir:`, `gitdir/i:`, and `onbranch:` conditions.
    pub conditional: ConditionalContext = ConditionalContext {},

    /// Never follow include directives.
    pub static fn noFollow(): IncludeOptions {
        return IncludeOptions {};
    }

    /// Follow includes like Git (max depth 10, error on exceeded depth and missing config path).
    pub static fn follow(interpolate: InterpolateContext, conditional: ConditionalContext): IncludeOptions {
        return IncludeOptions {
            max_depth: 10,
            err_on_max_depth_exceeded: true,
            err_on_interpolation_failure: false,
            err_on_missing_config_path: true,
            interpolate: interpolate,
            conditional: conditional,
        };
    }

    /// Like `follow()`, without conditional context, using `home_dir` and POSIX `homeForUser`.
    pub static fn followWithoutConditional(home_dir: ([]const u8)?): IncludeOptions {
        return IncludeOptions {
            max_depth: 10,
            err_on_max_depth_exceeded: true,
            err_on_interpolation_failure: false,
            err_on_missing_config_path: true,
            interpolate: InterpolateContext {
                git_install_dir: null,
                home_dir: home_dir,
                home_for_user: homeForUser,
            },
            conditional: ConditionalContext.defaultCtx(),
        };
    }

    /// Return a copy with strict error reporting enabled.
    pub fn strict(): IncludeOptions {
        return IncludeOptions {
            max_depth: _.max_depth,
            err_on_max_depth_exceeded: true,
            err_on_interpolation_failure: true,
            err_on_missing_config_path: true,
            interpolate: _.interpolate,
            conditional: _.conditional,
        };
    }

    /// Return a copy with updated interpolation context.
    pub fn interpolateWith(ctx: InterpolateContext): IncludeOptions {
        return IncludeOptions {
            max_depth: _.max_depth,
            err_on_max_depth_exceeded: _.err_on_max_depth_exceeded,
            err_on_interpolation_failure: _.err_on_interpolation_failure,
            err_on_missing_config_path: _.err_on_missing_config_path,
            interpolate: ctx,
            conditional: _.conditional,
        };
    }
}

/// Options when loading git config files (mirrors `file::init::Options`).
pub struct InitOptions {
    pub includes: IncludeOptions = IncludeOptions.noFollow(),
    /// If true, discard whitespace, comments, and newlines to reduce memory usage.
    pub lossy: bool = false,
    /// If true, ignore IO errors when loading multiple files.
    pub ignore_io_errors: bool = false,

    pub static fn defaultOptions(): InitOptions {
        return InitOptions {};
    }

    pub fn toEventFilter(): EventFilterFn? {
        if (_.lossy) return discardNonessentialEvents;
        return null;
    }
}

/// Event filter used when `InitOptions.lossy` is true.
pub fn discardNonessentialEvents(ev: EventRef): bool {
    return switch (ev.kind) {
        .Whitespace, .Comment, .Newline => false,
        else => true,
    };
}

/// Observer callback invoked with each resolved include path before checking existence or reading.
pub type IncludeObserverFn = *const fn ([]const u8) void;

/// Result wrapper for condition evaluation.
pub struct ConditionMatchResult {
    pub matched: bool = false,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// Result wrapper for include path resolution.
pub struct ResolvedPathResult {
    pub path: ([]u8)? = null,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// Build a `FileStorage` directly from parsed `Events` without resolving includes.
pub fn storageFromParseEventsNoIncludes(
    alloc: std.mem.Allocator,
    events_in: *Events,
    meta: Metadata,
): FileStorage {
    let fs = FileStorage.new(alloc, meta);
    fs.backing = events_in.backing;
    events_in.backing = OwnedBytes.init(alloc);
    fs.frontmatter_events = events_in.frontmatter;
    events_in.frontmatter = ManagedVec<ParseEvent>.init(alloc);

    for (i of 0..events_in.sections.items.len) {
        const sec = &events_in.sections.items[i];
        const sec_meta = meta.clone(alloc) ?? Metadata.api();
        const data = FileSectionData {
            header: sec.header,
            body: BodyData { events: sec.events },
            meta: sec_meta,
            id: SectionId.invalid(),
        };
        * = fs.pushSectionInternal(data);
    }
    events_in.sections.deinit();
    events_in.sections = ManagedVec<ParsedSectionData>.init(alloc);
    return fs;
}

/// Pair of `(section_id, include_path)` gathered from an `[include]` or matching `[includeIf]` section.
struct PendingInclude {
    section_id: SectionId,
    raw_path: []u8,
}

/// Join `base_dir` and relative `rel_path` with `/`.
fn joinPathSimple(alloc: std.mem.Allocator, base_dir: []const u8, rel_path: []const u8): ([]u8)? {
    if (base_dir.len == 0) return unsafe { alloc.dupe(u8, rel_path) } catch null;
    if (base_dir[base_dir.len - 1] == '/') {
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ base_dir, rel_path }) catch null;
    }
    return std.fmt.allocPrint(alloc, "{s}/{s}", .{ base_dir, rel_path }) catch null;
}

/// Result of reading a file via Zig 0.17 `std.Io.Dir`.
pub struct PosixReadResult {
    pub bytes: ([]u8)? = null,
    pub not_found: bool = false,
}

/// Check if `path` is an existing regular file using Zig 0.17 `std.Io.Dir`.
pub fn isRegularFilePosix(path: []const u8): bool {
    const io = std.Io.Threaded.global_single_threaded.io();
    const st = std.Io.Dir.statFile(.cwd(), io, path, .{}) catch return false;
    return st.kind == .file;
}

/// Read an entire file into a heap-allocated slice using Zig 0.17 `std.Io.Dir` (max 64 MiB).
pub fn readFilePosix(alloc: std.mem.Allocator, path: []const u8): PosixReadResult {
    const io = std.Io.Threaded.global_single_threaded.io();
    const data = std.Io.Dir.readFileAlloc(.cwd(), io, path, alloc, @enumFromInt(64 * 1024 * 1024)) catch |e| {
        if (e == error.FileNotFound) {
            return PosixReadResult { bytes: null, not_found: true };
        }
        return PosixReadResult { bytes: null, not_found: false };
    };
    return PosixReadResult { bytes: data, not_found: false };
}

fn interpolateConfigPath(
    alloc: std.mem.Allocator,
    raw_path: []const u8,
    ctx: InterpolateContext,
): ResolvedPathResult {
    if (std.mem.startsWith(u8, raw_path, "~/")) {
        if (home := ctx.home_dir) {
            const rest = raw_path[2..raw_path.len];
            const sep: []const u8 = if (home.len > 0 && home[home.len - 1] == '/') "" else "/";
            const joined = std.fmt.allocPrint(alloc, "{s}{s}{s}", .{ home, sep, rest }) catch
                return ResolvedPathResult { err: LookupError.outOfMemory() };
            return ResolvedPathResult { path: joined };
        }
        return ResolvedPathResult { err: LookupError.interpolationFailed("Missing home_dir for ~/ interpolation") };
    }
    if (std.mem.startsWith(u8, raw_path, "%(prefix)/")) {
        if (prefix := ctx.git_install_dir) {
            const rest = raw_path[10..raw_path.len];
            const sep: []const u8 = if (prefix.len > 0 && prefix[prefix.len - 1] == '/') "" else "/";
            const joined = std.fmt.allocPrint(alloc, "{s}{s}{s}", .{ prefix, sep, rest }) catch
                return ResolvedPathResult { err: LookupError.outOfMemory() };
            return ResolvedPathResult { path: joined };
        }
        return ResolvedPathResult { err: LookupError.interpolationFailed("Missing git_install_dir for %(prefix)/ interpolation") };
    }
    const dup = unsafe { alloc.dupe(u8, raw_path) } catch
        return ResolvedPathResult { err: LookupError.outOfMemory() };
    return ResolvedPathResult { path: dup };
}

/// Resolve an `include.path` value against `target_config_path` and `opts`.
pub fn resolveIncludePath(
    alloc: std.mem.Allocator,
    raw_path: []const u8,
    target_config_path: ([]const u8)?,
    opts: IncludeOptions,
): ResolvedPathResult {
    const interp_res = interpolateConfigPath(alloc, raw_path, opts.interpolate);
    let interp_path: []u8 = "";
    if (interp_res.isOk()) {
        interp_path = interp_res.path ?? return ResolvedPathResult { path: null };
    } else {
        if (opts.err_on_interpolation_failure) {
            return ResolvedPathResult { err: interp_res.err };
        }
        return ResolvedPathResult { path: null };
    }

    if (!isAbsolute(interp_path)) {
        if (target_config_path == null) {
            unsafe { alloc.free(interp_path); }
            if (!opts.err_on_missing_config_path) {
                return ResolvedPathResult { path: null };
            }
            return ResolvedPathResult { err: LookupError.missingConfigPath() };
        }
        const base_dir = parentDir(target_config_path.?) ?? "";
        const joined = joinPathSimple(alloc, base_dir, interp_path);
        unsafe { alloc.free(interp_path); }
        if (j := joined) {
            return ResolvedPathResult { path: j };
        }
        return ResolvedPathResult { err: LookupError.outOfMemory() };
    }

    return ResolvedPathResult { path: interp_path };
}

/// Evaluate an `onbranch:<pattern>` conditional include.
pub fn onbranchMatches(alloc: std.mem.Allocator, condition: []const u8, ctx: ConditionalContext): bool {
    const raw_branch = ctx.branch_name ?? return false;
    // Strip `refs/heads/` if a full ref name was supplied; reject non-local-branch refs like `refs/tags/...`.
    let short_branch: []const u8 = raw_branch;
    if (startsWith(raw_branch, "refs/heads/")) {
        short_branch = raw_branch["refs/heads/".len..];
    } else if (startsWith(raw_branch, "refs/")) {
        return false;
    }

    if (endsWith(condition, "/")) {
        const pat = std.fmt.allocPrint(alloc, "{s}**", .{condition}) catch return false;
        defer { unsafe { alloc.free(pat); } }
        return wildmatch(pat, short_branch, WildmatchMode.noMatchSlashLiteral());
    }
    return wildmatch(condition, short_branch, WildmatchMode.noMatchSlashLiteral());
}

/// Evaluate a `gitdir:<pattern>` or `gitdir/i:<pattern>` conditional include.
pub fn gitdirMatches(
    alloc: std.mem.Allocator,
    condition_path: []const u8,
    target_config_path: ([]const u8)?,
    opts: IncludeOptions,
    extra_mode: WildmatchMode,
): ConditionMatchResult {
    if (!opts.err_on_interpolation_failure && opts.conditional.git_dir == null) {
        return ConditionMatchResult { matched: false };
    }
    const raw_git_dir = opts.conditional.git_dir ?? return ConditionMatchResult {
        err: LookupError.missingGitDir(),
    };

    let git_dir_cow = toUnixSeparatorsOnWindows(alloc, raw_git_dir);
    defer git_dir_cow.deinit();
    const git_dir = git_dir_cow.bytes;

    // Interpolate pattern path if possible; on non-validation error with err_on_interpolation_failure=false, keep original.
    let pattern_buf = OwnedBytes.init(alloc);

    const interp_res = interpolateConfigPath(alloc, condition_path, opts.interpolate);
    if (interp_res.isOk()) {
        if (p := interp_res.path) {
            defer { unsafe { alloc.free(p); } }
            pattern_buf.appendSlice(p) catch return ConditionMatchResult {
                err: LookupError.outOfMemory(),
            };
        }
    } else {
        if (opts.err_on_interpolation_failure) {
            return ConditionMatchResult { err: interp_res.err };
        }
        pattern_buf.appendSlice(condition_path) catch return ConditionMatchResult {
            err: LookupError.outOfMemory(),
        };
    }

    // Resolve `./` prefix relative to the including config file's parent directory.
    if (startsWith(pattern_buf.items, "./")) {
        if (target_config_path == null) {
            if (!opts.err_on_missing_config_path) {
                return ConditionMatchResult { matched: false };
            }
            return ConditionMatchResult { err: LookupError.missingConfigPath() };
        }
        const rel = pattern_buf.items[2..];
        const pdir = parentDir(target_config_path.?) ?? "";
        let pdir_unix = toUnixSeparatorsOnWindows(alloc, pdir);
        defer pdir_unix.deinit();
        const joined = joinPathSimple(alloc, pdir_unix.bytes, rel) ?? return ConditionMatchResult {
            err: LookupError.outOfMemory(),
        };
        defer { unsafe { alloc.free(joined); } }
        pattern_buf.clearRetainingCapacity();
        pattern_buf.appendSlice(joined) catch return ConditionMatchResult {
            err: LookupError.outOfMemory(),
        };
    }

    // Prepend `**/` if pattern is not absolute and doesn't start with `/`.
    if ((pattern_buf.items.len == 0 || pattern_buf.items[0] != '/') && !isAbsolute(pattern_buf.items)) {
        let prefixed = OwnedBytes.init(alloc);
        prefixed.appendSlice("**/") catch return ConditionMatchResult {
            err: LookupError.outOfMemory(),
        };
        prefixed.appendSlice(pattern_buf.items) catch return ConditionMatchResult {
            err: LookupError.outOfMemory(),
        };
        pattern_buf.clearRetainingCapacity();
        pattern_buf.appendSlice(prefixed.items) catch return ConditionMatchResult {
            err: LookupError.outOfMemory(),
        };
    }
    // Append `**` if pattern ends with `/`.
    if (endsWith(pattern_buf.items, "/")) {
        pattern_buf.appendSlice("**") catch return ConditionMatchResult {
            err: LookupError.outOfMemory(),
        };
    }

    const match_mode = WildmatchMode.noMatchSlashLiteral().bitOr(extra_mode);
    if (wildmatch(pattern_buf.items, git_dir, match_mode)) {
        return ConditionMatchResult { matched: true };
    }

    // Fallback: match against symlink-resolved realpath of `git_dir`.
    const io = std.Io.Threaded.global_single_threaded.io();
    const rp_slice = std.Io.Dir.realPathFileAlloc(.cwd(), io, git_dir, alloc) catch return ConditionMatchResult { matched: false };
    defer { unsafe { alloc.free(rp_slice); } }
    let rp_unix = toUnixSeparatorsOnWindows(alloc, rp_slice);
    defer rp_unix.deinit();
    if (wildmatch(pattern_buf.items, rp_unix.bytes, match_mode)) {
        return ConditionMatchResult { matched: true };
    }

    return ConditionMatchResult { matched: false };
}

/// Evaluate `hasconfig:remote.*.url:<glob>` against `search_config`.
pub fn hasconfigMatches(search_config: *FileStorage, condition: []const u8): bool {
    let colon_idx: usize? = null;
    let c_scan: usize = 0;
    while (c_scan < condition.len) : (c_scan += 1) {
        if (condition[c_scan] == ':') {
            colon_idx = c_scan;
            break;
        }
    }
    const c_idx = colon_idx ?? return false;
    const key_glob = condition[0..c_idx];
    const value_glob = condition[c_idx + 1 ..];
    if (!strEq(key_glob, "remote.*.url")) return false;

    let remotes_opt = sectionsByName(search_config, "remote");
    if (remotes_opt == null) return false;
    let remotes = remotes_opt.?;
    defer remotes.deinit(search_config.alloc);

    for (i of 0..remotes.items.len) {
        let urls_opt = remotes.items[i].values(search_config.alloc, "url");
        if (urls_opt == null) continue;
        let urls = urls_opt.?;
        defer {
            for (k of 0..urls.items.len) unsafe { search_config.alloc.free(urls.items[k]); }
            urls.deinit(search_config.alloc);
        }
        for (j of 0..urls.items.len) {
            if (wildmatch(value_glob, urls.items[j], WildmatchMode.noMatchSlashLiteral())) {
                return true;
            }
        }
    }
    return false;
}

/// Evaluate an `includeIf.<condition>` directive.
pub fn includeConditionMatch(
    alloc: std.mem.Allocator,
    condition: []const u8,
    target_config_path: ([]const u8)?,
    search_config: *FileStorage,
    opts: IncludeOptions,
): ConditionMatchResult {
    let colon_idx: usize? = null;
    let c_scan: usize = 0;
    while (c_scan < condition.len) : (c_scan += 1) {
        if (condition[c_scan] == ':') {
            colon_idx = c_scan;
            break;
        }
    }
    const c_idx = colon_idx ?? return ConditionMatchResult { matched: false };
    const prefix = condition[0..c_idx];
    const rest = condition[c_idx + 1 ..];

    if (strEq(prefix, "gitdir")) {
        return gitdirMatches(alloc, rest, target_config_path, opts, WildmatchMode.empty());
    }
    if (strEq(prefix, "gitdir/i")) {
        return gitdirMatches(alloc, rest, target_config_path, opts, WildmatchMode.ignoreCase());
    }
    if (strEq(prefix, "onbranch")) {
        return ConditionMatchResult { matched: onbranchMatches(alloc, rest, opts.conditional) };
    }
    if (strEq(prefix, "hasconfig")) {
        return ConditionMatchResult { matched: hasconfigMatches(search_config, rest) };
    }
    return ConditionMatchResult { matched: false };
}

fn gatherPaths(
    alloc: std.mem.Allocator,
    sec: *const FileSectionData,
    id: SectionId,
    backing: []const u8,
    out: *ManagedVec<PendingInclude>,
): bool {
    let vals = sec.body.valuesIn(alloc, backing, "path") ?? return false;
    defer vals.deinit(alloc);
    for (i of 0..vals.items.len) {
        out.push(PendingInclude {
            section_id: id,
            raw_path: vals.items[i],
        }) catch {
            for (m of i .. vals.items.len) unsafe { alloc.free(vals.items[m]); }
            return false;
        };
    }
    return true;
}

fn resolveIncludesRecursive(
    search_config: (*FileStorage)?,
    target_config: *FileStorage,
    depth: u8,
    options: InitOptions,
    observe: IncludeObserverFn?,
): LookupError {
    if (depth == options.includes.max_depth) {
        if (options.includes.err_on_max_depth_exceeded) {
            return LookupError.includeMaxDepthExceeded();
        }
        return LookupError.none();
    }

    const alloc = target_config.alloc;
    let order_snapshot = ManagedVec<SectionId>.init(alloc);
    order_snapshot.appendSlice(target_config.section_order.items) catch return LookupError.outOfMemory();

    for (i of 0..order_snapshot.items.len) {
        const sid = order_snapshot.items[i];
        const sec = target_config.getSectionConst(sid) ?? continue;
        const header_name = sec.header.name.asSliceIn(target_config.backing.items);

        let pending = ManagedVec<PendingInclude>.init(alloc);
        defer {
            for (k of 0..pending.items.len) unsafe { alloc.free(pending.items[k].raw_path); }
        }

        if (strEq(header_name, "include") && sec.header.subsection_name == null) {
            if (!gatherPaths(alloc, sec, sid, target_config.backing.items, &pending)) {
                return LookupError.outOfMemory();
            }
        } else if (strEq(header_name, "includeIf")) {
            if (cond_raw := sec.header.subsectionName(target_config.backing.items)) {
                const cond_copy = unsafe { alloc.dupe(u8, cond_raw) } catch return LookupError.outOfMemory();
                defer { unsafe { alloc.free(cond_copy); } }
                let path_copy: ([]u8)? = null;
                if (mp := sec.meta.path) {
                    path_copy = unsafe { alloc.dupe(u8, mp) } catch return LookupError.outOfMemory();
                }
                defer if (pc := path_copy) unsafe { alloc.free(pc); }
                let path_arg: ([]const u8)? = null;
                if (pc := path_copy) path_arg = pc;

                let cond_res = ConditionMatchResult {};
                if (sc := search_config) {
                    cond_res = includeConditionMatch(alloc, cond_copy, path_arg, sc, options.includes);
                } else {
                    cond_res = includeConditionMatch(alloc, cond_copy, path_arg, target_config, options.includes);
                }
                if (!cond_res.isOk()) return cond_res.err;
                if (cond_res.matched) {
                    const sec2 = target_config.getSectionConst(sid) ?? continue;
                    if (!gatherPaths(alloc, sec2, sid, target_config.backing.items, &pending)) {
                        return LookupError.outOfMemory();
                    }
                }
            }
        }

        for (p_idx of 0..pending.items.len) {
            const item = pending.items[p_idx];
            const host_sec = target_config.getSectionConst(item.section_id) ?? continue;
            const host_trust = host_sec.meta.trust;
            const host_level = host_sec.meta.level;
            const host_source = host_sec.meta.source;
            const host_path = host_sec.meta.path;

            const path_res = resolveIncludePath(alloc, item.raw_path, host_path, options.includes);
            if (!path_res.isOk()) return path_res.err;
            const resolved_path = path_res.path ?? continue;
            defer { unsafe { alloc.free(resolved_path); } }

            if (obs := observe) {
                obs(resolved_path);
            }
            if (!isRegularFilePosix(resolved_path)) continue;

            const read_res = readFilePosix(alloc, resolved_path);
            const file_bytes = read_res.bytes ?? return LookupError.ioError("Could not read included configuration file");
            defer { unsafe { alloc.free(file_bytes); } }

            let inc_meta = Metadata {
                path: resolved_path,
                path_owned: false,
                source: host_source,
                level: host_level + 1,
                trust: host_trust,
            };

            let ev_res = Events.fromBytes(alloc, file_bytes, options.toEventFilter());
            if (!ev_res.isOk()) {
                const line = ev_res.err.lineNumber();
                ev_res.err.deinit(alloc);
                return LookupError.parseError("Could not parse included configuration file", line);
            }
            let inc_storage = storageFromParseEventsNoIncludes(alloc, &ev_res.value, inc_meta);

            const rec_err = resolveIncludesRecursive(
                target_config,
                &inc_storage,
                depth + 1,
                options,
                observe,
            );
            if (rec_err.isErr()) {
                inc_storage.deinit();
                return rec_err;
            }

            const app_err = target_config.appendOrInsert(&inc_storage, item.section_id);
            if (app_err.isErr()) return app_err;
        }
    }

    return LookupError.none();
}

/// Traverse all `include` and `includeIf` directives in `fs`, calling `observe` on each resolved path.
pub fn resolveIncludesWithObserver(
    fs: *FileStorage,
    options: InitOptions,
    observe: IncludeObserverFn?,
): LookupError {
    if (options.includes.max_depth == 0) return LookupError.none();
    return resolveIncludesRecursive(null, fs, 0, options, observe);
}

/// Traverse all `include` and `includeIf` directives in `fs`.
pub fn resolveIncludes(fs: *FileStorage, options: InitOptions): LookupError {
    return resolveIncludesWithObserver(fs, options, null);
}
