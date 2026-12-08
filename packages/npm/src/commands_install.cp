// Installation, dependency mutation, reification, allow-scripts, and patch CLI commands.
// Ported from npm@12.2.3 (install, ci, update, uninstall, dedupe, find-dupes, prune, link, rebuild,
// install-test, install-ci-test, approve-scripts, deny-scripts, install-scripts, patch, reify-output, reify-finish).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    DepType,
    PackageManifest,
    CommandContext,
    CommandResult,
    AllowScriptsMode,
} from "./types.cp";
import { parsePackageSpec, isValidPackageName } from "./spec.cp";
import { parseSemVer, satisfies } from "./semver_util.cp";
import {
    ArboristTree,
    ReifyDiff,
    computeTreeDiff,
    countDeduplicableNodes,
    validateLockfile,
    checkPlatformCompat,
} from "./arborist.cp";
import {
    AllowScriptsPolicy,
    auditAllowScripts,
    formatAllowScriptsRemediation,
    planInstallLifecycle,
    planScriptExecution,
} from "./lifecycle.cp";
import { LockfileDocument, lockfileFromTree } from "./lockfile.cp";
import { analyzeUnifiedDiff } from "./tarball.cp";

// ============================================================================
// Reify Summary & Output Formatting (lib/utils/reify-output.js, reify-finish.js)
// ============================================================================

/// Formats the iconic npm install summary line:
/// e.g. "added 3 packages, removed 1 package, changed 2 packages, and audited 42 packages in 2s"
pub fn formatReifySummary(
    added: usize,
    removed: usize,
    changed: usize,
    audited: usize,
    elapsed_ms: u64,
    out: *LongStr,
) {
    out.clear();
    if (added == 0 and removed == 0 and changed == 0) {
        out.append("up to date, audited ");
        out.appendU64(audited);
        out.append(if (audited == 1) " package" else " packages");
    } else {
        let need_comma = false;
        if (added > 0) {
            out.append("added ");
            out.appendU64(added);
            out.append(if (added == 1) " package" else " packages");
            need_comma = true;
        }
        if (removed > 0) {
            if (need_comma) out.append(", ");
            out.append("removed ");
            out.appendU64(removed);
            out.append(if (removed == 1) " package" else " packages");
            need_comma = true;
        }
        if (changed > 0) {
            if (need_comma) out.append(", ");
            out.append("changed ");
            out.appendU64(changed);
            out.append(if (changed == 1) " package" else " packages");
            need_comma = true;
        }
        if (need_comma) out.append(", and ");
        out.append("audited ");
        out.appendU64(audited);
        out.append(if (audited == 1) " package" else " packages");
    }
    if (elapsed_ms > 0) {
        out.append(" in ");
        if (elapsed_ms < 1000) {
            out.appendU64(elapsed_ms);
            out.append("ms");
        } else {
            out.appendU64(elapsed_ms / 1000);
            out.appendByte('s');
        }
    }
}

/// Determines the target `DepType` from CLI save flags (`--save-dev`, `--save-optional`, `--save-peer`, `--save-bundle`).
pub fn resolveSaveDepType(ctx: CommandContext): DepType {
    if (ctx.save_dev) return .dev;
    if (ctx.save_optional) return .optional;
    if (ctx.save_peer) return .peer;
    if (ctx.save_bundle) return .bundled;
    return .prod;
}

/// Formats a saved dependency range with `save-prefix` (`^` or exact version).
pub fn formatSavedSpec(version: []const u8, save_exact: bool, prefix: []const u8, out: *SmallStr) {
    out.clear();
    if (save_exact or version.len == 0) {
        out.set(version);
        return;
    }
    if (version[0] == '^' or version[0] == '~' or version[0] == '>' or version[0] == '<' or version[0] == '=') {
        out.set(version);
        return;
    }
    out.append(if (prefix.len > 0) prefix else "^");
    out.append(version);
}

// ============================================================================
// npm install
// ============================================================================

