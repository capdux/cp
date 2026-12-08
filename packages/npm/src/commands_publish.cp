// Registry publishing, versioning, dist-tags, access, auth, org/team, profile, trust, and stage commands.
// Ported from npm@12.2.3 (publish, unpublish, pack, deprecate, undeprecate, dist-tag, version, access,
// owner, token, login, logout, whoami, org, team, profile, trust, stage).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    AccessLevel,
    PackageManifest,
    CommandContext,
    CommandResult,
    accessLevelName,
    parseAccessLevel,
} from "./types.cp";
import { parseSemVer, incSemVer, parseReleaseType, compareSemVer } from "./semver_util.cp";
import { parsePackageSpec, isValidPackageName, isValidTagName } from "./spec.cp";
import { NpmConfig } from "./config.cp";
import {
    Packument,
    ProfileInfo,
    resolveRegistryAuth,
    buildPackageUrl,
    buildTarballUrl,
    isTrustedOidcIssuer,
} from "./registry.cp";
import { IgnoreRuleSet, PackFileEntry, resolvePackFiles, formatPackSummary } from "./tarball.cp";
import { planPublishLifecycle } from "./lifecycle.cp";

// ============================================================================
// npm publish & npm unpublish & npm pack
// ============================================================================

pub fn cmdPublish(
    ctx: CommandContext,
    manifest: PackageManifest,
    cfg: NpmConfig,
    candidates: []const PackFileEntry,
    ignores: IgnoreRuleSet,
): CommandResult {
    if (manifest.is_private) {
        return CommandResult.failure(
            "publish",
            "E403",
            "This package has been marked as private. Remove the 'private' field from package.json to publish it.",
            1,
        );
    }
    if (!isValidPackageName(manifest.name.slice())) {
        return CommandResult.failure("publish", "EINVALIDPACKAGENAME", "Invalid package name in package.json", 1);
    }
    if (parseSemVer(manifest.version.slice()) == null) {
        return CommandResult.failure("publish", "EUSAGE", "Invalid SemVer version in package.json", 1);
    }
    if (!isValidTagName(ctx.tag.slice())) {
        return CommandResult.failure("publish", "EINVALIDTAGNAME", "Tag name must not be a valid SemVer range", 1);
    }

    const reg = cfg.getRegistryForScope(manifest.scopeName());
    const auth = resolveRegistryAuth(cfg, reg);
    if (!ctx.dry_run and auth.method == .none) {
        return CommandResult.failure("publish", "ENEEDAUTH", "This command requires you to be logged in to publish.", 1);
    }

    const pack = resolvePackFiles(manifest, candidates, ignores);
    const lifecycle = planPublishLifecycle(manifest, ctx.local_prefix.slice(), ctx.ignore_scripts);

    let summary = LongStr.from("+ ");
    summary.append(manifest.name.slice());
    summary.appendByte('@');
    summary.append(manifest.version.slice());
    let res = CommandResult.success("publish", summary.slice());
    formatPackSummary(pack, &res.output);
    res.appendLine(summary.slice());
    if (lifecycle.count > 0) {
        let lc = LongStr.from("lifecycle steps planned: ");
        lc.appendU64(lifecycle.count);
        res.appendLine(lc.slice());
    }
    if (ctx.dry_run) res.appendLine("(dry-run: package not uploaded)");
    return res;
}

pub fn cmdUnpublish(ctx: CommandContext, cfg: NpmConfig): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("unpublish", "EMISSINGARG", "Usage: npm unpublish [<pkg>[@<version>]]", 1);
    }
    const raw = ctx.getArg(0);
    const spec = parsePackageSpec(raw);
    if (!spec.valid) {
        return CommandResult.failure("unpublish", "EINVALIDPACKAGENAME", "Invalid package specifier for unpublish", 1);
    }
    if (spec.spec_type != .version and !ctx.force) {
        return CommandResult.failure(
            "unpublish",
            "EUSAGE",
            "Refusing to delete entire project. Run with --force to do this.",
            1,
        );
    }
    const auth = resolveRegistryAuth(cfg, ctx.registry.slice());
    if (!ctx.dry_run and auth.method == .none) {
        return CommandResult.failure("unpublish", "ENEEDAUTH", "This command requires you to be logged in.", 1);
    }
    let summary = LongStr.from("- ");
    summary.append(raw);
    let res = CommandResult.success("unpublish", summary.slice());
    res.appendLine(summary.slice());
    return res;
}

