// Built-in npm@12.2.3 command help catalog & relevance-ranked full-text `npm help-search` engine.
// Ported from npm@12.2.3 (lib/commands/help.js, lib/commands/help-search.js, lib/utils/npm-usage.js).
const std = @import("std");
import {
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    asciiLower,
    indexOfIgnoreCase,
} from "./types.cp";

pub const MAX_HELP_SEARCH_HITS: usize = 24;

pub enum CommandCategory {
    dependencies,
    publishing,
    inspection,
    lifecycle_exec,
    configuration,
    security_audit,
    orgs_access,
    help_meta,
}

pub fn commandCategoryName(cat: CommandCategory): []const u8 {
    return switch (cat) {
        .dependencies => "Dependencies & Tree",
        .publishing => "Publishing & Registry",
        .inspection => "Inspection & Diagnostics",
        .lifecycle_exec => "Scripts & Execution",
        .configuration => "Configuration & Cache",
        .security_audit => "Security & SBOM",
        .orgs_access => "Organizations & Access",
        .help_meta => "Help & Completion",
    };
}

pub struct HelpDocEntry {
    pub name: []const u8,
    pub category: CommandCategory,
    pub synopsis: []const u8,
    pub summary: []const u8,
    pub flags: []const u8,
    pub see_also: []const u8,
}

