// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-opfs/src/catalog.rs | Synced: 2026-12-03
// Persistent OPFS origin catalog:
//   - Maps virtual directory tree entries to internal object/backing IDs, size, ctime/mtime, and quota usage
//   - Binary serialization with magic ("CPOC"), version, FNV-1a 64-bit checksum, and structural validation
//   - Atomic persistence via .catalog.tmp + sync + rename -> catalog.meta

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists, readFileSync, rename, remove } from "cap:fs";
import { OpfsError, EntryKind, DirectoryEntry } from "./types.cp";
import { validateName, OpfsPath } from "./path.cp";

pub const ROOT_ENTRY_ID: u64 = 0;
pub const CATALOG_MAGIC: [4]u8 = ['C', 'P', 'O', 'C'];
pub const CATALOG_VERSION: u32 = 1;
pub const CATALOG_FILE_NAME: []const u8 = "catalog.meta";
pub const CATALOG_TMP_NAME: []const u8 = ".catalog.tmp";

// Header layout:
//   [0..4]   magic ("CPOC")
//   [4..8]   version (u32 LE)
//   [8..16]  checksum (u64 LE, FNV-1a over payload [16..])
// Payload layout:
//   next_entry_id: u64 LE
//   next_backing_id: u64 LE
//   next_version_id: u64 LE
//   used_bytes: u64 LE
//   entry_count: u32 LE
//   entries[entry_count]:
//     id: u64 LE
//     parent_id: u64 LE
//     kind: u8
//     has_backing: u8
//     backing_id: u64 LE
//     version_id: u64 LE
//     size: u64 LE
//     ctime_ms: i64 LE
//     mtime_ms: i64 LE
//     name_len: u32 LE
//     name: [name_len]u8
const HEADER_SIZE: usize = 16;
const PAYLOAD_META_SIZE: usize = 36;
const ENTRY_FIXED_SIZE: usize = 62;

pub struct CatalogEntry {
    pub id: u64 = 0,
    pub parent_id: u64 = 0,
    pub name: []u8 = "",
    pub kind: EntryKind = EntryKind.File,
    pub has_backing: bool = false,
    pub backing_id: u64 = 0,
    pub version_id: u64 = 0,
    pub size: u64 = 0,
    pub ctime_ms: i64 = 0,
    pub mtime_ms: i64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            unsafe {
                alloc.free(_.name);
            }
        }
        _.name = "";
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CreatedEntry {
    pub entry_id: u64 = 0,
    pub has_backing: bool = false,
    pub backing_id: u64 = 0,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MoveOutcome {
    pub replaced: bool = false,
    pub replaced_backing_id: u64 = 0,
    pub replaced_size: u64 = 0,
}

pub fn nowMs(): i64 {
    if (@import("builtin").os.tag == .linux) {
        let ts: std.os.linux.timespec = undefined;
        const rc = std.os.linux.clock_gettime(.REALTIME, &ts);
        if (rc == 0) {
            return @as(i64, @intCast(ts.sec)) * 1000 + @divTrunc(@as(i64, @intCast(ts.nsec)), 1_000_000);
        }
        return 0;
    }
    let ts: std.c.timespec = undefined;
    if (std.c.clock_gettime(.REALTIME, &ts) == 0) {
        return @as(i64, @intCast(ts.sec)) * 1000 + @divTrunc(@as(i64, @intCast(ts.nsec)), 1_000_000);
    }
    return 0;
}

fn fnv1a64(data: []const u8): u64 {
    let h: u64 = 0xcbf29ce484222325;
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        h ^= @as(u64, data[i]);
        h = h *% 0x100000001b3;
    }
    return h;
}

fn putU32Le(buf: []u8, pos: usize, val: u32) {
    buf[pos] = @truncate(val);
    buf[pos + 1] = @truncate(val >> 8);
    buf[pos + 2] = @truncate(val >> 16);
    buf[pos + 3] = @truncate(val >> 24);
}

fn putU64Le(buf: []u8, pos: usize, val: u64) {
    buf[pos] = @truncate(val);
    buf[pos + 1] = @truncate(val >> 8);
    buf[pos + 2] = @truncate(val >> 16);
    buf[pos + 3] = @truncate(val >> 24);
    buf[pos + 4] = @truncate(val >> 32);
    buf[pos + 5] = @truncate(val >> 40);
    buf[pos + 6] = @truncate(val >> 48);
    buf[pos + 7] = @truncate(val >> 56);
}

