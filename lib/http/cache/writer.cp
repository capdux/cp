// Source: Absorbed and extended from /data/dev/capsurf/_ref/moli/moli-http-cache/src/writer.rs | Synced: 2026-12-03
// packages/http-cache/src/writer.cp — Streaming body writer with size-cap enforcement and safe abort/commit lifecycle.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { writeFileSync, remove, exists } from "cap:fs";
import { CacheError, StorageMode, satAddU64, dupeStr } from "./types.cp";
import { uniqueSuffixAlloc } from "./time.cp";

/// Streaming writer for one HTTP cache entry body.
/// Supports incremental `writeAll` chunks in both Memory and Disk modes.
/// Unfinished writers can be safely discarded via `abort()` without publishing partial data.
pub struct HttpCacheBodyWriter {
    alloc: std.mem.Allocator,
    pub key: string,
    pub variant_id: string,
    pub mode: StorageMode,
    pub entry_dir: string?,
    pub body_name: string,
    pub body_path: string?,
    pub max_bytes: u64?,
    pub body_bytes_written: u64,
    pub finished: bool,
    pub aborted: bool,
    buffer: OwnedBytes,

    pub static fn init(
        alloc: std.mem.Allocator,
        key: string,
        variant_id: string,
        mode: StorageMode,
        entry_dir: string?,
        max_bytes: u64?,
    ): HttpCacheBodyWriter ! CacheError {
        const key_copy = try dupeStr(alloc, key);
        errdefer unsafe { alloc.free(key_copy); }

        const var_copy = try dupeStr(alloc, variant_id);
        errdefer unsafe { alloc.free(var_copy); }

        const suffix = try uniqueSuffixAlloc(alloc);
        defer unsafe { alloc.free(suffix); }

        const bname = std.fmt.allocPrint(alloc, "body.{s}.bin", .{suffix}) catch return CacheError.OutOfMemory;
        errdefer unsafe { alloc.free(bname); }

        let dir_copy: string? = null;
        let bpath: string? = null;
        if (entry_dir != null) {
            dir_copy = try dupeStr(alloc, entry_dir.?);
            bpath = std.fmt.allocPrint(alloc, "{s}/{s}", .{ entry_dir.?, bname }) catch {
                unsafe { alloc.free(dir_copy.?); }
                return CacheError.OutOfMemory;
            };
        }

        return HttpCacheBodyWriter{
            alloc: alloc,
            key: key_copy,
            variant_id: var_copy,
            mode: mode,
            entry_dir: dir_copy,
            body_name: bname,
            body_path: bpath,
            max_bytes: max_bytes,
            body_bytes_written: 0,
            finished: false,
            aborted: false,
            buffer: OwnedBytes.init(alloc),
        };
    }

    /// Appends body bytes to an unpublished body stream, enforcing `max_bytes`.
    pub fn writeAll(*_, bytes: []const u8): void ! CacheError {
        if (_.finished || _.aborted) return CacheError.WriterAlreadyFinished;
        if (_.max_bytes != null) {
            if (satAddU64(_.body_bytes_written, @intCast(bytes.len)) > _.max_bytes.?) {
                return CacheError.ExceedsMaxBytes;
            }
        }
        _.buffer.appendSlice(bytes) catch return CacheError.OutOfMemory;
        _.body_bytes_written = satAddU64(_.body_bytes_written, @intCast(bytes.len));
    }

    /// Returns the accumulated body bytes slice.
    pub fn writtenBytes(): []const u8 {
        return _.buffer.asSlice();
    }

    /// Flushes body bytes to disk if in Disk mode (called during commit before publishing metadata).
    pub fn flushToDisk(): void ! CacheError {
        if (_.mode == StorageMode.Disk && _.body_path != null) {
            writeFileSync(_.body_path.?, _.buffer.asSlice());
        }
    }

    /// Cancels an unpublished write and removes any temporary body file on disk.
    pub fn abort(*_) {
        if (_.finished || _.aborted) return;
        _.aborted = true;
        if (_.mode == StorageMode.Disk && _.body_path != null) {
            if (exists(_.body_path.?)) {
                remove(_.body_path.?);
            }
        }
    }

    /// Releases all memory owned by this writer.
    pub fn deinit(*_) {
        if (!_.finished && !_.aborted) {
            _.abort();
        }
        unsafe {
            _.alloc.free(_.key);
            _.alloc.free(_.variant_id);
            _.alloc.free(_.body_name);
            if (_.entry_dir != null) _.alloc.free(_.entry_dir.?);
            if (_.body_path != null) _.alloc.free(_.body_path.?);
        }
        _.buffer.deinit();
    }
}
