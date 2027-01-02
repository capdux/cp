// High-level BuildKit LLB DAG builder: FileOp (Copy, Mkdir, Mkfile, Rm), Mounts,
// CacheSharing modes, and multi-op LLB Graph marshaling with SHA-256 vertex digests.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { StringPair } from "../docker_types.cp";
import { ImageBuildPlatform } from "./build.cp";
import { LlbDefinition } from "./driver_types.cp";
import { ProtoWriter, LlbSourceOp, LlbExecOp, computeLlbOpDigestAlloc } from "./proto.cp";

/// BuildKit `pb.MountType` values.
pub enum LlbMountType: i32 {
    Bind = 0,
    Secret = 1,
    Ssh = 2,
    Cache = 3,
    Tmpfs = 4,
}

/// BuildKit `pb.CacheSharingOpt` values.
pub enum LlbCacheSharing: i32 {
    Shared = 0,
    Private = 1,
    Locked = 2,
}

/// Mount descriptor attached to an LLB `ExecOp`.
pub struct LlbMount {
    pub input_index: i64 = 0,
    pub selector: []const u8 = "",
    pub dest: []const u8 = "/",
    pub output_index: i64 = -1,
    pub readonly: bool = false,
    pub mount_type: LlbMountType = LlbMountType.Bind,
    pub cache_id: []const u8 = "",
    pub cache_sharing: LlbCacheSharing = LlbCacheSharing.Shared,
    pub secret_id: []const u8 = "",
    pub ssh_id: []const u8 = "",

    pub static fn rootMount(): LlbMount {
        return LlbMount {
            input_index: 0,
            dest: "/",
            output_index: 0,
            readonly: false,
            mount_type: LlbMountType.Bind,
        };
    }

    pub static fn cacheMount(id: []const u8, dest: []const u8, sharing: LlbCacheSharing): LlbMount {
        return LlbMount {
            input_index: -1,
            dest: dest,
            output_index: -1,
            mount_type: LlbMountType.Cache,
            cache_id: id,
            cache_sharing: sharing,
        };
    }

    pub static fn secretMount(id: []const u8, dest: []const u8): LlbMount {
        return LlbMount {
            input_index: -1,
            dest: dest,
            output_index: -1,
            readonly: true,
            mount_type: LlbMountType.Secret,
            secret_id: id,
        };
    }

    pub static fn sshMount(id: []const u8, dest: []const u8): LlbMount {
        return LlbMount {
            input_index: -1,
            dest: dest,
            output_index: -1,
            mount_type: LlbMountType.Ssh,
            ssh_id: id,
        };
    }

    pub static fn tmpfsMount(dest: []const u8): LlbMount {
        return LlbMount {
            input_index: -1,
            dest: dest,
            output_index: -1,
            mount_type: LlbMountType.Tmpfs,
        };
    }

    /// Encode this mount as a `pb.Mount` Protobuf3 message.
    pub fn encodeProtoAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        errdefer w.deinit(alloc);
        try w.writeI64Field(alloc, 1, _.input_index);
        try w.writeStringField(alloc, 2, _.selector);
        try w.writeStringField(alloc, 3, _.dest);
        try w.writeI64Field(alloc, 4, _.output_index);
        try w.writeBoolField(alloc, 5, _.readonly);
        try w.writeI32Field(alloc, 6, @intFromEnum(_.mount_type));

        if (_.mount_type == LlbMountType.Cache && _.cache_id.len > 0) {
            let cw = ProtoWriter.init();
            defer cw.deinit(alloc);
            try cw.writeStringField(alloc, 1, _.cache_id);
            try cw.writeI32Field(alloc, 3, @intFromEnum(_.cache_sharing));
            try w.writeBytesField(alloc, 16, cw.buf.items);
        } else if (_.mount_type == LlbMountType.Secret && _.secret_id.len > 0) {
            let sw = ProtoWriter.init();
            defer sw.deinit(alloc);
            try sw.writeStringField(alloc, 1, _.secret_id);
            try w.writeBytesField(alloc, 18, sw.buf.items);
        } else if (_.mount_type == LlbMountType.Ssh && _.ssh_id.len > 0) {
            let sshw = ProtoWriter.init();
            defer sshw.deinit(alloc);
            try sshw.writeStringField(alloc, 1, _.ssh_id);
            try w.writeBytesField(alloc, 19, sshw.buf.items);
        }
        return w.toOwnedSlice(alloc);
    }
}

/// BuildKit `pb.FileActionCopy` specification.
pub struct LlbCopyAction {
    pub src: []const u8,
    pub dest: []const u8,
    pub allow_wildcard: bool = false,
    pub create_dest_path: bool = true,
    pub follow_symlink: bool = false,
    pub dir_copy_contents: bool = true,
    pub mode: i32 = -1,
    pub include_patterns: []const []const u8 = [],
    pub exclude_patterns: []const []const u8 = [],