fn getU32Le(buf: []const u8, pos: usize): u32 {
    return @as(u32, buf[pos]) |
        (@as(u32, buf[pos + 1]) << 8) |
        (@as(u32, buf[pos + 2]) << 16) |
        (@as(u32, buf[pos + 3]) << 24);
}

fn getU64Le(buf: []const u8, pos: usize): u64 {
    return @as(u64, buf[pos]) |
        (@as(u64, buf[pos + 1]) << 8) |
        (@as(u64, buf[pos + 2]) << 16) |
        (@as(u64, buf[pos + 3]) << 24) |
        (@as(u64, buf[pos + 4]) << 32) |
        (@as(u64, buf[pos + 5]) << 40) |
        (@as(u64, buf[pos + 6]) << 48) |
        (@as(u64, buf[pos + 7]) << 56);
}

fn hexDigitVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

/// Build the backing blob path: `<blobs_root>/b_<16-hex>.bin`.
pub fn formatBackingPath(alloc: std.mem.Allocator, blobs_root: []const u8, backing_id: u64): []u8! {
    const hex_chars = "0123456789abcdef";
    // "<blobs_root>/b_<16-hex>.bin"
    const total = blobs_root.len + 1 + 2 + 16 + 4;
    let out = unsafe { alloc.alloc(u8, total) } catch return OpfsError.OutOfMemory;
    std.mem.copyForwards(u8, out[0..blobs_root.len], blobs_root);
    let pos: usize = blobs_root.len;
    out[pos] = '/';
    pos += 1;
    out[pos] = 'b';
    out[pos + 1] = '_';
    pos += 2;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        const shift: u6 = @intCast((15 - i) * 4);
        const idx: usize = @intCast((backing_id >> shift) & 0xF);
        out[pos + i] = hex_chars[idx];
    }
    pos += 16;
    std.mem.copyForwards(u8, out[pos .. pos + 4], ".bin");
    return out;
}

/// Parse a backing file basename `"b_<16-hex>.bin"` into its backing_id.
pub fn parseBackingFileName(name: []const u8): u64? {
    if (name.len != 22) return null;
    if (!std.mem.startsWith(u8, name, "b_")) return null;
    if (!std.mem.endsWith(u8, name, ".bin")) return null;
    let id: u64 = 0;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        const d = hexDigitVal(name[2 + i]) orelse return null;
        id = (id << 4) | @as(u64, d);
    }
    return id;
}

fn joinPath(alloc: std.mem.Allocator, dir: []const u8, file: []const u8): []u8! {
    let out = OwnedBytes.init(alloc);
    out.reserve(dir.len + 1 + file.len) catch return OpfsError.OutOfMemory;
    out.appendSlice(dir) catch return OpfsError.OutOfMemory;
    out.appendByte('/') catch return OpfsError.OutOfMemory;
    out.appendSlice(file) catch return OpfsError.OutOfMemory;
    return out.toOwnedSlice() catch return OpfsError.OutOfMemory;
}

pub struct Catalog {
    pub alloc: std.mem.Allocator,
    pub next_entry_id: u64 = 1,
    pub next_backing_id: u64 = 1,
    pub next_version_id: u64 = 1,
    pub used_bytes: u64 = 0,
    pub entries: ManagedVec<CatalogEntry> = undefined,

