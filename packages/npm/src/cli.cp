// CLI dispatcher, complete 68-command registry, 55 official aliases, abbrev resolution, Levenshtein did-you-mean, and usage help.
// Ported from npm@12.2.3 (lib/cli.js, lib/npm.js, lib/utils/cmd-list.js, lib/utils/did-you-mean.js, lib/utils/npm-usage.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    NPM_VERSION,
    PackageManifest,
    CommandContext,
    CommandResult,
    asciiLower,
} from "./types.cp";
import { NpmConfig, parseCliFlags } from "./config.cp";
import { ArboristTree } from "./arborist.cp";
import { AllowScriptsPolicy } from "./lifecycle.cp";
import { Packument, ProfileInfo, SearchResultObject } from "./registry.cp";
import { Advisory } from "./audit.cp";
import { IgnoreRuleSet, PackFileEntry } from "./tarball.cp";
import {
    cmdInstall,
    cmdCi,
    cmdUpdate,
    cmdUninstall,
    cmdDedupe,
    cmdFindDupes,
    cmdPrune,
    cmdLink,
    cmdRebuild,
    cmdInstallTest,
    cmdInstallCiTest,
    cmdApproveScripts,
    cmdDenyScripts,
    cmdInstallScripts,
    cmdPatch,
} from "./commands_install.cp";
import {
    cmdPublish,
    cmdUnpublish,
    cmdPack,
    cmdDeprecate,
    cmdUndeprecate,
    cmdDistTag,
    cmdVersion,
    cmdAccess,
    cmdOwner,
    cmdToken,
    cmdLogin,
    cmdLogout,
    cmdWhoami,
    cmdOrg,
    cmdTeam,
    cmdProfile,
    cmdTrust,
    cmdStage,
} from "./commands_publish.cp";
import {
    cmdView,
    cmdSearch,
    cmdLs,
    cmdLl,
    cmdExplain,
    cmdOutdated,
    cmdFund,
    cmdBugs,
    cmdDocs,
    cmdRepo,
    cmdPing,
    cmdDoctor,
    cmdAudit,
    cmdDiff,
    cmdQuery,
    cmdSbom,
    OutdatedEntry,
} from "./commands_info.cp";
import {
    cmdRun,
    cmdExec,
    cmdStart,
    cmdStop,
    cmdRestart,
    cmdTest,
    cmdExplore,
    cmdInit,
    cmdPkg,
    cmdConfig,
    cmdGet,
    cmdSet,
    cmdEdit,
    cmdCache,
    cmdPrefix,
    cmdRoot,
    cmdCompletion,
    cmdHelpSearch,
} from "./commands_exec.cp";

// ============================================================================
// Complete npm@12.2.3 Command Registry (all 68 commands from lib/utils/cmd-list.js)
// ============================================================================

pub struct CommandMeta {
    pub name: []const u8,
    pub description: []const u8,
    pub usage: []const u8,
    pub workspace_aware: bool,
}

