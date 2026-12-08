// Supply-chain security policies: min-release-age, allow-git/allow-remote, OIDC provenance, and strict allow-scripts preflight.
// Ported from npm@12.2.3 (lib/utils/strict-allow-scripts-preflight.js, warn-workspace-allow-scripts.js, oidc.js).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    AllowScriptsMode,
    SpecType,
    isAsciiDigit,
    eqlIgnoreCase,
} from "./types.cp";
import { PackageSpec } from "./spec.cp";
import { ArboristTree } from "./arborist.cp";
import { AllowScriptsPolicy, auditAllowScripts } from "./lifecycle.cp";
import { isTrustedOidcIssuer } from "./registry.cp";

// ============================================================================
// ISO-8601 Date Parser & min-release-age Quarantine Gate
// ============================================================================

pub struct IsoDate {
    pub year: i32 = 0,
    pub month: u8 = 0,
    pub day: u8 = 0,
    pub valid: bool = false,
}

fn parseTwoDigits(s: []const u8): u8? {
    if (s.len < 2 or !isAsciiDigit(s[0]) or !isAsciiDigit(s[1])) return null;
    return (s[0] - '0') * 10 + (s[1] - '0');
}

fn parseFourDigits(s: []const u8): i32? {
    if (s.len < 4) return null;
    let acc: i32 = 0;
    let i: usize = 0;
    while (i < 4) {
        if (!isAsciiDigit(s[i])) return null;
        acc = acc * 10 + @as(i32, s[i] - '0');
        i += 1;
    }
    return acc;
}

/// Parses an ISO-8601 date or timestamp prefix (`YYYY-MM-DD` or `YYYY-MM-DDTHH:MM:SSZ`).
pub fn parseIsoDate(raw: []const u8): IsoDate {
    let out = IsoDate{};
    if (raw.len < 10 or raw[4] != '-' or raw[7] != '-') return out;
    const y = parseFourDigits(raw[0..4]) orelse return out;
    const m = parseTwoDigits(raw[5..7]) orelse return out;
    const d = parseTwoDigits(raw[8..10]) orelse return out;
    if (m < 1 or m > 12 or d < 1 or d > 31) return out;
    out.year = y;
    out.month = m;
    out.day = d;
    out.valid = true;
    return out;
}

/// Converts a Gregorian calendar date to civil day number since 1970-01-01 (Howard Hinnant's algorithm).
pub fn daysFromCivil(year: i32, month: u8, day: u8): i64 {
    let y: i64 = @intCast(year);
    const m: i64 = @intCast(month);
    const d: i64 = @intCast(day);
    if (m <= 2) y -= 1;
    const era: i64 = @divFloor(y, 400);
    const yoe: i64 = y - era * 400;
    const mp: i64 = if (m > 2) m - 3 else m + 9;
    const doy: i64 = @divFloor(153 * mp + 2, 5) + d - 1;
    const doe: i64 = yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy;
    return era * 146097 + doe - 719468;
}

/// Computes days elapsed between two ISO-8601 dates (`now_iso - published_iso`).
pub fn daysBetweenIsoDates(published_iso: []const u8, now_iso: []const u8): i64? {
    const p = parseIsoDate(published_iso);
    const n = parseIsoDate(now_iso);
    if (!p.valid or !n.valid) return null;
    return daysFromCivil(n.year, n.month, n.day) - daysFromCivil(p.year, p.month, p.day);
}

/// Evaluates whether a package release satisfies `--min-release-age=<days>` quarantine policy.
pub fn meetsMinReleaseAge(published_iso: []const u8, now_iso: []const u8, min_days: u32): bool {
    if (min_days == 0) return true;
    const age = daysBetweenIsoDates(published_iso, now_iso) orelse return false;
    return age >= @as(i64, @intCast(min_days));
}

// ============================================================================
// allow-git & allow-remote Policy Enforcement (npm@12.2.3)
// ============================================================================

pub enum AllowGitPolicy {
    all,
    root_only,
    none,
}

pub fn parseAllowGitPolicy(s: []const u8): AllowGitPolicy {
    if (eqlIgnoreCase(s, "none")) return .none;
    if (eqlIgnoreCase(s, "root")) return .root_only;
    return .all;
}

/// Evaluates whether fetching a dependency spec is permitted under `allow-git` and `allow-remote` policies.
pub fn checkDependencyFetchPolicy(
    spec: PackageSpec,
    is_root_dep: bool,
    git_policy: AllowGitPolicy,
    allow_remote: bool,
): bool {
    if (spec.spec_type == .git) {
        return switch (git_policy) {
            .all => true,
            .root_only => is_root_dep,
            .none => false,
        };
    }
    if (spec.spec_type == .remote) {
        return allow_remote;
    }
    return true;
}

// ============================================================================
// Provenance Attestation Envelope Verification
// ============================================================================

pub struct ProvenanceAttestation {
    pub predicate_type: LongStr = LongStr{},
    pub issuer: LongStr = LongStr{},
    pub source_repo: MedStr = MedStr{},
    pub subject_digest_sha512: MedStr = MedStr{},
    pub rekor_log_index: u64 = 0,
}

pub fn verifyProvenanceAttestation(att: ProvenanceAttestation, expected_digest: []const u8): bool {
    if (!isTrustedOidcIssuer(att.issuer.slice())) return false;
    if (!std.mem.startsWith(u8, att.predicate_type.slice(), "https://slsa.dev/provenance/")) return false;
    if (att.source_repo.isEmpty()) return false;
    if (expected_digest.len > 0 and !att.subject_digest_sha512.eql(expected_digest)) return false;
    return true;
}

// ============================================================================
// Strict Allow-Scripts Preflight (lib/utils/strict-allow-scripts-preflight.js)
// ============================================================================

pub struct PreflightResult {
    pub allowed: bool = true,
    pub blocked_count: usize = 0,
    pub warning_msg: LongStr = LongStr{},
}

/// Runs preflight checks before reification when `allow-scripts=strict` is enabled.
pub fn preflightStrictAllowScripts(
    tree: ArboristTree,
    policy: AllowScriptsPolicy,
    in_workspace: bool,
): PreflightResult {
    let res = PreflightResult{};
    if (policy.mode != .strict_allowlist) return res;

    const audit = auditAllowScripts(tree, policy);
    res.blocked_count = audit.pending_count;
    if (audit.pending_count > 0) {
        res.allowed = false;
        res.warning_msg.set("Strict allow-scripts preflight blocked ");
        res.warning_msg.appendU64(audit.pending_count);
        res.warning_msg.append(" unapproved package(s)");
        if (in_workspace) {
            res.warning_msg.append(" (workspace allow-scripts must be configured at workspace root)");
        }
    }
    return res;
}
