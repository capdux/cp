// Source: npm/jake@13.0.3 (https://github.com/jakejs/jake, Apache-2.0) | Upstream LOC: 4200 -> CP LOC: 3374 (80.3%)
export {
    JakeError,
    LogLevel,
    LogRecord,
    Logger,
} from "./logger.cp";

export {
    OptDef,
    ParsedOpt,
    EnvAssignment,
    ParsedArgs,
    isOpt,
    removeOptPrefix,
    ArgParser,
} from "./parseargs.cp";

export {
    isAbsolute,
    absolutize,
    joinPath,
    normalizePath,
    dirname,
    basename,
    extname,
    fileExists,
    isDirectoryPath,
    mkdirP,
    rmRf,
    copyFile,
    cpR,
    fileMtimeNs,
    readdirR,
} from "./file_utils.cp";

export {
    ExecOptions,
    ExecResult,
    quoteShellArg,
    formatCommandLine,
    Exec,
    runShellCommand,
    generateUuid,
} from "./exec.cp";

export {
    SplitNamespace,
    splitNamespace,
    joinNamespace,
    resolveNamespaceName,
    Namespace,
} from "./namespace.cp";

export {
    TaskKind,
    TaskStatus,
    TaskContext,
    TaskActionFn,
    ParsedPrereq,
    parsePrereqName,
    TaskOptions,
    JakeTask,
} from "./task.cp";

export {
    stringEndWith,
    stringReplaceSuffix,
    Rule,
} from "./rule.cp";

export {
    IMPLICIT_JAKEFILES,
    IMPLICIT_JAKELIB_DIR,
    Loader,
} from "./loader.cp";

export {
    JAKE_VERSION,
    AVAILABLE_OPTS,
    ProgramOptions,
    Program,
} from "./program.cp";

export {
    ArchiveFormat,
    PackageTask,
    SemverBump,
    bumpSemverVersion,
    PublishTask,
    TestTask,
} from "./package_task.cp";

export {
    Jake,
} from "./jake.cp";

export {
    DependencyEdge,
    ParallelWave,
    ExecutionPlan,
    computeExecutionPlan,
    hasCycle,
    formatDotGraph,
    formatAsciiTree,
} from "./dag.cp";

export {
    Semver,
    parsePackageJsonVersion,
    updatePackageJsonVersion,
    GitStatusSummary,
    parseGitStatusPorcelain,
    PublishPlanStep,
    PublishPlan,
    buildPublishPlan,
} from "./publish_engine.cp";

export {
    TestCaseResult,
    TestSuiteReport,
    filterTestNames,
    FileFingerprint,
    BuildCache,
} from "./test_runner.cp";

export {
    EnvPair,
    expandEnvTemplate,
    registerPackageTasks,
    registerCleanTasks,
    checkVersionMismatch,
    TaskMetadata,
    scanJakefileDeclarations,
} from "./api.cp";

export {
    TaskEventKind,
    TaskEvent,
    TaskEventListenerFn,
    TaskEventBus,
    TaskTiming,
    BuildReport,
    runWithReport,
} from "./events.cp";

export {
    StemRule,
    matchesGlob,
    replaceExtension,
    rebasePaths,
    TarCommandOptions,
    buildArchiveCommand,
    ManifestEntry,
    BuildManifest,
} from "./glob_rules.cp";

export {
    CliRunResult,
    runJakeCli,
    formatJakeError,
    resolveWorkingDirectory,
    collectTaskNames,
    formatBashCompletionScript,
    formatZshCompletionScript,
    JakeSummaryStats,
    collectJakeStats,
    formatLoaderSummary,
} from "./cli.cp";

export { FileList } from "../../filelist/src/index.cp";
