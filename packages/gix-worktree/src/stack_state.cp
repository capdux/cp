// Stack state for .gitattributes and .gitignore evaluation with ODB/worktree precedence.
// Mirrors crates.io/gix-worktree/src/stack/state/{mod,attributes,ignore}.rs.

const std = @import("std");
import { exists, isDirectory, readFileSync } from "cap:fs";
import { Glob } from "cap:glob";
import { Case, allocAsciiLower } from "./sparse.cp";

/// Statistics collected while reading `.gitattributes` files.
pub struct AttributesStats {
    patterns_buffers: usize,
    pattern_files: usize,
    tried_pattern_files: usize,

    pub static fn zero(): AttributesStats {
        return AttributesStats { patterns_buffers: 0, pattern_files: 0, tried_pattern_files: 0 };
    }
}

/// Statistics collected while reading `.gitignore` / exclude files.
pub struct IgnoreStats {
    patterns_buffers: usize,
    pattern_files: usize,
    tried_pattern_files: usize,

    pub static fn zero(): IgnoreStats {
        return IgnoreStats { patterns_buffers: 0, pattern_files: 0, tried_pattern_files: 0 };
    }
}

/// Statistics collected by the filesystem directory-creation delegate.
pub struct DelegateStats {
    push_directory: usize,
    push_directory_skipped: usize,
    pop_directory: usize,
    num_mkdir_calls: usize,
    num_stat_calls: usize,

    pub static fn zero(): DelegateStats {
        return DelegateStats {
            push_directory: 0,
            push_directory_skipped: 0,
            pop_directory: 0,
            num_mkdir_calls: 0,
            num_stat_calls: 0,
        };
    }
}

/// Aggregate statistics collected across the lifetime of a `Stack`.
pub struct StackStatistics {
    platforms: usize,
    delegate: DelegateStats,
    attributes: AttributesStats,
    ignore: IgnoreStats,

    pub static fn zero(): StackStatistics {
        return StackStatistics {
            platforms: 0,
            delegate: DelegateStats.zero(),
            attributes: AttributesStats.zero(),
            ignore: IgnoreStats.zero(),
        };
    }
}

/// Decide where to read `.gitattributes` files from.
pub enum AttributesSource: u8 {
    /// Read only from index/tree id mappings (bare repos, virtual checkouts).
    id_mapping,
    /// Read from id mappings first, falling back to worktree disk files (checkout).
    id_mapping_then_worktree,
    /// Read from worktree disk files first, falling back to id mappings (check-in / add).
    worktree_then_id_mapping,

    pub fn adjustForBare(is_bare: bool): AttributesSource {
        return if (is_bare) AttributesSource.id_mapping else _;
    }
}

/// Decide where to read `.gitignore` files from.
pub enum IgnoreSource: u8 {
    /// Read only from index/tree id mappings.
    id_mapping,
    /// Read from worktree disk files, falling back to id mappings for skip-worktree entries.
    worktree_then_id_mapping_if_not_skipped,

    pub fn adjustForBare(is_bare: bool): IgnoreSource {
        return if (is_bare) IgnoreSource.id_mapping else _;
    }
}

/// Kind of ignored file (matches `gix_ignore::Kind`).
pub enum IgnoreKind: u8 {
    expendable,
    precious,
}

/// Mapping from a repository-relative path (e.g. `sub/.gitattributes` or `.gitignore`) to its blob contents.
pub struct PathBlobMapping {
    path: []u8,
    content: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        unsafe { alloc.free(_.content); }
    }
}

/// Attribute value state for a single gitattribute assignment.
pub union(enum) AttrValue {
    set,
    unset,
    unspecified,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .value => |v| unsafe { alloc.free(v) },
            else => {},
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !AttrValue {
        return switch (_) {
            .set => AttrValue.set,
            .unset => AttrValue.unset,
            .unspecified => AttrValue.unspecified,
            .value => |v| AttrValue { .value = try unsafe { alloc.dupe(u8, v) } },
        };
    }
}

