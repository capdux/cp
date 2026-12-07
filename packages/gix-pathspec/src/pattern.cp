// Pattern representation, normalization, and formatting
// 1:1 port of gix-pathspec/src/pattern.rs

const std = @import("std");
import {
    MagicSignature,
    SearchMode,
    AttrAssignment,
    PathspecError,
} from "./index.cp";

/// The output of a pathspec parsing operation. Can be normalized and matched against paths.
pub struct Pattern {
    /// The path part of a pathspec, typically a path possibly mixed with glob patterns.
    pub raw_path: std.ArrayList(u8),
    /// All magic signatures that were included in the pathspec.
    pub signature: MagicSignature,
    /// The search mode of the pathspec.
    pub search_mode: SearchMode,
    /// All attributes included in the `attr:` part of the pathspec, if present.
    pub attributes: std.ArrayList(AttrAssignment),
    /// If `true`, this is a special Nil pattern (`:`) and always matches.
    pub nil: bool,
    /// Byte length of the prefix directory portion in `raw_path`, set by `normalize()`.
    pub prefix_len: usize,
    allocator: std.mem.Allocator,

    /// Creates an empty default `Pattern`.
    pub static fn initEmpty(allocator: std.mem.Allocator) -> Pattern {
        return Pattern {
            raw_path: .empty,
            signature: MagicSignature.empty(),
            search_mode: SearchMode.ShellGlob,
            attributes: .empty,
            nil: false,
            prefix_len: 0,
            allocator: allocator,
        };
    }

    /// Creates a special Nil pattern (`:`).
    pub static fn initNil(allocator: std.mem.Allocator) -> Pattern {
        return Pattern {
            raw_path: .empty,
            signature: MagicSignature.empty(),
            search_mode: SearchMode.ShellGlob,
            attributes: .empty,
            nil: true,
            prefix_len: 0,
            allocator: allocator,
        };
    }

    /// Releases all owned buffers in this `Pattern`.
    pub fn deinit(*_) {
        _.raw_path.deinit(_.allocator);
        for (a of _.attributes.items) {
            let item = a;
            item.deinit(_.allocator);
        }
        _.attributes.deinit(_.allocator);
    }

    /// Deep-clones this `Pattern` using `allocator`.
    pub fn clone(allocator: std.mem.Allocator) -> !Pattern {
        let out = Pattern.initEmpty(allocator);
        errdefer out.deinit();
        try out.raw_path.appendSlice(allocator, _.raw_path.items);
        out.signature = _.signature;
        out.search_mode = _.search_mode;
        out.nil = _.nil;
        out.prefix_len = _.prefix_len;
        for (a of _.attributes.items) {
            const copy = try a.clone(allocator);
            try out.attributes.append(allocator, copy);
        }
        return out;
    }

    /// Returns `true` if this pathspec indicates "there is no pathspec" (e.g. `:`).
    pub fn isNil() -> bool {
        return _.nil;
    }

    /// Returns the prefix-directory portion of the `path` of this spec.
    pub fn prefixDirectory() -> []const u8 {
        if (_.prefix_len > _.raw_path.items.len) {
            return _.raw_path.items;
        }
        return _.raw_path.items[0.._.prefix_len];
    }

    /// Returns the path bytes of this spec.
    pub fn path() -> []const u8 {
        return _.raw_path.items;
    }

    /// Returns `true` if this pathspec is negated (`:(exclude)` / `:!`).
    pub fn isExcluded() -> bool {
        return _.signature.contains(MagicSignature.EXCLUDE);
    }

    /// Returns `true` if this pattern always matches (either nil or empty path).
    pub fn alwaysMatches() -> bool {
        return _.isNil() or _.raw_path.items.len == 0;
    }