pub const COMMANDS: [68]CommandMeta = .{
    .{ .name = "access", .description = "Set access level on published packages", .usage = "npm access <list|get|set|grant|revoke>", .workspace_aware = false },
    .{ .name = "approve-scripts", .description = "Approve lifecycle scripts for packages", .usage = "npm approve-scripts <pkg>...", .workspace_aware = true },
    .{ .name = "audit", .description = "Run a security audit", .usage = "npm audit [fix|signatures]", .workspace_aware = true },
    .{ .name = "bugs", .description = "Report bugs for a package in a web browser", .usage = "npm bugs [<pkgname>]", .workspace_aware = true },
    .{ .name = "cache", .description = "Manipulates packages cache", .usage = "npm cache <add|clean|ls|verify|npx>", .workspace_aware = false },
    .{ .name = "ci", .description = "Clean install a project", .usage = "npm ci", .workspace_aware = true },
    .{ .name = "completion", .description = "Tab Completion for npm", .usage = "npm completion", .workspace_aware = false },
    .{ .name = "config", .description = "Manage the npm configuration files", .usage = "npm config <set|get|delete|list|edit|fix>", .workspace_aware = false },
    .{ .name = "dedupe", .description = "Reduce duplication in the package tree", .usage = "npm dedupe", .workspace_aware = true },
    .{ .name = "deny-scripts", .description = "Deny lifecycle scripts for packages", .usage = "npm deny-scripts <pkg>...", .workspace_aware = true },
    .{ .name = "deprecate", .description = "Deprecate a version of a package", .usage = "npm deprecate <pkg>[@<version>] <message>", .workspace_aware = false },
    .{ .name = "diff", .description = "The registry diff command", .usage = "npm diff [--diff=<spec>...]", .workspace_aware = true },
    .{ .name = "dist-tag", .description = "Modify package distribution tags", .usage = "npm dist-tag <add|rm|ls> [<pkg>]", .workspace_aware = false },
    .{ .name = "docs", .description = "Open documentation for a package in a web browser", .usage = "npm docs [<pkgname>]", .workspace_aware = true },
    .{ .name = "doctor", .description = "Check your npm environment", .usage = "npm doctor", .workspace_aware = false },
    .{ .name = "edit", .description = "Edit an installed package", .usage = "npm edit <pkg>", .workspace_aware = false },
    .{ .name = "exec", .description = "Run a command from a local or remote npm package", .usage = "npm exec -- <pkg>[@<version>] [args...]", .workspace_aware = true },
    .{ .name = "explain", .description = "Explain installed packages", .usage = "npm explain <package-spec>", .workspace_aware = true },
    .{ .name = "explore", .description = "Browse an installed package", .usage = "npm explore <pkg> [-- <cmd>]", .workspace_aware = false },
    .{ .name = "find-dupes", .description = "Find duplication in the package tree", .usage = "npm find-dupes", .workspace_aware = true },
    .{ .name = "fund", .description = "Retrieve funding information", .usage = "npm fund [<package-spec>]", .workspace_aware = true },
    .{ .name = "get", .description = "Get a value from the npm configuration", .usage = "npm get [<key>...]", .workspace_aware = false },
    .{ .name = "help", .description = "Get help on npm", .usage = "npm help <term>", .workspace_aware = false },
    .{ .name = "help-search", .description = "Get help on npm", .usage = "npm help-search <text>", .workspace_aware = false },
    .{ .name = "init", .description = "Create a package.json file", .usage = "npm init [<initializer>]", .workspace_aware = true },
    .{ .name = "install", .description = "Install a package", .usage = "npm install [<package-spec>...]", .workspace_aware = true },
    .{ .name = "install-ci-test", .description = "Install a project with a clean slate and run tests", .usage = "npm install-ci-test", .workspace_aware = true },
    .{ .name = "install-scripts", .description = "Inspect package install scripts", .usage = "npm install-scripts", .workspace_aware = true },
    .{ .name = "install-test", .description = "Install package(s) and run tests", .usage = "npm install-test [<package-spec>...]", .workspace_aware = true },
    .{ .name = "link", .description = "Symlink a package folder", .usage = "npm link [<package-spec>]", .workspace_aware = true },
    .{ .name = "ll", .description = "List installed packages with extended info", .usage = "npm ll [<package-spec>]", .workspace_aware = true },
    .{ .name = "login", .description = "Login to a registry user account", .usage = "npm login", .workspace_aware = false },
    .{ .name = "logout", .description = "Log out of the registry", .usage = "npm logout", .workspace_aware = false },
    .{ .name = "ls", .description = "List installed packages", .usage = "npm ls [<package-spec>]", .workspace_aware = true },
    .{ .name = "org", .description = "Manage orgs", .usage = "npm org <set|rm|ls> <orgname>", .workspace_aware = false },
    .{ .name = "outdated", .description = "Check for outdated packages", .usage = "npm outdated [<package-spec>...]", .workspace_aware = true },
    .{ .name = "owner", .description = "Manage package owners", .usage = "npm owner <add|rm|ls> [<user>] [<pkg>]", .workspace_aware = false },
    .{ .name = "pack", .description = "Create a tarball from a package", .usage = "npm pack [<package-spec>]", .workspace_aware = true },
    .{ .name = "patch", .description = "Prepare a patch for an installed package", .usage = "npm patch <package-spec>", .workspace_aware = false },
    .{ .name = "ping", .description = "Ping npm registry", .usage = "npm ping", .workspace_aware = false },
    .{ .name = "pkg", .description = "Manages your package.json", .usage = "npm pkg <get|set|delete|fix>", .workspace_aware = true },
    .{ .name = "prefix", .description = "Display prefix", .usage = "npm prefix [-g]", .workspace_aware = false },
    .{ .name = "profile", .description = "Change settings on your registry profile", .usage = "npm profile <get|set|enable-2fa|disable-2fa>", .workspace_aware = false },
    .{ .name = "prune", .description = "Remove extraneous packages", .usage = "npm prune", .workspace_aware = true },
    .{ .name = "publish", .description = "Publish a package", .usage = "npm publish [<package-spec>]", .workspace_aware = true },
    .{ .name = "query", .description = "Dependency selector query", .usage = "npm query <selector>", .workspace_aware = true },
    .{ .name = "rebuild", .description = "Rebuild a package", .usage = "npm rebuild [<package-spec>...]", .workspace_aware = true },
    .{ .name = "repo", .description = "Open package repository page in the browser", .usage = "npm repo [<pkgname>]", .workspace_aware = true },
    .{ .name = "restart", .description = "Restart a package", .usage = "npm restart [-- <args>]", .workspace_aware = true },
    .{ .name = "root", .description = "Display npm root", .usage = "npm root [-g]", .workspace_aware = false },
    .{ .name = "run", .description = "Run a package script", .usage = "npm run <command> [-- <args>]", .workspace_aware = true },
    .{ .name = "sbom", .description = "Generate a Software Bill of Materials (SBOM)", .usage = "npm sbom --sbom-format <cyclonedx|spdx>", .workspace_aware = true },
    .{ .name = "search", .description = "Search for packages", .usage = "npm search <search terms>", .workspace_aware = false },
    .{ .name = "set", .description = "Set a value in the npm configuration", .usage = "npm set <key>=<value>", .workspace_aware = false },
    .{ .name = "stage", .description = "Stage a package for publication", .usage = "npm stage [<package-spec>]", .workspace_aware = true },
    .{ .name = "start", .description = "Start a package", .usage = "npm start [-- <args>]", .workspace_aware = true },
    .{ .name = "stop", .description = "Stop a package", .usage = "npm stop [-- <args>]", .workspace_aware = true },
    .{ .name = "team", .description = "Manage organization teams and team memberships", .usage = "npm team <create|destroy|add|rm|ls>", .workspace_aware = false },
    .{ .name = "test", .description = "Test a package", .usage = "npm test [-- <args>]", .workspace_aware = true },
    .{ .name = "token", .description = "Manage your authentication tokens", .usage = "npm token <list|create|revoke>", .workspace_aware = false },
    .{ .name = "trust", .description = "Manage trusted publishers (OIDC)", .usage = "npm trust <github|gitlab|list|revoke>", .workspace_aware = false },
    .{ .name = "undeprecate", .description = "Undeprecate a version of a package", .usage = "npm undeprecate <pkg>[@<version>]", .workspace_aware = false },
    .{ .name = "uninstall", .description = "Remove a package", .usage = "npm uninstall [<pkg>...]", .workspace_aware = true },
    .{ .name = "unpublish", .description = "Remove a package from the registry", .usage = "npm unpublish [<pkg>[@<version>]]", .workspace_aware = true },
    .{ .name = "update", .description = "Update packages", .usage = "npm update [<pkg>...]", .workspace_aware = true },
    .{ .name = "version", .description = "Bump a package version", .usage = "npm version [<newversion>|major|minor|patch]", .workspace_aware = true },
    .{ .name = "view", .description = "View registry info", .usage = "npm view [<package-spec>] [<field>]", .workspace_aware = true },
    .{ .name = "whoami", .description = "Display npm username", .usage = "npm whoami", .workspace_aware = false },
};

