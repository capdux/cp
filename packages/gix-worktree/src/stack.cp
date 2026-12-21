// Worktree path cache Stack, Platform, and safe directory-creation delegate.
// Mirrors crates.io/gix-worktree/src/stack/{mod,delegate,platform}.rs.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { exists, isDirectory, mkdir, remove as fsRemove } from "cap:fs";
import { isSymlinkPath } from "./lock.cp";
import { Case } from "./sparse.cp";
import {
    StackStatistics,
    StackState,
    StackStateKind,
    PathBlobMapping,
    AttrValue,
    IgnoreKind,
} from "./stack_state.cp";

/// Validate a single worktree path component (rejects empty, `.`, `..`, `.git`, NUL, slashes).
pub fn isValidPathComponent(comp: []const u8): bool {
    if (comp.len == 0) return false;
    if (std.mem.eql(u8, comp, ".") || std.mem.eql(u8, comp, "..")) return false;
    if (std.ascii.eqlIgnoreCase(comp, ".git")) return false;
    for (c of comp) {
        if (c == 0 || c == '/' || c == '\\') return false;
    }
    return true;
}

/// Platform returned by `Stack.atPath()` for querying attributes, exclusions, and full path
/// of a single worktree entry.
pub struct Platform {
    parent: *Stack,
    relative_path: []u8,
    full_path: []u8,
    is_dir: bool,

    pub fn deinit(*_) {
        unsafe { _.parent.alloc.free(_.relative_path); }
        unsafe { _.parent.alloc.free(_.full_path); }
    }

    pub fn relativePath(): []const u8 {
        return _.relative_path;
    }

    pub fn fullPath(): []const u8 {
        return _.full_path;
    }

    pub fn isDirectoryEntry(): bool {
        return _.is_dir;
    }

    /// Returns true if the entry is excluded by `.gitignore` rules.
    pub fn isExcluded(): !bool {
        return (try _.excludedKind()) != null;
    }

    /// Returns the `IgnoreKind` if excluded by `.gitignore`, or `null` if not excluded.
    pub fn excludedKind(): !IgnoreKind? {
        if (_.parent.state.ignore != null) {
            return _.parent.state.ignore.?.excludedKind(_.parent.alloc, _.relative_path, _.is_dir, _.parent.case_mode);
        }
        return null;
    }

    /// Look up a single gitattribute by name for this entry.
    pub fn lookupAttribute(attr_name: []const u8): !AttrValue? {
        if (_.parent.state.attributes != null) {
            return _.parent.state.attributes.?.lookupAttribute(_.parent.alloc, _.relative_path, attr_name, _.parent.case_mode);
        }
        return null;
    }
}

/// Efficiently caches directory traversal, safe directory creation (symlink-free),
/// `.gitattributes`, and `.gitignore` state across sorted worktree paths.
pub struct Stack {
    alloc: std.mem.Allocator,
    root_dir: []u8,
    state: StackState,
    case_mode: Case,
    reject_terminal_symlinks: bool,
    dir_stack: std.ArrayListUnmanaged([]u8),
    root_pushed: bool,
    id_mappings: std.ArrayListUnmanaged(PathBlobMapping),
    statistics: StackStatistics,

