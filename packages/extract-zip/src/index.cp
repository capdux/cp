// Source: npm/extract-zip@2.0.1 (https://github.com/maxogden/extract-zip, BSD-2-Clause) | Upstream LOC: 192 -> CP LOC: 208 (108.3%)
const std = @import("std");
import { ZipArchive, ZipCdEntry, ZipCentralHeader, isSafeZipEntryPath } from "cap:pack";
import { isAbsolutePosix, isAbsoluteWindows } from "cap:path";
import { startsWithBytes, endsWithBytes } from "cap:bin";

pub const IFMT: u32 = 61440;
pub const IFDIR: u32 = 16384;
pub const IFLNK: u32 = 40960;
pub const DEFAULT_DIR_MODE: u32 = 0o755;
pub const DEFAULT_FILE_MODE: u32 = 0o644;

pub error ExtractError {
    TargetNotAbsolute,
    OutOfBoundPath,
    InvalidArchive,
    EntryExtractionFailed,
    MissingSourceArg,
    IoError,
    OutOfMemory,
}

pub struct ExtractOptions {
    pub dir: []const u8,
    pub default_dir_mode: u32 = DEFAULT_DIR_MODE,
    pub default_file_mode: u32 = DEFAULT_FILE_MODE,
    pub max_entry_size: usize = 64 * 1024 * 1024,
    pub skip_macosx: bool = true,
    pub on_entry: (*const fn (entry: ZipCdEntry, total: u64) void)? = null,
}

pub struct ExtractResult {
    pub files_extracted: usize = 0,
    pub dirs_created: usize = 0,
    pub symlinks_created: usize = 0,
    pub skipped_entries: usize = 0,
}

pub struct CliArgs {
    pub source: []const u8,
    pub dest: []const u8,
}

pub fn parseCliArgs(args: []const []const u8, default_cwd: []const u8): CliArgs!ExtractError {
    if (args.len == 0 || args[0].len == 0) {
        return ExtractError.MissingSourceArg;
    }
    const dest = if (args.len >= 2 && args[1].len > 0) args[1] else default_cwd;
    return CliArgs{ source: args[0], dest: dest };
}

pub fn isAbsoluteTarget(dir: []const u8): bool {
    return isAbsolutePosix(dir) || isAbsoluteWindows(dir);
}

pub fn isMacOsxMetadata(name: []const u8): bool {
    return startsWithBytes(name, "__MACOSX/");
}

pub fn extractUnixMode(external_attr: u32): u32 {
    return (external_attr >> 16) & 0xFFFF;
}

pub fn isSymlinkMode(mode: u32): bool {
    return (mode & IFMT) == IFLNK;
}

pub fn isDirectoryEntry(name: []const u8, version_made_by: u16, external_attr: u32): bool {
    const mode = extractUnixMode(external_attr);
    if ((mode & IFMT) == IFDIR) {
        return true;
    }
    if (endsWithBytes(name, "/")) {
        return true;
    }
    const made_by = version_made_by >> 8;
    return made_by == 0 && external_attr == 16;
}

pub fn hasParentTraversal(rel_path: []const u8): bool {
    let it = std.mem.splitScalar(u8, rel_path, '/');
    while (seg := it.next()) {
        if (std.mem.eql(u8, seg, "..")) {
            return true;
        }
    }
    return false;
}

pub struct Extractor {
    pub alloc: std.mem.Allocator,
    pub opts: ExtractOptions,
    pub canonical_dir: []const u8,
    pub canceled: bool = false,

    pub static fn init(alloc: std.mem.Allocator, opts: ExtractOptions, canonical_dir: []const u8): Extractor {
        return Extractor{
            alloc: alloc,
            opts: opts,
            canonical_dir: canonical_dir,
            canceled: false,
        };
    }

    pub fn getExtractedMode(entry_mode: u32, is_dir: bool): u32 {
        let mode = entry_mode;
        if (mode == 0) {
            if (is_dir) {
                mode = if (_.opts.default_dir_mode != 0) _.opts.default_dir_mode else DEFAULT_DIR_MODE;
            } else {
                mode = if (_.opts.default_file_mode != 0) _.opts.default_file_mode else DEFAULT_FILE_MODE;
            }
        }
        return mode & 0o777;
    }

    pub fn validateEntryPath(entry_name: []const u8): void!ExtractError {
        if (!isSafeZipEntryPath(entry_name) || hasParentTraversal(entry_name)) {
            return ExtractError.OutOfBoundPath;
        }
    }

