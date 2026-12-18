// Source: npm/node-gyp@13.1.0 (https://github.com/nodejs/node-gyp, MIT) | Upstream LOC: 3038 -> CP LOC: 2492 (82.0%)
// Pure-CP port of node-gyp@13.1.0 (lib/node-gyp.js + bin/node-gyp.js + all subcommands)

const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";

pub const VERSION: string = "13.1.0";

export {
    LogLevel,
    parseLogLevel,
    logLevelName,
    LogRecord,
    Logger,
    SemverTriple,
    parseSemver,
    semverGte,
    normalizeUrlPath,
    resolveLibUrl,
    ReleaseInfo,
    processRelease,
    findNodeDirectory,
    RegEntry,
    regGetValue,
    regSearchKeys,
    DownloadConfig,
    parsePemCertBlocks,
    sha256Hex,
    shouldBypassProxy,
} from "./log_util.cp";

export {
    MIN_PYTHON_MAJOR,
    MIN_PYTHON_MINOR,
    PythonSource,
    PythonCandidate,
    PythonFindResult,
    PythonCheckFailure,
    isSupportedPythonVersion,
    PythonFinder,
} from "./find_python.cp";

export {
    VsYear,
    VsInstallation,
    majorToVsYear,
    yearToToolset,
    parseMsvsVersionOpt,
    parseWindowsSdkBuild,
    isValidWindowsSdk,
    pickBestWindowsSdk,
    buildMsBuildPath,
    VsRejectReason,
    VisualStudioFinder,
} from "./find_visualstudio.cp";

export {
    GypiValKind,
    GypiEntry,
    GypiConfig,
    parseConfigGypi,
    CreateConfigGypiOpts,
    createConfigGypi,
    ConfigureCommandPlan,
    buildConfigurePlan,
} from "./config_gypi.cp";

export {
    BuildPlan,
    findSolutionFile,
    planBuild,
    isValidTarEntry,
    ShasumEntry,
    parseShasums256,
    lookupShasum,
    verifyShasum,
    InstallPlan,
    planInstall,
    filterInstalledVersions,
    normalizeRemoveVersion,
    cleanTargetDir,
    rebuildSequence,
    logCommandAction,
} from "./commands.cp";

export {
    HostPlatform,
    EnvSnapshot,
    resolveDevDir,
    detectWindowsHostArch,
    normalizeNodeArch,
    GypDefine,
    parseGypDefines,
    formatGypDefines,
    BindingGypTarget,
    parseBindingGypTargets,
    parseVsWhereJson,
    resolveProxyUrl,
    buildUserAgent,
    TarEntryMeta,
    stripPathComponents,
    parseTarOctal,
    indexTarEntries,
    InstallRollbackLedger,
} from "./toolchain_env.cp";

export {
    CliExitCode,
    CliRunResult,
    NpmConfigEnv,
    applyNpmConfigDefaults,
    validateCommandQueue,
    runNodeGypCli,
} from "./cli_runner.cp";

import { Logger, LogLevel } from "./log_util.cp";

/// Supported node-gyp CLI subcommands (`lib/node-gyp.js`).
pub enum GypCommand {
    Build = 0,
    Clean = 1,
    Configure = 2,
    Rebuild = 3,
    Install = 4,
    List = 5,
    Remove = 6,
    Help = 7,
    Version = 8,
    Unknown = 9,
}

