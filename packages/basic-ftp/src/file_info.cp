// FileInfo, FileType, UnixPermissions, and MLSD DateTime representation for basic-ftp.
const std = @import("std");

pub enum FileType {
    Unknown,
    File,
    Directory,
    SymbolicLink,
}

pub const UnixPermission = struct {
    pub const Read: u8 = 4;
    pub const Write: u8 = 2;
    pub const Execute: u8 = 1;
};

pub struct UnixPermissions {
    user: u8 = 0,
    group: u8 = 0,
    world: u8 = 0,

    pub static fn init(user: u8, group: u8, world: u8): UnixPermissions {
        return UnixPermissions{
            user: user,
            group: group,
            world: world,
        };
    }

    pub fn hasUserRead(): bool {
        return (_.user & UnixPermission.Read) != 0;
    }

    pub fn hasUserWrite(): bool {
        return (_.user & UnixPermission.Write) != 0;
    }

    pub fn hasUserExecute(): bool {
        return (_.user & UnixPermission.Execute) != 0;
    }

    pub fn hasGroupRead(): bool {
        return (_.group & UnixPermission.Read) != 0;
    }

    pub fn hasGroupWrite(): bool {
        return (_.group & UnixPermission.Write) != 0;
    }

    pub fn hasGroupExecute(): bool {
        return (_.group & UnixPermission.Execute) != 0;
    }

    pub fn hasWorldRead(): bool {
        return (_.world & UnixPermission.Read) != 0;
    }

    pub fn hasWorldWrite(): bool {
        return (_.world & UnixPermission.Write) != 0;
    }

    pub fn hasWorldExecute(): bool {
        return (_.world & UnixPermission.Execute) != 0;
    }

    pub fn toOctal(): u16 {
        return (@as(u16, _.user) << 6) | (@as(u16, _.group) << 3) | @as(u16, _.world);
    }

    pub static fn fromOctal(mode: u16): UnixPermissions {
        return UnixPermissions{
            user: @intCast((mode >> 6) & 7),
            group: @intCast((mode >> 3) & 7),
            world: @intCast(mode & 7),
        };
    }

    pub fn formatRwx(buf: *[9]u8): []const u8 {
        buf[0] = if ((_.user & 4) != 0) 'r' else '-';
        buf[1] = if ((_.user & 2) != 0) 'w' else '-';
        buf[2] = if ((_.user & 1) != 0) 'x' else '-';
        buf[3] = if ((_.group & 4) != 0) 'r' else '-';
        buf[4] = if ((_.group & 2) != 0) 'w' else '-';
        buf[5] = if ((_.group & 1) != 0) 'x' else '-';
        buf[6] = if ((_.world & 4) != 0) 'r' else '-';
        buf[7] = if ((_.world & 2) != 0) 'w' else '-';
        buf[8] = if ((_.world & 1) != 0) 'x' else '-';
        return buf[0..9];
    }
}

pub struct FtpDateTime {
    year: u16 = 1970,
    month: u8 = 1,
    day: u8 = 1,
    hour: u8 = 0,
    minute: u8 = 0,
    second: u8 = 0,
    millisecond: u16 = 0,

    pub static fn init(year: u16, month: u8, day: u8, hour: u8, minute: u8, second: u8, millisecond: u16): FtpDateTime {
        return FtpDateTime{
            year: year,
            month: month,
            day: day,
            hour: hour,
            minute: minute,
            second: second,
            millisecond: millisecond,
        };
    }

    pub fn eql(other: FtpDateTime): bool {
        return _.year == other.year and
            _.month == other.month and
            _.day == other.day and
            _.hour == other.hour and
            _.minute == other.minute and
            _.second == other.second and
            _.millisecond == other.millisecond;
    }

    pub fn toIsoString(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            allocator,
            "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z",
            .{ _.year, _.month, _.day, _.hour, _.minute, _.second, _.millisecond },
        );
    }

    pub fn toUnixTimestampMs(): i64 {
        let y: i64 = @intCast(_.year);
        let m: i64 = @intCast(_.month);
        const d: i64 = @intCast(_.day);
        if (m <= 2) {
            y -= 1;
            m += 12;
        }
        const era = @divFloor(y, 400);
        const yoe = y - era * 400;
        const doy = @divFloor(153 * (m - 3) + 2, 5) + d - 1;
        const doe = yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy;
        const days = era * 146097 + doe - 719468;
        const secs = days * 86400 +
            @as(i64, _.hour) * 3600 +
            @as(i64, _.minute) * 60 +
            @as(i64, _.second);
        return secs * 1000 + @as(i64, _.millisecond);
    }
}

