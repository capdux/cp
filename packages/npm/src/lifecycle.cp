// Lifecycle scripts, pre/post hooks, env var builder, and npm@12.2.3 allow-scripts security policy.
// Ported from npm@12.2.3 (lib/lifecycle-cmd.js, lib/utils/allow-scripts-*.js, check-allow-scripts.js, resolve-allow-scripts.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    PathStr,
    HugeStr,
    AllowScriptsMode,
    PackageManifest,
    LifecycleStage,
    lifecycleStageName,
} from "./types.cp";
import { ArboristTree } from "./arborist.cp";

pub const MAX_HOOK_STEPS: usize = 12;
pub const MAX_ENV_VARS: usize = 32;
pub const MAX_ALLOW_SCRIPTS_ENTRIES: usize = 64;

pub struct ScriptStep {
    pub event: SmallStr = SmallStr{},
    pub command: LongStr = LongStr{},
    pub package_name: MedStr = MedStr{},
    pub package_version: SmallStr = SmallStr{},
    pub cwd: PathStr = PathStr{},
}

pub struct ScriptPlan {
    pub steps: [MAX_HOOK_STEPS]ScriptStep = std.mem.zeroes([MAX_HOOK_STEPS]ScriptStep),
    pub count: usize = 0,
    pub skipped_count: usize = 0,
    pub blocked_by_policy: bool = false,

    pub fn addStep(*_, event: []const u8, cmd: []const u8, pkg: []const u8, ver: []const u8, cwd: []const u8): bool {
        if (_.count >= MAX_HOOK_STEPS) return false;
        let s = ScriptStep{};
        s.event.set(event);
        s.command.set(cmd);
        s.package_name.set(pkg);
        s.package_version.set(ver);
        s.cwd.set(cwd);
        _.steps[_.count] = s;
        _.count += 1;
        return true;
    }
}

pub struct ScriptEnvVar {
    pub key: SmallStr = SmallStr{},
    pub value: LongStr = LongStr{},
}

pub struct ScriptEnv {
    pub vars: [MAX_ENV_VARS]ScriptEnvVar = std.mem.zeroes([MAX_ENV_VARS]ScriptEnvVar),
    pub count: usize = 0,

    pub fn set(*_, key: []const u8, val: []const u8): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.vars[i].key.eql(key)) {
                _.vars[i].value.set(val);
                return true;
            }
            i += 1;
        }
        if (_.count >= MAX_ENV_VARS) return false;
        let v = ScriptEnvVar{};
        v.key.set(key);
        v.value.set(val);
        _.vars[_.count] = v;
        _.count += 1;
        return true;
    }

    pub fn get(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.count) {
            if (_.vars[i].key.eql(key)) return _.vars[i].value.slice();
            i += 1;
        }
        return null;
    }
}

/// Checks whether a script name is a built-in npm lifecycle event.
pub fn isBuiltinLifecycleEvent(name: []const u8): bool {
    const events: [28][]const u8 = .{
        "preinstall",   "install",       "postinstall",
        "prepublish",   "preprepare",    "prepare",      "postprepare",
        "prepublishOnly", "prepack",     "postpack",
        "publish",      "postpublish",   "preversion",   "version",
        "postversion",  "pretest",       "test",         "posttest",
        "prestart",     "start",         "poststart",    "prestop",
        "stop",         "poststop",      "prerestart",   "restart",
        "postrestart",  "dependencies",
    };
    let i: usize = 0;
    while (i < events.len) {
        if (std.mem.eql(u8, events[i], name)) return true;
        i += 1;
    }
    return false;
}

