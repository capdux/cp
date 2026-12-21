import { remove } from "cap:fs";
import {
    AbstractStream,
    EntryType,
    FstreamProps,
    ensureParentDirs,
    statEntryType,
    readLinkAlloc,
    createSymlinkPath,
    createHardlinkPath
} from "./types.cp";
const std = @import("std");

/// Symlink stream reader (port of fstream/lib/link-reader.js).
pub struct LinkReader {
    allocator: std.mem.Allocator,
    pub base: AbstractStream,
    pub props: FstreamProps,
    pub resolved_target: ([]u8)? = null,

    pub static fn init(allocator: std.mem.Allocator, props: FstreamProps): LinkReader {
        return LinkReader {
            allocator: allocator,
            base: AbstractStream.init(props.path, EntryType.SymbolicLink, "LinkReader"),
            props: props,
        };
    }

    pub fn deinit(*_) {
        if (t := _.resolved_target) {
            unsafe { _.allocator.free(t); }
            _.resolved_target = null;
        }
        _.base.markClosed();
    }

    pub fn readLink(*_): ![]const u8 {
        if (_.base.aborted) return error.Aborted;
        if (existing := _.resolved_target) return existing;

        const owned = try readLinkAlloc(_.allocator, _.props.path);
        _.resolved_target = owned;
        _.base.linkpath = owned;
        _.base.markReady();
        _.base.markEnded();
        return owned;
    }

    pub fn abort(*_) {
        _.base.abort();
    }
}

/// Symlink / hardlink stream writer (port of fstream/lib/link-writer.js).
pub struct LinkWriter {
    pub base: AbstractStream,
    pub props: FstreamProps,
    pub created: bool = false,

    pub static fn init(props: FstreamProps): LinkWriter {
        const et = props.entry_type orelse EntryType.SymbolicLink;
        let base = AbstractStream.init(props.path, et, "LinkWriter");
        base.linkpath = props.linkpath;
        return LinkWriter {
            base: base,
            props: props,
        };
    }

    pub fn writeLink(*_): !void {
        if (_.base.aborted) return error.Aborted;
        const target = _.props.linkpath orelse return error.MissingLinkpath;
        try ensureParentDirs(_.props.path);

        if (_.props.clobber) {
            const ex: EntryType? = statEntryType(_.props.path, false) catch null;
            if (ex != null) remove(_.props.path);
        }

        if (_.base.entry_type == EntryType.Link) {
            try createHardlinkPath(std.heap.page_allocator, target, _.props.path);
        } else {
            try createSymlinkPath(std.heap.page_allocator, target, _.props.path);
        }
        _.created = true;
        _.base.markReady();
        _.base.markEnded();
        _.base.markClosed();
    }

    pub fn end(*_): !void {
        if (!_.created) try _.writeLink();
    }

    pub fn abort(*_) {
        _.base.abort();
    }
}

/// Unix domain socket metadata reader (port of fstream/lib/socket-reader.js).
pub struct SocketReader {
    pub base: AbstractStream,
    pub props: FstreamProps,

    pub static fn init(props: FstreamProps): SocketReader {
        return SocketReader {
            base: AbstractStream.init(props.path, EntryType.Socket, "SocketReader"),
            props: props,
        };
    }

    pub fn read(*_) {
        if (_.base.aborted) return;
        _.base.markReady();
        _.base.markEnded();
        _.base.markClosed();
    }

    pub fn abort(*_) {
        _.base.abort();
    }
}
