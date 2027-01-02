// BuildKit `moby.filesync.v1.FileSync` and `FileSend` gRPC DiffCopy protocol server.
// Mirrors the server & packet protocol half of `crates.io/bollard@0.22.0/src/grpc/filesync.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { GrpcError } from "./error.cp";
import { FsStat, WalkEntry, WalkLimits, WalkOptions, WalkResult, walkDirectory } from "./filesync_walk.cp";

pub const FILESYNC_SERVICE_NAME: []const u8 = "moby.filesync.v1.FileSync";
pub const FILESYNC_DIFFCOPY_METHOD: []const u8 = "/moby.filesync.v1.FileSync/DiffCopy";
pub const FILESYNC_TARSTREAM_METHOD: []const u8 = "/moby.filesync.v1.FileSync/TarStream";
pub const FILESEND_SERVICE_NAME: []const u8 = "moby.filesync.v1.FileSend";
pub const FILESEND_DIFFCOPY_METHOD: []const u8 = "/moby.filesync.v1.FileSend/DiffCopy";

/// Metadata header keys sent by BuildKit daemon on FileSync `DiffCopy` requests.
pub const META_DIR_NAME: []const u8 = "dir-name";
pub const META_INCLUDE_PATTERNS: []const u8 = "include-patterns";
pub const META_EXCLUDE_PATTERNS: []const u8 = "exclude-patterns";
pub const META_FOLLOW_PATHS: []const u8 = "followpaths";
pub const META_OVERRIDE_EXCLUDES: []const u8 = "override-excludes";

pub const FILESYNC_DATA_CHUNK_SIZE: usize = 32 * 1024;

/// BuildKit `fsutil.types.Packet.PacketType` enum values.
pub enum DiffCopyPacketType: i32 {
    PacketStat = 0,
    PacketReq = 1,
    PacketData = 2,
    PacketFin = 3,
    PacketErr = 4,

    pub fn name(): []const u8 {
        if (_ == DiffCopyPacketType.PacketStat) return "PACKET_STAT";
        if (_ == DiffCopyPacketType.PacketReq) return "PACKET_REQ";
        if (_ == DiffCopyPacketType.PacketData) return "PACKET_DATA";
        if (_ == DiffCopyPacketType.PacketFin) return "PACKET_FIN";
        return "PACKET_ERR";
    }
}

/// Wire packet exchanged during BuildKit `DiffCopy` bidirectional gRPC streaming.
pub struct DiffCopyPacket {
    pub packet_type: DiffCopyPacketType,
    pub id: u32 = 0,
    pub stat_path: ([]u8)? = null,
    pub stat_mode: u32 = 0,
    pub stat_size: i64 = 0,
    pub stat_mtime_ns: i64 = 0,
    pub data: []u8 = [],

    pub static fn statPacket(alloc: std.mem.Allocator, entry: *const WalkEntry): !DiffCopyPacket {
        return DiffCopyPacket {
            packet_type: DiffCopyPacketType.PacketStat,
            id: entry.id,
            stat_path: try unsafe { alloc.dupe(u8, entry.stat.path) },
            stat_mode: entry.stat.mode.bits,
            stat_size: entry.stat.size,
            stat_mtime_ns: entry.stat.mod_time_ns,
            data: [],
        };
    }

    pub static fn endOfStatsPacket(): DiffCopyPacket {
        return DiffCopyPacket {
            packet_type: DiffCopyPacketType.PacketStat,
            id: 0,
            stat_path: null,
            stat_mode: 0,
            stat_size: 0,
            stat_mtime_ns: 0,
            data: [],
        };
    }

    pub static fn reqPacket(entry_id: u32): DiffCopyPacket {
        return DiffCopyPacket {
            packet_type: DiffCopyPacketType.PacketReq,
            id: entry_id,
            data: [],
        };
    }

    pub static fn dataPacket(alloc: std.mem.Allocator, entry_id: u32, chunk: []const u8): !DiffCopyPacket {
        return DiffCopyPacket {
            packet_type: DiffCopyPacketType.PacketData,
            id: entry_id,
            data: if (chunk.len > 0) try unsafe { alloc.dupe(u8, chunk) } else [],
        };
    }

