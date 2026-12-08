// Inspection, tree visualization, search, outdated, fund, doctor, audit, diff, query, and SBOM commands.
// Ported from npm@12.2.3 (view, search, ls, ll, explain, outdated, fund, bugs, docs, repo, ping, doctor, audit, diff, query, sbom).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    Severity,
    OutputFormat,
    PackageManifest,
    CommandContext,
    CommandResult,
    NPM_VERSION,
    parseSeverityName,
} from "./types.cp";
import { parseSemVer, compareSemVer } from "./semver_util.cp";
import { Packument, SearchResultObject, buildPingUrl } from "./registry.cp";
import { ArboristTree, computeTreeDiff, explainDep } from "./arborist.cp";
import { Advisory, evaluateAudit, formatAuditSummary, verifyTreeSignatures } from "./audit.cp";
import { SbomFormat, SbomPackageType, generateSbom, formatCycloneDxJson, formatSpdxJson, parseSbomFormat, parseSbomPackageType } from "./sbom.cp";
import { executeQuery, formatQueryJson } from "./query.cp";
import { formatTreePrefix, validateNodeEngine } from "./utils.cp";
import { TableBuilder, formatSearchResults } from "./display.cp";

// ============================================================================
// npm view (info / show)
// ============================================================================

pub fn cmdView(ctx: CommandContext, packument: Packument): CommandResult {
    const field = if (ctx.arg_count >= 2) ctx.getArg(1) else "";
    const latest = packument.getDistTag("latest") orelse (if (packument.version_count > 0) packument.versions[0].version.slice() else "");

    if (std.mem.eql(u8, field, "version")) {
        let res = CommandResult.success("view", latest);
        res.appendLine(latest);
        return res;
    }
    if (std.mem.eql(u8, field, "description")) {
        let res = CommandResult.success("view", packument.description.slice());
        res.appendLine(packument.description.slice());
        return res;
    }
    if (std.mem.eql(u8, field, "license")) {
        let res = CommandResult.success("view", packument.license.slice());
        res.appendLine(packument.license.slice());
        return res;
    }
    if (std.mem.eql(u8, field, "homepage")) {
        let res = CommandResult.success("view", packument.homepage.slice());
        res.appendLine(packument.homepage.slice());
        return res;
    }
    if (std.mem.eql(u8, field, "versions")) {
        let res = CommandResult.success("view", "Listed versions");
        let i: usize = 0;
        while (i < packument.version_count) {
            res.appendLine(packument.versions[i].version.slice());
            i += 1;
        }
        return res;
    }
    if (std.mem.eql(u8, field, "dist-tags")) {
        let res = CommandResult.success("view", "Listed dist-tags");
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

    let hdr = LongStr.from(packument.name.slice());
    hdr.appendByte('@');
    hdr.append(latest);
    if (!packument.license.isEmpty()) {
        hdr.append(" | ");
        hdr.append(packument.license.slice());
    }
    let res = CommandResult.success("view", hdr.slice());
    res.appendLine(hdr.slice());
    if (!packument.description.isEmpty()) res.appendLine(packument.description.slice());
    if (!packument.homepage.isEmpty()) res.appendLine(packument.homepage.slice());
    return res;
}

// ============================================================================
// npm search
// ============================================================================

pub fn cmdSearch(ctx: CommandContext, results: []const SearchResultObject): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("search", "EMISSINGARG", "Usage: npm search <search term>", 1);
    }
    let summary = LongStr.from("Found ");
    summary.appendU64(results.len);
    summary.append(" package(s)");
    let res = CommandResult.success("search", summary.slice());
    if (results.len == 0) {
        res.appendLine("No matches found");
    } else {
        formatSearchResults(results, ctx.output_format, &res.output);
    }
    return res;
}

// ============================================================================
// npm ls & npm ll
// ============================================================================