/// Single attribute key=value assignment on a `.gitattributes` rule.
pub struct AttrAssignment {
    name: []u8,
    state: AttrValue,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        _.state.deinit(alloc);
    }
}

/// Parsed `.gitattributes` rule bound to a base directory prefix.
pub struct AttrRule {
    base_dir: []u8,
    pattern: []u8,
    anchored: bool,
    assignments: std.ArrayListUnmanaged(AttrAssignment),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.base_dir); }
        unsafe { alloc.free(_.pattern); }
        for (*a of _.assignments.items) a.deinit(alloc);
        _.assignments.deinit(alloc);
    }

    pub fn matches(alloc: std.mem.Allocator, rel_path: []const u8, case_mode: Case): !bool {
        let target = rel_path;
        if (_.base_dir.len > 0) {
            if (!std.mem.startsWith(u8, rel_path, _.base_dir)) return false;
            if (rel_path.len <= _.base_dir.len || rel_path[_.base_dir.len] != '/') return false;
            target = rel_path[_.base_dir.len + 1 ..];
        }

        let cmp_target = target;
        let cmp_pat = _.pattern;
        let f1: ([]u8)? = null;
        let f2: ([]u8)? = null;
        defer {
            if (x := f1) unsafe { alloc.free(x); }
            if (x := f2) unsafe { alloc.free(x); }
        }
        if (case_mode == Case.fold) {
            f1 = try allocAsciiLower(alloc, target);
            f2 = try allocAsciiLower(alloc, _.pattern);
            cmp_target = f1.?;
            cmp_pat = f2.?;
        }

        if (_.anchored) return Glob.match(cmp_pat, cmp_target);
        if (Glob.match(cmp_pat, cmp_target)) return true;
        if (slash := std.mem.lastIndexOfScalar(u8, cmp_target, '/')) {
            if (Glob.match(cmp_pat, cmp_target[slash + 1 ..])) return true;
        }
        return false;
    }
}

/// Parse a `.gitattributes` buffer into rules scoped to `base_dir`.
pub fn parseAttributesBuffer(
    alloc: std.mem.Allocator,
    buf: []const u8,
    base_dir: []const u8,
    out: *std.ArrayListUnmanaged(AttrRule),
): !void {
    let it = std.mem.splitScalar(u8, buf, '\n');
    while (raw_line := it.next()) {
        let line = std.mem.trim(u8, raw_line, " \t\r");
        if (line.len == 0 || line[0] == '#') continue;

        let tok_it = std.mem.tokenizeAny(u8, line, " \t");
        const pat_tok = tok_it.next() orelse continue;
        let pat = pat_tok;
        let anchored = false;
        if (pat.len > 0 && pat[0] == '/') {
            anchored = true;
            pat = pat[1..];
        } else if (std.mem.indexOfScalar(u8, pat, '/') != null) {
            anchored = true;
        }

        let assigns = std.ArrayListUnmanaged(AttrAssignment).empty;
        errdefer {
            for (*a of assigns.items) a.deinit(alloc);
            assigns.deinit(alloc);
        }

        while (attr_tok := tok_it.next()) {
            if (attr_tok[0] == '-') {
                try assigns.append(alloc, AttrAssignment {
                    name: try unsafe { alloc.dupe(u8, attr_tok[1..]) },
                    state: AttrValue.unset,
                });
            } else if (attr_tok[0] == '!') {
                try assigns.append(alloc, AttrAssignment {
                    name: try unsafe { alloc.dupe(u8, attr_tok[1..]) },
                    state: AttrValue.unspecified,
                });
            } else if (eq := std.mem.indexOfScalar(u8, attr_tok, '=')) {
                try assigns.append(alloc, AttrAssignment {
                    name: try unsafe { alloc.dupe(u8, attr_tok[0..eq]) },
                    state: AttrValue { .value = try unsafe { alloc.dupe(u8, attr_tok[eq + 1 ..]) } },
                });
            } else {
                try assigns.append(alloc, AttrAssignment {
                    name: try unsafe { alloc.dupe(u8, attr_tok) },
                    state: AttrValue.set,
                });
            }
        }

        if (assigns.items.len > 0) {
            try out.append(alloc, AttrRule {
                base_dir: try unsafe { alloc.dupe(u8, base_dir) },
                pattern: try unsafe { alloc.dupe(u8, pat) },
                anchored: anchored,
                assignments: assigns,
            });
        } else {
            assigns.deinit(alloc);
        }
    }
}

