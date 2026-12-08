// Full binary DIRC index encoder (V2/V3/V4, padding, extensions, SHA-1/SHA-256 checksum) (crates.io/gix-index@0.59.0)
const std = @import("std");
import { Kind as HashKind, ObjectId, hasher } from "gix-hash";
import {
    DIRC_SIGNATURE,
    Version,
    IndexError,
    IndexErrorKind,
    appendBeU32,
} from "./version.cp";
import { Flags } from "./entry.cp";
import {
    EXTENSION_MIN_SIZE,
    Signature,
    TREE_SIGNATURE,
    EOIE_SIGNATURE,
    SPARSE_SIGNATURE,
    ExtTocEntry,
    signatureEql,
    writeEndOfIndexEntry,
    writeSparseExtension,
} from "./extensions_tree.cp";
import {
    UNTR_SIGNATURE,
    REUC_SIGNATURE,
    FSMN_SIGNATURE,
} from "./extensions.cp";
import { State } from "./state.cp";

/// Policy for which optional index extensions to serialize.
/// Mirrors `gix_index::write::Extensions`.
pub enum WriteExtensionsMode {
    /// Write all supported optional extensions, invalidating `TREE` and `UNTR` caches.
    All,
    /// Write all supported optional extensions as-is without invalidating caches.
    AllUnconditionally,
    /// Write only explicitly selected optional extensions as-is.
    Given,
    /// Write no optional extensions (mandatory extensions like `sdir` are still written if required).
    None,
}

/// Extension serialization configuration.
pub struct WriteExtensions {
    pub mode: WriteExtensionsMode = WriteExtensionsMode.All,
    pub tree_cache: bool = false,
    pub untracked_cache: bool = false,
    pub end_of_index_entry: bool = false,
    pub resolve_undo: bool = false,
    pub fs_monitor: bool = false,

    pub static fn all(): WriteExtensions {
        return WriteExtensions{ mode: WriteExtensionsMode.All };
    }

    pub static fn allUnconditionally(): WriteExtensions {
        return WriteExtensions{ mode: WriteExtensionsMode.AllUnconditionally };
    }

    pub static fn none(): WriteExtensions {
        return WriteExtensions{ mode: WriteExtensionsMode.None };
    }

    pub static fn given(tree_cache: bool, untracked_cache: bool, end_of_index_entry: bool): WriteExtensions {
        return WriteExtensions{
            mode: WriteExtensionsMode.Given,
            tree_cache: tree_cache,
            untracked_cache: untracked_cache,
            end_of_index_entry: end_of_index_entry,
            resolve_undo: false,
            fs_monitor: false,
        };
    }

    /// Return `sig` if this extension should be written, or `null` otherwise.
    pub fn shouldWrite(sig: Signature): Signature? {
        return switch (_.mode) {
            WriteExtensionsMode.None => null,
            WriteExtensionsMode.All => sig,
            WriteExtensionsMode.AllUnconditionally => sig,
            WriteExtensionsMode.Given => {
                if (signatureEql(sig, TREE_SIGNATURE) && _.tree_cache) return sig;
                if (signatureEql(sig, UNTR_SIGNATURE) && _.untracked_cache) return sig;
                if (signatureEql(sig, EOIE_SIGNATURE) && _.end_of_index_entry) return sig;
                if (signatureEql(sig, REUC_SIGNATURE) && _.resolve_undo) return sig;
                if (signatureEql(sig, FSMN_SIGNATURE) && _.fs_monitor) return sig;
                return null;
            },
        };
    }
}

/// Options for writing a Git index (`State` or `File`).
/// Mirrors `gix_index::write::Options`.
pub struct WriteOptions {
    /// Which optional extensions to write.
    pub extensions: WriteExtensions = WriteExtensions.all(),
    /// If `true`, write an all-zero trailing hash (`index.skipHash`).
    pub skip_hash: bool = false,
    /// Optional explicit version override (e.g., `Version.V4` for prefix-compressed paths).
    /// When `null`, auto-detects `V2` vs `V3` based on `Flags.EXTENDED` (or keeps `V4` if set on state).
    pub version_override: Version? = null,

    pub static fn default(): WriteOptions {
        return WriteOptions{
            extensions: WriteExtensions.all(),
            skip_hash: false,
            version_override: null,
        };
    }
}