pub fn cmdLs(ctx: CommandContext, tree: ArboristTree, long_mode: bool): CommandResult {
    let res = CommandResult.success(if (long_mode) "ll" else "ls", "Listed dependency tree");
    if (tree.node_count == 0) return res;

    const root = tree.nodes[0];
    let root_line = LongStr.from(root.name.slice());
    root_line.appendByte('@');
    root_line.append(root.version.slice());
    if (long_mode and !ctx.local_prefix.isEmpty()) {
        root_line.appendByte(' ');
        root_line.append(ctx.local_prefix.slice());
    }
    res.appendLine(root_line.slice());

    const max_depth: u32 = if (ctx.depth >= 0) @intCast(ctx.depth) else 999;
    let i: usize = 1;
    while (i < tree.node_count) {
        const n = tree.nodes[i];
        if (n.depth <= max_depth) {
            let pfx = SmallStr{};
            formatTreePrefix(n.depth, i + 1 == tree.node_count, &pfx);
            let line = LongStr.from(pfx.slice());
            line.append(n.name.slice());
            line.appendByte('@');
            line.append(n.version.slice());
            if (n.is_extraneous) line.append(" extraneous");
            if (long_mode and !n.location.isEmpty()) {
                line.append(" (");
                line.append(n.location.slice());
                line.appendByte(')');
            }
            res.appendLine(line.slice());
        }
        i += 1;
    }
    return res;
}

pub fn cmdLl(ctx: CommandContext, tree: ArboristTree): CommandResult {
    return cmdLs(ctx, tree, true);
}

// ============================================================================
// npm explain (why)
// ============================================================================

pub fn cmdExplain(ctx: CommandContext, tree: ArboristTree): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("explain", "EMISSINGARG", "Usage: npm explain <package-spec>", 1);
    }
    const target = ctx.getArg(0);
    let res = CommandResult.success("explain", target);
    if (!explainDep(tree, target, &res.output)) {
        return CommandResult.failure("explain", "E404", "No dependencies found matching query", 1);
    }
    return res;
}

// ============================================================================
// npm outdated
// ============================================================================

pub struct OutdatedEntry {
    pub name: MedStr = MedStr{},
    pub current: SmallStr = SmallStr{},
    pub wanted: SmallStr = SmallStr{},
    pub latest: SmallStr = SmallStr{},
    pub dependent: MedStr = MedStr{},
}

pub fn cmdOutdated(ctx: CommandContext, entries: []const OutdatedEntry): CommandResult {
    let summary = LongStr.from("Found ");
    summary.appendU64(entries.len);
    summary.append(" outdated package(s)");
    let res = CommandResult.success("outdated", summary.slice());
    if (entries.len > 0) {
        res.exit_code = 1; // npm outdated exits 1 when outdated packages exist
        let tbl = TableBuilder{};
        const hdrs: [5][]const u8 = .{ "Package", "Current", "Wanted", "Latest", "Dependent" };
        tbl.setHeaders(&hdrs);
        let i: usize = 0;
        while (i < entries.len) {
            const e = entries[i];
            const cols: [5][]const u8 = .{
                e.name.slice(),
                e.current.slice(),
                e.wanted.slice(),
                e.latest.slice(),
                e.dependent.slice(),
            };
            * = tbl.addRow(&cols);
            i += 1;
        }
        tbl.render(&res.output);
    }
    * = ctx;
    return res;
}

// ============================================================================
// npm fund
// ============================================================================

pub fn cmdFund(ctx: CommandContext, tree: ArboristTree): CommandResult {
    let funded: usize = 0;
    let res = CommandResult.success("fund", "Checked funding info");
    let i: usize = 1;
    while (i < tree.node_count) {
        if (!tree.nodes[i].funding_url.isEmpty()) {
            funded += 1;
            let line = LongStr.from(tree.nodes[i].name.slice());
            line.append(": ");
            line.append(tree.nodes[i].funding_url.slice());
            res.appendLine(line.slice());
        }
        i += 1;
    }
    let sum = LongStr{};
    sum.appendU64(funded);
    sum.append(" package(s) are looking for funding");
    res.summary = sum;
    if (funded == 0) res.appendLine("No funding information found.");
    * = ctx;
    return res;
}

// ============================================================================
// npm bugs, npm docs, npm repo (package-url-cmd.js)
// ============================================================================