pub struct AliasEntry {
    pub alias: []const u8,
    pub target: []const u8,
}

/// Complete official npm@12.2.3 command aliases (from lib/utils/cmd-list.js).
pub const ALIASES: [55]AliasEntry = .{
    .{ .alias = "author", .target = "owner" },
    .{ .alias = "home", .target = "docs" },
    .{ .alias = "issues", .target = "bugs" },
    .{ .alias = "info", .target = "view" },
    .{ .alias = "show", .target = "view" },
    .{ .alias = "find", .target = "search" },
    .{ .alias = "add", .target = "install" },
    .{ .alias = "unlink", .target = "uninstall" },
    .{ .alias = "remove", .target = "uninstall" },
    .{ .alias = "rm", .target = "uninstall" },
    .{ .alias = "r", .target = "uninstall" },
    .{ .alias = "un", .target = "uninstall" },
    .{ .alias = "rb", .target = "rebuild" },
    .{ .alias = "list", .target = "ls" },
    .{ .alias = "ln", .target = "link" },
    .{ .alias = "create", .target = "init" },
    .{ .alias = "i", .target = "install" },
    .{ .alias = "it", .target = "install-test" },
    .{ .alias = "cit", .target = "install-ci-test" },
    .{ .alias = "u", .target = "update" },
    .{ .alias = "up", .target = "update" },
    .{ .alias = "c", .target = "config" },
    .{ .alias = "s", .target = "search" },
    .{ .alias = "se", .target = "search" },
    .{ .alias = "tst", .target = "test" },
    .{ .alias = "t", .target = "test" },
    .{ .alias = "ddp", .target = "dedupe" },
    .{ .alias = "v", .target = "view" },
    .{ .alias = "run-script", .target = "run" },
    .{ .alias = "clean-install", .target = "ci" },
    .{ .alias = "clean-install-test", .target = "install-ci-test" },
    .{ .alias = "x", .target = "exec" },
    .{ .alias = "why", .target = "explain" },
    .{ .alias = "la", .target = "ll" },
    .{ .alias = "verison", .target = "version" },
    .{ .alias = "ic", .target = "ci" },
    .{ .alias = "innit", .target = "init" },
    .{ .alias = "in", .target = "install" },
    .{ .alias = "ins", .target = "install" },
    .{ .alias = "inst", .target = "install" },
    .{ .alias = "insta", .target = "install" },
    .{ .alias = "instal", .target = "install" },
    .{ .alias = "isnt", .target = "install" },
    .{ .alias = "isnta", .target = "install" },
    .{ .alias = "isntal", .target = "install" },
    .{ .alias = "isntall", .target = "install" },
    .{ .alias = "install-clean", .target = "ci" },
    .{ .alias = "isntall-clean", .target = "ci" },
    .{ .alias = "hlep", .target = "help" },
    .{ .alias = "dist-tags", .target = "dist-tag" },
    .{ .alias = "upgrade", .target = "update" },
    .{ .alias = "udpate", .target = "update" },
    .{ .alias = "rum", .target = "run" },
    .{ .alias = "sit", .target = "install-ci-test" },
    .{ .alias = "urn", .target = "run" },
};