/// Expands a script name into its ordered `[pre<name>, <name>, post<name>]` execution plan
/// (plus special `restart` -> `prerestart`, `prestop`, `stop`, `poststop`, `restart`, `prestart`, `start`, `poststart`, `postrestart`).
pub fn planScriptExecution(manifest: PackageManifest, event: []const u8, cwd: []const u8, ignore_scripts: bool): ScriptPlan {
    let plan = ScriptPlan{};
    if (ignore_scripts) {
        plan.skipped_count = 1;
        return plan;
    }

    const pkg = manifest.name.slice();
    const ver = manifest.version.slice();

    // Special restart lifecycle expansion (mirrors npm run restart)
    if (std.mem.eql(u8, event, "restart") and !manifest.hasScript("restart")) {
        const seq: [8][]const u8 = .{
            "prerestart", "prestop", "stop", "poststop", "prestart", "start", "poststart", "postrestart",
        };
        let i: usize = 0;
        while (i < seq.len) {
            if (cmd := manifest.getScript(seq[i])) {
                * = plan.addStep(seq[i], cmd, pkg, ver, cwd);
            }
            i += 1;
        }
        return plan;
    }

    // Standard pre<event>
    let pre_name = SmallStr.from("pre");
    pre_name.append(event);
    if (pre_cmd := manifest.getScript(pre_name.slice())) {
        * = plan.addStep(pre_name.slice(), pre_cmd, pkg, ver, cwd);
    }

    // Main <event> (with default "node server.js" fallback only if explicitly present, otherwise skip)
    if (main_cmd := manifest.getScript(event)) {
        * = plan.addStep(event, main_cmd, pkg, ver, cwd);
    }

    // Standard post<event>
    let post_name = SmallStr.from("post");
    post_name.append(event);
    if (post_cmd := manifest.getScript(post_name.slice())) {
        * = plan.addStep(post_name.slice(), post_cmd, pkg, ver, cwd);
    }

    return plan;
}

/// Expands the full install lifecycle sequence for a package: preinstall -> install -> postinstall.
pub fn planInstallLifecycle(manifest: PackageManifest, cwd: []const u8, ignore_scripts: bool): ScriptPlan {
    let plan = ScriptPlan{};
    if (ignore_scripts) return plan;
    const stages: [3][]const u8 = .{ "preinstall", "install", "postinstall" };
    let i: usize = 0;
    while (i < stages.len) {
        if (cmd := manifest.getScript(stages[i])) {
            * = plan.addStep(stages[i], cmd, manifest.name.slice(), manifest.version.slice(), cwd);
        }
        i += 1;
    }
    return plan;
}

/// Expands the full publish lifecycle sequence: prepublishOnly -> prepack -> prepare -> postpack -> publish -> postpublish.
pub fn planPublishLifecycle(manifest: PackageManifest, cwd: []const u8, ignore_scripts: bool): ScriptPlan {
    let plan = ScriptPlan{};
    if (ignore_scripts) return plan;
    const stages: [6][]const u8 = .{
        "prepublishOnly", "prepack", "prepare", "postpack", "publish", "postpublish",
    };
    let i: usize = 0;
    while (i < stages.len) {
        if (cmd := manifest.getScript(stages[i])) {
            * = plan.addStep(stages[i], cmd, manifest.name.slice(), manifest.version.slice(), cwd);
        }
        i += 1;
    }
    return plan;
}

/// Builds standard npm lifecycle environment variables (`npm_lifecycle_event`, `npm_package_name`, etc.).
pub fn buildScriptEnv(manifest: PackageManifest, event: []const u8, command_str: []const u8, prefix: []const u8): ScriptEnv {
    let env = ScriptEnv{};
    * = env.set("npm_lifecycle_event", event);
    * = env.set("npm_lifecycle_script", command_str);
    * = env.set("npm_package_name", manifest.name.slice());
    * = env.set("npm_package_version", manifest.version.slice());
    if (!manifest.main.isEmpty()) {
        * = env.set("npm_package_main", manifest.main.slice());
    }
    let pkg_json_path = PathStr.from(prefix);
    if (!std.mem.endsWith(u8, pkg_json_path.slice(), "/")) pkg_json_path.appendByte('/');
    pkg_json_path.append("package.json");
    * = env.set("npm_package_json", pkg_json_path.slice());
    * = env.set("npm_config_local_prefix", prefix);
    * = env.set("npm_execpath", "npm");
    * = env.set("INIT_CWD", prefix);
    return env;
}

// ============================================================================
// npm@12.2.3 Allow-Scripts Security Model
// (approve-scripts, deny-scripts, install-scripts, prune, remediation)
// ============================================================================

pub enum AllowScriptsDecision {
    approved,
    denied,
    pending_review,
}

pub fn allowScriptsDecisionName(d: AllowScriptsDecision): []const u8 {
    return switch (d) {
        .approved => "approved",
        .denied => "denied",
        .pending_review => "pending",
    };
}