/// Directory-scoped `.gitattributes` stack state.
pub struct AttributesState {
    alloc: std.mem.Allocator,
    source: AttributesSource,
    info_attributes: ([]u8)?,
    globals: std.ArrayListUnmanaged(AttrRule),
    dir_layers: std.ArrayListUnmanaged(std.ArrayListUnmanaged(AttrRule)),

    pub static fn init(
        alloc: std.mem.Allocator,
        source: AttributesSource,
        info_attributes: ([]const u8)?,
    ): !AttributesState {
        let st = AttributesState {
            alloc: alloc,
            source: source,
            info_attributes: if (p := info_attributes) try unsafe { alloc.dupe(u8, p) } else null,
            globals: std.ArrayListUnmanaged(AttrRule).empty,
            dir_layers: std.ArrayListUnmanaged(std.ArrayListUnmanaged(AttrRule)).empty,
        };
        errdefer st.deinit();
        if (info_p := st.info_attributes) {
            if (exists(info_p) && !isDirectory(info_p)) {
                try parseAttributesBuffer(alloc, readFileSync(info_p), "", &st.globals);
            }
        }
        return st;
    }

    pub fn deinit(*_) {
        if (p := _.info_attributes) unsafe { _.alloc.free(p); }
        for (*r of _.globals.items) r.deinit(_.alloc);
        _.globals.deinit(_.alloc);
        for (*layer of _.dir_layers.items) {
            for (*r of layer.items) r.deinit(_.alloc);
            layer.deinit(_.alloc);
        }
        _.dir_layers.deinit(_.alloc);
    }

    pub fn addGlobalBuffer(*_, buf: []const u8): !void {
        try parseAttributesBuffer(_.alloc, buf, "", &_.globals);
    }

