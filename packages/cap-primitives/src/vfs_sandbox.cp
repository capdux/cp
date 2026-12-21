// Pure-memory capability-confined virtual filesystem (MemoryCapFs) for deterministic
// sandbox testing, symlink-loop verification, and cross-platform capability simulation.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { CapabilityRights, SandboxPolicy } from "./ambient_authority.cp";
import { CapIoError } from "./errors.cp";
import {
    DirOptions,
    FileType,
    FollowSymlinks,
    Metadata,
    OpenOptions,
    Permissions,
    ReadDir,
} from "./fs_types.cp";
import { ManualResolver, prepareParentOp } from "./manually_open.cp";
import { MAX_SYMLINK_EXPANSIONS, isAbsolutePath } from "./path_sandbox.cp";
import { SystemTime } from "./time.cp";

pub const VfsInodeId = u64;

/// Node kind inside `MemoryCapFs`.
pub const VfsNodeKind = enum(u8) {
    file,
    dir,
    symlink,
};

/// Directory child link mapping a filename to an inode ID.
pub struct VfsDirChild {
    name: []u8;
    inode: VfsInodeId;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
    }
}

/// In-memory inode storing file bytes, directory children, or symlink target.
pub struct VfsInode {
    id: VfsInodeId;
    kind: VfsNodeKind;
    mode: u32;
    nlink: u64;
    uid: u32;
    gid: u32;
    created: SystemTime;
    modified: SystemTime;
    accessed: SystemTime;
    data: std.ArrayListUnmanaged(u8);
    children: std.ArrayListUnmanaged(VfsDirChild);
    symlink_target: ([]u8)?;

    pub static fn initFile(id: VfsInodeId, mode: u32, now: SystemTime): VfsInode {
        return .{
            .id = id,
            .kind = .file,
            .mode = 0o100000 | (mode & 0o7777),
            .nlink = 1,
            .uid = 0,
            .gid = 0,
            .created = now,
            .modified = now,
            .accessed = now,
            .data = .empty,
            .children = .empty,
            .symlink_target = null,
        };
    }

    pub static fn initDir(id: VfsInodeId, mode: u32, now: SystemTime): VfsInode {
        return .{
            .id = id,
            .kind = .dir,
            .mode = 0o040000 | (mode & 0o7777),
            .nlink = 2,
            .uid = 0,
            .gid = 0,
            .created = now,
            .modified = now,
            .accessed = now,
            .data = .empty,
            .children = .empty,
            .symlink_target = null,
        };
    }

    pub static fn initSymlink(allocator: std.mem.Allocator, id: VfsInodeId, target: []const u8, now: SystemTime): VfsInode! {
        const dup = try unsafe { allocator.dupe(u8, target) };
        return .{
            .id = id,
            .kind = .symlink,
            .mode = 0o120777,
            .nlink = 1,
            .uid = 0,
            .gid = 0,
            .created = now,
            .modified = now,
            .accessed = now,
            .data = .empty,
            .children = .empty,
            .symlink_target = dup,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.data.deinit(allocator);
        let i: usize = 0;
        while (i < _.children.items.len) {
            _.children.items[i].deinit(allocator);
            i += 1;
        }
        _.children.deinit(allocator);
        if (t := _.symlink_target) {
            unsafe { allocator.free(t); }
            _.symlink_target = null;
        }
    }

    pub fn fileType(): FileType {
        return switch (_.kind) {
            .file => FileType.file(),
            .dir => FileType.dir(),
            .symlink => FileType.symlink(),
        };
    }

    pub fn toMetadata(): Metadata {
        const sz: u64 = switch (_.kind) {
            .file => _.data.items.len,
            .dir => _.children.items.len,
            .symlink => if (t := _.symlink_target) t.len else 0,
        };
        return .{
            .file_type = _.fileType(),
            .len = sz,
            .permissions = Permissions.fromMode(_.mode & 0o7777),
            .modified = _.modified,
            .accessed = _.accessed,
            .created = _.created,
            .dev = 1,
            .ino = _.id,
            .mode = _.mode,
            .nlink = _.nlink,
            .uid = _.uid,
            .gid = _.gid,
            .rdev = 0,
            .blksize = 4096,
            .blocks = (sz + 511) / 512,
        };
    }

    pub fn findChild(name: []const u8): VfsInodeId? {
        let i: usize = 0;
        while (i < _.children.items.len) {
            if (std.mem.eql(u8, _.children.items[i].name, name)) {
                return _.children.items[i].inode;
            }
            i += 1;
        }
        return null;
    }

    pub fn findChildIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.children.items.len) {
            if (std.mem.eql(u8, _.children.items[i].name, name)) {
                return i;
            }
            i += 1;
        }
        return null;
    }
}