pub fn cmdInstall(
    ctx: CommandContext,
    manifest: *PackageManifest,
    tree: *ArboristTree,
    policy: AllowScriptsPolicy,
): CommandResult {
    const dep_type = resolveSaveDepType(ctx);
    let added: usize = 0;

    let i: usize = 0;
    while (i < ctx.arg_count) {
        const raw = ctx.getArg(i);
        const spec = parsePackageSpec(raw);
        if (!spec.valid) {
            let msg = LongStr.from("Invalid package specifier: ");
            msg.append(raw);
            return CommandResult.failure("install", "EINVALIDPACKAGENAME", msg.slice(), 1);
        }

        const pkg_name = if (!spec.name.isEmpty()) spec.name.slice() else raw;
        const resolved_ver = if (spec.spec_type == .version) spec.fetch_spec.slice() else "1.0.0";

        if (!ctx.dry_run) {
            if (!ctx.no_save) {
                let save_spec = SmallStr{};
                if (spec.spec_type == .range or spec.spec_type == .alias or spec.spec_type == .git or spec.spec_type == .file or spec.spec_type == .directory) {
                    save_spec.set(if (!spec.save_spec.isEmpty()) spec.save_spec.slice() else spec.fetch_spec.slice());
                } else {
                    formatSavedSpec(resolved_ver, ctx.save_exact, "^", &save_spec);
                }
                * = manifest.addDep(pkg_name, save_spec.slice(), dep_type);
            }
            if (tree.findNodeByName(pkg_name) == null) {
                * = tree.addChildPackage(0, pkg_name, resolved_ver, dep_type, "", "");
                * = tree.addEdge(0, pkg_name, resolved_ver, dep_type);
                added += 1;
            }
        } else {
            added += 1;
        }
        i += 1;
    }

    if (!ctx.dry_run) {
        tree.resolveAllEdges();
    }

    // Check allow-scripts policy in strict mode
    if (policy.mode == .strict_allowlist and !ctx.ignore_scripts) {
        const audit_scripts = auditAllowScripts(tree.*, policy);
        if (audit_scripts.pending_count > 0) {
            let res = CommandResult.failure("install", "EALLOWSCRIPTS", "Unapproved package install scripts detected", 1);
            formatAllowScriptsRemediation(audit_scripts, &res.output);
            return res;
        }
    }

    const stats = tree.computeStats();
    let summary = LongStr{};
    formatReifySummary(added, 0, 0, stats.total_nodes, 120, &summary);
    let res = CommandResult.success("install", summary.slice());
    res.added_count = added;
    res.audited_count = stats.total_nodes;
    res.appendLine(summary.slice());
    if (ctx.dry_run) res.appendLine("(dry-run: no changes written)");
    return res;
}

// ============================================================================
// npm ci (clean-install)
// ============================================================================

pub fn cmdCi(
    ctx: CommandContext,
    manifest: PackageManifest,
    tree: ArboristTree,
    has_lockfile: bool,
): CommandResult {
    if (!has_lockfile) {
        return CommandResult.failure(
            "ci",
            "ENOLOCK",
            "The `npm ci` command can only install with an existing package-lock.json or npm-shrinkwrap.json with lockfileVersion >= 1.",
            1,
        );
    }

    const validation = validateLockfile(manifest, tree);
    if (!validation.valid) {
        let msg = LongStr.from("`npm ci` can only install packages when your package.json and package-lock.json are in sync.");
        if (validation.error_count > 0) {
            msg.append(" ");
            msg.append(validation.errors[0].slice());
        }
        return CommandResult.failure("ci", "EUSAGE", msg.slice(), 1);
    }

    const stats = tree.computeStats();
    const pkg_count = if (stats.total_nodes > 0) stats.total_nodes - 1 else 0;
    let summary = LongStr{};
    formatReifySummary(pkg_count, 0, 0, stats.total_nodes, 250, &summary);
    let res = CommandResult.success("ci", summary.slice());
    res.added_count = pkg_count;
    res.audited_count = stats.total_nodes;
    res.appendLine(summary.slice());
    if (ctx.dry_run) res.appendLine("(dry-run: lockfile verified)");
    return res;
}

