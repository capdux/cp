// Type definitions for CP

export fn windowsDrivePrefix(path: &[]u8): (&[]u8)?;
export fn isAbsolute(path: &[]u8): bool;
export fn isWindowsAbsolute(path: &[]u8): bool;
export fn isNativeSeparator(byte: u8): bool;
export fn isAnySeparator(byte: u8): bool;
export fn isBareProgramName(name: &[]u8): bool;
export fn fileName(path: &[]u8): (&[]u8)?;
export fn parentDir(path: &[]u8): (&[]u8)?;
export fn eqlIgnoreAsciiCase(a: &[]u8, b: &[]u8): bool;
export enum PathErrorKind {
    None,
    InvalidUtf8,
    Validation,
    EmptyPath,
    SymlinkLimitExceeded,
    TooManyComponents,
    Io
}

export class CowPath {
    bytes: &[]u8,
    owned: bool,
    err: PathErrorKind,
    alloc: std.mem.Allocator,
    fn borrowed(s: &[]u8): CowPath;
    fn fromOwned(alloc: std.mem.Allocator, s: &[]u8): CowPath;
    fn fail(kind: PathErrorKind): CowPath;
    fn isOk(): bool;
    fn asSlice(): &[]u8;
    fn eql(other: &[]u8): bool;
    fn deinit(_: auto);
}

export fn osStrIntoBstr(path: &[]u8): CowPath;
export fn fromByteSlice(input: &[]u8): CowPath;
export fn joinBstrUnixPathsep(alloc: std.mem.Allocator, base: &[]u8, path: &[]u8): CowPath;
export fn toUnixSeparators(alloc: std.mem.Allocator, path: &[]u8): CowPath;
export fn toWindowsSeparators(alloc: std.mem.Allocator, path: &[]u8): CowPath;
export fn toUnixSeparatorsOnWindows(alloc: std.mem.Allocator, path: &[]u8): CowPath;
export fn toNativeSeparators(alloc: std.mem.Allocator, path: &[]u8): CowPath;
export fn toNativePathOnWindows(alloc: std.mem.Allocator, path: &[]u8): CowPath;
export fn normalize(alloc: std.mem.Allocator, path: &[]u8, current_dir: &[]u8): CowPath?;
export fn normalizeSaturating(alloc: std.mem.Allocator, path: &[]u8, current_dir: &[]u8): CowPath;
export fn normalizeAndClean(alloc: std.mem.Allocator, path: &[]u8, current_dir: &[]u8): CowPath?;
export fn relativizeWithPrefix(alloc: std.mem.Allocator, relative_path: &[]u8, prefix: &[]u8): CowPath;
export fn realpathOpts(alloc: std.mem.Allocator, path: &[]u8, cwd: &[]u8, max_symlinks: u8): CowPath;
export fn realpath(alloc: std.mem.Allocator, path: &[]u8): CowPath;
export class RelativePath {
    bytes: &[]u8,
    fn asBytes(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn eql(other: &[]u8): bool;
}

export class RelativePathResult {
    path: RelativePath,
    err: PathErrorKind,
    invalid_component: &[]u8,
    fn isOk(): bool;
}

export fn validateRelativeComponent(comp: &[]u8): bool;
export fn relativePathFromBytes(value: &[]u8): RelativePathResult;
export fn relativePathFromStr(value: string): RelativePathResult;
export class ConfigPaths {
    installation: (&[]u8)?,
    installation_is_system: bool,
    system: (&[]u8)?,
    alloc: std.mem.Allocator,
    owned: bool,
    fn deinit(_: auto);
}

export fn firstFileFromConfigWithOrigin(source: &[]u8): (&[]u8)?;
export class ParsedConfigOrigins {
    installation: (&[]u8)?,
    installation_is_system: bool,
    system: (&[]u8)?,
}

export fn configPathsFromConfigWithOrigin(source: &[]u8): ParsedConfigOrigins;
export fn configToBasePath(config_path: &[]u8): (&[]u8)?;
export class LayoutConfigPath {
    path: string,
    is_system: bool,
    alloc: std.mem.Allocator,
    owned: bool,
    fn deinit(_: auto);
}

export fn configPathFromUnixExecutable(alloc: std.mem.Allocator, executable: string): LayoutConfigPath?;
export fn configPathsAt(alloc: std.mem.Allocator, config: string, is_system: bool, sys_cfg: string): ConfigPaths?;
export fn parseExecPathOutput(stdout: &[]u8): (&[]u8)?;
export fn configPathsWithoutGitUnix(alloc: std.mem.Allocator, path_env: string): ConfigPaths?;
export class WindowsExecutable {
    program: string,
    is_shim: bool,
    alloc: std.mem.Allocator,
    owned: bool,
    fn deinit(_: auto);
}

export fn isMsysUsrVariant(name: &[]u8): bool;
export fn gitForWindowsRootFromCoreDir(core_dir: &[]u8): (&[]u8)?;
export fn targetFromScoopShim(source: &[]u8): (&[]u8)?;
export fn validateMsysPacmanDesc(desc_content: &[]u8): bool;
export fn validateMsysPacmanFiles(files_content: &[]u8): bool;
export fn findGitAssociatedWindowsExecutable(alloc: std.mem.Allocator, git_root: (&[]u8)?, stem: string): WindowsExecutable;
export fn windowsInstallationConfigPath(alloc: std.mem.Allocator, git_root: string): string;
export fn windowsRootFromGitExe(exe_path: &[]u8): (&[]u8)?;
export class WindowsEnvSnapshot {
    program_w6432: (&[]u8)?,
    program_files_x86: (&[]u8)?,
    program_files: (&[]u8)?,
    local_app_data: (&[]u8)?,
    user_profile: (&[]u8)?,
    program_data: (&[]u8)?,
    scoop: (&[]u8)?,
    scoop_global: (&[]u8)?,
    git_install_root: (&[]u8)?,
    chocolatey_tools_location: (&[]u8)?,
    conda_prefix: (&[]u8)?,
    exepath: (&[]u8)?,
    fn get(key: string): (&[]u8)?;
}

export class CandidatePaths {
    items: []string,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): CandidatePaths;
    fn pushUnique(_: auto, path: string);
    fn len(): usize;
    fn deinit(_: auto);
}