pub fn findCommandMeta(name: []const u8): CommandMeta? {
    let i: usize = 0;
    while (i < COMMANDS.len) {
        if (std.mem.eql(u8, COMMANDS[i].name, name)) return COMMANDS[i];
        i += 1;
    }
    return null;
}

/// Resolves a command name, camelCase variant (e.g. `installTest` -> `install-test`),
/// alias (e.g. `i` -> `install`, `why` -> `explain`), or unambiguous prefix abbreviation (mirrors `cmd-list.js` `deref`).
pub fn derefCommand(raw: []const u8): ([]const u8)? {
    if (raw.len == 0) return null;

    // Normalize camelCase to kebab-case
    let norm = SmallStr{};
    let i: usize = 0;
    while (i < raw.len) {
        const c = raw[i];
        if (c >= 'A' and c <= 'Z') {
            if (i > 0) norm.appendByte('-');
            norm.appendByte(c + 32);
        } else {
            norm.appendByte(c);
        }
        i += 1;
    }
    const key = norm.slice();

    // 1. Exact command match
    if (cm := findCommandMeta(key)) return cm.name;

    // 2. Exact alias match
    let a: usize = 0;
    while (a < ALIASES.len) {
        if (std.mem.eql(u8, ALIASES[a].alias, key)) return ALIASES[a].target;
        a += 1;
    }

    // 3. Unambiguous prefix abbreviation across commands + aliases
    let match_target: ([]const u8)? = null;
    let c_idx: usize = 0;
    while (c_idx < COMMANDS.len) {
        if (std.mem.startsWith(u8, COMMANDS[c_idx].name, key)) {
            if (prev := match_target) {
                if (!std.mem.eql(u8, prev, COMMANDS[c_idx].name)) return null;
            } else {
                match_target = COMMANDS[c_idx].name;
            }
        }
        c_idx += 1;
    }
    let al_idx: usize = 0;
    while (al_idx < ALIASES.len) {
        if (std.mem.startsWith(u8, ALIASES[al_idx].alias, key)) {
            if (prev := match_target) {
                if (!std.mem.eql(u8, prev, ALIASES[al_idx].target)) return null;
            } else {
                match_target = ALIASES[al_idx].target;
            }
        }
        al_idx += 1;
    }
    return match_target;
}

// ============================================================================
// Levenshtein Edit Distance & didYouMean (lib/utils/did-you-mean.js)
// ============================================================================