    /// Translates this pattern to its canonical long display format (`:(top,exclude,...)path`).
    pub fn toBstring(allocator: std.mem.Allocator) -> ![]u8 {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);
        if (_.isNil()) {
            try buf.append(allocator, ':');
            return buf.toOwnedSlice(allocator);
        }
        try buf.appendSlice(allocator, ":(");
        if (_.signature.contains(MagicSignature.TOP)) {
            try buf.appendSlice(allocator, "top,");
        }
        if (_.signature.contains(MagicSignature.EXCLUDE)) {
            try buf.appendSlice(allocator, "exclude,");
        }
        if (_.signature.contains(MagicSignature.ICASE)) {
            try buf.appendSlice(allocator, "icase,");
        }
        switch (_.search_mode) {
            .ShellGlob => {},
            .Literal => try buf.appendSlice(allocator, "literal,"),
            .PathAwareGlob => try buf.appendSlice(allocator, "glob,"),
        }
        if (_.attributes.items.len == 0) {
            if (buf.items.len > 0 and buf.items[buf.items.len - 1] == ',') {
                * = buf.pop();
            }
        } else {
            try buf.appendSlice(allocator, "attr:");
            for (a of _.attributes.items) {
                try a.formatInto(allocator, &buf);
                try buf.append(allocator, ' ');
            }
            if (buf.items.len > 0 and buf.items[buf.items.len - 1] == ' ') {
                * = buf.pop();
            }
        }
        try buf.append(allocator, ')');
        try buf.appendSlice(allocator, _.raw_path.items);
        if (_.signature.contains(MagicSignature.MUST_BE_DIR)) {
            try buf.append(allocator, '/');
        }
        return buf.toOwnedSlice(allocator);
    }

    /// Normalizes the pattern's path so it is relative to the repository worktree `root`,
    /// resolves `.` and `..` components, joins `prefix` unless `TOP` is set, and computes `prefix_len`.
    pub fn normalize(*_, prefix: []const u8, root: []const u8) -> PathspecError!void {
        const cur_path = _.raw_path.items;
        let combined: std.ArrayList(u8) = .empty;
        defer combined.deinit(_.allocator);

        let num_prefix_components: usize = 0;
        let was_absolute = false;

        if (cur_path.len > 0 and cur_path[0] == '/') {
            was_absolute = true;
            const stripped = stripRootPrefix(cur_path, root) orelse return PathspecError.PathOutsideWorktree;
            combined.appendSlice(_.allocator, stripped) catch return PathspecError.OutOfMemory;
        } else if (prefix.len > 0 and !_.signature.contains(MagicSignature.TOP)) {
            const prefix_comps = countNormalComponents(prefix);
            const sub = prefixComponentsToSubtract(cur_path);
            num_prefix_components = if (prefix_comps > sub) (prefix_comps - sub) else 0;
            combined.appendSlice(_.allocator, prefix) catch return PathspecError.OutOfMemory;
            if (cur_path.len > 0) {
                if (combined.items.len > 0 and combined.items[combined.items.len - 1] != '/') {
                    combined.append(_.allocator, '/') catch return PathspecError.OutOfMemory;
                }
                combined.appendSlice(_.allocator, cur_path) catch return PathspecError.OutOfMemory;
            }
        } else {
            combined.appendSlice(_.allocator, cur_path) catch return PathspecError.OutOfMemory;
        }

        // Normalize `.` and `..` components without escaping above repo root
        let comps: std.ArrayList([]const u8) = .empty;
        defer comps.deinit(_.allocator);

        let had_dot_only = false;
        let it = std.mem.splitScalar(u8, combined.items, '/');
        while (seg := it.next()) {
            if (seg.len == 0) {
                continue;
            }
            if (std.mem.eql(u8, seg, ".")) {
                had_dot_only = true;
                continue;
            }
            if (std.mem.eql(u8, seg, "..")) {
                if (comps.items.len == 0) {
                    return PathspecError.PathLeavesRepository;
                }
                * = comps.pop();
                continue;
            }
            comps.append(_.allocator, seg) catch return PathspecError.OutOfMemory;
        }

        if (was_absolute) {
            if (_.signature.contains(MagicSignature.MUST_BE_DIR)) {
                num_prefix_components = comps.items.len;
            } else {
                num_prefix_components = if (comps.items.len > 0) (comps.items.len - 1) else 0;
            }
        }

        _.raw_path.clearRetainingCapacity();
        if (comps.items.len == 0 and had_dot_only) {
            _.nil = true;
            _.raw_path.append(_.allocator, '.') catch return PathspecError.OutOfMemory;
            _.prefix_len = 0;
            return;
        }

        let idx: usize = 0;
        while (idx < comps.items.len) : (idx += 1) {
            if (idx > 0) {
                _.raw_path.append(_.allocator, '/') catch return PathspecError.OutOfMemory;
            }
            _.raw_path.appendSlice(_.allocator, comps.items[idx]) catch return PathspecError.OutOfMemory;
        }

        // Compute prefix_len by finding the num_prefix_components-th '/' boundary
        if (num_prefix_components == 0) {
            _.prefix_len = 0;
        } else {
            let slashes_seen: usize = 0;
            let last_pos: usize = 0;
            let pos: usize = 0;
            while (pos < _.raw_path.items.len) : (pos += 1) {
                if (_.raw_path.items[pos] == '/') {
                    slashes_seen += 1;
                    last_pos = pos;
                    if (slashes_seen == num_prefix_components) {
                        break;
                    }
                }
            }
            if (slashes_seen < num_prefix_components and _.signature.contains(MagicSignature.MUST_BE_DIR)) {
                last_pos = _.raw_path.items.len;
            }
            _.prefix_len = last_pos;
        }
    }
}

fn stripRootPrefix(abs_path: []const u8, root: []const u8) -> ([]const u8)? {
    if (root.len == 0) {
        return null;
    }
    const clean_root = std.mem.trimEnd(u8, root, "/");
    if (clean_root.len == 0) {
        if (abs_path.len > 0 and abs_path[0] == '/') {
            return abs_path[1..];
        }
        return null;
    }
    if (!std.mem.startsWith(u8, abs_path, clean_root)) {
        return null;
    }
    if (abs_path.len == clean_root.len) {
        return "";
    }
    if (abs_path[clean_root.len] != '/') {
        return null;
    }
    return abs_path[clean_root.len + 1 ..];
}

fn countNormalComponents(p: []const u8) -> usize {
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, p, '/');
    while (seg := it.next()) {
        if (seg.len > 0 and !std.mem.eql(u8, seg, ".") and !std.mem.eql(u8, seg, "..")) {
            count += 1;
        }
    }
    return count;
}

fn prefixComponentsToSubtract(p: []const u8) -> usize {
    let last_parent_end: usize = 0;
    let idx: usize = 0;
    let it1 = std.mem.splitScalar(u8, p, '/');
    while (seg := it1.next()) {
        if (seg.len == 0) {
            continue;
        }
        idx += 1;
        if (std.mem.eql(u8, seg, "..")) {
            last_parent_end = idx;
        }
    }
    let balance: i64 = 0;
    let taken: usize = 0;
    let it2 = std.mem.splitScalar(u8, p, '/');
    while (seg := it2.next()) {
        if (seg.len == 0) {
            continue;
        }
        if (taken >= last_parent_end) {
            break;
        }
        taken += 1;
        if (std.mem.eql(u8, seg, "..")) {
            balance += 1;
        } else if (!std.mem.eql(u8, seg, ".")) {
            balance -= 1;
        }
    }
    if (balance > 0) {
        return @as(usize, @intCast(balance));
    }
    return 0;
}
