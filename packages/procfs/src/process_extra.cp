// Process extra structures: MemoryMap (/proc/<pid>/maps), SmapsRollup,
// FDInfo/FDTarget, MountInfoEntry, Namespace, PageInfo/PageMap, Environ, Cmdline.
// Port of crates.io/procfs@0.18.0 src/process/{namespaces,pagemap}.rs & procfs_core::process.

const std = @import("std");
const builtin = @import("builtin");
import { bytesEq, findByteInBytes } from "cap:bin";
import {
    ProcError, openProcReadonlyFd, trimAscii, stripPrefix,
    parseDecU64, parseDecI32, parseDecU32, parseHexU64, parseHexU32, nextToken, nextLine,
} from "./error.cp";

pub const MM_PERM_READ: u8 = 0x01;
pub const MM_PERM_WRITE: u8 = 0x02;
pub const MM_PERM_EXECUTE: u8 = 0x04;
pub const MM_PERM_SHARED: u8 = 0x08;
pub const MM_PERM_PRIVATE: u8 = 0x10;

pub fn parseMMPermissions(s: []const u8): u8 {
    let bits: u8 = 0;
    for (i of 0..s.len) {
        switch (s[i]) {
            'r' => bits |= MM_PERM_READ, 'w' => bits |= MM_PERM_WRITE, 'x' => bits |= MM_PERM_EXECUTE,
            's' => bits |= MM_PERM_SHARED, 'p' => bits |= MM_PERM_PRIVATE, else => {},
        }
    }
    return bits;
}

pub union(enum) MMapPath {
    Path: []u8, Heap, Stack, TStack: u32, Vdso, Vvar, Vsyscall, Rollup, Anonymous, Other: []u8,

    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): !MMapPath {
        const s = trimAscii(raw);
        if (s.len == 0) return .Anonymous;
        if (bytesEq(s, "[heap]")) return .Heap;
        if (bytesEq(s, "[stack]")) return .Stack;
        if (bytesEq(s, "[vdso]")) return .Vdso;
        if (bytesEq(s, "[vvar]")) return .Vvar;
        if (bytesEq(s, "[vsyscall]")) return .Vsyscall;
        if (bytesEq(s, "[rollup]")) return .Rollup;
        if (rest := stripPrefix(s, "[stack:")) {
            if (rest.len > 1 && rest[rest.len - 1] == ']') {
                return MMapPath { .TStack = parseDecU32(rest[0 .. rest.len - 1]) catch 0 };
            }
        }
        if (s[0] == '[') return MMapPath { .Other = try unsafe { alloc.dupe(u8, s) } };
        return MMapPath { .Path = try unsafe { alloc.dupe(u8, s) } };
    }
    pub fn deinit(alloc: std.mem.Allocator) {
        switch (_) { .Path => |p| unsafe { alloc.free(p) }, .Other => |o| unsafe { alloc.free(o) }, else => {} }
    }
}

pub struct MemoryMap {
    address_start: u64, address_end: u64, perms: u8, offset: u64,
    dev_major: u32, dev_minor: u32, inode: u64, pathname: MMapPath,

    pub static fn parseLine(alloc: std.mem.Allocator, line: []const u8): !MemoryMap {
        let c: usize = 0;
        const addr_t = nextToken(line, &c) ?? return ProcError.ParseError;
        const perm_t = nextToken(line, &c) ?? return ProcError.ParseError;
        const off_t = nextToken(line, &c) ?? return ProcError.ParseError;
        const dev_t = nextToken(line, &c) ?? return ProcError.ParseError;
        const ino_t = nextToken(line, &c) ?? return ProcError.ParseError;
        const rest = if (c < line.len) line[c..line.len] else "";
        const dash = findByteInBytes(addr_t, '-', 0) ?? return ProcError.ParseError;
        const colon = findByteInBytes(dev_t, ':', 0) ?? return ProcError.ParseError;
        return MemoryMap {
            address_start: try parseHexU64(addr_t[0..dash]), address_end: try parseHexU64(addr_t[dash + 1 .. addr_t.len]),
            perms: parseMMPermissions(perm_t), offset: try parseHexU64(off_t),
            dev_major: try parseHexU32(dev_t[0..colon]), dev_minor: try parseHexU32(dev_t[colon + 1 .. dev_t.len]),
            inode: try parseDecU64(ino_t), pathname: try MMapPath.parse(alloc, rest),
        };
    }
    pub fn sizeBytes(): u64 { return if (_.address_end <= _.address_start) 0 else _.address_end - _.address_start; }
    pub fn deinit(alloc: std.mem.Allocator) { _.pathname.deinit(alloc); }
}

