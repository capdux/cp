// Extended Windows filesystem capability metadata, reparse tags, security QoS, and directory utils
// (mirrors src/windows/fs/metadata_ext.rs, file_type_ext.rs, open_options_ext.rs, dir_entry_inner.rs,
// dir_utils.rs, create_file_at_w.rs, open_unchecked.rs, set_times_impl.rs).
const std = @import("std");
import { CapIoError } from "./errors.cp";
import { FileType, Metadata, OpenOptions, Permissions } from "./fs_types.cp";
import { SystemTime, SystemTimeSpec } from "./time.cp";
import {
    WinAccessMask,
    WinCreationDisposition,
    WinFileAttributes,
    WinOpenParams,
    WinShareMode,
    parseWinPrefix,
    validateWinRelativePath,
} from "./win_compat.cp";

/// Number of 100-nanosecond intervals between 1601-01-01 (Win32 FILETIME epoch) and 1970-01-01 (Unix epoch).
pub const WINDOWS_EPOCH_DIFF_100NS: u64 = 116_444_736_000_000_000;

/// Win32 FILETIME (64-bit count of 100-nanosecond ticks since 1601-01-01 UTC).
pub struct WinFileTime {
    low_date_time: u32 = 0;
    high_date_time: u32 = 0;

    pub static fn fromTicks(ticks: u64): WinFileTime {
        return .{
            .low_date_time = @intCast(ticks & 0xFFFF_FFFF),
            .high_date_time = @intCast((ticks >> 32) & 0xFFFF_FFFF),
        };
    }

    pub fn toTicks(): u64 {
        return (@as(u64, _.high_date_time) << 32) | @as(u64, _.low_date_time);
    }

    pub static fn fromSystemTime(st: SystemTime): WinFileTime {
        const unix_ns = st.toUnixNanos();
        const ticks_since_unix: i128 = @divFloor(unix_ns, 100);
        const total = ticks_since_unix + @as(i128, WINDOWS_EPOCH_DIFF_100NS);
        if (total <= 0) {
            return WinFileTime.fromTicks(0);
        }
        return WinFileTime.fromTicks(@intCast(total));
    }

    pub fn toSystemTime(): SystemTime {
        const ticks = _.toTicks();
        const diff: i128 = @as(i128, ticks) - @as(i128, WINDOWS_EPOCH_DIFF_100NS);
        return SystemTime.fromUnixNanos(diff * 100);
    }

    pub fn eql(other: WinFileTime): bool {
        return _.low_date_time == other.low_date_time && _.high_date_time == other.high_date_time;
    }
}

/// Win32 NTFS reparse point tags (`IO_REPARSE_TAG_*`).
pub const WinReparseTag = struct {
    pub const NONE: u32 = 0x0000_0000;
    pub const MOUNT_POINT: u32 = 0xA000_0003;
    pub const SYMLINK: u32 = 0xA000_000C;
    pub const AF_UNIX: u32 = 0x8000_0023;
    pub const APPEXECLINK: u32 = 0x8000_001B;
    pub const CLOUD: u32 = 0x9000_001A;
    pub const WCI: u32 = 0x8000_0018;

    pub fn isSymlinkTag(tag: u32): bool {
        return tag == SYMLINK;
    }

    pub fn isMountPointTag(tag: u32): bool {
        return tag == MOUNT_POINT;
    }

    pub fn isNameSurrogate(tag: u32): bool {
        return (tag & 0x2000_0000) != 0;
    }
};

/// Windows-specific file type extension (`windows/fs/file_type_ext.rs`).
pub struct WinFileTypeExt {
    attributes: u32 = 0;
    reparse_tag: u32 = 0;

    pub static fn init(attributes: u32, reparse_tag: u32): WinFileTypeExt {
        return .{
            .attributes = attributes,
            .reparse_tag = reparse_tag,
        };
    }

    pub fn isSymlinkDir(): bool {
        return WinFileAttributes.isDir(_.attributes) &&
            WinFileAttributes.isReparsePoint(_.attributes) &&
            WinReparseTag.isSymlinkTag(_.reparse_tag);
    }

    pub fn isSymlinkFile(): bool {
        return !WinFileAttributes.isDir(_.attributes) &&
            WinFileAttributes.isReparsePoint(_.attributes) &&
            WinReparseTag.isSymlinkTag(_.reparse_tag);
    }

    pub fn isMountPoint(): bool {
        return WinFileAttributes.isDir(_.attributes) &&
            WinFileAttributes.isReparsePoint(_.attributes) &&
            WinReparseTag.isMountPointTag(_.reparse_tag);
    }

    pub fn toFileType(): FileType {
        if (_.isSymlinkDir() || _.isSymlinkFile()) {
            return FileType.symlink();
        }
        if (WinFileAttributes.isDir(_.attributes)) {
            return FileType.dir();
        }
        return FileType.file();
    }
}

/// Windows-specific metadata extension (`windows/fs/metadata_ext.rs`).
pub struct WinMetadataExt {
    file_attributes: u32 = WinFileAttributes.NORMAL;
    creation_time: WinFileTime = .{};
    last_access_time: WinFileTime = .{};
    last_write_time: WinFileTime = .{};
    file_size: u64 = 0;
    volume_serial_number: u32? = null;
    number_of_links: u32? = null;
    file_index: u64? = null;
    reparse_tag: u32 = WinReparseTag.NONE;

    pub fn fileAttributes(): u32 {
        return _.file_attributes;
    }

    pub fn creationTimeTicks(): u64 {
        return _.creation_time.toTicks();
    }

