// Type definitions for CP

export error FormatlyError { UnknownFormatter, DuplicateFormatterInOrder, DirectoryReadFailed, RootReachedWithoutStopDirectory, NoPatternsProvided, NoFilePathProvided, NoFormatterDetected, CommandFailed, InvalidCliArgument, OutOfMemory }

export enum FormatterId {
    Biome,
    Deno,
    Dprint,
    Oxfmt,
    Prettier
}

export enum RunnerKind {
    DryRun,
    ChildProcess,
    Virtual
}

export enum PackageAgent {
    Npm,
    Pnpm,
    Yarn,
    Bun
}

export class CommandSpec {
    command: &[]u8,
    args: std.ArrayList([]const u8),
    owns_command: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn formatCommandLine(allocator: std.mem.Allocator): ![]u8;
}

export class ProcessOutput {
    code: i32,
    signal: (&[]u8)?,
    stdout: &[]u8,
    stderr: &[]u8,
    owns_stdout: bool,
    owns_stderr: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ScriptEntry {
    name: &[]u8,
    command: &[]u8,
}

export class DirectorySnapshot {
    path: &[]u8,
    entries: &[]&[]u8,
}

export class ProjectSnapshot {
    directories: &[]DirectorySnapshot,
    scripts: &[]ScriptEntry,
    top_level_keys: &[]&[]u8,
    local_bins: &[]&[]u8,
    agent: PackageAgent,
}

export class ResolveOptions {
    order: &[]&[]u8,
    stop_directory: (&[]u8)?,
    snapshot: ProjectSnapshot?,
}

export class FormatlyOptions {
    cwd: &[]u8,
    dry_run: bool,
    check: bool,
    formatter: (&[]u8)?,
    order: &[]&[]u8,
    stop_directory: (&[]u8)?,
    file_path: &[]u8,
    snapshot: ProjectSnapshot?,
    executor: CommandExecutorFn?,
}

export class FormatRunResult {
    ran: bool,
    formatter_name: &[]u8,
    runner: RunnerKind,
    exit_code: i32,
    signal: (&[]u8)?,
    command_line: &[]u8,
    owns_command_line: bool,
    message: &[]u8,
    owns_message: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class FormatTextResult {
    ran: bool,
    formatter_name: &[]u8,
    formatted: &[]u8,
    owns_formatted: bool,
    message: &[]u8,
    owns_message: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class FormatFilesResult {
    ran: bool,
    formatter_name: &[]u8,
    changed: std.ArrayList([]const u8),
    error_message: &[]u8,
    owns_error_message: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CliResult {
    exit_code: i32,
    stdout: &[]u8,
    stderr: &[]u8,
    owns_stdout: bool,
    owns_stderr: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class FormatterDef {
    id: FormatterId,
    name: &[]u8,
    command: &[]u8,
    package_name: &[]u8,
    is_package_command: bool,
    differences_code: i32,
    package_key: (&[]u8)?,
}

export fn findFormatterByName(name: &[]u8): FormatterDef?;
export fn matchesConfigFile(id: FormatterId, filename: &[]u8): bool;
export fn matchesFormatScript(id: FormatterId, script: &[]u8): bool;
export fn matchesScript(id: FormatterId, script: &[]u8): bool;
export fn stripAnsiVt(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn parseLines(allocator: std.mem.Allocator, text: &[]u8): !std.ArrayList([]const u8);
export fn parseCheckChangedFiles(allocator: std.mem.Allocator, id: FormatterId, output: ProcessOutput): !std.ArrayList([]const u8);
export fn buildRunArgs(allocator: std.mem.Allocator, id: FormatterId, patterns: &[]&[]u8): !std.ArrayList([]const u8);
export fn buildCheckArgs(allocator: std.mem.Allocator, id: FormatterId, file_paths: &[]&[]u8): !std.ArrayList([]const u8);
export fn buildFormatTextArgs(allocator: std.mem.Allocator, id: FormatterId, file_path: &[]u8): !std.ArrayList([]const u8);
export fn orderFormatters(allocator: std.mem.Allocator, order: &[]&[]u8): ![]FormatterDef;
export fn resolveFormatterFromSnapshot(allocator: std.mem.Allocator, snapshot: ProjectSnapshot, order: &[]&[]u8): !FormatterDef?;
export fn parsePackageJsonFormatter(allocator: std.mem.Allocator, pkg_json_src: &[]u8, order: &[]&[]u8): !FormatterDef?;
export fn walkUpDirectories(allocator: std.mem.Allocator, cwd: &[]u8, stop_directory: (&[]u8)?): !std.ArrayList([]const u8);
export fn resolveFormatter(allocator: std.mem.Allocator, cwd: &[]u8, options: ResolveOptions): !FormatterDef?;
export fn selectFormatter(allocator: std.mem.Allocator, cwd: &[]u8, explicit_name: (&[]u8)?, options: ResolveOptions): !FormatterDef?;
export fn resolvePackageCommand(allocator: std.mem.Allocator, formatter: FormatterDef, base_args: &[]&[]u8, snapshot: ProjectSnapshot?): !CommandSpec;
export fn createOutputError(allocator: std.mem.Allocator, command: &[]u8, output: ProcessOutput): ![]u8;
export fn withOptionTerminator(allocator: std.mem.Allocator, positionals: &[]&[]u8, terminator_index: usize?): !std.ArrayList([]const u8);
export fn formatly(allocator: std.mem.Allocator, patterns: &[]&[]u8, options: FormatlyOptions): !FormatRunResult;
export fn format(allocator: std.mem.Allocator, text: &[]u8, options: FormatlyOptions): !FormatTextResult;
export fn formatFiles(allocator: std.mem.Allocator, file_paths: &[]&[]u8, options: FormatlyOptions): !FormatFilesResult;
export fn cli(allocator: std.mem.Allocator, args: &[]&[]u8, base_options: FormatlyOptions): !CliResult;