pub fn parseMaps(alloc: std.mem.Allocator, content: []const u8): ![]MemoryMap {
    let list: std.ArrayList(MemoryMap) = .empty;
    errdefer { for (m of list.items) m.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        const trimmed = trimAscii(line);
        if (trimmed.len == 0) continue;
        try list.append(alloc, try MemoryMap.parseLine(alloc, trimmed));
    }
    return try list.toOwnedSlice(alloc);
}

pub struct SmapsRollup {
    rss: u64 = 0, pss: u64 = 0, pss_anon: u64 = 0, pss_file: u64 = 0, pss_shmem: u64 = 0,
    shared_clean: u64 = 0, shared_dirty: u64 = 0, private_clean: u64 = 0, private_dirty: u64 = 0,
    referenced: u64 = 0, anonymous: u64 = 0, swap: u64 = 0, swap_pss: u64 = 0,

    pub static fn parse(content: []const u8): !SmapsRollup {
        let r = SmapsRollup {};
        let lc: usize = 0;
        while (line := nextLine(content, &lc)) {
            const colon = findByteInBytes(line, ':', 0) ?? continue;
            const key = trimAscii(line[0..colon]);
            const rest = line[colon + 1 .. line.len];
            let c: usize = 0;
            const raw_val = parseDecU64(nextToken(rest, &c) ?? continue) catch continue;
            const val = if (u := nextToken(rest, &c)) (if (bytesEq(u, "kB")) raw_val * 1024 else raw_val) else raw_val;
            if (bytesEq(key, "Rss")) { r.rss = val; } else if (bytesEq(key, "Pss")) { r.pss = val; }
            else if (bytesEq(key, "Pss_Anon")) { r.pss_anon = val; } else if (bytesEq(key, "Pss_File")) { r.pss_file = val; }
            else if (bytesEq(key, "Pss_Shmem")) { r.pss_shmem = val; } else if (bytesEq(key, "Shared_Clean")) { r.shared_clean = val; }
            else if (bytesEq(key, "Shared_Dirty")) { r.shared_dirty = val; } else if (bytesEq(key, "Private_Clean")) { r.private_clean = val; }
            else if (bytesEq(key, "Private_Dirty")) { r.private_dirty = val; } else if (bytesEq(key, "Referenced")) { r.referenced = val; }
            else if (bytesEq(key, "Anonymous")) { r.anonymous = val; } else if (bytesEq(key, "Swap")) { r.swap = val; }
            else if (bytesEq(key, "SwapPss")) { r.swap_pss = val; }
        }
        return r;
    }
}

pub const FD_PERM_READ: u16 = 0o400;
pub const FD_PERM_WRITE: u16 = 0o200;
pub const FD_PERM_EXECUTE: u16 = 0o100;

pub union(enum) FDTarget {
    Path: []u8, Socket: u64, Net: u64, Pipe: u64, AnonInode: []u8, MemFD: []u8, Other: []u8,