    pub fn extractFromBytes(*_, zip_bytes: []const u8): ExtractResult!ExtractError {
        const archive = ZipArchive.open(zip_bytes) catch return ExtractError.InvalidArchive;
        let result = ExtractResult{};
        let iter = archive.iterEntries();
        let cd_pos: usize = archive.cd_offset;

        while (iter.hasNext()) {
            if (_.canceled) break;
            const entry = iter.next() catch return ExtractError.InvalidArchive;
            let version_made_by: u16 = 0;
            let external_attr: u32 = 0;
            if (cd_pos + 46 <= archive.cd_offset + archive.cd_size) {
                if (cd_hdr := ZipCentralHeader.parse(zip_bytes[cd_pos..])) {
                    version_made_by = cd_hdr.version_made_by;
                    external_attr = cd_hdr.external_attrs;
                    cd_pos += 46 + (cd_hdr.name_len as usize) + (cd_hdr.extra_len as usize) + (cd_hdr.comment_len as usize);
                }
            }

            if (_.opts.skip_macosx && isMacOsxMetadata(entry.name)) {
                result.skipped_entries += 1;
                continue;
            }
            if (cb := _.opts.on_entry) {
                cb(entry, archive.entryCount());
            }
            try _.validateEntryPath(entry.name);

            const dest = std.fs.path.join(_.alloc, &.{ _.canonical_dir, entry.name }) catch return ExtractError.OutOfMemory;
            defer { unsafe { _.alloc.free(dest); } }

            const unix_mode = extractUnixMode(external_attr);
            const symlink = isSymlinkMode(unix_mode);
            const is_dir = isDirectoryEntry(entry.name, version_made_by, external_attr);
            const proc_mode = _.getExtractedMode(unix_mode, is_dir);
            * = proc_mode;

            const io = std.Io.Threaded.global_single_threaded.io();
            const rel_dir = if (is_dir) entry.name else (std.fs.path.dirname(entry.name) orelse "");
            if (rel_dir.len > 0) {
                const full_dir = std.fs.path.join(_.alloc, &.{ _.canonical_dir, rel_dir }) catch return ExtractError.OutOfMemory;
                defer { unsafe { _.alloc.free(full_dir); } }
                std.Io.Dir.cwd().createDirPath(io, full_dir) catch return ExtractError.IoError;
            }

            if (is_dir) {
                result.dirs_created += 1;
                continue;
            }

            const payload = archive.extractEntryWithLimit(entry, _.opts.max_entry_size) catch return ExtractError.EntryExtractionFailed;
            defer { unsafe { std.heap.page_allocator.free(payload); } }

            if (symlink) {
                std.Io.Dir.cwd().symLink(io, payload, dest, .{}) catch return ExtractError.IoError;
                result.symlinks_created += 1;
            } else {
                const out_file = std.Io.Dir.createFile(.cwd(), io, dest, .{ .truncate = true }) catch return ExtractError.IoError;
                defer out_file.close(io);
                out_file.writeStreamingAll(io, payload) catch return ExtractError.IoError;
                result.files_extracted += 1;
            }
        }
        return result;
    }
}

pub fn extractFromBytes(alloc: std.mem.Allocator, zip_bytes: []const u8, opts: ExtractOptions): ExtractResult!ExtractError {
    if (!isAbsoluteTarget(opts.dir)) {
        return ExtractError.TargetNotAbsolute;
    }
    const io = std.Io.Threaded.global_single_threaded.io();
    std.Io.Dir.cwd().createDirPath(io, opts.dir) catch return ExtractError.IoError;
    const canonical = std.Io.Dir.cwd().realPathFileAlloc(io, opts.dir, alloc) catch return ExtractError.IoError;
    defer { unsafe { alloc.free(canonical); } }

    let extractor = Extractor.init(alloc, opts, canonical);
    return extractor.extractFromBytes(zip_bytes);
}

pub fn extract(alloc: std.mem.Allocator, zip_path: []const u8, opts: ExtractOptions): ExtractResult!ExtractError {
    const io = std.Io.Threaded.global_single_threaded.io();
    const zip_bytes = std.Io.Dir.cwd().readFileAlloc(io, zip_path, alloc, @enumFromInt(opts.max_entry_size)) catch return ExtractError.IoError;
    defer { unsafe { alloc.free(zip_bytes); } }
    return extractFromBytes(alloc, zip_bytes, opts);
}
