// Blob resource preparation pipeline and diff platform (`blob/pipeline.rs`, `blob/platform.rs`).

const std = @import("std");
import { ObjectId } from "gix-hash";
import { EntryKind, EntryMode } from "gix-object";
import { ObjectKind, ObjectFinder } from "gix-traverse";
import { Signature, Similarity } from "./similarity.cp";
import {
    Algorithm,
    DiffLineStats,
    UnifiedDiffOptions,
    isBinaryData,
    computeBlobLineStats,
    computeUnifiedDiff,
} from "./blob_unified.cp";

/// Side of a blob diff (`old/source` vs `new/destination`).
pub enum ResourceKind {
    OldOrSource,
    NewOrDestination,
}

/// Classification of loaded blob data inside `BlobResource`.
pub enum BlobDataKind {
    /// Loaded text data suitable for line diffing.
    Text,
    /// Loaded binary data (detected via NUL heuristic or forced binary).
    Binary,
    /// Resource was absent (e.g., added/deleted file).
    Missing,
    /// Resource exceeded `max_blob_size` and was skipped.
    TooLarge,
}

/// Conversion mode applied when loading blob content (`blob/pipeline.rs`).
pub enum ConversionMode {
    /// Leave blob bytes untouched.
    Identity,
    /// Normalize CRLF -> LF for text blobs.
    NormalizeLf,
}

/// Options for `BlobPipeline` / `BlobPlatform`.
pub struct BlobPlatformOptions {
    pub algorithm: Algorithm,
    pub max_blob_size: usize,
    pub conversion: ConversionMode,
    pub skip_internal_diff_if_external_is_configured: bool,

    pub static fn defaultValue(): BlobPlatformOptions {
        return BlobPlatformOptions {
            algorithm: Algorithm.Histogram,
            max_blob_size: 64 * 1024 * 1024,
            conversion: ConversionMode.Identity,
            skip_internal_diff_if_external_is_configured: false,
        };
    }
}

/// Prepared blob resource cached on one side of a `BlobPlatform`.
pub struct BlobResource {
    pub id: ObjectId?,
    pub mode: EntryMode?,
    pub rela_path: std.ArrayList(u8),
    pub data: std.ArrayList(u8),
    pub data_kind: BlobDataKind,
    pub cached_sig: Signature?,

    pub static fn init(): BlobResource {
        return BlobResource {
            id: null,
            mode: null,
            rela_path: std.ArrayList(u8).empty,
            data: std.ArrayList(u8).empty,
            data_kind: BlobDataKind.Missing,
            cached_sig: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.rela_path.deinit(alloc);
        _.data.deinit(alloc);
        if (sig := _.cached_sig) {
            let owned = sig;
            owned.deinit(alloc);
            _.cached_sig = null;
        }
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        _.id = null;
        _.mode = null;
        _.rela_path.clearRetainingCapacity();
        _.data.clearRetainingCapacity();
        _.data_kind = BlobDataKind.Missing;
        if (sig := _.cached_sig) {
            let owned = sig;
            owned.deinit(alloc);
            _.cached_sig = null;
        }
    }

    pub fn isBinary(): bool {
        return _.data_kind == BlobDataKind.Binary;
    }

    pub fn isMissing(): bool {
        return _.data_kind == BlobDataKind.Missing;
    }

    pub fn bytes(): []const u8 {
        return _.data.items;
    }

    pub fn path(): []const u8 {
        return _.rela_path.items;
    }

    /// Computes (or returns cached) Git byte-span `Signature` for this resource.
    pub fn signature(*_, alloc: std.mem.Allocator): !*const Signature {
        if (_.cached_sig == null) {
            _.cached_sig = try Signature.init(alloc, _.data.items, _.isBinary());
        }
        return &_.cached_sig.?;
    }
}

/// Reusable diff platform holding prepared `old` and `new` blob resources (`gix_diff::blob::Platform`).
pub struct BlobPlatform {
    pub old: BlobResource,
    pub new: BlobResource,
    pub options: BlobPlatformOptions,