pub fn cmdPack(
    ctx: CommandContext,
    manifest: PackageManifest,
    candidates: []const PackFileEntry,
    ignores: IgnoreRuleSet,
): CommandResult {
    const pack = resolvePackFiles(manifest, candidates, ignores);
    let res = CommandResult.success("pack", pack.filename.slice());
    formatPackSummary(pack, &res.output);
    res.appendLine(pack.filename.slice());
    * = ctx;
    return res;
}

// ============================================================================
// npm deprecate & npm undeprecate
// ============================================================================

pub fn cmdDeprecate(ctx: CommandContext, packument: *Packument): CommandResult {
    if (ctx.arg_count < 2) {
        return CommandResult.failure("deprecate", "EMISSINGARG", "Usage: npm deprecate <pkg>[@<version>] <message>", 1);
    }
    const raw = ctx.getArg(0);
    const message = ctx.getArg(1);
    const spec = parsePackageSpec(raw);
    if (!spec.valid) {
        return CommandResult.failure("deprecate", "EINVALIDPACKAGENAME", "Invalid package specifier", 1);
    }

    let updated: usize = 0;
    let i: usize = 0;
    while (i < packument.version_count) {
        if (spec.raw_spec.isEmpty() or packument.versions[i].version.eql(spec.fetch_spec.slice())) {
            if (!ctx.dry_run) packument.versions[i].deprecated.set(message);
            updated += 1;
        }
        i += 1;
    }

    let summary = LongStr.from("Updated deprecation notice on ");
    summary.appendU64(updated);
    summary.append(" version(s)");
    let res = CommandResult.success("deprecate", summary.slice());
    res.changed_count = updated;
    res.appendLine(summary.slice());
    return res;
}

pub fn cmdUndeprecate(ctx: CommandContext, packument: *Packument): CommandResult {
    if (ctx.arg_count < 1) {
        return CommandResult.failure("undeprecate", "EMISSINGARG", "Usage: npm undeprecate <pkg>[@<version>]", 1);
    }
    let copy_ctx = CommandContext.init("undeprecate");
    copy_ctx.dry_run = ctx.dry_run;
    * = copy_ctx.addArg(ctx.getArg(0));
    * = copy_ctx.addArg("");
    let res = cmdDeprecate(copy_ctx, packument);
    res.command.set("undeprecate");
    return res;
}

// ============================================================================
// npm dist-tag (add / rm / ls)
// ============================================================================

pub fn cmdDistTag(ctx: CommandContext, packument: *Packument): CommandResult {
    const sub = if (ctx.arg_count > 0) ctx.getArg(0) else "ls";

    if (std.mem.eql(u8, sub, "ls") or std.mem.eql(u8, sub, "list")) {
        let res = CommandResult.success("dist-tag", "Listed dist-tags");
        let i: usize = 0;
        while (i < packument.dist_tag_count) {
            let line = LongStr.from(packument.dist_tags[i].tag.slice());
            line.append(": ");
            line.append(packument.dist_tags[i].version.slice());
            res.appendLine(line.slice());
            i += 1;
        }
        return res;
    }

    if (std.mem.eql(u8, sub, "add")) {
        if (ctx.arg_count < 3) {
            return CommandResult.failure("dist-tag", "EMISSINGARG", "Usage: npm dist-tag add <pkg>@<version> <tag>", 1);
        }
        const spec = parsePackageSpec(ctx.getArg(1));
        const tag = ctx.getArg(2);
        if (!isValidTagName(tag)) {
            return CommandResult.failure("dist-tag", "EINVALIDTAGNAME", "Tag name must not be a valid SemVer range", 1);
        }
        if (!ctx.dry_run) {
            * = packument.setDistTag(tag, spec.fetch_spec.slice());
        }
        let msg = LongStr.from("+");
        msg.append(tag);
        msg.append(": ");
        msg.append(packument.name.slice());
        msg.appendByte('@');
        msg.append(spec.fetch_spec.slice());
        let res = CommandResult.success("dist-tag", msg.slice());
        res.appendLine(msg.slice());
        return res;
    }

    if (std.mem.eql(u8, sub, "rm") or std.mem.eql(u8, sub, "remove")) {
        if (ctx.arg_count < 3) {
            return CommandResult.failure("dist-tag", "EMISSINGARG", "Usage: npm dist-tag rm <pkg> <tag>", 1);
        }
        const tag = ctx.getArg(2);
        if (std.mem.eql(u8, tag, "latest")) {
            return CommandResult.failure("dist-tag", "EUSAGE", "Cannot remove the 'latest' dist-tag", 1);
        }
        if (!ctx.dry_run) {
            if (!packument.removeDistTag(tag)) {
                return CommandResult.failure("dist-tag", "E404", "dist-tag not found", 1);
            }
        }
        let msg = LongStr.from("-");
        msg.append(tag);
        msg.append(": ");
        msg.append(packument.name.slice());
        let res = CommandResult.success("dist-tag", msg.slice());
        res.appendLine(msg.slice());
        return res;
    }

    return CommandResult.failure("dist-tag", "EUSAGE", "Unknown dist-tag subcommand (expected add, rm, or ls)", 1);
}

