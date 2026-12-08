// Type definitions for CP

import { exists, readFileSync, remove } from "cap:fs";
import { joinPosix } from "cap:path";
import { JSON, JsonValue, JsonField } from "cap:json";
import { strEq, startsWith } from "cap:ascii";
export class PackageManager {
    name: &[]u8,
    command: &[]u8,
    version: (&[]u8)?,
    major_version: (&[]u8)?,
    build_meta: (&[]u8)?,
    lock_files: &[]&[]u8,
    extra_files: &[]&[]u8,
    warning: ([]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn findPackageManager(name: &[]u8): PackageManager?;
export fn isValidPmName(name: &[]u8): bool;
export fn isValidPmSegment(seg: &[]u8): bool;
export fn sanitizeWordChars(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export class ParsedPmField {
    name: []u8,
    version: (&[]u8)?,
    build_meta: (&[]u8)?,
    warning: ([]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parsePackageManagerField(allocator: std.mem.Allocator, field: &[]u8): !ParsedPmField;
export fn findJsonField(fields: []JsonField, key: &[]u8): JsonValue?;
export fn parseDevEnginesPackageManager(allocator: std.mem.Allocator, dev_engines: JsonValue): !ParsedPmField?;
export fn firstDigits(s: &[]u8): (&[]u8)?;
export fn joinPathBuf(dir: &[]u8, file: &[]u8, buf: []u8): &[]u8;
export class DetectOptions {
    include_parent_dirs: bool,
    ignore_lock_file: bool,
    ignore_package_json: bool,
    ignore_argv: bool,
    argv1: (&[]u8)?,
}

export fn detectPackageManager(allocator: std.mem.Allocator, cwd: &[]u8, opts: DetectOptions): !PackageManager?;
export class WorkspaceOptions {
    workspace: bool,
    workspace_pkg: (&[]u8)?,
    yarn_berry: bool,
}

export fn appendWorkspaceArgs(out: &mut std.ArrayList([]const u8), allocator: std.mem.Allocator, pm_name: &[]u8, opts: WorkspaceOptions): !void;
export class CommandSpec {
    command: &[]u8,
    args: []&[]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn fmtCommand(allocator: std.mem.Allocator, parts: &[]&[]u8): ![]u8;
export class DlxOptions {
    args: &[]&[]u8,
    packages: &[]&[]u8,
    short: bool,
}

export fn dlxArgs(allocator: std.mem.Allocator, pm_name: &[]u8, pkg_name: &[]u8, opts: DlxOptions): ![][]u8;
export class InstallCmdOptions {
    frozen_lock_file: bool,
    short: bool,
    ignore_workspace: bool,
}

export fn installDependenciesCommand(allocator: std.mem.Allocator, pm_name: &[]u8, opts: InstallCmdOptions): ![]u8;
export class AddCmdOptions {
    dev: bool,
    global: bool,
    short: bool,
    workspace: bool,
    workspace_pkg: (&[]u8)?,
    yarn_berry: bool,
}

export fn needsDenoPrefix(name: &[]u8): bool;
export fn addDependencyCommand(allocator: std.mem.Allocator, pm_name: &[]u8, names: &[]&[]u8, opts: AddCmdOptions): ![]u8;
export fn removeDependencyCommand(allocator: std.mem.Allocator, pm_name: &[]u8, names: &[]&[]u8, opts: AddCmdOptions): ![]u8;
export fn runScriptCommand(allocator: std.mem.Allocator, pm_name: &[]u8, script_name: &[]u8, args: &[]&[]u8): ![]u8;
export fn dlxCommand(allocator: std.mem.Allocator, pm_name: &[]u8, pkg_name: &[]u8, opts: DlxOptions): ![]u8;
export fn doesDependencyExist(cwd: &[]u8, pkg_name: &[]u8): bool;
export fn isDedupeSupported(pm_name: &[]u8): bool;
export fn dedupeCommand(allocator: std.mem.Allocator, pm_name: &[]u8, yarn_v1: bool): ![]u8;
export fn removeLockfiles(cwd: &[]u8, pm: PackageManager);
