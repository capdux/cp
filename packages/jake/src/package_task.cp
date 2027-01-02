import { FileList } from "../../filelist/src/index.cp";
import { JakeError } from "./logger.cp";
import { joinPath, mkdirP, cpR, rmRf } from "./file_utils.cp";
import { ManagedVec } from "cap:col";
const std = @import("std");

pub enum ArchiveFormat {
    Tar,
    TarGz,
    TarBz2,
    Zip,
}

pub struct PackageTask {
    pub name: []u8 = "",
    pub version: []u8 = "",
    pub package_dir: []u8 = "",
    pub package_files: FileList,
    pub need_tar: bool = false,
    pub need_tar_gz: bool = false,
    pub need_tar_bz2: bool = false,
    pub need_zip: bool = false,

    pub static fn init(allocator: std.mem.Allocator, name: []const u8, version: []const u8): !PackageTask {
        return PackageTask{
            name: try unsafe { allocator.dupe(u8, name) },
            version: try unsafe { allocator.dupe(u8, version) },
            package_dir: try unsafe { allocator.dupe(u8, "pkg") },
            package_files: FileList.init(allocator),
            need_tar: false,
            need_tar_gz: true,
            need_tar_bz2: false,
            need_zip: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        if (_.version.len > 0) unsafe { allocator.free(_.version); }
        if (_.package_dir.len > 0) unsafe { allocator.free(_.package_dir); }
        _.package_files.deinit();
    }

    pub fn setPackageDir(*_, allocator: std.mem.Allocator, dir: []const u8): !void {
        if (_.package_dir.len > 0) unsafe { allocator.free(_.package_dir); }
        _.package_dir = try unsafe { allocator.dupe(u8, dir) };
    }

    pub fn packageName(allocator: std.mem.Allocator): ![]u8 {
        if (_.version.len > 0) {
            return try std.fmt.allocPrint(allocator, "{s}-{s}", .{ _.name, _.version });
        }
        return try unsafe { allocator.dupe(u8, _.name) };
    }

    pub fn packageDirPath(allocator: std.mem.Allocator): ![]u8 {
        const pn = try _.packageName(allocator);
        defer { unsafe { allocator.free(pn); } }
        return try joinPath(allocator, _.package_dir, pn);
    }

    pub fn archiveFileName(allocator: std.mem.Allocator, fmt: ArchiveFormat): ![]u8 {
        const pn = try _.packageName(allocator);
        defer { unsafe { allocator.free(pn); } }
        const ext: []const u8 = switch (fmt) {
            .Tar => ".tar",
            .TarGz => ".tar.gz",
            .TarBz2 => ".tar.bz2",
            .Zip => ".zip",
        };
        return try std.fmt.allocPrint(allocator, "{s}{s}", .{ pn, ext });
    }

    pub fn archiveCommand(allocator: std.mem.Allocator, fmt: ArchiveFormat): ![]u8 {
        const pn = try _.packageName(allocator);
        defer { unsafe { allocator.free(pn); } }
        const fname = try _.archiveFileName(allocator, fmt);
        defer { unsafe { allocator.free(fname); } }
        return switch (fmt) {
            .Tar => try std.fmt.allocPrint(allocator, "tar -cf {s} {s}", .{ fname, pn }),
            .TarGz => try std.fmt.allocPrint(allocator, "tar -zcf {s} {s}", .{ fname, pn }),
            .TarBz2 => try std.fmt.allocPrint(allocator, "tar -jcf {s} {s}", .{ fname, pn }),
            .Zip => try std.fmt.allocPrint(allocator, "zip -qr {s} {s}", .{ fname, pn }),
        };
    }

    /// Stage matched `package_files` into `<package_dir>/<name>-<version>/`.
    pub fn stageFiles(*_, allocator: std.mem.Allocator): !usize {
        const dest_root = try _.packageDirPath(allocator);
        defer { unsafe { allocator.free(dest_root); } }
        try mkdirP(dest_root);
        const files = try _.package_files.toArray();
        let copied: usize = 0;
        for (f of files) {
            const dest = try joinPath(allocator, dest_root, f);
            defer { unsafe { allocator.free(dest); } }
            try cpR(allocator, f, dest);
            copied += 1;
        }
        return copied;
    }

    pub fn clean(*_, allocator: std.mem.Allocator): !void {
        * = allocator;
        try rmRf(_.package_dir);
    }
}

pub enum SemverBump {
    Patch,
    Minor,
    Major,
}

/// Bump a `major.minor.patch` semver string (matching Jake's PublishTask version increment).
pub fn bumpSemverVersion(allocator: std.mem.Allocator, version: []const u8, kind: SemverBump): ![]u8 {
    let parts: [3]u64 = [0, 0, 0];
    let idx: usize = 0;
    let it = std.mem.splitScalar(u8, version, '.');
    while (seg := it.next()) {
        if (idx >= 3) break;
        parts[idx] = std.fmt.parseInt(u64, seg, 10) catch return JakeError.InvalidVersion;
        idx += 1;
    }
    if (idx < 3) return JakeError.InvalidVersion;
    switch (kind) {
        .Patch => { parts[2] += 1; }
        .Minor => { parts[1] += 1; parts[2] = 0; }
        .Major => { parts[0] += 1; parts[1] = 0; parts[2] = 0; }
    }
    return try std.fmt.allocPrint(allocator, "{d}.{d}.{d}", .{ parts[0], parts[1], parts[2] });
}

pub struct PublishTask {
    pub name: []u8 = "",
    pub git_cmd: []const u8 = "git",
    pub npm_cmd: []const u8 = "npm",
    pub schedule_bump: SemverBump = SemverBump.Patch,
    pub package_files: FileList,
    pub prereqs: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub static fn init(allocator: std.mem.Allocator, name: []const u8): !PublishTask {
        return PublishTask{
            name: try unsafe { allocator.dupe(u8, name) },
            git_cmd: "git",
            npm_cmd: "npm",
            schedule_bump: SemverBump.Patch,
            package_files: FileList.init(allocator),
            prereqs: ManagedVec<[]u8>.init(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        _.package_files.deinit();
        for (p of _.prereqs.items) unsafe { allocator.free(p); }
        _.prereqs.deinit();
    }

    pub fn formatTagCommand(allocator: std.mem.Allocator, version: []const u8): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s} tag -a v{s} -m \"Version {s}\"", .{ _.git_cmd, version, version });
    }

    pub fn formatPublishCommand(allocator: std.mem.Allocator, tarball: []const u8): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s} publish {s}", .{ _.npm_cmd, tarball });
    }
}

pub struct TestTask {
    pub name: []u8 = "",
    pub test_files: FileList,
    pub passed: usize = 0,
    pub failed: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, name: []const u8): !TestTask {
        return TestTask{
            name: try unsafe { allocator.dupe(u8, name) },
            test_files: FileList.init(allocator),
            passed: 0,
            failed: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        _.test_files.deinit();
    }

    pub fn recordResult(*_, ok: bool) {
        if (ok) _.passed += 1 else _.failed += 1;
    }

    pub fn allPassed(): bool {
        return _.failed == 0;
    }
}
