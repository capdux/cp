// Type definitions for CP

export enum TrybuildErrorKind {
    Cargo,
    CargoFail,
    Glob,
    Io,
    Metadata,
    Mismatch,
    Open,
    Pattern,
    PkgName,
    ProjectDir,
    ReadStderr,
    RunFailed,
    ShouldNotHaveCompiled,
    TomlDe,
    TomlSer,
    UpdateVar,
    WriteStderr
}

export fn errorKindDefaultMessage(kind: TrybuildErrorKind): string;
export fn errorKindCode(kind: TrybuildErrorKind): string;
export class TrybuildError {
    kind: TrybuildErrorKind,
    message: string,
    path: string,
    detail: string,
    fn new(kind: TrybuildErrorKind): TrybuildError;
    fn withDetail(kind: TrybuildErrorKind, detail: string): TrybuildError;
    fn withPath(kind: TrybuildErrorKind, path: string, detail: string): TrybuildError;
    fn code(): string;
    fn isTestFailure(): bool;
    fn isPrepareFailure(): bool;
    fn hasPath(): bool;
    fn hasDetail(): bool;
}

export class ErrorList {
    items: []TrybuildError,
    fn new(): ErrorList;
    fn deinit(_: auto);
    fn push(_: auto, err: TrybuildError);
    fn len(): usize;
    fn isEmpty(): bool;
    fn hasKind(kind: TrybuildErrorKind): bool;
    fn clear(_: auto);
}

export enum UpdateMode {
    Wip,
    Overwrite
}

export fn parseUpdateEnv(val: string): UpdateMode?;
export fn updateModeName(mode: UpdateMode): string;
export class StrBuf {
    bytes: []u8,
    fn new(): StrBuf;
    fn deinit(_: auto);
    fn pushByte(_: auto, b: u8);
    fn pushStr(_: auto, s: string);
    fn pushLine(_: auto, s: string);
    fn pushUsize(_: auto, n: usize);
    fn asSlice(): string;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
}

export fn strStartsWith(haystack: string, prefix: string): bool;
export fn strEndsWith(haystack: string, suffix: string): bool;
export fn strFind(haystack: string, needle: string): usize?;
export fn strContains(haystack: string, needle: string): bool;
export fn strEquals(a: string, b: string): bool;
export class CanonicalPath {
    raw: string,
    fn new(path: string): CanonicalPath;
    fn isAbsolute(): bool;
    fn fileName(): string;
    fn fileStem(): string;
    fn extension(): string;
    fn parent(): string;
}

export class Directory {
    path: string,
    fn new(path: string): Directory;
    fn joinInto(buf: &mut StrBuf, segment: string);
    fn parent(): Directory?;
    fn stripPrefix(full_path: string): string?;
}

export fn withExtensionInto(out: &mut StrBuf, path: string, new_ext: string);
export enum DiffOp {
    Equal,
    Delete,
    Insert
}

export enum RenderMode {
    Highlight,
    Context,
    Skip
}

export class DiffLine {
    op: DiffOp,
    line_no_expected: usize,
    line_no_actual: usize,
    text: string,
}

export fn splitLines(input: string): []string;
export class LineDiff {
    lines: []DiffLine,
    equal_count: usize,
    delete_count: usize,
    insert_count: usize,
    fn compute(expected: string, actual: string): LineDiff;
    fn deinit(_: auto);
    fn isEmpty(): bool;
    fn hasChanges(): bool;
    fn renderModeFor(idx: usize, is_expected: bool): RenderMode;
    fn renderUnified(out: &mut StrBuf);
}

export enum TermColor {
    Default,
    Red,
    Green,
    Yellow,
    Blue,
    Cyan
}

export enum MessageLevel {
    Failure,
    Warning
}