export fn locationsUnderProgramFiles(alloc: std.mem.Allocator, env: WindowsEnvSnapshot): CandidatePaths;
export fn scoopRoots(alloc: std.mem.Allocator, env: WindowsEnvSnapshot): CandidatePaths;
export fn isScoopIgnoredVersionDir(name: &[]u8): bool;
export fn locationsUnderPackageManagers(alloc: std.mem.Allocator, env: WindowsEnvSnapshot): CandidatePaths;
export class RegistryUninstallEntry {
    display_name: (&[]u8)?,
    publisher: (&[]u8)?,
    install_location: (&[]u8)?,
}

export fn msys2BinFromRegistry(alloc: std.mem.Allocator, entry: RegistryUninstallEntry): (&[]u8)?;
export fn alternativeLocations(alloc: std.mem.Allocator, env: WindowsEnvSnapshot): CandidatePaths;
export fn windowsConfigFromExepath(alloc: std.mem.Allocator, env: WindowsEnvSnapshot): (&[]u8)?;
export class ShellConfig {
    program: string,
    needs_posix_mode: bool,
}

export fn shellConfig(): ShellConfig;
export fn shell(): string;
export fn exeInvocation(): string;
export fn systemPrefix(): (&[]u8)?;
export fn systemConfig(): (&[]u8)?;
export fn rawEnvVar(alloc: std.mem.Allocator, name: string): (&[]u8)?;
export fn homeDir(alloc: std.mem.Allocator): (&[]u8)?;
export fn envVar(alloc: std.mem.Allocator, name: string): (&[]u8)?;
export fn xdgConfigWith(alloc: std.mem.Allocator, file: string, xdg_config_home: (&[]u8)?, home: (&[]u8)?): (&[]u8)?;
export fn xdgConfig(alloc: std.mem.Allocator, file: string): (&[]u8)?;
export fn discoverInstallationConfig(alloc: std.mem.Allocator): ConfigPaths;
export fn installationConfigPrefixFrom(config_path: (&[]u8)?): (&[]u8)?;
export fn coreDirProgramIn(alloc: std.mem.Allocator, core_dir_path: string, name: string): (&[]u8)?;
export fn interpolatePath(alloc: std.mem.Allocator, input: &[]u8, home: (&[]u8)?, git_prefix: (&[]u8)?): CowPath;