// ============================================================================
// npm version
// ============================================================================

pub fn cmdVersion(ctx: CommandContext, manifest: *PackageManifest, allow_same: bool, preid: []const u8): CommandResult {
    if (ctx.arg_count == 0) {
        let res = CommandResult.success("version", manifest.version.slice());
        let line = LongStr.from("{ \"");
        line.append(manifest.name.slice());
        line.append("\": \"");
        line.append(manifest.version.slice());
        line.append("\", \"npm\": \"12.2.3\" }");
        res.appendLine(line.slice());
        return res;
    }

    const arg = ctx.getArg(0);
    const cur = parseSemVer(manifest.version.slice()) orelse {
        return CommandResult.failure("version", "EUSAGE", "Current package.json version is not valid SemVer", 1);
    };

    let next_ver = cur;
    if (rel := parseReleaseType(arg)) {
        next_ver = incSemVer(cur, rel, preid);
    } else if (explicit := parseSemVer(arg)) {
        if (!allow_same and compareSemVer(explicit, cur) == 0) {
            return CommandResult.failure("version", "EUSAGE", "Version not changed (pass --allow-same-version to force)", 1);
        }
        next_ver = explicit;
    } else {
        return CommandResult.failure("version", "EUSAGE", "Invalid version argument (expected SemVer or major|minor|patch|pre*)", 1);
    }

    let formatted = SmallStr{};
    next_ver.format(&formatted);
    if (!ctx.dry_run) {
        manifest.version = formatted;
    }
    let out_line = LongStr.from("v");
    out_line.append(formatted.slice());
    let res = CommandResult.success("version", out_line.slice());
    res.changed_count = 1;
    res.appendLine(out_line.slice());
    return res;
}

// ============================================================================
// npm access, owner, token, login, logout, whoami, org, team, profile, trust, stage
// ============================================================================

pub fn cmdAccess(ctx: CommandContext, manifest: *PackageManifest): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("access", "EMISSINGARG", "Usage: npm access <list|get|set|grant|revoke> ...", 1);
    }
    const sub = ctx.getArg(0);
    if (std.mem.eql(u8, sub, "get")) {
        const line = accessLevelName(manifest.publish_config.access);
        let res = CommandResult.success("access", line);
        res.appendLine(line);
        return res;
    }
    if (std.mem.eql(u8, sub, "set")) {
        if (ctx.arg_count < 2) {
            return CommandResult.failure("access", "EMISSINGARG", "Usage: npm access set status=<public|private> [<pkg>]", 1);
        }
        const spec = ctx.getArg(1);
        if (std.mem.indexOf(u8, spec, "private") != null or std.mem.indexOf(u8, spec, "restricted") != null) {
            if (!ctx.dry_run) manifest.publish_config.access = .restricted;
        } else {
            if (!ctx.dry_run) manifest.publish_config.access = .public_access;
        }
        let res = CommandResult.success("access", "Updated package access policy");
        res.appendLine(accessLevelName(manifest.publish_config.access));
        return res;
    }
    if (std.mem.eql(u8, sub, "list") or std.mem.eql(u8, sub, "grant") or std.mem.eql(u8, sub, "revoke")) {
        let msg = LongStr.from("access ");
        msg.append(sub);
        msg.append(" processed for ");
        msg.append(manifest.name.slice());
        let res = CommandResult.success("access", msg.slice());
        res.appendLine(msg.slice());
        return res;
    }
    return CommandResult.failure("access", "EUSAGE", "Unknown access subcommand", 1);
}

