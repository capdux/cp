// Path representation, Display formatting, and IgnoredCollector for serde_ignored@0.1.14.
// Implements exact upstream Path<'a> Display rules:
//   Root                          => "."
//   Map { Root, "a" }             => "a"
//   Map { Map { Root, "a" }, "b"} => "a.b"
//   Seq { Map { Root, "a" }, 0 }  => "a.0"
//   Some { Map { Root, "a" } }    => "a.?"
//   NewtypeStruct { ... }         => "...?"
//   NewtypeVariant { ... }        => "...?"

const std = @import("std");

/// Discriminant for each segment in a deserialization `Path`.
pub enum PathKind {
    Root,
    Seq,
    Map,
    Some,
    NewtypeStruct,
    NewtypeVariant,
}

/// Borrowed linked-node path to the current value during deserialization.
/// Mirrors `serde_ignored::Path<'a>` without heap allocation per step.
pub struct Path {
    kind: PathKind = .Root,
    parent: (*const Path)? = null,
    index: usize = 0,
    key: []const u8 = "",

    /// Creates the root path (`Path::Root`, formats as `"."`).
    pub static fn root(): Path {
        return Path{
            kind: .Root,
            parent: null,
            index: 0,
            key: "",
        };
    }

    /// Creates a sequence element child path (`Path::Seq { parent, index }`).
    pub static fn seq(parent_path: *const Path, idx: usize): Path {
        return Path{
            kind: .Seq,
            parent: parent_path,
            index: idx,
            key: "",
        };
    }

    /// Creates a map entry child path (`Path::Map { parent, key }`).
    pub static fn map(parent_path: *const Path, key_str: []const u8): Path {
        return Path{
            kind: .Map,
            parent: parent_path,
            index: 0,
            key: key_str,
        };
    }

    /// Creates an optional-Some child path (`Path::Some { parent }`).
    pub static fn some(parent_path: *const Path): Path {
        return Path{
            kind: .Some,
            parent: parent_path,
            index: 0,
            key: "",
        };
    }

    /// Creates a newtype struct child path (`Path::NewtypeStruct { parent }`).
    pub static fn newtypeStruct(parent_path: *const Path): Path {
        return Path{
            kind: .NewtypeStruct,
            parent: parent_path,
            index: 0,
            key: "",
        };
    }

    /// Creates a newtype variant child path (`Path::NewtypeVariant { parent }`).
    pub static fn newtypeVariant(parent_path: *const Path): Path {
        return Path{
            kind: .NewtypeVariant,
            parent: parent_path,
            index: 0,
            key: "",
        };
    }

    /// Returns true if this path is `Path::Root`.
    pub fn isRoot(): bool {
        return _.kind == .Root;
    }

    /// Returns the number of non-root segments from root to this node.
    pub fn depth(): usize {
        if (_.kind == .Root) return 0;
        let count: usize = 1;
        let cur: (*const Path)? = _.parent;
        while (node := cur) {
            if (node.kind == .Root) break;
            count += 1;
            cur = node.parent;
        }
        return count;
    }

    /// Returns the leaf map key if this node is `.Map`, otherwise `null`.
    pub fn leafKey(): ([]const u8)? {
        if (_.kind == .Map) return _.key;
        return null;
    }

    /// Returns the leaf sequence index if this node is `.Seq`, otherwise `null`.
    pub fn leafIndex(): usize? {
        if (_.kind == .Seq) return _.index;
        return null;
    }

    /// Appends the formatted parent prefix (`""` for Root, `"<parent>."` otherwise).
    fn writeParentPrefix(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        if (_.kind == .Root) return;
        try _.writeTo(alloc, out);
        try out.append(alloc, '.');
    }

