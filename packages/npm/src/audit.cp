// Security audit, advisory graph, CVSS v3 scoring, audit report formatting, fix planner, and signature verification.
// Ported from npm@12.2.3 (lib/commands/audit.js, lib/utils/audit-error.js, lib/utils/verify-signatures.js, npm-audit-report).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    Severity,
    severityName,
    parseSeverityName,
} from "./types.cp";
import { satisfies } from "./semver_util.cp";
import { ArboristTree } from "./arborist.cp";
import { isValidSri } from "./registry.cp";

pub const MAX_ADVISORIES: usize = 48;
pub const MAX_VULNERABILITIES: usize = 48;
pub const MAX_FIX_ACTIONS: usize = 32;

pub fn severityRank(sev: Severity): u8 {
    return switch (sev) {
        .none => 0,
        .info => 1,
        .low => 2,
        .moderate => 3,
        .high => 4,
        .critical => 5,
    };
}

/// Checks whether a vulnerability severity meets or exceeds the configured `--audit-level`.
pub fn meetsAuditLevel(vuln_sev: Severity, audit_level: Severity): bool {
    if (audit_level == .none) return false;
    return severityRank(vuln_sev) >= severityRank(audit_level);
}

/// Maps a CVSS v3.x numeric base score (0.0 - 10.0) to an npm Severity tier.
pub fn cvssScoreToSeverity(score: f64): Severity {
    if (score >= 9.0) return .critical;
    if (score >= 7.0) return .high;
    if (score >= 4.0) return .moderate;
    if (score > 0.0) return .low;
    return .info;
}

pub struct Advisory {
    pub id: u64 = 0,
    pub package_name: MedStr = MedStr{},
    pub title: LongStr = LongStr{},
    pub url: LongStr = LongStr{},
    pub vulnerable_range: SmallStr = SmallStr{},
    pub patched_version: SmallStr = SmallStr{},
    pub severity: Severity = .moderate,
    pub cvss_score: f64 = 5.0,
    pub cwe: TinyStr = TinyStr{},
    pub is_semver_major_fix: bool = false,

    pub static fn init(id: u64, pkg: []const u8, range: []const u8, sev: Severity, title: []const u8): Advisory {
        let a = Advisory{};
        a.id = id;
        a.package_name.set(pkg);
        a.vulnerable_range.set(range);
        a.severity = sev;
        a.title.set(title);
        return a;
    }
}

pub struct AuditVulnerability {
    pub package_name: MedStr = MedStr{},
    pub installed_version: SmallStr = SmallStr{},
    pub severity: Severity = .moderate,
    pub advisory_id: u64 = 0,
    pub title: LongStr = LongStr{},
    pub url: LongStr = LongStr{},
    pub fix_available: bool = false,
    pub fix_is_major: bool = false,
    pub fix_target_version: SmallStr = SmallStr{},
    pub is_direct: bool = false,
    pub is_dev: bool = false,
}

pub struct AuditMetadata {
    pub info_count: usize = 0,
    pub low_count: usize = 0,
    pub moderate_count: usize = 0,
    pub high_count: usize = 0,
    pub critical_count: usize = 0,
    pub total_vulns: usize = 0,
    pub total_deps: usize = 0,
    pub prod_deps: usize = 0,
    pub dev_deps: usize = 0,
    pub optional_deps: usize = 0,

    pub fn recordSeverity(*_, sev: Severity) {
        if (sev == .none) return;
        switch (sev) {
            .info => _.info_count += 1,
            .low => _.low_count += 1,
            .moderate => _.moderate_count += 1,
            .high => _.high_count += 1,
            .critical => _.critical_count += 1,
            .none => {},
        }
        _.total_vulns += 1;
    }

    pub fn highestSeverity(): Severity {
        if (_.critical_count > 0) return .critical;
        if (_.high_count > 0) return .high;
        if (_.moderate_count > 0) return .moderate;
        if (_.low_count > 0) return .low;
        if (_.info_count > 0) return .info;
        return .none;
    }
}

pub struct AuditFixAction {
    pub package_name: MedStr = MedStr{},
    pub current_version: SmallStr = SmallStr{},
    pub target_version: SmallStr = SmallStr{},
    pub is_breaking: bool = false,
    pub requires_force: bool = false,
    pub resolves_count: usize = 0,
}

pub struct AuditReport {
    pub vulns: [MAX_VULNERABILITIES]AuditVulnerability = std.mem.zeroes([MAX_VULNERABILITIES]AuditVulnerability),
    pub vuln_count: usize = 0,
    pub fixes: [MAX_FIX_ACTIONS]AuditFixAction = std.mem.zeroes([MAX_FIX_ACTIONS]AuditFixAction),
    pub fix_count: usize = 0,
    pub metadata: AuditMetadata = AuditMetadata{},

    pub fn shouldFail(audit_level: Severity): bool {
        let i: usize = 0;
        while (i < _.vuln_count) {
            if (meetsAuditLevel(_.vulns[i].severity, audit_level)) return true;
            i += 1;
        }
        return false;
    }
}

