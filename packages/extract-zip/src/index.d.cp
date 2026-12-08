// Type definitions for CP

import { ZipArchive, ZipCdEntry, ZipCentralHeader, isSafeZipEntryPath } from "cap:pack";
import { isAbsolutePosix, isAbsoluteWindows } from "cap:path";
import { startsWithBytes, endsWithBytes } from "cap:bin";
export error ExtractError { TargetNotAbsolute, OutOfBoundPath, InvalidArchive, EntryExtractionFailed, MissingSourceArg, IoError, OutOfMemory }

export class ExtractOptions {
    dir: &[]u8,
    default_dir_mode: u32,
    default_file_mode: u32,
    max_entry_size: usize,
    skip_macosx: bool,
    on_entry: (&(ZipCdEntry, u64) => void)?,
}

export class ExtractResult {
    files_extracted: usize,
    dirs_created: usize,
    symlinks_created: usize,
    skipped_entries: usize,
}

export class CliArgs {
    source: &[]u8,
    dest: &[]u8,
}

export fn parseCliArgs(args: &[]&[]u8, default_cwd: &[]u8): CliArgs ! ExtractError;
export fn isAbsoluteTarget(dir: &[]u8): bool;
export fn isMacOsxMetadata(name: &[]u8): bool;
export fn extractUnixMode(external_attr: u32): u32;
export fn isSymlinkMode(mode: u32): bool;
export fn isDirectoryEntry(name: &[]u8, version_made_by: u16, external_attr: u32): bool;
export fn hasParentTraversal(rel_path: &[]u8): bool;
export class Extractor {
    alloc: std.mem.Allocator,
    opts: ExtractOptions,
    canonical_dir: &[]u8,
    canceled: bool,
    fn init(alloc: std.mem.Allocator, opts: ExtractOptions, canonical_dir: &[]u8): Extractor;
    fn getExtractedMode(entry_mode: u32, is_dir: bool): u32;
    fn validateEntryPath(entry_name: &[]u8): void ! ExtractError;
    fn extractFromBytes(_: auto, zip_bytes: &[]u8): ExtractResult ! ExtractError;
}

export fn extractFromBytes(alloc: std.mem.Allocator, zip_bytes: &[]u8, opts: ExtractOptions): ExtractResult ! ExtractError;
export fn extract(alloc: std.mem.Allocator, zip_path: &[]u8, opts: ExtractOptions): ExtractResult ! ExtractError;
