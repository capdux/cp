// Type definitions for CP

export error JakeError { OutOfMemory, TaskNotFound, CyclicDependency, TaskFailed, InvalidArgument, InvalidRule, FileNotFound, CommandFailed, NamespaceNotFound, InvalidVersion, DirtyRepository }

export enum LogLevel {
    Info,
    Warn,
    Error
}

export class LogRecord {
    level: LogLevel,
    message: []u8,
}

export class Logger {
    quiet: bool,
    capture: bool,
    records: std.ArrayList(LogRecord),
    fn init(quiet: bool): Logger;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn log(_: auto, allocator: std.mem.Allocator, msg: &[]u8): !void;
    fn warn(_: auto, allocator: std.mem.Allocator, msg: &[]u8): !void;
    fn err(_: auto, allocator: std.mem.Allocator, msg: &[]u8): !void;
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn count(): usize;
    fn lastMessage(): (&[]u8)?;
}

export class OptDef {
    full: &[]u8,
    abbr: &[]u8,
    expect_value: bool,
    allow_value: bool,
}

export class ParsedOpt {
    name: []u8,
    value: []u8,
    is_flag: bool,
}

export class EnvAssignment {
    key: []u8,
    value: []u8,
}

export class ParsedArgs {
    opts: std.ArrayList(ParsedOpt),
    task_names: std.ArrayList([]u8),
    env_vars: std.ArrayList(EnvAssignment),
    fn init(): ParsedArgs;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getOpt(name: &[]u8): (&[]u8)?;
    fn hasOpt(name: &[]u8): bool;
    fn getEnv(key: &[]u8): (&[]u8)?;
    fn setOpt(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8, is_flag: bool): !void;
}

export fn isOpt(arg: &[]u8): bool;
export fn removeOptPrefix(opt: &[]u8): &[]u8;
export class ArgParser {
    defs: &[]OptDef,
    fn init(defs: &[]OptDef): ArgParser;
    fn findDef(raw_name: &[]u8): OptDef?;
    fn parse(allocator: std.mem.Allocator, args: &[]&[]u8): !ParsedArgs;
}