/// Command alias resolution (`lib/node-gyp.js` `aliases`).
pub fn resolveCommand(name: string): GypCommand {
    if (eqIgnoreCase(name, "build")) return GypCommand.Build;
    if (eqIgnoreCase(name, "clean")) return GypCommand.Clean;
    if (eqIgnoreCase(name, "configure")) return GypCommand.Configure;
    if (eqIgnoreCase(name, "rebuild")) return GypCommand.Rebuild;
    if (eqIgnoreCase(name, "install")) return GypCommand.Install;
    if (eqIgnoreCase(name, "list") || eqIgnoreCase(name, "ls")) return GypCommand.List;
    if (eqIgnoreCase(name, "remove") || eqIgnoreCase(name, "rm")) return GypCommand.Remove;
    if (eqIgnoreCase(name, "help") || std.mem.eql(u8, name, "-h") || std.mem.eql(u8, name, "--help")) return GypCommand.Help;
    if (std.mem.eql(u8, name, "-v") || std.mem.eql(u8, name, "--version")) return GypCommand.Version;
    return GypCommand.Unknown;
}

pub fn commandName(cmd: GypCommand): string {
    return switch (cmd) {
        GypCommand.Build => "build",
        GypCommand.Clean => "clean",
        GypCommand.Configure => "configure",
        GypCommand.Rebuild => "rebuild",
        GypCommand.Install => "install",
        GypCommand.List => "list",
        GypCommand.Remove => "remove",
        GypCommand.Help => "help",
        GypCommand.Version => "version",
        GypCommand.Unknown => "unknown",
    };
}

/// Parsed CLI options (`Gyp.prototype.parseArgv`).
pub struct GypOpts {
    pub debug: bool = false;
    pub ensure: bool = false;
    pub silent: bool = false;
    pub verbose: bool = false;
    pub silly: bool = false;
    pub help: bool = false;
    pub version: bool = false;
    pub target: string = "";
    pub arch: string = "";
    pub distUrl: string = "";
    pub devdir: string = "";
    pub directory: string = "";
    pub python: string = "";
    pub msvsVersion: string = "";
    pub loglevel: string = "info";
    pub jobs: usize = 0;
}

/// Queued command entry in `Gyp.todo`.
pub struct TodoItem {
    pub command: GypCommand = GypCommand.Unknown;
    pub rawName: string = "";
}

/// Core `Gyp` runner class (`lib/node-gyp.js`).
pub struct Gyp {
    pub version: string;
    pub opts: GypOpts;
    pub logger: Logger;
    pub todo: std.ArrayListUnmanaged(TodoItem);
    pub remainArgs: std.ArrayListUnmanaged(string);