/// Capability directory token scoped to a specific inode inside `MemoryCapFs`.
pub struct VfsCapDir {
    root_inode: VfsInodeId;
    rights: CapabilityRights = CapabilityRights.full();

    pub fn attenuate(allowed: CapabilityRights): VfsCapDir {
        return .{
            .root_inode = _.root_inode,
            .rights = _.rights.attenuate(allowed),
        };
    }
}

/// Open file cursor inside `MemoryCapFs`.
pub struct VfsFileCursor {
    inode: VfsInodeId;
    offset: usize = 0;
    can_read: bool = false;
    can_write: bool = false;
    append_mode: bool = false;
}

/// Pure-memory capability-confined filesystem implementing `ManualResolver` beneath-root semantics.
pub struct MemoryCapFs {
    allocator: std.mem.Allocator;
    inodes: std.AutoHashMapUnmanaged(VfsInodeId, VfsInode);
    next_inode: VfsInodeId;
    root_inode: VfsInodeId;
    current_time: SystemTime;
    policy: SandboxPolicy;

    pub static fn init(allocator: std.mem.Allocator): MemoryCapFs! {
        let fs = MemoryCapFs{
            .allocator = allocator,
            .inodes = .{},
            .next_inode = 2,
            .root_inode = 1,
            .current_time = SystemTime.unixEpoch(),
            .policy = SandboxPolicy.defaultPolicy(),
        };
        errdefer fs.deinit();
        try fs.inodes.put(allocator, 1, VfsInode.initDir(1, 0o755, fs.current_time));
        return fs;
    }

    pub fn deinit(*_) {
        let iter = _.inodes.valueIterator();
        while (node := iter.next()) {
            node.deinit(_.allocator);
        }
        _.inodes.deinit(_.allocator);
    }

    pub fn rootCap(): VfsCapDir {
        return .{
            .root_inode = _.root_inode,
            .rights = CapabilityRights.full(),
        };
    }

    pub fn setPolicy(*_, policy: SandboxPolicy) {
        _.policy = policy;
    }

    pub fn setClock(*_, now: SystemTime) {
        _.current_time = now;
    }

    pub fn inodeCount(): usize {
        return _.inodes.count();
    }

    fn allocInodeId(*_): VfsInodeId {
        const id = _.next_inode;
        _.next_inode += 1;
        return id;
    }

    fn lookupChild(dir_id: VfsInodeId, name: []const u8): VfsInodeId! {
        let dir_node = _.inodes.getPtr(dir_id) orelse return CapIoError.NotFound;
        if (dir_node.kind != .dir) {
            return CapIoError.NotADirectory;
        }
        return dir_node.findChild(name) orelse CapIoError.NotFound;
    }

    /// Resolve a relative path beneath `cap` using `ManualResolver`, expanding relative symlinks
    /// and strictly rejecting escapes, absolute paths, and symlink loops.
    pub fn resolveInode(*_, cap: VfsCapDir, rel_path: []const u8, follow_final: FollowSymlinks): VfsInodeId! {
        let resolver = try ManualResolver.init(_.allocator, rel_path, follow_final, _.policy.max_symlink_depth);
        defer resolver.deinit();

        let dir_stack = ManagedVec<VfsInodeId>.init(_.allocator);
        try dir_stack.push(cap.root_inode);

        while (true) {
            const step = try resolver.nextStep();
            switch (step) {
                .done => {
                    return dir_stack.items[dir_stack.items.len - 1];
                },
                .inspect => |info| {
                    // Synchronize dir_stack with resolver depth (in case `..` popped segments).
                    while (dir_stack.items.len > resolver.depth() + 1) {
                        * = dir_stack.pop();
                    }
                    const cur_dir = dir_stack.items[dir_stack.items.len - 1];
                    const child_id = _.lookupChild(cur_dir, info.name) catch |e| {
                        unsafe { _.allocator.free(info.name); }
                        return e;
                    };
                    let child_node = _.inodes.getPtr(child_id) orelse {
                        unsafe { _.allocator.free(info.name); }
                        return CapIoError.NotFound;
                    };

                    if (child_node.kind == .symlink && info.follow_symlink) {
                        unsafe { _.allocator.free(info.name); }
                        if (!_.policy.allow_symlinks) {
                            return CapIoError.PermissionDenied;
                        }
                        const target = child_node.symlink_target orelse return CapIoError.InvalidData;
                        try resolver.expandSymlink(target);
                        continue;
                    }

                    if (!info.is_final && child_node.kind != .dir) {
                        unsafe { _.allocator.free(info.name); }
                        return CapIoError.NotADirectory;
                    }
                    if (info.is_final && resolver.requiresDirectory() && child_node.kind != .dir) {
                        unsafe { _.allocator.free(info.name); }
                        return CapIoError.NotADirectory;
                    }

                    try resolver.acceptComponent(info.name);
                    try dir_stack.push(child_id);
                },
            }
        }
    }

