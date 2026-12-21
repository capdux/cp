// Submodule configuration value types: Ignore, FetchRecurse, Branch, Update.
// Mirrors crates.io/gix-submodule/src/config.rs.

const std = @import("std");

/// Determine how the submodule participates in `git status` and `git diff` queries.
pub enum Ignore: u8 {
    /// Submodule changes won't be considered at all.
    all,
    /// Ignore any changes to the submodule working tree, only show committed differences.
    dirty,
    /// Only ignore untracked files in the submodule.
    untracked,
    /// No modifications to the submodule are ignored (default).
    none,

    pub static fn defaultValue(): Ignore { return Ignore.none; }
    pub static fn parse(value: []const u8): Ignore? {
        if (std.mem.eql(u8, value, "all")) return Ignore.all;
        if (std.mem.eql(u8, value, "dirty")) return Ignore.dirty;
        if (std.mem.eql(u8, value, "untracked")) return Ignore.untracked;
        if (std.mem.eql(u8, value, "none")) return Ignore.none;
        return null;
    }
    pub fn asStr(): []const u8 {
        return switch (_) { .all => "all", .dirty => "dirty", .untracked => "untracked", .none => "none" };
    }
}

/// Determine how to recurse into this module from the superproject when fetching.
pub enum FetchRecurse: u8 {
    /// Fetch only changed submodules (default).
    on_demand,
    /// Fetch all populated submodules, changed or not.
    always,
    /// Submodules are never fetched.
    never,

    pub static fn defaultValue(): FetchRecurse { return FetchRecurse.on_demand; }
    pub static fn fromBoolOrRaw(bool_val: bool?, raw_val: ([]const u8)?): !FetchRecurse? {
        if (b := bool_val) return if (b) FetchRecurse.always else FetchRecurse.never;
        if (raw := raw_val) {
            if (std.mem.eql(u8, raw, "on-demand")) return FetchRecurse.on_demand;
            return error.InvalidFetchRecurse;
        }
        return null;
    }
    pub fn asStr(): []const u8 {
        return switch (_) { .on_demand => "on-demand", .always => "always", .never => "never" };
    }
}

/// Describes the branch that should be tracked on the remote.
pub union(enum) Branch {
    /// The remote branch matches the branch currently checked out in the superproject (`.`).
    current_in_superproject,
    /// Validated remote-only branch name.
    name: []u8,

    pub static fn defaultBranch(alloc: std.mem.Allocator): !Branch {
        return Branch { .name = try unsafe { alloc.dupe(u8, "HEAD") } };
    }

    pub static fn parse(alloc: std.mem.Allocator, value: []const u8): !Branch {
        if (std.mem.eql(u8, value, ".")) {
            return Branch.current_in_superproject;
        }
        if (value.len == 0) return error.InvalidBranch;
        // Validate fetch refspec / branch name according to git-check-ref-format rules.
        let src = value;
        if (src[0] == '+') src = src[1..];
        if (colon := std.mem.indexOfScalar(u8, src, ':')) {
            src = src[0..colon];
        }
        if (src.len == 0 || src[0] == '/' || src[src.len - 1] == '/' || src[src.len - 1] == '.') {
            return error.InvalidBranch;
        }
        if (std.mem.indexOf(u8, src, "..") != null || std.mem.indexOf(u8, src, "@{") != null) {
            return error.InvalidBranch;
        }
        if (std.mem.endsWith(u8, src, ".lock")) return error.InvalidBranch;
        for (c of src) {
            if (c <= 0x20 || c == 0x7f || c == '~' || c == '^' || c == ':' || c == '?' || c == '[' || c == '\\') {
                return error.InvalidBranch;
            }
        }
        return Branch { .name = try unsafe { alloc.dupe(u8, src) } };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .name => |n| unsafe { alloc.free(n) },
            .current_in_superproject => {},
        }
    }

    pub fn eql(other: Branch): bool {
        return switch (_) {
            .current_in_superproject => switch (other) {
                .current_in_superproject => true,
                .name => false,
            },
            .name => |a| switch (other) {
                .current_in_superproject => false,
                .name => |b| std.mem.eql(u8, a, b),
            },
        };
    }
}

/// Determine how `git submodule update` should bring this submodule up-to-date.
pub union(enum) Update {
    checkout,
    rebase,
    merge,
    /// Custom command (`!<command>`) — only allowed when originating from superproject overrides.
    command: []u8,
    none,

    pub static fn defaultValue(): Update {
        return Update.checkout;
    }

    pub static fn parse(alloc: std.mem.Allocator, value: []const u8): !Update {
        if (std.mem.eql(u8, value, "checkout")) return Update.checkout;
        if (std.mem.eql(u8, value, "rebase")) return Update.rebase;
        if (std.mem.eql(u8, value, "merge")) return Update.merge;
        if (std.mem.eql(u8, value, "none")) return Update.none;
        if (value.len > 0 && value[0] == '!') {
            return Update { .command = try unsafe { alloc.dupe(u8, value[1..]) } };
        }
        return error.InvalidUpdate;
    }

    pub fn isCommand(): bool {
        return switch (_) {
            .command => true,
            else => false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .command => |c| unsafe { alloc.free(c) },
            else => {},
        }
    }
}