    pub static fn init(options: BlobPlatformOptions): BlobPlatform {
        return BlobPlatform {
            old: BlobResource.init(),
            new: BlobResource.init(),
            options: options,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.old.deinit(alloc);
        _.new.deinit(alloc);
    }

    /// Clears both cached resources for reuse.
    pub fn clearResourceCache(*_, alloc: std.mem.Allocator) {
        _.old.clear(alloc);
        _.new.clear(alloc);
    }

    fn slotMut(*_, kind: ResourceKind): *BlobResource {
        return switch (kind) {
            ResourceKind.OldOrSource => &_.old,
            ResourceKind.NewOrDestination => &_.new,
        };
    }

    /// Loads a resource from an `ObjectFinder` into the specified side (`OldOrSource` or `NewOrDestination`).
    pub fn setResourceFromOdb(
        *_,
        alloc: std.mem.Allocator,
        id: ObjectId,
        mode: EntryMode,
        rela_path: []const u8,
        kind: ResourceKind,
        finder: ObjectFinder,
    ): !void {
        let slot = _.slotMut(kind);
        // Fast path: already loaded with the same OID.
        if (existing := slot.id) {
            if (existing.eql(id) && std.mem.eql(u8, slot.rela_path.items, rela_path)) {
                slot.mode = mode;
                return;
            }
        }
        slot.clear(alloc);
        slot.id = id;
        slot.mode = mode;
        try slot.rela_path.appendSlice(alloc, rela_path);

        if (id.isNull()) {
            slot.data_kind = BlobDataKind.Missing;
            return;
        }

        let raw_buf = std.ArrayList(u8).empty;
        defer raw_buf.deinit(alloc);
        const found = finder.find(id.asOid(), &raw_buf, alloc) orelse {
            slot.data_kind = BlobDataKind.Missing;
            return;
        };
        if (found.kind != ObjectKind.Blob) {
            slot.data_kind = BlobDataKind.Missing;
            return;
        }
        if (raw_buf.items.len > _.options.max_blob_size) {
            slot.data_kind = BlobDataKind.TooLarge;
            return;
        }

        const is_bin = isBinaryData(raw_buf.items);
        if (!is_bin && _.options.conversion == ConversionMode.NormalizeLf) {
            try normalizeCrlfToLf(alloc, raw_buf.items, &slot.data);
        } else {
            try slot.data.appendSlice(alloc, raw_buf.items);
        }
        slot.data_kind = if (is_bin) BlobDataKind.Binary else BlobDataKind.Text;
    }

    /// Sets a resource directly from in-memory bytes (useful for worktree files or tests).
    pub fn setResourceFromBytes(
        *_,
        alloc: std.mem.Allocator,
        id: ObjectId?,
        mode: EntryMode?,
        rela_path: []const u8,
        kind: ResourceKind,
        content: []const u8,
    ): !void {
        let slot = _.slotMut(kind);
        slot.clear(alloc);
        slot.id = id;
        slot.mode = mode;
        try slot.rela_path.appendSlice(alloc, rela_path);

        if (content.len > _.options.max_blob_size) {
            slot.data_kind = BlobDataKind.TooLarge;
            return;
        }
        const is_bin = isBinaryData(content);
        if (!is_bin && _.options.conversion == ConversionMode.NormalizeLf) {
            try normalizeCrlfToLf(alloc, content, &slot.data);
        } else {
            try slot.data.appendSlice(alloc, content);
        }
        slot.data_kind = if (is_bin) BlobDataKind.Binary else BlobDataKind.Text;
    }

    /// Computes line diff statistics between the currently prepared `old` and `new` resources.
    pub fn lineStats(alloc: std.mem.Allocator): !DiffLineStats {
        if (_.old.isBinary() || _.new.isBinary()) {
            return DiffLineStats {
                removals: 0,
                insertions: 0,
                hunks: 0,
                is_binary: true,
            };
        }
        return computeBlobLineStats(alloc, _.old.bytes(), _.new.bytes(), _.options.algorithm);
    }

    /// Renders a unified diff between the currently prepared `old` and `new` resources.
    pub fn unifiedDiff(alloc: std.mem.Allocator, opts: UnifiedDiffOptions): ![]u8 {
        const eff_old: ([]const u8)? = if (opts.old_path != null)
            opts.old_path
        else if (_.old.path().len > 0)
            _.old.path()
        else
            null;
        const eff_new: ([]const u8)? = if (opts.new_path != null)
            opts.new_path
        else if (_.new.path().len > 0)
            _.new.path()
        else
            null;
        const eff = UnifiedDiffOptions {
            algorithm: opts.algorithm,
            context: opts.context,
            newline: opts.newline,
            include_file_headers: opts.include_file_headers,
            old_path: eff_old,
            new_path: eff_new,
        };
        return computeUnifiedDiff(alloc, _.old.bytes(), _.new.bytes(), eff);
    }

    /// Computes Git byte-span similarity between the currently prepared `old` and `new` resources.
    pub fn similarity(*_, alloc: std.mem.Allocator): !Similarity {
        const sig_old = try _.old.signature(alloc);
        const sig_new = try _.new.signature(alloc);
        return sig_old.similarityScore(sig_new);
    }
}

fn normalizeCrlfToLf(alloc: std.mem.Allocator, src: []const u8, dst: *std.ArrayList(u8)): !void {
    let i: usize = 0;
    while (i < src.len) {
        if (src[i] == '\r' && i + 1 < src.len && src[i + 1] == '\n') {
            i += 1;
            continue;
        }
        try dst.append(alloc, src[i]);
        i += 1;
    }
}