/// Computes Levenshtein edit distance between two strings (up to 64 chars each).
pub fn levenshteinDistance(a: []const u8, b: []const u8): usize {
    const la = if (a.len > 64) 64 else a.len;
    const lb = if (b.len > 64) 64 else b.len;
    if (la == 0) return lb;
    if (lb == 0) return la;

    let prev: [65]usize = std.mem.zeroes([65]usize);
    let curr: [65]usize = std.mem.zeroes([65]usize);

    let j: usize = 0;
    while (j <= lb) {
        prev[j] = j;
        j += 1;
    }

    let i: usize = 1;
    while (i <= la) {
        curr[0] = i;
        let k: usize = 1;
        while (k <= lb) {
            const cost: usize = if (a[i - 1] == b[k - 1]) 0 else 1;
            let best = prev[k] + 1;
            if (curr[k - 1] + 1 < best) best = curr[k - 1] + 1;
            if (prev[k - 1] + cost < best) best = prev[k - 1] + cost;
            curr[k] = best;
            k += 1;
        }
        let m: usize = 0;
        while (m <= lb) {
            prev[m] = curr[m];
            m += 1;
        }
        i += 1;
    }
    return prev[lb];
}

fn isCloseMatch(scmd: []const u8, candidate: []const u8): bool {
    if (scmd.len == 0 or std.mem.eql(u8, scmd, candidate)) return false;
    const d = levenshteinDistance(scmd, candidate);
    // distance(scmd, cmd) < scmd.length * 0.4  <=>  d * 10 < scmd.len * 4
    return (d * 10) < (scmd.len * 4);
}

/// Generates npm's "Did you mean this / one of these?" suggestion block for unknown commands,
/// checking built-in commands, package.json scripts, and local bins (mirrors `did-you-mean.js`).
pub fn didYouMean(manifest: PackageManifest, scmd: []const u8, out: *HugeStr): usize {
    out.clear();
    let msgs: [3]LongStr = std.mem.zeroes([3]LongStr);
    let count: usize = 0;

    // 1. Built-in commands
    let i: usize = 0;
    while (i < COMMANDS.len and count < 3) {
        if (isCloseMatch(scmd, COMMANDS[i].name)) {
            let line = LongStr.from("  npm ");
            line.append(COMMANDS[i].name);
            line.append(" # ");
            line.append(COMMANDS[i].description);
            msgs[count] = line;
            count += 1;
        }
        i += 1;
    }

    // 2. Package scripts (excluding stop/start/test/restart which are already top-level)
    let s: usize = 0;
    while (s < manifest.script_count and count < 3) {
        const sname = manifest.scripts[s].name.slice();
        const is_top = std.mem.eql(u8, sname, "start") or std.mem.eql(u8, sname, "stop") or
            std.mem.eql(u8, sname, "test") or std.mem.eql(u8, sname, "restart");
        if (!is_top and isCloseMatch(scmd, sname)) {
            let line = LongStr.from("  npm run ");
            line.append(sname);
            line.append(" # run the \"");
            line.append(sname);
            line.append("\" package script");
            msgs[count] = line;
            count += 1;
        }
        s += 1;
    }

    // 3. Package bins
    let b: usize = 0;
    while (b < manifest.bin_count and count < 3) {
        const bname = manifest.bins[b].name.slice();
        if (isCloseMatch(scmd, bname)) {
            let line = LongStr.from("  npm exec ");
            line.append(bname);
            line.append(" # run the \"");
            line.append(bname);
            line.append("\" command");
            msgs[count] = line;
            count += 1;
        }
        b += 1;
    }

    if (count == 0) return 0;

    out.append(if (count == 1) "\n\nDid you mean this?\n" else "\n\nDid you mean one of these?\n");
    let k: usize = 0;
    while (k < count) {
        if (k > 0) out.appendByte('\n');
        out.append(msgs[k].slice());
        k += 1;
    }
    return count;
}

// ============================================================================
// Usage & Help Formatting (lib/utils/npm-usage.js)
// ============================================================================

pub fn formatNpmUsage(out: *HugeStr) {
    out.clear();
    out.append("npm <command>\n\nUsage:\n\n");
    out.append("npm install        install all the dependencies in your project\n");
    out.append("npm install <foo>  add the <foo> dependency to your project\n");
    out.append("npm test           run this project's tests\n");
    out.append("npm run <foo>      run the script named <foo>\n");
    out.append("npm <command> -h   quick help on <command>\n");
    out.append("npm -l             display usage info for all commands\n");
    out.append("npm help <term>    search for help on <term>\n");
    out.append("npm help npm       more involved overview\n\n");
    out.append("All commands:\n    ");
    let i: usize = 0;
    while (i < COMMANDS.len) {
        if (i > 0) out.append(", ");
        out.append(COMMANDS[i].name);
        i += 1;
    }
    out.append("\n\nnpm@");
    out.append(NPM_VERSION);
}