pub fn cmdOwner(ctx: CommandContext, packument: *Packument): CommandResult {
    const sub = if (ctx.arg_count > 0) ctx.getArg(0) else "ls";
    if (std.mem.eql(u8, sub, "ls")) {
        let res = CommandResult.success("owner", "Listed package maintainers");
        let i: usize = 0;
        while (i < packument.maintainer_count) {
            res.appendLine(packument.maintainers[i].slice());
            i += 1;
        }
        return res;
    }
    if (std.mem.eql(u8, sub, "add")) {
        if (ctx.arg_count < 2) return CommandResult.failure("owner", "EMISSINGARG", "Usage: npm owner add <user> [<pkg>]", 1);
        const user = ctx.getArg(1);
        if (!ctx.dry_run) * = packument.addMaintainer(user);
        let msg = LongStr.from("+ ");
        msg.append(user);
        msg.append(" (");
        msg.append(packument.name.slice());
        msg.appendByte(')');
        let res = CommandResult.success("owner", msg.slice());
        res.appendLine(msg.slice());
        return res;
    }
    if (std.mem.eql(u8, sub, "rm")) {
        if (ctx.arg_count < 2) return CommandResult.failure("owner", "EMISSINGARG", "Usage: npm owner rm <user> [<pkg>]", 1);
        const user = ctx.getArg(1);
        let msg = LongStr.from("- ");
        msg.append(user);
        msg.append(" (");
        msg.append(packument.name.slice());
        msg.appendByte(')');
        let res = CommandResult.success("owner", msg.slice());
        res.appendLine(msg.slice());
        return res;
    }
    return CommandResult.failure("owner", "EUSAGE", "Unknown owner subcommand (expected add, rm, or ls)", 1);
}

pub fn cmdLogin(ctx: CommandContext, cfg: *NpmConfig, token: []const u8): CommandResult {
    if (token.len == 0) {
        return CommandResult.failure("login", "ENEEDAUTH", "Authentication token is required", 1);
    }
    if (!ctx.dry_run) {
        * = cfg.set("_authToken", token);
    }
    let msg = LongStr.from("Logged in on ");
    msg.append(ctx.registry.slice());
    let res = CommandResult.success("login", msg.slice());
    res.appendLine(msg.slice());
    return res;
}

pub fn cmdLogout(ctx: CommandContext, cfg: *NpmConfig): CommandResult {
    if (!ctx.dry_run) {
        * = cfg.delete("_authToken");
    }
    let msg = LongStr.from("Logged out from ");
    msg.append(ctx.registry.slice());
    let res = CommandResult.success("logout", msg.slice());
    res.appendLine(msg.slice());
    return res;
}

pub fn cmdWhoami(ctx: CommandContext, cfg: NpmConfig, username: []const u8): CommandResult {
    const auth = resolveRegistryAuth(cfg, ctx.registry.slice());
    if (auth.method == .none and username.len == 0) {
        return CommandResult.failure("whoami", "ENEEDAUTH", "This command requires you to be logged in.", 1);
    }
    const name = if (username.len > 0) username else "authenticated-user";
    let res = CommandResult.success("whoami", name);
    res.appendLine(name);
    return res;
}

pub fn cmdToken(ctx: CommandContext, cfg: NpmConfig): CommandResult {
    const auth = resolveRegistryAuth(cfg, ctx.registry.slice());
    if (auth.method == .none) {
        return CommandResult.failure("token", "ENEEDAUTH", "This command requires you to be logged in.", 1);
    }
    const sub = if (ctx.arg_count > 0) ctx.getArg(0) else "list";
    if (std.mem.eql(u8, sub, "list") or std.mem.eql(u8, sub, "create") or std.mem.eql(u8, sub, "revoke")) {
        let msg = LongStr.from("token ");
        msg.append(sub);
        msg.append(" completed");
        let res = CommandResult.success("token", msg.slice());
        res.appendLine(msg.slice());
        return res;
    }
    return CommandResult.failure("token", "EUSAGE", "Usage: npm token <list|create|revoke>", 1);
}