pub fn resolvePackageUrl(manifest: PackageManifest, kind: []const u8, out: *LongStr): bool {
    out.clear();
    if (std.mem.eql(u8, kind, "bugs")) {
        if (!manifest.bugs_url.isEmpty()) {
            out.set(manifest.bugs_url.slice());
            return true;
        }
    } else if (std.mem.eql(u8, kind, "docs")) {
        if (!manifest.homepage.isEmpty()) {
            out.set(manifest.homepage.slice());
            return true;
        }
    } else if (std.mem.eql(u8, kind, "repo")) {
        if (!manifest.repository.url.isEmpty()) {
            out.set(manifest.repository.url.slice());
            return true;
        }
    }
    if (!manifest.name.isEmpty()) {
        out.set("https://www.npmjs.com/package/");
        out.append(manifest.name.slice());
        return true;
    }
    return false;
}

pub fn cmdBugs(ctx: CommandContext, manifest: PackageManifest): CommandResult {
    let url = LongStr{};
    if (!resolvePackageUrl(manifest, "bugs", &url)) {
        return CommandResult.failure("bugs", "E404", "No bugs URL found", 1);
    }
    let res = CommandResult.success("bugs", url.slice());
    res.appendLine(url.slice());
    * = ctx;
    return res;
}

pub fn cmdDocs(ctx: CommandContext, manifest: PackageManifest): CommandResult {
    let url = LongStr{};
    if (!resolvePackageUrl(manifest, "docs", &url)) {
        return CommandResult.failure("docs", "E404", "No docs URL found", 1);
    }
    let res = CommandResult.success("docs", url.slice());
    res.appendLine(url.slice());
    * = ctx;
    return res;
}

pub fn cmdRepo(ctx: CommandContext, manifest: PackageManifest): CommandResult {
    let url = LongStr{};
    if (!resolvePackageUrl(manifest, "repo", &url)) {
        return CommandResult.failure("repo", "E404", "No repository URL found", 1);
    }
    let res = CommandResult.success("repo", url.slice());
    res.appendLine(url.slice());
    * = ctx;
    return res;
}

// ============================================================================
// npm ping & npm doctor
// ============================================================================

pub fn cmdPing(ctx: CommandContext, rtt_ms: u64): CommandResult {
    let url = LongStr{};
    buildPingUrl(ctx.registry.slice(), &url);
    let summary = LongStr.from("PING ");
    summary.append(ctx.registry.slice());
    summary.append(" -> PONG ");
    summary.appendU64(rtt_ms);
    summary.append("ms");
    let res = CommandResult.success("ping", summary.slice());
    res.elapsed_ms = rtt_ms;
    res.appendLine(summary.slice());
    return res;
}

pub struct DoctorCheck {
    pub name: SmallStr = SmallStr{},
    pub ok: bool = true,
    pub detail: MedStr = MedStr{},
}

pub fn cmdDoctor(ctx: CommandContext, node_version: []const u8, git_available: bool, cache_ok: bool): CommandResult {
    const eng = validateNodeEngine(node_version, "");
    let checks: [5]DoctorCheck = std.mem.zeroes([5]DoctorCheck);
    checks[0] = DoctorCheck{ .name = SmallStr.from("npm ping"), .ok = !ctx.offline, .detail = MedStr.from(if (ctx.offline) "offline" else "ok") };
    checks[1] = DoctorCheck{ .name = SmallStr.from("npm -v"), .ok = true, .detail = MedStr.from(NPM_VERSION) };
    checks[2] = DoctorCheck{ .name = SmallStr.from("node -v"), .ok = eng.supported, .detail = MedStr.from(node_version) };
    checks[3] = DoctorCheck{ .name = SmallStr.from("git"), .ok = git_available, .detail = MedStr.from(if (git_available) "ok" else "not found") };
    checks[4] = DoctorCheck{ .name = SmallStr.from("cache"), .ok = cache_ok, .detail = MedStr.from(if (cache_ok) "verified" else "needs verify") };

    let all_ok = true;
    let tbl = TableBuilder{};
    const hdrs: [3][]const u8 = .{ "Check", "Value", "Recommendation" };
    tbl.setHeaders(&hdrs);
    let i: usize = 0;
    while (i < 5) {
        if (!checks[i].ok) all_ok = false;
        const rec: []const u8 = if (checks[i].ok) "ok" else "check configuration";
        const cols: [3][]const u8 = .{ checks[i].name.slice(), checks[i].detail.slice(), rec };
        * = tbl.addRow(&cols);
        i += 1;
    }

    let res = if (all_ok)
        CommandResult.success("doctor", "All doctor checks passed")
    else
        CommandResult.failure("doctor", "EUSAGE", "Some doctor checks failed", 1);
    tbl.render(&res.output);
    return res;
}