pub fn formatCommandHelp(cmd_name: []const u8, out: *HugeStr): bool {
    out.clear();
    const resolved = derefCommand(cmd_name) orelse return false;
    const cm = findCommandMeta(resolved) orelse return false;
    out.append(cm.description);
    out.append("\n\nUsage:\n");
    out.append(cm.usage);
    out.append("\n\nRun `npm help ");
    out.append(cm.name);
    out.append("` for more info");
    return true;
}

// ============================================================================
// Unified CLI Runner & Dispatcher (lib/cli.js, lib/npm.js)
// ============================================================================

pub struct NpmCli {
    pub config: NpmConfig = NpmConfig.init(),
    pub manifest: PackageManifest = PackageManifest{},
    pub tree: ArboristTree = ArboristTree{},
    pub allow_scripts: AllowScriptsPolicy = AllowScriptsPolicy.init(.allow_all),
    pub packument: Packument = Packument{},
    pub profile: ProfileInfo = ProfileInfo{},
    pub has_lockfile: bool = true,
    pub node_version: SmallStr = SmallStr.from("22.12.0"),
    pub username: SmallStr = SmallStr{},

    pub static fn init(project_name: []const u8, project_version: []const u8): NpmCli {
        let cli = NpmCli{};
        cli.manifest = PackageManifest.init(project_name, project_version);
        cli.tree = ArboristTree.init(project_name, project_version);
        cli.packument = Packument.init(project_name);
        return cli;
    }

    /// Parses argv flags, resolves command aliases/abbreviations, and dispatches to the command handler.
    pub fn run(*_, argv: []const []const u8): CommandResult {
        const parsed = parseCliFlags(argv, &_.config);

        if (_.config.getBool("version") and parsed.positional_count == 0) {
            let res = CommandResult.success("version", NPM_VERSION);
            res.appendLine(NPM_VERSION);
            return res;
        }

        if (parsed.positional_count == 0 or (_.config.getBool("help") and parsed.positional_count == 0)) {
            let res = CommandResult.success("help", "npm usage");
            formatNpmUsage(&res.output);
            return res;
        }

        const raw_cmd = parsed.positionals[0].slice();
        const cmd_name = derefCommand(raw_cmd) orelse {
            let msg = LongStr.from("Unknown command: \"");
            msg.append(raw_cmd);
            msg.appendByte('"');
            let res = CommandResult.failure(raw_cmd, "EUSAGE", msg.slice(), 1);
            * = didYouMean(_.manifest, raw_cmd, &res.output);
            return res;
        };

        if (_.config.getBool("help")) {
            let res = CommandResult.success("help", cmd_name);
            * = formatCommandHelp(cmd_name, &res.output);
            return res;
        }

        let ctx = CommandContext.init(cmd_name);
        ctx.dry_run = _.config.getBool("dry-run");
        ctx.force = _.config.getBool("force");
        ctx.global_mode = _.config.getBool("global");
        ctx.ignore_scripts = _.config.getBool("ignore-scripts");
        ctx.offline = _.config.getBool("offline");
        ctx.save_dev = _.config.getBool("save-dev");
        ctx.save_optional = _.config.getBool("save-optional");
        ctx.save_peer = _.config.getBool("save-peer");
        ctx.save_exact = _.config.getBool("save-exact");
        ctx.save_bundle = _.config.getBool("save-bundle");
        ctx.no_save = !_.config.getBool("save");
        ctx.package_lock_only = _.config.getBool("package-lock-only");
        ctx.depth = _.config.getInt("depth", -1);
        ctx.registry.set(_.config.getOrDefault("registry", "https://registry.npmjs.org/"));
        ctx.tag.set(_.config.getOrDefault("tag", "latest"));

        let i: usize = 1;
        while (i < parsed.positional_count) {
            * = ctx.addArg(parsed.positionals[i].slice());
            i += 1;
        }

        return _.dispatch(cmd_name, ctx);
    }