    pub fn lastAccessTimeTicks(): u64 {
        return _.last_access_time.toTicks();
    }

    pub fn lastWriteTimeTicks(): u64 {
        return _.last_write_time.toTicks();
    }

    pub fn isSameFile(other: WinMetadataExt): bool {
        const v1 = _.volume_serial_number orelse return false;
        const v2 = other.volume_serial_number orelse return false;
        const idx1 = _.file_index orelse return false;
        const idx2 = other.file_index orelse return false;
        return v1 == v2 && idx1 == idx2;
    }

    pub fn toMetadata(): Metadata {
        const ft_ext = WinFileTypeExt.init(_.file_attributes, _.reparse_tag);
        let perms = Permissions.fromMode(if (WinFileAttributes.isDir(_.file_attributes)) 0o755 else 0o644);
        if (WinFileAttributes.isReadonly(_.file_attributes)) {
            perms.setReadonly(true);
        }
        return .{
            .file_type = ft_ext.toFileType(),
            .len = _.file_size,
            .permissions = perms,
            .modified = _.last_write_time.toSystemTime(),
            .accessed = _.last_access_time.toSystemTime(),
            .created = _.creation_time.toSystemTime(),
            .dev = @as(u64, _.volume_serial_number orelse 0),
            .ino = _.file_index orelse 0,
            .mode = perms.unixMode(),
            .nlink = @as(u64, _.number_of_links orelse 1),
            .uid = 0,
            .gid = 0,
            .rdev = 0,
            .blksize = 4096,
            .blocks = (_.file_size + 511) / 512,
        };
    }
}

/// Windows Security Quality of Service flags (`SECURITY_*`).
pub const WinSecurityQos = struct {
    pub const ANONYMOUS: u32 = 0x0000_0000;
    pub const IDENTIFICATION: u32 = 0x0001_0000;
    pub const IMPERSONATION: u32 = 0x0002_0000;
    pub const DELEGATION: u32 = 0x0003_0000;
    pub const CONTEXT_TRACKING: u32 = 0x0004_0000;
    pub const EFFECTIVE_ONLY: u32 = 0x0008_0000;
    pub const SQOS_PRESENT: u32 = 0x0010_0000;
};

/// Windows-specific `OpenOptionsExt` parameters (`windows/fs/open_options_ext.rs`).
pub struct WinOpenOptionsExt {
    base: OpenOptions = OpenOptions.init();
    access_mode_override: u32? = null;
    share_mode: u32 = WinShareMode.DEFAULT_ALL;
    custom_flags: u32 = 0;
    attributes: u32 = WinFileAttributes.NORMAL;
    security_qos_flags: u32 = 0;

    pub static fn init(base: OpenOptions): WinOpenOptionsExt {
        return .{ .base = base };
    }

    pub fn setAccessMode(*_, mode: u32): *WinOpenOptionsExt {
        _.access_mode_override = mode;
        return _;
    }

    pub fn setShareMode(*_, mode: u32): *WinOpenOptionsExt {
        _.share_mode = mode;
        return _;
    }

    pub fn setCustomFlags(*_, flags: u32): *WinOpenOptionsExt {
        _.custom_flags = flags;
        return _;
    }

    pub fn setAttributes(*_, attrs: u32): *WinOpenOptionsExt {
        _.attributes = attrs;
        return _;
    }

    pub fn setSecurityQosFlags(*_, qos: u32): *WinOpenOptionsExt {
        _.security_qos_flags = qos | WinSecurityQos.SQOS_PRESENT;
        return _;
    }

    pub fn buildParams(): WinOpenParams! {
        let params = try WinOpenParams.fromOpenOptions(_.base);
        if (ov := _.access_mode_override) {
            params.access_mask = ov;
        }
        params.share_mode = _.share_mode;
        params.flags_and_attributes |= _.custom_flags | _.attributes | _.security_qos_flags;
        return params;
    }
}

/// Request descriptor matching `windows/fs/create_file_at_w.rs`.
pub struct WinCreateFileAtRequest {
    rel_path: []const u8;
    params: WinOpenParams;
    allow_reparse: bool = false;

    pub static fn prepare(rel_path: []const u8, ext: WinOpenOptionsExt): WinCreateFileAtRequest! {
        try validateWinRelativePath(rel_path);
        const params = try ext.buildParams();
        return .{
            .rel_path = rel_path,
            .params = params,
            .allow_reparse = !ext.base.follow.shouldFollow(),
        };
    }

    pub fn requiresBackupSemantics(): bool {
        return (_.params.flags_and_attributes & 0x0200_0000) != 0;
    }

    pub fn opensReparsePoint(): bool {
        return (_.params.flags_and_attributes & 0x0020_0000) != 0;
    }
}

/// Convert a `SystemTimeSpec` into a Windows `WinFileTime` given the current clock time.
pub fn winFileTimeFromSpec(spec: SystemTimeSpec, current_now: SystemTime): WinFileTime {
    return switch (spec) {
        .absolute => |t| WinFileTime.fromSystemTime(t),
        .symbolic_now => WinFileTime.fromSystemTime(current_now),
    };
}

/// Strip a Windows verbatim prefix (`\\?\` or `\\?\UNC\`) for display/normalization (`windows/fs/dir_utils.rs`).
pub fn stripWinVerbatimPrefix(path: []const u8): []const u8 {
    const p = parseWinPrefix(path);
    if (p.kind == .verbatim_disk || p.kind == .verbatim) {
        return path[4..];
    }
    if (p.kind == .verbatim_unc) {
        return path[8..];
    }
    return path;
}
