// Type definitions for CP

export fn defaultFlagsSlice(): &[]&[]u8;
export error ChromeLauncherError { ChromePathNotSet, InvalidUserDataDirectory, UnsupportedPlatform, ChromeNotInstalled, DebuggerNotReady, PortStrictNotFound, SpawnFailed, OutOfMemory }

export class LauncherErrorInfo {
    code: &[]u8,
    message: &[]u8,
}

export fn errorInfo(err_val: ChromeLauncherError): LauncherErrorInfo;
export enum Platform {
    darwin,
    linux,
    win32,
    wsl,
    other
}

export fn isWslEnvironment(): bool;
export fn getPlatform(): Platform;
export fn platformName(p: Platform): &[]u8;
export fn isSupportedPlatform(p: Platform): bool;
export fn isWin32DrivePath(dir: &[]u8): bool;
export fn toWinDirFormat(allocator: std.mem.Allocator, dir: &[]u8): ![]u8;
export fn toWin32Path(allocator: std.mem.Allocator, dir: &[]u8): ![]u8;
export fn toWSLPath(allocator: std.mem.Allocator, dir: &[]u8, fallback: &[]u8): ![]u8;
export fn getLocalAppDataPath(allocator: std.mem.Allocator, path_env: &[]u8): ![]u8;
export fn getWSLLocalAppDataPath(allocator: std.mem.Allocator, path_env: &[]u8): ![]u8;
export fn makeUnixTmpDir(allocator: std.mem.Allocator): ![]u8;
export fn makeWin32TmpDir(allocator: std.mem.Allocator): ![]u8;
export fn makeTmpDir(allocator: std.mem.Allocator): ![]u8;
export enum MatchKind {
    exact,
    prefix,
    suffix,
    contains
}

export class PriorityRule {
    pattern: &[]u8,
    kind: MatchKind,
    weight: i32,
}

export class WeightedPath {
    path: &[]u8,
    weight: i32,
}

export fn matchesRule(candidate: &[]u8, rule: PriorityRule): bool;
export fn canAccess(file_path: (&[]u8)?): bool;
export fn resolveChromePath(): (&[]u8)?;
export fn uniqPaths(allocator: std.mem.Allocator, paths: &[]&[]u8): ![]&[]u8;
export fn sortInstallations(allocator: std.mem.Allocator, installations: &[]&[]u8, priorities: &[]PriorityRule): ![]&[]u8;
export fn parseDesktopExecLine(line: &[]u8): (&[]u8)?;
export fn darwinFast(): (&[]u8)?;
export fn darwin(allocator: std.mem.Allocator): ![]&[]u8;
export fn linux(allocator: std.mem.Allocator): ![]&[]u8;
export fn win32(allocator: std.mem.Allocator): ![]&[]u8;
export fn wsl(allocator: std.mem.Allocator): ![]&[]u8;
export fn findInstallationsForPlatform(allocator: std.mem.Allocator, plat: Platform): ![]&[]u8;
export enum UserDataDirOption {
    auto_temp,
    default_profile,
    custom_path
}

export class LaunchOptions {
    starting_url: &[]u8,
    chrome_flags: &[]&[]u8,
    prefs_json: (&[]u8)?,
    port: u16,
    port_strict_mode: bool,
    handle_sigint: bool,
    chrome_path: (&[]u8)?,
    user_data_dir_mode: UserDataDirOption,
    user_data_dir: (&[]u8)?,
    ignore_default_flags: bool,
    connection_poll_interval_ms: u32,
    max_connection_retries: u32,
    platform_override: Platform?,
}

export class LaunchedChrome {
    pid: i64,
    port: u16,
    user_data_dir: (&[]u8)?,
}

export class Launcher {
    opts: LaunchOptions,
    port: u16,
    pid: i64,
    chrome_path: (&[]u8)?,
    user_data_dir: (&[]u8)?,
    owns_tmp_dir: bool,
    use_default_profile: bool,
    use_remote_debugging_pipe: bool,
    tmp_dir_and_pid_file_ready: bool,
    pid_file: ([]u8)?,
    err_log_path: ([]u8)?,
    out_log_path: ([]u8)?,
    fn init(opts: LaunchOptions): !Launcher;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn defaultFlags(): &[]&[]u8;
    fn getFirstInstallation(allocator: std.mem.Allocator): !(&[]u8)?;
    fn getInstallations(allocator: std.mem.Allocator): ![]&[]u8;
    fn effectivePlatform(): Platform;
    fn buildFlags(allocator: std.mem.Allocator): ![][]u8;
    fn prepare(_: auto, allocator: std.mem.Allocator): !void;
    fn setBrowserPrefs(_: auto, allocator: std.mem.Allocator): !void;
    fn debuggingPortFromStderr(stderr: &[]u8): u16?;
    fn readChromeStderr(allocator: std.mem.Allocator): ![]u8;
    fn isDebuggerReady(): bool;
    fn destroyTmp(_: auto, allocator: std.mem.Allocator);
}

export fn getChromePath(allocator: std.mem.Allocator): !&[]u8;