export class Term {
    color_enabled: bool,
    is_bold: bool,
    current_color: TermColor,
    fn new(color_enabled: bool): Term;
    fn setBold(_: auto, out: &mut StrBuf);
    fn setColor(_: auto, color: TermColor, out: &mut StrBuf);
    fn setBoldColor(_: auto, color: TermColor, out: &mut StrBuf);
    fn reset(_: auto, out: &mut StrBuf);
}

export class MessageWriter {
    term: Term,
    buf: StrBuf,
    warning_count: usize,
    failure_count: usize,
    fn new(color_enabled: bool): MessageWriter;
    fn deinit(_: auto);
    fn asText(): string;
    fn clear(_: auto);
    fn prepareFail(_: auto, err: TrybuildError);
    fn testFail(_: auto, err: TrybuildError);
    fn noTestsEnabled(_: auto);
    fn ok(_: auto);
    fn beginTest(_: auto, path: string, expected_label: string, show_expected: bool);
    fn failedToBuild(_: auto, stderr: string);
    fn shouldNotHaveCompiled(_: auto);
    fn writeStderrWip(_: auto, wip_path: string, stderr_path: string, stderr: string);
    fn overwriteStderr(_: auto, stderr_path: string, stderr: string);
    fn mismatch(_: auto, expected: string, actual: string);
    fn warnings(_: auto, warning_text: string);
    fn failOutput(_: auto, level: MessageLevel, stdout_text: string);
    fn snippet(_: auto, color: TermColor, content: string);
}

export enum Edition {
    E2015,
    E2018,
    E2021,
    E2024
}

export fn editionToString(ed: Edition): string;
export fn parseEdition(s: string): Edition?;
export class EditionOrInherit {
    inherited: bool,
    edition: Edition,
    fn explicit(ed: Edition): EditionOrInherit;
    fn workspaceInherited(): EditionOrInherit;
    fn resolve(workspace_edition: Edition): Edition;
}

export class Dependency {
    name: string,
    version: string,
    path: string,
    default_features: bool,
    features: []string,
    package_alias: string,
    git: string,
    branch: string,
    tag: string,
    rev: string,
    registry: string,
    optional: bool,
    fn fromVersion(name: string, version: string): Dependency;
    fn fromPath(name: string, path: string): Dependency;
    fn deinit(_: auto);
    fn addFeature(_: auto, feat: string);
    fn isPathDep(): bool;
    fn writeTomlLine(out: &mut StrBuf);
}

export class BinTarget {
    name: string,
    path: string,
    fn new(name: string, path: string): BinTarget;
}

export class PatchEntry {
    registry: string,
    crate_name: string,
    path: string,
    git: string,
    fn pathPatch(registry: string, crate_name: string, path: string): PatchEntry;
}

export class BuildManifest {
    package_name: string,
    package_version: string,
    edition: Edition,
    resolver: string,
    publish: bool,
    bins: []BinTarget,
    dependencies: []Dependency,
    patches: []PatchEntry,
    features: []string,
    is_workspace_root: bool,
    fn new(package_name: string, edition: Edition): BuildManifest;
    fn deinit(_: auto);
    fn addBin(_: auto, name: string, path: string);
    fn addDependency(_: auto, dep: Dependency);
    fn addPatch(_: auto, patch: PatchEntry);
    fn addFeature(_: auto, feat: string);
    fn toToml(out: &mut StrBuf);
}

export fn buildRustflagsToml(out: &mut StrBuf, extra_flags: &[]string, has_pass_through: bool);
export fn isRelativePath(p: string): bool;
export fn resolveDependencyPath(out: &mut StrBuf, manifest_dir: Directory, dep_path: string);
export enum LockKind {
    Exclusive,
    Shared
}

export class FileLock {
    path: string,
    kind: LockKind,
    acquired: bool,
    acquire_attempts: usize,
    fn acquireExclusive(path: string): FileLock;
    fn acquireShared(path: string): FileLock;
    fn isLocked(): bool;
    fn unlock(_: auto);
}

