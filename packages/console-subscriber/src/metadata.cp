// Metadata registry and incremental RegisterMetadata builder for console-subscriber.

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    MetaId, Location, Metadata, MetadataKind, MetadataLevel,
    NewMetadata, RegisterMetadata,
} from "../../console-api/src/index.cp";

/// Stored tracing callsite metadata entry tracked by `MetadataRegistry`.
pub struct StoredMetadata {
    id: u64 = 0,
    name: []u8 = [],
    target: []u8 = [],
    module_path: []u8 = [],
    file: ([]u8)? = null,
    line: u32? = null,
    column: u32? = null,
    kind: MetadataKind = .Span,
    level: MetadataLevel = .Trace,
    field_names: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    sent_to_live: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = []; }
        if (_.target.len > 0) { unsafe { alloc.free(_.target); } _.target = []; }
        if (_.module_path.len > 0) { unsafe { alloc.free(_.module_path); } _.module_path = []; }
        if (f := _.file) { unsafe { alloc.free(f); } _.file = null; }
        for (fn_name of _.field_names.items) {
            if (fn_name.len > 0) unsafe { alloc.free(fn_name); }
        }
        _.field_names.deinit(alloc);
    }

    pub fn fieldIndex(name: []const u8): u64? {
        for (i of 0.._.field_names.items.len) {
            if (strEq(_.field_names.items[i], name)) {
                return @intCast(i);
            }
        }
        return null;
    }

    pub fn toProtoNewMetadata(alloc: std.mem.Allocator): NewMetadata! {
        let loc: Location? = null;
        if (_.file != null || _.line != null || _.column != null || _.module_path.len > 0) {
            let f_dup: ([]const u8)? = null;
            if (f := _.file) f_dup = unsafe { alloc.dupe(u8, f) }?;
            errdefer if (fd := f_dup) unsafe { alloc.free(fd); }
            let m_dup: ([]const u8)? = null;
            if (_.module_path.len > 0) m_dup = unsafe { alloc.dupe(u8, _.module_path) }?;
            loc = Location.init(f_dup, m_dup, _.line, _.column);
        }
        errdefer if (*l := loc) l.deinit(alloc);

        let meta = Metadata{
            name: unsafe { alloc.dupe(u8, _.name) }?,
            target: unsafe { alloc.dupe(u8, _.target) }?,
            module_path: unsafe { alloc.dupe(u8, _.module_path) }?,
            location: loc,
            kind: @intFromEnum(_.kind),
            level: @intFromEnum(_.level),
        };
        errdefer meta.deinit(alloc);

        for (fn_name of _.field_names.items) {
            meta.field_names.append(alloc, unsafe { alloc.dupe(u8, fn_name) }?)?;
        }

        return NewMetadata{
            id: MetaId.fromU64(_.id),
            metadata: meta,
        };
    }
}

/// Input descriptor for registering a new callsite in `MetadataRegistry`.
pub struct MetadataInput {
    id: u64 = 0,
    name: []const u8 = "",
    target: []const u8 = "",
    module_path: []const u8 = "",
    file: ([]const u8)? = null,
    line: u32? = null,
    column: u32? = null,
    kind: MetadataKind = .Span,
    level: MetadataLevel = .Trace,
    field_names: []const []const u8 = [],
}

/// Deduplicated registry of all tracing metadata seen by `ConsoleLayer`.
/// Supports emitting either incremental metadata batches for live subscribers
/// or full metadata snapshots for newly connected console clients.
pub struct MetadataRegistry {
    entries: std.ArrayList(StoredMetadata) = std.ArrayList(StoredMetadata).empty,
    total_registrations: u64 = 0,
    duplicate_registrations: u64 = 0,

    pub static fn init(): MetadataRegistry {
        return MetadataRegistry{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*e of _.entries.items) e.deinit(alloc);
        _.entries.deinit(alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn contains(meta_id: u64): bool {
        for (e of _.entries.items) {
            if (e.id == meta_id) return true;
        }
        return false;
    }

    pub fn get(*_, meta_id: u64): (*StoredMetadata)? {
        for (i of 0.._.entries.items.len) {
            if (_.entries.items[i].id == meta_id) return &_.entries.items[i];
        }
        return null;
    }

    /// Register a callsite's metadata. Returns `true` if newly added, `false`
    /// if a metadata record with the same ID was already registered.
    pub fn register(*_, alloc: std.mem.Allocator, input: MetadataInput): bool! {
        _.total_registrations += 1;
        if (_.contains(input.id)) {
            _.duplicate_registrations += 1;
            return false;
        }

        let stored = StoredMetadata{
            id: input.id,
            name: unsafe { alloc.dupe(u8, input.name) }?,
            target: unsafe { alloc.dupe(u8, input.target) }?,
            module_path: unsafe { alloc.dupe(u8, input.module_path) }?,
            line: input.line,
            column: input.column,
            kind: input.kind,
            level: input.level,
            sent_to_live: false,
        };
        errdefer stored.deinit(alloc);

        if (f := input.file) {
            stored.file = unsafe { alloc.dupe(u8, f) }?;
        }
        for (fn_name of input.field_names) {
            stored.field_names.append(alloc, unsafe { alloc.dupe(u8, fn_name) }?)?;
        }

        _.entries.append(alloc, stored)?;
        return true;
    }

    /// Count how many metadata entries have not yet been flushed to live watchers.
    pub fn pendingCount(): usize {
        let count: usize = 0;
        for (e of _.entries.items) {
            if (!e.sent_to_live) count += 1;
        }
        return count;
    }

    /// Build a `RegisterMetadata` protobuf message containing only newly
    /// registered metadata since the last flush, marking them as sent.
    pub fn takePendingProto(*_, alloc: std.mem.Allocator): RegisterMetadata! {
        let out = RegisterMetadata{};
        errdefer out.deinit(alloc);
        for (*e of _.entries.items) {
            if (!e.sent_to_live) {
                out.metadata.append(alloc, e.toProtoNewMetadata(alloc)?)?;
                e.sent_to_live = true;
            }
        }
        return out;
    }

    /// Build a complete `RegisterMetadata` protobuf snapshot containing all
    /// registered metadata (for newly connected console clients).
    pub fn buildFullProto(alloc: std.mem.Allocator): RegisterMetadata! {
        let out = RegisterMetadata{};
        errdefer out.deinit(alloc);
        for (e of _.entries.items) {
            out.metadata.append(alloc, e.toProtoNewMetadata(alloc)?)?;
        }
        return out;
    }

    /// Find all metadata IDs matching a target name.
    pub fn findIdsByTarget(alloc: std.mem.Allocator, target: []const u8): ([]u64)! {
        let out: std.ArrayList(u64) = std.ArrayList(u64).empty;
        errdefer out.deinit(alloc);
        for (e of _.entries.items) {
            if (strEq(e.target, target)) {
                out.append(alloc, e.id)?;
            }
        }
        return out.toOwnedSlice(alloc);
    }

    /// Count metadata entries by kind (`Span` vs `Event`).
    pub fn countByKind(kind: MetadataKind): usize {
        let count: usize = 0;
        for (e of _.entries.items) {
            if (e.kind == kind) count += 1;
        }
        return count;
    }
}