pub const HELP_CATALOG: [68]HelpDocEntry = .{
    .{
        .name = "access",
        .category = .orgs_access,
        .synopsis = "npm access <list|get|set|grant|revoke> [<args>]",
        .summary = "Set access level on published packages, manage scope visibility, 2FA publish settings, and team permissions.",
        .flags = "--json, --otp, --registry",
        .see_also = "owner, org, team, publish, token",
    },
    .{
        .name = "approve-scripts",
        .category = .security_audit,
        .synopsis = "npm approve-scripts <pkg> [<pkg>...]",
        .summary = "Approve lifecycle scripts (preinstall, install, postinstall) for specified packages under strict allow-scripts policy.",
        .flags = "--workspace, --workspaces, --dry-run",
        .see_also = "deny-scripts, install-scripts, install, ci",
    },
    .{
        .name = "audit",
        .category = .security_audit,
        .synopsis = "npm audit [fix|signatures]",
        .summary = "Submit a description of configured dependencies to the registry, report known security vulnerabilities, and optionally apply fixes or verify signatures.",
        .flags = "--audit-level, --dry-run, --force, --json, --package-lock-only, --omit, --workspace",
        .see_also = "install, outdated, sbom, fund",
    },
    .{
        .name = "bugs",
        .category = .inspection,
        .synopsis = "npm bugs [<pkgname>]",
        .summary = "Open the issue tracker URL for a package in a web browser, falling back to the npm package page.",
        .flags = "--browser, --registry, --workspace",
        .see_also = "docs, repo, view, search",
    },
    .{
        .name = "cache",
        .category = .configuration,
        .synopsis = "npm cache <add|clean|ls|verify|npx>",
        .summary = "Manipulate the content-addressable npm packages cache (_cacache) and ephemeral _npx cache.",
        .flags = "--cache, --force",
        .see_also = "config, install, ci, doctor",
    },
    .{
        .name = "ci",
        .category = .dependencies,
        .synopsis = "npm ci",
        .summary = "Clean install a project directly from package-lock.json or npm-shrinkwrap.json for reproducible CI builds.",
        .flags = "--install-strategy, --legacy-peer-deps, --omit, --include, --strict-peer-deps, --foreground-scripts, --ignore-scripts, --audit, --offline, --workspace",
        .see_also = "install, install-ci-test, prune, audit",
    },
    .{
        .name = "completion",
        .category = .help_meta,
        .synopsis = "npm completion",
        .summary = "Output shell tab-completion script for bash and zsh.",
        .flags = "",
        .see_also = "help, config",
    },
    .{
        .name = "config",
        .category = .configuration,
        .synopsis = "npm config <set|get|delete|list|edit|fix> [<args>]",
        .summary = "Read, modify, list, or repair npm configuration values across project, user, and global .npmrc files.",
        .flags = "--json, --global, --editor, --location, --long",
        .see_also = "get, set, prefix, root",
    },
    .{
        .name = "dedupe",
        .category = .dependencies,
        .synopsis = "npm dedupe",
        .summary = "Search the local package tree and simplify overall structure by hoisting duplicate dependencies.",
        .flags = "--install-strategy, --legacy-peer-deps, --strict-peer-deps, --package-lock, --dry-run, --workspace",
        .see_also = "find-dupes, ls, update, install",
    },
    .{
        .name = "deny-scripts",
        .category = .security_audit,
        .synopsis = "npm deny-scripts <pkg> [<pkg>...]",
        .summary = "Explicitly deny lifecycle scripts for specified packages under strict allow-scripts policy.",
        .flags = "--workspace, --workspaces, --dry-run",
        .see_also = "approve-scripts, install-scripts, install",
    },
    .{
        .name = "deprecate",
        .category = .publishing,
        .synopsis = "npm deprecate <pkg>[@<version-range>] <message>",
        .summary = "Update the registry deprecation warning message for one or more versions of a published package.",
        .flags = "--registry, --otp",
        .see_also = "undeprecate, publish, unpublish, dist-tag",
    },
    .{
        .name = "diff",
        .category = .inspection,
        .synopsis = "npm diff [--diff=<pkg-spec> [--diff=<pkg-spec>]] [<paths>...]",
        .summary = "Display unified diffs between published package versions, tarballs, or the local working directory.",
        .flags = "--diff, --diff-name-only, --diff-unified, --diff-ignore-all-space, --diff-no-prefix, --global, --tag, --workspace",
        .see_also = "outdated, patch, view, pack",
    },
    .{
        .name = "dist-tag",
        .category = .publishing,
        .synopsis = "npm dist-tag <add|rm|ls> [<pkg>[@<version>]] [<tag>]",
        .summary = "Add, remove, or list distribution tags (such as latest, next, beta) on a package in the registry.",
        .flags = "--workspace, --workspaces, --registry, --otp",
        .see_also = "publish, install, deprecate, view",
    },
    .{
        .name = "docs",
        .category = .inspection,
        .synopsis = "npm docs [<pkgname>]",
        .summary = "Open the homepage or documentation URL for a package in a web browser.",
        .flags = "--browser, --registry, --workspace",
        .see_also = "bugs, repo, view, search",
    },
    .{
        .name = "doctor",
        .category = .inspection,
        .synopsis = "npm doctor [<checks>...]",
        .summary = "Run a suite of diagnostic checks on your npm installation, Node.js version, registry ping, git, permissions, and cache.",
        .flags = "--registry",
        .see_also = "ping, cache, config, version",
    },
    .{
        .name = "edit",
        .category = .configuration,
        .synopsis = "npm edit <pkg>[/<subpkg>...]",
        .summary = "Open an installed dependency directory in your configured editor and rebuild it afterward.",
        .flags = "--editor",
        .see_also = "explore, rebuild, patch, config",
    },
    .{
        .name = "exec",
        .category = .lifecycle_exec,
        .synopsis = "npm exec -- <pkg>[@<version>] [args...]",
        .summary = "Run an arbitrary command from a local or remote npm package binary (backing engine for npx).",
        .flags = "--package, --call, --workspace, --workspaces, --yes, --no, --offline",
        .see_also = "run, explore, start, test",
    },
    .{
        .name = "explain",
        .category = .inspection,
        .synopsis = "npm explain <package-spec>",
        .summary = "Explain why a given package or folder is installed in node_modules by tracing all incoming dependency edges.",
        .flags = "--json, --workspace",
        .see_also = "ls, query, outdated, dedupe",
    },
    .{
        .name = "explore",
        .category = .lifecycle_exec,
        .synopsis = "npm explore <pkg> [ -- <command>]",
        .summary = "Spawn a subshell or run a command in the directory of an installed package.",
        .flags = "--shell",
        .see_also = "edit, exec, run",
    },
    .{
        .name = "find-dupes",
        .category = .dependencies,
        .synopsis = "npm find-dupes",
        .summary = "Run npm dedupe in dry-run mode to report duplicate packages without modifying node_modules.",
        .flags = "--install-strategy, --legacy-peer-deps, --strict-peer-deps, --workspace",
        .see_also = "dedupe, ls, explain",
    },
    .{
        .name = "fund",
        .category = .inspection,
        .synopsis = "npm fund [<package-spec>]",
        .summary = "Retrieve and display funding information for packages in your dependency tree.",
        .flags = "--json, --browser, --unicode, --workspace, --which",
        .see_also = "ls, install, view",
    },
    .{
        .name = "get",
        .category = .configuration,
        .synopsis = "npm get [<key>...]",
        .summary = "Print one or more configuration values to stdout (alias for npm config get).",
        .flags = "--long",
        .see_also = "config, set",
    },
    .{
        .name = "help",
        .category = .help_meta,
        .synopsis = "npm help <term>",
        .summary = "Display help documentation for a given npm command or topic.",
        .flags = "--viewer",
        .see_also = "help-search, completion",
    },
    .{
        .name = "help-search",
        .category = .help_meta,
        .synopsis = "npm help-search <text>",
        .summary = "Search npm markdown help documentation for matching terms and rank results by relevance.",
        .flags = "--long",
        .see_also = "help, search",
    },
    .{
        .name = "init",
        .category = .lifecycle_exec,
        .synopsis = "npm init [<initializer>]",
        .summary = "Create a new package.json file or invoke a create-<initializer> scaffolding package.",
        .flags = "--yes, --force, --scope, --workspace, --workspaces, --init-author-name, --init-license, --init-version",
        .see_also = "pkg, exec, install",
    },
    .{
        .name = "install",
        .category = .dependencies,
        .synopsis = "npm install [<package-spec>...]",
        .summary = "Install a package and any packages that it depends on, updating node_modules and package-lock.json.",
        .flags = "--save, --save-dev, --save-optional, --save-peer, --save-exact, --save-bundle, --global, --omit, --legacy-peer-deps, --strict-peer-deps, --dry-run, --package-lock-only, --workspace",
        .see_also = "ci, update, uninstall, dedupe, audit",
    },
    .{
        .name = "install-ci-test",
        .category = .dependencies,
        .synopsis = "npm install-ci-test",
        .summary = "Run npm ci immediately followed by npm test.",
        .flags = "--install-strategy, --legacy-peer-deps, --omit, --ignore-scripts, --audit, --workspace",
        .see_also = "ci, test, install-test",
    },
    .{
        .name = "install-scripts",
        .category = .security_audit,
        .synopsis = "npm install-scripts",
        .summary = "List and audit packages in the dependency tree that define install lifecycle scripts against allow-scripts policy.",
        .flags = "--json, --workspace, --workspaces",
        .see_also = "approve-scripts, deny-scripts, audit",
    },
    .{
        .name = "install-test",
        .category = .dependencies,
        .synopsis = "npm install-test [<package-spec>...]",
        .summary = "Run npm install immediately followed by npm test.",
        .flags = "--save, --save-dev, --omit, --ignore-scripts, --audit, --workspace",
        .see_also = "install, test, install-ci-test",
    },
    .{
        .name = "link",
        .category = .dependencies,
        .synopsis = "npm link [<package-spec>]",
        .summary = "Symlink a local package folder into the global prefix or link a global package into the local project.",
        .flags = "--save, --save-dev, --workspace, --global",
        .see_also = "install, uninstall, rebuild",
    },
    .{
        .name = "ll",
        .category = .inspection,
        .synopsis = "npm ll [<package-spec>]",
        .summary = "List installed packages with extended information (equivalent to npm ls --long).",
        .flags = "--all, --json, --parseable, --depth, --omit, --workspace",
        .see_also = "ls, explain, query, outdated",
    },
    .{
        .name = "login",
        .category = .publishing,
        .synopsis = "npm login",
        .summary = "Authenticate with a registry account and store credentials in user .npmrc.",
        .flags = "--registry, --scope, --auth-type",
        .see_also = "logout, whoami, token, profile",
    },
    .{
        .name = "logout",
        .category = .publishing,
        .synopsis = "npm logout",
        .summary = "Invalidate the current auth token on the registry and remove it from .npmrc.",
        .flags = "--registry, --scope",
        .see_also = "login, whoami, token",
    },
    .{
        .name = "ls",
        .category = .inspection,
        .synopsis = "npm ls [<package-spec>]",
        .summary = "Print the installed dependency tree and report missing, invalid, or extraneous packages.",
        .flags = "--all, --json, --long, --parseable, --depth, --global, --omit, --link, --workspace",
        .see_also = "ll, explain, query, outdated, fund",
    },
    .{
        .name = "org",
        .category = .orgs_access,
        .synopsis = "npm org <set|rm|ls> <orgname> [<username>] [<role>]",
        .summary = "Manage npm organization memberships and roles (developer, admin, owner).",
        .flags = "--registry, --otp, --json, --parseable",
        .see_also = "team, access, owner",
    },
    .{
        .name = "outdated",
        .category = .inspection,
        .synopsis = "npm outdated [<package-spec>...]",
        .summary = "Check the registry for outdated packages, comparing Current, Wanted, and Latest versions.",
        .flags = "--all, --json, --long, --parseable, --global, --workspace",
        .see_also = "update, ls, diff, view",
    },
    .{
        .name = "owner",
        .category = .orgs_access,
        .synopsis = "npm owner <add|rm|ls> [<user>] [<pkg>]",
        .summary = "Manage maintainers (owners) who have publish permissions for a package.",
        .flags = "--registry, --otp",
        .see_also = "access, org, team, publish",
    },
    .{
        .name = "pack",
        .category = .publishing,
        .synopsis = "npm pack [<package-spec>]",
        .summary = "Create a gzipped tarball (.tgz) from a package directory honoring files whitelist and .npmignore rules.",
        .flags = "--dry-run, --json, --pack-destination, --workspace, --workspaces",
        .see_also = "publish, diff, stage",
    },
    .{
        .name = "patch",
        .category = .dependencies,
        .synopsis = "npm patch <package-spec>",
        .summary = "Prepare and manage local patches against an installed dependency.",
        .flags = "--dry-run, --workspace",
        .see_also = "diff, edit, install",
    },
    .{
        .name = "ping",
        .category = .inspection,
        .synopsis = "npm ping",
        .summary = "Ping the configured npm registry and measure round-trip latency.",
        .flags = "--registry",
        .see_also = "doctor, whoami, config",
    },
    .{
        .name = "pkg",
        .category = .configuration,
        .synopsis = "npm pkg <get|set|delete|fix> [<args>...]",
        .summary = "Programmatically read, set, delete, or normalize fields inside package.json using dot-path notation.",
        .flags = "--force, --json, --workspace, --workspaces",
        .see_also = "init, version, config",
    },
    .{
        .name = "prefix",
        .category = .configuration,
        .synopsis = "npm prefix [-g]",
        .summary = "Print the local project prefix (nearest parent containing package.json) or global prefix with -g.",
        .flags = "--global",
        .see_also = "root, config",
    },
    .{
        .name = "profile",
        .category = .orgs_access,
        .synopsis = "npm profile <get|set|enable-2fa|disable-2fa>",
        .summary = "View and update your npm registry user profile and two-factor authentication settings.",
        .flags = "--registry, --json, --parseable, --otp",
        .see_also = "login, token, whoami",
    },
    .{
        .name = "prune",
        .category = .dependencies,
        .synopsis = "npm prune [[<@scope>/]<pkg>...]",
        .summary = "Remove extraneous packages from node_modules that are not listed in package.json.",
        .flags = "--omit, --dry-run, --json, --workspace",
        .see_also = "uninstall, dedupe, ci, ls",
    },
    .{
        .name = "publish",
        .category = .publishing,
        .synopsis = "npm publish [<package-spec>]",
        .summary = "Publish a package tarball to the registry with optional dist-tag, access level, and OIDC provenance.",
        .flags = "--tag, --access, --dry-run, --otp, --provenance, --registry, --workspace, --workspaces",
        .see_also = "pack, unpublish, stage, version, dist-tag, trust",
    },
    .{
        .name = "query",
        .category = .inspection,
        .synopsis = "npm query <selector>",
        .summary = "Query the installed dependency tree using CSS-style selectors (.prod, .dev, #name, :semver, [attr]).",
        .flags = "--global, --workspace, --workspaces, --package-lock-only",
        .see_also = "ls, explain, sbom, audit",
    },
    .{
        .name = "rebuild",
        .category = .dependencies,
        .synopsis = "npm rebuild [<package-spec>...]",
        .summary = "Run build and install scripts for already-installed packages in node_modules.",
        .flags = "--global, --bin-links, --foreground-scripts, --ignore-scripts, --workspace",
        .see_also = "install, link, run",
    },
    .{
        .name = "repo",
        .category = .inspection,
        .synopsis = "npm repo [<pkgname>]",
        .summary = "Open the source repository URL for a package in a web browser.",
        .flags = "--browser, --registry, --workspace",
        .see_also = "bugs, docs, view",
    },
    .{
        .name = "restart",
        .category = .lifecycle_exec,
        .synopsis = "npm restart [-- <args>]",
        .summary = "Run the package's restart script (or prerestart, stop, start, postrestart sequence).",
        .flags = "--ignore-scripts, --script-shell",
        .see_also = "start, stop, run, test",
    },
    .{
        .name = "root",
        .category = .configuration,
        .synopsis = "npm root [-g]",
        .summary = "Print the effective node_modules directory path to stdout.",
        .flags = "--global",
        .see_also = "prefix, config",
    },
    .{
        .name = "run",
        .category = .lifecycle_exec,
        .synopsis = "npm run <command> [-- <args>]",
        .summary = "Run an arbitrary script defined in the package's scripts object along with pre/post hooks.",
        .flags = "--workspace, --workspaces, --if-present, --ignore-scripts, --foreground-scripts, --script-shell",
        .see_also = "exec, start, stop, restart, test",
    },
    .{
        .name = "sbom",
        .category = .security_audit,
        .synopsis = "npm sbom --sbom-format <cyclonedx|spdx>",
        .summary = "Generate a Software Bill of Materials (SBOM) in CycloneDX 1.5 or SPDX 2.3 JSON format.",
        .flags = "--sbom-format, --sbom-type, --omit, --package-lock-only, --workspace, --workspaces",
        .see_also = "audit, ls, query",
    },
    .{
        .name = "search",
        .category = .inspection,
        .synopsis = "npm search <search terms>",
        .summary = "Search the npm registry for packages matching keywords, author, or description.",
        .flags = "--long, --json, --parseable, --searchlimit, --searchopts, --searchexclude, --registry",
        .see_also = "view, info, install",
    },
    .{
        .name = "set",
        .category = .configuration,
        .synopsis = "npm set <key>=<value> [<key>=<value>...]",
        .summary = "Set one or more configuration values (alias for npm config set).",
        .flags = "--global, --location",
        .see_also = "config, get",
    },
    .{
        .name = "stage",
        .category = .publishing,
        .synopsis = "npm stage [<package-spec>]",
        .summary = "Stage a package release prior to final publication.",
        .flags = "--tag, --access, --dry-run, --workspace",
        .see_also = "publish, pack, version",
    },
    .{
        .name = "start",
        .category = .lifecycle_exec,
        .synopsis = "npm start [-- <args>]",
        .summary = "Run the package's start script (along with prestart and poststart hooks).",
        .flags = "--ignore-scripts, --script-shell",
        .see_also = "stop, restart, run, test",
    },
    .{
        .name = "stop",
        .category = .lifecycle_exec,
        .synopsis = "npm stop [-- <args>]",
        .summary = "Run the package's stop script (along with prestop and poststop hooks).",
        .flags = "--ignore-scripts, --script-shell",
        .see_also = "start, restart, run, test",
    },
    .{
        .name = "team",
        .category = .orgs_access,
        .synopsis = "npm team <create|destroy|add|rm|ls> <scope:team> [<user>]",
        .summary = "Create and destroy organization teams and manage team memberships.",
        .flags = "--registry, --otp, --json, --parseable",
        .see_also = "org, access, owner",
    },
    .{
        .name = "test",
        .category = .lifecycle_exec,
        .synopsis = "npm test [-- <args>]",
        .summary = "Run the package's test script (along with pretest and posttest hooks).",
        .flags = "--ignore-scripts, --script-shell, --workspace",
        .see_also = "run, start, install-test, install-ci-test",
    },
    .{
        .name = "token",
        .category = .orgs_access,
        .synopsis = "npm token <list|create|revoke>",
        .summary = "List, create, and revoke registry authentication tokens with optional readonly and CIDR restrictions.",
        .flags = "--read-only, --cidr, --registry, --otp, --json, --parseable",
        .see_also = "login, logout, profile, access",
    },
    .{
        .name = "trust",
        .category = .security_audit,
        .synopsis = "npm trust <github|gitlab|list|revoke>",
        .summary = "Configure OIDC trusted publishers (GitHub Actions, GitLab CI) for tokenless package publishing with provenance.",
        .flags = "--registry, --otp, --json",
        .see_also = "publish, access, token",
    },
    .{
        .name = "undeprecate",
        .category = .publishing,
        .synopsis = "npm undeprecate <pkg>[@<version-range>]",
        .summary = "Clear the deprecation warning message from a previously deprecated package version.",
        .flags = "--registry, --otp",
        .see_also = "deprecate, publish, dist-tag",
    },
    .{
        .name = "uninstall",
        .category = .dependencies,
        .synopsis = "npm uninstall [<@scope>/]<pkg>...",
        .summary = "Remove one or more packages from node_modules and package.json dependencies.",
        .flags = "--save, --no-save, --global, --workspace, --workspaces, --dry-run",
        .see_also = "install, prune, dedupe",
    },
    .{
        .name = "unpublish",
        .category = .publishing,
        .synopsis = "npm unpublish [<pkg>[@<version>]]",
        .summary = "Remove a published package version from the registry (subject to registry unpublish policy).",
        .flags = "--dry-run, --force, --workspace, --otp, --registry",
        .see_also = "deprecate, publish, dist-tag",
    },
    .{
        .name = "update",
        .category = .dependencies,
        .synopsis = "npm update [<pkg>...]",
        .summary = "Update all listed packages to the latest version respecting package.json SemVer ranges.",
        .flags = "--global, --save, --omit, --dry-run, --workspace, --workspaces",
        .see_also = "outdated, install, dedupe",
    },
    .{
        .name = "version",
        .category = .publishing,
        .synopsis = "npm version [<newversion>|major|minor|patch|premajor|preminor|prepatch|prerelease]",
        .summary = "Bump a package version in package.json and package-lock.json, optionally creating a git commit and tag.",
        .flags = "--allow-same-version, --commit-hooks, --git-tag-version, --preid, --message, --workspace, --workspaces",
        .see_also = "publish, pack, pkg, init",
    },
    .{
        .name = "view",
        .category = .inspection,
        .synopsis = "npm view [<package-spec>] [<field>[.subfield]...]",
        .summary = "Display registry metadata for a package including versions, dist-tags, dependencies, and maintainers.",
        .flags = "--json, --registry, --workspace",
        .see_also = "search, ls, outdated, docs",
    },
    .{
        .name = "whoami",
        .category = .publishing,
        .synopsis = "npm whoami",
        .summary = "Display the npm username of the currently authenticated user.",
        .flags = "--registry",
        .see_also = "login, logout, profile, token",
    },
};

