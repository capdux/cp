// metro-symbolicate/src/googleIgnoreList.cp — Google x_google_ignoreList consumer for SourceMap v3
const std = @import("std");
import {
    BasicSourceMap,
    MixedSourceMap,
    SourceMapKind,
    normalizeSourcePath,
} from "../../metro-source-map/src/index.cp";

/// Consumes `x_google_ignoreList` from basic or indexed source maps (`GoogleIgnoreListConsumer`).
pub struct GoogleIgnoreListConsumer {
    allocator: std.mem.Allocator,
    source_map: MixedSourceMap,
    ignored_set: std.StringHashMap(bool),
    owned_keys: std.ArrayList([]u8),
    built: bool,

    pub static fn init(allocator: std.mem.Allocator, source_map: MixedSourceMap): GoogleIgnoreListConsumer {
        return GoogleIgnoreListConsumer{
            allocator: allocator,
            source_map: source_map,
            ignored_set: std.StringHashMap(bool).init(allocator),
            owned_keys: std.ArrayList([]u8).empty,
            built: false,
        };
    }

    pub fn deinit(*_) {
        _.ignored_set.deinit();
        for (k of _.owned_keys.items) {
            unsafe { _.allocator.free(k); }
        }
        _.owned_keys.deinit(_.allocator);
    }

    fn ingestBasicMap(*_, map: BasicSourceMap): !void {
        const list = map.x_google_ignore_list ?? return;
        for (source_idx of list) {
            if (source_idx < map.sources.len) {
                const norm = try normalizeSourcePath(_.allocator, map.sources[source_idx], map.source_root);
                if (!_.ignored_set.contains(norm)) {
                    try _.owned_keys.append(_.allocator, norm);
                    try _.ignored_set.put(norm, true);
                } else {
                    unsafe { _.allocator.free(norm); }
                }
            }
        }
    }

    fn ensureBuilt(*_): !void {
        if (_.built) { return; }
        if (_.source_map.kind == SourceMapKind.Basic) {
            try _.ingestBasicMap(_.source_map.basic.?);
        } else {
            const idx = _.source_map.indexed.?;
            for (sec of idx.sections) {
                try _.ingestBasicMap(sec.map);
            }
        }
        _.built = true;
    }

    /// Returns true if `source` is listed in `x_google_ignoreList`.
    pub fn isIgnored(*_, source: ([]const u8)?): !bool {
        const s = source ?? return false;
        try _.ensureBuilt();
        return _.ignored_set.contains(s);
    }

    /// Encode ignored source indices relative to a target `sources` table.
    pub fn toArray(*_, allocator: std.mem.Allocator, sources: []const []const u8): ![]usize {
        try _.ensureBuilt();
        let out = std.ArrayList(usize).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < sources.len) {
            if (_.ignored_set.contains(sources[i])) {
                try out.append(allocator, i);
            }
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Returns the number of distinct ignored source paths.
    pub fn ignoredCount(*_): !usize {
        try _.ensureBuilt();
        return _.ignored_set.count();
    }
}