// ============================================================================
// npm audit, npm diff, npm query, npm sbom
// ============================================================================

pub fn cmdAudit(
    ctx: CommandContext,
    tree: ArboristTree,
    advisories: []const Advisory,
    audit_level_str: []const u8,
): CommandResult {
    if (ctx.arg_count > 0 and std.mem.eql(u8, ctx.getArg(0), "signatures")) {
        const sigs = verifyTreeSignatures(tree);
        let msg = LongStr.from("audited ");
        msg.appendU64(sigs.total_checked);
        msg.append(" packages: ");
        msg.appendU64(sigs.verified_signatures);
        msg.append(" verified, ");
        msg.appendU64(sigs.invalid_count);
        msg.append(" invalid");
        let res = if (sigs.invalid_count == 0)
            CommandResult.success("audit", msg.slice())
        else
            CommandResult.failure("audit", "EINTEGRITY", msg.slice(), 1);
        res.appendLine(msg.slice());
        return res;
    }

    const report = evaluateAudit(tree, advisories, false);
    const level = parseSeverityName(audit_level_str);
    const failed = report.shouldFail(level);

    let res = if (failed)
        CommandResult.failure("audit", "EAUDIT", "Vulnerabilities found meeting audit-level threshold", 1)
    else
        CommandResult.success("audit", "Audit completed");
    formatAuditSummary(report, &res.output);
    res.audited_count = report.metadata.total_deps;
    return res;
}

pub fn cmdDiff(ctx: CommandContext, actual: ArboristTree, ideal: ArboristTree): CommandResult {
    const diff = computeTreeDiff(actual, ideal);
    let summary = LongStr.from("diff: +");
    summary.appendU64(diff.added);
    summary.append(" -");
    summary.appendU64(diff.removed);
    summary.append(" ~");
    summary.appendU64(diff.changed);
    let res = CommandResult.success("diff", summary.slice());
    res.added_count = diff.added;
    res.removed_count = diff.removed;
    res.changed_count = diff.changed;
    res.appendLine(summary.slice());
    * = ctx;
    return res;
}

pub fn cmdQuery(ctx: CommandContext, tree: ArboristTree): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("query", "EMISSINGARG", "Usage: npm query <selector>", 1);
    }
    const qres = executeQuery(tree, ctx.getArg(0));
    if (!qres.valid) {
        return CommandResult.failure("query", "EQUERY", qres.error_msg.slice(), 1);
    }
    let summary = LongStr.from("Matched ");
    summary.appendU64(qres.count);
    summary.append(" node(s)");
    let res = CommandResult.success("query", summary.slice());
    formatQueryJson(tree, qres, &res.output);
    return res;
}

pub fn cmdSbom(ctx: CommandContext, tree: ArboristTree, format_str: []const u8, pkg_type_str: []const u8): CommandResult {
    const fmt = parseSbomFormat(format_str) orelse {
        return CommandResult.failure("sbom", "ESBOM", "Unsupported --sbom-format (expected cyclonedx or spdx)", 1);
    };
    const ptype = parseSbomPackageType(pkg_type_str) orelse .library;
    const doc = generateSbom(tree, fmt, ptype, ctx.package_lock_only);
    let res = CommandResult.success("sbom", "Generated SBOM document");
    if (fmt == .cyclonedx) {
        formatCycloneDxJson(doc, &res.output);
    } else {
        formatSpdxJson(doc, &res.output);
    }
    return res;
}