export fn isAbsolute(p: &[]u8): bool;
export fn absolutize(allocator: std.mem.Allocator, p: &[]u8, cwd: &[]u8): ![]u8;
export fn joinPath(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn normalizePath(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn dirname(p: &[]u8): &[]u8;
export fn basename(p: &[]u8): &[]u8;
export fn extname(p: &[]u8): &[]u8;
export fn fileExists(p: &[]u8): bool;
export fn isDirectoryPath(p: &[]u8): bool;
export fn mkdirP(dir_path: &[]u8): !void;
export fn rmRf(target: &[]u8): !void;
export fn copyFile(from_path: &[]u8, to_path: &[]u8): !void;
export fn cpR(allocator: std.mem.Allocator, from_path: &[]u8, to_path: &[]u8): !void;
export fn fileMtimeNs(p: &[]u8): i128?;
export fn readdirR(allocator: std.mem.Allocator, root_dir: &[]u8): ![][]u8;
export class ExecOptions {
    print_stdout: bool,
    print_stderr: bool,
    break_on_error: bool,
    cwd: &[]u8,
}

export class ExecResult {
    exit_code: u8,
    stdout: []u8,
    stderr: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn ok(): bool;
}

export fn quoteShellArg(allocator: std.mem.Allocator, arg: &[]u8): ![]u8;
export fn formatCommandLine(allocator: std.mem.Allocator, argv: &[]&[]u8): ![]u8;
export class Exec {
    cmds: std.ArrayList([]u8),
    options: ExecOptions,
    results: std.ArrayList(ExecResult),
    completed: bool,
    fn init(allocator: std.mem.Allocator, initial_cmds: &[]&[]u8, opts: ExecOptions): !Exec;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn append(_: auto, allocator: std.mem.Allocator, cmd: &[]u8): !void;
    fn run(_: auto, allocator: std.mem.Allocator): !void;
}

export fn runShellCommand(allocator: std.mem.Allocator, cmd: &[]u8, opts: ExecOptions): !ExecResult;
export fn generateUuid(allocator: std.mem.Allocator, seed: u64): ![]u8;
export class SplitNamespace {
    ns_path: &[]u8,
    name: &[]u8,
}

export fn splitNamespace(full_name: &[]u8): SplitNamespace;
export fn joinNamespace(allocator: std.mem.Allocator, ns_path: &[]u8, local_name: &[]u8): ![]u8;
export fn resolveNamespaceName(allocator: std.mem.Allocator, current_ns: &[]u8, raw_name: &[]u8): ![]u8;
export class Namespace {
    name: []u8,
    full_path: []u8,
    parent_path: []u8,
    task_full_names: std.ArrayList([]u8),
    child_ns_paths: std.ArrayList([]u8),
    rule_indices: std.ArrayList(usize),
    fn init(allocator: std.mem.Allocator, name: &[]u8, parent_path: &[]u8): !Namespace;
    fn initRoot(allocator: std.mem.Allocator): !Namespace;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isRootNamespace(): bool;
    fn addTask(_: auto, allocator: std.mem.Allocator, full_name: &[]u8): !void;
    fn addChildNamespace(_: auto, allocator: std.mem.Allocator, child_path: &[]u8): !void;
    fn addRule(_: auto, allocator: std.mem.Allocator, rule_idx: usize): !void;
    fn hasTask(full_name: &[]u8): bool;
}

export enum TaskKind {
    JakeTask,
    FileTask,
    DirectoryTask
}

export enum TaskStatus {
    Unstarted,
    Started,
    Done,
    Failed
}

export class TaskContext {
    full_name: &[]u8,
    args: &[]&[]u8,
    prereqs: &[]&[]u8,
    source: &[]u8,
    user_data: usize,
}

export class ParsedPrereq {
    name: []u8,
    args: std.ArrayList([]u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parsePrereqName(allocator: std.mem.Allocator, raw: &[]u8): !ParsedPrereq;
export class TaskOptions {
    concurrency: usize,
    async_task: bool,
}

export class JakeTask {
    name: []u8,
    full_name: []u8,
    namespace_path: []u8,
    description: []u8,
    source: []u8,
    kind: TaskKind,
    status: TaskStatus,
    prereqs: std.ArrayList([]u8),
    action: TaskActionFn?,
    concurrency: usize,
    run_count: usize,
    user_data: usize,
    fn init(allocator: std.mem.Allocator, name: &[]u8, ns_path: &[]u8, kind: TaskKind, prereqs: &[]&[]u8, action: TaskActionFn?, description: &[]u8, opts: TaskOptions): !JakeTask;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setSource(_: auto, allocator: std.mem.Allocator, src: &[]u8): !void;
    fn addPrereq(_: auto, allocator: std.mem.Allocator, prereq: &[]u8): !void;
    fn reenable(_: auto);
    fn isNeeded(): bool;
    fn execute(_: auto, allocator: std.mem.Allocator, args: &[]&[]u8): !void;
}

export fn stringEndWith(s: &[]u8, suffix: &[]u8): bool;
export fn stringReplaceSuffix(allocator: std.mem.Allocator, s: &[]u8, old_suffix: &[]u8, new_suffix: &[]u8): ![]u8;
export class Rule {
    pattern: []u8,
    source_pattern: []u8,
    ns_path: []u8,
    prereqs: std.ArrayList([]u8),
    action: TaskActionFn?,
    description: []u8,
    fn init(allocator: std.mem.Allocator, pattern: &[]u8, source_pattern: &[]u8, ns_path: &[]u8, prereqs: &[]&[]u8, action: TaskActionFn?, description: &[]u8): !Rule;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn matches(target_name: &[]u8): bool;
    fn getSource(allocator: std.mem.Allocator, target_name: &[]u8): ![]u8;
}

export class Loader {
    cwd: []u8,
    loaded_files: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator, cwd: &[]u8): !Loader;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn findImplicitJakefile(allocator: std.mem.Allocator, dir: &[]u8): !([]u8)?;
    fn resolveJakefile(allocator: std.mem.Allocator, explicit_opt: (&[]u8)?): !([]u8)?;
    fn findJakeLibFiles(allocator: std.mem.Allocator, jakelib_dir: &[]u8): ![][]u8;
    fn recordLoaded(_: auto, allocator: std.mem.Allocator, path: &[]u8): !void;
}

export class ProgramOptions {
    jakefile: []u8,
    directory: []u8,
    jakelibdir: []u8,
    tasks_filter: []u8,
    list_tasks: bool,
    quiet: bool,
    always_make: bool,
    trace: bool,
    help: bool,
    version: bool,
    allow_rejection: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Program {
    opts: ProgramOptions,
    task_names: std.ArrayList([]u8),
    env_vars: std.ArrayList(EnvAssignment),
    fn init(): Program;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn parseArgs(_: auto, allocator: std.mem.Allocator, argv: &[]&[]u8): !void;
    fn formatVersion(allocator: std.mem.Allocator): ![]u8;
    fn formatHelp(allocator: std.mem.Allocator): ![]u8;
    fn autocompletions(allocator: std.mem.Allocator, all_tasks: &[]&[]u8, cur: &[]u8): ![][]u8;
}

export enum ArchiveFormat {
    Tar,
    TarGz,
    TarBz2,
    Zip
}

export class PackageTask {
    name: []u8,
    version: []u8,
    package_dir: []u8,
    package_files: FileList,
    need_tar: bool,
    need_tar_gz: bool,
    need_tar_bz2: bool,
    need_zip: bool,
    fn init(allocator: std.mem.Allocator, name: &[]u8, version: &[]u8): !PackageTask;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setPackageDir(_: auto, allocator: std.mem.Allocator, dir: &[]u8): !void;
    fn packageName(allocator: std.mem.Allocator): ![]u8;
    fn packageDirPath(allocator: std.mem.Allocator): ![]u8;
    fn archiveFileName(allocator: std.mem.Allocator, fmt: ArchiveFormat): ![]u8;
    fn archiveCommand(allocator: std.mem.Allocator, fmt: ArchiveFormat): ![]u8;
    fn stageFiles(_: auto, allocator: std.mem.Allocator): !usize;
    fn clean(_: auto, allocator: std.mem.Allocator): !void;
}

export enum SemverBump {
    Patch,
    Minor,
    Major
}

export fn bumpSemverVersion(allocator: std.mem.Allocator, version: &[]u8, kind: SemverBump): ![]u8;
export class PublishTask {
    name: []u8,
    git_cmd: &[]u8,
    npm_cmd: &[]u8,
    schedule_bump: SemverBump,
    package_files: FileList,
    prereqs: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator, name: &[]u8): !PublishTask;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn formatTagCommand(allocator: std.mem.Allocator, version: &[]u8): ![]u8;
    fn formatPublishCommand(allocator: std.mem.Allocator, tarball: &[]u8): ![]u8;
}

export class TestTask {
    name: []u8,
    test_files: FileList,
    passed: usize,
    failed: usize,
    fn init(allocator: std.mem.Allocator, name: &[]u8): !TestTask;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn recordResult(_: auto, ok: bool);
    fn allPassed(): bool;
}

export class Jake {
    tasks: std.ArrayList(JakeTask),
    namespaces: std.ArrayList(Namespace),
    rules: std.ArrayList(Rule),
    ns_stack: std.ArrayList([]u8),
    current_desc: []u8,
    logger: Logger,
    program: Program,
    execution_log: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator): !Jake;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn currentNamespacePath(): &[]u8;
    fn desc(_: auto, allocator: std.mem.Allocator, text: &[]u8): !void;
    fn takeDesc(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn beginNamespace(_: auto, allocator: std.mem.Allocator, name: &[]u8): !void;
    fn endNamespace(_: auto, allocator: std.mem.Allocator);
    fn task(_: auto, allocator: std.mem.Allocator, name: &[]u8, prereqs: &[]&[]u8, action: TaskActionFn?): !usize;
    fn file(_: auto, allocator: std.mem.Allocator, name: &[]u8, prereqs: &[]&[]u8, action: TaskActionFn?): !usize;
    fn directory(_: auto, allocator: std.mem.Allocator, name: &[]u8): !usize;
    fn registerTask(_: auto, allocator: std.mem.Allocator, name: &[]u8, kind: TaskKind, prereqs: &[]&[]u8, action: TaskActionFn?, opts: TaskOptions): !usize;
    fn rule(_: auto, allocator: std.mem.Allocator, pattern: &[]u8, source_pattern: &[]u8, prereqs: &[]&[]u8, action: TaskActionFn?): !usize;
    fn findTaskIndex(full_name: &[]u8): usize?;
    fn attemptRule(_: auto, allocator: std.mem.Allocator, target_name: &[]u8): !usize?;
    fn invoke(_: auto, allocator: std.mem.Allocator, invocation: &[]u8): !void;
    fn runTaskRecursive(_: auto, allocator: std.mem.Allocator, raw_name: &[]u8, caller_ns: &[]u8, args: &[]&[]u8, visiting: &mut std.ArrayList([]const u8)): !void;
    fn formatTaskDescriptions(allocator: std.mem.Allocator, filter: &[]u8): ![]u8;
    fn runCli(_: auto, allocator: std.mem.Allocator, argv: &[]&[]u8): !void;
}

export class DependencyEdge {
    from_task: []u8,
    to_prereq: []u8,
}

export class ParallelWave {
    level: usize,
    task_names: std.ArrayList([]u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ExecutionPlan {
    order: std.ArrayList([]u8),
    waves: std.ArrayList(ParallelWave),
    fn init(): ExecutionPlan;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn totalTasks(): usize;
    fn waveCount(): usize;
}

export fn computeExecutionPlan(allocator: std.mem.Allocator, jake: &Jake, target_task: &[]u8): !ExecutionPlan;
export fn hasCycle(allocator: std.mem.Allocator, jake: &Jake): !bool;
export fn formatDotGraph(allocator: std.mem.Allocator, jake: &Jake): ![]u8;
export fn formatAsciiTree(allocator: std.mem.Allocator, jake: &Jake, target_task: &[]u8): ![]u8;
export class Semver {
    major: u64,
    minor: u64,
    patch: u64,
    fn parse(raw: &[]u8): !Semver;
    fn compare(other: Semver): i32;
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export fn parsePackageJsonVersion(allocator: std.mem.Allocator, pkg_json: &[]u8): ![]u8;
export fn updatePackageJsonVersion(allocator: std.mem.Allocator, pkg_json: &[]u8, new_version: &[]u8): ![]u8;
export class GitStatusSummary {
    clean: bool,
    modified_count: usize,
    untracked_count: usize,
    staged_count: usize,
}

export fn parseGitStatusPorcelain(output: &[]u8): GitStatusSummary;
export class PublishPlanStep {
    label: []u8,
    command: []u8,
}

export class PublishPlan {
    package_name: []u8,
    old_version: []u8,
    new_version: []u8,
    branch: []u8,
    steps: std.ArrayList(PublishPlanStep),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn stepCount(): usize;
}

export fn buildPublishPlan(allocator: std.mem.Allocator, package_name: &[]u8, current_version: &[]u8, bump: SemverBump, branch: &[]u8, git_cmd: &[]u8, npm_cmd: &[]u8): !PublishPlan;
export class TestCaseResult {
    name: []u8,
    passed: bool,
    duration_ms: f64,
    error_message: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class TestSuiteReport {
    suite_name: []u8,
    cases: std.ArrayList(TestCaseResult),
    fn init(allocator: std.mem.Allocator, suite_name: &[]u8): !TestSuiteReport;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addPass(_: auto, allocator: std.mem.Allocator, name: &[]u8, duration_ms: f64): !void;
    fn addFail(_: auto, allocator: std.mem.Allocator, name: &[]u8, duration_ms: f64, err_msg: &[]u8): !void;
    fn passedCount(): usize;
    fn failedCount(): usize;
    fn totalDurationMs(): f64;
    fn formatTap(allocator: std.mem.Allocator): ![]u8;
    fn formatSummary(allocator: std.mem.Allocator): ![]u8;
}

export fn filterTestNames(allocator: std.mem.Allocator, names: &[]&[]u8, filter: &[]u8): ![][]u8;
export class FileFingerprint {
    path: []u8,
    hash: []u8,
    mtime_ns: i128,
}

export class BuildCache {
    entries: std.ArrayList(FileFingerprint),
    fn init(): BuildCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn recordContent(_: auto, allocator: std.mem.Allocator, path: &[]u8, content: &[]u8): !void;
    fn isContentChanged(path: &[]u8, content: &[]u8): bool;
    fn count(): usize;
}

export class EnvPair {
    key: &[]u8,
    value: &[]u8,
}

export fn expandEnvTemplate(allocator: std.mem.Allocator, tmpl: &[]u8, env: &[]EnvPair): ![]u8;
export fn registerPackageTasks(jake: &mut Jake, allocator: std.mem.Allocator, pkg_name: &[]u8, pkg_version: &[]u8, stage_action: TaskActionFn?, clean_action: TaskActionFn?): !void;
export fn registerCleanTasks(jake: &mut Jake, allocator: std.mem.Allocator, clean_action: TaskActionFn?, clobber_action: TaskActionFn?): !void;
export fn checkVersionMismatch(allocator: std.mem.Allocator, local_version: &[]u8): !([]u8)?;
export class TaskMetadata {
    name: []u8,
    description: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn scanJakefileDeclarations(allocator: std.mem.Allocator, source: &[]u8): ![]TaskMetadata;
export enum TaskEventKind {
    Start,
    Complete,
    Skip,
    Error
}

export class TaskEvent {
    kind: TaskEventKind,
    task_name: []u8,
    timestamp_ns: i128,
    duration_ms: f64,
    detail: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class TaskEventBus {
    history: std.ArrayList(TaskEvent),
    listeners: std.ArrayList(TaskEventListenerFn),
    fn init(): TaskEventBus;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn on(_: auto, allocator: std.mem.Allocator, listener: TaskEventListenerFn): !void;
    fn emit(_: auto, allocator: std.mem.Allocator, kind: TaskEventKind, task_name: &[]u8, duration_ms: f64, detail: &[]u8): !void;
    fn countByKind(kind: TaskEventKind): usize;
    fn clear(_: auto, allocator: std.mem.Allocator);
}

export class TaskTiming {
    task_name: []u8,
    duration_ms: f64,
    succeeded: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class BuildReport {
    timings: std.ArrayList(TaskTiming),
    dry_run: bool,
    keep_going: bool,
    fn init(dry_run: bool, keep_going: bool): BuildReport;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn record(_: auto, allocator: std.mem.Allocator, name: &[]u8, duration_ms: f64, succeeded: bool): !void;
    fn totalDurationMs(): f64;
    fn failedCount(): usize;
    fn formatReport(allocator: std.mem.Allocator): ![]u8;
}

export fn runWithReport(jake: &mut Jake, allocator: std.mem.Allocator, target_task: &[]u8, bus: &mut TaskEventBus, dry_run: bool, keep_going: bool): !BuildReport;
export class StemRule {
    target_prefix: []u8,
    target_suffix: []u8,
    source_prefix: []u8,
    source_suffix: []u8,
    fn parse(allocator: std.mem.Allocator, target_pat: &[]u8, source_pat: &[]u8): !StemRule;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn matchStem(target_path: &[]u8): (&[]u8)?;
    fn resolveSource(allocator: std.mem.Allocator, target_path: &[]u8): !([]u8)?;
}

export fn matchesGlob(pattern: &[]u8, path: &[]u8): bool;
export fn replaceExtension(allocator: std.mem.Allocator, path: &[]u8, new_ext: &[]u8): ![]u8;
export fn rebasePaths(allocator: std.mem.Allocator, paths: &[]&[]u8, from_dir: &[]u8, to_dir: &[]u8, new_ext: (&[]u8)?): ![][]u8;
export class TarCommandOptions {
    format: ArchiveFormat,
    archive_path: &[]u8,
    root_dir: &[]u8,
    base_dir: &[]u8,
    exclude_vcs: bool,
}

export fn buildArchiveCommand(allocator: std.mem.Allocator, opts: TarCommandOptions): ![]u8;
export class ManifestEntry {
    path: []u8,
    digest: []u8,
}

export class BuildManifest {
    entries: std.ArrayList(ManifestEntry),
    fn init(): BuildManifest;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, path: &[]u8, digest: &[]u8): !void;
    fn get(path: &[]u8): (&[]u8)?;
    fn serialize(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, raw: &[]u8): !BuildManifest;
}

export class CliRunResult {
    exit_code: u8,
    stdout: []u8,
    stderr: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn runJakeCli(jake: &mut Jake, allocator: std.mem.Allocator, argv: &[]&[]u8, local_version: (&[]u8)?): !CliRunResult;
export fn formatJakeError(allocator: std.mem.Allocator, task_name: &[]u8, err_name: &[]u8, trace: bool): ![]u8;
export fn resolveWorkingDirectory(allocator: std.mem.Allocator, cwd: &[]u8, dir_opt: &[]u8): ![]u8;
export fn collectTaskNames(allocator: std.mem.Allocator, jake: &Jake): ![]&[]u8;
export fn formatBashCompletionScript(allocator: std.mem.Allocator): ![]u8;
export fn formatZshCompletionScript(allocator: std.mem.Allocator): ![]u8;
export class JakeSummaryStats {
    total_tasks: usize,
    standard_tasks: usize,
    file_tasks: usize,
    dir_tasks: usize,
    total_namespaces: usize,
    total_rules: usize,
    completed_tasks: usize,
    failed_tasks: usize,
    fn format(allocator: std.mem.Allocator): ![]u8;
}

export fn collectJakeStats(jake: &Jake): JakeSummaryStats;
export fn formatLoaderSummary(allocator: std.mem.Allocator, loader: &Loader): ![]u8;
export class FileList {
    allocator: std.mem.Allocator,
    pendingAdd: std.ArrayList(IncludeItem),
    pending: bool,
    useDefaultExcludes: bool,
    excludeRules: std.ArrayList(ExcludeRule),
    excludeFuncs: std.ArrayList(*const fn ([]const u8) bool),
    items: std.ArrayList([]u8),
    verbose: bool,
    fn init(allocator: std.mem.Allocator): FileList;
    fn deinit(_: auto);
    fn include(_: auto, pattern: &[]u8): !void;
    fn includeMany(_: auto, patterns: &[]&[]u8): !void;
    fn exclude(_: auto, pattern: &[]u8): !void;
    fn excludeFunc(_: auto, pred: &(&[]u8) => bool): !void;
    fn shouldExclude(name: &[]u8): bool;
    fn resolveExclude(_: auto);
    fn appendUnique(_: auto, path: &[]u8): !void;
    fn resolve(_: auto): !void;
    fn toArray(_: auto): !&[][]u8;
    fn length(_: auto): !usize;
    fn clearInclusions(_: auto);
    fn clearExclusions(_: auto);
    fn clone(_: auto, allocator: std.mem.Allocator): !FileList;
    fn push(_: auto, path: &[]u8): !void;
    fn pop(_: auto): !([]u8)?;
    fn shift(_: auto): !([]u8)?;
    fn indexOf(_: auto, target: &[]u8): !usize?;
    fn includes(_: auto, target: &[]u8): !bool;
    fn slice(_: auto, allocator: std.mem.Allocator, start: usize, end: usize?): !FileList;
    fn filter(_: auto, allocator: std.mem.Allocator, pred: &(&[]u8) => bool): !FileList;
    fn concat(_: auto, allocator: std.mem.Allocator, other: &mut FileList): !FileList;
    fn join(_: auto, allocator: std.mem.Allocator, sep: &[]u8): ![]u8;
}