pub fn cmdOrg(ctx: CommandContext): CommandResult {
    const sub = if (ctx.arg_count > 0) ctx.getArg(0) else "ls";
    if (std.mem.eql(u8, sub, "set") or std.mem.eql(u8, sub, "rm") or std.mem.eql(u8, sub, "ls")) {
        let msg = LongStr.from("org ");
        msg.append(sub);
        msg.append(" completed");
        let res = CommandResult.success("org", msg.slice());
        res.appendLine(msg.slice());
        return res;
    }
    return CommandResult.failure("org", "EUSAGE", "Usage: npm org <set|rm|ls> <orgname> [<username>] [<role>]", 1);
}

pub fn cmdTeam(ctx: CommandContext): CommandResult {
    const sub = if (ctx.arg_count > 0) ctx.getArg(0) else "ls";
    if (std.mem.eql(u8, sub, "create") or std.mem.eql(u8, sub, "destroy") or
        std.mem.eql(u8, sub, "add") or std.mem.eql(u8, sub, "rm") or std.mem.eql(u8, sub, "ls"))
    {
        let msg = LongStr.from("team ");
        msg.append(sub);
        msg.append(" completed");
        let res = CommandResult.success("team", msg.slice());
        res.appendLine(msg.slice());
        return res;
    }
    return CommandResult.failure("team", "EUSAGE", "Usage: npm team <create|destroy|add|rm|ls> <scope:team> [<user>]", 1);
}

pub fn cmdProfile(ctx: CommandContext, profile: ProfileInfo): CommandResult {
    const sub = if (ctx.arg_count > 0) ctx.getArg(0) else "get";
    if (std.mem.eql(u8, sub, "get")) {
        let res = CommandResult.success("profile", profile.name.slice());
        let line = LongStr.from("name: ");
        line.append(profile.name.slice());
        line.append("\nemail: ");
        line.append(profile.email.slice());
        line.append("\ntfa: ");
        line.append(profile.tfa_mode.slice());
        res.appendLine(line.slice());
        return res;
    }
    if (std.mem.eql(u8, sub, "set") or std.mem.eql(u8, sub, "enable-2fa") or std.mem.eql(u8, sub, "disable-2fa")) {
        let msg = LongStr.from("profile ");
        msg.append(sub);
        msg.append(" updated");
        let res = CommandResult.success("profile", msg.slice());
        res.appendLine(msg.slice());
        return res;
    }
    return CommandResult.failure("profile", "EUSAGE", "Usage: npm profile <get|set|enable-2fa|disable-2fa>", 1);
}

/// npm trust (npm@12.2.3 OIDC trusted publisher management).
pub fn cmdTrust(ctx: CommandContext, issuer: []const u8): CommandResult {
    const sub = if (ctx.arg_count > 0) ctx.getArg(0) else "list";
    if (std.mem.eql(u8, sub, "github") or std.mem.eql(u8, sub, "gitlab")) {
        if (issuer.len > 0 and !isTrustedOidcIssuer(issuer)) {
            return CommandResult.failure("trust", "E403", "Untrusted OIDC issuer URL", 1);
        }
        let msg = LongStr.from("Configured trusted publisher for ");
        msg.append(sub);
        let res = CommandResult.success("trust", msg.slice());
        res.appendLine(msg.slice());
        return res;
    }
    if (std.mem.eql(u8, sub, "list") or std.mem.eql(u8, sub, "revoke")) {
        let msg = LongStr.from("trust ");
        msg.append(sub);
        msg.append(" completed");
        let res = CommandResult.success("trust", msg.slice());
        res.appendLine(msg.slice());
        return res;
    }
    return CommandResult.failure("trust", "EUSAGE", "Usage: npm trust <github|gitlab|list|revoke>", 1);
}

/// npm stage (npm@12.2.3 staged publishing workflow).
pub fn cmdStage(ctx: CommandContext, manifest: PackageManifest): CommandResult {
    if (manifest.name.isEmpty() or manifest.version.isEmpty()) {
        return CommandResult.failure("stage", "ENOPACKAGEJSON", "Valid package.json required for npm stage", 1);
    }
    let msg = LongStr.from("Staged ");
    msg.append(manifest.name.slice());
    msg.appendByte('@');
    msg.append(manifest.version.slice());
    let res = CommandResult.success("stage", msg.slice());
    res.appendLine(msg.slice());
    * = ctx;
    return res;
}
