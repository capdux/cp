import { remove, statSize } from "cap:fs";
import {
    AbstractStream,
    EntryType,
    EntryRecord,
    FstreamProps,
    ensureParentDirs,
    makePathRecursive,
    listDirNames,
    statEntryType,
    readLinkAlloc,
    createSymlinkPath
} from "./types.cp";
import { FileWriter } from "./file_stream.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub enum SortMode {
    None,
    AlphaAsc,
    AlphaDesc,
}

pub type EntryFilterFn = *const fn (*const EntryRecord) bool;

fn cmpEntryAsc(ctx: void, a: EntryRecord, b: EntryRecord): bool {
    * = ctx;
    return std.mem.order(u8, a.rel_path, b.rel_path) == std.math.Order.lt;
}

fn cmpEntryDesc(ctx: void, a: EntryRecord, b: EntryRecord): bool {
    * = ctx;
    return std.mem.order(u8, a.rel_path, b.rel_path) == std.math.Order.gt;
}

/// Directory stream reader with sorting, filtering, and recursive traversal
/// (port of fstream/lib/dir-reader.js).
pub struct DirReader {
    allocator: std.mem.Allocator,
    pub base: AbstractStream,
    pub props: FstreamProps,
    pub sort_mode: SortMode = SortMode.AlphaAsc,
    pub filter: EntryFilterFn? = null,
    entries: std.ArrayList(EntryRecord) = std.ArrayList(EntryRecord).empty,
    cursor: usize = 0,
    loaded: bool = false,