// ============================================================================
// npm uninstall
// ============================================================================

pub fn cmdUninstall(
    ctx: CommandContext,
    manifest: *PackageManifest,
    tree: *ArboristTree,
): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("uninstall", "EMISSINGARG", "Must provide a package name to remove", 1);
    }

    let removed: usize = 0;
    let i: usize = 0;
    while (i < ctx.arg_count) {
        const target = ctx.getArg(i);
        if (!ctx.dry_run) {
            if (!ctx.no_save) {
                if (manifest.removeDep(target)) {
                    removed += 1;
                }
            } else if (tree.findNodeByName(target) != null) {
                removed += 1;
            }
            // Mark matching nodes as extraneous
            let n: usize = 1;
            while (n < tree.node_count) {
                if (tree.nodes[n].name.eql(target)) {
                    tree.nodes[n].is_extraneous = true;
                }
                n += 1;
            }
        } else if (manifest.findDep(target) != null or tree.findNodeByName(target) != null) {
            removed += 1;
        }
        i += 1;
    }

    const stats = tree.computeStats();
    let summary = LongStr{};
    formatReifySummary(0, removed, 0, stats.total_nodes, 80, &summary);
    let res = CommandResult.success("uninstall", summary.slice());
    res.removed_count = removed;
    res.audited_count = stats.total_nodes;
    res.appendLine(summary.slice());
    return res;
}

// ============================================================================
// npm update
// ============================================================================

pub fn cmdUpdate(
    ctx: CommandContext,
    tree: *ArboristTree,
    available_versions: []const []const u8,
): CommandResult {
    let changed: usize = 0;
    let i: usize = 1;
    while (i < tree.node_count) {
        const node = tree.nodes[i];
        let should_check = (ctx.arg_count == 0);
        if (!should_check) {
            let a: usize = 0;
            while (a < ctx.arg_count) {
                if (node.name.eql(ctx.getArg(a))) {
                    should_check = true;
                    break;
                }
                a += 1;
            }
        }
        if (should_check and available_versions.len > 0) {
            // Check if any higher compatible version exists
            const cur_sv = parseSemVer(node.version.slice());
            if (cur := cur_sv) {
                let best_v = cur;
                let best_str: []const u8 = "";
                let k: usize = 0;
                while (k < available_versions.len) {
                    if (cand := parseSemVer(available_versions[k])) {
                        if (cand.major == cur.major and
                            (cand.minor > best_v.minor or (cand.minor == best_v.minor and cand.patch > best_v.patch)))
                        {
                            best_v = cand;
                            best_str = available_versions[k];
                        }
                    }
                    k += 1;
                }
                if (best_str.len > 0) {
                    if (!ctx.dry_run) {
                        tree.nodes[i].version.set(best_str);
                    }
                    changed += 1;
                }
            }
        }
        i += 1;
    }

    const stats = tree.computeStats();
    let summary = LongStr{};
    formatReifySummary(0, 0, changed, stats.total_nodes, 140, &summary);
    let res = CommandResult.success("update", summary.slice());
    res.changed_count = changed;
    res.audited_count = stats.total_nodes;
    res.appendLine(summary.slice());
    return res;
}

// ============================================================================
// npm dedupe & npm find-dupes
// ============================================================================

pub fn cmdDedupe(ctx: CommandContext, tree: ArboristTree): CommandResult {
    const dupes = countDeduplicableNodes(tree);
    const stats = tree.computeStats();
    let summary = LongStr{};
    formatReifySummary(0, dupes, 0, stats.total_nodes, 95, &summary);
    let res = CommandResult.success("dedupe", summary.slice());
    res.removed_count = dupes;
    res.audited_count = stats.total_nodes;
    res.appendLine(summary.slice());
    if (ctx.dry_run) res.appendLine("(dry-run: deduplication simulated)");
    return res;
}

