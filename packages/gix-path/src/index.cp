// Source: crates.io/gix-path@0.14.2 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 2086 -> CP LOC: 1679 (80.5%)
// Gitoxide git-compatible path conversion, normalization, realpath, relative_path, and env discovery utilities.

export {
    windowsDrivePrefix,
    isAbsolute,
    isWindowsAbsolute,
    isNativeSeparator,
    isAnySeparator,
    isBareProgramName,
    fileName,
    parentDir,
    eqlIgnoreAsciiCase,
} from "./util.cp";

export {
    PathErrorKind,
    CowPath,
    osStrIntoBstr,
    fromByteSlice,
    joinBstrUnixPathsep,
    toUnixSeparators,
    toWindowsSeparators,
    toUnixSeparatorsOnWindows,
    toNativeSeparators,
    toNativePathOnWindows,
    normalize,
    normalizeSaturating,
    normalizeAndClean,
    relativizeWithPrefix,
} from "./convert.cp";

export {
    MAX_SYMLINKS,
    MAX_SYMLINK_CHECKS,
    realpathOpts,
    realpath,
} from "./realpath.cp";

export {
    RelativePath,
    RelativePathResult,
    validateRelativeComponent,
    relativePathFromBytes,
    relativePathFromStr,
} from "./relative_path.cp";

export {
    UNIX_EXE_NAME,
    UNIX_NULL_DEVICE,
    UNIX_SYSTEM_CONFIG,
    UNIX_SYSTEM_PREFIX,
    UNIX_SHELL_PROGRAM,
    ConfigPaths,
    firstFileFromConfigWithOrigin,
    ParsedConfigOrigins,
    configPathsFromConfigWithOrigin,
    configToBasePath,
    LayoutConfigPath,
    configPathFromUnixExecutable,
    configPathsAt,
    parseExecPathOutput,
    configPathsWithoutGitUnix,
} from "./env_git.cp";

export {
    MSYS_USR_VARIANTS,
    BIN_DIR_FRAGMENTS,
    WindowsExecutable,
    isMsysUsrVariant,
    gitForWindowsRootFromCoreDir,
    targetFromScoopShim,
    validateMsysPacmanDesc,
    validateMsysPacmanFiles,
    findGitAssociatedWindowsExecutable,
    windowsInstallationConfigPath,
    windowsRootFromGitExe,
} from "./env_windows.cp";

export {
    WINDOWS_EXE_NAME,
    WINDOWS_NULL_DEVICE,
    WindowsEnvSnapshot,
    CandidatePaths,
    locationsUnderProgramFiles,
    scoopRoots,
    isScoopIgnoredVersionDir,
    locationsUnderPackageManagers,
    RegistryUninstallEntry,
    msys2BinFromRegistry,
    alternativeLocations,
    windowsConfigFromExepath,
} from "./env_windows_discovery.cp";

export {
    ShellConfig,
    shellConfig,
    shell,
    exeInvocation,
    systemPrefix,
    systemConfig,
    rawEnvVar,
    homeDir,
    envVar,
    xdgConfigWith,
    xdgConfig,
    discoverInstallationConfig,
    installationConfigPrefixFrom,
    coreDirProgramIn,
    interpolatePath,
} from "./env.cp";