    pub fn encodeProtoAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        errdefer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.src);
        try w.writeStringField(alloc, 2, _.dest);
        try w.writeBoolField(alloc, 4, _.follow_symlink);
        try w.writeBoolField(alloc, 5, _.dir_copy_contents);
        try w.writeBoolField(alloc, 7, _.create_dest_path);
        try w.writeBoolField(alloc, 8, _.allow_wildcard);
        if (_.mode >= 0) try w.writeI32Field(alloc, 12, _.mode);
        let i: usize = 0;
        while (i < _.include_patterns.len) {
            try w.writeStringField(alloc, 10, _.include_patterns[i]);
            i += 1;
        }
        let j: usize = 0;
        while (j < _.exclude_patterns.len) {
            try w.writeStringField(alloc, 11, _.exclude_patterns[j]);
            j += 1;
        }
        return w.toOwnedSlice(alloc);
    }
}

/// BuildKit `pb.FileActionMkDir` specification.
pub struct LlbMkdirAction {
    pub path: []const u8,
    pub mode: i32 = 0o755,
    pub make_parents: bool = true,

    pub fn encodeProtoAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        errdefer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.path);
        try w.writeI32Field(alloc, 2, _.mode);
        try w.writeBoolField(alloc, 3, _.make_parents);
        return w.toOwnedSlice(alloc);
    }
}

/// BuildKit `pb.FileActionMkFile` specification.
pub struct LlbMkfileAction {
    pub path: []const u8,
    pub mode: i32 = 0o644,
    pub data: []const u8 = "",

    pub fn encodeProtoAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        errdefer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.path);
        try w.writeI32Field(alloc, 2, _.mode);
        try w.writeBytesField(alloc, 3, _.data);
        return w.toOwnedSlice(alloc);
    }
}

/// BuildKit `pb.FileActionRm` specification.
pub struct LlbRmAction {
    pub path: []const u8,
    pub allow_not_found: bool = true,
    pub allow_wildcard: bool = false,

    pub fn encodeProtoAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        errdefer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.path);
        try w.writeBoolField(alloc, 2, _.allow_not_found);
        try w.writeBoolField(alloc, 3, _.allow_wildcard);
        return w.toOwnedSlice(alloc);
    }
}

/// A vertex handle inside an `LlbGraph`, storing its serialized `pb.Op` bytes and SHA-256 digest.
pub struct LlbVertexNode {
    pub digest: []u8,
    pub op_bytes: []u8,
    pub description: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.digest.len > 0) unsafe { alloc.free(_.digest); }
        if (_.op_bytes.len > 0) unsafe { alloc.free(_.op_bytes); }
        if (_.description.len > 0) unsafe { alloc.free(_.description); }
        _.digest = [];
        _.op_bytes = [];
        _.description = [];
    }
}

/// High-level BuildKit LLB DAG builder that tracks vertex nodes and marshals them into an `LlbDefinition`.
pub struct LlbGraph {
    pub nodes: ManagedVec<LlbVertexNode>,

    pub static fn init(): LlbGraph {
        return LlbGraph {
            nodes: ManagedVec<LlbVertexNode>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(alloc);
            i += 1;
        }
        _.nodes.deinit();
    }

    /// Add a `docker-image://...` source vertex and return its node index.
    pub fn addImageSource(*_, alloc: std.mem.Allocator, image_ref: []const u8, platform: ImageBuildPlatform?): !usize {
        const full_id = if (std.mem.startsWith(u8, image_ref, "docker-image://"))
            try unsafe { alloc.dupe(u8, image_ref) }
        else
            try std.fmt.allocPrint(alloc, "docker-image://{s}", .{ image_ref });
        defer { unsafe { alloc.free(full_id); } }

        const op = LlbSourceOp {
            identifier: full_id,
            platform: platform,
        };
        const op_bytes = try op.encodeOpAlloc(alloc);
        errdefer { unsafe { alloc.free(op_bytes); } }
        const digest = try computeLlbOpDigestAlloc(alloc, op_bytes);
        errdefer { unsafe { alloc.free(digest); } }

        const idx = _.nodes.items.len;
        if (_.nodes.buf.len == 0) _.nodes.alloc = alloc;
        try _.nodes.push(LlbVertexNode {
            digest: digest,
            op_bytes: op_bytes,
            description: try unsafe { alloc.dupe(u8, full_id) },
        });
        return idx;
    }

    /// Add a `local://<name>` FileSync context source vertex and return its node index.
    pub fn addLocalSource(*_, alloc: std.mem.Allocator, context_name: []const u8): !usize {
        const full_id = try std.fmt.allocPrint(alloc, "local://{s}", .{ context_name });
        defer { unsafe { alloc.free(full_id); } }

        const op = LlbSourceOp { identifier: full_id };
        const op_bytes = try op.encodeOpAlloc(alloc);
        errdefer { unsafe { alloc.free(op_bytes); } }
        const digest = try computeLlbOpDigestAlloc(alloc, op_bytes);
        errdefer { unsafe { alloc.free(digest); } }

        const idx = _.nodes.items.len;
        if (_.nodes.buf.len == 0) _.nodes.alloc = alloc;
        try _.nodes.push(LlbVertexNode {
            digest: digest,
            op_bytes: op_bytes,
            description: try unsafe { alloc.dupe(u8, full_id) },
        });
        return idx;
    }