    pub static fn init(allocator: std.mem.Allocator, props: FstreamProps): DirReader {
        return DirReader {
            allocator: allocator,
            base: AbstractStream.init(props.path, EntryType.Directory, "DirReader"),
            props: props,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
        _.base.markClosed();
    }

    pub fn setSort(*_, mode: SortMode) {
        _.sort_mode = mode;
    }

    pub fn setFilter(*_, filter_fn: EntryFilterFn?) {
        _.filter = filter_fn;
    }

    fn walkDir(*_, abs_dir: []const u8, rel_prefix: []const u8, depth: usize, recursive: bool): !void {
        if (_.base.aborted) return error.Aborted;
        if (max_d := _.props.max_depth) {
            if (depth > max_d) return;
        }

        const names = try listDirNames(_.allocator, abs_dir);
        defer {
            for (n of names) unsafe { _.allocator.free(n); }
            unsafe { _.allocator.free(names); }
        }

        let local_list = ManagedVec<EntryRecord>.init(_.allocator);

        for (entry_name of names) {
            const child_abs = try std.fs.path.join(_.allocator, &.{ abs_dir, entry_name });
            errdefer { unsafe { _.allocator.free(child_abs); } }
            const child_rel = if (rel_prefix.len == 0)
                try unsafe { _.allocator.dupe(u8, entry_name) }
            else
                try std.fs.path.join(_.allocator, &.{ rel_prefix, entry_name });
            errdefer { unsafe { _.allocator.free(child_rel); } }

            let etype = statEntryType(child_abs, false) catch EntryType.Unsupported;
            let size: u64 = 0;
            let link_target: ([]u8)? = null;

            if (etype == EntryType.File) {
                const sz = statSize(child_abs);
                if (sz > 0) size = @intCast(sz);
            } else if (etype == EntryType.SymbolicLink) {
                link_target = readLinkAlloc(_.allocator, child_abs) catch null;
                if (_.props.follow) {
                    etype = statEntryType(child_abs, true) catch etype;
                    if (etype == EntryType.File) {
                        const sz = statSize(child_abs);
                        if (sz > 0) size = @intCast(sz);
                    }
                }
            }

            let rec = EntryRecord {
                path: child_abs,
                rel_path: child_rel,
                entry_type: etype,
                size: size,
                mode: if (etype == EntryType.Directory) _.props.dir_mode else _.props.mode,
                depth: depth,
                linkpath: link_target,
            };

            if (flt := _.filter) {
                if (!flt(&rec)) {
                    rec.deinit(_.allocator);
                    continue;
                }
            }
            try local_list.push(rec);
        }

        if (_.sort_mode == SortMode.AlphaAsc) {
            std.mem.sort(EntryRecord, local_list.items, {}, cmpEntryAsc);
        } else if (_.sort_mode == SortMode.AlphaDesc) {
            std.mem.sort(EntryRecord, local_list.items, {}, cmpEntryDesc);
        }

        for (rec of local_list.items) {
            try _.entries.append(_.allocator, rec);
            if (recursive && rec.entry_type == EntryType.Directory) {
                try _.walkDir(rec.path, rec.rel_path, depth + 1, true);
            }
        }
    }

    pub fn load(*_, recursive: bool): !usize {
        if (_.loaded) return _.entries.items.len;
        try _.walkDir(_.props.path, "", 0, recursive);
        _.loaded = true;
        _.base.markReady();
        return _.entries.items.len;
    }

    pub fn next(*_): (*const EntryRecord)? {
        if (_.base.paused || _.base.aborted) return null;
        if (_.cursor >= _.entries.items.len) {
            _.base.markEnded();
            return null;
        }
        const ptr = &_.entries.items[_.cursor];
        _.cursor += 1;
        return ptr;
    }

    pub fn reset(*_) {
        _.cursor = 0;
        _.base.ended = false;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn items(): []const EntryRecord {
        return _.entries.items;
    }
}

/// Directory stream writer supporting recursive entry creation and clobber rules
/// (port of fstream/lib/dir-writer.js).
pub struct DirWriter {
    allocator: std.mem.Allocator,
    pub base: AbstractStream,
    pub props: FstreamProps,
    pub files_written: usize = 0,
    pub dirs_created: usize = 0,
    pub links_created: usize = 0,
    pub finished: bool = false,

    pub static fn init(allocator: std.mem.Allocator, props: FstreamProps): DirWriter {
        return DirWriter {
            allocator: allocator,
            base: AbstractStream.init(props.path, EntryType.Directory, "DirWriter"),
            props: props,
        };
    }

    pub fn open(*_): !void {
        if (_.base.aborted) return error.Aborted;
        try makePathRecursive(_.props.path);
        _.base.markReady();
    }

    pub fn addDir(*_, rel_path: []const u8): !void {
        if (_.base.aborted) return error.Aborted;
        if (_.finished) return error.AlreadyEnded;
        if (!_.base.ready) try _.open();
        const full = try std.fs.path.join(_.allocator, &.{ _.props.path, rel_path });
        defer { unsafe { _.allocator.free(full); } }
        try makePathRecursive(full);
        _.dirs_created += 1;
    }

    pub fn addFile(*_, rel_path: []const u8, contents: []const u8): !void {
        if (_.base.aborted) return error.Aborted;
        if (_.finished) return error.AlreadyEnded;
        if (!_.base.ready) try _.open();
        const full = try std.fs.path.join(_.allocator, &.{ _.props.path, rel_path });
        defer { unsafe { _.allocator.free(full); } }
        try ensureParentDirs(full);
        let fw = FileWriter.init(FstreamProps {
            path: full,
            entry_type: EntryType.File,
            clobber: _.props.clobber,
        });
        defer fw.deinit();
        try fw.end(contents);
        _.files_written += 1;
    }

    pub fn addSymlink(*_, rel_path: []const u8, target: []const u8): !void {
        if (_.base.aborted) return error.Aborted;
        if (_.finished) return error.AlreadyEnded;
        if (!_.base.ready) try _.open();
        const full = try std.fs.path.join(_.allocator, &.{ _.props.path, rel_path });
        defer { unsafe { _.allocator.free(full); } }
        try ensureParentDirs(full);
        if (_.props.clobber) {
            const ex: EntryType? = statEntryType(full, false) catch null;
            if (ex != null) remove(full);
        }
        try createSymlinkPath(_.allocator, target, full);
        _.links_created += 1;
    }

    pub fn end(*_) {
        _.finished = true;
        _.base.markEnded();
        _.base.markClosed();
    }

    pub fn deinit(*_) {
        _.base.markClosed();
    }
}
