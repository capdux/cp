// Protobuf & gRPC definitions for `pb`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/pb.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_PB: []const u8 = "pb";

pub enum LlbOpOp {
    Exec,
    Source,
    File,
    Build,
    Merge,
    Diff,
    Passthrough,

    pub static fn default(): LlbOpOp {
        return LlbOpOp.Exec;
    }

    pub fn toI32(): i32 {
        switch (_) {
            LlbOpOp.Exec => return 0,
            LlbOpOp.Source => return 1,
            LlbOpOp.File => return 2,
            LlbOpOp.Build => return 3,
            LlbOpOp.Merge => return 4,
            LlbOpOp.Diff => return 5,
            LlbOpOp.Passthrough => return 6,
        }
    }

    pub static fn fromI32(val: i32): LlbOpOp? {
        switch (val) {
            0 => return LlbOpOp.Exec,
            1 => return LlbOpOp.Source,
            2 => return LlbOpOp.File,
            3 => return LlbOpOp.Build,
            4 => return LlbOpOp.Merge,
            5 => return LlbOpOp.Diff,
            6 => return LlbOpOp.Passthrough,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            LlbOpOp.Exec => return "Exec",
            LlbOpOp.Source => return "Source",
            LlbOpOp.File => return "File",
            LlbOpOp.Build => return "Build",
            LlbOpOp.Merge => return "Merge",
            LlbOpOp.Diff => return "Diff",
            LlbOpOp.Passthrough => return "Passthrough",
        }
    }
}

pub enum LlbFileActionAction {
    Copy,
    Mkfile,
    Mkdir,
    Rm,
    Symlink,

    pub static fn default(): LlbFileActionAction {
        return LlbFileActionAction.Copy;
    }

    pub fn toI32(): i32 {
        switch (_) {
            LlbFileActionAction.Copy => return 0,
            LlbFileActionAction.Mkfile => return 1,
            LlbFileActionAction.Mkdir => return 2,
            LlbFileActionAction.Rm => return 3,
            LlbFileActionAction.Symlink => return 4,
        }
    }

    pub static fn fromI32(val: i32): LlbFileActionAction? {
        switch (val) {
            0 => return LlbFileActionAction.Copy,
            1 => return LlbFileActionAction.Mkfile,
            2 => return LlbFileActionAction.Mkdir,
            3 => return LlbFileActionAction.Rm,
            4 => return LlbFileActionAction.Symlink,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            LlbFileActionAction.Copy => return "Copy",
            LlbFileActionAction.Mkfile => return "Mkfile",
            LlbFileActionAction.Mkdir => return "Mkdir",
            LlbFileActionAction.Rm => return "Rm",
            LlbFileActionAction.Symlink => return "Symlink",
        }
    }
}

/// changes to this structure must be represented in json.go.
pub enum LlbUserOptUser {
    ByName,
    ById,

    pub static fn default(): LlbUserOptUser {
        return LlbUserOptUser.ByName;
    }

    pub fn toI32(): i32 {
        switch (_) {
            LlbUserOptUser.ByName => return 0,
            LlbUserOptUser.ById => return 1,
        }
    }

    pub static fn fromI32(val: i32): LlbUserOptUser? {
        switch (val) {
            0 => return LlbUserOptUser.ByName,
            1 => return LlbUserOptUser.ById,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            LlbUserOptUser.ByName => return "ByName",
            LlbUserOptUser.ById => return "ById",
        }
    }
}

pub enum LlbNetMode {
    Unset,
    Host,
    None,

    pub static fn default(): LlbNetMode {
        return LlbNetMode.Unset;
    }

    pub fn toI32(): i32 {
        switch (_) {
            LlbNetMode.Unset => return 0,
            LlbNetMode.Host => return 1,
            LlbNetMode.None => return 2,
        }
    }