export fn isLowerHexDigit(b: u8): bool;
export fn isValidArtifactHash(s: string): bool;
export fn extractFeaturesFromFingerprint(fingerprint: string): []string;
export class ArtifactNameParts {
    base_name: string,
    hash_suffix: string,
    valid: bool,
    fn parse(exe_name: string): ArtifactNameParts;
}

export enum Expected {
    Pass,
    CompileFail
}

export fn expectedLabel(exp: Expected): string;
export class TestSpec {
    path: string,
    expected: Expected,
    fn pass(path: string): TestSpec;
    fn compileFail(path: string): TestSpec;
}

export class ExpandedTest {
    name: string,
    path: string,
    expected: Expected,
    is_from_glob: bool,
    fn new(name: string, path: string, expected: Expected, is_from_glob: bool): ExpandedTest;
}

export fn hasGlobMeta(pattern: string): bool;
export fn globMatch(pattern: string, text: string): bool;
export fn formatBinNameInto(out: &mut StrBuf, index: usize);
export fn expandTestSpecs(specs: &[]TestSpec, candidates: &[]string): []ExpandedTest;
export fn filterExpandedTests(tests: &[]ExpandedTest, filter_substr: string): []ExpandedTest;
export class NormalizeContext {
    krate: string,
    source_dir: string,
    workspace: string,
    input_file: string,
    target_dir: string,
    path_dep_names: []string,
    path_dep_dirs: []string,
    fn new(krate: string, source_dir: string, workspace: string, input_file: string): NormalizeContext;
    fn deinit(_: auto);
    fn addPathDependency(_: auto, dep_name: string, dep_dir: string);
}

export enum NormalizationLevel {
    Basic,
    StripCouldNotCompile,
    StripForMoreInformation,
    StripLongTypeName,
    HideNumbers,
    NormalizeCargoRegistry,
    NormalizePaths,
    Unindent,
    Full
}

export enum IndentedLineKind {
    Normal,
    Pipe,
    Note,
    Help,
    Empty
}

export fn trimStderr(input: string, out: &mut StrBuf);
export fn isBlankLine(line: string): bool;
export fn isAsciiLowercaseHex(s: string): bool;
export fn asciiToLower(b: u8): u8;
export fn replaceCaseInsensitive(line: string, pattern: string, replacement: string, out: &mut StrBuf);
export fn replaceAll(line: string, pattern: string, replacement: string, out: &mut StrBuf);
export fn hideLeadingNumbers(line: string, out: &mut StrBuf);
export fn hideTrailingNumbers(line: string, out: &mut StrBuf);
export fn normalizeCargoRegistry(line: string, out: &mut StrBuf);
export fn classifyIndentedLine(line: string): IndentedLineKind;
export fn countLeadingSpaces(line: string): usize;
export fn unindentDiagnostics(diag: string, out: &mut StrBuf);
export fn isBoilerplateFooterLine(line: string): bool;
export fn normalizeDiagnostics(raw_stderr: string, ctx: NormalizeContext, level: NormalizationLevel, out: &mut StrBuf);
export fn matchesAnyVariation(expected: string, actual: string, ctx: NormalizeContext): bool;
export class BuildTarget {
    name: string,
    kind: string,
    src_path: string,
    fn new(name: string, kind: string, src_path: string): BuildTarget;
    fn isLib(): bool;
    fn isBin(): bool;
}

export class PackageMetadata {
    name: string,
    version: string,
    manifest_path: string,
    edition: string,
    targets: []BuildTarget,
    fn new(name: string, version: string, manifest_path: string, edition: string): PackageMetadata;
    fn deinit(_: auto);
    fn addTarget(_: auto, target: BuildTarget);
}

export class CargoMetadata {
    target_directory: string,
    workspace_root: string,
    packages: []PackageMetadata,
    fn new(target_directory: string, workspace_root: string): CargoMetadata;
    fn deinit(_: auto);
    fn addPackage(_: auto, pkg: PackageMetadata);
    fn findPackageIndex(name: string): usize?;
}