    /// Push a directory onto the attribute stack, loading `.gitattributes` per `source`.
    pub fn pushDirectory(
        *_,
        root: []const u8,
        rel_dir: []const u8,
        mappings: []const PathBlobMapping,
        stats: *AttributesStats,
    ): !void {
        let layer = std.ArrayListUnmanaged(AttrRule).empty;
        errdefer {
            for (*r of layer.items) r.deinit(_.alloc);
            layer.deinit(_.alloc);
        }

        const rel_attr_path = if (rel_dir.len == 0)
            try unsafe { _.alloc.dupe(u8, ".gitattributes") }
        else
            try std.fmt.allocPrint(_.alloc, "{s}/.gitattributes", .{rel_dir});
        defer { unsafe { _.alloc.free(rel_attr_path); } }

        const disk_path = try std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ root, rel_attr_path });
        defer { unsafe { _.alloc.free(disk_path); } }

        let loaded = false;
        if (_.source == AttributesSource.worktree_then_id_mapping) {
            stats.tried_pattern_files += 1;
            if (exists(disk_path) && !isDirectory(disk_path)) {
                try parseAttributesBuffer(_.alloc, readFileSync(disk_path), rel_dir, &layer);
                stats.pattern_files += 1;
                loaded = true;
            }
        }
        if (!loaded) {
            for (m of mappings) {
                if (std.mem.eql(u8, m.path, rel_attr_path)) {
                    try parseAttributesBuffer(_.alloc, m.content, rel_dir, &layer);
                    stats.patterns_buffers += 1;
                    loaded = true;
                    break;
                }
            }
        }
        if (!loaded && _.source == AttributesSource.id_mapping_then_worktree) {
            stats.tried_pattern_files += 1;
            if (exists(disk_path) && !isDirectory(disk_path)) {
                try parseAttributesBuffer(_.alloc, readFileSync(disk_path), rel_dir, &layer);
                stats.pattern_files += 1;
            }
        }

        try _.dir_layers.append(_.alloc, layer);
    }

    pub fn popDirectory(*_) {
        if (_.dir_layers.items.len == 0) return;
        let last = _.dir_layers.pop().?;
        for (*r of last.items) r.deinit(_.alloc);
        last.deinit(_.alloc);
    }

    /// Look up the effective value of attribute `attr_name` for `rel_path`.
    /// Searches from highest precedence (globals/info -> deepest directory -> root).
    pub fn lookupAttribute(
        alloc: std.mem.Allocator,
        rel_path: []const u8,
        attr_name: []const u8,
        case_mode: Case,
    ): !AttrValue? {
        // Global / .git/info/attributes have highest precedence in Git.
        let gi: usize = _.globals.items.len;
        while (gi > 0) {
            gi -= 1;
            const rule = &_.globals.items[gi];
            if (try rule.matches(alloc, rel_path, case_mode)) {
                let ai: usize = rule.assignments.items.len;
                while (ai > 0) {
                    ai -= 1;
                    if (std.mem.eql(u8, rule.assignments.items[ai].name, attr_name)) {
                        return try rule.assignments.items[ai].state.clone(alloc);
                    }
                }
            }
        }
        // Directory layers from deepest to shallowest.
        let li: usize = _.dir_layers.items.len;
        while (li > 0) {
            li -= 1;
            const layer = &_.dir_layers.items[li];
            let ri: usize = layer.items.len;
            while (ri > 0) {
                ri -= 1;
                const rule = &layer.items[ri];
                if (try rule.matches(alloc, rel_path, case_mode)) {
                    let ai: usize = rule.assignments.items.len;
                    while (ai > 0) {
                        ai -= 1;
                        if (std.mem.eql(u8, rule.assignments.items[ai].name, attr_name)) {
                            return try rule.assignments.items[ai].state.clone(alloc);
                        }
                    }
                }
            }
        }
        return null;
    }
}

/// Parsed `.gitignore` rule scoped to a base directory.
pub struct IgnoreRule {
    base_dir: []u8,
    pattern: []u8,
    negative: bool,
    dir_only: bool,
    anchored: bool,
    kind: IgnoreKind,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.base_dir); }
        unsafe { alloc.free(_.pattern); }
    }

    pub fn matches(alloc: std.mem.Allocator, rel_path: []const u8, is_dir: bool, case_mode: Case): !bool {
        if (_.dir_only && !is_dir) return false;
        let target = rel_path;
        if (_.base_dir.len > 0) {
            if (!std.mem.startsWith(u8, rel_path, _.base_dir)) return false;
            if (rel_path.len <= _.base_dir.len || rel_path[_.base_dir.len] != '/') return false;
            target = rel_path[_.base_dir.len + 1 ..];
        }

        let cmp_target = target;
        let cmp_pat = _.pattern;
        let f1: ([]u8)? = null;
        let f2: ([]u8)? = null;
        defer {
            if (x := f1) unsafe { alloc.free(x); }
            if (x := f2) unsafe { alloc.free(x); }
        }
        if (case_mode == Case.fold) {
            f1 = try allocAsciiLower(alloc, target);
            f2 = try allocAsciiLower(alloc, _.pattern);
            cmp_target = f1.?;
            cmp_pat = f2.?;
        }

        if (_.anchored) return Glob.match(cmp_pat, cmp_target);
        if (Glob.match(cmp_pat, cmp_target)) return true;
        if (slash := std.mem.lastIndexOfScalar(u8, cmp_target, '/')) {
            if (Glob.match(cmp_pat, cmp_target[slash + 1 ..])) return true;
        }
        return false;
    }
}