    pub fn openDir(*_, cap: VfsCapDir, rel_path: []const u8): VfsCapDir! {
        const id = try _.resolveInode(cap, rel_path, .yes);
        let node = _.inodes.getPtr(id) orelse return CapIoError.NotFound;
        if (node.kind != .dir) {
            return CapIoError.NotADirectory;
        }
        return .{
            .root_inode = id,
            .rights = cap.rights,
        };
    }

    pub fn createDir(*_, cap: VfsCapDir, rel_path: []const u8, opts: DirOptions): void! {
        if (!cap.rights.hasCreate()) {
            return CapIoError.PermissionDenied;
        }
        let target = try prepareParentOp(_.allocator, rel_path);
        defer target.deinit();

        const parent_id = try _.resolveInode(cap, target.parentRel(), .yes);
        let parent_node = _.inodes.getPtr(parent_id) orelse return CapIoError.NotFound;
        if (parent_node.kind != .dir) {
            return CapIoError.NotADirectory;
        }
        if (parent_node.findChild(target.baseName()) != null) {
            return CapIoError.AlreadyExists;
        }

        const new_id = _.allocInodeId();
        const name_dup = try unsafe { _.allocator.dupe(u8, target.baseName()) };
        errdefer { unsafe { _.allocator.free(name_dup); } }

        try _.inodes.put(_.allocator, new_id, VfsInode.initDir(new_id, opts.unixMode(), _.current_time));
        let p2 = _.inodes.getPtr(parent_id).?;
        try p2.children.append(_.allocator, .{ .name = name_dup, .inode = new_id });
        p2.nlink += 1;
        p2.modified = _.current_time;
    }

    pub fn createDirAll(*_, cap: VfsCapDir, rel_path: []const u8, opts: DirOptions): void! {
        if (!cap.rights.hasCreate()) {
            return CapIoError.PermissionDenied;
        }
        let resolver = try ManualResolver.init(_.allocator, rel_path, .yes, _.policy.max_symlink_depth);
        defer resolver.deinit();

        let cur_id = cap.root_inode;
        let stack = ManagedVec<VfsInodeId>.init(_.allocator);
        try stack.push(cur_id);

        while (true) {
            const step = try resolver.nextStep();
            switch (step) {
                .done => { return; },
                .inspect => |info| {
                    while (stack.items.len > resolver.depth() + 1) {
                        * = stack.pop();
                    }
                    cur_id = stack.items[stack.items.len - 1];
                    let cur_node = _.inodes.getPtr(cur_id).?;
                    if (existing := cur_node.findChild(info.name)) {
                        let child = _.inodes.getPtr(existing).?;
                        if (child.kind != .dir) {
                            unsafe { _.allocator.free(info.name); }
                            return CapIoError.NotADirectory;
                        }
                        try resolver.acceptComponent(info.name);
                        try stack.push(existing);
                    } else {
                        const new_id = _.allocInodeId();
                        const name_dup = try unsafe { _.allocator.dupe(u8, info.name) };
                        errdefer { unsafe { _.allocator.free(name_dup); } }
                        try _.inodes.put(_.allocator, new_id, VfsInode.initDir(new_id, opts.unixMode(), _.current_time));
                        let p2 = _.inodes.getPtr(cur_id).?;
                        try p2.children.append(_.allocator, .{ .name = name_dup, .inode = new_id });
                        try resolver.acceptComponent(info.name);
                        try stack.push(new_id);
                    }
                },
            }
        }
    }