export class CargoCommand {
    program: string,
    args: []string,
    target_dir: string,
    manifest_path: string,
    color_always: bool,
    fn new(program: string, target_dir: string, manifest_path: string): CargoCommand;
    fn deinit(_: auto);
    fn arg(_: auto, a: string);
    fn argCount(): usize;
    fn formatCommandLine(out: &mut StrBuf);
}

export fn buildTestCommand(target_dir: string, manifest_path: string, bin_name: string, features: &[]string): CargoCommand;
export fn buildAllTestsCommand(target_dir: string, manifest_path: string): CargoCommand;
export fn runTestCommand(target_dir: string, manifest_path: string, bin_name: string): CargoCommand;
export enum CargoMessageReason {
    CompilerMessage,
    CompilerArtifact,
    BuildScriptExecuted,
    BuildFinished,
    Unknown
}

export class ParsedCargoMessage {
    reason: CargoMessageReason,
    target_name: string,
    level: string,
    rendered: string,
    success: bool,
    fn unknown(): ParsedCargoMessage;
    fn isError(): bool;
    fn isWarning(): bool;
}

export fn extractJsonStringField(line: string, key: string): string;
export fn parseCargoJsonLine(line: string): ParsedCargoMessage;
export enum Outcome {
    Passed,
    FailedToBuild,
    ShouldNotHaveCompiled,
    StderrMismatch,
    StderrWipCreated,
    StderrOverwritten,
    RunFailed
}

export fn outcomeIsSuccess(o: Outcome): bool;
export class PathDependency {
    name: string,
    normalized_path: string,
    fn new(name: string, normalized_path: string): PathDependency;
}

export class Project {
    dir: Directory,
    source_dir: Directory,
    target_dir: Directory,
    name: string,
    edition: Edition,
    update: UpdateMode,
    has_pass: bool,
    has_compile_fail: bool,
    features: []string,
    workspace: Directory,
    path_dependencies: []PathDependency,
    keep_going: bool,
    fn new(name: string, source_dir: string, target_dir: string, workspace: string): Project;
    fn deinit(_: auto);
    fn addFeature(_: auto, feat: string);
    fn addPathDependency(_: auto, name: string, path: string);
    fn makeNormalizeContext(input_file: string): NormalizeContext;
    fn buildManifest(tests: &[]ExpandedTest): BuildManifest;
}

export class TestReport {
    total: usize,
    passed: usize,
    failed: usize,
    wip_created: usize,
    overwritten: usize,
    fn empty(): TestReport;
    fn record(_: auto, outcome: Outcome);
    fn allPassed(): bool;
}

export class CompileResult {
    compile_success: bool,
    run_success: bool,
    stderr: string,
    stdout: string,
    warnings: string,
    fn ok(stdout: string): CompileResult;
    fn compileError(stderr: string): CompileResult;
    fn runtimeError(stdout: string, stderr: string): CompileResult;
}

export fn evaluateTestCase(project: Project, t: ExpandedTest, res: CompileResult, expected_stderr: string?, writer: &mut MessageWriter): Outcome;
export class TargetDiagnostics {
    errors: StrBuf,
    warnings: StrBuf,
    error_count: usize,
    warning_count: usize,
    fn parseForTarget(cargo_json_output: string, target_name: string): TargetDiagnostics;
    fn deinit(_: auto);
}

export class TestCases {
    specs: []TestSpec,
    has_pass: bool,
    has_compile_fail: bool,
    fn new(): TestCases;
    fn deinit(_: auto);
    fn pass(_: auto, path: string);
    fn compileFail(_: auto, path: string);
    fn len(): usize;
    fn isEmpty(): bool;
    fn expand(candidates: &[]string, filter_substr: string): []ExpandedTest;
}