/// Result of serializing an index `State` (with or without trailing checksum).
pub struct WriteResult {
    pub ok: bool,
    pub version: Version,
    pub checksum: ObjectId,
    pub err: IndexError,
}

/// Detect the minimum index version required to represent all entries in `state`.
/// Returns `Version.V3` if any non-removed entry has `Flags.EXTENDED`, else `Version.V2`.
pub fn detectRequiredVersion(state: State): Version {
    const items = state.entries();
    let i: usize = 0;
    while (i < items.len) {
        if (!items[i].flags.contains(Flags.REMOVE) && items[i].flags.contains(Flags.EXTENDED)) {
            return Version.V3;
        }
        i += 1;
    }
    return Version.V2;
}

/// Serialize `state` (header, entries, extensions, EOIE — without trailing checksum) into `out`.
/// Mirrors `gix_index::State::write_to`.
pub fn writeStateTo(
    alloc: std.mem.Allocator,
    state: State,
    out: *std.ArrayList(u8),
    options: WriteOptions,
): WriteResult {
    const version = if (options.version_override != null)
        options.version_override.?
    else if (state.version == Version.V4)
        Version.V4
    else
        detectRequiredVersion(state);

    const start_offset = out.items.len;
    const entries = state.entries();
    let kept_count: usize = 0;
    let ci: usize = 0;
    while (ci < entries.len) {
        if (!entries[ci].flags.contains(Flags.REMOVE)) {
            kept_count += 1;
        }
        ci += 1;
    }
    if (kept_count > std.math.maxInt(u32)) {
        return WriteResult{
            ok: false,
            version: version,
            checksum: ObjectId.nullId(state.object_hash),
            err: IndexError.fail(IndexErrorKind.IndexTooLarge, "Entry count exceeds u32 maximum"),
        };
    }

    // 1. Write 12-byte DIRC header.
    out.appendSlice(alloc, &DIRC_SIGNATURE) catch {
        return writeOom(version, state.object_hash);
    };
    appendBeU32(alloc, out, version.toU32()) catch {
        return writeOom(version, state.object_hash);
    };
    appendBeU32(alloc, out, @as(u32, @intCast(kept_count))) catch {
        return writeOom(version, state.object_hash);
    };

    const header_end = out.items.len;
    const backing = state.pathBacking();
    const zero_pad: [8]u8 = @splat(0);

    // 2. Write entries (V2/V3 with 8-byte padding, or V4 with prefix-compressed delta paths).
    if (version == Version.V4) {
        let prev_path: []const u8 = "";
        let ei: usize = 0;
        while (ei < entries.len) {
            const e = entries[ei];
            if (!e.flags.contains(Flags.REMOVE)) {
                e.writeToV4(alloc, out, backing, prev_path) catch {
                    return writeOom(version, state.object_hash);
                };
                prev_path = e.pathIn(backing);
            }
            ei += 1;
        }
    } else {
        let ei: usize = 0;
        while (ei < entries.len) {
            const e = entries[ei];
            if (!e.flags.contains(Flags.REMOVE)) {
                const entry_rel_start = out.items.len - header_end;
                e.writeTo(alloc, out, backing) catch {
                    return writeOom(version, state.object_hash);
                };
                const entry_written = (out.items.len - header_end) - entry_rel_start;
                const rem = entry_written % 8;
                if (rem != 0) {
                    out.appendSlice(alloc, zero_pad[rem..8]) catch {
                        return writeOom(version, state.object_hash);
                    };
                }
            }
            ei += 1;
        }
    }

    const offset_to_extensions = out.items.len - start_offset;
    if (offset_to_extensions > std.math.maxInt(u32)) {
        return WriteResult{
            ok: false,
            version: version,
            checksum: ObjectId.nullId(state.object_hash),
            err: IndexError.fail(IndexErrorKind.IndexTooLarge, "Index exceeds 4 GiB"),
        };
    }

    // 3. Write extensions and collect table-of-contents entries for EOIE.
    let toc: std.ArrayList(ExtTocEntry) = .empty;
    defer toc.deinit(alloc);
    const invalidate = options.extensions.mode == WriteExtensionsMode.All;

    if (options.extensions.shouldWrite(TREE_SIGNATURE) != null && state.tree_ext != null) {
        const before = out.items.len;
        state.tree_ext.?.writeToInner(alloc, out, invalidate) catch {
            return writeOom(version, state.object_hash);
        };
        const written = out.items.len - before;
        if (written >= EXTENSION_MIN_SIZE) {
            toc.append(alloc, ExtTocEntry{
                signature: TREE_SIGNATURE,
                size: @as(u32, @intCast(written - EXTENSION_MIN_SIZE)),
            }) catch return writeOom(version, state.object_hash);
        }
    }

    if (options.extensions.shouldWrite(UNTR_SIGNATURE) != null && state.untracked_ext != null) {
        const before = out.items.len;
        state.untracked_ext.?.writeTo(alloc, out, state.object_hash, invalidate) catch {
            return writeOom(version, state.object_hash);
        };
        const written = out.items.len - before;
        if (written >= EXTENSION_MIN_SIZE) {
            toc.append(alloc, ExtTocEntry{
                signature: UNTR_SIGNATURE,
                size: @as(u32, @intCast(written - EXTENSION_MIN_SIZE)),
            }) catch return writeOom(version, state.object_hash);
        }
    }

    if (options.extensions.shouldWrite(REUC_SIGNATURE) != null && state.resolve_undo_ext != null) {
        const before = out.items.len;
        state.resolve_undo_ext.?.writeTo(alloc, out) catch {
            return writeOom(version, state.object_hash);
        };
        const written = out.items.len - before;
        if (written >= EXTENSION_MIN_SIZE) {
            toc.append(alloc, ExtTocEntry{
                signature: REUC_SIGNATURE,
                size: @as(u32, @intCast(written - EXTENSION_MIN_SIZE)),
            }) catch return writeOom(version, state.object_hash);
        }
    }

    if (options.extensions.shouldWrite(FSMN_SIGNATURE) != null && state.fs_monitor_ext != null) {
        const before = out.items.len;
        state.fs_monitor_ext.?.writeTo(alloc, out) catch {
            return writeOom(version, state.object_hash);
        };
        const written = out.items.len - before;
        if (written >= EXTENSION_MIN_SIZE) {
            toc.append(alloc, ExtTocEntry{
                signature: FSMN_SIGNATURE,
                size: @as(u32, @intCast(written - EXTENSION_MIN_SIZE)),
            }) catch return writeOom(version, state.object_hash);
        }
    }

    if (state.is_sparse) {
        const before = out.items.len;
        writeSparseExtension(alloc, out) catch {
            return writeOom(version, state.object_hash);
        };
        const written = out.items.len - before;
        if (written >= EXTENSION_MIN_SIZE) {
            toc.append(alloc, ExtTocEntry{
                signature: SPARSE_SIGNATURE,
                size: @as(u32, @intCast(written - EXTENSION_MIN_SIZE)),
            }) catch return writeOom(version, state.object_hash);
        }
    }

    // 4. Write EOIE if requested and at least one prior extension was written (for non-empty index).
    if (kept_count > 0
        && options.extensions.shouldWrite(EOIE_SIGNATURE) != null
        && toc.items.len > 0)
    {
        writeEndOfIndexEntry(
            alloc,
            out,
            state.object_hash,
            @as(u32, @intCast(offset_to_extensions)),
            toc.items,
        ) catch return writeOom(version, state.object_hash);
    }

    return WriteResult{
        ok: true,
        version: version,
        checksum: ObjectId.nullId(state.object_hash),
        err: IndexError.ok(),
    };
}

/// Serialize `state` together with its trailing SHA-1 / SHA-256 checksum (or null hash if `skip_hash`).
pub fn writeIndexBytes(
    alloc: std.mem.Allocator,
    state: State,
    out: *std.ArrayList(u8),
    options: WriteOptions,
): WriteResult {
    const start_offset = out.items.len;
    const res = writeStateTo(alloc, state, out, options);
    if (!res.ok) return res;

    let digest = ObjectId.nullId(state.object_hash);
    if (!options.skip_hash) {
        let h = hasher(state.object_hash);
        h.update(out.items[start_offset..]);
        digest = h.tryFinalize();
    }
    out.appendSlice(alloc, digest.asSlice()) catch {
        return writeOom(res.version, state.object_hash);
    };

    return WriteResult{
        ok: true,
        version: res.version,
        checksum: digest,
        err: IndexError.ok(),
    };
}

fn writeOom(version: Version, object_hash: HashKind): WriteResult {
    return WriteResult{
        ok: false,
        version: version,
        checksum: ObjectId.nullId(object_hash),
        err: IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory while writing index"),
    };
}