pub struct AllowScriptsEntry {
    pub package_name: MedStr = MedStr{},
    pub decision: AllowScriptsDecision = .pending_review,
    pub version_constraint: SmallStr = SmallStr{},
}

pub struct AllowScriptsPolicy {
    pub mode: AllowScriptsMode = .allow_all,
    pub entries: [MAX_ALLOW_SCRIPTS_ENTRIES]AllowScriptsEntry = std.mem.zeroes([MAX_ALLOW_SCRIPTS_ENTRIES]AllowScriptsEntry),
    pub count: usize = 0,

    pub static fn init(mode: AllowScriptsMode): AllowScriptsPolicy {
        let p = AllowScriptsPolicy{};
        p.mode = mode;
        return p;
    }

    pub fn approve(*_, pkg_name: []const u8): bool {
        return _.setDecision(pkg_name, .approved);
    }

    pub fn deny(*_, pkg_name: []const u8): bool {
        return _.setDecision(pkg_name, .denied);
    }

    fn setDecision(*_, pkg_name: []const u8, decision: AllowScriptsDecision): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].package_name.eql(pkg_name)) {
                _.entries[i].decision = decision;
                return true;
            }
            i += 1;
        }
        if (_.count >= MAX_ALLOW_SCRIPTS_ENTRIES) return false;
        let e = AllowScriptsEntry{};
        e.package_name.set(pkg_name);
        e.decision = decision;
        _.entries[_.count] = e;
        _.count += 1;
        return true;
    }

    pub fn evaluate(pkg_name: []const u8): AllowScriptsDecision {
        if (_.mode == .allow_all) return .approved;
        if (_.mode == .ignore_all) return .denied;
        let i: usize = 0;
        while (i < _.count) {
            if (_.entries[i].package_name.eql(pkg_name)) {
                return _.entries[i].decision;
            }
            i += 1;
        }
        return .pending_review;
    }

    /// Removes policy entries for packages no longer present in the dependency tree (mirrors `allow-scripts-prune.js`).
    pub fn pruneUnused(*_, tree: ArboristTree): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.count) {
            if (tree.findNodeByName(_.entries[i].package_name.slice()) == null) {
                let j = i;
                while (j + 1 < _.count) {
                    _.entries[j] = _.entries[j + 1];
                    j += 1;
                }
                _.count -= 1;
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }
}

pub struct AllowScriptsAuditResult {
    pub approved_count: usize = 0,
    pub denied_count: usize = 0,
    pub pending_count: usize = 0,
    pub pending_packages: [16]MedStr = std.mem.zeroes([16]MedStr),
}

/// Evaluates all packages with install scripts in a dependency tree against `AllowScriptsPolicy`.
pub fn auditAllowScripts(tree: ArboristTree, policy: AllowScriptsPolicy): AllowScriptsAuditResult {
    let res = AllowScriptsAuditResult{};
    let i: usize = 1;
    while (i < tree.node_count) {
        const n = tree.nodes[i];
        if (n.has_install_script) {
            const dec_val = policy.evaluate(n.name.slice());
            switch (dec_val) {
                .approved => res.approved_count += 1,
                .denied => res.denied_count += 1,
                .pending_review => {
                    if (res.pending_count < 16) {
                        res.pending_packages[res.pending_count] = n.name;
                    }
                    res.pending_count += 1;
                },
            }
        }
        i += 1;
    }
    return res;
}

/// Formats remediation advice for blocked/pending install scripts (mirrors `allow-scripts-remediation.js`).
pub fn formatAllowScriptsRemediation(audit: AllowScriptsAuditResult, out: *HugeStr) {
    out.clear();
    if (audit.pending_count == 0) {
        out.set("All package install scripts are accounted for by allow-scripts policy.");
        return;
    }
    out.append("Blocked ");
    out.appendU64(audit.pending_count);
    out.append(" package(s) with unapproved install scripts:\n");
    const limit = if (audit.pending_count > 16) 16 else audit.pending_count;
    let i: usize = 0;
    while (i < limit) {
        out.append("  - ");
        out.append(audit.pending_packages[i].slice());
        out.appendByte('\n');
        i += 1;
    }
    out.append("Run `npm approve-scripts <pkg>` to allow or `npm deny-scripts <pkg>` to silence.");
}
