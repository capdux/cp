// packages/gix-config/src/source.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/source.rs` and `Source` from `src/types.rs`.

const std = @import("std");
const builtin = @import("builtin");
import { Boolean } from "gix-config-value";
import { systemConfig, envVar, homeDir } from "gix-path";

/// Optional owned byte slice returned by environment lookup callbacks.
pub type OptBytes = ([]u8)?;

/// Function signature for looking up an environment variable by name, returning an owned slice.
pub type EnvVarFn = *const fn (std.mem.Allocator, []const u8) OptBytes;

/// A list of known sources for git configuration in order of ascending precedence.
///
/// Values from earlier sources are overridden by values from later sources.
/// Included files via `include.path` and `includeIf.<condition>.path` inherit their source.
pub enum Source: u8 {
    /// A special configuration file that ships with the git installation.
    GitInstallation = 0,
    /// System-wide configuration path, typically `$(prefix)/etc/gitconfig`.
    System = 1,
    /// Platform-defined user git application configuration (`$XDG_CONFIG_HOME/git/config` or `~/.config/git/config`).
    Git = 2,
    /// User-global configuration, usually `~/.gitconfig` on Unix.
    User = 3,
    /// Repository-local configuration, located in `.git/config`.
    Local = 4,
    /// Worktree-specific configuration in `$GIT_DIR/config.worktree` when `extensions.worktreeConfig` is enabled.
    Worktree = 5,
    /// Values parsed from `GIT_CONFIG_COUNT`, `GIT_CONFIG_KEY_N`, and `GIT_CONFIG_VALUE_N`.
    Env = 6,
    /// Values set from the command-line (`-c key=value`).
    Cli = 7,
    /// Programmatic / internal API configuration values.
    Api = 8,
    /// Specific environment variables that override git configuration (e.g. `HTTP_PROXY` -> `http.proxy`).
    EnvOverride = 9,

    /// Return the category (`SourceKind`) of this source.
    pub fn kind(): SourceKind {
        return switch (_) {
            .GitInstallation => SourceKind.GitInstallation,
            .System => SourceKind.System,
            .Git, .User => SourceKind.Global,
            .Local, .Worktree => SourceKind.Repository,
            .Env, .Cli, .Api, .EnvOverride => SourceKind.Override,
        };
    }

    /// Return the precedence rank (`0..=9`), where higher values override lower values.
    pub fn precedence(): u8 {
        return @intFromEnum(_);
    }

    /// Compare two sources by ascending precedence.
    pub fn cmp(other: Source): i8 {
        const a = @intFromEnum(_);
        const b = @intFromEnum(other);
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }

    /// Return `true` if `self` has higher or equal precedence than `other`.
    pub fn overrides(other: Source): bool {
        return @intFromEnum(_) >= @intFromEnum(other);
    }

    /// Return `true` if this source is backed by a repository file (`Local` or `Worktree`).
    pub fn isRepositoryScoped(): bool {
        return _ == Source.Local || _ == Source.Worktree;
    }

    /// Return `true` if this source is a global/system/installation scope.
    pub fn isGlobalOrSystem(): bool {
        return switch (_) {
            .GitInstallation, .System, .Git, .User => true,
            else => false,
        };
    }