    pub fn writeFile(*_, cap: VfsCapDir, rel_path: []const u8, contents: []const u8): void! {
        if (!cap.rights.hasWrite() || !cap.rights.hasCreate()) {
            return CapIoError.PermissionDenied;
        }
        let target = try prepareParentOp(_.allocator, rel_path);
        defer target.deinit();

        const parent_id = try _.resolveInode(cap, target.parentRel(), .yes);
        let parent_node = _.inodes.getPtr(parent_id) orelse return CapIoError.NotFound;
        if (parent_node.kind != .dir) {
            return CapIoError.NotADirectory;
        }

        if (existing := parent_node.findChild(target.baseName())) {
            let node = _.inodes.getPtr(existing).?;
            if (node.kind == .dir) {
                return CapIoError.IsADirectory;
            }
            if (node.kind == .symlink) {
                const resolved = try _.resolveInode(cap, rel_path, .yes);
                let target_node = _.inodes.getPtr(resolved).?;
                if (target_node.kind != .file) return CapIoError.IsADirectory;
                target_node.data.clearRetainingCapacity();
                try target_node.data.appendSlice(_.allocator, contents);
                target_node.modified = _.current_time;
                return;
            }
            node.data.clearRetainingCapacity();
            try node.data.appendSlice(_.allocator, contents);
            node.modified = _.current_time;
            return;
        }

        const new_id = _.allocInodeId();
        const name_dup = try unsafe { _.allocator.dupe(u8, target.baseName()) };
        errdefer { unsafe { _.allocator.free(name_dup); } }

        let file_node = VfsInode.initFile(new_id, 0o644, _.current_time);
        errdefer file_node.deinit(_.allocator);
        try file_node.data.appendSlice(_.allocator, contents);

        try _.inodes.put(_.allocator, new_id, file_node);
        let p2 = _.inodes.getPtr(parent_id).?;
        try p2.children.append(_.allocator, .{ .name = name_dup, .inode = new_id });
        p2.modified = _.current_time;
    }

    pub fn readFile(*_, allocator: std.mem.Allocator, cap: VfsCapDir, rel_path: []const u8): ([]u8)! {
        if (!cap.rights.hasRead()) {
            return CapIoError.PermissionDenied;
        }
        const id = try _.resolveInode(cap, rel_path, .yes);
        let node = _.inodes.getPtr(id) orelse return CapIoError.NotFound;
        if (node.kind == .dir) {
            return CapIoError.IsADirectory;
        }
        if (node.kind != .file) {
            return CapIoError.InvalidInput;
        }
        node.accessed = _.current_time;
        return unsafe { allocator.dupe(u8, node.data.items) };
    }

    pub fn createSymlink(*_, cap: VfsCapDir, target_path: []const u8, link_path: []const u8): void! {
        if (!cap.rights.hasSymlink()) {
            return CapIoError.PermissionDenied;
        }
        if (isAbsolutePath(target_path)) {
            return CapIoError.EscapeAttempt;
        }
        let target = try prepareParentOp(_.allocator, link_path);
        defer target.deinit();

        const parent_id = try _.resolveInode(cap, target.parentRel(), .yes);
        let parent_node = _.inodes.getPtr(parent_id) orelse return CapIoError.NotFound;
        if (parent_node.kind != .dir) {
            return CapIoError.NotADirectory;
        }
        if (parent_node.findChild(target.baseName()) != null) {
            return CapIoError.AlreadyExists;
        }

        const new_id = _.allocInodeId();
        const name_dup = try unsafe { _.allocator.dupe(u8, target.baseName()) };
        errdefer { unsafe { _.allocator.free(name_dup); } }

        const sym_node = try VfsInode.initSymlink(_.allocator, new_id, target_path, _.current_time);
        try _.inodes.put(_.allocator, new_id, sym_node);
        let p2 = _.inodes.getPtr(parent_id).?;
        try p2.children.append(_.allocator, .{ .name = name_dup, .inode = new_id });
    }

    /// Inject a raw (possibly absolute) symlink directly into VFS for escape-rejection tests.
    pub fn injectRawSymlinkForTest(*_, cap: VfsCapDir, raw_target: []const u8, link_path: []const u8): void! {
        let target = try prepareParentOp(_.allocator, link_path);
        defer target.deinit();
        const parent_id = try _.resolveInode(cap, target.parentRel(), .yes);
        const new_id = _.allocInodeId();
        const name_dup = try unsafe { _.allocator.dupe(u8, target.baseName()) };
        errdefer { unsafe { _.allocator.free(name_dup); } }
        const sym_node = try VfsInode.initSymlink(_.allocator, new_id, raw_target, _.current_time);
        try _.inodes.put(_.allocator, new_id, sym_node);
        let p2 = _.inodes.getPtr(parent_id).?;
        try p2.children.append(_.allocator, .{ .name = name_dup, .inode = new_id });
    }

