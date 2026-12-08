// npm configuration definitions, defaults, .npmrc parser/serializer, CLI flag parser, and auth/registry resolution.
// Ported from npm@12.2.3 (@npmcli/config, lib/commands/config.js, lib/utils/auth.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    LogLevel,
    DEFAULT_REGISTRY,
    DEFAULT_TAG,
    DEFAULT_ACCESS,
    trimAscii,
    eqlIgnoreCase,
    parseBoolSimple,
    parseI32Simple,
    parseU64Simple,
    parseLogLevel,
} from "./types.cp";

pub const MAX_CONFIG_ENTRIES: usize = 160;
pub const MAX_PARSED_FLAGS: usize = 64;
pub const MAX_POSITIONAL_ARGS: usize = 48;

pub enum ConfigValueType {
    string_type,
    bool_type,
    number_type,
    path_type,
    url_type,
    list_type,
}

pub enum ConfigLocation {
    default_loc,
    builtin_loc,
    global_loc,
    user_loc,
    project_loc,
    env_loc,
    cli_loc,
}

pub fn configLocationName(loc: ConfigLocation): []const u8 {
    return switch (loc) {
        .default_loc => "default",
        .builtin_loc => "builtin",
        .global_loc => "global",
        .user_loc => "user",
        .project_loc => "project",
        .env_loc => "env",
        .cli_loc => "cli",
    };
}

pub fn configLocationPriority(loc: ConfigLocation): u8 {
    return switch (loc) {
        .default_loc => 0,
        .builtin_loc => 1,
        .global_loc => 2,
        .user_loc => 3,
        .project_loc => 4,
        .env_loc => 5,
        .cli_loc => 6,
    };
}

pub struct ConfigDef {
    pub key: []const u8,
    pub default_val: []const u8,
    pub val_type: ConfigValueType,
    pub shorthand: u8,
    pub sensitive: bool,
    pub description: []const u8,
}