    fn dispatchInstall(*_, cmd_name: []const u8, ctx: CommandContext): CommandResult? {
        const empty_vers: [0][]const u8 = std.mem.zeroes([0][]const u8);
        if (std.mem.eql(u8, cmd_name, "install")) return cmdInstall(ctx, &_.manifest, &_.tree, _.allow_scripts);
        if (std.mem.eql(u8, cmd_name, "ci")) return cmdCi(ctx, _.manifest, _.tree, _.has_lockfile);
        if (std.mem.eql(u8, cmd_name, "update")) return cmdUpdate(ctx, &_.tree, &empty_vers);
        if (std.mem.eql(u8, cmd_name, "uninstall")) return cmdUninstall(ctx, &_.manifest, &_.tree);
        if (std.mem.eql(u8, cmd_name, "dedupe")) return cmdDedupe(ctx, _.tree);
        if (std.mem.eql(u8, cmd_name, "find-dupes")) return cmdFindDupes(ctx, _.tree);
        if (std.mem.eql(u8, cmd_name, "prune")) return cmdPrune(ctx, &_.tree, false);
        if (std.mem.eql(u8, cmd_name, "link")) return cmdLink(ctx, _.manifest);
        if (std.mem.eql(u8, cmd_name, "rebuild")) return cmdRebuild(ctx, _.tree);
        if (std.mem.eql(u8, cmd_name, "install-test")) return cmdInstallTest(ctx, &_.manifest, &_.tree, _.allow_scripts);
        if (std.mem.eql(u8, cmd_name, "install-ci-test")) return cmdInstallCiTest(ctx, _.manifest, _.tree, _.has_lockfile);
        if (std.mem.eql(u8, cmd_name, "approve-scripts")) return cmdApproveScripts(ctx, &_.allow_scripts);
        if (std.mem.eql(u8, cmd_name, "deny-scripts")) return cmdDenyScripts(ctx, &_.allow_scripts);
        if (std.mem.eql(u8, cmd_name, "install-scripts")) return cmdInstallScripts(ctx, _.tree, _.allow_scripts);
        if (std.mem.eql(u8, cmd_name, "patch")) return cmdPatch(ctx, "");
        return null;
    }

    fn dispatchPublish(*_, cmd_name: []const u8, ctx: CommandContext): CommandResult? {
        const empty_files: [0]PackFileEntry = std.mem.zeroes([0]PackFileEntry);
        const empty_ignores = IgnoreRuleSet{};
        if (std.mem.eql(u8, cmd_name, "publish")) return cmdPublish(ctx, _.manifest, _.config, &empty_files, empty_ignores);
        if (std.mem.eql(u8, cmd_name, "unpublish")) return cmdUnpublish(ctx, _.config);
        if (std.mem.eql(u8, cmd_name, "pack")) return cmdPack(ctx, _.manifest, &empty_files, empty_ignores);
        if (std.mem.eql(u8, cmd_name, "deprecate")) return cmdDeprecate(ctx, &_.packument);
        if (std.mem.eql(u8, cmd_name, "undeprecate")) return cmdUndeprecate(ctx, &_.packument);
        if (std.mem.eql(u8, cmd_name, "dist-tag")) return cmdDistTag(ctx, &_.packument);
        if (std.mem.eql(u8, cmd_name, "version")) return cmdVersion(ctx, &_.manifest, _.config.getBool("allow-same-version"), "");
        if (std.mem.eql(u8, cmd_name, "access")) return cmdAccess(ctx, &_.manifest);
        if (std.mem.eql(u8, cmd_name, "owner")) return cmdOwner(ctx, &_.packument);
        if (std.mem.eql(u8, cmd_name, "token")) return cmdToken(ctx, _.config);
        if (std.mem.eql(u8, cmd_name, "login")) return cmdLogin(ctx, &_.config, ctx.getArg(0));
        if (std.mem.eql(u8, cmd_name, "logout")) return cmdLogout(ctx, &_.config);
        if (std.mem.eql(u8, cmd_name, "whoami")) return cmdWhoami(ctx, _.config, _.username.slice());
        if (std.mem.eql(u8, cmd_name, "org")) return cmdOrg(ctx);
        if (std.mem.eql(u8, cmd_name, "team")) return cmdTeam(ctx);
        if (std.mem.eql(u8, cmd_name, "profile")) return cmdProfile(ctx, _.profile);
        if (std.mem.eql(u8, cmd_name, "trust")) return cmdTrust(ctx, "");
        if (std.mem.eql(u8, cmd_name, "stage")) return cmdStage(ctx, _.manifest);
        return null;
    }