pub fn cmdFindDupes(ctx: CommandContext, tree: ArboristTree): CommandResult {
    let dry_ctx = CommandContext.init("find-dupes");
    dry_ctx.dry_run = true;
    * = ctx;
    let res = cmdDedupe(dry_ctx, tree);
    res.command.set("find-dupes");
    return res;
}

// ============================================================================
// npm prune
// ============================================================================

pub fn cmdPrune(ctx: CommandContext, tree: *ArboristTree, omit_dev: bool): CommandResult {
    let removed = tree.markExtraneous();
    if (omit_dev) {
        let i: usize = 1;
        while (i < tree.node_count) {
            if (tree.nodes[i].is_dev and !tree.nodes[i].is_extraneous) {
                if (!ctx.dry_run) tree.nodes[i].is_extraneous = true;
                removed += 1;
            }
            i += 1;
        }
    }
    const stats = tree.computeStats();
    let summary = LongStr{};
    formatReifySummary(0, removed, 0, stats.total_nodes, 60, &summary);
    let res = CommandResult.success("prune", summary.slice());
    res.removed_count = removed;
    res.audited_count = stats.total_nodes;
    res.appendLine(summary.slice());
    return res;
}

// ============================================================================
// npm link & npm rebuild
// ============================================================================

pub fn cmdLink(ctx: CommandContext, manifest: PackageManifest): CommandResult {
    let target = MedStr{};
    if (ctx.arg_count > 0) {
        target.set(ctx.getArg(0));
    } else if (!manifest.name.isEmpty()) {
        target.set(manifest.name.slice());
    } else {
        return CommandResult.failure("link", "ENOPACKAGEJSON", "No package name found to link", 1);
    }

    let line = LongStr.from(ctx.global_prefix.slice());
    line.append("/lib/node_modules/");
    line.append(target.slice());
    line.append(" -> ");
    line.append(ctx.local_prefix.slice());
    let res = CommandResult.success("link", line.slice());
    res.appendLine(line.slice());
    return res;
}

pub fn cmdRebuild(ctx: CommandContext, tree: ArboristTree): CommandResult {
    let rebuilt: usize = 0;
    let res = CommandResult.success("rebuild", "rebuilt dependencies successfully");
    let i: usize = 1;
    while (i < tree.node_count) {
        const n = tree.nodes[i];
        let match_arg = (ctx.arg_count == 0);
        if (!match_arg) {
            let a: usize = 0;
            while (a < ctx.arg_count) {
                if (n.name.eql(ctx.getArg(a))) {
                    match_arg = true;
                    break;
                }
                a += 1;
            }
        }
        if (match_arg) {
            rebuilt += 1;
            let line = LongStr.from("rebuilt ");
            line.append(n.name.slice());
            line.appendByte('@');
            line.append(n.version.slice());
            res.appendLine(line.slice());
        }
        i += 1;
    }
    res.changed_count = rebuilt;
    return res;
}

// ============================================================================
// npm install-test & npm install-ci-test
// ============================================================================

pub fn cmdInstallTest(
    ctx: CommandContext,
    manifest: *PackageManifest,
    tree: *ArboristTree,
    policy: AllowScriptsPolicy,
): CommandResult {
    let inst = cmdInstall(ctx, manifest, tree, policy);
    if (!inst.ok) {
        inst.command.set("install-test");
        return inst;
    }
    const test_plan = planScriptExecution(manifest.*, "test", ctx.local_prefix.slice(), ctx.ignore_scripts);
    inst.command.set("install-test");
    if (test_plan.count == 0) {
        inst.appendLine("No test script specified");
    } else {
        let line = LongStr.from("planned ");
        line.appendU64(test_plan.count);
        line.append(" test lifecycle step(s)");
        inst.appendLine(line.slice());
    }
    return inst;
}

