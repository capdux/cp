// packages/memfs/src/dirent.cp
// Directory entry (Dirent) and directory stream iterator (Dir) for opendirSync / readdirSync
// Migrated from @jsonjoy.com/fs-node/lib/Dirent.js & Dir.js

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    S_IFMT,
    S_IFREG,
    S_IFDIR,
    S_IFLNK,
    S_IFCHR,
    S_IFBLK,
    S_IFIFO,
    S_IFSOCK,
    SEP,
    Encoding,
} from "./constants.cp";
import { FsError } from "./errors.cp";
import { encodeBytes } from "./path_util.cp";

/// Directory entry returned by `readdirSync(..., { withFileTypes: true })` and `Dir.readSync()`
pub struct Dirent {
    pub name: []u8,
    pub parent_path: []u8,
    pub mode: u32,
    pub ino: u64,

    /// Build a Dirent from entry name, parent path, mode, inode, and optional encoding
    pub static fn init(
        alloc: std.mem.Allocator,
        raw_name: []const u8,
        parent_path: []const u8,
        mode: u32,
        ino: u64,
        enc: Encoding,
    ): Dirent! {
        const encoded_name = try encodeBytes(alloc, raw_name, enc);
        errdefer { unsafe { alloc.free(encoded_name); } }
        const owned_parent = try unsafe { alloc.dupe(u8, parent_path) };
        return Dirent{
            .name = encoded_name,
            .parent_path = owned_parent,
            .mode = mode,
            .ino = ino,
        };
    }

    /// Clone a Dirent (allocates fresh copies of name and parent_path)
    pub fn clone(alloc: std.mem.Allocator): Dirent! {
        const name_copy = try unsafe { alloc.dupe(u8, _.name) };
        errdefer { unsafe { alloc.free(name_copy); } }
        const parent_copy = try unsafe { alloc.dupe(u8, _.parent_path) };
        return Dirent{
            .name = name_copy,
            .parent_path = parent_copy,
            .mode = _.mode,
            .ino = _.ino,
        };
    }

    /// Release heap memory owned by this Dirent
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.parent_path); }
        _.name = &.{};
        _.parent_path = &.{};
    }

    fn checkModeProperty(prop: u32): bool {
        return (_.mode & S_IFMT) == prop;
    }

    pub fn isDirectory(): bool {
        return _.checkModeProperty(S_IFDIR);
    }

    pub fn isFile(): bool {
        return _.checkModeProperty(S_IFREG);
    }

    pub fn isBlockDevice(): bool {
        return _.checkModeProperty(S_IFBLK);
    }

    pub fn isCharacterDevice(): bool {
        return _.checkModeProperty(S_IFCHR);
    }

    pub fn isSymbolicLink(): bool {
        return _.checkModeProperty(S_IFLNK);
    }

    pub fn isFIFO(): bool {
        return _.checkModeProperty(S_IFIFO);
    }

    pub fn isSocket(): bool {
        return _.checkModeProperty(S_IFSOCK);
    }

    /// Construct the full path (`parent_path + "/" + name`)
    pub fn fullPath(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice(_.parent_path);
        if (_.parent_path.len == 0 || _.parent_path[_.parent_path.len - 1] != SEP) {
            try out.appendByte(SEP);
        }
        try out.appendSlice(_.name);
        return out.toOwnedSlice();
    }
}

/// Free a list of Dirent values
pub fn freeDirentList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(Dirent)) {
    for (i of 0..list.items.len) {
        list.items[i].deinit(alloc);
    }
    list.deinit(alloc);
}

/// Directory stream returned by `opendirSync()`, mirroring Node.js `fs.Dir`
pub struct Dir {
    pub path: []u8,
    pub entries: std.ArrayListUnmanaged(Dirent),
    pub cursor: usize,
    pub closed: bool,
    pub buffer_size: usize,

    /// Initialize a Dir stream from a snapshot of directory entries
    pub static fn init(
        alloc: std.mem.Allocator,
        dir_path: []const u8,
        entries: std.ArrayListUnmanaged(Dirent),
        buffer_size: usize,
    ): Dir! {
        const owned_path = try unsafe { alloc.dupe(u8, dir_path) };
        return Dir{
            .path = owned_path,
            .entries = entries,
            .cursor = 0,
            .closed = false,
            .buffer_size = if (buffer_size == 0) 32 else buffer_size,
        };
    }

    /// Free all resources owned by this Dir
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        _.path = &.{};
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit(alloc);
        }
        _.entries.deinit(alloc);
        _.closed = true;
    }

    /// Read the next Dirent synchronously, returning null when exhausted.
    /// Returns `FsError.EBADF` if the directory stream has already been closed.
    pub fn readSync(*_, alloc: std.mem.Allocator): (Dirent?)! {
        if (_.closed) {
            return FsError.EBADF;
        }
        if (_.cursor >= _.entries.items.len) {
            return null;
        }
        const entry = try _.entries.items[_.cursor].clone(alloc);
        _.cursor += 1;
        return entry;
    }

    /// Peek at the next entry without advancing the cursor
    pub fn peek(*_): (&Dirent)? {
        if (_.closed || _.cursor >= _.entries.items.len) {
            return null;
        }
        return &_.entries.items[_.cursor];
    }

    /// Close the directory stream
    pub fn closeSync(*_): void! {
        if (_.closed) {
            return FsError.EBADF;
        }
        _.closed = true;
    }

    /// Reset cursor back to the first entry (if still open)
    pub fn rewind(*_): void! {
        if (_.closed) {
            return FsError.EBADF;
        }
        _.cursor = 0;
    }

    /// Number of remaining unread entries
    pub fn remaining(): usize {
        if (_.closed || _.cursor >= _.entries.items.len) {
            return 0;
        }
        return _.entries.items.len - _.cursor;
    }

    /// Total number of entries in this directory snapshot
    pub fn totalCount(): usize {
        return _.entries.items.len;
    }

    /// Check if this Dir stream is closed
    pub fn isClosed(): bool {
        return _.closed;
    }
}