pub fn findHelpDoc(name: []const u8): HelpDocEntry? {
    let i: usize = 0;
    while (i < HELP_CATALOG.len) {
        if (std.mem.eql(u8, HELP_CATALOG[i].name, name)) return HELP_CATALOG[i];
        i += 1;
    }
    return null;
}

pub struct HelpSearchHit {
    pub command: SmallStr = SmallStr{},
    pub score: u32 = 0,
    pub summary: LongStr = LongStr{},
}

pub struct HelpSearchResult {
    pub hits: [MAX_HELP_SEARCH_HITS]HelpSearchHit = std.mem.zeroes([MAX_HELP_SEARCH_HITS]HelpSearchHit),
    pub count: usize = 0,
}

/// Searches `HELP_CATALOG` across command names, summaries, flags, and see-also links, ranked by relevance score.
pub fn searchHelpCatalog(term: []const u8): HelpSearchResult {
    let res = HelpSearchResult{};
    if (term.len == 0) return res;

    let i: usize = 0;
    while (i < HELP_CATALOG.len) {
        const doc = HELP_CATALOG[i];
        let score: u32 = 0;
        if (std.mem.eql(u8, doc.name, term)) score += 100
        else if (indexOfIgnoreCase(doc.name, term) != null) score += 40;
        if (indexOfIgnoreCase(doc.summary, term) != null) score += 20;
        if (indexOfIgnoreCase(doc.flags, term) != null) score += 10;
        if (indexOfIgnoreCase(doc.see_also, term) != null) score += 5;

        if (score > 0 and res.count < MAX_HELP_SEARCH_HITS) {
            let h = HelpSearchHit{};
            h.command.set(doc.name);
            h.score = score;
            h.summary.set(doc.summary);
            res.hits[res.count] = h;
            res.count += 1;
        }
        i += 1;
    }

    // Insertion sort descending by score
    let a: usize = 1;
    while (a < res.count) {
        const key_hit = res.hits[a];
        let b = a;
        while (b > 0 and res.hits[b - 1].score < key_hit.score) {
            res.hits[b] = res.hits[b - 1];
            b -= 1;
        }
        res.hits[b] = key_hit;
        a += 1;
    }

    return res;
}

/// Formats a detailed manual page view for a single command.
pub fn formatDetailedHelpDoc(name: []const u8, out: *HugeStr): bool {
    out.clear();
    const doc = findHelpDoc(name) orelse return false;
    out.append("npm-");
    out.append(doc.name);
    out.append(" (");
    out.append(commandCategoryName(doc.category));
    out.append(")\n\nSynopsis:\n  ");
    out.append(doc.synopsis);
    out.append("\n\nDescription:\n  ");
    out.append(doc.summary);
    if (doc.flags.len > 0) {
        out.append("\n\nConfiguration:\n  ");
        out.append(doc.flags);
    }
    if (doc.see_also.len > 0) {
        out.append("\n\nSee Also:\n  ");
        out.append(doc.see_also);
    }
    return true;
}