/// Canonical npm@12.2.3 configuration definitions (subset covering all major CLI/registry/arborist/lifecycle keys).
pub const DEFAULT_CONFIG_DEFS: [92]ConfigDef = .{
    .{ .key = "access", .default_val = "public", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Package access level (public or restricted)" },
    .{ .key = "all", .default_val = "false", .val_type = .bool_type, .shorthand = 'a', .sensitive = false, .description = "Show all outdated or installed packages" },
    .{ .key = "allow-git", .default_val = "all", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Allow git dependencies (all, root, none)" },
    .{ .key = "allow-same-version", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Allow npm version to set the same version" },
    .{ .key = "allow-scripts", .default_val = "all", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Lifecycle script execution policy (all, none, strict)" },
    .{ .key = "audit", .default_val = "true", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Submit audit reports to registry" },
    .{ .key = "audit-level", .default_val = "low", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Minimum vulnerability level for non-zero audit exit" },
    .{ .key = "auth-type", .default_val = "web", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Authentication strategy (web, legacy)" },
    .{ .key = "before", .default_val = "", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Only consider versions published before ISO date" },
    .{ .key = "bin-links", .default_val = "true", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Create symlinks for package executables" },
    .{ .key = "browser", .default_val = "true", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Browser used by npm docs/bugs/repo" },
    .{ .key = "ca", .default_val = "", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Certificate Authority signing certificate" },
    .{ .key = "cache", .default_val = "~/.npm", .val_type = .path_type, .shorthand = 'C', .sensitive = false, .description = "Location of npm cache directory" },
    .{ .key = "cafile", .default_val = "", .val_type = .path_type, .shorthand = 0, .sensitive = false, .description = "Path to file containing CA certificates" },
    .{ .key = "call", .default_val = "", .val_type = .string_type, .shorthand = 'c', .sensitive = false, .description = "Optional shell command for npm exec" },
    .{ .key = "cidr", .default_val = "", .val_type = .list_type, .shorthand = 0, .sensitive = false, .description = "CIDR allowlist for token creation" },
    .{ .key = "color", .default_val = "true", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Enable or disable ANSI color output" },
    .{ .key = "commit-hooks", .default_val = "true", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Run git commit hooks during npm version" },
    .{ .key = "cpu", .default_val = "", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Override target CPU architecture for optional deps" },
    .{ .key = "depth", .default_val = "", .val_type = .number_type, .shorthand = 0, .sensitive = false, .description = "Depth to go when recursing directories for npm ls" },
    .{ .key = "description", .default_val = "true", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Show description in npm search" },
    .{ .key = "diff", .default_val = "", .val_type = .list_type, .shorthand = 0, .sensitive = false, .description = "Arguments to compare in npm diff" },
    .{ .key = "diff-ignore-all-space", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Ignore whitespace when comparing lines in npm diff" },
    .{ .key = "diff-name-only", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Print only filenames in npm diff" },
    .{ .key = "diff-unified", .default_val = "3", .val_type = .number_type, .shorthand = 0, .sensitive = false, .description = "Number of context lines in npm diff" },
    .{ .key = "dry-run", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Report what would have been done without making changes" },
    .{ .key = "editor", .default_val = "vi", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Command to run for npm edit and npm config edit" },
    .{ .key = "engine-strict", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Refuse to install packages with incompatible engines" },
    .{ .key = "fetch-retries", .default_val = "2", .val_type = .number_type, .shorthand = 0, .sensitive = false, .description = "Number of retries for registry HTTP requests" },
    .{ .key = "fetch-retry-factor", .default_val = "10", .val_type = .number_type, .shorthand = 0, .sensitive = false, .description = "Exponential backoff factor for retries" },
    .{ .key = "fetch-retry-maxtimeout", .default_val = "60000", .val_type = .number_type, .shorthand = 0, .sensitive = false, .description = "Maximum retry timeout in milliseconds" },
    .{ .key = "fetch-retry-mintimeout", .default_val = "10000", .val_type = .number_type, .shorthand = 0, .sensitive = false, .description = "Minimum retry timeout in milliseconds" },
    .{ .key = "fetch-timeout", .default_val = "300000", .val_type = .number_type, .shorthand = 0, .sensitive = false, .description = "Maximum time to wait for a registry request" },
    .{ .key = "force", .default_val = "false", .val_type = .bool_type, .shorthand = 'f', .sensitive = false, .description = "Remove various protections against unfortunate side effects" },
    .{ .key = "foreground-scripts", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Run lifecycle scripts in the foreground" },
    .{ .key = "format-package-lock", .default_val = "true", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Format package-lock.json as a human-readable file" },
    .{ .key = "fund", .default_val = "true", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Display funding message at the end of npm install" },
    .{ .key = "git", .default_val = "git", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Command to use for git commands" },
    .{ .key = "git-tag-version", .default_val = "true", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Tag commit when using npm version" },
    .{ .key = "global", .default_val = "false", .val_type = .bool_type, .shorthand = 'g', .sensitive = false, .description = "Operate in global mode" },
    .{ .key = "globalconfig", .default_val = "/usr/local/etc/npmrc", .val_type = .path_type, .shorthand = 0, .sensitive = false, .description = "Config file to read for global config options" },
    .{ .key = "heading", .default_val = "npm", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "String that starts all log lines" },
    .{ .key = "https-proxy", .default_val = "", .val_type = .url_type, .shorthand = 0, .sensitive = false, .description = "Proxy to use for outgoing HTTPS requests" },
    .{ .key = "if-present", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Do not exit with error if run-script is missing" },
    .{ .key = "ignore-scripts", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Do not run scripts specified in package.json" },
    .{ .key = "include", .default_val = "", .val_type = .list_type, .shorthand = 0, .sensitive = false, .description = "Dependency types to include (prod, dev, optional, peer)" },
    .{ .key = "include-staged", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Allow installing staged packages" },
    .{ .key = "include-workspace-root", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Include workspace root when running workspace commands" },
    .{ .key = "init-author-email", .default_val = "", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Default author email for npm init" },
    .{ .key = "init-author-name", .default_val = "", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Default author name for npm init" },
    .{ .key = "init-license", .default_val = "ISC", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Default license for npm init" },
    .{ .key = "init-type", .default_val = "commonjs", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Default module type for npm init" },
    .{ .key = "init-version", .default_val = "1.0.0", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Default version for npm init" },
    .{ .key = "install-links", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Pack and install file: protocol deps as regular packages" },
    .{ .key = "install-strategy", .default_val = "hoisted", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Node modules layout strategy (hoisted, nested, shallow, linked)" },
    .{ .key = "json", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Output JSON data" },
    .{ .key = "legacy-peer-deps", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Ignore peerDependencies during installation" },
    .{ .key = "link", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Link package into global prefix" },
    .{ .key = "location", .default_val = "user", .val_type = .string_type, .shorthand = 'L', .sensitive = false, .description = "Config file location (global, user, project)" },
    .{ .key = "lockfile-version", .default_val = "3", .val_type = .number_type, .shorthand = 0, .sensitive = false, .description = "Lockfile version to write (1, 2, or 3)" },
    .{ .key = "loglevel", .default_val = "notice", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Logging verbosity (silent, error, warn, notice, http, info, verbose, silly)" },
    .{ .key = "long", .default_val = "false", .val_type = .bool_type, .shorthand = 'l', .sensitive = false, .description = "Show extended information in ls, search, and help-search" },
    .{ .key = "maxsockets", .default_val = "15", .val_type = .number_type, .shorthand = 0, .sensitive = false, .description = "Maximum number of concurrent network connections" },
    .{ .key = "message", .default_val = "%s", .val_type = .string_type, .shorthand = 'm', .sensitive = false, .description = "Commit message for npm version" },
    .{ .key = "min-release-age", .default_val = "", .val_type = .number_type, .shorthand = 0, .sensitive = false, .description = "Minimum age in days for registry package versions" },
    .{ .key = "offline", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Force offline mode: no network requests will be made" },
    .{ .key = "omit", .default_val = "", .val_type = .list_type, .shorthand = 0, .sensitive = false, .description = "Dependency types to omit (dev, optional, peer)" },
    .{ .key = "os", .default_val = "", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Override target OS for optional deps" },
    .{ .key = "otp", .default_val = "", .val_type = .string_type, .shorthand = 0, .sensitive = true, .description = "One-time password from two-factor authenticator" },
    .{ .key = "pack-destination", .default_val = ".", .val_type = .path_type, .shorthand = 0, .sensitive = false, .description = "Directory in which npm pack saves tarballs" },
    .{ .key = "package", .default_val = "", .val_type = .list_type, .shorthand = 'p', .sensitive = false, .description = "Package(s) to install for npm exec" },
    .{ .key = "package-lock", .default_val = "true", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Read and write package-lock.json" },
    .{ .key = "package-lock-only", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Only update package-lock.json without modifying node_modules" },
    .{ .key = "parseable", .default_val = "false", .val_type = .bool_type, .shorthand = 'p', .sensitive = false, .description = "Output parseable results from commands" },
    .{ .key = "prefer-dedupe", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Prefer to deduplicate packages over newest versions" },
    .{ .key = "prefer-offline", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Use cached data whenever available" },
    .{ .key = "prefix", .default_val = "", .val_type = .path_type, .shorthand = 'C', .sensitive = false, .description = "Root directory for global installations" },
    .{ .key = "provenance", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Generate provenance statements when publishing" },
    .{ .key = "proxy", .default_val = "", .val_type = .url_type, .shorthand = 0, .sensitive = false, .description = "Proxy to use for outgoing HTTP requests" },
    .{ .key = "registry", .default_val = DEFAULT_REGISTRY, .val_type = .url_type, .shorthand = 0, .sensitive = false, .description = "Base URL of the npm registry" },
    .{ .key = "save", .default_val = "true", .val_type = .bool_type, .shorthand = 'S', .sensitive = false, .description = "Save installed packages to package.json" },
    .{ .key = "save-bundle", .default_val = "false", .val_type = .bool_type, .shorthand = 'B', .sensitive = false, .description = "Save installed packages to bundleDependencies" },
    .{ .key = "save-dev", .default_val = "false", .val_type = .bool_type, .shorthand = 'D', .sensitive = false, .description = "Save installed packages to devDependencies" },
    .{ .key = "save-exact", .default_val = "false", .val_type = .bool_type, .shorthand = 'E', .sensitive = false, .description = "Save exact versions rather than semver range" },
    .{ .key = "save-optional", .default_val = "false", .val_type = .bool_type, .shorthand = 'O', .sensitive = false, .description = "Save installed packages to optionalDependencies" },
    .{ .key = "save-peer", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Save installed packages to peerDependencies" },
    .{ .key = "save-prefix", .default_val = "^", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Semver prefix used when saving dependencies" },
    .{ .key = "sbom-format", .default_val = "cyclonedx", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "SBOM format (cyclonedx or spdx)" },
    .{ .key = "sbom-type", .default_val = "library", .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "SBOM package type (library, application, framework)" },
    .{ .key = "strict-peer-deps", .default_val = "false", .val_type = .bool_type, .shorthand = 0, .sensitive = false, .description = "Fail on peerDependency conflicts instead of auto-resolving" },
    .{ .key = "tag", .default_val = DEFAULT_TAG, .val_type = .string_type, .shorthand = 0, .sensitive = false, .description = "Default dist-tag for publish and install" },
    .{ .key = "workspace", .default_val = "", .val_type = .list_type, .shorthand = 'w', .sensitive = false, .description = "Enable running a command in the context of configured workspaces" },
};

pub fn findConfigDef(key: []const u8): ConfigDef? {
    let i: usize = 0;
    while (i < DEFAULT_CONFIG_DEFS.len) {
        if (std.mem.eql(u8, DEFAULT_CONFIG_DEFS[i].key, key)) return DEFAULT_CONFIG_DEFS[i];
        i += 1;
    }
    return null;
}

pub fn lookupShorthand(ch: u8): ([]const u8)? {
    if (ch == 'v') return "version";
    if (ch == 'h' or ch == '?') return "help";
    if (ch == 's') return "loglevel";
    if (ch == 'd') return "loglevel";
    if (ch == 'q') return "loglevel";
    if (ch == 'y') return "yes";
    if (ch == 'n') return "yes";
    let i: usize = 0;
    while (i < DEFAULT_CONFIG_DEFS.len) {
        if (DEFAULT_CONFIG_DEFS[i].shorthand == ch) return DEFAULT_CONFIG_DEFS[i].key;
        i += 1;
    }
    return null;
}

pub fn isSensitiveConfigKey(key: []const u8): bool {
    if (std.mem.indexOf(u8, key, "_auth") != null) return true;
    if (std.mem.indexOf(u8, key, "_password") != null) return true;
    if (std.mem.indexOf(u8, key, "token") != null) return true;
    if (std.mem.eql(u8, key, "otp") or std.mem.eql(u8, key, "key") or std.mem.eql(u8, key, "cert")) return true;
    if (def := findConfigDef(key)) return def.sensitive;
    return false;
}

// ============================================================================
// NpmConfig Store
// ============================================================================

pub struct ConfigEntry {
    pub key: MedStr = MedStr{},
    pub value: LongStr = LongStr{},
    pub location: ConfigLocation = .default_loc,
}

pub struct NpmConfig {
    pub entries: [MAX_CONFIG_ENTRIES]ConfigEntry = std.mem.zeroes([MAX_CONFIG_ENTRIES]ConfigEntry),
    pub count: usize = 0,

    pub static fn init(): NpmConfig {
        let cfg = NpmConfig{};
        // Populate essential defaults
        * = cfg.setWithLocation("registry", DEFAULT_REGISTRY, .default_loc);
        * = cfg.setWithLocation("tag", DEFAULT_TAG, .default_loc);
        * = cfg.setWithLocation("access", DEFAULT_ACCESS, .default_loc);
        * = cfg.setWithLocation("loglevel", "notice", .default_loc);
        * = cfg.setWithLocation("audit", "true", .default_loc);
        * = cfg.setWithLocation("audit-level", "low", .default_loc);
        * = cfg.setWithLocation("fund", "true", .default_loc);
        * = cfg.setWithLocation("save", "true", .default_loc);
        * = cfg.setWithLocation("save-prefix", "^", .default_loc);
        * = cfg.setWithLocation("package-lock", "true", .default_loc);
        * = cfg.setWithLocation("lockfile-version", "3", .default_loc);
        * = cfg.setWithLocation("install-strategy", "hoisted", .default_loc);
        * = cfg.setWithLocation("allow-scripts", "all", .default_loc);
        * = cfg.setWithLocation("init-license", "ISC", .default_loc);
        * = cfg.setWithLocation("init-version", "1.0.0", .default_loc);
        * = cfg.setWithLocation("maxsockets", "15", .default_loc);
        * = cfg.setWithLocation("fetch-retries", "2", .default_loc);
        * = cfg.setWithLocation("sbom-format", "cyclonedx", .default_loc);
        * = cfg.setWithLocation("sbom-type", "library", .default_loc);
        return cfg;
    }

    pub fn setWithLocation(*_, key: []const u8, val: []const u8, loc: ConfigLocation): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].key.eql(key)) {
                if (configLocationPriority(loc) >= configLocationPriority(_.entries[i].location)) {
                    _.entries[i].value.set(val);
                    _.entries[i].location = loc;
                }
                return true;
            }
            i += 1;
        }
        if (_.count >= MAX_CONFIG_ENTRIES) return false;
        let e = ConfigEntry{};
        e.key.set(key);
        e.value.set(val);
        e.location = loc;
        _.entries[_.count] = e;
        _.count += 1;
        return true;
    }

    pub fn set(*_, key: []const u8, val: []const u8): bool {
        return _.setWithLocation(key, val, .user_loc);
    }

    pub fn delete(*_, key: []const u8): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].key.eql(key)) {
                let j = i;
                while (j + 1 < _.count) {
                    _.entries[j] = _.entries[j + 1];
                    j += 1;
                }
                _.count -= 1;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn get(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].key.eql(key)) return _.entries[i].value.slice();
            i += 1;
        }
        if (def := findConfigDef(key)) return def.default_val;
        return null;
    }

    pub fn getOrDefault(key: []const u8, fallback: []const u8): []const u8 {
        return _.get(key) orelse fallback;
    }

    pub fn getBool(key: []const u8): bool {
        const v = _.get(key) orelse return false;
        return parseBoolSimple(v, false);
    }

    pub fn getInt(key: []const u8, fallback: i32): i32 {
        const v = _.get(key) orelse return fallback;
        return parseI32Simple(v, fallback);
    }

    pub fn getU64(key: []const u8, fallback: u64): u64 {
        const v = _.get(key) orelse return fallback;
        return parseU64Simple(v, fallback);
    }

    pub fn getLogLevel(): LogLevel {
        return parseLogLevel(_.getOrDefault("loglevel", "notice"));
    }

    /// Resolves registry URL for a given scope (e.g. "@myorg" -> checks "@myorg:registry", else default "registry").
    pub fn getRegistryForScope(scope: []const u8): []const u8 {
        if (scope.len > 0) {
            let scoped_key = MedStr{};
            if (scope[0] != '@') scoped_key.appendByte('@');
            scoped_key.append(scope);
            scoped_key.append(":registry");
            if (reg := _.get(scoped_key.slice())) {
                if (reg.len > 0) return reg;
            }
        }
        return _.getOrDefault("registry", DEFAULT_REGISTRY);
    }

    /// Looks up `_authToken` for a registry URL (e.g. `//registry.npmjs.org/:_authToken`).
    pub fn getAuthTokenForRegistry(registry_url: []const u8): ([]const u8)? {
        let key = MedStr{};
        let stripped = registry_url;
        if (std.mem.startsWith(u8, stripped, "https:")) {
            stripped = stripped[6..];
        } else if (std.mem.startsWith(u8, stripped, "http:")) {
            stripped = stripped[5..];
        }
        key.append(stripped);
        if (!std.mem.endsWith(u8, key.slice(), "/")) key.appendByte('/');
        key.append(":_authToken");
        if (tok := _.get(key.slice())) {
            if (tok.len > 0) return tok;
        }
        // Try without trailing slash
        let key2 = MedStr{};
        key2.append(std.mem.trimEnd(u8, stripped, "/"));
        key2.append(":_authToken");
        if (tok2 := _.get(key2.slice())) {
            if (tok2.len > 0) return tok2;
        }
        if (global_tok := _.get("_authToken")) {
            if (global_tok.len > 0) return global_tok;
        }
        return null;
    }
}

// ============================================================================
// .npmrc INI Parser & Serializer
// ============================================================================

/// Parses `.npmrc` INI text into `NpmConfig` at the given `ConfigLocation`.
/// Handles `#` and `;` comments, quoted values, and `key = value` pairs.
pub fn parseNpmrc(content: []const u8, loc: ConfigLocation, cfg: *NpmConfig): usize {
    let loaded: usize = 0;
    let start: usize = 0;
    while (start < content.len) {
        let end = start;
        while (end < content.len and content[end] != '\n') {
            end += 1;
        }
        const line = trimAscii(content[start..end]);
        if (line.len > 0 and line[0] != '#' and line[0] != ';' and line[0] != '[') {
            if (eq := std.mem.indexOfScalar(u8, line, '=')) {
                const key = trimAscii(line[0..eq]);
                let val = trimAscii(line[eq + 1 ..]);
                if (val.len >= 2 and ((val[0] == '"' and val[val.len - 1] == '"') or
                    (val[0] == '\'' and val[val.len - 1] == '\'')))
                {
                    val = val[1 .. val.len - 1];
                }
                if (key.len > 0) {
                    if (cfg.setWithLocation(key, val, loc)) {
                        loaded += 1;
                    }
                }
            }
        }
        start = if (end < content.len) end + 1 else content.len;
    }
    return loaded;
}

/// Serializes `NpmConfig` entries (with sensitive values redacted unless `show_secrets` is true).
pub fn serializeNpmrc(cfg: NpmConfig, show_secrets: bool, out: *HugeStr) {
    out.clear();
    let i: usize = 0;
    while (i < cfg.count) {
        const e = cfg.entries[i];
        out.append(e.key.slice());
        out.append("=");
        if (!show_secrets and isSensitiveConfigKey(e.key.slice())) {
            out.append("(protected)");
        } else {
            out.append(e.value.slice());
        }
        out.appendByte('\n');
        i += 1;
    }
}

/// Parses an environment variable `npm_config_<key>=<val>` into `NpmConfig`.
pub fn applyNpmConfigEnv(env_name: []const u8, env_val: []const u8, cfg: *NpmConfig): bool {
    const prefix = "npm_config_";
    if (env_name.len <= prefix.len) return false;
    let i: usize = 0;
    while (i < prefix.len) {
        const a = if (env_name[i] >= 'A' and env_name[i] <= 'Z') env_name[i] + 32 else env_name[i];
        if (a != prefix[i]) return false;
        i += 1;
    }
    let key = MedStr{};
    let k = prefix.len;
    while (k < env_name.len) {
        const c = env_name[k];
        if (c == '_') {
            key.appendByte('-');
        } else if (c >= 'A' and c <= 'Z') {
            key.appendByte(c + 32);
        } else {
            key.appendByte(c);
        }
        k += 1;
    }
    return cfg.setWithLocation(key.slice(), env_val, .env_loc);
}

// ============================================================================
// CLI Flag Parser (argv -> config flags + positional args)
// ============================================================================

pub struct ParsedCliArgs {
    pub positionals: [MAX_POSITIONAL_ARGS]MedStr = std.mem.zeroes([MAX_POSITIONAL_ARGS]MedStr),
    pub positional_count: usize = 0,
    pub extra_args: [MAX_POSITIONAL_ARGS]MedStr = std.mem.zeroes([MAX_POSITIONAL_ARGS]MedStr),
    pub extra_count: usize = 0,
    pub workspaces: [16]SmallStr = std.mem.zeroes([16]SmallStr),
    pub workspace_count: usize = 0,
    pub omits: [8]TinyStr = std.mem.zeroes([8]TinyStr),
    pub omit_count: usize = 0,
    pub flag_count: usize = 0,
}

/// Parses CLI arguments into positional tokens, `--` passthrough args, and `NpmConfig` overrides.
pub fn parseCliFlags(argv: []const []const u8, cfg: *NpmConfig): ParsedCliArgs {
    let parsed = ParsedCliArgs{};
    let after_double_dash = false;
    let i: usize = 0;
    while (i < argv.len) {
        const arg = argv[i];
        if (after_double_dash) {
            if (parsed.extra_count < MAX_POSITIONAL_ARGS) {
                parsed.extra_args[parsed.extra_count] = MedStr.from(arg);
                parsed.extra_count += 1;
            }
            i += 1;
            continue;
        }
        if (std.mem.eql(u8, arg, "--")) {
            after_double_dash = true;
            i += 1;
            continue;
        }
        if (std.mem.startsWith(u8, arg, "--") and arg.len > 2) {
            const body = arg[2..];
            if (eq := std.mem.indexOfScalar(u8, body, '=')) {
                const k = body[0..eq];
                const v = body[eq + 1 ..];
                applyFlagPair(k, v, cfg, &parsed);
            } else if (std.mem.startsWith(u8, body, "no-") and body.len > 3) {
                const k = body[3..];
                * = cfg.setWithLocation(k, "false", .cli_loc);
                parsed.flag_count += 1;
            } else {
                const def = findConfigDef(body);
                const is_bool = if (d := def) (d.val_type == .bool_type) else false;
                if (!is_bool and i + 1 < argv.len and !std.mem.startsWith(u8, argv[i + 1], "-")) {
                    i += 1;
                    applyFlagPair(body, argv[i], cfg, &parsed);
                } else {
                    * = cfg.setWithLocation(body, "true", .cli_loc);
                    parsed.flag_count += 1;
                }
            }
            i += 1;
            continue;
        }
        if (arg.len >= 2 and arg[0] == '-' and arg[1] != '-') {
            let j: usize = 1;
            while (j < arg.len) {
                const ch = arg[j];
                if (ch == 's') {
                    * = cfg.setWithLocation("loglevel", "silent", .cli_loc);
                } else if (ch == 'q') {
                    * = cfg.setWithLocation("loglevel", "warn", .cli_loc);
                } else if (ch == 'd') {
                    * = cfg.setWithLocation("loglevel", "info", .cli_loc);
                } else if (ch == 'w') {
                    if (j + 1 == arg.len and i + 1 < argv.len) {
                        i += 1;
                        applyFlagPair("workspace", argv[i], cfg, &parsed);
                    }
                } else if (key := lookupShorthand(ch)) {
                    const def = findConfigDef(key);
                    const is_bool = if (d := def) (d.val_type == .bool_type) else true;
                    if (!is_bool and j + 1 == arg.len and i + 1 < argv.len) {
                        i += 1;
                        applyFlagPair(key, argv[i], cfg, &parsed);
                    } else {
                        * = cfg.setWithLocation(key, "true", .cli_loc);
                    }
                }
                parsed.flag_count += 1;
                j += 1;
            }
            i += 1;
            continue;
        }
        if (parsed.positional_count < MAX_POSITIONAL_ARGS) {
            parsed.positionals[parsed.positional_count] = MedStr.from(arg);
            parsed.positional_count += 1;
        }
        i += 1;
    }
    return parsed;
}

fn applyFlagPair(key: []const u8, val: []const u8, cfg: *NpmConfig, parsed: *ParsedCliArgs) {
    if (std.mem.eql(u8, key, "workspace") or std.mem.eql(u8, key, "workspaces")) {
        if (parsed.workspace_count < 16) {
            parsed.workspaces[parsed.workspace_count] = SmallStr.from(val);
            parsed.workspace_count += 1;
        }
    } else if (std.mem.eql(u8, key, "omit")) {
        if (parsed.omit_count < 8) {
            parsed.omits[parsed.omit_count] = TinyStr.from(val);
            parsed.omit_count += 1;
        }
    }
    * = cfg.setWithLocation(key, val, .cli_loc);
    parsed.flag_count += 1;
}