    pub static fn init(
        alloc: std.mem.Allocator,
        worktree_root: []const u8,
        state: StackState,
        case_mode: Case,
    ): !Stack {
        return Stack {
            alloc: alloc,
            root_dir: try unsafe { alloc.dupe(u8, worktree_root) },
            state: state,
            case_mode: case_mode,
            reject_terminal_symlinks: false,
            dir_stack: std.ArrayListUnmanaged([]u8).empty,
            root_pushed: false,
            id_mappings: std.ArrayListUnmanaged(PathBlobMapping).empty,
            statistics: StackStatistics.zero(),
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.root_dir); }
        _.state.deinit();
        for (d of _.dir_stack.items) unsafe { _.alloc.free(d); }
        _.dir_stack.deinit(_.alloc);
        for (*m of _.id_mappings.items) m.deinit(_.alloc);
        _.id_mappings.deinit(_.alloc);
    }

    /// Register a blob mapping (e.g. `.gitattributes` or `sub/.gitignore`) from an index/tree ODB.
    pub fn addIdMapping(*_, rel_path: []const u8, content: []const u8): !void {
        try _.id_mappings.append(_.alloc, PathBlobMapping {
            path: try unsafe { _.alloc.dupe(u8, rel_path) },
            content: try unsafe { _.alloc.dupe(u8, content) },
        });
    }

    pub fn enableTerminalSymlinkCheck(*_) {
        _.reject_terminal_symlinks = true;
    }

    pub fn root(): []const u8 {
        return _.root_dir;
    }

    pub fn stats(): StackStatistics {
        return _.statistics;
    }

    pub fn takeStatistics(*_): StackStatistics {
        const s = _.statistics;
        _.statistics = StackStatistics.zero();
        return s;
    }

    /// Build the current relative directory string from `dir_stack` components.
    fn currentRelDir(*_, count: usize): ![]u8 {
        let out = OwnedBytes.init(_.alloc);
        let i: usize = 0;
        while (i < count) {
            if (i > 0) try out.appendByte('/');
            try out.appendSlice(_.dir_stack.items[i]);
            i += 1;
        }
        return out.toOwnedSlice();
    }

    /// Push a directory layer into attributes/ignore states and optionally create it safely on disk.
    fn pushLayer(*_, rel_dir: []const u8, create_dir: bool): !void {
        _.statistics.delegate.push_directory += 1;
        if (create_dir && rel_dir.len > 0) {
            const full_dir = try std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ _.root_dir, rel_dir });
            defer { unsafe { _.alloc.free(full_dir); } }
            _.statistics.delegate.num_stat_calls += 1;
            if (isSymlinkPath(full_dir)) {
                if (_.state.unlink_on_collision) {
                    fsRemove(full_dir);
                } else {
                    return error.SymlinkInPath;
                }
            }
            if (exists(full_dir)) {
                if (!isDirectory(full_dir)) {
                    if (_.state.unlink_on_collision) {
                        fsRemove(full_dir);
                        mkdir(full_dir);
                        _.statistics.delegate.num_mkdir_calls += 1;
                    } else {
                        return error.FileCollisionInPath;
                    }
                }
            } else {
                mkdir(full_dir);
                _.statistics.delegate.num_mkdir_calls += 1;
            }
        }

        if (_.state.attributes != null) {
            try _.state.attributes.?.pushDirectory(_.root_dir, rel_dir, _.id_mappings.items, &_.statistics.attributes);
        }
        if (_.state.ignore != null) {
            try _.state.ignore.?.pushDirectory(_.root_dir, rel_dir, _.id_mappings.items, &_.statistics.ignore);
        }
    }

    /// Pop the deepest directory layer from attributes/ignore states.
    fn popLayer(*_) {
        _.statistics.delegate.pop_directory += 1;
        if (_.state.attributes != null) _.state.attributes.?.popDirectory();
        if (_.state.ignore != null) _.state.ignore.?.popDirectory();
    }

    /// Position the stack at `relative` path, creating leading directories if in checkout mode,
    /// reusing shared directory prefixes, and returning a `Platform` for queries.
    pub fn atPath(*_, relative: []const u8, is_dir: bool): !Platform {
        _.statistics.platforms += 1;

        if (!_.root_pushed) {
            try _.pushLayer("", false);
            _.root_pushed = true;
        }

        // Split `relative` into path components.
        let comps = ManagedVec<[]const u8>.init(_.alloc);
        let it = std.mem.splitScalar(u8, relative, '/');
        while (c := it.next()) {
            if (c.len == 0) continue;
            if (_.state.kind == StackStateKind.create_dir_and_attributes && !isValidPathComponent(c)) {
                return error.InvalidPathComponent;
            }
            try comps.push(c);
        }

        const dir_count: usize = if (is_dir) comps.items.len else if (comps.items.len > 0) comps.items.len - 1 else 0;

        // Compute longest shared prefix with current `dir_stack`.
        let common: usize = 0;
        while (common < _.dir_stack.items.len && common < dir_count) {
            if (!std.mem.eql(u8, _.dir_stack.items[common], comps.items[common])) break;
            common += 1;
        }

        // Pop diverged directories.
        while (_.dir_stack.items.len > common) {
            const popped = _.dir_stack.pop().?;
            unsafe { _.alloc.free(popped); }
            _.popLayer();
        }

        // Push new directories.
        const should_create = _.state.kind == StackStateKind.create_dir_and_attributes;
        let idx: usize = common;
        while (idx < dir_count) {
            try _.dir_stack.append(_.alloc, try unsafe { _.alloc.dupe(u8, comps.items[idx]) });
            const rel_dir = try _.currentRelDir(_.dir_stack.items.len);
            defer { unsafe { _.alloc.free(rel_dir); } }
            try _.pushLayer(rel_dir, should_create);
            idx += 1;
        }

        const full_path = if (relative.len == 0)
            try unsafe { _.alloc.dupe(u8, _.root_dir) }
        else
            try std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ _.root_dir, relative });
        errdefer { unsafe { _.alloc.free(full_path); } }

        if (_.reject_terminal_symlinks && !is_dir && isSymlinkPath(full_path)) {
            return error.TerminalSymlinkRejected;
        }

        return Platform {
            parent: _,
            relative_path: try unsafe { _.alloc.dupe(u8, relative) },
            full_path: full_path,
            is_dir: is_dir,
        };
    }

    /// Convenience alias for `atPath()` when querying an index entry by path and directory flag.
    pub fn atEntry(*_, relative: []const u8, is_dir: bool): !Platform {
        return _.atPath(relative, is_dir);
    }
}
