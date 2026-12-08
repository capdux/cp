// Blob diff drivers, attribute routing, bounded resource cache, and word-level diffing (`blob/pipeline.rs`, `blob/platform.rs`).

const std = @import("std");
import { ObjectId } from "gix-hash";
import { ObjectIdContext, ObjectFinder } from "gix-traverse";
import { DiffEngine, DiffOpKind, DiffEdit } from "cap:diff";
import { Signature } from "./similarity.cp";
import { Algorithm, isBinaryData } from "./blob_unified.cp";

/// Binary treatment override configured on a `DiffDriver` (`gitattributes` `diff` / `binary`).
pub enum BinaryOverride {
    /// Auto-detect via Git's 8000-byte NUL heuristic.
    Auto,
    /// Always treat matching files as binary.
    ForceBinary,
    /// Always treat matching files as text.
    ForceText,
}

/// Diff driver configuration mirroring `gix_diff::blob::Driver`.
pub struct DiffDriver {
    pub name: []const u8,
    pub command: ([]const u8)?,
    pub textconv: ([]const u8)?,
    pub algorithm: Algorithm?,
    pub binary_override: BinaryOverride,
    pub is_binary: bool?,

    pub static fn init(driver_name: []const u8): DiffDriver {
        return DiffDriver {
            name: driver_name,
            command: null,
            textconv: null,
            algorithm: null,
            binary_override: BinaryOverride.Auto,
            is_binary: null,
        };
    }

    pub fn withBinaryOverride(ov: BinaryOverride): DiffDriver {
        return DiffDriver {
            name: _.name,
            command: _.command,
            textconv: _.textconv,
            algorithm: _.algorithm,
            binary_override: ov,
            is_binary: _.is_binary,
        };
    }

    pub fn withAlgorithm(alg: Algorithm): DiffDriver {
        return DiffDriver {
            name: _.name,
            command: _.command,
            textconv: _.textconv,
            algorithm: alg,
            binary_override: _.binary_override,
            is_binary: _.is_binary,
        };
    }

    pub fn withCommand(cmd: []const u8): DiffDriver {
        return DiffDriver {
            name: _.name,
            command: cmd,
            textconv: _.textconv,
            algorithm: _.algorithm,
            binary_override: _.binary_override,
            is_binary: _.is_binary,
        };
    }

    pub fn hasExternalCommand(): bool {
        return _.command != null;
    }
}

/// Path-suffix to driver binding rule.
pub struct DriverRule {
    pub suffix: []const u8,
    pub driver_name: []const u8,
}

/// Registry mapping file paths to `DiffDriver` configurations.
pub struct DriverRegistry {
    pub drivers: std.ArrayList(DiffDriver),
    pub rules: std.ArrayList(DriverRule),

    pub static fn init(): DriverRegistry {
        return DriverRegistry {
            drivers: std.ArrayList(DiffDriver).empty,
            rules: std.ArrayList(DriverRule).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.drivers.deinit(alloc);
        _.rules.deinit(alloc);
    }

    pub fn registerDriver(*_, alloc: std.mem.Allocator, driver: DiffDriver): !void {
        try _.drivers.append(alloc, driver);
    }

    pub fn bindSuffix(*_, alloc: std.mem.Allocator, suffix: []const u8, driver_name: []const u8): !void {
        try _.rules.append(alloc, DriverRule {
            suffix: suffix,
            driver_name: driver_name,
        });
    }

    /// Finds a driver by name.
    pub fn findByName(target: []const u8): DiffDriver? {
        for (d of _.drivers.items) {
            if (std.mem.eql(u8, d.name, target)) return d;
        }
        return null;
    }

    /// Resolves the matching `DiffDriver` for a repository-relative `path` (last matching rule wins).
    pub fn resolveForPath(path: []const u8): DiffDriver? {
        let idx = _.rules.items.len;
        while (idx > 0) {
            idx -= 1;
            const rule = _.rules.items[idx];
            if (std.mem.endsWith(u8, path, rule.suffix)) {
                return _.findByName(rule.driver_name);
            }
        }
        return null;
    }
}

/// Cached blob bytes + optional precomputed `Signature` stored inside `BlobCache`.
pub struct CachedBlob {
    pub bytes: []u8,
    pub is_binary: bool,
    pub sig: Signature?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.bytes);
        if (s := _.sig) {
            let owned = s;
            owned.deinit(alloc);
            _.sig = null;
        }
    }
}