pub struct FileInfo {
    name: []const u8,
    file_type: FileType = FileType.Unknown,
    size: u64 = 0,
    raw_modified_at: []const u8 = "",
    modified_at: FtpDateTime? = null,
    permissions: UnixPermissions? = null,
    hard_link_count: u32? = null,
    link: ([]const u8)? = null,
    group: ([]const u8)? = null,
    user: ([]const u8)? = null,
    unique_id: ([]const u8)? = null,
    owned_allocator: std.mem.Allocator? = null,

    pub static fn init(name: []const u8): FileInfo {
        return FileInfo{
            name: name,
            file_type: FileType.Unknown,
            size: 0,
            raw_modified_at: "",
            modified_at: null,
            permissions: null,
            hard_link_count: null,
            link: null,
            group: null,
            user: null,
            unique_id: null,
            owned_allocator: null,
        };
    }

    pub static fn initOwned(allocator: std.mem.Allocator, name: []const u8): !FileInfo {
        const dup_name = try unsafe { allocator.dupe(u8, name) };
        return FileInfo{
            name: dup_name,
            file_type: FileType.Unknown,
            size: 0,
            raw_modified_at: "",
            modified_at: null,
            permissions: null,
            hard_link_count: null,
            link: null,
            group: null,
            user: null,
            unique_id: null,
            owned_allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        if (alloc := _.owned_allocator) {
            if (_.name.len > 0) unsafe { alloc.free(_.name); }
            if (_.raw_modified_at.len > 0) unsafe { alloc.free(_.raw_modified_at); }
            if (l := _.link) unsafe { alloc.free(l); }
            if (g := _.group) unsafe { alloc.free(g); }
            if (u := _.user) unsafe { alloc.free(u); }
            if (uid := _.unique_id) unsafe { alloc.free(uid); }
            _.owned_allocator = null;
        }
    }

    pub fn isDirectory(): bool {
        return _.file_type == FileType.Directory;
    }

    pub fn isSymbolicLink(): bool {
        return _.file_type == FileType.SymbolicLink;
    }

    pub fn isFile(): bool {
        return _.file_type == FileType.File;
    }

    pub fn typeLabel(): []const u8 {
        return switch (_.file_type) {
            FileType.File => "File",
            FileType.Directory => "Directory",
            FileType.SymbolicLink => "Symbolic link",
            FileType.Unknown => "Unknown",
        };
    }

    pub fn describe(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(
            allocator,
            "{s} (type={s}, size={d})",
            .{ _.name, _.typeLabel(), _.size },
        );
    }

    pub fn setRawModifiedAt(*_, allocator: std.mem.Allocator, val: []const u8): !void {
        if (_.owned_allocator != null and _.raw_modified_at.len > 0) {
            unsafe { allocator.free(_.raw_modified_at); }
        }
        _.raw_modified_at = try unsafe { allocator.dupe(u8, val) };
    }

    pub fn setLink(*_, allocator: std.mem.Allocator, val: []const u8): !void {
        if (_.owned_allocator != null) {
            if (old := _.link) unsafe { allocator.free(old); }
        }
        _.link = try unsafe { allocator.dupe(u8, val) };
    }

    pub fn setUser(*_, allocator: std.mem.Allocator, val: []const u8): !void {
        if (_.owned_allocator != null) {
            if (old := _.user) unsafe { allocator.free(old); }
        }
        _.user = try unsafe { allocator.dupe(u8, val) };
    }

    pub fn setGroup(*_, allocator: std.mem.Allocator, val: []const u8): !void {
        if (_.owned_allocator != null) {
            if (old := _.group) unsafe { allocator.free(old); }
        }
        _.group = try unsafe { allocator.dupe(u8, val) };
    }

    pub fn setUniqueId(*_, allocator: std.mem.Allocator, val: []const u8): !void {
        if (_.owned_allocator != null) {
            if (old := _.unique_id) unsafe { allocator.free(old); }
        }
        _.unique_id = try unsafe { allocator.dupe(u8, val) };
    }
}