    pub static fn parse(alloc: std.mem.Allocator, s: []const u8): !FDTarget {
        if (r := stripPrefix(s, "socket:[")) { if (r.len > 1 && r[r.len - 1] == ']') return FDTarget { .Socket = try parseDecU64(r[0 .. r.len - 1]) }; }
        if (r := stripPrefix(s, "net:[")) { if (r.len > 1 && r[r.len - 1] == ']') return FDTarget { .Net = try parseDecU64(r[0 .. r.len - 1]) }; }
        if (r := stripPrefix(s, "pipe:[")) { if (r.len > 1 && r[r.len - 1] == ']') return FDTarget { .Pipe = try parseDecU64(r[0 .. r.len - 1]) }; }
        if (r := stripPrefix(s, "anon_inode:[")) { if (r.len > 1 && r[r.len - 1] == ']') return FDTarget { .AnonInode = try unsafe { alloc.dupe(u8, r[0 .. r.len - 1]) } }; }
        if (r := stripPrefix(s, "/memfd:")) return FDTarget { .MemFD = try unsafe { alloc.dupe(u8, r) } };
        if (s.len > 0 && s[0] == '/') return FDTarget { .Path = try unsafe { alloc.dupe(u8, s) } };
        return FDTarget { .Other = try unsafe { alloc.dupe(u8, s) } };
    }
    pub fn deinit(alloc: std.mem.Allocator) {
        switch (_) { .Path => |p| unsafe { alloc.free(p) }, .AnonInode => |a| unsafe { alloc.free(a) }, .MemFD => |m| unsafe { alloc.free(m) }, .Other => |o| unsafe { alloc.free(o) }, else => {} }
    }
}

pub struct FDInfo {
    fd: i32, mode: u16, target: FDTarget,
    pub fn deinit(alloc: std.mem.Allocator) { _.target.deinit(alloc); }
}

pub struct MountInfoEntry {
    mnt_id: i32, parent_id: i32, majmin_major: u32, majmin_minor: u32,
    root: []u8, mount_point: []u8, mount_options: []u8, fs_type: []u8, mount_source: []u8, super_options: []u8,
    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.root); } unsafe { alloc.free(_.mount_point); } unsafe { alloc.free(_.mount_options); }
        unsafe { alloc.free(_.fs_type); } unsafe { alloc.free(_.mount_source); } unsafe { alloc.free(_.super_options); }
    }
}

pub fn parseMountInfo(alloc: std.mem.Allocator, content: []const u8): ![]MountInfoEntry {
    let list: std.ArrayList(MountInfoEntry) = .empty;
    errdefer { for (m of list.items) m.deinit(alloc); list.deinit(alloc); }
    let lc: usize = 0;
    while (line := nextLine(content, &lc)) {
        const trimmed = trimAscii(line);
        if (trimmed.len == 0) continue;
        let c: usize = 0;
        const mnt_id_t = nextToken(trimmed, &c) ?? continue;
        const par_id_t = nextToken(trimmed, &c) ?? continue;
        const majmin_t = nextToken(trimmed, &c) ?? continue;
        const root_t = nextToken(trimmed, &c) ?? continue;
        const mp_t = nextToken(trimmed, &c) ?? continue;
        const mopts_t = nextToken(trimmed, &c) ?? continue;
        while (tok := nextToken(trimmed, &c)) { if (bytesEq(tok, "-")) break; }
        const fstype_t = nextToken(trimmed, &c) ?? continue;
        const src_t = nextToken(trimmed, &c) ?? "";
        const sopts_t = nextToken(trimmed, &c) ?? "";
        const colon = findByteInBytes(majmin_t, ':', 0) ?? continue;
        const r_o = try unsafe { alloc.dupe(u8, root_t) }; errdefer unsafe { alloc.free(r_o); }
        const mp_o = try unsafe { alloc.dupe(u8, mp_t) }; errdefer unsafe { alloc.free(mp_o); }
        const mo_o = try unsafe { alloc.dupe(u8, mopts_t) }; errdefer unsafe { alloc.free(mo_o); }
        const fs_o = try unsafe { alloc.dupe(u8, fstype_t) }; errdefer unsafe { alloc.free(fs_o); }
        const sr_o = try unsafe { alloc.dupe(u8, src_t) }; errdefer unsafe { alloc.free(sr_o); }
        const so_o = try unsafe { alloc.dupe(u8, sopts_t) }; errdefer unsafe { alloc.free(so_o); }
        try list.append(alloc, MountInfoEntry {
            mnt_id: try parseDecI32(mnt_id_t), parent_id: try parseDecI32(par_id_t),
            majmin_major: try parseDecU32(majmin_t[0..colon]), majmin_minor: try parseDecU32(majmin_t[colon + 1 .. majmin_t.len]),
            root: r_o, mount_point: mp_o, mount_options: mo_o, fs_type: fs_o, mount_source: sr_o, super_options: so_o,
        });
    }
    return try list.toOwnedSlice(alloc);
}