    pub static fn finPacket(): DiffCopyPacket {
        return DiffCopyPacket {
            packet_type: DiffCopyPacketType.PacketFin,
            id: 0,
            data: [],
        };
    }

    pub static fn errPacket(alloc: std.mem.Allocator, msg: []const u8): !DiffCopyPacket {
        return DiffCopyPacket {
            packet_type: DiffCopyPacketType.PacketErr,
            id: 0,
            data: try unsafe { alloc.dupe(u8, msg) },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (sp := _.stat_path) unsafe { alloc.free(sp); }
        if (_.data.len > 0) unsafe { alloc.free(_.data); }
        _.stat_path = null;
        _.data = [];
    }
}

/// Registered named directory source exposed by a `FileSyncServer` (e.g., `"context"`, `"dockerfile"`, or named context).
pub struct FileSyncDirSource {
    pub name: []u8,
    pub root_dir: []u8,
    pub limits: WalkLimits,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.root_dir.len > 0) unsafe { alloc.free(_.root_dir); }
        _.name = [];
        _.root_dir = [];
    }
}

/// Per-request `DiffCopy` metadata extracted from incoming gRPC headers.
pub struct DiffCopyRequestMeta {
    pub dir_name: []const u8 = "context",
    pub include_patterns: []const []const u8 = [],
    pub exclude_patterns: []const []const u8 = [],
    pub follow_paths: []const []const u8 = [],
    pub override_excludes: bool = false,
}

/// Active `DiffCopy` session state machine serving a walked directory tree.
pub struct DiffCopySession {
    pub walk: WalkResult,
    pub stats_sent: usize,
    pub finished: bool,
    pub bytes_sent: u64,
    pub files_served: u64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.walk.deinit(alloc);
    }

    /// Emit all `PACKET_STAT` packets followed by the empty end-of-stats sentinel packet.
    pub fn emitAllStatPacketsAlloc(*_, alloc: std.mem.Allocator): !ManagedVec<DiffCopyPacket> {
        let out = ManagedVec<DiffCopyPacket>.init(alloc);
        errdefer freePacketList(alloc, &out);

        let i: usize = 0;
        while (i < _.walk.entries.items.len) {
            try out.push(try DiffCopyPacket.statPacket(alloc, &_.walk.entries.items[i]));
            _.stats_sent += 1;
            i += 1;
        }
        try out.push(DiffCopyPacket.endOfStatsPacket());
        return out;
    }

    /// Handle an incoming `PACKET_REQ` for `entry_id` by reading the file in `FILESYNC_DATA_CHUNK_SIZE`
    /// chunks and emitting `PACKET_DATA` packets terminated by an empty `PACKET_DATA` EOF packet.
    pub fn handleDataRequestAlloc(
        *_,
        alloc: std.mem.Allocator,
        entry_id: u32,
    ): !ManagedVec<DiffCopyPacket> {
        let out = ManagedVec<DiffCopyPacket>.init(alloc);
        errdefer freePacketList(alloc, &out);

        const idx = usize(entry_id);
        if (idx >= _.walk.entries.items.len) {
            try out.push(try DiffCopyPacket.errPacket(alloc, "invalid DiffCopy entry id"));
            return out;
        }

        const entry = &_.walk.entries.items[idx];
        if (!entry.stat.mode.isRegular()) {
            try out.push(try DiffCopyPacket.dataPacket(alloc, entry_id, ""));
            return out;
        }

        const contents = std.fs.cwd().readFileAlloc(alloc, entry.host_path, 256 * 1024 * 1024) catch {
            try out.push(try DiffCopyPacket.errPacket(alloc, "failed to read file for DiffCopy"));
            return out;
        };
        defer { unsafe { alloc.free(contents); } }

        let offset: usize = 0;
        while (offset < contents.len) {
            const rem = contents.len - offset;
            const take = if (rem < FILESYNC_DATA_CHUNK_SIZE) rem else FILESYNC_DATA_CHUNK_SIZE;
            try out.push(try DiffCopyPacket.dataPacket(alloc, entry_id, contents[offset .. offset + take]));
            _.bytes_sent += u64(take);
            offset += take;
        }
        // Empty DATA packet signals EOF for this file ID
        try out.push(try DiffCopyPacket.dataPacket(alloc, entry_id, ""));
        _.files_served += 1;
        return out;
    }

    /// Handle incoming `PACKET_FIN` from BuildKit daemon.
    pub fn handleFin(*_): DiffCopyPacket {
        _.finished = true;
        return DiffCopyPacket.finPacket();
    }
}