pub fn cmdInstallCiTest(
    ctx: CommandContext,
    manifest: PackageManifest,
    tree: ArboristTree,
    has_lockfile: bool,
): CommandResult {
    let ci_res = cmdCi(ctx, manifest, tree, has_lockfile);
    if (!ci_res.ok) {
        ci_res.command.set("install-ci-test");
        return ci_res;
    }
    const test_plan = planScriptExecution(manifest, "test", ctx.local_prefix.slice(), ctx.ignore_scripts);
    ci_res.command.set("install-ci-test");
    if (test_plan.count > 0) {
        let line = LongStr.from("planned ");
        line.appendU64(test_plan.count);
        line.append(" test lifecycle step(s)");
        ci_res.appendLine(line.slice());
    }
    return ci_res;
}

// ============================================================================
// npm@12.2.3 Allow-Scripts Commands: approve-scripts, deny-scripts, install-scripts
// ============================================================================

pub fn cmdApproveScripts(ctx: CommandContext, policy: *AllowScriptsPolicy): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("approve-scripts", "EMISSINGARG", "Specify at least one package name to approve", 1);
    }
    let approved: usize = 0;
    let res = CommandResult.success("approve-scripts", "Approved lifecycle scripts");
    let i: usize = 0;
    while (i < ctx.arg_count) {
        const pkg = ctx.getArg(i);
        if (!ctx.dry_run) {
            if (policy.approve(pkg)) approved += 1;
        } else {
            approved += 1;
        }
        let line = LongStr.from("approved scripts for ");
        line.append(pkg);
        res.appendLine(line.slice());
        i += 1;
    }
    res.changed_count = approved;
    return res;
}

pub fn cmdDenyScripts(ctx: CommandContext, policy: *AllowScriptsPolicy): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("deny-scripts", "EMISSINGARG", "Specify at least one package name to deny", 1);
    }
    let denied: usize = 0;
    let res = CommandResult.success("deny-scripts", "Denied lifecycle scripts");
    let i: usize = 0;
    while (i < ctx.arg_count) {
        const pkg = ctx.getArg(i);
        if (!ctx.dry_run) {
            if (policy.deny(pkg)) denied += 1;
        } else {
            denied += 1;
        }
        let line = LongStr.from("denied scripts for ");
        line.append(pkg);
        res.appendLine(line.slice());
        i += 1;
    }
    res.changed_count = denied;
    return res;
}

pub fn cmdInstallScripts(ctx: CommandContext, tree: ArboristTree, policy: AllowScriptsPolicy): CommandResult {
    const audit = auditAllowScripts(tree, policy);
    let summary = LongStr.from("install-scripts: ");
    summary.appendU64(audit.approved_count);
    summary.append(" approved, ");
    summary.appendU64(audit.denied_count);
    summary.append(" denied, ");
    summary.appendU64(audit.pending_count);
    summary.append(" pending");
    let res = CommandResult.success("install-scripts", summary.slice());
    formatAllowScriptsRemediation(audit, &res.output);
    * = ctx;
    return res;
}

// ============================================================================
// npm patch (npm@12.2.3)
// ============================================================================

pub fn cmdPatch(ctx: CommandContext, diff_text: []const u8): CommandResult {
    if (ctx.arg_count == 0) {
        return CommandResult.failure("patch", "EMISSINGARG", "Usage: npm patch <package-spec>", 1);
    }
    const pkg = ctx.getArg(0);
    const patch_sum = analyzeUnifiedDiff(diff_text);
    if (diff_text.len > 0 and !patch_sum.valid) {
        return CommandResult.failure("patch", "EPATCH", "Invalid unified diff format", 1);
    }
    let summary = LongStr.from("Prepared patch for ");
    summary.append(pkg);
    if (patch_sum.valid) {
        summary.append(" (");
        summary.appendU64(patch_sum.files_changed);
        summary.append(" file(s), +");
        summary.appendU64(patch_sum.insertions);
        summary.append("/-");
        summary.appendU64(patch_sum.deletions);
        summary.appendByte(')');
    }
    let res = CommandResult.success("patch", summary.slice());
    res.appendLine(summary.slice());
    return res;
}