    fn dispatchInfo(*_, cmd_name: []const u8, ctx: CommandContext): CommandResult? {
        const empty_advs: [0]Advisory = std.mem.zeroes([0]Advisory);
        const empty_search: [0]SearchResultObject = std.mem.zeroes([0]SearchResultObject);
        const empty_outdated: [0]OutdatedEntry = std.mem.zeroes([0]OutdatedEntry);
        if (std.mem.eql(u8, cmd_name, "view")) return cmdView(ctx, _.packument);
        if (std.mem.eql(u8, cmd_name, "search")) return cmdSearch(ctx, &empty_search);
        if (std.mem.eql(u8, cmd_name, "ls")) return cmdLs(ctx, _.tree, _.config.getBool("long"));
        if (std.mem.eql(u8, cmd_name, "ll")) return cmdLl(ctx, _.tree);
        if (std.mem.eql(u8, cmd_name, "explain")) return cmdExplain(ctx, _.tree);
        if (std.mem.eql(u8, cmd_name, "outdated")) return cmdOutdated(ctx, &empty_outdated);
        if (std.mem.eql(u8, cmd_name, "fund")) return cmdFund(ctx, _.tree);
        if (std.mem.eql(u8, cmd_name, "bugs")) return cmdBugs(ctx, _.manifest);
        if (std.mem.eql(u8, cmd_name, "docs")) return cmdDocs(ctx, _.manifest);
        if (std.mem.eql(u8, cmd_name, "repo")) return cmdRepo(ctx, _.manifest);
        if (std.mem.eql(u8, cmd_name, "ping")) return cmdPing(ctx, 18);
        if (std.mem.eql(u8, cmd_name, "doctor")) return cmdDoctor(ctx, _.node_version.slice(), true, true);
        if (std.mem.eql(u8, cmd_name, "audit")) return cmdAudit(ctx, _.tree, &empty_advs, _.config.getOrDefault("audit-level", "low"));
        if (std.mem.eql(u8, cmd_name, "diff")) return cmdDiff(ctx, _.tree, _.tree);
        if (std.mem.eql(u8, cmd_name, "query")) return cmdQuery(ctx, _.tree);
        if (std.mem.eql(u8, cmd_name, "sbom")) return cmdSbom(ctx, _.tree, _.config.getOrDefault("sbom-format", "cyclonedx"), _.config.getOrDefault("sbom-type", "library"));
        return null;
    }

    fn dispatchExec(*_, cmd_name: []const u8, ctx: CommandContext): CommandResult? {
        if (std.mem.eql(u8, cmd_name, "run")) return cmdRun(ctx, _.manifest, _.config.getBool("if-present"));
        if (std.mem.eql(u8, cmd_name, "exec")) return cmdExec(ctx, _.manifest);
        if (std.mem.eql(u8, cmd_name, "start")) return cmdStart(ctx, _.manifest);
        if (std.mem.eql(u8, cmd_name, "stop")) return cmdStop(ctx, _.manifest);
        if (std.mem.eql(u8, cmd_name, "restart")) return cmdRestart(ctx, _.manifest);
        if (std.mem.eql(u8, cmd_name, "test")) return cmdTest(ctx, _.manifest);
        if (std.mem.eql(u8, cmd_name, "explore")) return cmdExplore(ctx);
        if (std.mem.eql(u8, cmd_name, "init")) return cmdInit(ctx, _.config, _.manifest.name.slice());
        if (std.mem.eql(u8, cmd_name, "pkg")) return cmdPkg(ctx, &_.manifest);
        if (std.mem.eql(u8, cmd_name, "config")) return cmdConfig(ctx, &_.config);
        if (std.mem.eql(u8, cmd_name, "get")) return cmdGet(ctx, &_.config);
        if (std.mem.eql(u8, cmd_name, "set")) return cmdSet(ctx, &_.config);
        if (std.mem.eql(u8, cmd_name, "edit")) return cmdEdit(ctx, _.config);
        if (std.mem.eql(u8, cmd_name, "cache")) return cmdCache(ctx);
        if (std.mem.eql(u8, cmd_name, "prefix")) return cmdPrefix(ctx);
        if (std.mem.eql(u8, cmd_name, "root")) return cmdRoot(ctx);
        if (std.mem.eql(u8, cmd_name, "completion")) return cmdCompletion(ctx);
        if (std.mem.eql(u8, cmd_name, "help-search")) return cmdHelpSearch(ctx);
        if (std.mem.eql(u8, cmd_name, "help")) {
            let res = CommandResult.success("help", "npm help");
            if (ctx.arg_count > 0) {
                if (!formatCommandHelp(ctx.getArg(0), &res.output)) {
                    formatNpmUsage(&res.output);
                }
            } else {
                formatNpmUsage(&res.output);
            }
            return res;
        }
        return null;
    }

    pub fn dispatch(*_, cmd_name: []const u8, ctx: CommandContext): CommandResult {
        if (r := _.dispatchInstall(cmd_name, ctx)) return r;
        if (r := _.dispatchPublish(cmd_name, ctx)) return r;
        if (r := _.dispatchInfo(cmd_name, ctx)) return r;
        if (r := _.dispatchExec(cmd_name, ctx)) return r;
        return CommandResult.failure(cmd_name, "EUSAGE", "Unhandled command", 1);
    }
}