/// Multi-directory BuildKit `moby.filesync.v1.FileSync` gRPC server.
pub struct FileSyncServer {
    pub dirs: ManagedVec<FileSyncDirSource>,
    pub default_limits: WalkLimits,

    pub static fn init(default_limits: WalkLimits): FileSyncServer {
        return FileSyncServer {
            dirs: ManagedVec<FileSyncDirSource>.init(std.heap.page_allocator),
            default_limits: default_limits,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.dirs.items.len) {
            _.dirs.items[i].deinit(alloc);
            i += 1;
        }
        _.dirs.deinit();
    }

    /// Register a local directory under a BuildKit context name (e.g. `"context"`, `"dockerfile"`).
    pub fn registerDir(*_, alloc: std.mem.Allocator, name: []const u8, root_dir: []const u8): !void {
        let i: usize = 0;
        while (i < _.dirs.items.len) {
            if (std.mem.eql(u8, _.dirs.items[i].name, name)) {
                unsafe { alloc.free(_.dirs.items[i].root_dir); }
                _.dirs.items[i].root_dir = try unsafe { alloc.dupe(u8, root_dir) };
                return;
            }
            i += 1;
        }
        if (_.dirs.buf.len == 0) _.dirs.alloc = alloc;
        try _.dirs.push(FileSyncDirSource {
            name: try unsafe { alloc.dupe(u8, name) },
            root_dir: try unsafe { alloc.dupe(u8, root_dir) },
            limits: _.default_limits,
        });
    }

    pub fn findDirIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.dirs.items.len) {
            if (std.mem.eql(u8, _.dirs.items[i].name, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Open a `DiffCopySession` for the requested directory and filter metadata.
    pub fn openDiffCopy(
        alloc: std.mem.Allocator,
        meta: DiffCopyRequestMeta,
    ): !DiffCopyOpenResult {
        const dir_idx = _.findDirIndex(meta.dir_name) orelse {
            return DiffCopyOpenResult {
                ok: false,
                session: DiffCopySession {
                    walk: WalkResult {
                        ok: false,
                        entries: ManagedVec<WalkEntry>.init(alloc),
                        counters: .{},
                        err: GrpcError.fileSyncError("unknown FileSync dir-name"),
                    },
                    stats_sent: 0,
                    finished: true,
                    bytes_sent: 0,
                    files_served: 0,
                },
                err: GrpcError.fileSyncError("unknown FileSync dir-name"),
            };
        };

        const dir_src = _.dirs.items[dir_idx];
        const walk_opts = WalkOptions {
            include_patterns: meta.include_patterns,
            exclude_patterns: meta.exclude_patterns,
            follow_paths: meta.follow_paths,
            limits: dir_src.limits,
            load_dockerignore: !meta.override_excludes,
        };

        const walk = try walkDirectory(alloc, dir_src.root_dir, walk_opts);
        if (!walk.ok) {
            return DiffCopyOpenResult {
                ok: false,
                session: DiffCopySession {
                    walk: walk,
                    stats_sent: 0,
                    finished: true,
                    bytes_sent: 0,
                    files_served: 0,
                },
                err: walk.err,
            };
        }

        return DiffCopyOpenResult {
            ok: true,
            session: DiffCopySession {
                walk: walk,
                stats_sent: 0,
                finished: false,
                bytes_sent: 0,
                files_served: 0,
            },
            err: GrpcError.ok(),
        };
    }

    pub fn dirCount(): usize {
        return _.dirs.items.len;
    }
}

/// Result of opening a `DiffCopySession`.
pub struct DiffCopyOpenResult {
    pub ok: bool,
    pub session: DiffCopySession,
    pub err: GrpcError,
}

/// Free a list of `DiffCopyPacket` items.
pub fn freePacketList(alloc: std.mem.Allocator, list: *ManagedVec<DiffCopyPacket>) {
    let i: usize = 0;
    while (i < list.items.len) {
        list.items[i].deinit(alloc);
        i += 1;
    }
    list.deinit();
}