/// Evaluates an `ArboristTree` against a catalog of security advisories and produces a full `AuditReport`.
pub fn evaluateAudit(tree: ArboristTree, advisories: []const Advisory, omit_dev: bool): AuditReport {
    let report = AuditReport{};
    const stats = tree.computeStats();
    report.metadata.total_deps = if (stats.total_nodes > 0) stats.total_nodes - 1 else 0;
    report.metadata.prod_deps = stats.prod_nodes;
    report.metadata.dev_deps = stats.dev_nodes;
    report.metadata.optional_deps = stats.optional_nodes;

    let n_idx: usize = 1;
    while (n_idx < tree.node_count) {
        const node = tree.nodes[n_idx];
        if (omit_dev and node.is_dev) {
            n_idx += 1;
            continue;
        }
        let a_idx: usize = 0;
        while (a_idx < advisories.len) {
            const adv = advisories[a_idx];
            if (adv.package_name.eql(node.name.slice()) and
                satisfies(node.version.slice(), adv.vulnerable_range.slice()))
            {
                if (report.vuln_count < MAX_VULNERABILITIES) {
                    let v = AuditVulnerability{};
                    v.package_name = node.name;
                    v.installed_version = node.version;
                    v.severity = adv.severity;
                    v.advisory_id = adv.id;
                    v.title = adv.title;
                    v.url = adv.url;
                    v.is_direct = (node.depth == 1);
                    v.is_dev = node.is_dev;
                    if (!adv.patched_version.isEmpty()) {
                        v.fix_available = true;
                        v.fix_is_major = adv.is_semver_major_fix;
                        v.fix_target_version = adv.patched_version;
                    }
                    report.vulns[report.vuln_count] = v;
                    report.vuln_count += 1;
                    report.metadata.recordSeverity(adv.severity);

                    if (v.fix_available and report.fix_count < MAX_FIX_ACTIONS) {
                        recordOrMergeFix(&report, v);
                    }
                }
            }
            a_idx += 1;
        }
        n_idx += 1;
    }

    return report;
}

fn recordOrMergeFix(report: *AuditReport, v: AuditVulnerability) {
    let i: usize = 0;
    while (i < report.fix_count) {
        if (report.fixes[i].package_name.eql(v.package_name.slice())) {
            report.fixes[i].resolves_count += 1;
            if (v.fix_is_major) {
                report.fixes[i].is_breaking = true;
                report.fixes[i].requires_force = true;
            }
            return;
        }
        i += 1;
    }
    let act = AuditFixAction{};
    act.package_name = v.package_name;
    act.current_version = v.installed_version;
    act.target_version = v.fix_target_version;
    act.is_breaking = v.fix_is_major;
    act.requires_force = v.fix_is_major;
    act.resolves_count = 1;
    report.fixes[report.fix_count] = act;
    report.fix_count += 1;
}

/// Formats a human-readable audit summary matching `npm audit` output.
pub fn formatAuditSummary(report: AuditReport, out: *HugeStr) {
    out.clear();
    if (report.metadata.total_vulns == 0) {
        out.set("found 0 vulnerabilities");
        return;
    }
    out.appendU64(report.metadata.total_vulns);
    out.append(if (report.metadata.total_vulns == 1) " vulnerability (" else " vulnerabilities (");
    let first = true;
    if (report.metadata.low_count > 0) {
        out.appendU64(report.metadata.low_count);
        out.append(" low");
        first = false;
    }
    if (report.metadata.moderate_count > 0) {
        if (!first) out.append(", ");
        out.appendU64(report.metadata.moderate_count);
        out.append(" moderate");
        first = false;
    }
    if (report.metadata.high_count > 0) {
        if (!first) out.append(", ");
        out.appendU64(report.metadata.high_count);
        out.append(" high");
        first = false;
    }
    if (report.metadata.critical_count > 0) {
        if (!first) out.append(", ");
        out.appendU64(report.metadata.critical_count);
        out.append(" critical");
    }
    out.append(")\n");

    let has_safe_fix = false;
    let has_breaking_fix = false;
    let i: usize = 0;
    while (i < report.fix_count) {
        if (report.fixes[i].requires_force) {
            has_breaking_fix = true;
        } else {
            has_safe_fix = true;
        }
        i += 1;
    }
    if (has_safe_fix) {
        out.append("To address issues that do not require attention, run:\n  npm audit fix\n");
    }
    if (has_breaking_fix) {
        out.append("To address all issues (including breaking changes), run:\n  npm audit fix --force");
    }
}

// ============================================================================
// Registry Signature & Provenance Verification (lib/utils/verify-signatures.js)
// ============================================================================

pub struct SignatureVerifyResult {
    pub total_checked: usize = 0,
    pub verified_signatures: usize = 0,
    pub verified_attestations: usize = 0,
    pub invalid_count: usize = 0,
    pub missing_count: usize = 0,
}

/// Verifies integrity and signature metadata across nodes in an `ArboristTree`.
pub fn verifyTreeSignatures(tree: ArboristTree): SignatureVerifyResult {
    let res = SignatureVerifyResult{};
    let i: usize = 1;
    while (i < tree.node_count) {
        const n = tree.nodes[i];
        if (n.is_workspace or n.is_link) {
            i += 1;
            continue;
        }
        res.total_checked += 1;
        if (n.integrity.isEmpty()) {
            res.missing_count += 1;
        } else if (isValidSri(n.integrity.slice())) {
            res.verified_signatures += 1;
        } else {
            res.invalid_count += 1;
        }
        i += 1;
    }
    return res;
}