    /// Add an `ExecOp` vertex consuming `parent_idx` as its input rootfs and return its node index.
    pub fn addExec(
        *_,
        alloc: std.mem.Allocator,
        parent_idx: usize,
        args: []const []const u8,
        env: []const []const u8,
        cwd: []const u8,
        user: []const u8,
    ): !usize {
        const parent_digest = if (parent_idx < _.nodes.items.len) _.nodes.items[parent_idx].digest else "";
        const op = LlbExecOp {
            args: args,
            env: env,
            cwd: cwd,
            user: user,
            input_digest: parent_digest,
        };
        const op_bytes = try op.encodeOpAlloc(alloc);
        errdefer { unsafe { alloc.free(op_bytes); } }
        const digest = try computeLlbOpDigestAlloc(alloc, op_bytes);
        errdefer { unsafe { alloc.free(digest); } }

        const desc = if (args.len > 0) try unsafe { alloc.dupe(u8, args[0]) } else try unsafe { alloc.dupe(u8, "exec") };
        errdefer { unsafe { alloc.free(desc); } }

        const idx = _.nodes.items.len;
        if (_.nodes.buf.len == 0) _.nodes.alloc = alloc;
        try _.nodes.push(LlbVertexNode {
            digest: digest,
            op_bytes: op_bytes,
            description: desc,
        });
        return idx;
    }

    /// Add a `FileOp` vertex executing a `Mkfile` action on top of `parent_idx`.
    pub fn addMkfile(*_, alloc: std.mem.Allocator, parent_idx: usize, action: LlbMkfileAction): !usize {
        const parent_digest = if (parent_idx < _.nodes.items.len) _.nodes.items[parent_idx].digest else "";
        const mkf_bytes = try action.encodeProtoAlloc(alloc);
        defer { unsafe { alloc.free(mkf_bytes); } }

        let fa_w = ProtoWriter.init();
        defer fa_w.deinit(alloc);
        try fa_w.writeI64Field(alloc, 1, 0); // input 0
        try fa_w.writeI64Field(alloc, 3, 0); // output 0
        try fa_w.writeBytesField(alloc, 6, mkf_bytes); // mkfile = field 6

        let fop_w = ProtoWriter.init();
        defer fop_w.deinit(alloc);
        try fop_w.writeBytesField(alloc, 2, fa_w.buf.items); // actions = field 2

        let op_w = ProtoWriter.init();
        errdefer op_w.deinit(alloc);
        if (parent_digest.len > 0) {
            let inp_w = ProtoWriter.init();
            defer inp_w.deinit(alloc);
            try inp_w.writeStringField(alloc, 1, parent_digest);
            try op_w.writeBytesField(alloc, 1, inp_w.buf.items);
        }
        try op_w.writeBytesField(alloc, 4, fop_w.buf.items); // Op.file = field 4

        const op_bytes = try op_w.toOwnedSlice(alloc);
        errdefer { unsafe { alloc.free(op_bytes); } }
        const digest = try computeLlbOpDigestAlloc(alloc, op_bytes);
        errdefer { unsafe { alloc.free(digest); } }

        const idx = _.nodes.items.len;
        if (_.nodes.buf.len == 0) _.nodes.alloc = alloc;
        try _.nodes.push(LlbVertexNode {
            digest: digest,
            op_bytes: op_bytes,
            description: try std.fmt.allocPrint(alloc, "mkfile {s}", .{ action.path }),
        });
        return idx;
    }

    /// Marshal all vertices into a complete `LlbDefinition` ending with the terminal head op.
    pub fn marshalAlloc(alloc: std.mem.Allocator): !LlbDefinition {
        let def = LlbDefinition.init();
        errdefer def.deinit(alloc);

        let i: usize = 0;
        while (i < _.nodes.items.len) {
            try def.addOpBytes(alloc, _.nodes.items[i].op_bytes);
            i += 1;
        }
        // Terminal empty head op referencing the final vertex
        if (_.nodes.items.len > 0) {
            let head_w = ProtoWriter.init();
            defer head_w.deinit(alloc);
            let inp_w = ProtoWriter.init();
            defer inp_w.deinit(alloc);
            try inp_w.writeStringField(alloc, 1, _.nodes.items[_.nodes.items.len - 1].digest);
            try head_w.writeBytesField(alloc, 1, inp_w.buf.items);
            try def.addOpBytes(alloc, head_w.buf.items);
        }
        return def;
    }

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    pub fn nodeDigest(idx: usize): ([]const u8)? {
        if (idx >= _.nodes.items.len) return null;
        return _.nodes.items[idx].digest;
    }
}