/// Bounded in-memory cache of ODB blobs and their `Signature`s for fast repeated diffing.
pub struct BlobCache {
    pub entries: std.HashMapUnmanaged(ObjectId, CachedBlob, ObjectIdContext, 80),
    pub max_bytes: usize,
    pub current_bytes: usize,
    pub hits: u64,
    pub misses: u64,

    pub static fn init(max_bytes: usize): BlobCache {
        return BlobCache {
            entries: .{},
            max_bytes: max_bytes,
            current_bytes: 0,
            hits: 0,
            misses: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let it = _.entries.valueIterator();
        while (v := it.next()) {
            v.deinit(alloc);
        }
        _.entries.deinit(alloc);
        _.current_bytes = 0;
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        let it = _.entries.valueIterator();
        while (v := it.next()) {
            v.deinit(alloc);
        }
        _.entries.clearRetainingCapacity();
        _.current_bytes = 0;
    }

    pub fn count(): usize {
        return _.entries.count();
    }

    /// Looks up `id` in cache, loading from `finder` on miss (evicting cache if over `max_bytes`).
    pub fn getOrLoad(
        *_,
        alloc: std.mem.Allocator,
        id: ObjectId,
        finder: ObjectFinder,
    ): !(*CachedBlob)? {
        if (existing := _.entries.getPtr(id)) {
            _.hits += 1;
            return existing;
        }
        _.misses += 1;

        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        if (finder.find(id.asOid(), &buf, alloc) == null) {
            buf.deinit(alloc);
            return null;
        }

        const sz = buf.items.len;
        if (_.max_bytes > 0 && _.current_bytes + sz > _.max_bytes && _.entries.count() > 0) {
            _.clear(alloc);
        }

        const owned = try buf.toOwnedSlice(alloc);
        errdefer alloc.free(owned);
        const is_bin = isBinaryData(owned);

        try _.entries.put(alloc, id, CachedBlob {
            bytes: owned,
            is_binary: is_bin,
            sig: null,
        });
        _.current_bytes += sz;
        return _.entries.getPtr(id);
    }

    /// Ensures the cached entry for `id` has its `Signature` computed.
    pub fn getSignature(
        *_,
        alloc: std.mem.Allocator,
        id: ObjectId,
        finder: ObjectFinder,
    ): !(*const Signature)? {
        let entry = (try _.getOrLoad(alloc, id, finder)) orelse return null;
        if (entry.sig == null) {
            entry.sig = try Signature.init(alloc, entry.bytes, entry.is_binary);
        }
        return &entry.sig.?;
    }
}

/// Tokenizes `text` into alternating word and non-word slices for inline word-diffing.
pub fn splitWordTokens(alloc: std.mem.Allocator, text: []const u8): !std.ArrayList([]const u8) {
    let tokens = std.ArrayList([]const u8).empty;
    errdefer tokens.deinit(alloc);
    let i: usize = 0;
    while (i < text.len) {
        const start = i;
        if (isWordChar(text[i])) {
            while (i < text.len && isWordChar(text[i])) {
                i += 1;
            }
        } else if (text[i] == ' ' || text[i] == '\t') {
            while (i < text.len && (text[i] == ' ' || text[i] == '\t')) {
                i += 1;
            }
        } else {
            i += 1;
        }
        try tokens.append(alloc, text[start..i]);
    }
    return tokens;
}

fn isWordChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') ||
        c == '_';
}

/// Computes an inline Git-style word diff (`[-removed-]{+added+}`) between two text strings
/// using `cap:diff`'s `DiffEngine.diffWords`.
pub fn computeWordDiff(
    alloc: std.mem.Allocator,
    before: []const u8,
    after: []const u8,
    _algorithm: Algorithm,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    const edits = DiffEngine.diffWords(alloc, before, after) catch return error.DiffEngineFailed;
    defer alloc.free(edits);

    let i: usize = 0;
    while (i < edits.len) {
        const ed = edits[i];
        switch (ed.kind) {
            DiffOpKind.Equal => {
                try out.appendSlice(alloc, ed.text);
                i += 1;
            },
            DiffOpKind.Delete => {
                try out.appendSlice(alloc, "[-");
                while (i < edits.len && edits[i].kind == DiffOpKind.Delete) {
                    try out.appendSlice(alloc, edits[i].text);
                    i += 1;
                }
                try out.appendSlice(alloc, "-]");
            },
            DiffOpKind.Insert => {
                try out.appendSlice(alloc, "{+");
                while (i < edits.len && edits[i].kind == DiffOpKind.Insert) {
                    try out.appendSlice(alloc, edits[i].text);
                    i += 1;
                }
                try out.appendSlice(alloc, "+}");
            },
        }
    }

    return out.toOwnedSlice(alloc);
}