    pub static fn fromI32(val: i32): LlbNetMode? {
        switch (val) {
            0 => return LlbNetMode.Unset,
            1 => return LlbNetMode.Host,
            2 => return LlbNetMode.None,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            LlbNetMode.Unset => return "Unset",
            LlbNetMode.Host => return "Host",
            LlbNetMode.None => return "None",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub enum LlbSecurityMode {
    Sandbox,
    Insecure,

    pub static fn default(): LlbSecurityMode {
        return LlbSecurityMode.Sandbox;
    }

    pub fn toI32(): i32 {
        switch (_) {
            LlbSecurityMode.Sandbox => return 0,
            LlbSecurityMode.Insecure => return 1,
        }
    }

    pub static fn fromI32(val: i32): LlbSecurityMode? {
        switch (val) {
            0 => return LlbSecurityMode.Sandbox,
            1 => return LlbSecurityMode.Insecure,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            LlbSecurityMode.Sandbox => return "Sandbox",
            LlbSecurityMode.Insecure => return "Insecure",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// MountType defines a type of a mount from a supported set
pub enum LlbMountType {
    Bind,
    Secret,
    Ssh,
    Cache,
    Tmpfs,

    pub static fn default(): LlbMountType {
        return LlbMountType.Bind;
    }

    pub fn toI32(): i32 {
        switch (_) {
            LlbMountType.Bind => return 0,
            LlbMountType.Secret => return 1,
            LlbMountType.Ssh => return 2,
            LlbMountType.Cache => return 3,
            LlbMountType.Tmpfs => return 4,
        }
    }

    pub static fn fromI32(val: i32): LlbMountType? {
        switch (val) {
            0 => return LlbMountType.Bind,
            1 => return LlbMountType.Secret,
            2 => return LlbMountType.Ssh,
            3 => return LlbMountType.Cache,
            4 => return LlbMountType.Tmpfs,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            LlbMountType.Bind => return "Bind",
            LlbMountType.Secret => return "Secret",
            LlbMountType.Ssh => return "Ssh",
            LlbMountType.Cache => return "Cache",
            LlbMountType.Tmpfs => return "Tmpfs",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// MountContentCache ...
pub enum LlbMountContentCache {
    Default,
    On,
    Off,

    pub static fn default(): LlbMountContentCache {
        return LlbMountContentCache.Default;
    }

    pub fn toI32(): i32 {
        switch (_) {
            LlbMountContentCache.Default => return 0,
            LlbMountContentCache.On => return 1,
            LlbMountContentCache.Off => return 2,
        }
    }

    pub static fn fromI32(val: i32): LlbMountContentCache? {
        switch (val) {
            0 => return LlbMountContentCache.Default,
            1 => return LlbMountContentCache.On,
            2 => return LlbMountContentCache.Off,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            LlbMountContentCache.Default => return "Default",
            LlbMountContentCache.On => return "On",
            LlbMountContentCache.Off => return "Off",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
/// CacheSharingOpt defines different sharing modes for cache mount
pub enum LlbCacheSharingOpt {
    Shared,
    Private,
    Locked,

    pub static fn default(): LlbCacheSharingOpt {
        return LlbCacheSharingOpt.Shared;
    }

    pub fn toI32(): i32 {
        switch (_) {
            LlbCacheSharingOpt.Shared => return 0,
            LlbCacheSharingOpt.Private => return 1,
            LlbCacheSharingOpt.Locked => return 2,
        }
    }

    pub static fn fromI32(val: i32): LlbCacheSharingOpt? {
        switch (val) {
            0 => return LlbCacheSharingOpt.Shared,
            1 => return LlbCacheSharingOpt.Private,
            2 => return LlbCacheSharingOpt.Locked,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            LlbCacheSharingOpt.Shared => return "Shared",
            LlbCacheSharingOpt.Private => return "Private",
            LlbCacheSharingOpt.Locked => return "Locked",
        }
    }
}

/// Op represents a vertex of the LLB DAG.
pub struct LlbOp {
    /// changes to this structure must be represented in json.go.
    /// inputs is a set of input edges.
    pub inputs: []const []const u8;
    pub platform: ([]const u8)?;
    pub constraints: ([]const u8)?;
    pub op: ([]const u8)?;

    pub static fn default(): LlbOp {
        return LlbOp{
            .inputs = &.{},
            .platform = null,
            .constraints = null,
            .op = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.Op";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Platform is github.com/opencontainers/image-spec/specs-go/v1.Platform
pub struct LlbPlatform {
    pub architecture: []const u8;
    pub os: []const u8;
    pub variant: []const u8;
    pub os_version: []const u8;
    /// unused
    pub os_features: []const []const u8;

    pub static fn default(): LlbPlatform {
        return LlbPlatform{
            .architecture = "",
            .os = "",
            .variant = "",
            .os_version = "",
            .os_features = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.Platform";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.architecture);
        try w.writeStringField(alloc, 2, _.os);
        try w.writeStringField(alloc, 3, _.variant);
        try w.writeStringField(alloc, 4, _.os_version);
        return try w.toOwnedSlice(alloc);
    }
}

/// Input represents an input edge for an Op.
pub struct LlbInput {
    /// digest of the marshaled input Op
    pub digest: []const u8;
    /// output index of the input Op
    pub index: i64;

    pub static fn default(): LlbInput {
        return LlbInput{
            .digest = "",
            .index = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.Input";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.digest);
        try w.writeInt64Field(alloc, 2, _.index);
        return try w.toOwnedSlice(alloc);
    }
}

/// ExecOp executes a command in a container.
pub struct LlbExecOp {
    pub meta: ([]const u8)?;
    pub mounts: []const []const u8;
    pub network: i32;
    pub security: i32;
    pub secretenv: []const []const u8;
    pub cdi_devices: []const []const u8;

    pub static fn default(): LlbExecOp {
        return LlbExecOp{
            .meta = null,
            .mounts = &.{},
            .network = 0,
            .security = 0,
            .secretenv = &.{},
            .cdi_devices = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.ExecOp";
    }

    pub static fn fieldCount(): usize {
        return 6;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt32Field(alloc, 3, _.network);
        try w.writeInt32Field(alloc, 4, _.security);
        return try w.toOwnedSlice(alloc);
    }
}

/// Meta is a set of arguments for ExecOp.
/// Meta is unrelated to LLB metadata.
/// FIXME: rename (ExecContext? ExecArgs?)
pub struct LlbMeta {
    pub args: []const []const u8;
    pub env: []const []const u8;
    pub cwd: []const u8;
    pub user: []const u8;
    pub proxy_env: ([]const u8)?;
    pub extra_hosts: []const []const u8;
    pub hostname: []const u8;
    pub ulimit: []const []const u8;
    pub cgroup_parent: []const u8;
    pub remove_mount_stubs_recursive: bool;
    pub valid_exit_codes: []const []const u8;

    pub static fn default(): LlbMeta {
        return LlbMeta{
            .args = &.{},
            .env = &.{},
            .cwd = "",
            .user = "",
            .proxy_env = null,
            .extra_hosts = &.{},
            .hostname = "",
            .ulimit = &.{},
            .cgroup_parent = "",
            .remove_mount_stubs_recursive = false,
            .valid_exit_codes = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.Meta";
    }

    pub static fn fieldCount(): usize {
        return 11;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 3, _.cwd);
        try w.writeStringField(alloc, 4, _.user);
        try w.writeStringField(alloc, 7, _.hostname);
        try w.writeStringField(alloc, 10, _.cgroup_parent);
        try w.writeBoolField(alloc, 11, _.remove_mount_stubs_recursive);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbHostIp {
    pub host: []const u8;
    pub ip: []const u8;

    pub static fn default(): LlbHostIp {
        return LlbHostIp{
            .host = "",
            .ip = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.HostIp";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.host);
        try w.writeStringField(alloc, 2, _.ip);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbUlimit {
    pub name: []const u8;
    pub soft: i64;
    pub hard: i64;

    pub static fn default(): LlbUlimit {
        return LlbUlimit{
            .name = "",
            .soft = 0,
            .hard = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.Ulimit";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.name);
        try w.writeInt64Field(alloc, 2, _.soft);
        try w.writeInt64Field(alloc, 3, _.hard);
        return try w.toOwnedSlice(alloc);
    }
}

/// SecretEnv is an environment variable that is backed by a secret.
pub struct LlbSecretEnv {
    pub id: []const u8;
    pub name: []const u8;
    pub optional: bool;

    pub static fn default(): LlbSecretEnv {
        return LlbSecretEnv{
            .id = "",
            .name = "",
            .optional = false,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.SecretEnv";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        try w.writeStringField(alloc, 2, _.name);
        try w.writeBoolField(alloc, 3, _.optional);
        return try w.toOwnedSlice(alloc);
    }
}

/// CDIDevice specifies a CDI device information.
pub struct LlbCdiDevice {
    /// Fully qualified CDI device name (e.g., vendor.com/gpu=gpudevice1)
    /// <https://github.com/cncf-tags/container-device-interface/blob/main/SPEC.md>
    pub name: []const u8;
    /// Optional defines if CDI device is required.
    pub optional: bool;

    pub static fn default(): LlbCdiDevice {
        return LlbCdiDevice{
            .name = "",
            .optional = false,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.CdiDevice";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.name);
        try w.writeBoolField(alloc, 2, _.optional);
        return try w.toOwnedSlice(alloc);
    }
}

/// Mount specifies how to mount an input Op as a filesystem.
pub struct LlbMount {
    pub input: i64;
    pub selector: []const u8;
    pub dest: []const u8;
    pub output: i64;
    pub readonly: bool;
    pub mount_type: i32;
    pub tmpfs_opt: ([]const u8)?;
    pub cache_opt: ([]const u8)?;
    pub secret_opt: ([]const u8)?;
    pub ssh_opt: ([]const u8)?;
    pub result_id: []const u8;
    pub content_cache: i32;

    pub static fn default(): LlbMount {
        return LlbMount{
            .input = 0,
            .selector = "",
            .dest = "",
            .output = 0,
            .readonly = false,
            .mount_type = 0,
            .tmpfs_opt = null,
            .cache_opt = null,
            .secret_opt = null,
            .ssh_opt = null,
            .result_id = "",
            .content_cache = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.Mount";
    }

    pub static fn fieldCount(): usize {
        return 12;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 1, _.input);
        try w.writeStringField(alloc, 2, _.selector);
        try w.writeStringField(alloc, 3, _.dest);
        try w.writeInt64Field(alloc, 4, _.output);
        try w.writeBoolField(alloc, 5, _.readonly);
        try w.writeInt32Field(alloc, 6, _.mount_type);
        try w.writeStringField(alloc, 23, _.result_id);
        try w.writeInt32Field(alloc, 24, _.content_cache);
        return try w.toOwnedSlice(alloc);
    }
}

/// TmpfsOpt defines options describing tpmfs mounts
pub struct LlbTmpfsOpt {
    /// Specify an upper limit on the size of the filesystem.
    pub size: i64;

    pub static fn default(): LlbTmpfsOpt {
        return LlbTmpfsOpt{
            .size = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.TmpfsOpt";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 1, _.size);
        return try w.toOwnedSlice(alloc);
    }
}

/// CacheOpt defines options specific to cache mounts
pub struct LlbCacheOpt {
    /// ID is an optional namespace for the mount
    pub id: []const u8;
    /// Sharing is the sharing mode for the mount
    pub sharing: i32;

    pub static fn default(): LlbCacheOpt {
        return LlbCacheOpt{
            .id = "",
            .sharing = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.CacheOpt";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        try w.writeInt32Field(alloc, 2, _.sharing);
        return try w.toOwnedSlice(alloc);
    }
}

/// SecretOpt defines options describing secret mounts
pub struct LlbSecretOpt {
    /// ID of secret. Used for quering the value.
    pub id: []const u8;
    /// UID of secret file
    pub uid: u32;
    /// GID of secret file
    pub gid: u32;
    /// Mode is the filesystem mode of secret file
    pub mode: u32;
    /// Optional defines if secret value is required. Error is produced
    /// if value is not found and optional is false.
    pub optional: bool;

    pub static fn default(): LlbSecretOpt {
        return LlbSecretOpt{
            .id = "",
            .uid = 0,
            .gid = 0,
            .mode = 0,
            .optional = false,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.SecretOpt";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        try w.writeBoolField(alloc, 5, _.optional);
        return try w.toOwnedSlice(alloc);
    }
}

/// SSHOpt defines options describing ssh mounts
pub struct LlbSshOpt {
    /// ID of exposed ssh rule. Used for quering the value.
    pub id: []const u8;
    /// UID of agent socket
    pub uid: u32;
    /// GID of agent socket
    pub gid: u32;
    /// Mode is the filesystem mode of agent socket
    pub mode: u32;
    /// Optional defines if ssh socket is required. Error is produced
    /// if client does not expose ssh.
    pub optional: bool;

    pub static fn default(): LlbSshOpt {
        return LlbSshOpt{
            .id = "",
            .uid = 0,
            .gid = 0,
            .mode = 0,
            .optional = false,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.SshOpt";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        try w.writeBoolField(alloc, 5, _.optional);
        return try w.toOwnedSlice(alloc);
    }
}

/// SourceOp specifies a source such as build contexts and images.
pub struct LlbSourceOp {
    /// TODO: use source type or any type instead of URL protocol.
    /// identifier e.g. local://, docker-image://, git://, <https://...>
    pub identifier: []const u8;
    /// attrs are defined in attr.go
    pub attrs: []const ProtoKeyValue;

    pub static fn default(): LlbSourceOp {
        return LlbSourceOp{
            .identifier = "",
            .attrs = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.SourceOp";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.identifier);
        return try w.toOwnedSlice(alloc);
    }
}

/// BuildOp is used for nested build invocation.
/// BuildOp is experimental and can break without backwards compatibility
pub struct LlbBuildOp {
    pub builder: i64;
    pub inputs: []const ProtoKeyValue;
    pub def: ([]const u8)?;
    /// outputs
    pub attrs: []const ProtoKeyValue;

    pub static fn default(): LlbBuildOp {
        return LlbBuildOp{
            .builder = 0,
            .inputs = &.{},
            .def = null,
            .attrs = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.BuildOp";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 1, _.builder);
        return try w.toOwnedSlice(alloc);
    }
}

/// BuildInput is used for BuildOp.
pub struct LlbBuildInput {
    pub input: i64;

    pub static fn default(): LlbBuildInput {
        return LlbBuildInput{
            .input = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.BuildInput";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 1, _.input);
        return try w.toOwnedSlice(alloc);
    }
}

/// OpMetadata is a per-vertex metadata entry, which can be defined for arbitrary Op vertex and overridable on the run time.
pub struct LlbOpMetadata {
    /// ignore_cache specifies to ignore the cache for this Op.
    pub ignore_cache: bool;
    /// Description can be used for keeping any text fields that builder doesn't parse
    pub description: []const ProtoKeyValue;
    /// index 3 reserved for WorkerConstraint in previous versions
    /// WorkerConstraint worker_constraint = 3;
    pub export_cache: ([]const u8)?;
    pub caps: []const ProtoKeyValue;
    pub progress_group: ([]const u8)?;
    pub linux_resources: ([]const u8)?;

    pub static fn default(): LlbOpMetadata {
        return LlbOpMetadata{
            .ignore_cache = false,
            .description = &.{},
            .export_cache = null,
            .caps = &.{},
            .progress_group = null,
            .linux_resources = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.OpMetadata";
    }

    pub static fn fieldCount(): usize {
        return 6;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeBoolField(alloc, 1, _.ignore_cache);
        return try w.toOwnedSlice(alloc);
    }
}

/// Source is a source mapping description for a file
pub struct LlbSource {
    pub locations: []const ProtoKeyValue;
    pub infos: []const []const u8;

    pub static fn default(): LlbSource {
        return LlbSource{
            .locations = &.{},
            .infos = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.Source";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Locations is a list of ranges with a index to its source map.
pub struct LlbLocations {
    pub locations: []const []const u8;

    pub static fn default(): LlbLocations {
        return LlbLocations{
            .locations = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.Locations";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Source info contains the shared metadata of a source mapping
pub struct LlbSourceInfo {
    pub filename: []const u8;
    pub data: []const u8;
    pub definition: ([]const u8)?;
    pub language: []const u8;

    pub static fn default(): LlbSourceInfo {
        return LlbSourceInfo{
            .filename = "",
            .data = "",
            .definition = null,
            .language = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.SourceInfo";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.filename);
        try w.writeStringField(alloc, 2, _.data);
        try w.writeStringField(alloc, 4, _.language);
        return try w.toOwnedSlice(alloc);
    }
}

/// Location defines list of areas in to source file
pub struct LlbLocation {
    pub source_index: i32;
    pub ranges: []const []const u8;

    pub static fn default(): LlbLocation {
        return LlbLocation{
            .source_index = 0,
            .ranges = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.Location";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt32Field(alloc, 1, _.source_index);
        return try w.toOwnedSlice(alloc);
    }
}

/// Range is an area in the source file
pub struct LlbRange {
    pub start: ([]const u8)?;
    pub end: ([]const u8)?;

    pub static fn default(): LlbRange {
        return LlbRange{
            .start = null,
            .end = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.Range";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Position is single location in a source file
pub struct LlbPosition {
    pub line: i32;
    pub character: i32;

    pub static fn default(): LlbPosition {
        return LlbPosition{
            .line = 0,
            .character = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.Position";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt32Field(alloc, 1, _.line);
        try w.writeInt32Field(alloc, 2, _.character);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbExportCache {
    pub value: bool;

    pub static fn default(): LlbExportCache {
        return LlbExportCache{
            .value = false,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.ExportCache";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeBoolField(alloc, 1, _.value);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbProgressGroup {
    pub id: []const u8;
    pub name: []const u8;
    pub weak: bool;

    pub static fn default(): LlbProgressGroup {
        return LlbProgressGroup{
            .id = "",
            .name = "",
            .weak = false,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.ProgressGroup";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        try w.writeStringField(alloc, 2, _.name);
        try w.writeBoolField(alloc, 3, _.weak);
        return try w.toOwnedSlice(alloc);
    }
}

/// LinuxResources specifies cgroup resource limits for containers.
/// Used in OpMetadata to set per-step resource constraints without
/// affecting the cache key.
pub struct LlbLinuxResources {
    /// memory limit in bytes
    pub memory: i64;
    /// memory+swap limit in bytes
    pub memory_swap: i64;
    /// relative CPU weight
    pub cpu_shares: u64;
    /// CFS period in microseconds
    pub cpu_period: u64;
    /// CFS quota in microseconds
    pub cpu_quota: i64;
    /// CPU affinity (e.g., "0-3")
    pub cpuset_cpus: []const u8;
    /// memory node affinity (e.g., "0,1")
    pub cpuset_mems: []const u8;

    pub static fn default(): LlbLinuxResources {
        return LlbLinuxResources{
            .memory = 0,
            .memory_swap = 0,
            .cpu_shares = 0,
            .cpu_period = 0,
            .cpu_quota = 0,
            .cpuset_cpus = "",
            .cpuset_mems = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.LinuxResources";
    }

    pub static fn fieldCount(): usize {
        return 7;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 1, _.memory);
        try w.writeInt64Field(alloc, 2, _.memory_swap);
        try w.writeUint64Field(alloc, 3, _.cpu_shares);
        try w.writeUint64Field(alloc, 4, _.cpu_period);
        try w.writeInt64Field(alloc, 5, _.cpu_quota);
        try w.writeStringField(alloc, 6, _.cpuset_cpus);
        try w.writeStringField(alloc, 7, _.cpuset_mems);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbProxyEnv {
    pub http_proxy: []const u8;
    pub https_proxy: []const u8;
    pub ftp_proxy: []const u8;
    pub no_proxy: []const u8;
    pub all_proxy: []const u8;

    pub static fn default(): LlbProxyEnv {
        return LlbProxyEnv{
            .http_proxy = "",
            .https_proxy = "",
            .ftp_proxy = "",
            .no_proxy = "",
            .all_proxy = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.ProxyEnv";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.http_proxy);
        try w.writeStringField(alloc, 2, _.https_proxy);
        try w.writeStringField(alloc, 3, _.ftp_proxy);
        try w.writeStringField(alloc, 4, _.no_proxy);
        try w.writeStringField(alloc, 5, _.all_proxy);
        return try w.toOwnedSlice(alloc);
    }
}

/// WorkerConstraints defines conditions for the worker
pub struct LlbWorkerConstraints {
    /// containerd-style filter
    pub filter: []const []const u8;

    pub static fn default(): LlbWorkerConstraints {
        return LlbWorkerConstraints{
            .filter = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.WorkerConstraints";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

/// Definition is the LLB definition structure with per-vertex metadata entries
pub struct LlbDefinition {
    /// def is a list of marshaled Op messages
    pub def: []const []const u8;
    /// metadata contains metadata for the each of the Op messages.
    /// A key must be an LLB op digest string. Currently, empty string is not expected as a key, but it may change in the future.
    pub metadata: []const ProtoKeyValue;
    /// Source contains the source mapping information for the vertexes in the definition
    pub source: ([]const u8)?;

    pub static fn default(): LlbDefinition {
        return LlbDefinition{
            .def = &.{},
            .metadata = &.{},
            .source = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.Definition";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbFileOp {
    pub actions: []const []const u8;

    pub static fn default(): LlbFileOp {
        return LlbFileOp{
            .actions = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.FileOp";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbFileAction {
    /// changes to this structure must be represented in json.go.
    /// 
    /// could be real input or target (target index + max input index)
    pub input: i64;
    /// --//--
    pub secondary_input: i64;
    pub output: i64;
    pub action: ([]const u8)?;

    pub static fn default(): LlbFileAction {
        return LlbFileAction{
            .input = 0,
            .secondary_input = 0,
            .output = 0,
            .action = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.FileAction";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 1, _.input);
        try w.writeInt64Field(alloc, 2, _.secondary_input);
        try w.writeInt64Field(alloc, 3, _.output);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbFileActionCopy {
    /// src is the source path
    pub src: []const u8;
    /// dest path
    pub dest: []const u8;
    /// optional owner override
    pub owner: ([]const u8)?;
    /// optional permission bits override
    pub mode: i32;
    /// followSymlink resolves symlinks in src
    pub follow_symlink: bool;
    /// dirCopyContents only copies contents if src is a directory
    pub dir_copy_contents: bool;
    /// attemptUnpackDockerCompatibility detects if src is an archive to unpack it instead
    pub attempt_unpack_docker_compatibility: bool;
    /// createDestPath creates dest path directories if needed
    pub create_dest_path: bool;
    /// allowWildcard allows filepath.Match wildcards in src path
    pub allow_wildcard: bool;
    /// allowEmptyWildcard doesn't fail the whole copy if wildcard doesn't resolve to files
    pub allow_empty_wildcard: bool;
    /// optional created time override
    pub timestamp: i64;
    /// include only files/dirs matching at least one of these patterns
    pub include_patterns: []const []const u8;
    /// exclude files/dir matching any of these patterns (even if they match an include pattern)
    pub exclude_patterns: []const []const u8;
    /// alwaysReplaceExistingDestPaths results in an existing dest path that differs in type from the src path being replaced rather than the default of returning an error
    pub always_replace_existing_dest_paths: bool;
    /// mode in non-octal format
    pub mode_str: []const u8;
    /// required paths that must be included in the copy. This is only used when
    /// include_patterns has at least one pattern.
    pub required_paths: []const []const u8;

    pub static fn default(): LlbFileActionCopy {
        return LlbFileActionCopy{
            .src = "",
            .dest = "",
            .owner = null,
            .mode = 0,
            .follow_symlink = false,
            .dir_copy_contents = false,
            .attempt_unpack_docker_compatibility = false,
            .create_dest_path = false,
            .allow_wildcard = false,
            .allow_empty_wildcard = false,
            .timestamp = 0,
            .include_patterns = &.{},
            .exclude_patterns = &.{},
            .always_replace_existing_dest_paths = false,
            .mode_str = "",
            .required_paths = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.FileActionCopy";
    }

    pub static fn fieldCount(): usize {
        return 16;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.src);
        try w.writeStringField(alloc, 2, _.dest);
        try w.writeInt32Field(alloc, 4, _.mode);
        try w.writeBoolField(alloc, 5, _.follow_symlink);
        try w.writeBoolField(alloc, 6, _.dir_copy_contents);
        try w.writeBoolField(alloc, 7, _.attempt_unpack_docker_compatibility);
        try w.writeBoolField(alloc, 8, _.create_dest_path);
        try w.writeBoolField(alloc, 9, _.allow_wildcard);
        try w.writeBoolField(alloc, 10, _.allow_empty_wildcard);
        try w.writeInt64Field(alloc, 11, _.timestamp);
        try w.writeBoolField(alloc, 14, _.always_replace_existing_dest_paths);
        try w.writeStringField(alloc, 15, _.mode_str);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbFileActionMkFile {
    /// path for the new file
    pub path: []const u8;
    /// permission bits
    pub mode: i32;
    /// data is the new file contents
    pub data: []const u8;
    /// optional owner for the new file
    pub owner: ([]const u8)?;
    /// optional created time override
    pub timestamp: i64;

    pub static fn default(): LlbFileActionMkFile {
        return LlbFileActionMkFile{
            .path = "",
            .mode = 0,
            .data = "",
            .owner = null,
            .timestamp = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.FileActionMkFile";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.path);
        try w.writeInt32Field(alloc, 2, _.mode);
        try w.writeStringField(alloc, 3, _.data);
        try w.writeInt64Field(alloc, 5, _.timestamp);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbFileActionSymlink {
    /// destination path for the new file representing the link
    pub oldpath: []const u8;
    /// source path for the link
    pub newpath: []const u8;
    /// optional owner for the new file
    pub owner: ([]const u8)?;
    /// optional created time override
    pub timestamp: i64;

    pub static fn default(): LlbFileActionSymlink {
        return LlbFileActionSymlink{
            .oldpath = "",
            .newpath = "",
            .owner = null,
            .timestamp = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.FileActionSymlink";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.oldpath);
        try w.writeStringField(alloc, 2, _.newpath);
        try w.writeInt64Field(alloc, 4, _.timestamp);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbFileActionMkDir {
    /// path for the new directory
    pub path: []const u8;
    /// permission bits
    pub mode: i32;
    /// makeParents creates parent directories as well if needed
    pub make_parents: bool;
    /// optional owner for the new directory
    pub owner: ([]const u8)?;
    /// optional created time override
    pub timestamp: i64;

    pub static fn default(): LlbFileActionMkDir {
        return LlbFileActionMkDir{
            .path = "",
            .mode = 0,
            .make_parents = false,
            .owner = null,
            .timestamp = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.FileActionMkDir";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.path);
        try w.writeInt32Field(alloc, 2, _.mode);
        try w.writeBoolField(alloc, 3, _.make_parents);
        try w.writeInt64Field(alloc, 5, _.timestamp);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbFileActionRm {
    /// path to remove
    pub path: []const u8;
    /// allowNotFound doesn't fail the rm if file is not found
    pub allow_not_found: bool;
    /// allowWildcard allows filepath.Match wildcards in path
    pub allow_wildcard: bool;

    pub static fn default(): LlbFileActionRm {
        return LlbFileActionRm{
            .path = "",
            .allow_not_found = false,
            .allow_wildcard = false,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.FileActionRm";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.path);
        try w.writeBoolField(alloc, 2, _.allow_not_found);
        try w.writeBoolField(alloc, 3, _.allow_wildcard);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbChownOpt {
    pub user: ([]const u8)?;
    pub group: ([]const u8)?;

    pub static fn default(): LlbChownOpt {
        return LlbChownOpt{
            .user = null,
            .group = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.ChownOpt";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbUserOpt {
    /// changes to this structure must be represented in json.go.
    pub user: ([]const u8)?;

    pub static fn default(): LlbUserOpt {
        return LlbUserOpt{
            .user = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.UserOpt";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbNamedUserOpt {
    pub name: []const u8;
    pub input: i64;

    pub static fn default(): LlbNamedUserOpt {
        return LlbNamedUserOpt{
            .name = "",
            .input = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.NamedUserOpt";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.name);
        try w.writeInt64Field(alloc, 2, _.input);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbMergeInput {
    pub input: i64;

    pub static fn default(): LlbMergeInput {
        return LlbMergeInput{
            .input = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.MergeInput";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 1, _.input);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbMergeOp {
    pub inputs: []const []const u8;

    pub static fn default(): LlbMergeOp {
        return LlbMergeOp{
            .inputs = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.MergeOp";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbLowerDiffInput {
    pub input: i64;

    pub static fn default(): LlbLowerDiffInput {
        return LlbLowerDiffInput{
            .input = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.LowerDiffInput";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 1, _.input);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbUpperDiffInput {
    pub input: i64;

    pub static fn default(): LlbUpperDiffInput {
        return LlbUpperDiffInput{
            .input = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.UpperDiffInput";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 1, _.input);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbDiffOp {
    pub lower: ([]const u8)?;
    pub upper: ([]const u8)?;

    pub static fn default(): LlbDiffOp {
        return LlbDiffOp{
            .lower = null,
            .upper = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.DiffOp";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct LlbPassthroughOp {
    pub id: []const u8;
    pub outputs: []const []const u8;

    pub static fn default(): LlbPassthroughOp {
        return LlbPassthroughOp{
            .id = "",
            .outputs = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "pb.PassthroughOp";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        return try w.toOwnedSlice(alloc);
    }
}