    /// Return a human-readable static string name for this source.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .GitInstallation => "git-installation",
            .System => "system",
            .Git => "git",
            .User => "user",
            .Local => "local",
            .Worktree => "worktree",
            .Env => "env",
            .Cli => "cli",
            .Api => "api",
            .EnvOverride => "env-override",
        };
    }

    /// Returns the location at which a file of this type would be stored, or `null` if
    /// there is no notion of persistent storage for this source.
    ///
    /// Uses `env_lookup` to obtain environment variables so callers can comply with `gix-sec`
    /// permissions or inject deterministic test environments.
    /// Caller owns the returned slice (allocated with `alloc`).
    pub fn storageLocationWithEnv(alloc: std.mem.Allocator, env_lookup: EnvVarFn): ([]u8)? {
        switch (_) {
            .GitInstallation, .System => {
                if (nosys := env_lookup(alloc, "GIT_CONFIG_NOSYSTEM")) {
                    defer { unsafe { alloc.free(nosys); } }
                    const parsed = Boolean.tryFromBytes(nosys);
                    if (parsed.isOk() && parsed.value.isTrue()) {
                        return null;
                    }
                }
                const is_system_scoped = (_ == Source.System) || installationConfigIsSystem();
                if (is_system_scoped) {
                    if (sys_override := env_lookup(alloc, "GIT_CONFIG_SYSTEM")) {
                        return sys_override;
                    }
                }
                if (_ == Source.GitInstallation) {
                    if (inst := defaultInstallationConfigPath()) {
                        return unsafe { alloc.dupe(u8, inst) } catch null;
                    }
                    return null;
                }
                if (sys_cfg := systemConfig()) {
                    return unsafe { alloc.dupe(u8, sys_cfg) } catch null;
                }
                return null;
            },
            .Git => {
                if (global_override := env_lookup(alloc, "GIT_CONFIG_GLOBAL")) {
                    return global_override;
                }
                const xdg_home = env_lookup(alloc, "XDG_CONFIG_HOME");
                defer if (x := xdg_home) unsafe { alloc.free(x); }
                const home = env_lookup(alloc, "HOME");
                defer if (h := home) unsafe { alloc.free(h); }
                if (x := xdg_home) {
                    if (x.len > 0) {
                        const sep: []const u8 = if (x[x.len - 1] == '/') "" else "/";
                        return std.fmt.allocPrint(alloc, "{s}{s}git/config", .{ x, sep }) catch null;
                    }
                }
                if (h := home) {
                    if (h.len > 0) {
                        const sep: []const u8 = if (h[h.len - 1] == '/') "" else "/";
                        return std.fmt.allocPrint(alloc, "{s}{s}.config/git/config", .{ h, sep }) catch null;
                    }
                }
                return null;
            },
            .User => {
                if (global_override := env_lookup(alloc, "GIT_CONFIG_GLOBAL")) {
                    return global_override;
                }
                const home_opt = env_lookup(alloc, "HOME");
                if (h := home_opt) {
                    defer { unsafe { alloc.free(h); } }
                    if (h.len > 0 && h[h.len - 1] == '/') {
                        return std.fmt.allocPrint(alloc, "{s}.gitconfig", .{h}) catch null;
                    }
                    return std.fmt.allocPrint(alloc, "{s}/.gitconfig", .{h}) catch null;
                }
                if (builtin.os.tag == .windows) {
                    if (h := homeDir(alloc)) {
                        defer { unsafe { alloc.free(h); } }
                        if (h.len > 0 && h[h.len - 1] == '/') {
                            return std.fmt.allocPrint(alloc, "{s}.gitconfig", .{h}) catch null;
                        }
                        return std.fmt.allocPrint(alloc, "{s}/.gitconfig", .{h}) catch null;
                    }
                }
                return null;
            },
            .Local => {
                return unsafe { alloc.dupe(u8, "config") } catch null;
            },
            .Worktree => {
                return unsafe { alloc.dupe(u8, "config.worktree") } catch null;
            },
            .Env, .Cli, .Api, .EnvOverride => {
                return null;
            },
        }
    }

    /// Returns the storage location using the current process environment.
    pub fn storageLocation(alloc: std.mem.Allocator): ([]u8)? {
        return _.storageLocationWithEnv(alloc, defaultProcessEnvVar);
    }
}

/// Default process environment variable lookup matching `gix_path::env::var`.
pub fn defaultProcessEnvVar(alloc: std.mem.Allocator, name: []const u8): ([]u8)? {
    if (val := envVar(alloc, name)) {
        return unsafe { alloc.dupe(u8, val) } catch null;
    }
    return null;
}

/// Returns true if the Git installation config is considered system-scoped on this platform.
/// On Unix, installation config is not separate from system config; on Windows it is distinct.
pub fn installationConfigIsSystem(): bool {
    return builtin.os.tag != .windows;
}

/// Returns the default installation config path when available.
fn defaultInstallationConfigPath(): ([]const u8)? {
    if (builtin.os.tag == .windows) {
        return null;
    }
    return null;
}

const SOURCES_GIT_INSTALLATION: [1]Source = [Source.GitInstallation];
const SOURCES_SYSTEM: [1]Source = [Source.System];
const SOURCES_GLOBAL: [2]Source = [Source.Git, Source.User];
const SOURCES_REPOSITORY: [2]Source = [Source.Local, Source.Worktree];
const SOURCES_OVERRIDE: [3]Source = [Source.Env, Source.Cli, Source.Api];

/// The category of a `Source`, in order of ascending precedence.
pub enum SourceKind: u8 {
    /// A special configuration file that ships with the git installation.
    GitInstallation = 0,
    /// A source shared for the entire system.
    System = 1,
    /// Application specific configuration unique for each user of the system.
    Global = 2,
    /// Configuration relevant only to the repository, possibly including the worktree.
    Repository = 3,
    /// Configuration specified after all other configuration was loaded for overrides.
    Override = 4,

    /// Return a list of sources associated with this `SourceKind`, in order of ascending precedence.
    pub fn sources(): []const Source {
        return switch (_) {
            .GitInstallation => &SOURCES_GIT_INSTALLATION,
            .System => &SOURCES_SYSTEM,
            .Global => &SOURCES_GLOBAL,
            .Repository => &SOURCES_REPOSITORY,
            .Override => &SOURCES_OVERRIDE,
        };
    }

    /// Compare two source kinds by ascending precedence.
    pub fn cmp(other: SourceKind): i8 {
        const a = @intFromEnum(_);
        const b = @intFromEnum(other);
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }

    /// Return a human-readable static string name for this source kind.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .GitInstallation => "git-installation",
            .System => "system",
            .Global => "global",
            .Repository => "repository",
            .Override => "override",
        };
    }
}

/// All global/system/installation source kinds in ascending precedence order.
pub const GLOBAL_SOURCE_KINDS: [3]SourceKind = [
    SourceKind.GitInstallation,
    SourceKind.System,
    SourceKind.Global,
];

/// All sources in ascending precedence order.
pub const ALL_SOURCES: [10]Source = [
    Source.GitInstallation,
    Source.System,
    Source.Git,
    Source.User,
    Source.Local,
    Source.Worktree,
    Source.Env,
    Source.Cli,
    Source.Api,
    Source.EnvOverride,
];