    pub fn hardLink(*_, cap: VfsCapDir, src_path: []const u8, dst_path: []const u8): void! {
        if (!cap.rights.hasHardLink()) {
            return CapIoError.PermissionDenied;
        }
        const src_id = try _.resolveInode(cap, src_path, .no);
        let src_node = _.inodes.getPtr(src_id) orelse return CapIoError.NotFound;
        if (src_node.kind == .dir) {
            return CapIoError.PermissionDenied;
        }

        let target = try prepareParentOp(_.allocator, dst_path);
        defer target.deinit();
        const parent_id = try _.resolveInode(cap, target.parentRel(), .yes);
        let parent_node = _.inodes.getPtr(parent_id) orelse return CapIoError.NotFound;
        if (parent_node.kind != .dir) {
            return CapIoError.NotADirectory;
        }
        if (parent_node.findChild(target.baseName()) != null) {
            return CapIoError.AlreadyExists;
        }

        const name_dup = try unsafe { _.allocator.dupe(u8, target.baseName()) };
        errdefer { unsafe { _.allocator.free(name_dup); } }
        try parent_node.children.append(_.allocator, .{ .name = name_dup, .inode = src_id });
        let s2 = _.inodes.getPtr(src_id).?;
        s2.nlink += 1;
    }

    pub fn removeFile(*_, cap: VfsCapDir, rel_path: []const u8): void! {
        if (!cap.rights.hasRemove()) {
            return CapIoError.PermissionDenied;
        }
        let target = try prepareParentOp(_.allocator, rel_path);
        defer target.deinit();
        const parent_id = try _.resolveInode(cap, target.parentRel(), .yes);
        let parent_node = _.inodes.getPtr(parent_id) orelse return CapIoError.NotFound;
        if (parent_node.kind != .dir) {
            return CapIoError.NotADirectory;
        }
        const idx = parent_node.findChildIndex(target.baseName()) orelse return CapIoError.NotFound;
        const child_id = parent_node.children.items[idx].inode;
        let child_node = _.inodes.getPtr(child_id) orelse return CapIoError.NotFound;
        if (child_node.kind == .dir) {
            return CapIoError.IsADirectory;
        }

        let removed = parent_node.children.orderedRemove(idx);
        removed.deinit(_.allocator);
        if (child_node.nlink <= 1) {
            if (kv := _.inodes.fetchRemove(child_id)) {
                let n = kv.value;
                n.deinit(_.allocator);
            }
        } else {
            child_node.nlink -= 1;
        }
    }

    pub fn removeDir(*_, cap: VfsCapDir, rel_path: []const u8): void! {
        if (!cap.rights.hasRemove()) {
            return CapIoError.PermissionDenied;
        }
        let target = try prepareParentOp(_.allocator, rel_path);
        defer target.deinit();
        const parent_id = try _.resolveInode(cap, target.parentRel(), .yes);
        let parent_node = _.inodes.getPtr(parent_id) orelse return CapIoError.NotFound;
        if (parent_node.kind != .dir) {
            return CapIoError.NotADirectory;
        }
        const idx = parent_node.findChildIndex(target.baseName()) orelse return CapIoError.NotFound;
        const child_id = parent_node.children.items[idx].inode;
        let child_node = _.inodes.getPtr(child_id) orelse return CapIoError.NotFound;
        if (child_node.kind != .dir) {
            return CapIoError.NotADirectory;
        }
        if (child_node.children.items.len > 0) {
            return CapIoError.DirectoryNotEmpty;
        }
        let removed = parent_node.children.orderedRemove(idx);
        removed.deinit(_.allocator);
        if (kv := _.inodes.fetchRemove(child_id)) {
            let n = kv.value;
            n.deinit(_.allocator);
        }
    }

    pub fn stat(*_, cap: VfsCapDir, rel_path: []const u8, follow: FollowSymlinks): Metadata! {
        if (!cap.rights.hasStat()) {
            return CapIoError.PermissionDenied;
        }
        const id = try _.resolveInode(cap, rel_path, follow);
        let node = _.inodes.getPtr(id) orelse return CapIoError.NotFound;
        return node.toMetadata();
    }

    pub fn readDir(*_, allocator: std.mem.Allocator, cap: VfsCapDir, rel_path: []const u8): ReadDir! {
        if (!cap.rights.hasReadDir()) {
            return CapIoError.PermissionDenied;
        }
        const id = try _.resolveInode(cap, rel_path, .yes);
        let node = _.inodes.getPtr(id) orelse return CapIoError.NotFound;
        if (node.kind != .dir) {
            return CapIoError.NotADirectory;
        }
        let rd = ReadDir.init(allocator);
        errdefer rd.deinit();
        let i: usize = 0;
        while (i < node.children.items.len) {
            const ch = node.children.items[i];
            let child_node = _.inodes.getPtr(ch.inode).?;
            try rd.append(ch.name, child_node.fileType(), ch.inode);
            i += 1;
        }
        return rd;
    }
}
