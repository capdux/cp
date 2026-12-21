import {
    AbstractStream,
    EntryType,
    EntryRecord,
    FstreamProps,
    statEntryType
} from "./types.cp";
import { StreamCollector } from "./collect.cp";
import { FileReader, FileWriter } from "./file_stream.cp";
import { DirReader, DirWriter, SortMode, EntryFilterFn } from "./dir_stream.cp";
import { LinkReader, LinkWriter, SocketReader } from "./link_stream.cp";
const std = @import("std");

/// Deferred-type reader that inspects the target path on demand and proxies to
/// FileReader, DirReader, LinkReader, or SocketReader (port of fstream/lib/proxy-reader.js).
pub struct ProxyReader {
    allocator: std.mem.Allocator,
    pub base: AbstractStream,
    pub props: FstreamProps,
    pub resolved_type: EntryType? = null,

    pub static fn init(allocator: std.mem.Allocator, props: FstreamProps): ProxyReader {
        return ProxyReader {
            allocator: allocator,
            base: AbstractStream.init(props.path, props.entry_type orelse EntryType.Unsupported, "ProxyReader"),
            props: props,
        };
    }

    pub fn resolve(*_): !EntryType {
        if (rt := _.resolved_type) return rt;
        const detected = _.props.entry_type orelse try statEntryType(_.props.path, _.props.follow);
        _.resolved_type = detected;
        _.base.entry_type = detected;
        _.base.markReady();
        return detected;
    }

    pub fn asFileReader(*_): !FileReader {
        const t = try _.resolve();
        if (t != EntryType.File) return error.TypeMismatch;
        return FileReader.init(_.allocator, _.props);
    }

    pub fn asDirReader(*_): !DirReader {
        const t = try _.resolve();
        if (t != EntryType.Directory) return error.TypeMismatch;
        return DirReader.init(_.allocator, _.props);
    }

    pub fn asLinkReader(*_): !LinkReader {
        const t = try _.resolve();
        if (t != EntryType.SymbolicLink && t != EntryType.Link) return error.TypeMismatch;
        return LinkReader.init(_.allocator, _.props);
    }

    pub fn asSocketReader(*_): !SocketReader {
        const t = try _.resolve();
        if (t != EntryType.Socket) return error.TypeMismatch;
        return SocketReader.init(_.props);
    }

    pub fn abort(*_) {
        _.base.abort();
    }
}

/// Deferred-type writer that buffers chunks/entries until flushed to a concrete
/// FileWriter, DirWriter, or LinkWriter (port of fstream/lib/proxy-writer.js).
pub struct ProxyWriter {
    allocator: std.mem.Allocator,
    pub base: AbstractStream,
    pub props: FstreamProps,
    collector: StreamCollector,
    pub flushed: bool = false,

    pub static fn init(allocator: std.mem.Allocator, props: FstreamProps): ProxyWriter {
        const et = props.entry_type orelse EntryType.File;
        return ProxyWriter {
            allocator: allocator,
            base: AbstractStream.init(props.path, et, "ProxyWriter"),
            props: props,
            collector: StreamCollector.init(allocator, props.path, et),
        };
    }

    pub fn deinit(*_) {
        _.collector.deinit();
        _.base.markClosed();
    }

    pub fn write(*_, data: []const u8): !void {
        if (_.base.aborted) return error.Aborted;
        if (_.flushed) return error.AlreadyEnded;
        try _.collector.pushData(data);
    }

    pub fn addEntry(*_, entry: *const EntryRecord): !void {
        if (_.base.aborted) return error.Aborted;
        if (_.flushed) return error.AlreadyEnded;
        try _.collector.pushEntry(entry);
    }