    /// Formats this path into `out` using exact upstream `Display for Path` rules.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        switch (_.kind) {
            .Root => {
                try out.append(alloc, '.');
            },
            .Seq => {
                if (p := _.parent) {
                    try p.writeParentPrefix(alloc, out);
                }
                let num_buf: [32]u8 = undefined;
                const num_str = std.fmt.bufPrint(&num_buf, "{d}", .{_.index}) catch return error.OutOfMemory;
                try out.appendSlice(alloc, num_str);
            },
            .Map => {
                if (p := _.parent) {
                    try p.writeParentPrefix(alloc, out);
                }
                try out.appendSlice(alloc, _.key);
            },
            .Some, .NewtypeStruct, .NewtypeVariant => {
                if (p := _.parent) {
                    try p.writeParentPrefix(alloc, out);
                }
                try out.append(alloc, '?');
            },
        }
    }

    /// Formats this path as a newly allocated string (caller owns memory).
    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        try _.writeTo(alloc, &buf);
        return buf.toOwnedSlice(alloc);
    }

    /// Formats this path as an RFC 6901 JSON Pointer (e.g. `"/dependencies/serde/typo"`).
    pub fn toJsonPointerAlloc(alloc: std.mem.Allocator): ![]u8 {
        if (_.kind == .Root) {
            return alloc.dupe(u8, "");
        }
        // Collect parent chain from parent to root
        let chain = std.ArrayList(*const Path).empty;
        defer chain.deinit(alloc);
        let cur: (*const Path)? = _.parent;
        while (node := cur) {
            if (node.kind == .Root) break;
            try chain.append(alloc, node);
            cur = node.parent;
        }
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        let i: usize = chain.items.len;
        while (i > 0) {
            i -= 1;
            const seg = chain.items[i];
            try out.append(alloc, '/');
            switch (seg.kind) {
                .Map => {
                    for (ch of seg.key) {
                        if (ch == '~') {
                            try out.appendSlice(alloc, "~0");
                        } else if (ch == '/') {
                            try out.appendSlice(alloc, "~1");
                        } else {
                            try out.append(alloc, ch);
                        }
                    }
                },
                .Seq => {
                    let num_buf: [32]u8 = undefined;
                    const num_str = std.fmt.bufPrint(&num_buf, "{d}", .{seg.index}) catch return error.OutOfMemory;
                    try out.appendSlice(alloc, num_str);
                },
                .Some, .NewtypeStruct, .NewtypeVariant => {
                    try out.append(alloc, '?');
                },
                .Root => {},
            }
        }
        try out.append(alloc, '/');
        switch (_.kind) {
            .Map => {
                for (ch of _.key) {
                    if (ch == '~') {
                        try out.appendSlice(alloc, "~0");
                    } else if (ch == '/') {
                        try out.appendSlice(alloc, "~1");
                    } else {
                        try out.append(alloc, ch);
                    }
                }
            },
            .Seq => {
                let num_buf: [32]u8 = undefined;
                const num_str = std.fmt.bufPrint(&num_buf, "{d}", .{_.index}) catch return error.OutOfMemory;
                try out.appendSlice(alloc, num_str);
            },
            .Some, .NewtypeStruct, .NewtypeVariant => {
                try out.append(alloc, '?');
            },
            .Root => {},
        }
        return out.toOwnedSlice(alloc);
    }

    /// Creates an owned heap snapshot of this path.
    pub fn toOwned(alloc: std.mem.Allocator): !OwnedPath {
        return OwnedPath.fromPath(alloc, _);
    }
}

/// Owned segment for an `OwnedPath`.
pub struct OwnedSegment {
    kind: PathKind,
    index: usize = 0,
    key: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == .Map && _.key.len > 0) {
            alloc.free(_.key);
            _.key = "";
        }
    }
}

/// Heap-owned snapshot of a `Path` that outlives deserialization stack frames.
pub struct OwnedPath {
    segments: []OwnedSegment,
    formatted: []u8,

    pub static fn fromPath(alloc: std.mem.Allocator, p: *const Path): !OwnedPath {
        const formatted = try p.formatAlloc(alloc);
        errdefer alloc.free(formatted);

        // Gather nodes from leaf to root
        let rev = std.ArrayList(*const Path).empty;
        defer rev.deinit(alloc);
        let cur: (*const Path)? = p;
        while (node := cur) {
            if (node.kind == .Root) break;
            try rev.append(alloc, node);
            cur = node.parent;
        }

        let segs = try alloc.alloc(OwnedSegment, rev.items.len);
        let filled: usize = 0;
        errdefer {
            for (j of 0..filled) {
                segs[j].deinit(alloc);
            }
            alloc.free(segs);
        }

        let idx: usize = 0;
        let ri: usize = rev.items.len;
        while (ri > 0) {
            ri -= 1;
            const node = rev.items[ri];
            if (node.kind == .Map) {
                const dup_key = try alloc.dupe(u8, node.key);
                segs[idx] = OwnedSegment{
                    kind: .Map,
                    index: 0,
                    key: dup_key,
                };
            } else {
                segs[idx] = OwnedSegment{
                    kind: node.kind,
                    index: node.index,
                    key: "",
                };
            }
            idx += 1;
            filled = idx;
        }

        return OwnedPath{
            segments: segs,
            formatted: formatted,
        };
    }