    pub static fn init(): Gyp {
        return Gyp{
            version: VERSION,
            opts: GypOpts{},
            logger: Logger.init(),
            todo: .empty,
            remainArgs: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.logger.deinit(alloc);
        _.todo.deinit(alloc);
        _.remainArgs.deinit(alloc);
    }

    /// Parse command-line argv into `opts`, `todo` commands, and `remainArgs` (`parseArgv`).
    pub fn parseArgv(*_, alloc: std.mem.Allocator, argv: []const string): void! {
        _.todo.clearRetainingCapacity();
        _.remainArgs.clearRetainingCapacity();

        let i: usize = 0;
        let stopOpts = false;
        while (i < argv.len) {
            const arg = argv[i];
            if (!stopOpts && std.mem.eql(u8, arg, "--")) {
                stopOpts = true;
                i += 1;
                continue;
            }
            if (!stopOpts && arg.len > 0 && arg[0] == '-') {
                if (std.mem.eql(u8, arg, "--debug") || std.mem.eql(u8, arg, "-d")) {
                    _.opts.debug = true;
                } else if (std.mem.eql(u8, arg, "--release")) {
                    _.opts.debug = false;
                } else if (std.mem.eql(u8, arg, "--ensure")) {
                    _.opts.ensure = true;
                } else if (std.mem.eql(u8, arg, "--silent")) {
                    _.opts.silent = true;
                    _.opts.loglevel = "silent";
                } else if (std.mem.eql(u8, arg, "--verbose")) {
                    _.opts.verbose = true;
                    _.opts.loglevel = "verbose";
                } else if (std.mem.eql(u8, arg, "--silly")) {
                    _.opts.silly = true;
                    _.opts.loglevel = "silly";
                } else if (std.mem.eql(u8, arg, "-h") || std.mem.eql(u8, arg, "--help")) {
                    _.opts.help = true;
                } else if (std.mem.eql(u8, arg, "-v") || std.mem.eql(u8, arg, "--version")) {
                    _.opts.version = true;
                } else if (val := parseFlagValue(arg, "--target=")) {
                    _.opts.target = val;
                } else if (val := parseFlagValue(arg, "--arch=")) {
                    _.opts.arch = val;
                } else if (val := parseFlagValue(arg, "--dist-url=")) {
                    _.opts.distUrl = val;
                } else if (val := parseFlagValue(arg, "--devdir=")) {
                    _.opts.devdir = val;
                } else if (val := parseFlagValue(arg, "--directory=")) {
                    _.opts.directory = val;
                } else if (val := parseFlagValue(arg, "--python=")) {
                    _.opts.python = val;
                } else if (val := parseFlagValue(arg, "--msvs_version=")) {
                    _.opts.msvsVersion = val;
                } else if (val := parseFlagValue(arg, "--loglevel=")) {
                    _.opts.loglevel = val;
                } else if (val := parseFlagValue(arg, "--jobs=")) {
                    _.opts.jobs = std.fmt.parseInt(usize, val, 10) catch 0;
                } else if (std.mem.eql(u8, arg, "-j") && i + 1 < argv.len) {
                    i += 1;
                    _.opts.jobs = std.fmt.parseInt(usize, argv[i], 10) catch 0;
                } else if (std.mem.eql(u8, arg, "-C") && i + 1 < argv.len) {
                    i += 1;
                    _.opts.directory = argv[i];
                } else {
                    try _.remainArgs.append(alloc, arg);
                }
            } else {
                const cmd = resolveCommand(arg);
                if (cmd != GypCommand.Unknown && cmd != GypCommand.Help && cmd != GypCommand.Version) {
                    try _.todo.append(alloc, TodoItem{ command: cmd, rawName: arg });
                } else {
                    try _.remainArgs.append(alloc, arg);
                }
            }
            i += 1;
        }
        _.logger.setLevel(_.opts.loglevel);
    }

    /// Return standard node-gyp CLI usage text (`Gyp.prototype.usage`).
    pub fn usage(): string {
        return "Usage: node-gyp <command> [options]\n\n" ++
            "  where <command> is one of:\n" ++
            "    - build      Invokes `make`/`msbuild.exe` and builds the native addon\n" ++
            "    - clean      Removes any generated build files and the \"out\" dir\n" ++
            "    - configure  Generates a Makefile for the current module\n" ++
            "    - rebuild    Runs \"clean\", \"configure\" and \"build\" all at once\n" ++
            "    - install    Install node development files for the specified node version.\n" ++
            "    - list       Prints a listing of the currently installed node development files\n" ++
            "    - remove     Removes the node development files for the specified version\n\n" ++
            "node-gyp@13.1.0\n";
    }
}

fn parseFlagValue(arg: string, prefix: string): string? {
    if (std.mem.startsWith(u8, arg, prefix)) {
        return arg[prefix.len..];
    }
    return null;
}

/// Format CLI error diagnostic message (`bin/node-gyp.js` `errorMessage`).
pub fn formatErrorMessage(alloc: std.mem.Allocator, errName: string, detail: string): []u8! {
    return std.fmt.allocPrint(alloc, "gyp ERR! {s} {s}\ngyp ERR! not ok\n", .{ errName, detail });
}

/// Format CLI issue-reporting banner (`bin/node-gyp.js` `issueMessage`).
pub fn formatIssueMessage(alloc: std.mem.Allocator, nodeVersion: string, osName: string): []u8! {
    return std.fmt.allocPrint(
        alloc,
        "gyp ERR! System {s}\ngyp ERR! node -v {s}\ngyp ERR! node-gyp -v v{s}\n",
        .{ osName, nodeVersion, VERSION },
    );
}