    pub fn end(*_): !void {
        if (_.base.aborted) return error.Aborted;
        if (_.flushed) return;
        _.collector.markEnd();

        const target_type = _.props.entry_type orelse EntryType.File;
        switch (target_type) {
            EntryType.File => {
                const payload = try _.collector.drainAllData(_.allocator);
                defer { unsafe { _.allocator.free(payload); } }
                let fw = FileWriter.init(_.props);
                defer fw.deinit();
                try fw.end(payload);
            },
            EntryType.Directory => {
                let dw = DirWriter.init(_.allocator, _.props);
                defer dw.deinit();
                try dw.open();
                while (entry := _.collector.popEntry()) {
                    let owned_entry = entry;
                    defer owned_entry.deinit(_.allocator);
                    if (owned_entry.entry_type == EntryType.Directory) {
                        try dw.addDir(owned_entry.rel_path);
                    } else if (owned_entry.entry_type == EntryType.SymbolicLink) {
                        if (lp := owned_entry.linkpath) {
                            try dw.addSymlink(owned_entry.rel_path, lp);
                        }
                    }
                }
                dw.end();
            },
            EntryType.SymbolicLink, EntryType.Link => {
                let lw = LinkWriter.init(_.props);
                try lw.end();
            },
            else => return error.UnsupportedType,
        }
        _.flushed = true;
        _.base.markReady();
        _.base.markEnded();
        _.base.markClosed();
    }

    pub fn bufferedBytes(): usize {
        return _.collector.total_bytes;
    }

    pub fn bufferedEntries(): usize {
        return _.collector.entryCount();
    }
}

pub struct PipeStats {
    pub files_copied: usize = 0,
    pub dirs_created: usize = 0,
    pub links_created: usize = 0,
    pub bytes_copied: u64 = 0,
}

/// Pipes a single file from FileReader to FileWriter in streaming chunks.
pub fn pipeFile(allocator: std.mem.Allocator, src_path: []const u8, dst_path: []const u8, buffer_size: usize): !u64 {
    let reader = FileReader.init(allocator, FstreamProps {
        path: src_path,
        entry_type: EntryType.File,
        buffer_size: if (buffer_size > 0) buffer_size else 65536,
    });
    defer reader.deinit();
    try reader.open();

    let writer = FileWriter.init(FstreamProps {
        path: dst_path,
        entry_type: EntryType.File,
        clobber: true,
    });
    defer writer.deinit();
    try writer.open();

    while (true) {
        const maybe_chunk = try reader.readChunk(allocator);
        if (chunk := maybe_chunk) {
            defer { unsafe { allocator.free(chunk); } }
            * = try writer.write(chunk);
        } else {
            break;
        }
    }
    try writer.end(null);
    return writer.bytes_written;
}

/// Pipes an entire directory tree from DirReader to DirWriter (port of Reader.pipe(Writer)).
pub fn pipeDirectory(
    allocator: std.mem.Allocator,
    src_dir: []const u8,
    dst_dir: []const u8,
    sort_mode: SortMode,
    filter: EntryFilterFn?,
): !PipeStats {
    let dr = DirReader.init(allocator, FstreamProps {
        path: src_dir,
        entry_type: EntryType.Directory,
    });
    defer dr.deinit();
    dr.setSort(sort_mode);
    dr.setFilter(filter);
    * = try dr.load(true);

    let dw = DirWriter.init(allocator, FstreamProps {
        path: dst_dir,
        entry_type: EntryType.Directory,
        clobber: true,
    });
    defer dw.deinit();
    try dw.open();

    let stats = PipeStats {};
    while (rec := dr.next()) {
        switch (rec.entry_type) {
            EntryType.Directory => {
                try dw.addDir(rec.rel_path);
                stats.dirs_created += 1;
            },
            EntryType.File => {
                const full_dst = try std.fs.path.join(allocator, &.{ dst_dir, rec.rel_path });
                defer { unsafe { allocator.free(full_dst); } }
                const n = try pipeFile(allocator, rec.path, full_dst, 65536);
                stats.files_copied += 1;
                stats.bytes_copied += n;
            },
            EntryType.SymbolicLink => {
                if (lp := rec.linkpath) {
                    try dw.addSymlink(rec.rel_path, lp);
                    stats.links_created += 1;
                }
            },
            else => {},
        }
    }
    dw.end();
    return stats;
}