    /// Returns the Display-formatted string representation (e.g. `"dependencies.serde.typo1"`).
    pub fn asStr(): []const u8 {
        return _.formatted;
    }

    /// Returns the number of segments (0 for root).
    pub fn depth(): usize {
        return _.segments.len;
    }

    /// Returns true if this represents the root path `"."`.
    pub fn isRoot(): bool {
        return _.segments.len == 0;
    }

    /// Frees all owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.segments.len) {
            _.segments[i].deinit(alloc);
        }
        alloc.free(_.segments);
        alloc.free(_.formatted);
        _.segments = [];
        _.formatted = [];
    }
}

/// Type-erased callback invoked whenever an ignored field or value is encountered.
pub struct IgnoredCallback {
    ctx: *anyopaque,
    on_ignored: *const fn (*anyopaque, *const Path) void,

    pub static fn init(ctx: *anyopaque, handler: *const fn (*anyopaque, *const Path) void): IgnoredCallback {
        return IgnoredCallback{
            ctx: ctx,
            on_ignored: handler,
        };
    }

    pub fn invoke(path: *const Path) {
        _.on_ignored(_.ctx, path);
    }
}

/// Collector that records all ignored paths reported during deserialization.
pub struct IgnoredCollector {
    alloc: std.mem.Allocator,
    items: std.ArrayList(OwnedPath) = std.ArrayList(OwnedPath).empty,
    failed_oom: bool = false,

    pub static fn init(alloc: std.mem.Allocator): IgnoredCollector {
        return IgnoredCollector{
            alloc: alloc,
            items: std.ArrayList(OwnedPath).empty,
            failed_oom: false,
        };
    }

    /// Records a borrowed `Path` into the collector as an `OwnedPath`.
    pub fn record(*_, path: *const Path) {
        const owned = OwnedPath.fromPath(_.alloc, path) catch {
            _.failed_oom = true;
            return;
        };
        _.items.append(_.alloc, owned) catch {
            let mut_owned = owned;
            mut_owned.deinit(_.alloc);
            _.failed_oom = true;
            return;
        };
    }

    /// Returns an `IgnoredCallback` bound to this collector.
    pub fn callback(*_): IgnoredCallback {
        return IgnoredCallback.init(unsafe { @ptrCast(_) }, collectorOnIgnored);
    }

    /// Returns the number of ignored paths recorded.
    pub fn count(): usize {
        return _.items.items.len;
    }

    /// Returns true if no ignored paths were recorded.
    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    /// Returns the `i`-th recorded formatted path string, or `null` if out of bounds.
    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx].asStr();
    }

    /// Returns true if any recorded path matches `target` exactly.
    pub fn contains(target: []const u8): bool {
        for (item of _.items.items) {
            if (std.mem.eql(u8, item.asStr(), target)) return true;
        }
        return false;
    }

    /// Clears all recorded paths while retaining capacity.
    pub fn clear(*_) {
        for (i of 0.._.items.items.len) {
            _.items.items[i].deinit(_.alloc);
        }
        _.items.clearRetainingCapacity();
        _.failed_oom = false;
    }

    /// Releases all memory owned by this collector.
    pub fn deinit(*_) {
        for (i of 0.._.items.items.len) {
            _.items.items[i].deinit(_.alloc);
        }
        _.items.deinit(_.alloc);
    }
}

fn collectorOnIgnored(raw_ctx: *anyopaque, path: *const Path) {
    let collector: *IgnoredCollector = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    collector.record(path);
}