    pub static fn init(alloc: std.mem.Allocator, now_ms: i64): Catalog! {
        let cat = Catalog {
            alloc: alloc,
            next_entry_id: 1,
            next_backing_id: 1,
            next_version_id: 1,
            used_bytes: 0,
            entries: ManagedVec<CatalogEntry>.init(alloc),
        };
        cat.entries.push(CatalogEntry {
            id: ROOT_ENTRY_ID,
            parent_id: ROOT_ENTRY_ID,
            name: "",
            kind: EntryKind.Directory,
            has_backing: false,
            backing_id: 0,
            version_id: 0,
            size: 0,
            ctime_ms: now_ms,
            mtime_ms: now_ms,
        }) catch return OpfsError.OutOfMemory;
        return cat;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit(_.alloc);
        }
        _.entries.deinit();
    }

    pub fn findIndex(id: u64): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (_.entries.items[i].id == id) return i;
        }
        return null;
    }

    pub fn entry(id: u64): CatalogEntry! {
        const idx = _.findIndex(id) orelse return OpfsError.CorruptCatalog;
        return _.entries.items[idx];
    }

    pub fn entryMut(*_, id: u64): (*CatalogEntry)! {
        const idx = _.findIndex(id) orelse return OpfsError.CorruptCatalog;
        return &_.entries.items[idx];
    }

    pub fn childId(parent_id: u64, name: []const u8): u64? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.id != ROOT_ENTRY_ID && e.parent_id == parent_id && std.mem.eql(u8, e.name, name)) {
                return e.id;
            }
        }
        return null;
    }

    pub fn hasChildren(parent_id: u64): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.id != ROOT_ENTRY_ID && e.parent_id == parent_id) {
                return true;
            }
        }
        return false;
    }

    pub fn hasBackingId(backing_id: u64): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.has_backing && e.backing_id == backing_id) {
                return true;
            }
        }
        return false;
    }

    pub fn resolve(path: *const OpfsPath): u64! {
        let current: u64 = ROOT_ENTRY_ID;
        let i: usize = 0;
        while (i < path.components.items.len) : (i += 1) {
            const comp = path.components.items[i];
            current = _.childId(current, comp) orelse return OpfsError.NotFoundError;
        }
        return current;
    }

    pub fn resolveKind(path: *const OpfsPath, expected: EntryKind): u64! {
        const id = _.resolve(path)?;
        const e = _.entry(id)?;
        if (e.kind != expected) return OpfsError.TypeMismatchError;
        return id;
    }

    pub fn listDirectoryEntries(alloc: std.mem.Allocator, parent_id: u64): ([]DirectoryEntry)! {
        const parent = _.entry(parent_id)?;
        if (parent.kind != EntryKind.Directory) return OpfsError.TypeMismatchError;

        let list = ManagedVec<DirectoryEntry>.init(alloc);
        errdefer {
            let j: usize = 0;
            while (j < list.items.len) : (j += 1) {
                list.items[j].deinit(alloc);
            }
            list.deinit();
        }

        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.id != ROOT_ENTRY_ID && e.parent_id == parent_id) {
                const dup = unsafe { alloc.dupe(u8, e.name) } catch return OpfsError.OutOfMemory;
                list.push(DirectoryEntry {
                    name: dup,
                    kind: e.kind,
                }) catch {
                    unsafe {
                        alloc.free(dup);
                    }
                    return OpfsError.OutOfMemory;
                };
            }
        }

        // Deterministic lexicographical ordering by entry name.
        let a: usize = 0;
        while (a < list.items.len) : (a += 1) {
            let b: usize = a + 1;
            while (b < list.items.len) : (b += 1) {
                if (std.mem.order(u8, list.items[b].name, list.items[a].name) == .lt) {
                    const tmp = list.items[a];
                    list.items[a] = list.items[b];
                    list.items[b] = tmp;
                }
            }
        }

        const out = unsafe { alloc.dupe(DirectoryEntry, list.asSlice()) } catch return OpfsError.OutOfMemory;
        list.deinit();
        return out;
    }

    pub fn takeBackingId(*_): u64 {
        const id = if (_.next_backing_id == 0) 1 else _.next_backing_id;
        _.next_backing_id = id + 1;
        return id;
    }

    pub fn takeVersionId(*_): u64 {
        const id = if (_.next_version_id == 0) 1 else _.next_version_id;
        _.next_version_id = id + 1;
        return id;
    }

    pub fn takeEntryId(*_): u64 {
        const id = if (_.next_entry_id == 0) 1 else _.next_entry_id;
        _.next_entry_id = id + 1;
        return id;
    }

    pub fn createEntry(
        *_,
        parent_id: u64,
        name: []const u8,
        kind: EntryKind,
        now_ms: i64,
    ): CreatedEntry! {
        validateName(name)?;
        const parent = _.entry(parent_id)?;
        if (parent.kind != EntryKind.Directory) return OpfsError.TypeMismatchError;
        if (_.childId(parent_id, name) != null) return OpfsError.InvalidModificationError;

        const name_dup = unsafe { _.alloc.dupe(u8, name) } catch return OpfsError.OutOfMemory;
        errdefer {
            unsafe {
                _.alloc.free(name_dup);
            }
        }

        const entry_id = _.takeEntryId();
        let has_backing = false;
        let backing_id: u64 = 0;
        let version_id: u64 = 0;
        if (kind == EntryKind.File) {
            has_backing = true;
            backing_id = _.takeBackingId();
            version_id = _.takeVersionId();
        }

        _.entries.push(CatalogEntry {
            id: entry_id,
            parent_id: parent_id,
            name: name_dup,
            kind: kind,
            has_backing: has_backing,
            backing_id: backing_id,
            version_id: version_id,
            size: 0,
            ctime_ms: now_ms,
            mtime_ms: now_ms,
        }) catch return OpfsError.OutOfMemory;

        return CreatedEntry {
            entry_id: entry_id,
            has_backing: has_backing,
            backing_id: backing_id,
        };
    }

    pub fn replaceFileBacking(
        *_,
        entry_id: u64,
        new_backing_id: u64,
        new_size: u64,
        now_ms: i64,
    ): u64! {
        const new_ver = _.takeVersionId();
        const e = _.entryMut(entry_id)?;
        if (e.kind != EntryKind.File || !e.has_backing) return OpfsError.TypeMismatchError;
        const old_backing_id = e.backing_id;
        e.backing_id = new_backing_id;
        e.version_id = new_ver;
        e.size = new_size;
        e.mtime_ms = now_ms;
        * = _.recomputeUsage();
        return old_backing_id;
    }

    pub fn recordInPlaceMutation(*_, entry_id: u64, new_size: u64, now_ms: i64): void! {
        const new_ver = _.takeVersionId();
        const e = _.entryMut(entry_id)?;
        if (e.kind != EntryKind.File || !e.has_backing) return OpfsError.TypeMismatchError;
        e.version_id = new_ver;
        e.size = new_size;
        e.mtime_ms = now_ms;
        * = _.recomputeUsage();
    }

    /// Move or rename a file entry to `(dest_parent_id, new_name)`.
    /// Atomically overwrites an existing target file; rejects overwriting a directory.
    pub fn moveFileEntry(
        *_,
        entry_id: u64,
        dest_parent_id: u64,
        new_name: []const u8,
        now_ms: i64,
    ): MoveOutcome! {
        if (entry_id == ROOT_ENTRY_ID) return OpfsError.InvalidModificationError;
        validateName(new_name)?;

        const src = _.entry(entry_id)?;
        if (src.kind != EntryKind.File) return OpfsError.TypeMismatchError;
        const dest_parent = _.entry(dest_parent_id)?;
        if (dest_parent.kind != EntryKind.Directory) return OpfsError.TypeMismatchError;

        let outcome = MoveOutcome {};

        // Check if destination already has an entry with `new_name`.
        if (existing_id := _.childId(dest_parent_id, new_name)) {
            if (existing_id == entry_id) {
                return outcome;
            }
            const existing = _.entry(existing_id)?;
            if (existing.kind != EntryKind.File) {
                return OpfsError.TypeMismatchError;
            }
            outcome.replaced = existing.has_backing;
            outcome.replaced_backing_id = existing.backing_id;
            outcome.replaced_size = existing.size;

            const rem_idx = _.findIndex(existing_id) orelse return OpfsError.CorruptCatalog;
            _.entries.items[rem_idx].deinit(_.alloc);
            * = _.entries.swapRemove(rem_idx);
        }

        const new_name_dup = unsafe { _.alloc.dupe(u8, new_name) } catch return OpfsError.OutOfMemory;
        const src_mut = _.entryMut(entry_id)?;
        if (src_mut.name.len > 0) {
            unsafe {
                _.alloc.free(src_mut.name);
            }
        }
        src_mut.name = new_name_dup;
        src_mut.parent_id = dest_parent_id;
        src_mut.mtime_ms = now_ms;
        * = _.recomputeUsage();
        return outcome;
    }

    pub fn removeEntryById(*_, entry_id: u64): bool {
        if (entry_id == ROOT_ENTRY_ID) return false;
        const idx = _.findIndex(entry_id) orelse return false;
        _.entries.items[idx].deinit(_.alloc);
        * = _.entries.swapRemove(idx);
        * = _.recomputeUsage();
        return true;
    }

    /// Remove an entry and all its descendants, returning all backing IDs to delete from disk.
    pub fn removeSubtree(*_, root_id: u64, alloc: std.mem.Allocator): ([]u64)! {
        if (root_id == ROOT_ENTRY_ID) return OpfsError.InvalidModificationError;

        let to_remove = ManagedVec<u64>.init(alloc);
        defer to_remove.deinit();
        to_remove.push(root_id) catch return OpfsError.OutOfMemory;

        let scan: usize = 0;
        while (scan < to_remove.items.len) : (scan += 1) {
            const cur_id = to_remove.items[scan];
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                const e = _.entries.items[i];
                if (e.id != ROOT_ENTRY_ID && e.parent_id == cur_id) {
                    to_remove.push(e.id) catch return OpfsError.OutOfMemory;
                }
            }
        }

        let backing_ids = ManagedVec<u64>.init(alloc);
        defer backing_ids.deinit();

        let k: usize = 0;
        while (k < to_remove.items.len) : (k += 1) {
            const target_id = to_remove.items[k];
            if (idx := _.findIndex(target_id)) {
                const e = _.entries.items[idx];
                if (e.has_backing) {
                    backing_ids.push(e.backing_id) catch return OpfsError.OutOfMemory;
                }
                _.entries.items[idx].deinit(_.alloc);
                * = _.entries.swapRemove(idx);
            }
        }

        * = _.recomputeUsage();
        return unsafe { alloc.dupe(u64, backing_ids.asSlice()) } catch return OpfsError.OutOfMemory;
    }

    pub fn recomputeUsage(*_): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.id != ROOT_ENTRY_ID && e.kind == EntryKind.File) {
                total += e.size;
            }
        }
        _.used_bytes = total;
        return total;
    }

    fn validateParentChain(start_id: u64): void! {
        let current = start_id;
        let steps: usize = 0;
        const max_steps = _.entries.items.len + 1;
        while (current != ROOT_ENTRY_ID) {
            steps += 1;
            if (steps > max_steps) return OpfsError.CorruptCatalog;
            const e = _.entry(current)?;
            current = e.parent_id;
        }
    }

    pub fn validate(): void! {
        const root = _.entry(ROOT_ENTRY_ID)?;
        if (root.parent_id != ROOT_ENTRY_ID ||
            root.name.len != 0 ||
            root.kind != EntryKind.Directory ||
            root.has_backing ||
            root.size != 0)
        {
            return OpfsError.CorruptCatalog;
        }

        let max_entry_id: u64 = ROOT_ENTRY_ID;
        let max_backing_id: u64 = 0;
        let max_version_id: u64 = 0;

        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            if (e.id > max_entry_id) max_entry_id = e.id;

            // Duplicate entry ID check
            let j: usize = i + 1;
            while (j < _.entries.items.len) : (j += 1) {
                const other = _.entries.items[j];
                if (other.id == e.id) return OpfsError.CorruptCatalog;
                if (e.id != ROOT_ENTRY_ID && other.id != ROOT_ENTRY_ID) {
                    if (e.parent_id == other.parent_id && std.mem.eql(u8, e.name, other.name)) {
                        return OpfsError.CorruptCatalog;
                    }
                }
                if (e.has_backing && other.has_backing && e.backing_id == other.backing_id) {
                    return OpfsError.CorruptCatalog;
                }
            }

            if (e.id == ROOT_ENTRY_ID) continue;

            validateName(e.name) catch return OpfsError.CorruptCatalog;
            const parent = _.entry(e.parent_id)?;
            if (parent.kind != EntryKind.Directory) return OpfsError.CorruptCatalog;
            _.validateParentChain(e.id)?;

            if (e.kind == EntryKind.Directory) {
                if (e.has_backing || e.size != 0) return OpfsError.CorruptCatalog;
            } else {
                if (!e.has_backing || e.backing_id == 0) return OpfsError.CorruptCatalog;
                if (e.backing_id > max_backing_id) max_backing_id = e.backing_id;
                if (e.version_id > max_version_id) max_version_id = e.version_id;
            }
        }

        if (_.next_entry_id <= max_entry_id) return OpfsError.CorruptCatalog;
        if (_.next_backing_id <= max_backing_id) return OpfsError.CorruptCatalog;
        if (_.next_version_id <= max_version_id) return OpfsError.CorruptCatalog;
    }

    pub fn serialize(alloc: std.mem.Allocator): ([]u8)! {
        _.validate()?;

        let payload_len: usize = PAYLOAD_META_SIZE;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            payload_len += ENTRY_FIXED_SIZE + _.entries.items[i].name.len;
        }

        let buf = unsafe { alloc.alloc(u8, HEADER_SIZE + payload_len) } catch return OpfsError.OutOfMemory;
        std.mem.copyForwards(u8, buf[0..4], CATALOG_MAGIC[0..]);
        putU32Le(buf, 4, CATALOG_VERSION);
        // Checksum placeholder at [8..16], filled after payload serialization.

        let pos: usize = HEADER_SIZE;
        putU64Le(buf, pos, _.next_entry_id);
        pos += 8;
        putU64Le(buf, pos, _.next_backing_id);
        pos += 8;
        putU64Le(buf, pos, _.next_version_id);
        pos += 8;
        putU64Le(buf, pos, _.used_bytes);
        pos += 8;
        putU32Le(buf, pos, @intCast(_.entries.items.len));
        pos += 4;

        let k: usize = 0;
        while (k < _.entries.items.len) : (k += 1) {
            const e = _.entries.items[k];
            putU64Le(buf, pos, e.id);
            pos += 8;
            putU64Le(buf, pos, e.parent_id);
            pos += 8;
            buf[pos] = @intFromEnum(e.kind);
            pos += 1;
            buf[pos] = if (e.has_backing) 1 else 0;
            pos += 1;
            putU64Le(buf, pos, e.backing_id);
            pos += 8;
            putU64Le(buf, pos, e.version_id);
            pos += 8;
            putU64Le(buf, pos, e.size);
            pos += 8;
            putU64Le(buf, pos, @bitCast(e.ctime_ms));
            pos += 8;
            putU64Le(buf, pos, @bitCast(e.mtime_ms));
            pos += 8;
            putU32Le(buf, pos, @intCast(e.name.len));
            pos += 4;
            if (e.name.len > 0) {
                std.mem.copyForwards(u8, buf[pos .. pos + e.name.len], e.name);
                pos += e.name.len;
            }
        }

        const checksum = fnv1a64(buf[HEADER_SIZE..]);
        putU64Le(buf, 8, checksum);
        return buf;
    }

    pub static fn deserialize(alloc: std.mem.Allocator, bytes: []const u8): Catalog! {
        if (bytes.len < HEADER_SIZE + PAYLOAD_META_SIZE) {
            return OpfsError.CorruptCatalog;
        }
        if (!std.mem.eql(u8, bytes[0..4], CATALOG_MAGIC[0..])) {
            return OpfsError.CorruptCatalog;
        }
        const version = getU32Le(bytes, 4);
        if (version != CATALOG_VERSION) {
            return OpfsError.CorruptCatalog;
        }
        const expected_checksum = getU64Le(bytes, 8);
        const actual_checksum = fnv1a64(bytes[HEADER_SIZE..]);
        if (expected_checksum != actual_checksum) {
            return OpfsError.CorruptCatalog;
        }

        let pos: usize = HEADER_SIZE;
        const next_entry_id = getU64Le(bytes, pos);
        pos += 8;
        const next_backing_id = getU64Le(bytes, pos);
        pos += 8;
        const next_version_id = getU64Le(bytes, pos);
        pos += 8;
        const used_bytes = getU64Le(bytes, pos);
        pos += 8;
        const entry_count: usize = @intCast(getU32Le(bytes, pos));
        pos += 4;

        let cat = Catalog {
            alloc: alloc,
            next_entry_id: next_entry_id,
            next_backing_id: next_backing_id,
            next_version_id: next_version_id,
            used_bytes: used_bytes,
            entries: ManagedVec<CatalogEntry>.init(alloc),
        };
        errdefer cat.deinit();

        let i: usize = 0;
        while (i < entry_count) : (i += 1) {
            if (pos + ENTRY_FIXED_SIZE > bytes.len) {
                return OpfsError.CorruptCatalog;
            }
            const id = getU64Le(bytes, pos);
            pos += 8;
            const parent_id = getU64Le(bytes, pos);
            pos += 8;
            const kind_raw = bytes[pos];
            pos += 1;
            const kind = if (kind_raw == 1)
                EntryKind.Directory
            else if (kind_raw == 2)
                EntryKind.File
            else
                return OpfsError.CorruptCatalog;
            const has_backing_raw = bytes[pos];
            pos += 1;
            if (has_backing_raw != 0 && has_backing_raw != 1) {
                return OpfsError.CorruptCatalog;
            }
            const has_backing = has_backing_raw == 1;
            const backing_id = getU64Le(bytes, pos);
            pos += 8;
            const version_id = getU64Le(bytes, pos);
            pos += 8;
            const size = getU64Le(bytes, pos);
            pos += 8;
            const ctime_ms: i64 = @bitCast(getU64Le(bytes, pos));
            pos += 8;
            const mtime_ms: i64 = @bitCast(getU64Le(bytes, pos));
            pos += 8;
            const name_len: usize = @intCast(getU32Le(bytes, pos));
            pos += 4;
            if (pos + name_len > bytes.len) {
                return OpfsError.CorruptCatalog;
            }
            let name_buf: []u8 = "";
            if (name_len > 0) {
                name_buf = unsafe { alloc.dupe(u8, bytes[pos .. pos + name_len]) } catch return OpfsError.OutOfMemory;
                pos += name_len;
            }
            cat.entries.push(CatalogEntry {
                id: id,
                parent_id: parent_id,
                name: name_buf,
                kind: kind,
                has_backing: has_backing,
                backing_id: backing_id,
                version_id: version_id,
                size: size,
                ctime_ms: ctime_ms,
                mtime_ms: mtime_ms,
            }) catch {
                if (name_buf.len > 0) {
                    unsafe {
                        alloc.free(name_buf);
                    }
                }
                return OpfsError.OutOfMemory;
            };
        }

        if (pos != bytes.len) {
            return OpfsError.CorruptCatalog;
        }
        cat.validate()?;
        return cat;
    }

    /// Atomically persist catalog.meta via `.catalog.tmp` + sync + rename.
    pub fn saveAtomic(origin_root: []const u8): void! {
        const bytes = _.serialize(_.alloc)?;
        defer {
            unsafe {
                _.alloc.free(bytes);
            }
        }

        const tmp_path = joinPath(_.alloc, origin_root, CATALOG_TMP_NAME)?;
        defer {
            unsafe {
                _.alloc.free(tmp_path);
            }
        }
        const final_path = joinPath(_.alloc, origin_root, CATALOG_FILE_NAME)?;
        defer {
            unsafe {
                _.alloc.free(final_path);
            }
        }

        if (tmp_path.len == 0 || tmp_path.len >= 4096) return OpfsError.IoError;
        let tmp_buf: [4096]u8 = undefined;
        @memcpy(tmp_buf[0..tmp_path.len], tmp_path);
        tmp_buf[tmp_path.len] = 0;
        const tmp_z: [*:0]const u8 = tmp_buf[0..tmp_path.len :0].ptr;

        let z_flags = std.c.O{
            .CREAT = true,
            .TRUNC = true,
            .CLOEXEC = true,
        };
        z_flags.ACCMODE = .WRONLY;

        let fd: i32 = -1;
        while (true) {
            fd = std.c.open(tmp_z, z_flags, @as(std.c.mode_t, 0o644));
            if (fd >= 0) break;
            if (std.c._errno().* == @intFromEnum(std.c.E.INTR)) continue;
            return OpfsError.IoError;
        }

        let write_ok = true;
        let written: usize = 0;
        while (written < bytes.len) {
            const rc = std.c.write(fd, bytes[written..bytes.len].ptr, bytes.len - written);
            if (rc > 0) {
                written += @as(usize, @intCast(rc));
                continue;
            }
            if (rc < 0 && std.c._errno().* == @intFromEnum(std.c.E.INTR)) continue;
            write_ok = false;
            break;
        }
        if (write_ok) {
            while (true) {
                const rc = std.c.fsync(fd);
                if (rc == 0) break;
                if (std.c._errno().* == @intFromEnum(std.c.E.INTR)) continue;
                write_ok = false;
                break;
            }
        }
        * = std.c.close(fd);
        if (!write_ok) {
            if (exists(tmp_path)) remove(tmp_path);
            return OpfsError.IoError;
        }

        rename(tmp_path, final_path);
    }

    /// Load `catalog.meta` from `origin_root`, returning null if it does not exist yet.
    /// Returns `OpfsError.CorruptCatalog` if the file exists but fails magic/version/checksum/schema checks.
    pub static fn loadFromDisk(alloc: std.mem.Allocator, origin_root: []const u8): (Catalog?)! {
        const final_path = joinPath(alloc, origin_root, CATALOG_FILE_NAME)?;
        defer {
            unsafe {
                alloc.free(final_path);
            }
        }

        if (!exists(final_path)) return null;
        const bytes = readFileSync(final_path);
        defer {
            unsafe {
                std.heap.page_allocator.free(bytes);
            }
        }

        const cat = Catalog.deserialize(alloc, bytes)?;
        return cat;
    }
}