pub struct Namespace {
    ns_type: []u8, path: []u8, identifier: u64,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.ns_type); } unsafe { alloc.free(_.path); } }
}

pub struct PageInfo {
    present: bool, swapped: bool, file_mapped: bool, soft_dirty: bool, exclusive: bool,
    pfn: u64, swap_type: u8, swap_offset: u64,

    pub static fn parseInfo(raw: u64): PageInfo {
        const present = ((raw >> 63) & 1) != 0;
        const swapped = ((raw >> 62) & 1) != 0;
        const pfn_mask: u64 = (@as(u64, 1) << 55) - 1;
        return PageInfo {
            present: present, swapped: swapped, file_mapped: ((raw >> 61) & 1) != 0,
            exclusive: ((raw >> 56) & 1) != 0, soft_dirty: ((raw >> 55) & 1) != 0,
            pfn: if (present) (raw & pfn_mask) else 0,
            swap_type: if (swapped) @as(u8, @intCast(raw & 0x1F)) else 0,
            swap_offset: if (swapped) ((raw >> 5) & ((@as(u64, 1) << 50) - 1)) else 0,
        };
    }
}

pub struct PageMap {
    fd: c_int,
    pub static fn open(path: []const u8): !PageMap { return PageMap { fd: try openProcReadonlyFd(path) }; }
    pub fn getInfo(page_index: usize): !PageInfo {
        if (std.c.lseek(_.fd, @as(std.c.off_t, @intCast(page_index * 8)), std.c.SEEK.SET) < 0) return ProcError.IoError;
        let buf: [8]u8 = undefined;
        if (std.c.read(_.fd, &buf, 8) != 8) return ProcError.Incomplete;
        return PageInfo.parseInfo(std.mem.readInt(u64, &buf, builtin.cpu.arch.endian()));
    }
    pub fn deinit() { * = std.c.close(_.fd); }
}

pub struct EnvEntry {
    key: []u8, value: []u8,
    pub fn deinit(alloc: std.mem.Allocator) { unsafe { alloc.free(_.key); } unsafe { alloc.free(_.value); } }
}

pub fn parseEnviron(alloc: std.mem.Allocator, content: []const u8): ![]EnvEntry {
    let list: std.ArrayList(EnvEntry) = .empty;
    errdefer { for (e of list.items) e.deinit(alloc); list.deinit(alloc); }
    let pos: usize = 0;
    while (pos < content.len) {
        const end = findByteInBytes(content, 0, pos) ?? content.len;
        const entry = content[pos..end];
        pos = if (end < content.len) end + 1 else content.len;
        if (entry.len == 0) continue;
        const eq = findByteInBytes(entry, '=', 0) ?? continue;
        const k_o = try unsafe { alloc.dupe(u8, entry[0..eq]) }; errdefer unsafe { alloc.free(k_o); }
        const v_o = try unsafe { alloc.dupe(u8, entry[eq + 1 .. entry.len]) }; errdefer unsafe { alloc.free(v_o); }
        try list.append(alloc, EnvEntry { key: k_o, value: v_o });
    }
    return try list.toOwnedSlice(alloc);
}

pub fn parseCmdlineNull(alloc: std.mem.Allocator, content: []const u8): ![][]u8 {
    let list: std.ArrayList([]u8) = .empty;
    errdefer { for (s of list.items) unsafe { alloc.free(s); } list.deinit(alloc); }
    let pos: usize = 0;
    while (pos < content.len) {
        const end = findByteInBytes(content, 0, pos) ?? content.len;
        const arg = content[pos..end];
        pos = if (end < content.len) end + 1 else content.len;
        if (arg.len == 0) continue;
        try list.append(alloc, try unsafe { alloc.dupe(u8, arg) });
    }
    return try list.toOwnedSlice(alloc);
}