/// Parse a `.gitignore` buffer into `IgnoreRule` entries scoped to `base_dir`.
pub fn parseIgnoreBuffer(
    alloc: std.mem.Allocator,
    buf: []const u8,
    base_dir: []const u8,
    out: *std.ArrayListUnmanaged(IgnoreRule),
): !void {
    let it = std.mem.splitScalar(u8, buf, '\n');
    while (raw_line := it.next()) {
        let line = raw_line;
        if (line.len > 0 && line[line.len - 1] == '\r') line = line[0 .. line.len - 1];
        while (line.len > 0 && line[line.len - 1] == ' ') line = line[0 .. line.len - 1];
        if (line.len == 0 || line[0] == '#') continue;

        let negative = false;
        if (line[0] == '!') {
            negative = true;
            line = line[1..];
        }
        if (line.len == 0) continue;

        let dir_only = false;
        if (line[line.len - 1] == '/') {
            dir_only = true;
            line = line[0 .. line.len - 1];
        }
        let anchored = false;
        if (line.len > 0 && line[0] == '/') {
            anchored = true;
            line = line[1..];
        } else if (std.mem.indexOfScalar(u8, line, '/') != null) {
            anchored = true;
        }

        try out.append(alloc, IgnoreRule {
            base_dir: try unsafe { alloc.dupe(u8, base_dir) },
            pattern: try unsafe { alloc.dupe(u8, line) },
            negative: negative,
            dir_only: dir_only,
            anchored: anchored,
            kind: IgnoreKind.expendable,
        });
    }
}

/// Directory-scoped `.gitignore` stack state with overrides, globals, and per-directory layers.
pub struct IgnoreState {
    alloc: std.mem.Allocator,
    source: IgnoreSource,
    exclude_file_name: []u8,
    overrides: std.ArrayListUnmanaged(IgnoreRule),
    globals: std.ArrayListUnmanaged(IgnoreRule),
    dir_layers: std.ArrayListUnmanaged(std.ArrayListUnmanaged(IgnoreRule)),

    pub static fn init(
        alloc: std.mem.Allocator,
        source: IgnoreSource,
        exclude_file_name: ([]const u8)?,
    ): !IgnoreState {
        return IgnoreState {
            alloc: alloc,
            source: source,
            exclude_file_name: try unsafe { alloc.dupe(u8, exclude_file_name orelse ".gitignore") },
            overrides: std.ArrayListUnmanaged(IgnoreRule).empty,
            globals: std.ArrayListUnmanaged(IgnoreRule).empty,
            dir_layers: std.ArrayListUnmanaged(std.ArrayListUnmanaged(IgnoreRule)).empty,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.exclude_file_name); }
        for (*r of _.overrides.items) r.deinit(_.alloc);
        _.overrides.deinit(_.alloc);
        for (*r of _.globals.items) r.deinit(_.alloc);
        _.globals.deinit(_.alloc);
        for (*layer of _.dir_layers.items) {
            for (*r of layer.items) r.deinit(_.alloc);
            layer.deinit(_.alloc);
        }
        _.dir_layers.deinit(_.alloc);
    }

    pub fn addGlobalBuffer(*_, buf: []const u8): !void {
        try parseIgnoreBuffer(_.alloc, buf, "", &_.globals);
    }

    pub fn addOverrideBuffer(*_, buf: []const u8): !void {
        try parseIgnoreBuffer(_.alloc, buf, "", &_.overrides);
    }

    pub fn pushDirectory(
        *_,
        root: []const u8,
        rel_dir: []const u8,
        mappings: []const PathBlobMapping,
        stats: *IgnoreStats,
    ): !void {
        let layer = std.ArrayListUnmanaged(IgnoreRule).empty;
        errdefer {
            for (*r of layer.items) r.deinit(_.alloc);
            layer.deinit(_.alloc);
        }

        const rel_ign = if (rel_dir.len == 0)
            try unsafe { _.alloc.dupe(u8, _.exclude_file_name) }
        else
            try std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ rel_dir, _.exclude_file_name });
        defer { unsafe { _.alloc.free(rel_ign); } }

        let loaded = false;
        if (_.source == IgnoreSource.worktree_then_id_mapping_if_not_skipped) {
            const disk_path = try std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ root, rel_ign });
            defer { unsafe { _.alloc.free(disk_path); } }
            stats.tried_pattern_files += 1;
            if (exists(disk_path) && !isDirectory(disk_path)) {
                try parseIgnoreBuffer(_.alloc, readFileSync(disk_path), rel_dir, &layer);
                stats.pattern_files += 1;
                loaded = true;
            }
        }
        if (!loaded) {
            for (m of mappings) {
                if (std.mem.eql(u8, m.path, rel_ign)) {
                    try parseIgnoreBuffer(_.alloc, m.content, rel_dir, &layer);
                    stats.patterns_buffers += 1;
                    break;
                }
            }
        }

        try _.dir_layers.append(_.alloc, layer);
    }

    pub fn popDirectory(*_) {
        if (_.dir_layers.items.len == 0) return;
        let last = _.dir_layers.pop().?;
        for (*r of last.items) r.deinit(_.alloc);
        last.deinit(_.alloc);
    }

    /// Evaluate whether `rel_path` is excluded, returning its `IgnoreKind` or `null` if not ignored.
    /// Priority order (highest to lowest): overrides -> deepest directory -> root -> globals.
    pub fn excludedKind(alloc: std.mem.Allocator, rel_path: []const u8, is_dir: bool, case_mode: Case): !IgnoreKind? {
        if (m := try matchIgnoreLayer(alloc, _.overrides.items, rel_path, is_dir, case_mode)) {
            return if (m.negative) null else m.kind;
        }
        let li: usize = _.dir_layers.items.len;
        while (li > 0) {
            li -= 1;
            if (m := try matchIgnoreLayer(alloc, _.dir_layers.items[li].items, rel_path, is_dir, case_mode)) {
                return if (m.negative) null else m.kind;
            }
        }
        if (m := try matchIgnoreLayer(alloc, _.globals.items, rel_path, is_dir, case_mode)) {
            return if (m.negative) null else m.kind;
        }
        return null;
    }
}

struct IgnoreMatchHit {
    negative: bool,
    kind: IgnoreKind,
}

fn matchIgnoreLayer(
    alloc: std.mem.Allocator,
    rules: []const IgnoreRule,
    rel_path: []const u8,
    is_dir: bool,
    case_mode: Case,
): !IgnoreMatchHit? {
    let i: usize = rules.len;
    while (i > 0) {
        i -= 1;
        if (try rules[i].matches(alloc, rel_path, is_dir, case_mode)) {
            return IgnoreMatchHit { negative: rules[i].negative, kind: rules[i].kind };
        }
    }
    return null;
}

/// Active capability mode for `Stack`.
pub enum StackStateKind: u8 {
    create_dir_and_attributes,
    attributes_and_ignore,
    attributes_only,
    ignore_only,
}

/// Composite state owned by `Stack`.
pub struct StackState {
    kind: StackStateKind,
    unlink_on_collision: bool,
    attributes: AttributesState?,
    ignore: IgnoreState?,

    pub static fn forCheckout(
        alloc: std.mem.Allocator,
        unlink_on_collision: bool,
        attrs: AttributesState,
    ): StackState {
        * = alloc;
        return StackState {
            kind: StackStateKind.create_dir_and_attributes,
            unlink_on_collision: unlink_on_collision,
            attributes: attrs,
            ignore: null,
        };
    }

    pub static fn forAdd(attrs: AttributesState, ign: IgnoreState): StackState {
        return StackState {
            kind: StackStateKind.attributes_and_ignore,
            unlink_on_collision: false,
            attributes: attrs,
            ignore: ign,
        };
    }

    pub static fn forAttributesOnly(attrs: AttributesState): StackState {
        return StackState {
            kind: StackStateKind.attributes_only,
            unlink_on_collision: false,
            attributes: attrs,
            ignore: null,
        };
    }

    pub static fn forStatus(ign: IgnoreState): StackState {
        return StackState {
            kind: StackStateKind.ignore_only,
            unlink_on_collision: false,
            attributes: null,
            ignore: ign,
        };
    }

    pub fn deinit(*_) {
        if (_.attributes != null) _.attributes.?.deinit();
        if (_.ignore != null) _.ignore.?.deinit();
    }
}
